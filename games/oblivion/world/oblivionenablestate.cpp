#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "oblivionenablestate.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <games/oblivion/mechanics/obliviondoorstate.hpp>
#include <algorithm>
#include <span>
#include <games/oblivion/rules/referenceflags.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

namespace MWWorld
{
    namespace
    {
        using ResidentFlags = std::map<ESM::FormKey, bool>;
        constexpr char sLevelledActorDisabled[] = "native.levelled_actor.script_disabled";

        bool hasEnableParent(const CellRef& ref)
        {
            if (const auto* placed = ref.getNativeReference())
                return !placed->mEsp.parent.isZeroOrUnset();
            if (const auto* actor = ref.getNativeActor())
                return !actor->mEsp.parent.isZeroOrUnset();
            return false;
        }

        std::optional<OblivionEnableReference> authoredEnableReference(
            const ESMStore& store, const ESM::FormKeyResolver& resolver, const ESM::FormKey& key)
        {
            const auto read = [&](const auto* record) -> std::optional<OblivionEnableReference> {
                if (!record) return std::nullopt;
                return OblivionEnableReference{(record->mFlags & ESM4::Rec_Disabled) == 0,
                    resolver.toFormKey(record->mEsp.parent), (record->mEsp.flags & 1u) != 0};
            };
            if (auto value = read(store.get<ESM4::ActorCharacter>().searchStatic(key))) return value;
            if (auto value = read(store.get<ESM4::ActorCreature>().searchStatic(key))) return value;
            return read(store.get<ESM4::Reference>().searchStatic(key));
        }

        EnableChildren buildEnableChildren(const ESMStore& store, const ESM::FormKeyResolver& resolver)
        {
            EnableChildren children;
            const auto add = [&](const auto& records) {
                for (const auto& record : records)
                    if (!record.mEsp.parent.isZeroOrUnset())
                        children[resolver.toFormKey(record.mEsp.parent)].emplace_back(
                            record.mFormKey, (record.mEsp.flags & 1u) != 0);
            };
            add(store.get<ESM4::Reference>());
            add(store.get<ESM4::ActorCharacter>());
            add(store.get<ESM4::ActorCreature>());
            return children;
        }

        const EnableChildren& enableChildren(World& world, const ESM::FormKeyResolver& resolver)
        {
            auto& children = world.runtimeStorage()->mOblivionEnableChildren;
            if (!children)
                children.emplace(buildEnableChildren(world.getStore(), resolver));
            return *children;
        }

        std::optional<bool> enabled(const ESMStore& store, const ESM::FormKeyResolver& resolver,
            const ESM::FormKey& key, const MWMechanics::OblivionSavedReferenceIndex* saved,
            const WorldModel* model, const ResidentFlags* residents = nullptr,
            std::span<const ESM4::RuntimeReferenceState> source = {})
        {
            return resolveOblivionEnableState(key, [&](const ESM::FormKey& current)
                -> std::optional<OblivionEnableReference> {
                auto node = authoredEnableReference(store, resolver, current);
                const auto* snapshot = saved ? saved->find(current) : nullptr;
                if (!saved)
                {
                    const auto found = std::find_if(source.begin(), source.end(),
                        [&](const auto& reference) { return reference.mKey == current; });
                    if (found != source.end()) snapshot = &*found;
                }
                if (!node && snapshot) node.emplace(OblivionEnableReference{snapshot->mEnabled, {}, false});
                if (snapshot)
                {
                    node->mEnabled = snapshot->mEnabled;
                    // A materialized creature can disable itself while its levelled
                    // placement remains enabled by the parent.
                    if (snapshot->mCustomState.contains(sLevelledActorDisabled))
                        node->mParent = {};
                }
                if (model)
                {
                    Ptr ptr;
                    if (current.isDynamic()) ptr = model->getDynamicNativePtr(current);
                    else if (const auto id = resolver.toFormId(current)) ptr = model->getPtr(*id);
                    if (!ptr.isEmpty())
                    {
                        if (!node) node.emplace();
                        node->mEnabled = ptr.getRefData().isEnabled();
                    }
                }
                if (residents)
                    if (const auto found = residents->find(current); found != residents->end())
                    {
                        if (!node) node.emplace();
                        node->mEnabled = found->second;
                    }
                return node;
            });
        }

        void normalizeSavedEnableParents(const ESMStore& store, const ESM::FormKeyResolver& resolver,
            const EnableChildren& children, const MWMechanics::OblivionSavedReferenceIndex& references)
        {
            std::vector<std::pair<const ESM4::RuntimeReferenceState*, bool>> changes;
            for (const auto& [parent, links] : children)
                for (const auto& link : links)
                    if (const auto* reference = references.find(link.first))
                        if (const auto node = authoredEnableReference(store, resolver, link.first);
                            node && node->mParent == parent)
                            changes.emplace_back(reference, *enabled(store, resolver, link.first, &references, nullptr));
            // Resolve the whole batch before publication, including cycle checks.
            for (const auto& [reference, value] : changes)
                World::Game::setSavedReferenceEnabled(const_cast<ESM4::RuntimeReferenceState&>(*reference), value);
        }
    }

    bool prepareOblivionActorVisibility(World& world, const Ptr& actor)
    {
        // Resolving an offscreen arrival can load its source CellStore without
        // inserting that cell into the scene. Its XESP flags still reflect
        // initial content, even though low-process AI followed the live parent.
        auto* scene = Game::scene(world);
        if (!actor.isInCell() || !hasEnableParent(actor.getCellRef())
            || (scene && scene->isCellActive(*actor.getCell())))
            return actor.getRefData().isEnabled();

        const auto current = Game::getReferenceEnabled(world, actor.getCellRef().getFormKey());
        if (current && *current != actor.getRefData().isEnabled())
        {
            if (*current)
                actor.getRefData().enable();
            else
                actor.getRefData().disable();
        }
        return actor.getRefData().isEnabled();
    }

    std::optional<bool> World::Game::getReferenceEnabled(const World& gameWorld, const ESM::FormKey& key,
        const MWMechanics::OblivionSavedReferenceIndex* references)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        std::span<const ESM4::RuntimeReferenceState> source;
        if (activeSnapshot(gameWorld))
        {
            source = activeSnapshot(gameWorld)->mReferences;
            // Package actions can insert saved references during a low-process
            // pass. Never dereference a borrowed index after vector growth.
            if (references && !references->matches(source)) references = nullptr;
        }
        else
            references = nullptr;
        const auto referenceKey = ESM4::runtimeReferenceKey(key);
        // Most offscreen actors have no enable parent. Read these roots using
        // the record's already resolved runtime ID: constructing a load-order
        // resolver and a cycle-detection set for every actor every frame is
        // unnecessary. Read live/saved flags each time, so package actions and
        // resident changes remain visible within the same low-process pass.
        const auto rootEnabled = [&](const auto* record) -> std::optional<bool> {
            if (!record || !record->mEsp.parent.isZeroOrUnset()) return std::nullopt;
            if (const Ptr resident = gameWorld.mWorldModel.getPtr(record->mId); !resident.isEmpty())
                return resident.getRefData().isEnabled();
            bool value = (record->mFlags & ESM4::Rec_Disabled) == 0;
            const auto* snapshot = references ? references->find(referenceKey) : MWWorld::Game::findSavedReference(gameWorld, referenceKey);
            if (snapshot) value = snapshot->mEnabled;
            return value;
        };
        if (auto value = rootEnabled(gameWorld.mStore.get<ESM4::ActorCharacter>().searchStatic(referenceKey))) return value;
        if (auto value = rootEnabled(gameWorld.mStore.get<ESM4::ActorCreature>().searchStatic(referenceKey))) return value;
        if (auto value = rootEnabled(gameWorld.mStore.get<ESM4::Reference>().searchStatic(referenceKey))) return value;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        // A single GetDisabled query must not allocate and sort an index of
        // the entire saved world. Batch AI callers supply their shared index;
        // standalone queries inspect only the requested enable-parent chain.
        return enabled(gameWorld.mStore, resolver, referenceKey, references, &gameWorld.mWorldModel, nullptr, source);
    }

    void World::Game::setSavedReferenceEnabled(ESM4::RuntimeReferenceState& reference, bool enabled)
    {
        // Re-enabling rebuilds the actor's visibility. Repeated Enable calls
        // on an already enabled actor preserve scripted opacity.
        if (enabled && !reference.mEnabled)
            reference.mCustomState.erase(OblivionScriptManager::ActorAlphaKey);
        reference.mEnabled = enabled;
    }

    void World::Game::normalizeEnableParents(const World& gameWorld, ESM4::RuntimeState& state)
    {
        if (state.mReferences.empty())
            return;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        const auto& shared = gameWorld.runtimeStorage()->mOblivionEnableChildren;
        std::optional<EnableChildren> detached;
        const auto& children = shared ? *shared : detached.emplace(buildEnableChildren(gameWorld.mStore, resolver));
        const MWMechanics::OblivionSavedReferenceIndex references(state.mReferences);
        normalizeSavedEnableParents(gameWorld.mStore, resolver, children, references);
    }

    void World::Game::propagateEnableChange(World& gameWorld, const ESM::FormKey& root, bool value)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || gameWorld.runtimeStorage()->mSynchronizingOblivionEnableParents || root.isNull())
            return;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        if (const auto node = authoredEnableReference(gameWorld.mStore, resolver, root); node && !node->mParent.isNull())
        {
            if (auto* saved = MWWorld::Game::findSavedReference(gameWorld, root);
                saved && saved->mCustomState.contains("native.levelled_actor.level"))
            {
                if (!value)
                {
                    saved->mEnabled = false;
                    saved->mCustomState[sLevelledActorDisabled] = true;
                    return;
                }
                saved->mCustomState.erase(sLevelledActorDisabled);
            }
            // A direct edit to a linked child must still inherit its parent's state.
            MWWorld::Game::synchronizeEnableParents(gameWorld);
            return;
        }
        const auto& children = enableChildren(gameWorld, resolver);
        if (!children.contains(root))
        {
            if (auto* saved = MWWorld::Game::findSavedReference(gameWorld, root))
                MWWorld::Game::setSavedReferenceEnabled(*saved, value);
            return;
        }

        // Every placed child has at most one parent. A tree reached from a root
        // can therefore be evaluated in a single pass, including inverted links.
        std::vector<std::pair<ESM::FormKey, bool>> pending{ { root, value } };
        std::map<ESM::FormKey, bool> flags;
        for (std::size_t i = 0; i < pending.size(); ++i)
        {
            const auto [key, parentEnabled] = pending[i];
            if (!flags.emplace(key, parentEnabled).second)
                continue;
            const auto links = children.find(key);
            if (links != children.end())
                for (const auto& [child, inverted] : links->second)
                    pending.emplace_back(child, parentEnabled != inverted);
        }
        gameWorld.runtimeStorage()->mSynchronizingOblivionEnableParents = true;
        struct Reset { bool& flag; ~Reset() { flag = false; } } reset{gameWorld.runtimeStorage()->mSynchronizingOblivionEnableParents};
        for (const auto& ptr : gameWorld.mWorldModel.getResidentPtrs())
        {
            const auto& key = ptr.getCellRef().getFormKey();
            const auto it = flags.find(key);
            if (it == flags.end() || key == root || ptr.getRefData().isEnabled() == it->second)
                continue;
            if (!gameWorld.mWorldScene)
                it->second ? ptr.getRefData().enable() : ptr.getRefData().disable();
            else if (it->second)
                gameWorld.enable(ptr);
            else
                gameWorld.disable(ptr);
            Log(Debug::Info) << "M15 enable-parent ref=" << key.serialize() << " enabled=" << (it->second ? "true" : "false");
        }
        // Some descendants have never been saved. A single pass also handles
        // unsorted runtime additions without an exhaustive search per miss.
        if (activeSnapshot(gameWorld))
            for (auto& saved : activeSnapshot(gameWorld)->mReferences)
                if (const auto it = flags.find(saved.mKey); it != flags.end())
                {
                    MWWorld::Game::setSavedReferenceEnabled(saved, it->second);
                    saved.mCustomState.erase(sLevelledActorDisabled);
                }
    }

    void World::Game::synchronizeEnableParents(World& gameWorld, CellStore* loadingCell)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || gameWorld.runtimeStorage()->mSynchronizingOblivionEnableParents) return;
        const auto* index = gameWorld.runtimeStorage()->mSnapshots.referenceIndex();
        if (loadingCell)
        {
            // Streaming a cell with only roots at their already-authoritative
            // values introduces no changes to any enable-parent chain.
            bool needsSync = false;
            loadingCell->forEach([&](const Ptr& ptr) {
                const auto& ref = ptr.getCellRef();
                const auto* placed = ref.getNativeReference();
                const auto* actor = ref.getNativeActor();
                if (!placed && !actor) return true;
                const auto* snapshot = index ? index->find(placed ? placed->mFormKey : actor->mFormKey) : nullptr;
                const bool expected = snapshot ? snapshot->mEnabled
                    : ((placed ? placed->mFlags : actor->mFlags) & ESM4::Rec_Disabled) == 0;
                needsSync = hasEnableParent(ref) || ptr.getRefData().isEnabled() != expected;
                return !needsSync;
            }, true);
            if (!needsSync) return;
        }
        gameWorld.runtimeStorage()->mSynchronizingOblivionEnableParents = true;
        struct Reset { bool& flag; ~Reset() { flag = false; } } reset{gameWorld.runtimeStorage()->mSynchronizingOblivionEnableParents};
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        auto residents = gameWorld.mWorldModel.getResidentPtrs();
        if (loadingCell)
            loadingCell->forEach([&](const Ptr& ptr) { residents.push_back(ptr); return true; }, true);
        ResidentFlags flags;
        std::map<ESM::FormKey, Ptr> pointers;
        for (const auto& ptr : residents)
        {
            const auto key = ptr.getCellRef().getFormKey();
            if (!key.isNull()) { flags[key] = ptr.getRefData().isEnabled(); pointers[key] = ptr; }
        }
        std::vector<std::pair<Ptr, bool>> changes;
        for (const auto& [key, ptr] : pointers)
            if (hasEnableParent(ptr.getCellRef()))
                changes.emplace_back(ptr, *enabled(gameWorld.mStore, resolver, key, index, &gameWorld.mWorldModel, &flags));
        for (const auto& [ptr, value] : changes)
        {
            if (ptr.getRefData().isEnabled() == value) continue;
            if (!gameWorld.mWorldScene || (loadingCell && ptr.getCell() == loadingCell))
                value ? ptr.getRefData().enable() : ptr.getRefData().disable();
            else if (value) gameWorld.enable(ptr);
            else gameWorld.disable(ptr);
            Log(Debug::Info) << "M15 enable-parent ref=" << ptr.getCellRef().getFormKey().serialize()
                << " enabled=" << (value ? "true" : "false");
        }
        if (const auto* current = gameWorld.runtimeStorage()->mSnapshots.referenceIndex())
        {
            // Root edits and linked children share the same saved reference flags.
            for (const auto& [key, ptr] : pointers)
                if (const auto* reference = current->find(key))
                    MWWorld::Game::setSavedReferenceEnabled(
                        const_cast<ESM4::RuntimeReferenceState&>(*reference), ptr.getRefData().isEnabled());
            normalizeSavedEnableParents(gameWorld.mStore, resolver, enableChildren(gameWorld, resolver), *current);
        }
    }
}

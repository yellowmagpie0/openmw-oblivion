#include <games/oblivion/rules/sociallimits.hpp>
#include <components/esm4/runtimelimits.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "oblivionownership.hpp"
#include "obliviontrespass.hpp"
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/mode.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadgmst.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <games/oblivion/mechanics/combatselection.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/rules/playermurderstate.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <algorithm>
#include <limits>
#include <set>
#include <stdexcept>

namespace MWWorld
{
    std::optional<std::uint8_t> World::Game::getPlayerFactionFlags(const World& gameWorld, const ESM::FormKey& key)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto* faction = gameWorld.mStore.search<ESM4::Faction>(key);
        if (!faction || (faction->mFlags & ESM4::Rec_Deleted)) return std::nullopt;
        const auto* state = incomingOrActive(gameWorld);
        const auto authored = faction->mFactionFlags.value_or(0);
        if (state)
            if (const auto override = state->mPlayerFactionFlags.find(key); override != state->mPlayerFactionFlags.end())
                return (authored & ~ESM4::PlayerFactionFlagMask) | override->second;
        return authored;
    }

    bool World::Game::setPlayerFactionFlag(World& gameWorld, const ESM::FormKey& key, ESM4::FactionFlag flag, bool enabled)
    {
        const auto current = MWWorld::Game::getPlayerFactionFlags(gameWorld, key);
        const auto bit = static_cast<std::uint8_t>(flag);
        if (!current || !(bit & ESM4::PlayerFactionFlagMask)) return false;
        const std::uint8_t updated = enabled ? *current | bit : *current & ~bit;
        if (updated == *current) return true;
        if (pendingSnapshot(gameWorld))
            throw std::logic_error("Cannot change player faction flags during runtime restoration");
        gameWorld.ensureActiveSnapshot();
        auto& overrides = activeSnapshot(gameWorld)->mPlayerFactionFlags;
        if (overrides.size() >= ESM4::sMaximumCollectionSize && !overrides.contains(key))
            throw std::length_error("Player faction flags exceed the collection limit");
        overrides.insert_or_assign(key, updated & ESM4::PlayerFactionFlagMask);
        Log(Debug::Info) << "Native player faction flags: faction=" << key.serialize()
                         << " flags=" << unsigned(updated & ESM4::PlayerFactionFlagMask);
        return true;
    }

    void World::Game::recordPlayerFactionOffense(World& gameWorld, const ESM::FormKey& owner, ESM4::FactionFlag offense)
    {
        if (owner.isNull() || gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return;
        const auto player = ESM::FormKey::dynamic("player", 1);
        const auto mark = [&](const ESM::FormKey& faction) {
            if (MWWorld::Game::isInFaction(gameWorld, player, faction))
                MWWorld::Game::setPlayerFactionFlag(gameWorld, faction, offense, true);
        };
        if (gameWorld.mStore.search<ESM4::Faction>(owner))
        {
            mark(owner);
            return;
        }
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        const auto factions = MWWorld::Game::getReferenceBaseKey(gameWorld, owner) ? MWWorld::Game::getReferenceFactions(gameWorld, owner)
                                                                : MWWorld::Game::getActorFactions(gameWorld, owner);
        for (const auto& faction : factions)
            if (faction.rank != -1) mark(resolver.toFormKey(ESM::FormId::fromUint32(faction.faction)));
    }

    void World::Game::recordFactionTheft(World& gameWorld, const Ptr& source)
    {
        if (!source.isEmpty())
            recordOblivionTheft(gameWorld, source, source, source.getCellRef().getCount());
    }

    Ptr receiveOblivionItem(const Ptr& receiver, const Ptr& source, const Ptr& transferred, int count, bool autoEquip)
    {
        auto& inventory = receiver.getClass().getContainerStore(receiver);
        auto& env = MWBase::Environment::get();
        auto* world = dynamic_cast<World*>(env.getWorldOrNull());
        auto* windows = env.getWindowManagerOrNull();
        const bool taking = world && !source.isEmpty() && source != receiver && receiver == world->getPlayerPtr()
            && windows && windows->containsMode(MWGui::GM_Container);
        const bool pocket = taking && source.getType() == ESM::REC_NPC_4
            && !source.getClass().getCreatureStats(source).isDead();
        const bool container = taking && source.getType() == ESM::REC_CONT4;
        // Ownership must be present before the stack comparison. A split
        // transfer has its own copy, so the source stack stays untouched.
        auto& ref = transferred.getCellRef();
        if ((pocket || container) && ref.getOwner().empty() && !transferred.getClass().isGold(transferred))
        {
            if (pocket)
                ref.setOwner(source.getCellRef().getRefId());
            else if (container && source.getCellRef().getOwner().empty() && source.isInCell()
                && source.getCell()->getCell()->isEsm4())
            {
                const auto* cell = world->getStore().get<ESM4::Cell>().search(source.getCell()->getCell()->getId());
                if (cell)
                {
                    const auto owner = World::Game::getCellOwner(*world, *cell);
                    if (!owner.isZeroOrUnset() && !oblivionActorHasCellOwnershipClaim(*world, receiver, *source.getCell()))
                    {
                        ref.setOwner(ESM::RefId(owner));
                        ref.setNativeOwnershipRank(cell->mOwnershipRank);
                        if (!cell->mGlobal.isZeroOrUnset())
                            ref.setNativeOwnershipGlobal(ESM::RefId(cell->mGlobal));
                    }
                }
            }
        }
        const auto received = *inventory.add(transferred, count, autoEquip);
        if (pocket)
            ESM4::incrementPlayerStat(activeSnapshot(*world), ESM4::MiscStat::PocketsPicked);
        else if (container)
            recordOblivionTheft(*world, source, received, count);
        return received;
    }

    float oblivionCrimeAlarmRadius(const World& world)
    {
        const auto& store = world.getStore();
        const auto setting = store.findEsm4FormKey("iCrimeAlarmRecDistance");
        const auto* record = setting ? store.search<ESM4::GameSetting>(*setting) : nullptr;
        const auto* radius = record ? std::get_if<std::int32_t>(&record->mData) : nullptr;
        return radius ? static_cast<float>(*radius) : 10000.f;
    }

    namespace
    {
        void reportObservedCrime(World& gameWorld, ESM4::CrimeRequest request, const Ptr& defender = {})
        {
            const auto player = gameWorld.getPlayerPtr();
            const auto& store = gameWorld.getStore();
            auto* mechanics = MWBase::Environment::get().getMechanicsManagerOrNull();
            std::vector<Ptr> neighbors;
            std::set<Ptr> followers;
            if (mechanics)
            {
                mechanics->getActorsInRange(player.getRefData().getPosition().asVec3(),
                    oblivionCrimeAlarmRadius(gameWorld), neighbors);
                mechanics->getActorsSidingWith(player, followers);
            }
            // An idle defender can identify the attacker at contact before
            // the next detection update. Other observers still need sight.
            const bool recognized = !defender.isEmpty()
                && MWWorld::Game::isCombatTarget(gameWorld, defender.getCellRef().getFormKey(),
                    ESM::FormKey::dynamic("player", 1)).value_or(false);
            if (recognized && std::ranges::find(neighbors, defender) == neighbors.end())
                neighbors.push_back(defender);
            ESM4::CrimeOutcome outcome;
            bool reported = false;
            std::set<ESM::FormKey> seenWitnesses;
            for (const auto& witness : neighbors)
            {
                if (witness == player || witness.getType() != ESM::REC_NPC_4 || followers.contains(witness)
                    || !witness.isInCell() || !witness.getRefData().isEnabled() || witness.getCellRef().getCount() <= 0)
                    continue;
                const auto& stats = witness.getClass().getCreatureStats(witness);
                if (stats.isDead() || stats.isParalyzed() || stats.getKnockedDown())
                    continue;
                if (!(recognized && witness == defender)
                    && (!mechanics || !gameWorld.getLOS(witness, player) || !mechanics->awarenessCheck(player, witness)))
                    continue;
                const auto& key = witness.getCellRef().getFormKey();
                if (!seenWitnesses.insert(key).second)
                    continue;
                const auto& owner = request.mOwnership.mOwner;
                const auto* npc = witness.get<ESM4::Npc>()->mBase;
                if (!owner.isNull())
                {
                    if (outcome.mWitnesses.empty())
                        MWWorld::Game::recordPlayerFactionOffense(gameWorld, owner, ESM4::FactionFlag::PlayerTheft);
                    if (request.mVictim.isNull() && npc->mFormKey == owner)
                        request.mVictim = key;
                }
                const auto* cls = store.get<ESM4::Class>().search(npc->mClass);
                const auto responsibility = MWWorld::Game::getScriptActorValue(gameWorld,
                    key, ESM4::AV::Responsibility, false).value_or(0);
                const bool willReport = ESM4::crimeReportEligible({ true, true, false, static_cast<int>(responsibility),
                    cls && (cls->mData.mFlags & 2u) });
                outcome.mWitnesses.push_back({key, true, willReport});
                reported = reported || willReport;
            }
            if (reported)
            {
                const auto& gmsts = store.get<ESM4::GameSetting>();
                std::vector<const ESM4::GameSetting*> settings;
                std::set<ESM::FormId> seen;
                for (const auto& entry : gmsts)
                    if (seen.insert(entry.mId).second)
                        settings.push_back(gmsts.search(entry.mId));
                constexpr auto limit = std::numeric_limits<std::int32_t>::max();
                const double fine = ESM4::baseCrimeFine(request.mOffense, request.mItemValue,
                    ESM4::buildCrimeFineSettings(settings));
                const int bounty = player.getClass().getNpcStats(player).getBounty();
                const int updated = static_cast<int>(std::min<double>(limit, bounty + fine));
                if (MWWorld::Game::setPlayerCrimeLevel(gameWorld, updated))
                    outcome.mBountyDelta = updated - bounty;
            }
            auto* combat = MWMechanics::combatService(gameWorld);
            if (!combat || outcome.mWitnesses.empty() || !player.isInCell() || !player.getCell()->getCell()->isEsm4())
                return;

            request.mPerpetrator = ESM::FormKey::dynamic("player", 1);
            request.mCell = player.getCell()->getCell()->getEsm4().mFormKey;
            // All eligible witnesses contribute one assessment. Their knowledge
            // persists independently of the balance collected by a guard.
            outcome.mReportPhase = ESM4::CrimeReportPhase::Resolved;
            outcome.mConsequencesCommitted = true;
            combat->recordObservedCrime(std::move(request), std::move(outcome));
        }
    }

    bool isOblivionPeacefulNpc(World& world, const Ptr& actor)
    {
        if (actor.isEmpty() || actor.getType() != ESM::REC_NPC_4 || actor == world.getPlayerPtr())
            return false;
        const auto factions = World::Game::getReferenceFactions(world, actor.getCellRef().getFormKey());
        if (!factions.empty() && std::ranges::all_of(factions, [&](const auto& entry) {
                const auto* faction = world.getStore().get<ESM4::Faction>().search(ESM::FormId::fromUint32(entry.faction));
                return faction && faction->has(ESM4::FactionFlag::Evil);
            }))
            return false;
        const auto score = MWMechanics::oblivionPlayerFightScore(world, actor);
        return score && *score <= 0;
    }

    namespace
    {
        ESM4::RuntimeReferenceState* crimeVictim(World& world, const Ptr& victim)
        {
            auto* state = activeSnapshot(world);
            if (!state || victim.isEmpty() || victim.getType() != ESM::REC_NPC_4 || victim == world.getPlayerPtr())
                return nullptr;
            if (auto* saved = World::Game::findSavedReference(world, victim.getCellRef().getFormKey()))
                return saved;
            if (world.getContentFiles().empty())
                return nullptr;
            return &state->mReferences.emplace_back(
                World::Game::captureLiveReference(world, victim, ESM::FormKeyResolver(world.getContentFiles())));
        }
    }

    void recordOblivionPickpocketDetection(World& world, const Ptr& victim)
    {
        // The victim remembers the attempt independently of crime reporting,
        // the player's bounty and the lifetime of the container window.
        if (auto* saved = crimeVictim(world, victim))
            saved->mCustomState[CaughtPickpocketKey] = true;
    }

    bool caughtOblivionPickpocket(const World& world, const Ptr& victim)
    {
        const auto* saved = World::Game::findSavedReference(world, victim.getCellRef().getFormKey());
        if (!saved)
            return false;
        const auto found = saved->mCustomState.find(CaughtPickpocketKey);
        return found != saved->mCustomState.end() && found->second == ESM4::RuntimeValue(true);
    }

    void recordOblivionProvocation(World& world, const Ptr& victim)
    {
        // Retaliation must not turn the victim into the aggressor. Save the
        // cause on the same reference StopCombat will clear.
        auto* saved = crimeVictim(world, victim);
        if (!saved || saved->mCustomState.contains(ESM4::PlayerProvokedKey))
            return;
        saved->mCustomState[ESM4::PlayerProvokedKey] = true;
        if (!isOblivionPeacefulNpc(world, victim))
            return;
        ESM4::incrementPlayerStat(activeSnapshot(world), ESM4::MiscStat::Assaults);
        ESM4::CrimeRequest request{};
        request.mOffense = ESM4::CrimeOffense::Assault;
        request.mVictim = victim.getCellRef().getFormKey();
        reportObservedCrime(world, std::move(request), victim);
    }

    void reportOblivionMurder(World& world, const ESM::FormKey& victim)
    {
        ESM4::CrimeRequest request{};
        request.mOffense = ESM4::CrimeOffense::Murder;
        request.mVictim = victim;
        reportObservedCrime(world, std::move(request));
    }

    void reportOblivionTrespass(World& world)
    {
        ESM4::incrementPlayerStat(activeSnapshot(world), ESM4::MiscStat::Trespasses);
        ESM4::CrimeRequest request{};
        request.mOffense = ESM4::CrimeOffense::Trespass;
        reportObservedCrime(world, std::move(request));
    }

    namespace
    {
        std::optional<float> ownershipPermission(const World& world, const ESM4::GlobalVariable* setting)
        {
            if (!setting || (setting->mFlags & ESM4::Rec_Deleted))
                return std::nullopt;
            // XGLB can refer to a GLOB by FormID even without an EDID.
            // Only named globals present in the live table can be overridden.
            if (!setting->mEditorId.empty())
            {
                const GlobalVariableName name(setting->mEditorId);
                if (world.getGlobalVariableType(name) != ' ')
                    return world.getGlobalFloat(name);
            }
            return setting->mValue;
        }

        // Use the same claim, permission global and effective rank for the
        // red activation icon and the completed transfer. A horse has its
        // own actor reference and does not belong to the surrounding cell.
        ESM4::ResolvedOwnership theftOwnership(World& gameWorld, const ConstPtr& source)
        {
            if (source.isEmpty() || gameWorld.getPlayerPtr().isEmpty())
                return {};
            const auto& store = gameWorld.getStore();
            const ESM::FormKeyResolver resolver(gameWorld.getContentFiles());
            const auto keyFor = [&](const ESM::RefId& id) {
                const auto* form = id.getIf<ESM::FormId>();
                return form ? resolver.toFormKey(*form) : ESM::FormKey{};
            };
            const auto& ref = source.getCellRef();
            std::array<ESM4::OwnershipLayer, 3> layers{};
            layers[0] = {
                keyFor(ref.getOwner()), ref.getNativeOwnershipRank().value_or(-1), keyFor(ref.getNativeOwnershipGlobal())};
            if (!source.getClass().isActor() && ref.getFormKey().isContent() && source.isInCell() && source.getCell()->getCell()->isEsm4())
                if (const auto* cell = store.get<ESM4::Cell>().search(source.getCell()->getCell()->getId()))
                    layers[2] = {resolver.toFormKey(MWWorld::Game::getCellOwner(gameWorld, *cell)), cell->mOwnershipRank.value_or(-1),
                        resolver.toFormKey(cell->mGlobal)};
            const auto ownership = ESM4::resolveOwnership(ESM4::OwnershipReferenceKind::Other, layers);
            if (ownership.mOwner.isNull()) return {};
            const auto playerKey = ESM::FormKey::dynamic("player", 1);
            const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, playerKey);
            const bool faction = store.search<ESM4::Faction>(ownership.mOwner);
            if (!faction && !store.search<ESM4::Npc>(ownership.mOwner)) return {};
            const auto global = ownershipPermission(gameWorld, store.search<ESM4::GlobalVariable>(ownership.mGlobal));
            const int rank
                = faction ? MWWorld::Game::getFactionRank(gameWorld, playerKey, ownership.mOwner) : ESM4::NoFactionRank;
            if (ESM4::hasOwnershipClaim({faction ? ESM4::CrimeOwnerKind::Faction : ESM4::CrimeOwnerKind::Actor,
                    !faction && base && ownership.mOwner == *base, global, rank, ownership.mRank, true}))
                return {};
            return ownership;
        }

        void reportObservedTheft(World& world, const ConstPtr& source, ESM4::ResolvedOwnership ownership,
            int value, int count, ESM4::CrimeOffense offense = ESM4::CrimeOffense::Theft)
        {
            ESM4::CrimeRequest request{};
            request.mOffense = offense;
            request.mItemValue = value;
            request.mCount = count;
            if (const auto& key = source.getCellRef().getFormKey(); key.isContent())
                request.mAffectedReference = key;
            const auto* permission = world.getStore().search<ESM4::GlobalVariable>(ownership.mGlobal);
            if (!permission || (permission->mFlags & ESM4::Rec_Deleted))
                ownership.mGlobal = {};
            request.mOwnership = std::move(ownership);
            request.mOwnerHasClaim = true;
            reportObservedCrime(world, std::move(request));
        }
    }

    bool oblivionTakingIsTheft(World& world, const ConstPtr& target)
    {
        return !theftOwnership(world, target).mOwner.isNull();
    }

    void recordOblivionHorseTheft(World& world, const Ptr& horse)
    {
        auto ownership = theftOwnership(world, horse);
        if (ownership.mOwner.isNull())
            return;
        ESM4::incrementPlayerStat(activeSnapshot(world), ESM4::MiscStat::HorsesStolen);
        reportObservedTheft(world, horse, std::move(ownership), 0, 1, ESM4::CrimeOffense::HorseTheft);
    }

    void recordOblivionGrab(World& world, const Ptr& source, int unitValue)
    {
        auto ownership = theftOwnership(world, source);
        if (ownership.mOwner.isNull())
            return;
        // Grabbing an owned object is observable even if it never enters
        // inventory. Leave ownership and the player's stolen stacks intact.
        const auto value = std::int64_t(std::max(0, unitValue)) * source.getCellRef().getCount();
        reportObservedTheft(world, source, std::move(ownership),
            static_cast<int>(std::min<std::int64_t>(value, std::numeric_limits<std::int32_t>::max())),
            source.getCellRef().getCount());
    }

    void recordOblivionTheft(World& gameWorld, const Ptr& source, const Ptr& item, int count)
    {
        if (item.isEmpty() || count <= 0)
            return;
        auto ownership = theftOwnership(gameWorld, source);
        if (ownership.mOwner.isNull())
            return;
        ESM4::incrementPlayerStat(activeSnapshot(gameWorld), ESM4::MiscStat::Thefts);
        const int unit = item.getClass().isGold(item) ? 1
            : std::max(0, oblivionBaseItemValue(gameWorld, item.getCellRef().getRefId(), item.getClass().getValue(item)));
        constexpr auto limit = std::numeric_limits<std::int32_t>::max();
        const int value = static_cast<int>(std::min<std::int64_t>(std::int64_t(unit) * count, limit));
        reportObservedTheft(gameWorld, source, std::move(ownership), value, count);
    }

    std::uint16_t World::Game::getCellFlags(const World& gameWorld, const ESM4::Cell& cell)
    {
        std::uint16_t flags = cell.mCellFlags;
        if (activeSnapshot(gameWorld))
        {
            const auto& overrides = activeSnapshot(gameWorld)->mCellPublicFlags;
            const auto found = overrides.find(cell.mFormKey);
            if (found != overrides.end())
                flags = found->second ? flags | ESM4::CELL_Public : flags & ~ESM4::CELL_Public;
            if ((flags & ESM4::CELL_Interior) && !getCellOwner(gameWorld, cell).isZeroOrUnset())
                if (const auto* ai = MWMechanics::packageService(gameWorld); ai && ai->admitsVisitors(cell.mFormKey))
                    flags |= ESM4::CELL_HandChgd;
        }
        return flags;
    }

    bool World::Game::setCellPublicFlag(World& gameWorld, const ESM::FormKey& key, bool flag)
    {
        const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !cell || (cell->mFlags & ESM4::Rec_Deleted))
            return false;
        gameWorld.ensureActiveSnapshot();
        auto& overrides = activeSnapshot(gameWorld)->mCellPublicFlags;
        if (overrides.size() >= ESM4::sMaximumCollectionSize && !overrides.contains(key))
            throw std::length_error("Native cell public override map exceeds the collection limit");
        overrides.insert_or_assign(key, flag);
        return true;
    }

    std::optional<std::string_view> World::Game::getCellDisplayNameOverride(
        const World& gameWorld, const ESM4::Cell& cell)
    {
        if (const auto* state = incomingOrActive(gameWorld))
            if (const auto found = state->mCellDisplayNames.find(cell.mFormKey); found != state->mCellDisplayNames.end())
                return found->second;
        return {};
    }

    bool World::Game::setCellDisplayName(World& gameWorld, const ESM::FormKey& key, std::string_view name)
    {
        const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !cell || (cell->mFlags & ESM4::Rec_Deleted)
            || name.size() > ESM4::sMaximumStringSize || name.find('\0') != std::string_view::npos)
            return false;
        if (pendingSnapshot(gameWorld))
            throw std::logic_error("Cannot change cell display name during runtime restoration");
        gameWorld.ensureActiveSnapshot();
        auto& overrides = activeSnapshot(gameWorld)->mCellDisplayNames;
        if (overrides.size() >= ESM4::sMaximumCollectionSize && !overrides.contains(key))
            throw std::length_error("Native cell display name override map exceeds the collection limit");
        overrides.insert_or_assign(key, std::string(name));
        return true;
    }

    ESM::FormId World::Game::getCellOwner(const World& gameWorld, const ESM4::Cell& cell)
    {
        const auto* state = incomingOrActive(gameWorld);
        if (state)
            if (const auto owner = state->mCellOwners.find(cell.mFormKey); owner != state->mCellOwners.end())
                return ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(owner->second).value();
        return cell.mOwner;
    }

    bool World::Game::setCellOwner(World& gameWorld, const ESM::FormKey& key, const ESM::FormKey& owner)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
            return false;
        const auto* cell = gameWorld.mStore.search<ESM4::Cell>(key);
        const auto* npc = gameWorld.mStore.search<ESM4::Npc>(owner);
        const auto* faction = gameWorld.mStore.search<ESM4::Faction>(owner);
        if (!cell || (cell->mFlags & ESM4::Rec_Deleted) || !owner.isContent()
            || ((!npc || (npc->mFlags & ESM4::Rec_Deleted))
                && (!faction || (faction->mFlags & ESM4::Rec_Deleted))))
            return false;
        if (pendingSnapshot(gameWorld))
            throw std::logic_error("Cannot change cell ownership during runtime restoration");
        gameWorld.ensureActiveSnapshot();
        auto& owners = activeSnapshot(gameWorld)->mCellOwners;
        if (owners.size() >= ESM4::sMaximumCollectionSize && !owners.contains(key))
            throw std::length_error("Native cell owner overrides exceed the collection limit");
        owners.insert_or_assign(key, owner);
        return true;
    }

    namespace
    {
        const ESM4::Npc& nativePlayerBase(const ESMStore& store)
        {
            std::set<ESM::FormId> seen;
            for (const auto& entry : store.get<ESM4::Npc>())
            {
                if (!seen.insert(entry.mId).second) continue;
                const auto* winning = store.get<ESM4::Npc>().search(entry.mId);
                if (winning && Misc::StringUtils::ciEqual(winning->mEditorId, "Player"))
                    return *winning;
            }
            throw std::invalid_argument("native CELL claim cannot resolve the Player NPC base");
        }
    }

    const ESM4::Npc& oblivionPlayerBase(const ESMStore& store)
    { return nativePlayerBase(store); }

    bool oblivionItemIsStolen(const World& world, const ConstPtr& item)
    {
        const auto& ref = item.getCellRef();
        const auto owner = ref.getOwner();
        // Initial inventory fill uses the shared Player record as the owner.
        // After a native reload these same personal stacks have no owner.
        if (owner.empty() || owner == ESM::RefId::stringRefId("Player"))
            return false;
        const auto& store = world.getStore();
        if (const auto* faction = store.get<ESM4::Faction>().search(owner))
        {
            const int rank = World::Game::getFactionRank(world, ESM::FormKey::dynamic("player", 1), faction->mFormKey);
            return rank < 0 || rank < ref.getNativeOwnershipRank().value_or(0);
        }
        if (const auto* npc = store.get<ESM4::Npc>().search(owner))
        {
            if (Misc::StringUtils::ciEqual(npc->mEditorId, "Player"))
                return false;
            const auto* setting = store.get<ESM4::GlobalVariable>().search(ref.getNativeOwnershipGlobal());
            return ownershipPermission(world, setting).value_or(0) == 0;
        }
        return true;
    }

    ESM::FormId oblivionBipedReferenceOwner(World& world, const ConstPtr& reference)
    {
        if (world.getGameProfile() != ESM::GameProfile::Oblivion || reference.isEmpty()
            || (reference.getType() != ESM::REC_ARMO4 && reference.getType() != ESM::REC_CLOT4)
            || !reference.getCellRef().getNativeReference())
            throw std::invalid_argument("native reference owner requires a TES4 REFR");
        const auto& store = world.getStore();
        const auto ownerId = [&](const ESM::RefId& owner) -> ESM::FormId {
            if (owner.empty()) return {};
            const auto* id = owner.getIf<ESM::FormId>();
            if (!id || !store.hasEsm4ContentRecord(owner))
                throw std::invalid_argument("native reference owner is unresolved");
            return *id;
        };
        std::array<ESM::FormId,3> owners{};
        owners[0] = ownerId(reference.getCellRef().getOwner());
        const auto* placed = reference.getCellRef().getNativeReference();
        if (owners[0].isZeroOrUnset() && !placed->mDoor.destDoor.isZeroOrUnset())
        {
            const auto destination = world.getWorldModel().getPtr(placed->mDoor.destDoor);
            if (!destination.isEmpty())
                owners[1] = ownerId(destination.getCellRef().getOwner());
            else if (const auto* base = store.get<ESM4::Reference>().search(placed->mDoor.destDoor))
                owners[1] = ownerId(ESM::RefId(base->mOwner));
            else
                throw std::invalid_argument("native teleport ownership destination is unresolved");
        }
        if (owners[0].isZeroOrUnset() && owners[1].isZeroOrUnset() && reference.isInCell())
        {
            const auto* cell = store.get<ESM4::Cell>().search(reference.getCell()->getCell()->getId());
            if (!cell) throw std::invalid_argument("native reference ownership cell is unresolved");
            owners[2] = ownerId(ESM::RefId(MWWorld::Game::getCellOwner(world, *cell)));
        }
        const auto layer = ESM4::ownershipOwnerLayer(ESM4::OwnershipReferenceKind::Other,
            {!owners[0].isZeroOrUnset(), !owners[1].isZeroOrUnset(), !owners[2].isZeroOrUnset()});
        return layer ? owners[*layer] : ESM::FormId{};
    }

    bool oblivionActorHasCellOwnershipClaim(World& world, const Ptr& actor, const CellStore& target)
    {
        if (world.getGameProfile() != ESM::GameProfile::Oblivion || actor.isEmpty()
            || !target.getCell()->isEsm4() || !world.getWorldModel().ownsCell(target))
            throw std::invalid_argument("native CELL claim requires its World, actor and managed TES4 cell");
        const auto& store = world.getStore();
        const auto* cell = store.get<ESM4::Cell>().search(target.getCell()->getId());
        const auto cellKey = store.get<ESM4::Cell>().findFormKey(target.getCell()->getId());
        if (!cell || !cellKey || !cellKey->isContent()
            || *cellKey != target.getCell()->getEsm4().mFormKey)
            throw std::invalid_argument("native CELL claim has an unresolved or stale CELL identity");

        const bool player = actor == world.getPlayerPtr();
        if (!player && (!actor.isInCell() || !world.getWorldModel().ownsCell(*actor.getCell())
            || world.getWorldModel().getPtr(actor.getCellRef().getRefNum()) != actor))
            throw std::invalid_argument("native CELL claim actor is not admitted to this World");
        const ESM4::Npc* base = nullptr;
        if (player) base = &nativePlayerBase(store);
        else if (actor.getType() == ESM::REC_NPC_4)
            base = actor.get<ESM4::Npc>()->mBase;
        else if (actor.getType() == ESM::REC_CREA4)
        {
            const auto* creature = actor.get<ESM4::Creature>()->mBase;
            if (!creature || store.get<ESM4::Creature>().search(creature->mId) != creature)
                throw std::invalid_argument("native CELL claim has an unresolved creature base");
            const auto key = store.get<ESM4::Creature>().findFormKey(creature->mId);
            if (!key || !key->isContent())
                throw std::invalid_argument("native CELL claim has no stable creature base identity");
            // Original TESNPC RTTI gate rejects a valid creature base.
            return false;
        }
        else
            throw std::invalid_argument("native CELL claim requires a native actor or actual Player");
        if (!base || !base->mIsTES4 || store.get<ESM4::Npc>().search(base->mId) != base)
            throw std::invalid_argument("native CELL claim has an unresolved or stale NPC base");
        const auto baseKey = store.get<ESM4::Npc>().findFormKey(base->mId);
        if (!baseKey || !baseKey->isContent())
            throw std::invalid_argument("native CELL claim has no stable NPC base identity");

        const auto ownerId = MWWorld::Game::getCellOwner(world, *cell);
        if (ownerId.isZeroOrUnset()) return false;
        const ESM::RefId owner(ownerId);
        if (!store.hasEsm4ContentRecord(owner))
            throw std::invalid_argument("native CELL claim has an unresolved owner");
        ESM4::OwnershipClaimInput input{};
        input.mRequiredFactionRank = cell->mOwnershipRank.value_or(-1);
        if (input.mRequiredFactionRank == -1) input.mRequiredFactionRank = 0;
        input.mUseFactionOwnership = true;
        input.mActorFactionRank = -1;
        if (const auto* npcOwner = store.get<ESM4::Npc>().search(owner))
        {
            input.mOwnerKind = ESM4::CrimeOwnerKind::Actor;
            input.mMatchesActorBase = npcOwner->mId == base->mId;
        }
        else if (const auto* faction = store.get<ESM4::Faction>().search(owner))
        {
            input.mOwnerKind = ESM4::CrimeOwnerKind::Faction;
            // Raw bit8 filters Player membership in this exact native query;
            // it is independent of the named Hidden/Evil/SpecialCombat flags.
            if (!player || !(MWWorld::Game::getPlayerFactionFlags(world, faction->mFormKey).value_or(0)
                    & static_cast<std::uint8_t>(ESM4::FactionFlag::PlayerExpelled)))
                for (const auto& membership : MWWorld::Game::getActorFactions(world, *baseKey))
                    if (ESM::FormId::fromUint32(membership.faction) == ownerId)
                    {
                        input.mActorFactionRank = membership.rank;
                        break;
                    }
        }
        else
        {
            // A resolved non-NPC/non-FACT owner has no native claim. An
            // unresolved identity is unsupported data, not this valid branch.
            return false;
        }
        return ESM4::hasOwnershipClaim(input);
    }

    bool oblivionPlayerHasDoorOwnershipClaim(World& world, const ConstPtr& door, const Ptr& actor)
    {
        if (world.getGameProfile() != ESM::GameProfile::Oblivion || actor.isEmpty() || actor != world.getPlayerPtr()
            || door.isEmpty() || door.getType() != ESM::REC_DOOR4 || !door.getCellRef().isLocked())
            return false;

        const auto& store = world.getStore();
        const ESM::FormKeyResolver resolver(world.getContentFiles());
        const auto key = [&](const ESM::RefId& id) {
            const auto* form = id.getIf<ESM::FormId>();
            return form ? resolver.toFormKey(*form) : ESM::FormKey{};
        };
        const auto liveLayer = [&](const CellRef& ref) -> ESM4::OwnershipLayer {
            return { key(ref.getOwner()), ref.getNativeOwnershipRank().value_or(-1),
                key(ref.getNativeOwnershipGlobal()) };
        };
        std::array<ESM4::OwnershipLayer, 3> layers{};
        layers[0] = liveLayer(door.getCellRef());
        const auto* reference = door.getCellRef().getNativeReference();
        if (reference && !reference->mDoor.destDoor.isZeroOrUnset())
        {
            const auto* destination = store.get<ESM4::Reference>().search(reference->mDoor.destDoor);
            if (!destination || (destination->mFlags & ESM4::Rec_Deleted))
                return false;
            const Ptr live = world.getWorldModel().getPtr(destination->mId);
            if (!live.isEmpty())
                layers[1] = liveLayer(live.getCellRef());
            else if (const auto* saved = MWWorld::Game::findSavedReference(world, destination->mFormKey))
                layers[1] = { saved->mOwner.value_or(ESM::FormKey{}), saved->mOwnershipRank.value_or(-1),
                    saved->mOwnershipGlobal };
            else
                layers[1] = { resolver.toFormKey(destination->mOwner), destination->mFactionRank.value_or(-1),
                    resolver.toFormKey(destination->mGlobal) };
        }
        if (door.isInCell() && door.getCell()->getCell()->isEsm4())
        {
            const auto& cell = door.getCell()->getCell()->getEsm4();
            layers[2] = { resolver.toFormKey(MWWorld::Game::getCellOwner(world, cell)), cell.mOwnershipRank.value_or(-1),
                resolver.toFormKey(cell.mGlobal) };
        }

        // Use faction ownership when claiming the reference.
        const auto ownership = ESM4::resolveOwnership(ESM4::OwnershipReferenceKind::Door, layers);
        if (const auto* faction = store.search<ESM4::Faction>(ownership.mOwner);
            faction && !(faction->mFlags & ESM4::Rec_Deleted))
        {
            const auto playerKey = ESM::FormKey::dynamic("player", 1);
            return ESM4::hasOwnershipClaim({ ESM4::CrimeOwnerKind::Faction, false, std::nullopt,
                MWWorld::Game::getFactionRank(world, playerKey, ownership.mOwner),
                ownership.mRank, true });
        }
        if (const auto* owner = store.search<ESM4::Npc>(ownership.mOwner);
            owner && !(owner->mFlags & ESM4::Rec_Deleted))
        {
            const auto global = ownershipPermission(world, store.search<ESM4::GlobalVariable>(ownership.mGlobal));
            return ESM4::hasOwnershipClaim({ ESM4::CrimeOwnerKind::Actor, owner->mId == oblivionPlayerBase(store).mId,
                global, -1, ownership.mRank, true });
        }
        return false;
    }

    std::optional<bool> oblivionActorTrespassing(World& world, const Ptr& actor,
        const ESM::FormKey& baseKey, const ESM::FormKey& cellKey)
    {
        const auto& store = world.getStore();
        const bool player = !actor.isEmpty() && actor == world.getPlayerPtr();
        const auto* npc = player ? &oblivionPlayerBase(store)
            : !actor.isEmpty() && actor.getType() == ESM::REC_NPC_4
            ? actor.get<ESM4::Npc>()->mBase : store.search<ESM4::Npc>(baseKey);
        if (!npc)
            return false; // Original creature virtual354 is false.
        if (cellKey.isNull())
            return false;
        const auto* cell = store.search<ESM4::Cell>(cellKey);
        if (!cell)
            return std::nullopt;
        ESM4::CellTrespassInput input{};
        input.mActorIsNpc = true;
        const ESM::RefId classId = player ? actor.get<ESM::NPC>()->mBase->mClass : ESM::RefId(npc->mClass);
        const auto* classForm = classId.getIf<ESM::FormId>();
        const auto* cls = classForm ? store.search<ESM4::Class>(
            ESM::FormKeyResolver(world.getContentFiles()).toFormKey(*classForm)) : nullptr;
        input.mActorIsGuard = cls && (cls->mData.mFlags & 2u);
        input.mCellFlags = static_cast<std::uint8_t>(MWWorld::Game::getCellFlags(world, *cell));
        input.mRequiredRank = cell->mOwnershipRank.value_or(-1);
        input.mActorFactionRank = -1;
        input.mHasPermissionGlobal = !cell->mGlobal.isZeroOrUnset();
        if (input.mHasPermissionGlobal && !store.get<ESM4::GlobalVariable>().search(ESM::RefId(cell->mGlobal)))
            return std::nullopt;
        const auto ownerId = MWWorld::Game::getCellOwner(world, *cell);
        if (!ownerId.isZeroOrUnset())
        {
            const ESM::RefId owner(ownerId);
            if (!store.hasEsm4ContentRecord(owner))
                return std::nullopt;
            if (const auto* ownerNpc = store.get<ESM4::Npc>().search(owner))
            {
                input.mOwnerKind = ESM4::CrimeOwnerKind::Actor;
                input.mMatchesActorBase = ownerNpc->mId == npc->mId;
            }
            else if (const auto* faction = store.get<ESM4::Faction>().search(owner))
            {
                input.mOwnerKind = ESM4::CrimeOwnerKind::Faction;
                if (!player || !(MWWorld::Game::getPlayerFactionFlags(world, faction->mFormKey).value_or(0)
                        & static_cast<std::uint8_t>(ESM4::FactionFlag::PlayerExpelled)))
                    for (const auto& membership : MWWorld::Game::getActorFactions(world, player
                        ? MWWorld::Game::getReferenceBaseKey(world, ESM::FormKey::dynamic("player", 1)).value_or(ESM::FormKey{})
                        : baseKey))
                        if (ESM::FormId::fromUint32(membership.faction) == ownerId)
                        {
                            input.mActorFactionRank = membership.rank;
                            break;
                        }
            }
        }
        return ESM4::cellTreatsActorAsTrespasser(input);
    }

    bool oblivionPlayerHasDoorExitPermission(World& world, const ConstPtr& door, const Ptr& actor)
    {
        if (world.getGameProfile() != ESM::GameProfile::Oblivion
            || actor.isEmpty() || actor != world.getPlayerPtr() || door.isEmpty()
            || door.getType() != ESM::REC_DOOR4 || !door.getCellRef().isLocked()
            || !door.getCellRef().getTeleport())
            return false;
        if (!door.isInCell() || !world.getWorldModel().ownsCell(*door.getCell()))
            throw std::invalid_argument("native Player exit has no managed door cell");
        if (!actor.isInCell() || !world.getWorldModel().ownsCell(*actor.getCell()))
            throw std::invalid_argument("native Player exit has no managed current cell");
        const auto* source = actor.getCell()->getCell();
        if (!source->isEsm4())
            throw std::invalid_argument("native Player exit requires a TES4 current cell");
        const auto trespass = oblivionActorTrespassing(world, actor, {}, source->getEsm4().mFormKey);
        if (!trespass)
            throw std::invalid_argument("native Player exit cannot resolve current trespass");
        if (!*trespass) return false;
        if (static_cast<std::uint8_t>(door.getCellRef().getLockLevel()) == ESM4::KeyOnlyLockLevel) return false;
        const auto* reference = door.getCellRef().getNativeReference();
        if (!reference || reference->mDoor.destDoor.isZeroOrUnset())
            throw std::invalid_argument("native Player exit has no teleport reference");
        const auto& store = world.getStore();
        const auto* destination = store.get<ESM4::Reference>().searchStatic(reference->mDoor.destDoor);
        if (!destination)
            throw std::invalid_argument("native Player exit destination reference is unresolved");
        const auto* cell = store.get<ESM4::Cell>().search(destination->mParent);
        if (!cell)
            throw std::invalid_argument("native Player exit destination cell is unresolved");
        // isLocked means the native lock extra exists, including a script-added lock.
        return ESM4::playerHasTrespassExitExemption({*trespass, true, true,
            static_cast<std::uint8_t>(door.getCellRef().getLockLevel()), true,
            static_cast<std::uint8_t>(MWWorld::Game::getCellFlags(world, *cell))});
    }

}

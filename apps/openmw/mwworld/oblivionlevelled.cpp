#include "oblivionlevelled.hpp"
#include "esmstore.hpp"
#include "oblivionprofileservices.hpp"
#include <components/esm4/levelledlist.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadlvli.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/runtimestate.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <array>
#include <functional>
#include <limits>
#include <map>
#include <set>

namespace MWWorld
{
    namespace
    {
        enum class ActorType { Npc, Creature };

        template <class Id>
        std::optional<ActorType> actorType(const ESMStore& store, const Id& id)
        {
            if (const auto* npc = store.get<ESM4::Npc>().search(id); npc && !(npc->mFlags & ESM4::Rec_Deleted))
                return ActorType::Npc;
            if (const auto* creature = store.get<ESM4::Creature>().search(id);
                creature && !(creature->mFlags & ESM4::Rec_Deleted))
                return ActorType::Creature;
            return std::nullopt;
        }

        std::uint16_t checkedLevel(int level)
        {
            if (level < 1 || level > 32767) throw std::invalid_argument("native leveled selection level out of range");
            return level;
        }
        std::uint16_t difference(const ESMStore& store, bool actors)
        {
            const char* name = actors ? "iLevCreaLevelDifferenceMax" : "iLevItemLevelDifferenceMax";
            for (const auto& row : store.get<ESM4::GameSetting>())
                if (Misc::StringUtils::ciEqual(row.mEditorId, name))
                {
                    const auto* winning = store.get<ESM4::GameSetting>().search(row.mId);
                    const auto* value = winning ? std::get_if<std::int32_t>(&winning->mData) : nullptr;
                    if (!value || *value < 0 || *value > 32767)
                        throw std::invalid_argument("invalid native leveled maximum difference setting");
                    return *value;
                }
            return 8; // Original compiled defaults; installed winning GMST takes precedence.
        }
        template<class List>
        std::optional<std::size_t> draw(const List& list, int level, int maxDifference,
            bool container, Misc::Rng::Generator& random)
        {
            const int chance = list.chanceNone();
            if (chance < 0 || chance > 100) throw std::invalid_argument("invalid native leveled chance-none");
            if (chance && Misc::Rng::roll0to99(random) < chance) return {};
            const auto flags = list.calcAllLvlLessThanPlayer() ? 1 : 0;
            const auto pool = ESM4::levelledEntryPool(list.mLvlObject, checkedLevel(level), flags, maxDifference, container);
            if (pool.empty()) return {};
            return pool[Misc::Rng::rollDice(pool.size(), random)];
        }
        int multiply(int first, int second)
        {
            if (first < 0 || second < 0 || (second && first > std::numeric_limits<int>::max() / second))
                throw std::overflow_error("native leveled inventory count overflow");
            return first * second;
        }
        struct Recursion
        {
            std::set<ESM::FormId>& mPath;
            ESM::FormId mId;
            Recursion(std::set<ESM::FormId>& path, ESM::FormId id) : mPath(path), mId(id)
            {
                if (path.size() >= 32 || !path.insert(id).second)
                    throw std::invalid_argument("cyclic or excessive native leveled-list nesting");
            }
            ~Recursion() { mPath.erase(mId); }
        };
    }

    std::vector<ESM4::InventoryItem> expandOblivionLevelledItems(const ESMStore& store,
        const std::vector<ESM4::InventoryItem>& items, int level, Misc::Rng::Generator& random)
    {
        checkedLevel(level);
        const auto maxDifference = difference(store, false);
        std::set<ESM::FormId> path;
        using Counts = std::map<ESM::FormId, int>;
        std::function<Counts(ESM::FormId, int)> expand = [&](ESM::FormId id, int count) -> Counts {
            if (count == 0) return {};
            const auto* list = store.get<ESM4::LevelledItem>().search(id);
            if (!list)
            {
                if (!OblivionProfileServices::itemDefinition(store, ESM::RefId(id)))
                    throw std::invalid_argument("native leveled inventory leaf is not a supported item");
                return {{id, count}};
            }
            Recursion guard(path, id);
            Counts result;
            const bool each = list->calcEachItemInCount();
            // Without EachInCount, expand the selected subtree once and multiply
            // the result. Multiplying its input would incorrectly repeat child rolls.
            const int rolls = each ? count : 1;
            if (rolls > 100000) throw std::invalid_argument("excessive native leveled draw count");
            for (int i = 0; i < rolls; ++i)
                if (const auto selected = draw(*list, level, maxDifference, true, random))
                {
                    const auto& entry = list->mLvlObject[*selected];
                    for (const auto& [item, quantity] : expand(ESM::FormId::fromUint32(entry.item), entry.count))
                    {
                        const int added = multiply(quantity, each ? 1 : count);
                        if (result[item] > std::numeric_limits<int>::max() - added)
                            throw std::overflow_error("native leveled inventory sum overflow");
                        result[item] += added;
                    }
                }
            return result;
        };
        std::vector<ESM4::InventoryItem> result;
        for (const auto& item : items)
        {
            const auto id = ESM::FormId::fromUint32(item.item);
            // Preserve replenishing-stock intent on direct CNTOs. Generated
            // list contents are concrete quantities, persisted by inventory authority.
            if (!store.get<ESM4::LevelledItem>().search(id)) { result.push_back(item); continue; }
            for (const auto& [base, count] : expand(id, ESM4::inventoryItemCount(item)))
                result.push_back({base.toUint32(), count});
        }
        return result;
    }

    void restoreLegacyOblivionLevelledEquipment(
        const ESMStore& store, const ESM::FormKeyResolver& resolver, ESM4::RuntimeState& state)
    {
        // Through v90, NPC construction skipped TES4 LVLI records. Some saves
        // were rewritten with a newer version before the stock repair ran.
        const bool originalLegacySave = state.mVersion < 91;
        const auto xeddefenKnight = ESM::FormKey::content("Oblivion.esm", 0x045512);
        const auto xeddefenWimpyKnight = ESM::FormKey::content("Oblivion.esm", 0x079aa9);
        const auto felles = ESM::FormKey::content("Oblivion.esm", 0x010365);
        const auto fales = ESM::FormKey::content("Oblivion.esm", 0x010355);
        const auto endOfOrder = ESM::FormKey::content("Oblivion.esm", 0x015641);
        const auto battle = std::ranges::find(state.mQuests, endOfOrder, &ESM4::RuntimeQuestState::mQuest);
        const bool beforePalaceBattle = battle == state.mQuests.end() || battle->mStage < 10;
        // Both courts' captains, messengers, guards, bodyguards and officers,
        // plus the placed Knights. The old save can contain their direct CNTOs.
        constexpr std::array palaceBases{ 0x01a78eu, 0x01a790u, 0x01a792u, 0x01a795u, 0x01a7a3u, 0x01a7a7u,
            0x01a7edu, 0x01ac8cu, 0x01ac8du, 0x01ac8eu, 0x01ac8fu, 0x01ac90u, 0x01ac91u };
        const auto dementiaRitual = ESM::FormKey::content("Oblivion.esm", 0x0135ec);
        const auto ritual = std::ranges::find(state.mQuests, dementiaRitual, &ESM4::RuntimeQuestState::mQuest);
        const bool beforeDementiaSuccession = ritual == state.mQuests.end() || ritual->mStage < 200;
        // Placed Seducers in Xirethard and its Depths can retain arrows or an equipped helmet.
        constexpr std::array xirethardGuards{ 0x07e20bu, 0x07e20cu, 0x07e210u, 0x07e225u, 0x07e226u, 0x07e230u,
            0x07e3d8u, 0x07e3d9u, 0x07e3dau, 0x07ea4eu, 0x07ea4fu, 0x07ec03u, 0x07ec05u };
        // A rewritten sewer-exit save can retain Staada's direct sword without
        // the guaranteed armor list. Only repair her untouched prison stock.
        const auto army = ESM::FormKey::content("Oblivion.esm", 0x01354b);
        const auto rescue = std::ranges::find(state.mQuests, army, &ESM4::RuntimeQuestState::mQuest);
        const bool beforeRescue = rescue == state.mQuests.end() || rescue->mStage < 35;
        const auto staada = ESM::FormKey::content("Oblivion.esm", 0x016b8f);
        const auto staadaBase = ESM::FormKey::content("Oblivion.esm", 0x016b8e);
        const auto prison = ESM::FormKey::content("Oblivion.esm", 0x010358);
        const auto sword = ESM::FormKey::content("Oblivion.esm", 0x017d2f);
        const auto savedLevel = state.mPlayer.mActorValues.find("level");
        const double level = savedLevel == state.mPlayer.mActorValues.end() ? 1. : savedLevel->second;
        if (!(level >= 1. && level <= 32767.))
            return; // Let standard save admission validate the level.

        std::set<ESM::FormKey> dead;
        for (const auto& life : state.mNativeActorLife)
            if (life.mPhase == ESM4::ActorLifePhase::Dead)
                dead.insert(life.mActor);

        for (auto& reference : state.mReferences)
        {
            if (!reference.mKey.isContent() || reference.mDeleted || dead.contains(reference.mKey))
                continue;
            const bool palace = beforePalaceBattle && reference.mKey.mNamespace == endOfOrder.mNamespace
                && reference.mBase.isContent() && reference.mBase.mNamespace == endOfOrder.mNamespace
                && std::ranges::find(palaceBases, reference.mBase.mValue) != palaceBases.end();
            const bool xirethard = beforeDementiaSuccession && reference.mKey.mNamespace == dementiaRitual.mNamespace
                && std::ranges::find(xirethardGuards, reference.mKey.mValue) != xirethardGuards.end();
            const bool xeddefen = state.mVersion < 130 && reference.mKey.mNamespace == xeddefenKnight.mNamespace
                && (reference.mBase == xeddefenKnight || reference.mBase == xeddefenWimpyKnight)
                && (reference.mCell == felles || reference.mCell == fales) && reference.mInventory.empty();
            const bool captive = beforeRescue && reference.mKey == staada && reference.mBase == staadaBase
                && reference.mCell == prison && reference.mInventory.size() == 1
                && reference.mInventory.front().mBase == sword && reference.mInventory.front().mCount == 1
                && reference.mInventory.front().mEquippedSlots == 0;
            if (!originalLegacySave && !palace && !xirethard && !xeddefen && !captive)
                continue;
            const auto oldDeath = reference.mCustomState.find("obscript.dead");
            if (oldDeath != reference.mCustomState.end()
                && std::get_if<bool>(&oldDeath->second) && std::get<bool>(oldDeath->second))
                continue;
            const auto* npc = store.search<ESM4::Npc>(reference.mBase);
            if (!npc || !npc->mIsTES4 || (npc->mFlags & ESM4::Rec_Deleted))
                continue;

            if ((palace || xirethard || captive) && !originalLegacySave
                && std::ranges::any_of(reference.mInventory, [&](const auto& entry) {
                    const auto id = resolver.toFormId(entry.mBase);
                    return (palace && entry.mEquippedSlots != 0) || !id
                        || std::ranges::none_of(npc->mInventory,
                            [&](const auto& item) { return item.item == id->toUint32(); });
                }))
                continue; // The carried-forward inventory contains only direct stock.

            std::vector<ESM4::InventoryItem> lists;
            for (const auto& item : npc->mInventory)
                if (item.count > 0 && store.get<ESM4::LevelledItem>().search(ESM::FormId::fromUint32(item.item)))
                    lists.push_back(item);
            if (lists.empty())
                continue;

            // Save admission may be retried. A reference-local draw avoids
            // consuming the live world's RNG before the save is accepted.
            Misc::Rng::Generator random(reference.mKey.mValue);
            const auto items = expandOblivionLevelledItems(store, lists, static_cast<int>(level), random);
            auto stock = OblivionProfileServices::authoredInventory(store, resolver, items, true);
            std::uint32_t occupied = 0;
            for (const auto& item : reference.mInventory)
                occupied |= item.mEquippedSlots;
            for (auto& item : stock)
            {
                const auto id = resolver.toFormId(item.mBase);
                const auto definition = id ? OblivionProfileServices::itemDefinition(store, ESM::RefId(*id))
                                           : std::nullopt;
                if (!definition || !definition->mSlots)
                    continue;
                const auto existing = std::ranges::find(reference.mInventory, item.mBase, &ESM4::RuntimeInventoryItem::mBase);
                if (existing != reference.mInventory.end())
                {
                    if (xirethard && definition->mType == ESM4::InventoryItemType::Ammunition)
                    {
                        const auto direct = std::ranges::find(npc->mInventory, id->toUint32(), &ESM4::InventoryItem::item);
                        if (direct != npc->mInventory.end() && existing->mCount == ESM4::inventoryItemCount(*direct)
                            && existing->mCount <= std::numeric_limits<int>::max() - item.mCount)
                            existing->mCount += item.mCount;
                    }
                    continue;
                }
                if (definition->mType == ESM4::InventoryItemType::Weapon || (item.mEquippedSlots & occupied))
                    item.mEquippedSlots = 0;
                occupied |= item.mEquippedSlots;
                reference.mInventory.push_back(std::move(item));
            }
        }
    }

    bool supportsOblivionLevelledActor(const ESMStore& store, const ESM::FormKey& key, int level, bool allowRootTemplate, bool allowRootScript)
    {
        checkedLevel(level);
        const auto* root = store.get<ESM4::LevelledCreature>().search(key);
        if (!root) return false;
        std::optional<ActorType> requiredType;
        if (!root->mTemplate.isZeroOrUnset())
        {
            if (!allowRootTemplate) return false;
            requiredType = actorType(store, root->mTemplate);
            if (!requiredType) return false;
        }
        const auto maxDifference = difference(store, true);
        std::set<ESM::FormId> path;
        std::function<bool(const ESM4::LevelledCreature&)> supported = [&](const ESM4::LevelledCreature& list) {
            Recursion guard(path, list.mId);
            // The spawn owns the root template. A nested list can repeat it
            // (e.g. the Gnarl branch of SE14) without changing that owner.
            if ((!list.mScriptId.isZeroOrUnset() && !(allowRootScript && &list == root))
                || (!list.mTemplate.isZeroOrUnset() && list.mTemplate != root->mTemplate)) return false;
            if (list.chanceNone() == 100) return true;
            const auto pool = ESM4::levelledEntryPool(list.mLvlObject, checkedLevel(level),
                list.calcAllLvlLessThanPlayer() ? 1 : 0, maxDifference, true);
            for (const auto i : pool)
            {
                const auto& entry = list.mLvlObject[i];
                // Original004AFD80 consumes a container result and creates its
                // quantity of actors. Multiple child identities need a separate
                // saved spawn-group owner; do not partially roll such a list.
                if (entry.count != 1) return false;
                const auto id = ESM::FormId::fromUint32(entry.item);
                if (const auto* nested = store.get<ESM4::LevelledCreature>().search(id))
                { if (!supported(*nested)) return false; }
                else
                {
                    const auto leafType = actorType(store, id);
                    if (!leafType || (requiredType && leafType != requiredType)) return false;
                }
            }
            return true;
        };
        return supported(*root);
    }

    std::optional<ESM::FormId> selectOblivionLevelledActor(const ESMStore& store,
        const ESM::FormKey& key, int level, Misc::Rng::Generator& random)
    {
        checkedLevel(level);
        const auto maxDifference = difference(store, true);
        std::set<ESM::FormId> path;
        std::function<std::optional<ESM::FormId>(const ESM4::LevelledCreature&)> select =
            [&](const ESM4::LevelledCreature& list) -> std::optional<ESM::FormId> {
                Recursion guard(path, list.mId);
                if (const auto selected = draw(list, level, maxDifference, true, random))
                {
                    const auto& entry = list.mLvlObject[*selected];
                    if (entry.count != 1) throw std::invalid_argument("native actor placement requires one actor per entry");
                    const auto id = ESM::FormId::fromUint32(entry.item);
                    if (const auto* nested = store.get<ESM4::LevelledCreature>().search(id)) return select(*nested);
                    if (!store.get<ESM4::Npc>().search(id) && !store.get<ESM4::Creature>().search(id))
                        throw std::invalid_argument("native leveled actor leaf has no actor definition");
                    return id;
                }
                return {};
            };
        const auto* list = store.get<ESM4::LevelledCreature>().search(key);
        if (!list) throw std::invalid_argument("missing native leveled actor list");
        return select(*list);
    }

    bool oblivionLevelledActorContains(const ESMStore& store, const ESM::FormKey& reference,
        const ESM::FormKey& base, std::optional<int> level)
    {
        const auto* placed = store.get<ESM4::Reference>().search(reference);
        return placed && oblivionLevelledActorListContains(store, placed->mBaseKey, base, level);
    }

    bool oblivionLevelledActorListContains(const ESMStore& store, const ESM::FormKey& key,
        const ESM::FormKey& base, std::optional<int> level)
    {
        const auto* root = store.get<ESM4::LevelledCreature>().search(key);
        if (!root) return false;
        const auto leafType = actorType(store, base);
        if (!leafType || (!root->mTemplate.isZeroOrUnset() && leafType != actorType(store, root->mTemplate)))
            return false;
        const auto maxDifference = level ? difference(store, true) : 0;
        std::set<ESM::FormId> path;
        std::function<bool(const ESM4::LevelledCreature&)> contains = [&](const ESM4::LevelledCreature& list) {
            Recursion guard(path, list.mId);
            if (list.chanceNone() == 100) return false;
            std::vector<std::size_t> pool;
            if (level) pool = ESM4::levelledEntryPool(list.mLvlObject, checkedLevel(*level),
                list.calcAllLvlLessThanPlayer() ? 1 : 0, maxDifference, true);
            else for (std::size_t i = 0; i < list.mLvlObject.size(); ++i) pool.push_back(i);
            for (const auto i : pool)
            {
                const auto& entry = list.mLvlObject[i];
                if (entry.count != 1) continue;
                const auto id = ESM::FormId::fromUint32(entry.item);
                if (const auto* nested = store.get<ESM4::LevelledCreature>().search(id))
                { if (contains(*nested)) return true; }
                else if (const auto* npc = store.get<ESM4::Npc>().search(id); npc && npc->mFormKey == base) return true;
                else if (const auto* creature = store.get<ESM4::Creature>().search(id); creature && creature->mFormKey == base) return true;
            }
            return false;
        };
        return contains(*root);
    }

    bool isUnresolvedOblivionLevelledPlacement(const ESMStore& store, const ESM4::RuntimeReferenceState& reference)
    {
        const auto* placed = store.get<ESM4::Reference>().search(reference.mKey);
        return placed && placed->mBaseKey == reference.mBase
            && store.get<ESM4::LevelledCreature>().search(placed->mBaseObj)
            && !reference.mCustomState.contains("native.levelled_actor.level");
    }

    bool validateOblivionLevelledActor(const ESMStore& store, const ESM4::RuntimeReferenceState& reference)
    {
        if (reference.mCustomState.contains("native.levelled_actor.inventory_pending"))
            throw std::invalid_argument("native leveled actor inventory has not finished construction");
        const auto marker = reference.mCustomState.find("native.levelled_actor.level");
        const auto empty = reference.mCustomState.find("native.levelled_actor.empty");
        if (marker == reference.mCustomState.end() && empty == reference.mCustomState.end()) return false;
        const auto* level = marker == reference.mCustomState.end() ? nullptr : std::get_if<std::int64_t>(&marker->second);
        const auto* isEmpty = empty == reference.mCustomState.end() ? nullptr : std::get_if<bool>(&empty->second);
        const auto* placed = store.get<ESM4::Reference>().search(reference.mKey);
        const auto* list = placed ? store.get<ESM4::LevelledCreature>().search(placed->mBaseObj) : nullptr;
        if (!level || !isEmpty || *level < 1 || *level > 32767 || !list)
            throw std::invalid_argument("invalid saved native leveled actor selection");
        if (*isEmpty)
        {
            // Empty draws keep the original list base and have no actor authority.
            if (reference.mBase != placed->mBaseKey || !reference.mInventory.empty() || reference.mActorDrawState)
                throw std::invalid_argument("saved empty leveled actor has live actor state");
            std::set<ESM::FormId> path;
            const auto maxDifference = difference(store, true);
            std::function<bool(const ESM4::LevelledCreature&)> canBeEmpty = [&](const ESM4::LevelledCreature& current) {
                Recursion guard(path, current.mId);
                if (current.chanceNone() > 0) return true;
                const auto pool = ESM4::levelledEntryPool(current.mLvlObject, checkedLevel(*level),
                    current.calcAllLvlLessThanPlayer() ? 1 : 0, maxDifference, true);
                if (pool.empty()) return true;
                for (const auto index : pool)
                    if (const auto* nested = store.get<ESM4::LevelledCreature>().search(
                            ESM::FormId::fromUint32(current.mLvlObject[index].item)); nested && canBeEmpty(*nested)) return true;
                return false;
            };
            if (!canBeEmpty(*list))
                throw std::invalid_argument("saved empty leveled draw is impossible for its original list");
        }
        else if (!oblivionLevelledActorContains(store, reference.mKey, reference.mBase, *level))
            throw std::invalid_argument("saved leveled actor is not eligible in its winning original list");
        return true;
    }
}

#include <games/oblivion/world/combatservice.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include "oblivioncombat.hpp"
#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/factionrules.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadfact.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/playermiscstats.hpp>
#include <components/esm4/referenceflags.hpp>
#include <components/esm4/runtimereferences.hpp>
#include <games/oblivion/state/runtimestate.hpp>

#include <algorithm>
#include <limits>
#include <set>

namespace MWWorld
{
    std::optional<std::int32_t> World::getOblivionDisposition(
        const ESM::FormKey& actor, const ESM::FormKey& target) const
    {
        return getOblivionDispositionWithModifier(actor, target, std::nullopt);
    }

    std::optional<std::int32_t> World::getOblivionDispositionWithModifier(
        const ESM::FormKey& actor, const ESM::FormKey& target, std::optional<std::int32_t> modifierOverride) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(*this))
            return std::nullopt;
        const auto source = ESM4::runtimeReferenceKey(actor);
        const auto destination = ESM4::runtimeReferenceKey(target);
        const auto sourceBase = getOblivionReferenceBaseKey(source);
        const auto targetBase = getOblivionReferenceBaseKey(destination);
        if (!sourceBase || !targetBase)
            return std::nullopt;
        const auto* sourceNpc = mStore.search<ESM4::Npc>(*sourceBase);
        const auto* sourceCreature = mStore.search<ESM4::Creature>(*sourceBase);
        const auto* targetNpc = mStore.search<ESM4::Npc>(*targetBase);
        const auto* targetCreature = mStore.search<ESM4::Creature>(*targetBase);
        if ((!sourceNpc && !sourceCreature) || (!targetNpc && !targetCreature))
            return std::nullopt;
        const ESM::FormKeyResolver resolver(mContentFiles);
        const auto resident = [&](const ESM::FormKey& key) {
            if (key == ESM::FormKey::dynamic("player", 1))
                return const_cast<World*>(this)->getPlayerPtr();
            if (key.isDynamic()) return mWorldModel.getDynamicNativePtr(key);
            const auto id = resolver.toFormId(key);
            return id ? mWorldModel.getPtr(*id) : Ptr{};
        };
        const auto saved = [&](const ESM::FormKey& key) -> const ESM4::RuntimeReferenceState* {
            return findOblivionSavedReference(key);
        };
        ESM::FormKey owner;
        const auto sourcePtr = resident(source);
        if (!sourcePtr.isEmpty())
        {
            const auto ownerId = sourcePtr.getCellRef().getOwner();
            if (const auto* id = ownerId.getIf<ESM::FormId>())
                owner = resolver.toFormKey(*id);
        }
        else if (const auto* reference = saved(source); reference && reference->mOwner)
            owner = *reference->mOwner;
        else if (const auto* placed = mStore.search<ESM4::ActorCharacter>(source))
            owner = resolver.toFormKey(placed->mOwner);
        else if (const auto* creaturePlaced = mStore.search<ESM4::ActorCreature>(source))
            owner = resolver.toFormKey(creaturePlaced->mOwner);
        if (!owner.isNull() && owner == *targetBase && mStore.search<ESM4::Npc>(owner))
            return 100;
        // Creature ownership/current-process targets select a different base
        // context in 5EA800. Do not substitute the creature's ordinary inputs.
        // Those live contexts need their own verified projection before use.
        if (sourceCreature && (!owner.isNull()
                || (MWMechanics::combatService(*this)->findMeleeState(source)
                    && MWMechanics::combatService(*this)->findMeleeState(source)->mAiIntent)))
            return std::nullopt;
        const auto* sourceValues = MWMechanics::combatService(*this)->findActorValues(source);
        const auto* targetValues = MWMechanics::combatService(*this)->findActorValues(destination);
        if (!sourceValues || !targetValues) return std::nullopt;
        const bool playerTarget = destination == ESM::FormKey::dynamic("player", 1);
        const auto integerValue = [&](const ESM::FormKey& key, std::uint8_t value) {
            return key == ESM::FormKey::dynamic("player", 1)
                ? MWMechanics::combatService(*this)->getPlayerIntegerValue(value)
                : MWMechanics::combatService(*this)->getNonPlayerIntegerValue(key, value, mStore);
        };
        std::optional<ESM4::PlayerReputationState> reputation;
        if (playerTarget)
        {
            reputation = MWMechanics::combatService(*this)->playerReputation();
            if (!reputation) return std::nullopt;
        }
        std::int32_t bounty = 0;
        if (!targetCreature)
        {
            const auto current = MWMechanics::combatService(*this)->crimeBounty(destination);
            if (!current) return std::nullopt;
            bounty = ESM4::convertActorBaseFloat(*current, ESM4::ActorValueConversionMode::Sse);
        }
        const auto targetPtr = resident(destination);
        std::optional<ESM4::ActorDrawState> drawn;
        if (!playerTarget && targetValues->mProcess == ESM4::ActorValueProcess::Low)
            drawn = ESM4::ActorDrawState::Nothing; // LowProcess +304 is 69D990, always false.
        else if (!targetPtr.isEmpty())
        {
            const auto state = targetPtr.getClass().getCreatureStats(targetPtr).getDrawState();
            drawn = state == MWMechanics::DrawState::Weapon ? ESM4::ActorDrawState::Weapon
                : state == MWMechanics::DrawState::Spell ? ESM4::ActorDrawState::Spell : ESM4::ActorDrawState::Nothing;
        }
        else if (const auto* reference = saved(destination))
            drawn = reference->mActorDrawState;
        if (!drawn) return std::nullopt;
        const auto playerBase = getOblivionReferenceBaseKey(ESM::FormKey::dynamic("player", 1));
        const auto race = [&](const ESM::FormKey& key, const ESM4::Npc* npc) -> const ESM4::Race* {
            if (!npc) return nullptr;
            if (getOblivionReferenceBaseKey(key) == playerBase)
            {
                const auto* id = getPlayerConstPtr().get<ESM::NPC>()->mBase->mRace.getIf<ESM::FormId>();
                return id ? mStore.get<ESM4::Race>().search(ESM::RefId(*id)) : nullptr;
            }
            return mStore.get<ESM4::Race>().search(ESM::RefId(npc->mRace));
        };
        std::int32_t raceReaction = 0;
        if (const auto* from = race(source, sourceNpc))
            if (const auto* to = race(destination, targetNpc))
                if (const auto value = from->mDisposition.find(to->mId); value != from->mDisposition.end())
                    raceReaction = value->second;
        const auto sourceFactions = getOblivionReferenceFactions(source);
        const auto targetFactions = getOblivionReferenceFactions(destination);
        std::int32_t sameReaction = 0, otherReaction = 10000, sameRank = -1, otherRank = -1;
        for (const auto& from : sourceFactions)
        {
            const auto fromKey = resolver.toFormKey(ESM::FormId::fromUint32(from.faction));
            const auto* faction = mStore.search<ESM4::Faction>(fromKey);
            if (!faction) return std::nullopt;
            for (const auto& to : targetFactions)
            {
                if (to.rank < 0) continue;
                const auto toKey = resolver.toFormKey(ESM::FormId::fromUint32(to.faction));
                const auto* targetFaction = mStore.search<ESM4::Faction>(toKey);
                if (!targetFaction) return std::nullopt;
                if ((targetFaction->mFactionFlags.value_or(0) & 8) && playerBase == targetBase) continue;
                // FACT loading appends XNAM entries through 67B1E0; the
                // lookup returns the first match, including an explicit zero.
                const auto value = getOblivionFactionReaction(fromKey, toKey).value_or(0);
                if (fromKey == toKey && value > sameReaction)
                {
                    sameReaction = value; sameRank = to.rank;
                }
                else if (value && value < otherReaction)
                {
                    otherReaction = value; otherRank = to.rank;
                }
            }
        }
        const auto factionReaction = sameReaction ? sameReaction : otherReaction == 10000 ? 0 : otherReaction;
        const auto rank = sameReaction ? sameRank : otherReaction == 10000 ? -1 : otherRank;
        std::int32_t modifier = 0;
        if (activeSnapshot(*this))
            if (const auto found = activeSnapshot(*this)->mDispositionModifiers.find({source, destination});
                found != activeSnapshot(*this)->mDispositionModifiers.end()) modifier = found->second;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : mStore.get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(mStore.get<ESM4::GameSetting>().search(record.mId));
        const auto charm = activeSnapshot(*this) ? oblivionCharmModifier(*activeSnapshot(*this), source, destination) : 0;
        const auto totalModifier = std::clamp<std::int64_t>(std::int64_t(modifierOverride.value_or(modifier)) + charm,
            std::numeric_limits<std::int32_t>::min(), std::numeric_limits<std::int32_t>::max());
        const ESM4::DispositionInput input{integerValue(source, 6), integerValue(destination, 6), integerValue(source, 36),
            reputation ? reputation->mFame : 0, reputation ? reputation->mInfamy : 0, bounty,
            raceReaction, factionReaction, rank, *drawn == ESM4::ActorDrawState::Weapon, false, static_cast<std::int32_t>(totalModifier),
            sourceCreature != nullptr};
        return std::clamp(ESM4::dispositionScore(input, ESM4::buildDispositionSettings(settings),
            ESM4::ActorValueConversionMode::Sse), 0, 100);
    }

    std::optional<std::int32_t> World::getOblivionFactionReaction(
        const ESM::FormKey& from, const ESM::FormKey& to) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !from.isContent() || !to.isContent())
            return std::nullopt;
        const auto* source = mStore.get<ESM4::Faction>().searchStatic(from);
        const auto* target = mStore.get<ESM4::Faction>().searchStatic(to);
        if (!source || !target || ((source->mFlags | target->mFlags) & ESM4::Rec_Deleted))
            return std::nullopt;
        if (activeSnapshot(*this))
            if (const auto found = activeSnapshot(*this)->mFactionReactions.find({from, to});
                found != activeSnapshot(*this)->mFactionReactions.end()) return found->second;
        const auto relationship = std::ranges::find(source->mRelationships, to, &ESM4::FactionRelationship::mFaction);
        return relationship == source->mRelationships.end() ? 0 : relationship->mModifier;
    }

    std::optional<bool> World::getOblivionIgnoreFriendlyHits(const ESM::FormKey& reference) const
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(reference);
        if (key.isNull())
            return std::nullopt;
        if (activeSnapshot(*this))
            if (const auto found = activeSnapshot(*this)->mIgnoreFriendlyHits.find(key);
                found != activeSnapshot(*this)->mIgnoreFriendlyHits.end())
                return found->second;
        if (key == ESM::FormKey::dynamic("player", 1))
        {
            if (!mPlayer || const_cast<World*>(this)->getPlayerPtr().isEmpty())
                return std::nullopt;
            const auto* authored = mStore.search<ESM4::ActorCharacter>(
                ESM4::playerReferenceKey());
            return authored && ESM4::ignoresFriendlyHits(authored->mFlags);
        }
        Ptr resident;
        if (key.isDynamic())
            resident = mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(mContentFiles).toFormId(key))
            resident = mWorldModel.getPtr(*id);
        if (!resident.isEmpty())
        {
            if (const auto* actor = resident.getCellRef().getNativeActor())
                return ESM4::ignoresFriendlyHits(actor->mFlags);
            if (const auto* object = resident.getCellRef().getNativeReference())
                return ESM4::ignoresFriendlyHits(object->mFlags);
        }
        if (const auto* actor = mStore.search<ESM4::ActorCharacter>(key))
            return ESM4::ignoresFriendlyHits(actor->mFlags);
        if (const auto* creature = mStore.search<ESM4::ActorCreature>(key))
            return ESM4::ignoresFriendlyHits(creature->mFlags);
        if (const auto* object = mStore.search<ESM4::Reference>(key))
            return ESM4::ignoresFriendlyHits(object->mFlags);
        if (key.isDynamic() && activeSnapshot(*this))
            for (const auto& saved : activeSnapshot(*this)->mReferences)
                if (saved.mKey == key)
                    return false; // New dynamic instances have no authored flag.
        return std::nullopt;
    }
}

#include <games/oblivion/rules/armorslots.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionmagiccaster.hpp"

#include "oblivioncombat.hpp"
#include "oblivioncombatmagic.hpp"
#include "spellrules.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <components/esm4/gamehours.hpp>
#include <components/esm4/loadspel.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/esm/records.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadgmst.hpp>

#include <array>
#include <set>
#include <stdexcept>
#include <vector>

namespace MWMechanics
{
    std::string_view PlayerSpellCast::powerLogName() const
    {
        switch (mPower)
        {
            case Power::Voice: return "Voice of the Emperor";
            case Power::Dementia: return "Blessing of Dementia";
            case Power::Grace: return "Pilgrim's Grace";
            case Power::Star: return "Star of the West";
            case Power::Accession: return "accession summon";
            case Power::Timed: return "greater power";
            case Power::None: return {};
        }
        return {};
    }

    PlayerSpellCast::Result PlayerSpellCast::check(
        int skill, float magicka, bool silenced, bool powerReady, bool godMode) const
    {
        if (silenced)
            return Result::Silenced;
        if (mPower != Power::None && !powerReady)
            return Result::PowerUsed;
        if (mSkill && (mRank > 4 || skill < static_cast<int>(requiredSkill())))
            return Result::Skill;
        if (!godMode && magicka < mCost)
            return Result::Magicka;
        return Result::Ready;
    }

    PlayerSpellCast::Result PlayerSpellCast::check(MWWorld::World& world, const ESM::FormKey& key) const
    {
        const auto* service = combatService(world);
        bool ready = true;
        if (mPower != Power::None)
        {
            const auto time = world.getTimeStamp();
            ready = service->canUsePlayerPower(key, ESM4::elapsedGameHours(time.getDay(), time.getHour()));
        }
        return check(mSkill ? service->getPlayerIntegerValue(mSkill) : 0, service->getPlayerValue(ESM4::AV::Magicka),
            service->getPlayerValue(ESM4::AV::Silence) > 0, ready, world.getGodModeState());
    }

    std::optional<PlayerSpellCast> resolvePlayerScrollCast(const MWWorld::ESMStore& store, const ESM4::Book& scroll)
    {
        PlayerSpellCast result;
        result.mAimed = MWWorld::resolveOblivionScrollProjectile(store, scroll)
            || MWWorld::SpellRules::resolveDeliveredScroll(store, scroll, ESM4::SpellEffect::Target);
        result.mTouch = MWWorld::resolveOblivionTouchMagickaDamageScroll(store, scroll)
            || MWWorld::SpellRules::resolveDeliveredScroll(store, scroll, ESM4::SpellEffect::Touch);
        if (!result.mAimed && !result.mTouch && !MWWorld::supportsOblivionSelfScroll(store, scroll))
            return std::nullopt;
        return result;
    }

    std::optional<PlayerSpellCast> resolvePlayerSpellCast(MWWorld::World& world, const ESM::FormKey& key)
    {
        const auto& store = world.getStore();
        const auto* spell = store.get<ESM4::Spell>().search(key);
        PlayerSpellCast result;
        if (spell && spell->mData)
        {
            const bool open = MWWorld::resolveOblivionOpenSpell(store, *spell).has_value();
            const bool target = open || MWWorld::resolveOblivionTargetSpellDamage(store, *spell).has_value();
            const bool charmPower = MWWorld::resolveOblivionVoiceOfEmperor(store, *spell).has_value();
            const bool dementia = MWWorld::resolveOblivionDementiaBlessing(store, *spell).has_value();
            const bool absorb = MWWorld::supportsOblivionStarOfWest(store, *spell);
            const bool charm = MWWorld::supportsOblivionCaptivate(store, *spell);
            const bool restore = MWWorld::resolveOblivionTouchRestoration(*spell);
            const bool talos = MWWorld::supportsOblivionBlessingOfTalos(store, *spell);
            const bool buoyancy = MWWorld::resolveOblivionBuoyancy(store, *spell).has_value();
            const auto* summon = MWWorld::resolveOblivionSummonHaskill(*spell);
            const auto* scripts = MWWorld::scriptHost(world);
            const bool haskill = summon && scripts && scripts->supportsUpdatingEffect(summon->mScriptEffect->mScript);

            if (charmPower)
                result.mPower = PlayerSpellCast::Power::Voice;
            else if (dementia)
                result.mPower = PlayerSpellCast::Power::Dementia;
            else if (MWWorld::supportsOblivionPilgrimsGrace(store, *spell))
                result.mPower = PlayerSpellCast::Power::Grace;
            else if (absorb)
                result.mPower = PlayerSpellCast::Power::Star;
            else if (MWWorld::resolveOblivionAccessionSummon(store, *spell))
                result.mPower = PlayerSpellCast::Power::Accession;
            else if (MWWorld::resolveOblivionScriptedGreaterPower(*spell, scripts))
                result.mPower = PlayerSpellCast::Power::Timed;

            result.mTouch = absorb || charm || restore;
            result.mAimed = target || charmPower || dementia;
            const bool ranked = result.mPower == PlayerSpellCast::Power::None && !talos && !haskill;
            if (!ranked || target || buoyancy || charm || restore || MWWorld::resolveOblivionSpellRestoration(store, *spell))
            {
                if (ranked)
                {
                    result.mSkill = charm ? ESM4::AV::Illusion : (open || buoyancy) ? ESM4::AV::Alteration
                        : target ? ESM4::AV::Destruction : ESM4::AV::Restoration;
                    result.mRank = spell->mData->mLevel;
                }
                const auto cost = MWWorld::describeOblivionPlayerSpell(world, *spell).mCost;
                if (!cost)
                    return std::nullopt;
                result.mCost = *cost;
                return result;
            }
        }
        const auto design = MWWorld::resolveAltarCast(world, key, true);
        if (!design || design->mScroll)
            return std::nullopt;
        result.mAimed = design->mRange == ESM4::SpellEffect::Target;
        result.mTouch = design->mRange == ESM4::SpellEffect::Touch;
        result.mCost = design->mCost;
        if (design->mDailyPower)
            result.mPower = PlayerSpellCast::Power::Timed;
        result.mSkill = design->mSkill;
        result.mRank = design->mRank;
        return result;
    }

    float oblivionCombatSpellPower(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || actor.isEmpty())
            throw std::invalid_argument("native combat spell power requires a native actor");
        const bool player = actor == world.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            throw std::invalid_argument("native combat spell power requires a native actor");
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = service->findActorValues(key);
        if (!values)
            throw std::invalid_argument("native combat spell power requires actor-value authority");
        if (!player)
            (void)service->getNonPlayerValue(
                actor, ESM4::AV::Health); // Validate reference/base/owner identity before the constant branch.
        // Only ordinary player casts incur armor and fatigue penalties.
        if (!player || world.getGodModeState())
            return 1.f;

        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        const auto casting = ESM4::buildCombatSpellPowerSettings(settings);
        const auto armor = ESM4::buildArmorMasterySettings(settings);
        std::array<bool, ESM4::ArmorWearCount> light{}, heavy{};
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto carried = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
        for (auto item = inventory.begin(); item != inventory.end(); ++item)
        {
            if (!inventory.isEquipped(*item) || item->getType() != ESM::REC_ARMO)
                continue; // Clothing provides no armor.
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                world.getStore(), item->getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            const auto* definition = form ? world.getStore().get<ESM4::Armor>().search(*form) : nullptr;
            if (!definition)
                throw std::invalid_argument("casting armor has no winning native definition");
            for (unsigned i = 0; i < light.size(); ++i)
            {
                const auto flag = ESM4::ArmorWearFlags[i];
                if (!(definition->mArmorFlags & flag)) continue;
                // This is the actually worn shield entry, independent of
                // held-block intent. Low processes expose no such entry.
                if (flag == ESM4::Armor::TES4_Shield && (values->mProcess != ESM4::ActorValueProcess::Active
                        || carried == inventory.end() || *carried != *item)) continue;
                if (light[i] || heavy[i])
                    throw std::invalid_argument("overlapping native casting armor slots");
                ((definition->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor) ? heavy : light)[i] = true;
            }
        }
        return ESM4::playerCombatSpellPower(
            { service->getPlayerIntegerValue(ESM4::AV::Fatigue), service->getPlayerBaseValue(ESM4::AV::Fatigue),
                service->getPlayerIntegerValue(ESM4::AV::LightArmor),
                service->getPlayerIntegerValue(ESM4::AV::HeavyArmor), ESM4::armorCoverage(light, armor),
                ESM4::armorCoverage(heavy, armor) },
            casting);
    }
}

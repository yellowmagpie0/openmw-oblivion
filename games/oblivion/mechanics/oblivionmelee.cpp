#include <components/esm4/weapontype.hpp>
#include <games/oblivion/rules/armorslots.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include "oblivionmelee.hpp"

#include "oblivioncombat.hpp"
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <apps/openmw/mwmechanics/steering.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionactorupdatesettings.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwsound/nativeaudioutils.hpp>
#include <components/debug/debuglog.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <components/esm3/loadarmo.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/rules/stealthrules.hpp>
#include <games/oblivion/rules/weaponenchantment.hpp>
#include <games/oblivion/rules/weaponpoison.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <components/esm/records.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <set>
#include <stdexcept>
#include <variant>
#include <vector>

namespace MWMechanics
{
    // A bounded physical damage-rate policy shared with the existing
    // disarm fallback. Combat melee excludes staves, bows and ammunition.
    MWWorld::Ptr selectUsablePhysicalWeapon(MWBase::World& world, const MWWorld::Ptr& actor,
        const MWWorld::Ptr& removed, std::uint32_t maximumType)
    {
        auto& inventory = actor.getClass().getInventoryStore(actor);
        MWWorld::Ptr selected;
        double best = -1;
        for (auto item = inventory.begin(); item != inventory.end(); ++item)
        {
            if (*item == removed || item->getType() != ESM::REC_WEAP
                || item->getCellRef().getCount() <= 0) continue;
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                world.getStore(), item->getCellRef().getRefId());
            const auto* weapon = world.getStore().get<ESM4::Weapon>().search(id);
            if (!weapon || weapon->mData.type > maximumType) continue;
            const auto& ref = item->getCellRef();
            const double condition = ref.getNativeItemCondition().value_or(
                ref.getCharge() < 0 ? float(weapon->mData.health)
                                    : float(ref.getCharge()) + ref.getChargeIntRemainder());
            if (!std::isfinite(condition) || condition < 0 || !std::isfinite(weapon->mData.speed)
                || weapon->mData.speed <= 0 || (weapon->mData.health && condition == 0)) continue;
            const double ratio = weapon->mData.health ? condition / weapon->mData.health : 1;
            const double rating = weapon->mData.damage * ratio * weapon->mData.speed;
            if (rating > best)
            {
                best = rating;
                selected = *item;
            }
        }
        return selected;
    }

    MWWorld::Ptr selectOblivionDisarmReplacement(
        MWBase::World& world, const MWWorld::Ptr& actor, const MWWorld::Ptr& removed)
    {
        auto* nativeWorld = dynamic_cast<MWWorld::World*>(&world);
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || actor.isEmpty() || actor == world.getPlayerPtr()
            || actor.getType() != ESM::REC_NPC_4) return {};
        const auto key = actor.getCellRef().getFormKey();
        const auto* life = service->findActorLife(key);
        // The NPC drop wrapper performs this immediate equip outside its
        // combat package. An active combat controller owns its later choice.
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive
            || MWWorld::Game::hasCombatController(*nativeWorld, key).value_or(false)) return {};
        return selectUsablePhysicalWeapon(world, actor, removed, ESM4::WeaponType::Bow);
    }

    std::int16_t oblivionProcessAction(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || actor.isEmpty())
            throw std::invalid_argument("native action query requires a native actor");
        const bool player = actor == world.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            throw std::invalid_argument("native action query requires a native actor");
        // Resolve and validate the actual actor/base binding without importing
        // a shared animation flag or modifying its actor-value projection.
        if (player)
            service->getPlayerValue(ESM4::AV::Health);
        else
            service->getNonPlayerValue(actor, ESM4::AV::Health);
        return service->getProcessAction(player ? ESM::FormKey::dynamic("player", 1)
            : actor.getCellRef().getFormKey());
    }

    float oblivionNormalizedDifficulty(int difficultySetting)
    {
        return static_cast<float>(double(std::clamp(difficultySetting, -100, 100)) / 100.0);
    }

    float oblivionInventoryWeight(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        if (world.getGameProfile() != ESM::GameProfile::Oblivion || actor.isEmpty())
            throw std::invalid_argument("native inventory weight requires a native actor");
        auto* nativeWorld = dynamic_cast<MWWorld::World*>(&world);
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        const bool player = actor == world.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const bool hasValues = service && service->findActorValues(key);
        auto& inventory = actor.getClass().getInventoryStore(actor);
        std::optional<MWWorld::OblivionArmorWeightSettings> settings;
        if (hasValues)
            settings = MWWorld::resolveOblivionArmorWeightSettings(world.getStore());
        double result = 0;
        for (auto iterator = inventory.begin(); iterator != inventory.end(); ++iterator)
        {
            const MWWorld::Ptr item = *iterator;
            const auto count = item.getCellRef().getCount();
            if (count <= 0) continue;
            const float weight = item.getClass().getWeight(item);
            result += double(weight) * count;
            if (!settings || item.getType() != ESM::REC_ARMO || !inventory.isEquipped(item)) continue;
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                world.getStore(), item.getCellRef().getRefId());
            const auto* armor = world.getStore().get<ESM4::Armor>().search(id);
            if (!armor) continue;
            const bool heavy = armor->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor;
            const auto skill = player ? service->getPlayerBaseValue(heavy ? ESM4::AV::HeavyArmor : ESM4::AV::LightArmor)
                                      : service->getNonPlayerBaseValue(
                                            key, heavy ? ESM4::AV::HeavyArmor : ESM4::AV::LightArmor, world.getStore());
            // Only the worn instance receives the perk, never spare copies or
            // the stored item weight. Recompute from live slots after unequip/load.
            result += ESM4::wornArmorWeight(weight, heavy, skill, true, settings->mArmor, settings->mMastery) - weight;
        }
        return std::max(0.f, static_cast<float>(result));
    }

    float oblivionNpcEncumbrance(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        float weight = oblivionInventoryWeight(world, actor);
        const auto* nativeWorld = dynamic_cast<const MWWorld::World*>(&world);
        const auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        const auto* values = service ? service->findActorValues(actor.getCellRef().getFormKey()) : nullptr;
        if (values && values->mPassiveAbilities)
            for (const auto& ability : *values->mPassiveAbilities)
                for (const auto& effect : ability.mEffects)
                    if (effect.mCode == ESM::fourCC("FTHR"))
                        weight += effect.mStoredMagnitude;
        return std::max(0.f, weight);
    }

    float oblivionArmorRating(MWBase::World& world, const MWWorld::Ptr& actor)
    {
        auto* nativeWorld = world.getGameProfile() == ESM::GameProfile::Oblivion
            ? dynamic_cast<MWWorld::World*>(&world) : nullptr;
        auto* service = nativeWorld ? MWMechanics::combatService(*nativeWorld) : nullptr;
        if (!service || actor.isEmpty())
            throw std::invalid_argument("native armor query requires a native actor");
        const bool player = actor == world.getPlayerPtr();
        if (!player && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)
            throw std::invalid_argument("native armor query requires a native actor");
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* values = service->findActorValues(key);
        if (!values)
            throw std::invalid_argument("native armor query requires actor-value authority");
        const auto value = [&](std::uint8_t index) { return player ? service->getPlayerValue(index)
            : service->getNonPlayerValue(actor, index); };
        const float defense = value(ESM4::AV::DefendBonus);
        if (actor.getType() == ESM::REC_CREA4)
            return defense; // Original Creature virtual5E0CD0 reads AV2B directly.
        const auto integer = [&](std::uint8_t index) {
            // Armor's caller uses float AV queries then9828C0, rather than
            // the per-modifier integer actor-value getter or mastery flooring.
            const double current = std::trunc(double(value(index)));
            if (!std::isfinite(current) || current < std::numeric_limits<std::int32_t>::min()
                || current > std::numeric_limits<std::int32_t>::max())
                throw std::invalid_argument("native armor AV conversion exceeds supported int32 domain");
            return static_cast<std::int32_t>(current);
        };
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seenSettings;
        for (const auto& record : world.getStore().get<ESM4::GameSetting>())
            if (seenSettings.insert(record.mId).second)
                settings.push_back(world.getStore().get<ESM4::GameSetting>().search(record.mId));
        const auto physical = ESM4::buildPhysicalCombatSettings(settings);
        const auto rating = ESM4::buildArmorRatingSettings(settings);
        const auto mastery = ESM4::buildCombatMasterySettings(settings);
        const auto armorMastery = ESM4::buildArmorMasterySettings(settings);
        const float maximum = ESM4::buildMaximumArmorRating(settings);
        struct EquippedArmor { const ESM4::Armor* mBase = nullptr; MWWorld::Ptr mItem; };
        std::array<EquippedArmor, ESM4::BipedSlotCount> slots{};
        auto& inventory = actor.getClass().getInventoryStore(actor);
        for (auto item = inventory.begin(); item != inventory.end(); ++item)
        {
            if (!inventory.isEquipped(*item))
                continue;
            const auto nativeId = MWWorld::OblivionProfileServices::nativeItemId(
                world.getStore(), item->getCellRef().getRefId());
            const auto* form = nativeId.getIf<ESM::FormId>();
            const auto* armor = form ? world.getStore().get<ESM4::Armor>().search(*form) : nullptr;
            if (!armor)
            {
                if (item->getType() == ESM::REC_ARMO)
                    throw std::invalid_argument("projected armor has no winning native definition");
                continue;
            }
            std::uint32_t mask = armor->mArmorFlags & ESM4::BipedMask;
            if (mask == (ESM4::Armor::TES4_LeftRing | ESM4::Armor::TES4_RightRing))
            {
                const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_LeftRing);
                const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_RightRing);
                if (left != inventory.end() && *left == *item) mask = ESM4::Armor::TES4_LeftRing;
                else if (right != inventory.end() && *right == *item) mask = ESM4::Armor::TES4_RightRing;
                else throw std::invalid_argument("native armor ring lacks its projected selected slot");
            }
            for (unsigned slot = 0; slot < slots.size(); ++slot)
                if (mask & (1u << slot))
                {
                    if (slots[slot].mBase)
                        throw std::invalid_argument("overlapping native equipped armor slots");
                    slots[slot] = {armor, *item};
                }
        }
        // Native slot13 uses the process's actually worn shield entry. Low
        // processes expose no shield entry; drawing/held block is not this test.
        const auto carried = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
        if (values->mProcess != ESM4::ActorValueProcess::Active || carried == inventory.end()
            || slots[ESM4::ShieldSlot].mItem != *carried)
            slots[ESM4::ShieldSlot] = {};
        std::array<bool, ESM4::ArmorWearCount> light{}, heavy{};
        for (unsigned i = 0; i < light.size(); ++i)
        {
            const auto* armor = slots[std::countr_zero(unsigned(ESM4::ArmorWearFlags[i]))].mBase;
            if (armor)
                ((armor->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor) ? heavy : light)[i] = true;
        }
        float lightRating = 0, heavyRating = 0;
        std::set<ESM::FormId> seenArmor;
        const auto luck = integer(ESM4::AV::Luck);
        for (unsigned slot = 0; slot < slots.size(); ++slot)
        {
            const auto& equipped = slots[slot];
            if (!equipped.mBase || (slot != ESM4::ShieldSlot && !seenArmor.insert(equipped.mBase->mId).second))
                continue;
            const auto& armor = *equipped.mBase;
            const bool isHeavy = armor.mGeneralFlags & ESM4::Armor::TES4_HeavyArmor;
            const float full = static_cast<float>(armor.mData.health);
            const float condition = equipped.mItem.getCellRef().getItemCondition(full);
            const float ratio = full == 0 ? 0 : static_cast<float>(double(condition) / full);
            const float amount = ESM4::nativeEquippedArmorRating(
                { armor.mData.armor, integer(isHeavy ? ESM4::AV::HeavyArmor : ESM4::AV::LightArmor), luck, ratio },
                rating, physical);
            auto& total = isHeavy ? heavyRating : lightRating;
            total = static_cast<float>(double(total) + amount);
        }
        const float itemRating = static_cast<float>(double(lightRating) + heavyRating);
        const auto baseLight = player ? service->getPlayerBaseValue(ESM4::AV::LightArmor)
            : service->getNonPlayerBaseValue(key, ESM4::AV::LightArmor, world.getStore());
        const float mastered = ESM4::masteryArmorRating(itemRating, 0, baseLight,
            ESM4::armorCoverage(light, armorMastery), ESM4::armorCoverage(heavy, armorMastery),
            0, armorMastery, mastery);
        const float total = static_cast<float>(double(mastered) + defense);
        if (!std::isfinite(total))
            throw std::invalid_argument("nonfinite native armor aggregate");
        // Original total cap has no lower clamp; signed DefendBonus is valid.
        return maximum > 0 ? std::min(total, maximum) : total;
    }

}

#include <games/oblivion/rules/armorslots.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionmagiccaster.hpp"

#include "oblivioncombat.hpp"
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
        // Original NPC5E5630 always returns one, including Creature. Player's
        // god-mode branch delegates to it before reading skills/equipment.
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
                continue; // Original486790(slot,1) excludes clothing.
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

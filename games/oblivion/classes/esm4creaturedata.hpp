#ifndef OPENMW_MWCLASS_ESM4CREATUREDATA_H
#define OPENMW_MWCLASS_ESM4CREATUREDATA_H

#include <components/esm4/actorvalueids.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <apps/openmw/mwworld/customdata.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>

#include <array>
#include <cstdint>
#include <optional>

namespace MWMechanics
{
    class OblivionCombatService;
}

namespace MWClass
{
    class ESM4CreatureCustomData final : public MWWorld::TypedCustomData<ESM4CreatureCustomData>
    {
        friend class ESM4Creature;
        friend class MWMechanics::OblivionCombatService;
        std::optional<std::array<float, ESM4::AV::SkillCount>> mNativeSkills;

    public:
        const std::optional<std::array<float, ESM4::AV::SkillCount>>& getNativeSkills() const { return mNativeSkills; }
        MWMechanics::CreatureStats mCreatureStats;
        std::optional<std::uint16_t> mNativeDamage;
        MWMechanics::Movement mMovement;
        MWWorld::InventoryStore mInventoryStore;

        ESM4CreatureCustomData& asESM4CreatureCustomData() override { return *this; }
        const ESM4CreatureCustomData& asESM4CreatureCustomData() const override { return *this; }
    };
}

#endif

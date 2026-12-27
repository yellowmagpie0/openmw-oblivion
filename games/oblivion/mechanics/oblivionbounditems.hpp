#ifndef OPENMW_MWWORLD_OBLIVIONBOUNDITEMS_H
#define OPENMW_MWWORLD_OBLIVIONBOUNDITEMS_H

#include <games/oblivion/state/runtimestate.hpp>
#include <vector>

namespace MWWorld
{
    class ESMStore;

    struct OblivionBoundItemInput
    {
        std::uint32_t mEffectIndex = 0;
        std::uint32_t mEffectCode = 0;
        ESM4::RuntimeInventoryItem mItem;
        friend bool operator==(const OblivionBoundItemInput&, const OblivionBoundItemInput&) = default;
    };

    struct OblivionBoundAbilityInput
    {
        ESM::FormKey mSpell;
        std::vector<OblivionBoundItemInput> mEffects;
        unsigned int mDuration = 0; // Constant abilities have no timer.
        friend bool operator==(const OblivionBoundAbilityInput&, const OblivionBoundAbilityInput&) = default;
    };

    std::vector<OblivionBoundAbilityInput> resolveOblivionNpcBoundAbilityInputs(
        const ESMStore& store, const ESM::FormKey& base, bool includeCombatPower = false);

    bool supportsPlayerBoundSpell(const ESMStore& store, const ESM::FormKey& spell);

    void validateOblivionBoundEquipment(const ESM4::RuntimeState& state, const ESMStore& store,
        const ESM::FormKeyResolver& resolver, const ESMStore* incoming = nullptr);
}
#endif

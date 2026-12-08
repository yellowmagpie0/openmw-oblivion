#ifndef OPENMW_MWWORLD_OBLIVIONLEVELLED_H
#define OPENMW_MWWORLD_OBLIVIONLEVELLED_H

#include <optional>
#include <vector>
#include <components/esm/formkey.hpp>
#include <components/esm4/inventory.hpp>
#include <components/misc/rng.hpp>

namespace ESM4 { struct RuntimeReferenceState; struct RuntimeState; }
namespace MWWorld
{
    class ESMStore;
    std::vector<ESM4::InventoryItem> expandOblivionLevelledItems(const ESMStore& store,
        const std::vector<ESM4::InventoryItem>& items, int level, Misc::Rng::Generator& random);
    void restoreLegacyOblivionLevelledEquipment(
        const ESMStore& store, const ESM::FormKeyResolver& resolver, ESM4::RuntimeState& state);
    bool supportsOblivionLevelledActor(const ESMStore& store, const ESM::FormKey& list, int level, bool allowRootTemplate = false, bool allowRootScript = false);
    std::optional<ESM::FormId> selectOblivionLevelledActor(const ESMStore& store,
        const ESM::FormKey& list, int level, Misc::Rng::Generator& random);
    bool oblivionLevelledActorListContains(const ESMStore& store, const ESM::FormKey& list,
        const ESM::FormKey& base, std::optional<int> level = std::nullopt);
    bool oblivionLevelledActorContains(const ESMStore& store, const ESM::FormKey& reference,
        const ESM::FormKey& base, std::optional<int> level = std::nullopt);
    bool isUnresolvedOblivionLevelledPlacement(const ESMStore& store, const ESM4::RuntimeReferenceState& reference);
    // Returns true only for a validated saved selection, including a saved empty draw.
    bool validateOblivionLevelledActor(const ESMStore& store, const ESM4::RuntimeReferenceState& reference);
}
#endif

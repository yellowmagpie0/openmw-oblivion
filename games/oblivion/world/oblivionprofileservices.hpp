#ifndef OPENMW_MWWORLD_OBLIVIONPROFILESERVICES_H
#define OPENMW_MWWORLD_OBLIVIONPROFILESERVICES_H

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include <components/esm/refid.hpp>
#include <games/oblivion/rules/inventorymechanics.hpp>

#include <apps/openmw/mwworld/manualref.hpp>

namespace ESM4
{
    struct InventoryItem;
}

namespace MWWorld
{
    class ESMStore;
    class World;
    class InventoryStore;
    class CellRef;

    struct PreparedOblivionInventoryItem
    {
        ManualRef mReference;
        std::optional<int> mEquipmentSlot;
    };

    struct OblivionProfileInstallReport
    {
        std::size_t mNativeGameSettings = 0;
        std::size_t mRuntimeContractSettings = 0;
        std::size_t mNativeGlobals = 0;
        std::size_t mProjectedItems = 0;
        std::string mPlayerSource;
        std::string mRaceSource;
        std::string mClassSource;
    };

    /// Installs the narrow adapters required by shared runtime systems from
    /// native Oblivion records. This service is selected only for TES4 data.
    class OblivionProfileServices
    {
    public:
        static OblivionProfileInstallReport install(ESMStore& store);
        static std::optional<ESM4::InventoryItemDefinition> itemDefinition(
            const ESMStore& store, const ESM::RefId& id, const World* world = nullptr);
        static ESM::RefId sharedItemId(const ESMStore& store, const ESM::RefId& nativeId);
        static void validateCapturedSoul(const ESMStore& store, const ESM::RefId& id, std::uint8_t level);
        static void validateWeaponPoison(const ESMStore& store, const ESM::RefId& weapon,
            const ESM::FormKey& poison, const ESMStore* incoming = nullptr);
        static bool isCraftedWeaponPoison(const ESMStore& store, const ESM::FormKey& poison,
            const ESMStore* incoming = nullptr);
        // Preserve generated identities for serialisation, ownership and hotkeys.
        static ESM::RefId inventoryItemId(const ESMStore& store, const ESM::RefId& sharedId);
        // Resolve the native template used by combat, equipment and the player rig.
        static ESM::RefId nativeItemId(const ESMStore& store, const ESM::RefId& sharedId);
        static int sharedItemType(const ESMStore& store, const ESM::RefId& sharedId);

        // Resolve a native ownership condition to a live winning GLOB record.
        static ESM::RefId resolveOwnershipGlobal(const ESMStore& store,
            const ESM::FormKeyResolver& resolver, const ESM::FormKey& key);
        static ESM::FormKey captureOwnershipGlobal(const ESMStore& store,
            const ESM::FormKeyResolver& resolver, const CellRef& reference);

        static std::vector<ESM4::RuntimeInventoryItem> authoredInventory(const ESMStore& store,
            const ESM::FormKeyResolver& resolver, std::span<const ESM4::InventoryItem> inventory, bool equip);

        // Resolve and construct the entire replacement before a caller clears
        // a live inventory. These references are detached and unregistered.
        // Publication/registration and equipment callbacks remain caller-owned.
        static std::vector<PreparedOblivionInventoryItem> prepareActorInventory(const ESMStore& store,
            const ESM::FormKeyResolver& resolver, const std::vector<ESM4::RuntimeInventoryItem>& items,
            const ESMStore* incoming = nullptr);
        static std::unique_ptr<InventoryStore> stageActorInventory(
            const std::vector<PreparedOblivionInventoryItem>& items);

        enum class ApparelMode
        {
            All,
            ArmorOnly,
            ClothingOnly
        };

        // Populate the shared equipment slots from a projected native actor
        // inventory.  This is deliberately separate from InventoryStore's
        // TES3 auto-equip heuristic: TES4 slot conflicts and ring choice are
        // resolved from the native item definition.
        static void equipNativeApparel(InventoryStore& inventory, const ESMStore& store,
            ApparelMode mode = ApparelMode::All);
    };
}

#endif

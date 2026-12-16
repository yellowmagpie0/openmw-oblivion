#ifndef OPENMW_PREPAREDWORLDSERVICES_H
#define OPENMW_PREPAREDWORLDSERVICES_H

#include <list>

#include "worldimp.hpp"
#include "inventorystore.hpp"
#include "oblivionscriptmanager.hpp"
#include "../mwmechanics/oblivionai.hpp"
#include "../mwmechanics/oblivioncombat.hpp"

namespace MWWorld
{
    struct World::OblivionEquipmentNotifications
    {
        std::shared_ptr<const char> mIdentity = std::make_shared<const char>();
        std::list<std::function<void()>> mPending;
        bool mDispatching = false;
        // Payload destructors can inspect retained preparations. Invalidate
        // their queue before destroying the list, including World teardown.
        ~OblivionEquipmentNotifications() { mIdentity.reset(); }
    };

    struct World::PreparedOblivionServices
    {
        std::optional<MWMechanics::OblivionCombatService> mCombat;
        decltype(World::mOblivionLooseWeaponStates) mLooseWeapons;
        decltype(World::mOblivionAnimatedReferenceStates) mAnimatedReferences;
        decltype(World::mOblivionFurnitureResources) mFurnitureResources;
        decltype(World::mOblivionGetUpResources) mGetUpResources;
        std::optional<OblivionScriptManager::PreparedRestore> mScripts;
        std::optional<MWMechanics::OblivionAiService::PreparedRestore> mAi;
        std::optional<ESMStore::PreparedDynamicRecords> mDefinitions;
        bool mPlayerMetadataPrepared = false;
        ESM::RefId mPlayerBirthSign;
        std::unique_ptr<InventoryStore> mPlayerInventory;
        std::map<ESM::FormKey, std::unique_ptr<InventoryStore>> mActorInventories;
    };
}

#endif

#ifndef OPENMW_OBLIVION_PREPAREDWORLDSERVICES_H
#define OPENMW_OBLIVION_PREPAREDWORLDSERVICES_H

#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>

namespace MWWorld
{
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

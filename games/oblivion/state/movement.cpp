#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwmechanics/mechanicsmanagerimp.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <games/oblivion/world/oblivionweapondrop.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace MWWorld
{
    void World::prepareSave()
    {
        if (mGameProfile != ESM::GameProfile::Oblivion)
            return;
        if (!Game::dispatchEquipmentNotifications(*this))
            throw std::runtime_error("Native equipment notifications changed the world during save preparation");
        if (!mPhysics)
            return;
        mPhysics->synchronizeCompletedMovements();
        mPhysics->moveActors();
        synchronizeLooseWeaponPoses(*this, *mPhysics);
    }

    void World::finishSaveLoad()
    {
        if (mGameProfile != ESM::GameProfile::Oblivion || !runtimeStorage()->mSnapshots.mActive
            || !runtimeStorage()->mSnapshots.mActive->mNativeMovement)
            return;
        if (!mPhysics || !MWMechanics::combatService(*this))
            throw std::runtime_error("saved movement requires a restored physics scene and native authority");
        const auto player = getPlayerPtr();
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        std::map<ESM::FormKey, Ptr> references{{playerKey, player}};
        for (const auto& ptr : mWorldModel.getResidentPtrs())
        {
            if (ptr == player) continue;
            const auto key = ptr.getCellRef().getFormKey();
            if (key.isNull()) continue;
            const auto [found, inserted] = references.emplace(key, ptr);
            if (!inserted && found->second != ptr)
                throw std::runtime_error("movement restore has multiple resident reference owners");
        }
        const auto& saved = *runtimeStorage()->mSnapshots.mActive->mNativeMovement;
        std::vector<CellStore*> movementCells;
        for (const auto& [key, movement] : saved.mActors)
        {
            const auto actor = references.find(key);
            const auto* values = MWMechanics::combatService(*this)->findActorValues(key);
            if (actor == references.end() || !values || values->mBase != movement.mBase
                || (key != playerKey && nativeActorBase(actor->second) != movement.mBase))
                throw std::runtime_error("movement restore has an unbound actor/base owner: " + key.serialize());
            movementCells.push_back(actor->second.getCell());
            if (!movement.mStandingOn.isNull())
            {
                const auto standing = references.find(movement.mStandingOn);
                if (standing == references.end())
                    throw std::runtime_error("movement restore has an unresolved standing reference");
                movementCells.push_back(standing->second.getCell());
            }
        }
        // The live grid can retain its previous center after the Player crosses
        // a cell boundary. Recenter only as needed to admit the complete saved
        // footprint; keep the strict mechanics/physics ownership checks below.
        if (mWorldScene) mWorldScene->restoreExteriorMovementGrid(movementCells);
        const auto* mechanics = dynamic_cast<const MWMechanics::MechanicsManager*>(
            MWBase::Environment::get().getMechanicsManagerOrNull());
        std::vector<MWPhysics::ActorMovementSnapshot> snapshots;
        snapshots.reserve(saved.mActors.size());
        for (const auto& [key, movement] : saved.mActors)
        {
            const auto found = references.find(key);
            const auto* values = MWMechanics::combatService(*this)->findActorValues(key);
            if (found == references.end() || !values || values->mBase != movement.mBase
                || (key != playerKey && nativeActorBase(found->second) != movement.mBase))
                throw std::runtime_error("movement restore has an unbound actor/base owner");
            if (movement.mPositionAdjusted
                && (!mechanics || !mechanics->getActors().positionAdjusted(found->second).has_value()))
                throw std::runtime_error("movement restore has an unresolved mechanics actor: " + key.serialize());
            Ptr standingOn;
            if (!movement.mStandingOn.isNull())
            {
                const auto standing = references.find(movement.mStandingOn);
                if (standing == references.end())
                    throw std::runtime_error("movement restore has an unresolved standing reference");
                standingOn = standing->second;
            }
            snapshots.push_back({found->second, standingOn, movement});
        }
        mPhysics->restoreActorMovements(snapshots);
        for (const auto& snapshot : snapshots)
            if (snapshot.mState.mPositionAdjusted
                && !mechanics->getActors().restorePositionAdjusted(snapshot.mActor, *snapshot.mState.mPositionAdjusted))
                throw std::logic_error("movement restore lost its validated mechanics actor");
        // Do not discard the first resumed animation movement to initialize
        // newly constructed capsules. Their exact history/skip flags now exist.
        mDiscardMovements = saved.mDiscardMovements;
    }
}

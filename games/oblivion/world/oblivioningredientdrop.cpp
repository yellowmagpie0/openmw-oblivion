#include <games/oblivion/world/dropdistance.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwrender/objects.hpp>
#include <apps/openmw/mwrender/vismask.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/misc/convert.hpp>
#include <array>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace MWWorld
{
    // A package supplies an authored placement instead of a camera hit. Both
    // entry points publish the reference and debit the named stack together.
    std::optional<Ptr> World::Game::placeInventoryIngredient(World& gameWorld,
        const Ptr& actor, const Ptr& item, int count, CellStore& destination, ESM::Position position,
        std::optional<osg::Vec2f> cursor)
    {
        const ESM::RefId sourceId = item.getCellRef().getRefId();
        const auto* definition = gameWorld.mStore.get<ESM4::Ingredient>().search(sourceId);
        if (!definition) return std::nullopt;
        const auto base = gameWorld.mStore.get<ESM4::Ingredient>().findFormKey(sourceId);
        if (!base || !base->isContent() || (definition->mFlags & ESM4::Rec_Deleted))
            throw std::invalid_argument("native ingredient drop has no winning base identity");
        const bool playerSource = actor == gameWorld.getPlayerPtr();
        const bool scripted = !definition->mScriptId.isZeroOrUnset();
        if (scripted && (!playerSource || item.getCellRef().getCount() != 1))
            return std::nullopt;
        if (!actor.isInCell() || count <= 0 || item.getCellRef().getCount() < count
            || (playerSource && (count != 1 || item.getCellRef().getCount() != 1))
            || (scripted && (!MWWorld::scriptHost(gameWorld) || item.getCellRef().getNativeScriptOwner().isNull()))
            || (!scripted && !item.getCellRef().getNativeScriptOwner().isNull())
            || item.getCellRef().getNativeBoundSource()
            || item.getCellRef().getNativeItemScale()
            || item.getCellRef().getNativeItemCondition()
            || item.getCellRef().getEnchantmentCharge() >= 0
            || item.getCellRef().getNativeOwnershipRank()
            || !item.getCellRef().getNativeOwnershipGlobal().empty()
            || item.getContainerStore() != &actor.getClass().getContainerStore(actor))
            throw std::invalid_argument("native ingredient drop requires a supported source stack");
        const auto scriptOwner = item.getCellRef().getNativeScriptOwner();
        const auto extraScale = item.getCellRef().getNativeItemScale();
        const auto* sourceCell = actor.getCell();
        const auto* cellDefinition = gameWorld.mStore.get<ESM4::Cell>().search(destination.getCell()->getId());
        const auto cellKey = gameWorld.mStore.get<ESM4::Cell>().findFormKey(destination.getCell()->getId());
        if (!cellDefinition || !cellKey)
            throw std::invalid_argument("native ingredient drop has no winning destination cell");
        auto serial = MWWorld::Game::prepareDynamicReferenceKey(gameWorld);
        const auto key = serial->key();
        if (cursor)
        {
            const auto hit = gameWorld.mRendering->castCameraToViewportRay(
                cursor->x(), cursor->y(), Oblivion::MaxCursorDropDistance, true, true, false);
            if (!hit.mHit)
                throw std::invalid_argument("native ingredient drop requires a visible placement surface");
            for (unsigned axis = 0; axis < 3; ++axis) position.pos[axis] = hit.mHitPointWorld[axis];
        }
        position.rot[0] = position.rot[1] = 0;
        ESM4::Reference reference{};
        reference.mFormKey = key;
        reference.mBaseKey = *base;
        reference.mBaseObj = definition->mId;
        reference.mParentKey = *cellKey;
        reference.mParent = cellDefinition->mId;
        reference.mPos = position;
        reference.mScale = item.getCellRef().getNativeItemScale().value_or(1.f);
        auto insertion = destination.prepareInsertion(LiveCellRef<ESM4::Ingredient>(reference, definition));
        const Ptr dropped(insertion->get(), &destination);
        dropped.getCellRef().setCount(count);
        const std::array inserted{dropped};
        auto registration = gameWorld.mWorldModel.preparePtrReplacement({}, inserted);
        auto& inventory = actor.getClass().getInventoryStore(actor);
        auto removal = inventory.prepareItemRemoval(item, count);
        if (removal->getCount() != count || removal->depletesEquipment()) return std::nullopt;
        std::unique_ptr<OblivionScriptManager::PreparedItemScriptTransfer> transfer;
        if (scripted) transfer = MWWorld::scriptHost(gameWorld)->prepareItemScriptTransfer(*base, scriptOwner, key);
        const std::weak_ptr<const char> identity = gameWorld.runtimeStorage()->mOblivionDynamicReferenceIdentity;
        auto& luaManager = *MWBase::Environment::get().getLuaManager();
        const bool visible = playerSource || (gameWorld.mWorldScene && gameWorld.mWorldScene->isCellActive(destination));
        auto lua = visible ? luaManager.prepareSceneAdditions(inserted) : nullptr;
        const auto valid = [&] {
            return !identity.expired() && (!playerSource || gameWorld.getPlayerPtr() == actor) && actor.getCell() == sourceCell
                && serial->isValid() && destination.validatePreparedInsertion(*insertion)
                && removal->isValid()
                && item.getCellRef().getNativeScriptOwner() == scriptOwner
                && item.getCellRef().hasNativeItemScale(extraScale)
                && registration.isValid() && (!transfer || transfer->isValid()) && (!lua || lua->isValid());
        };
        const auto rotation = Misc::Convert::makeOsgQuat(position);
        if (visible)
        {
            auto& objects = gameWorld.mRendering->getObjects();
            const auto model = dropped.getClass().getCorrectedModel(dropped);
            auto view = objects.prepareModel(dropped, model, rotation, MWRender::Mask_Object, nullptr, valid);
            bool physics = false;
            try
            {
                if (!valid() || !objects.commitModel(*view))
                    throw std::invalid_argument("native ingredient model admission became stale");
                physics = true;
                gameWorld.mPhysics->addObject(dropped, VFS::Path::Normalized(model), rotation);
                if (!valid() || !objects.validatePublishedModel(*view))
                    throw std::invalid_argument("native ingredient drop became stale");
            }
            catch (...)
            {
                if (!identity.expired())
                {
                    if (physics) gameWorld.mPhysics->remove(dropped);
                    objects.rollbackModelAdmission(*view);
                }
                throw;
            }
        }
        else if (!valid())
            return std::nullopt;
        // A serial handle also validates the reference registry. Advance it
        // before publishing the prepared registration.
        if (!serial->commit() || (transfer && !transfer->commit()) || !removal->commit() || (lua && !lua->commit()))
            throw std::logic_error("validated native ingredient transfer rejected");
        destination.commitPreparedInsertion(*insertion);
        registration.commit();
        removal->notify();
        if (identity.expired() || (playerSource && gameWorld.getPlayerPtr() != actor)) return dropped;
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->inventoryUpdated(actor);
        if (identity.expired() || (playerSource && gameWorld.getPlayerPtr() != actor)) return dropped;
        if (activeSnapshot(gameWorld))
        {
            if (playerSource)
                activeSnapshot(gameWorld)->mPlayer.mInventory = MWWorld::Game::captureInventory(gameWorld, actor);
            else if (auto* saved = MWWorld::Game::findSavedReference(gameWorld, actor.getCellRef().getFormKey()))
                saved->mInventory = MWWorld::Game::captureInventory(gameWorld, actor);
        }
        if (visible) luaManager.objectPlaced(dropped, actor, position.asVec3(), rotation);
        return dropped;
    }

    std::optional<Ptr> World::Game::dropInventoryIngredient(World& gameWorld,
        const Ptr& actor, const Ptr& item, size_t count, float cursorX, float cursorY)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || item.isEmpty()
            || !gameWorld.mStore.get<ESM4::Ingredient>().search(item.getCellRef().getRefId()))
            return std::nullopt;
        if (actor != gameWorld.getPlayerPtr() || !actor.isInCell() || count != 1 || item.getCellRef().getCount() != 1)
            throw std::invalid_argument("native player ingredient drop requires a singleton");
        return MWWorld::Game::placeInventoryIngredient(gameWorld, actor, item, 1, *actor.getCell(),
            actor.getRefData().getPosition(), osg::Vec2f(cursorX, cursorY));
    }

    bool World::Game::dropPackageIngredient(World& gameWorld,
        const Ptr& actor, const ESM::FormKey& ingredient, int count, const Ptr& marker)
    {
        const auto* definition = gameWorld.mStore.get<ESM4::Ingredient>().search(ingredient);
        if (!definition || count <= 0 || actor.isEmpty() || !actor.isInCell() || !actor.getClass().isNpc()
            || actor == gameWorld.getPlayerPtr() || marker.isEmpty() || !marker.isInCell())
            return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto item = inventory.search(ESM::RefId(definition->mId));
        if (item.isEmpty() || item.getCellRef().getCount() < count)
            return false;
        return MWWorld::Game::placeInventoryIngredient(gameWorld, actor, item, count, *marker.getCell(),
                   marker.getRefData().getPosition()).has_value();
    }
}

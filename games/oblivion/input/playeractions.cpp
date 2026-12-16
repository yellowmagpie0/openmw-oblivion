#include <games/oblivion/world/combatservice.hpp>
#include "playeractions.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/playeractions.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm3/loadmgef.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/runtimereferences.hpp>

namespace MWWorld
{
    bool World::spendOblivionJumpFatigue(const Ptr& actor)
    {
        if (!MWMechanics::combatService(*this))
            return false;
        // Original jump expenditure is in PlayerCharacter update +228, not
        // the common actor update. Native nonplayers must bypass the TES3 debit.
        if (actor != getPlayerPtr())
        {
            MWMechanics::combatService(*this)->getNonPlayerValue(actor, 10); // Validate native ownership.
            return true;
        }
        const auto settings = resolveOblivionFatigueSettings(mStore);
        const auto encumbrance = ESM4::combatBaseValue(actor.getClass().getEncumbrance(actor));
        MWMechanics::combatService(*this)->spendPlayerJumpFatigue(*mPlayer, encumbrance, !getGodModeState(), settings);
        return true;
    }

    std::optional<bool> World::isOblivionInCombat(const Ptr& actor) const
    {
        if (!MWMechanics::combatService(*this))
            return std::nullopt;
        if (actor.isEmpty())
            return false;
        const auto key = actor == mPlayer->getPlayer()
            ? ESM::FormKey::dynamic("player", 1) : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        return isOblivionInCombat(key);
    }

    std::optional<bool> World::isOblivionInCombat(const ESM::FormKey& actor) const
    {
        if (!MWMechanics::combatService(*this)) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (key != ESM::FormKey::dynamic("player", 1))
            return hasOblivionCombatController(key).value_or(false);

        // A pursuer left in an unloaded dungeon no longer counts on the player's
        // active combat list. Resolve registered opponents without loading their cells.
        const auto opponents = MWMechanics::combatService(*this)->combatOpponents(key);
        if (opponents.empty() || !getPlayerConstPtr().isInCell())
            return false;
        const ESM::FormKeyResolver resolver(mContentFiles);
        return std::ranges::any_of(opponents, [&](const ESM::FormKey& opponent) {
            Ptr actorPtr;
            if (opponent.isDynamic())
                actorPtr = mWorldModel.getDynamicNativePtr(opponent);
            else if (const auto id = resolver.toFormId(opponent))
                actorPtr = mWorldModel.getPtr(*id);
            return actorPtr.isInCell() && actorPtr.getRefData().isEnabled() && actorPtr.getCellRef().getCount() != 0
                && (actorPtr.getCell() == getPlayerConstPtr().getCell()
                    || (mWorldScene && mWorldScene->isCellActive(*actorPtr.getCell())));
        });
    }
}

namespace Oblivion
{
    namespace
    {
        bool canActivate(MWWorld::World& world, const MWWorld::Ptr& player, const MWWorld::Ptr& toActivate)
        {
            const char* inputSource
                = MWBase::Environment::get().getInputManager()->joystickLastUsed() ? "gamepad" : "keyboard-mouse";
            const ESM::Position& playerPosition = player.getRefData().getPosition();
            const osg::Vec3d cameraPosition
                = world.getRenderingManager()->getCamera()->getPosition();
            if (toActivate.isEmpty())
                Log(Debug::Info) << "M5 activation focus: result=empty input=" << inputSource
                                 << " player=" << playerPosition.pos[0] << ','
                                 << playerPosition.pos[1] << ',' << playerPosition.pos[2] << " camera="
                                 << cameraPosition.x() << ',' << cameraPosition.y() << ',' << cameraPosition.z();
            else
            {
                const ESM::Position& focusPosition = toActivate.getRefData().getPosition();
                Log(Debug::Info) << "M5 activation focus: result=object ref="
                                 << toActivate.getCellRef().getFormKey().serialize() << " type="
                                 << toActivate.getClass().getType() << " tooltip="
                                 << (toActivate.getClass().hasToolTip(toActivate) ? "true" : "false")
                                 << " input=" << inputSource << " player="
                                 << playerPosition.pos[0] << ',' << playerPosition.pos[1] << ','
                                 << playerPosition.pos[2] << " object=" << focusPosition.pos[0] << ','
                                 << focusPosition.pos[1] << ',' << focusPosition.pos[2] << " base="
                                 << toActivate.getCellRef().getRefId() << " camera=" << cameraPosition.x() << ','
                                 << cameraPosition.y() << ',' << cameraPosition.z();
            }

            if (toActivate.isEmpty() || !toActivate.getClass().hasToolTip(toActivate))
            {
                world.requestOblivionFurnitureExit();
                return false;
            }
            const auto& effects = player.getClass().getNpcStats(player).getMagicEffects();
            if (effects.getOrDefault(ESM::MagicEffect::Invisibility).getMagnitude() > 0.f)
                world.breakInvisibility(player);
            return true;
        }

        void playerJump(MWWorld::World& world, const MWWorld::Ptr& ptr, bool groundedTakeoff,
            float verticalImpulse, float fatigueBefore, float fatigueAfter)
        {
            const auto* combat = MWMechanics::combatService(world);
            const auto* life = combat ? combat->findActorLife(ESM::FormKey::dynamic("player", 1)) : nullptr;
            if (groundedTakeoff && life && life->mPhase == ESM4::ActorLifePhase::Alive)
            {
                // The physics jump and its native fatigue debit are admitted.
                // A queued or rejected jump request does not reach this point.
                world.useOblivionPlayerSkill(26, 0);
                Log(Debug::Info) << "M16 Acrobatics jump use: experience="
                    << ptr.getClass().getNpcStats(ptr).getSkill(ESM::Skill::Acrobatics).getProgress();
            }
            const char* inputSource
                = MWBase::Environment::get().getInputManager()->joystickLastUsed() ? "gamepad" : "keyboard-mouse";
            Log(Debug::Info) << "M12 player movement: mode=jump input=" << inputSource
                             << " vertical=" << verticalImpulse << " fatigue=" << fatigueBefore << "->"
                             << fatigueAfter << " encumbrance=" << ptr.getClass().getEncumbrance(ptr)
                             << " capacity=" << ptr.getClass().getCapacity(ptr);
        }
    }

    const MWWorld::PlayerActions& playerActions()
    {
        static const MWWorld::PlayerActions actions{
            .mDrop = [](MWWorld::World& world, const MWWorld::Ptr& actor, const MWWorld::Ptr& item,
                         std::size_t count, float x, float y) {
                if (auto dropped = world.dropOblivionInventoryLooseItem(actor, item, count, x, y))
                    return dropped;
                return world.dropOblivionInventoryIngredient(actor, item, count, x, y);
            },
            .mYaw = [](MWWorld::World& world, float yaw) { return world.rotateOblivionFurnitureView(yaw); },
            .mCanActivate = &canActivate,
            .mInCombat = [](const MWWorld::World& world, const MWWorld::Ptr& actor) {
                return world.isOblivionInCombat(actor);
            },
            .mSpendJump = [](MWWorld::World& world, const MWWorld::Ptr& actor) {
                return world.spendOblivionJumpFatigue(actor);
            },
            .mPlayerJump = &playerJump,
        };
        return actions;
    }
}

#include <components/esm4/actorvalueids.hpp>
#include <components/vfs/manager.hpp>
#include <components/vfs/recursivedirectoryiterator.hpp>
#include <games/oblivion/ui/nightvision.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "playeractions.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/scene/oblivionnpcanimation.hpp>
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
#include <games/oblivion/rules/runtimereferences.hpp>

namespace MWWorld
{
    bool World::Game::spendJumpFatigue(World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld))
            return false;
        // Only player jumps spend Fatigue.
        if (actor != gameWorld.getPlayerPtr())
        {
            MWMechanics::combatService(gameWorld)->getNonPlayerValue(
                actor, ESM4::AV::Fatigue); // Validate native ownership.
            return true;
        }
        const auto settings = resolveOblivionFatigueSettings(gameWorld.mStore);
        const auto encumbrance = ESM4::combatBaseValue(actor.getClass().getEncumbrance(actor));
        MWMechanics::combatService(gameWorld)->spendPlayerJumpFatigue(*gameWorld.mPlayer, encumbrance, !gameWorld.getGodModeState(), settings);
        return true;
    }

    std::optional<bool> World::Game::isInCombat(const World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld))
            return std::nullopt;
        if (actor.isEmpty())
            return false;
        const auto key = actor == gameWorld.mPlayer->getPlayer()
            ? ESM::FormKey::dynamic("player", 1) : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        return MWWorld::Game::isInCombat(gameWorld, key);
    }

    std::optional<bool> World::Game::isInCombat(const World& gameWorld, const ESM::FormKey& actor)
    {
        if (!MWMechanics::combatService(gameWorld)) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        if (key != ESM::FormKey::dynamic("player", 1))
            return MWWorld::Game::hasCombatController(gameWorld, key).value_or(false);

        // A pursuer left in an unloaded dungeon no longer counts on the player's
        // active combat list. Resolve registered opponents without loading their cells.
        const auto opponents = MWMechanics::combatService(gameWorld)->combatOpponents(key);
        if (opponents.empty() || !gameWorld.getPlayerConstPtr().isInCell())
            return false;
        const ESM::FormKeyResolver resolver(gameWorld.mContentFiles);
        return std::ranges::any_of(opponents, [&](const ESM::FormKey& opponent) {
            Ptr actorPtr;
            if (opponent.isDynamic())
                actorPtr = gameWorld.mWorldModel.getDynamicNativePtr(opponent);
            else if (const auto id = resolver.toFormId(opponent))
                actorPtr = gameWorld.mWorldModel.getPtr(*id);
            return actorPtr.isInCell() && actorPtr.getRefData().isEnabled() && actorPtr.getCellRef().getCount() != 0
                && (actorPtr.getCell() == gameWorld.getPlayerConstPtr().getCell()
                    || (gameWorld.mWorldScene && gameWorld.mWorldScene->isCellActive(*actorPtr.getCell())));
        });
    }
}

namespace Oblivion
{
    namespace
    {
        bool canActivate(MWWorld::World& world, const MWWorld::Ptr& player, const MWWorld::Ptr& toActivate)
        {
            // The action already owns the sleeper until the feeding track
            // ends. Repeated activation must not bring back the choices.
            if (MWRender::OblivionNpcAnimation::vampireFeedProgress(world))
                return false;
            // The horse is below the mounted camera and usually outside the
            // activation ray. Consume Activate before dispatching a target.
            if (auto* ai = MWMechanics::packageService(world))
            {
                const auto* state = ai->state(player);
                if (state && !state->mMount.isNull())
                {
                    ai->dismountHorse(player);
                    return false;
                }
            }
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
                MWWorld::Game::requestFurnitureExit(world);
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
                MWWorld::Game::usePlayerSkill(world, ESM4::AV::Acrobatics, 0);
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
                if (auto dropped = MWWorld::Game::dropInventoryLooseItem(world, actor, item, count, x, y))
                    return dropped;
                if (auto dropped = MWWorld::Game::dropInventoryIngredient(world, actor, item, count, x, y))
                    return dropped;
                // The shared stack move cannot rebind an inventory script to
                // a world reference. Debiting its owner would break the next save.
                if (!item.isEmpty() && !item.getCellRef().getNativeScriptOwner().isNull())
                {
                    Log(Debug::Warning) << "TES4 inventory drop requires script transfer: "
                                        << item.getCellRef().getRefId();
                    return std::optional<MWWorld::Ptr>(std::in_place);
                }
                return std::optional<MWWorld::Ptr>{};
            },
            .mYaw = [](MWWorld::World& world, float yaw) { return MWWorld::Game::rotateFurnitureView(world, yaw); },
            .mCanActivate = &canActivate,
            .mInCombat = [](const MWWorld::World& world, const MWWorld::Ptr& actor) {
                return MWWorld::Game::isInCombat(world, actor);
            },
            .mSpendJump = [](MWWorld::World& world, const MWWorld::Ptr& actor) {
                return MWWorld::Game::spendJumpFatigue(world, actor);
            },
            .mPlayerJump = &playerJump,
            .mNightEye = [](const MWWorld::World& world) {
                // NEYE is a switch. Scale the ambient boost for the extra
                // gain of the stock three-channel Night-Eye pass. Calibrated
                // against the lit and unlit prison walls. Multiple sources
                // extend coverage without multiplying the intensity.
                constexpr float ambient = 0.45f;
                const auto* combat = MWMechanics::combatService(world);
                return combat && combat->findActorValues(ESM::FormKey::dynamic("player", 1))
                        && combat->getPlayerValue(ESM4::AV::NightEyeBonus) > 0
                    ? ambient : 0.f;
            },
            .mNightEyeColor = [](const VFS::Manager& vfs) {
                for (const auto& path : vfs.getRecursiveDirectoryIterator(VFS::Path::NormalizedView("shaders/")))
                {
                    if (!path.value().starts_with("shaders/shaderpackage") || !path.value().ends_with(".sdp"))
                        continue;
                    if (const auto tint = Ui::readNightEyeColor(*vfs.get(path)))
                        return *tint;
                }
                return osg::Vec3f();
            },
        };
        return actions;
    }
}

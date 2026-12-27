#include <games/oblivion/world/game.hpp>
#include "windows.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwgui/dialoguerules.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <games/oblivion/scene/oblivioneffectshader.hpp>
#include <games/oblivion/scene/oblivionnpcanimation.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <cmath>

namespace
{
    void beginDialogue(const MWWorld::Ptr& actor)
    {
        auto world = MWBase::Environment::get().getWorld();
        if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto& position = actor.getRefData().getPosition();
            const auto toPlayer = world->getPlayerPtr().getRefData().getPosition().asVec3() - position.asVec3();
            // The dialogue menu pauses locomotion, including a walking speaker's turn.
            const auto& stats = actor.getClass().getCreatureStats(actor);
            auto* animation = dynamic_cast<MWRender::OblivionNpcAnimation*>(world->getAnimation(actor));
            if (animation && std::hypot(toPlayer.x(), toPlayer.y()) > 0.01f
                && !stats.getKnockedDown() && !stats.isParalyzed() && !stats.getAiSequence().isInCombat()
                && !world->isSwimming(actor) && animation->beginStandingDialogue())
            {
                world->rotateObject(actor, { position.rot[0], position.rot[1], std::atan2(toPlayer.x(), toPlayer.y()) });
                animation->setHeadYaw(0.f);
                animation->setHeadPitch(0.f);
                animation->runAnimation(0.f);
            }
            auto* camera = world->getCamera();
            if (camera && (camera->getMode() == MWRender::Camera::Mode::FirstPerson
                           || camera->getMode() == MWRender::Camera::Mode::ThirdPerson))
            {
                // A close-up puts the camera inside the through-wall particles.
                // Clear only this speaker's marker while dialogue pauses play.
                // The next actor update restores it if Detect Life is still active.
                if (animation && animation->getObjectRoot())
                    MWRender::removeOblivionParticleShader(*animation->getObjectRoot(), "LifeDetected");
                if (animation && actor.isInCell() && !actor.getCell()->isExterior())
                    animation->lightDialoguePortrait();
                // A package can initiate dialogue from behind the player. Frame the speaker
                // above the response pane, including models without an animated head node.
                const auto feet = actor.getRefData().getPosition().asVec3();
                auto head = world->getActorHeadTransform(actor).getTrans();
                if (head == feet)
                    head.z() += 1.8f * world->getHalfExtents(actor, true).z();
                const osg::Vec3d offset = osg::Vec3d(feet + (head - feet) * 0.83f) - camera->getPosition();
                const auto distance = std::hypot(offset.x(), offset.y());
                auto* native = dynamic_cast<MWWorld::World*>(static_cast<MWBase::World*>(world));
                if (distance > 0.01)
                {
                    const float yaw = static_cast<float>(std::atan2(offset.x(), offset.y()));
                    const float pitch = -static_cast<float>(std::atan2(offset.z(), distance));
                    const auto player = world->getPlayerPtr();
                    // A chair owns body rotation. Turn the seated look offset toward
                    // the speaker so the next furniture sample keeps the same view.
                    const float bodyYaw = native && MWWorld::Game::rotateFurnitureView(*native, yaw, true)
                        ? player.getRefData().getPosition().rot[2] : yaw;
                    world->rotateObject(player, { pitch, 0.f, bodyYaw });
                    camera->setYaw(-bodyYaw);
                    camera->setPitch(-pitch);
                }
                const bool seated = native && MWWorld::Game::getSitting(*native, actor.getCellRef().getFormKey(), actor) == 3;
                camera->frameDialogueSpeaker(actor, head, seated);
            }
        }
    }

    void endDialogue(const MWWorld::Ptr& actor)
    {
        const auto world = MWBase::Environment::get().getWorld();
        if (auto* camera = world->getCamera())
            camera->clearDialogueView();
        if (auto* animation = dynamic_cast<MWRender::OblivionNpcAnimation*>(world->getAnimation(actor)))
            animation->endDialoguePresentation();
    }

    void updateDialogue(const MWWorld::Ptr& actor, float dt)
    {
        auto world = MWBase::Environment::get().getWorld();
        if (actor.getType() == ESM::REC_NPC_4 && world->getTimeManager()->isPaused())
            if (auto* animation = dynamic_cast<MWRender::OblivionNpcAnimation*>(world->getAnimation(actor)))
                animation->updateFace(dt);
    }
}

namespace Oblivion
{
    const MWGui::DialogueRules& dialogueRules()
    {
        static const MWGui::DialogueRules rules{
            .mBegin = beginDialogue,
            .mEnd = endDialogue,
            .mUpdate = updateDialogue,
            .mDirectTopics = [](const MWWorld::Ptr& actor) {
                return actor.getType() == ESM::REC_NPC_4 || actor.getType() == ESM::REC_CREA4;
            },
            .mUseBarterLabel = [](const MWWorld::Ptr& actor) { return actor.getType() == ESM::REC_NPC_4; },
            .mNumberReplies = true,
            .mRestock = false, // Merchants use a linked chest and a fixed budget.
            .mShowDisposition = false,
            .mCheckCompanionLocal = false,
        };
        return rules;
    }
}

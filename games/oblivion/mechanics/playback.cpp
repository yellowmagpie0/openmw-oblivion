#include <games/oblivion/ui/windows.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <games/oblivion/scene/oblivioneffectshader.hpp>
#include <components/esm4/loadefsh.hpp>
#include <components/misc/constants.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <components/esm4/randomdraw.hpp>
#include <games/oblivion/rules/actiontiming.hpp>
#include <games/oblivion/rules/locomotiongroups.hpp>
#include <components/esm4/weapontype.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/gamehours.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/playerstate.hpp>
/*
 * OpenMW - The completely unofficial reimplementation of Morrowind
 *
 * This file (character.cpp) is part of the OpenMW package.
 *
 * OpenMW is distributed as free software: you can redistribute it
 * and/or modify it under the terms of the GNU General Public License
 * version 3, as published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * version 3 along with this program. If not, see
 * https://www.gnu.org/licenses/ .
 */

#include "playback.hpp"
#include "oblivionai.hpp"
#include "magichit.hpp"
#include "spellrules.hpp"
#include "../scripts/oblivionscriptmanager.hpp"
#include <apps/openmw/mwmechanics/characterframe.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>

#include <games/oblivion/world/oblivioncombatdata.hpp>

#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadmgef.hpp>

#include <apps/openmw/mwsound/nativeaudioutils.hpp>
#include <components/esm4/loadsoun.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>
#include <components/esm4/animationblend.hpp>

#include <array>
#include <bit>
#include <unordered_set>

#include <components/esm/records.hpp>
#include <components/misc/mathutil.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/rng.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/misc/strings/conversion.hpp>

#include <components/settings/values.hpp>

#include <components/sceneutil/positionattitudetransform.hpp>
#include <components/sceneutil/keyframe.hpp>
#include <components/sceneutil/morphgeometry.hpp>

#include <apps/openmw/mwrender/animation.hpp>
#include <games/oblivion/scene/oblivionmeleeprojection.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>

#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/spellcaststate.hpp>

#include <apps/openmw/mwmechanics/actorutil.hpp>
#include "oblivioncombat.hpp"
#include <games/oblivion/mechanics/oblivionmagiccaster.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/mechanics/oblivioncharactergen.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadbook.hpp>
#include "oblivionmelee.hpp"
#include <set>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <apps/openmw/mwlua/localscripts.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadcrea.hpp>
#include <apps/openmw/mwmechanics/aicombataction.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwmechanics/security.hpp>
#include <apps/openmw/mwmechanics/spellcasting.hpp>
#include <apps/openmw/mwmechanics/weapontype.hpp>

namespace
{
    struct NativeMeleePlayback
    {
        float mBegin, mEnd, mFrequency, mTimelineBegin, mTimelineEnd;
        std::array<float, 4> mKeys;
        std::uint8_t mBlendFrames;
        std::array<float, 3> mPowerKeys{};

        float retirementDuration() const
        {
            const auto frames = std::bit_cast<std::int8_t>(mBlendFrames);
            return ESM4::meleeBlendSeconds(frames);
        }

        float rendererTime(float output) const
        {
            if (output <= mBegin)
                return mTimelineBegin;
            if (output >= mEnd)
                return mTimelineEnd;
            const float fraction = (output - mBegin) / (mEnd - mBegin);
            return mTimelineBegin + fraction * (mTimelineEnd - mTimelineBegin);
        }
    };

    std::vector<ESM4::MeleeTextKey> nativeRawKeys(const SceneUtil::ControllerSequenceMetadata& metadata)
    {
        std::vector<ESM4::MeleeTextKey> keys;
        keys.reserve(metadata.mTextKeys.size());
        for (const auto& [time, text] : metadata.mTextKeys)
            keys.push_back({time, text});
        return keys;
    }

    std::optional<NativeMeleePlayback> nativeMeleePlayback(MWRender::Animation& animation,
        std::string_view group, bool power, bool counter = false)
    {
        const auto* metadata = animation.getControllerSequenceMetadata(group);
        if (!metadata || metadata->mCycleType != 2)
            return {};
        for (float value : {metadata->mStartTime, metadata->mStopTime, metadata->mFrequency,
                 metadata->mTimelineStart, metadata->mTimelineStop})
            if (!std::isfinite(value))
                return {};
        if (metadata->mStopTime <= metadata->mStartTime || metadata->mFrequency <= 0
            || metadata->mTimelineStart < 0 || metadata->mTimelineStop <= metadata->mTimelineStart
            || !std::isfinite(metadata->mStopTime - metadata->mStartTime)
            || !std::isfinite(metadata->mTimelineStop - metadata->mTimelineStart))
            return {};
        try
        {
            const auto raw = nativeRawKeys(*metadata);
            if (power)
            {
                const auto keys = counter ? ESM4::counterMeleeKeyTimes(raw) : ESM4::powerMeleeKeyTimes(raw);
                if (keys.mMatchedCount != keys.mTimes.size()) return {};
                (void)ESM4::advancePowerMeleePhase(ESM4::PowerMeleePhase::Start, 0, 0, keys.mTimes);
                return NativeMeleePlayback{metadata->mStartTime, metadata->mStopTime, metadata->mFrequency,
                    metadata->mTimelineStart, metadata->mTimelineStop, {}, ESM4::meleeBlendFrames(raw), keys.mTimes};
            }
            const auto keys = ESM4::ordinaryMeleeKeyTimes(raw);
            if (keys.mMatchedCount != keys.mTimes.size())
                return {};
            (void)ESM4::advanceOrdinaryMeleePhase(ESM4::OrdinaryMeleePhase::Start, 0, 0, keys.mTimes);
            return NativeMeleePlayback{metadata->mStartTime, metadata->mStopTime, metadata->mFrequency,
                metadata->mTimelineStart, metadata->mTimelineStop, keys.mTimes, ESM4::meleeBlendFrames(raw)};
        }
        catch (const std::invalid_argument&)
        {
            return {};
        }
    }

}

namespace MWMechanics
{
    class CharacterController::SessionPlayback final : public CharacterPlayback
    {
        CharacterController& mController;
        bool mLifeDetected = false;
        bool mDetectionShaderFailed = false;
        bool updateOblivionWeaponState(float duration);
        bool updateOblivionSpellCast(float duration);
        bool updateOblivionCreatureSpellCast(MWWorld::World& world, float duration);
        bool updateOblivionStaffCast(float duration);
        bool updateOblivionBow(float duration);
        std::string mOblivionBowGroup;
        std::uint64_t mOblivionRenderedBow = 0;
        bool mOblivionBowOwnsFrameClock = false;
        std::string mOblivionCastGroup; // Renderer binding only; service owns pending cast.
        bool mStaffChargeWarning = false;
        void persistOblivionMeleeProgress() const;
        void dispatchOblivionMeleeContact();
        bool tryOblivionBlockingDodge(unsigned movementFlags);
        void bindOblivionBlockingDodge();
        void advanceOblivionMeleePlayback(float duration);
        bool bindOblivionMeleeReaction();
        bool advanceOblivionMeleeReactionFrame(float duration);
        void bindOblivionHeldBlock();
        void finishOblivionMeleePlayback();
        std::string mOblivionBlockGroup; // Render binding; held input is not saved.
        std::string mOblivionDodgeGroup;
        std::uint64_t mOblivionRenderedStrike = 0; // Render binding only; service owns the strike.
        std::uint64_t mOblivionRenderedReaction = 0;
        std::string mOblivionReactionGroup;
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> mOblivionPoseSnapshot;
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> mOblivionPassivePoseSnapshot;
        std::vector<std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot>> mOblivionHeldPoseBindings;
        std::vector<std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot>> mOblivionFirstPersonHeldPoseBindings;
        bool mOblivionMeleeProjection = false;
        bool mOblivionFurnitureActive = false;
        bool mOblivionRiderActive = false;
        std::uint64_t mOblivionFirstPersonRenderedReaction = 0;
        std::string mOblivionFirstPersonReactionGroup;
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> mOblivionFirstPersonPoseSnapshot;
        std::shared_ptr<const ESM4::RuntimeMeleePoseSnapshot> mOblivionFirstPersonPassivePoseSnapshot;
        bool mOblivionFirstPersonMeleeProjection = false;
        std::uint64_t mOblivionFirstPersonRenderedStrike = 0;
        std::string mOblivionFirstPersonStrikeGroup;
        void cancelOblivionCombatInput();

    public:
        explicit SessionPlayback(CharacterController& controller)
            : mController(controller)
        {
        }

        static constexpr bool sVerticalLaunch = true;

        void update(float duration) override
        {
            // Attack and Block adjust the distance of a suspended object.
            if (auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
                world && mController.mPtr == world->getPlayerPtr() && Oblivion::holdingWithTelekinesis(*world))
                mController.setAttackingOrSpell(false);
            mController.updateFrame(*this, duration);
            updateLifeDetection(duration);
        }

        void updateLifeDetection(float duration)
        {
            const auto& actor = mController.mPtr;
            if (!mController.mAnimation || mDetectionShaderFailed || !actor.isInCell()
                || (actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4))
                return;
            auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
            const auto* combat = world ? MWMechanics::combatService(*world) : nullptr;
            if (!combat || !combat->findActorValues(ESM::FormKey::dynamic("player", 1)))
                return;
            const float range = combat->getPlayerValue(ESM4::AV::DetectLifeRange) * Constants::UnitsPerFoot;
            if (range <= 0 && !mLifeDetected)
                return;
            auto* model = mController.mAnimation->getObjectRoot();
            if (!model)
                return;
            // LifeDetected is the through-wall particle effect on the living
            // subject. The spell's own hit art belongs to the caster.
            constexpr std::string_view id = "LifeDetected";
            const auto player = world->getPlayerPtr();
            if (range <= 0 || actor == player || !actor.getRefData().isEnabled()
                || (player.getRefData().getPosition().asVec3() - actor.getRefData().getPosition().asVec3()).length2()
                    > range * range || actor.getClass().getCreatureStats(actor).isDead())
            {
                if (mLifeDetected)
                    MWRender::removeOblivionParticleShader(*model, id);
                mLifeDetected = false;
                return;
            }
            const auto key = world->getStore().findEsm4FormKey(id);
            const auto* shader = key ? world->getStore().search<ESM4::EffectShader>(*key) : nullptr;
            if (!shader || (shader->mFlags & ESM4::Rec_Deleted))
                return;
            try
            {
                MWRender::advanceOblivionParticleShader(*model, id, *shader,
                    *MWBase::Environment::get().getResourceSystem(), 0, duration);
                mLifeDetected = true;
            }
            catch (const std::exception& error)
            {
                mDetectionShaderFailed = true;
                Log(Debug::Warning) << "Cannot display LifeDetected: " << error.what();
            }
        }
        void cancel() override { cancelOblivionCombatInput(); }
        void persist() const override { persistOblivionMeleeProgress(); }
        void beginFrame() { mOblivionBowOwnsFrameClock = false; }
        bool tryDodge(unsigned flags) { return tryOblivionBlockingDodge(flags); }
        bool weaponState(float duration) { return updateOblivionWeaponState(duration); }
        void beforeAnimation(float duration)
        {
            dispatchOblivionMeleeContact();
            advanceOblivionMeleePlayback(duration);
        }
        void afterAnimation()
        {
            persistOblivionMeleeProgress();
            finishOblivionMeleePlayback();
        }

        std::string idleGroup(IdleStance stance) const override
        {
            std::string nativeIdle;
            switch (mController.mWeaponType)
            {
                case ESM::Weapon::HandToHand: nativeIdle = "handtohandidle"; break;
                case ESM::Weapon::LongBladeOneHand: nativeIdle = "onehandidle"; break;
                case ESM::Weapon::LongBladeTwoHand: nativeIdle = "twohandidle"; break;
                case ESM::Weapon::MarksmanBow: nativeIdle = "bowidle"; break;
                case ESM::Weapon::BluntTwoWide: nativeIdle = "staffidle"; break;
                default: nativeIdle = "idle"; break;
            }
            const auto available = [&](const std::string& group) {
                const auto* metadata = mController.mAnimation->getControllerSequenceMetadata(group);
                return metadata && metadata->mCycleType == 0 && mController.mAnimation->hasAnimation(group);
            };
            // TES4 prefixes the weapon family with the stance. Use the
            // matching KF in both views so changing weapons while crouched
            // also updates the visible hands.
            if (stance != IdleStance::Standing)
            {
                std::string group = (stance == IdleStance::Sneaking ? "sneak" : "swim") + nativeIdle;
                if (available(group))
                    return group;
            }
            return available(nativeIdle) ? nativeIdle : std::string{};
        }

        std::string_view selectedIdle() const override
        {
            if (const auto* world = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull()))
                if (const auto* scripts = MWWorld::scriptHost(*world); scripts && mController.mPtr.getClass().isActor())
                    return scripts->selectedIdleAnimation(mController.mPtr);
            return {};
        }

        bool loops(std::string_view group) const override
        {
            const auto& object = mController.mPtr;
            if (!ESM::isESM4Rec(static_cast<ESM::RecNameInts>(object.getType())) || object.getClass().isActor())
                return false;
            const auto* sequence = mController.mAnimation->getControllerSequenceMetadata(group);
            return sequence && sequence->mCycleType == 0;
        }

        bool attackPreparing(bool fallback) const override
        {
            auto* world = dynamic_cast<MWWorld::World*>(
                MWBase::Environment::get().getWorld().operator MWBase::World*());
            auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
                ? MWMechanics::combatService(*world) : nullptr;
            if (service)
            {
                const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                    : mController.mPtr.getCellRef().getFormKey();
                const auto* state = service->findMeleeState(actor);
                if (state && state->mStrike
                    && state->mStrike->mKind <= ESM4::MeleeStrikeKind::Right)
                    return state->mStrike->mOrdinaryPhase == ESM4::OrdinaryMeleePhase::Start;
            }
            return fallback;
        }

        void setLight(float light)
        {
            const ESM4::Light* lightDefinition = nullptr;
            if (auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
                world && world->getGameProfile() == ESM::GameProfile::Oblivion)
            {
                const auto* combat = MWMechanics::combatService(*world);
                const auto key = mController.mPtr == getPlayer() ? ESM::FormKey::dynamic("player", 1)
                    : mController.mPtr.getCellRef().getFormKey();
                if (const auto* values = combat ? combat->findActorValues(key) : nullptr)
                {
                    const auto& store = world->getStore();
                    const auto consider = [&](const ESM::FormKey& source, float magnitude) {
                        if (magnitude <= light && lightDefinition)
                            return;
                        if (const auto* definition = store.get<ESM4::Light>().search(source))
                        {
                            lightDefinition = definition;
                            light = magnitude;
                        }
                    };
                    for (const auto& potion : values->mPotionLightEffects)
                        consider(potion.mLight, potion.mMagnitude);
                    for (const auto& effect : values->mTimedMagic)
                    {
                        if (effect.mCode != ESM::fourCC("LGHT"))
                            continue;
                        const auto* setting = MWWorld::oblivionWeaponEffect(store, effect.mCode);
                        if (setting && setting->mData && setting->mData->mLight)
                            consider(*setting->mData->mLight, effect.mMagnitude);
                    }
                }
            }
            mController.mAnimation->setLightEffect(light, lightDefinition);
        }

        void adjustVisibility(float& visibility, float& alpha, float& chameleon) const override
        {
            const auto world = MWBase::Environment::get().getWorld();
            const auto key = mController.mPtr == getPlayer() ? ESM::FormKey::dynamic("player", 1)
                : mController.mPtr.getCellRef().getFormKey();
            auto* implementation = dynamic_cast<MWWorld::World*>(static_cast<MWBase::World*>(world));
            const auto* combat = implementation ? MWMechanics::combatService(*implementation) : nullptr;
            const auto* values = combat ? combat->findActorValues(key) : nullptr;
            constexpr float invisiblePlayerAlpha = 0.25f;
            constexpr float minChameleonAlpha = 0.25f;
            constexpr float maxChameleonAlpha = 0.75f;
            if (values
                && ESM4::composeActorValue(values->mValues[ESM4::AV::Invisibility], values->mOwner, values->mProcess)
                    > 0.f)
                alpha = mController.mPtr == getPlayer() ? invisiblePlayerAlpha : 0.f;
            chameleon = values ? std::clamp(ESM4::composeActorValue(values->mValues[ESM4::AV::Chameleon],
                values->mOwner, values->mProcess), 0.f, float(ESM4::FullPercent)) : 0.f;
            if (const auto* scripts = implementation ? MWWorld::scriptHost(*implementation) : nullptr)
                visibility = std::min(visibility, scripts->scriptedActorAlpha(key));
            if (chameleon > 0 && mController.mPtr == getPlayer())
            {
                const float projected
                    = alpha * std::clamp(1.f - chameleon / ESM4::FullPercent, minChameleonAlpha, maxChameleonAlpha);
                Log(Debug::Verbose) << "M16 Chameleon visibility: magnitude=" << chameleon << " alpha=" << projected;
            }
        }

        bool consumeTextKey(std::string_view groupname, std::string_view evt) override
        {
            if (evt == "hit" || evt.starts_with("a:") || evt == std::string(groupname) + ": hit")
                return true;
            if (!Misc::StringUtils::ciStartsWith(evt, "sound: "))
                return false;
            const auto* sound = MWSound::resolveNativeAnimationSound(
                MWBase::Environment::get().getWorld()->getStore(), evt.substr(7));
            if (sound)
                MWBase::Environment::get().getSoundManager()->playSound3D(mController.mPtr, sound->mId, 1.f, 1.f);
            return true;
        }

        bool consumeJump(MWBase::World& world)
        {
            // Read after Lua player control so a queued jump survives until physics consumes it.
            return Oblivion::playerState(world.getPlayer()).consumeJumpRequest();
        }

        void athleticsTick(const MWWorld::Class&, int usage)
        {
            MWWorld::recordOblivionCharacterGenerationSkillUse(mController.mPtr, ESM::Skill::Athletics, usage, 1.f);
        }

        void advanceAthletics(MWBase::World& world, const MWWorld::Class& cls, bool inwater, float duration)
        {
            auto* native = dynamic_cast<MWWorld::World*>(&world);
            const auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
            const auto* life = combat ? combat->findActorLife(ESM::FormKey::dynamic("player", 1)) : nullptr;
            if (life && life->mPhase == ESM4::ActorLifePhase::Alive)
            {
                // Store fractional use in native skill progress each
                // frame, rather than losing a partial second on load.
                MWWorld::Game::usePlayerSkill(*native, ESM4::AV::Athletics, inwater ? 1 : 0, duration);
                Log(Debug::Verbose) << "M16 Athletics use: usage=" << (inwater ? 1 : 0)
                    << " seconds=" << duration << " experience="
                    << cls.getNpcStats(mController.mPtr).getSkill(ESM::Skill::Athletics).getProgress();
            }
        }

        bool bindRiderPose(MWWorld::World& world)
        {
            const auto* ai = packageService(world);
            const auto* rider = ai ? ai->state(mController.mPtr) : nullptr;
            if (!rider || rider->mMount.isNull())
                return false;
            const auto horse = ai->resolveReference(rider->mMount);
            const auto* mount = horse.isEmpty() ? nullptr : std::as_const(world).getAnimation(horse);
            if (!mount)
                return false;

            // Use the horse's existing clock. Starting an independent walk
            // here would drift at turns and replay the horse's sound keys.
            auto& view = *mController.mAnimation;
            const auto gait = mount->getActiveGroup(MWRender::BoneGroup_LowerBody);
            std::string group = "rider_" + std::string(gait);
            float time = mount->getCurrentTime(gait);
            if (time < 0 || !view.hasAnimation(group))
            {
                group = "rider_idle";
                if (!view.hasAnimation(group))
                    return false;
                time = 0;
            }
            if (!mOblivionRiderActive)
            {
                cancelOblivionCombatInput();
                mController.resetCurrentHitState();
                mController.resetCurrentIdleState();
                mController.resetCurrentMovementState();
            }
            const MWRender::Animation::NativeSequenceLayer body{ .mGroup = std::move(group), .mTime = time };
            return view.setNativeSequenceLayersForViews(std::span(&body, 1), {});
        }

        bool updatePose(MWBase::World& base, const MWWorld::Class& cls, float duration, bool& nativeRecovery)
        {
            auto* nativeWorld = static_cast<MWWorld::World*>(&base);
            if (cls.isActor())
            {
                nativeRecovery = MWWorld::Game::updateActorRecovery(*nativeWorld, *mController.mAnimation, mController.mPtr,
                    mController.mSkipAnim && !mController.isScriptedAnimPlaying() ? 0.f : duration);
                if (nativeRecovery)
                {
                    if (!mController.mRecovering)
                    {
                        // Physical admission has already withdrawn native
                        // ownership. Retire the controller's rendered groups
                        // too, including the independent first-person view.
                        const auto interruptedWeapon = mController.mCurrentWeapon;
                        cancelOblivionCombatInput();
                        if (!interruptedWeapon.empty())
                            mController.mAnimation->disable(interruptedWeapon, MWRender::Animation::PlaybackScope::ThisView);
                    }
                    mController.mHitState = CharState_KnockOut;
                    cls.getCreatureStats(mController.mPtr).setKnockedDown(true);
                }
                else if (mController.mRecovering)
                {
                    const auto interruptedWeapon = mController.mCurrentWeapon;
                    cancelOblivionCombatInput();
                    if (!interruptedWeapon.empty())
                        mController.mAnimation->disable(interruptedWeapon, MWRender::Animation::PlaybackScope::ThisView);
                    mController.resetCurrentHitState(); mController.resetCurrentIdleState(); mController.resetCurrentMovementState();
                    cls.getCreatureStats(mController.mPtr).setKnockedDown(false);
                    cls.getCreatureStats(mController.mPtr).setHitRecovery(false);
                }
                mController.mRecovering = nativeRecovery;
            }
            if (!nativeRecovery && cls.isNpc() && !cls.getCreatureStats(mController.mPtr).isDead()
                && bindRiderPose(*nativeWorld))
            {
                mOblivionRiderActive = true;
                mController.mAnimation->runAnimation(duration);
                nativeWorld->queueMovement(mController.mPtr, osg::Vec3f());
                return true;
            }
            if (mOblivionRiderActive)
            {
                if (!nativeRecovery)
                    mController.mAnimation->setNativeSequenceLayersForViews({}, {});
                mOblivionRiderActive = false;
            }
            const bool furniture = MWWorld::Game::getPlayerSitting(*nativeWorld) && mController.mPtr == nativeWorld->getPlayerPtr();
            if (furniture && !mOblivionFurnitureActive && !nativeRecovery)
            {
                cancelOblivionCombatInput();
                mController.resetCurrentHitState(); mController.resetCurrentIdleState(); mController.resetCurrentMovementState();
            }
            const bool active = mController.mPtr == nativeWorld->getPlayerPtr()
                ? MWWorld::Game::updatePlayerFurniture(*nativeWorld, *mController.mAnimation, mController.mPtr, duration, nativeRecovery)
                : MWWorld::Game::updateNpcFurniture(*nativeWorld, *mController.mAnimation, mController.mPtr, duration, nativeRecovery);
            if (active && !mOblivionFurnitureActive && !furniture)
            {
                cancelOblivionCombatInput();
                mController.resetCurrentHitState(); mController.resetCurrentIdleState(); mController.resetCurrentMovementState();
            }
            if (active)
            {
                auto& input = cls.getMovementSettings(mController.mPtr);
                std::fill(std::begin(input.mPosition), std::end(input.mPosition), 0.f);
                input.mRotation[2] = 0;
                mController.mAnimation->setHeadYaw(0); mController.mAnimation->setHeadPitch(0);
                // The chair owns explicit body samples and motion. Ordinary
                // hand/unequip clocks must still finish so POV can change.
                mController.mAnimation->runAnimation(duration);
                nativeWorld->queueMovement(mController.mPtr, osg::Vec3f());
                mOblivionFurnitureActive = true;
                return true;
            }
            if (mOblivionFurnitureActive)
            {
                // Recovery has already published its knockout state and pose.
                // Retiring the chair must not reset that incoming owner.
                if (!nativeRecovery)
                {
                    mController.resetCurrentHitState(); mController.resetCurrentIdleState(); mController.resetCurrentMovementState();
                }
                mOblivionFurnitureActive = false;
            }
            return false;
        }
    };

    void CharacterController::SessionPlayback::persistOblivionMeleeProgress() const
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation || !mOblivionRenderedStrike)
            return;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        const auto* state = service->findMeleeState(actor);
        if (state && state->mStrike && state->mStrike->mActionId == mOblivionRenderedStrike)
        {
            // Native timing publishes its final frame target before callbacks.
            // Intermediate shared text-key positions are not its authority.
            if (state->mStrike->mSequenceTiming)
                return;
            const float time = mController.mAnimation->getCurrentTime(state->mStrike->mAnimationGroup);
            if (std::isfinite(time) && time >= state->mStrike->mAnimationTime)
                service->updateMeleeAnimation(mOblivionRenderedStrike, actor, time);
        }
    }

    void CharacterController::SessionPlayback::dispatchOblivionMeleeContact()
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mOblivionRenderedStrike || mController.mSkipAnim || !mController.mAnimation)
            return;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        if (!service->isMeleeContactPending(mOblivionRenderedStrike, actor))
            return;
        const auto strike = *service->findMeleeState(actor)->mStrike;
        float weaponWeight = 0;
        const ESM4::Weapon* weapon = nullptr;
        if (!mController.mWeapon.isEmpty())
        {
            const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                world->getStore(), mController.mWeapon.getCellRef().getRefId());
            const auto* form = id.getIf<ESM::FormId>();
            weapon = form ? world->getStore().get<ESM4::Weapon>().search(*form) : nullptr;
            if (!weapon || !ESM4::WeaponType::melee(weapon->mData.type)
                || ESM::FormKeyResolver(world->getContentFiles()).toFormKey(*form) != strike.mWeaponBase)
                return;
            weaponWeight = weapon->mData.weight;
        }
        else if (!strike.mWeaponBase.isNull())
            return;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : world->getStore().get<ESM4::GameSetting>())
            if (seen.insert(record.mId).second)
                settings.push_back(world->getStore().get<ESM4::GameSetting>().search(record.mId));
        const auto reachSettings = ESM4::buildMeleeReachSettings(settings);
        const float placed = mController.mPtr.getCellRef().getScale();
        osg::Vec3f scale(placed, placed, placed);
        mController.mPtr.getClass().adjustScale(mController.mPtr, scale, true);
        const bool creature = mController.mPtr.getType() == ESM::REC_CREA4;
        const auto* natural = creature ? mController.mPtr.get<ESM4::Creature>()->mBase : nullptr;
        if (natural && !natural->mAttackReach)
            return;
        const bool counter = strike.mKind == ESM4::MeleeStrikeKind::Counter;
        const float reach = counter ? ESM4::weaponMeleeReach(1.f, scale.z(), reachSettings)
            : weapon ? ESM4::weaponMeleeReach(weapon->mData.reach, scale.z(), reachSettings)
            : natural ? ESM4::creatureMeleeReach(*natural->mAttackReach,
                natural->mData.creatureType, scale.z(), reachSettings)
            : ESM4::unarmedMeleeReach(scale.z(), reachSettings);
        const float cost = counter ? 0.f : ESM4::attackFatigueCost(weaponWeight,
            !creature && strike.mKind >= ESM4::MeleeStrikeKind::StandingPower,
            ESM4::buildAttackFatigueSettings(settings));
        const auto fatigue = [&] {
            return mController.mPtr == world->getPlayerPtr()
                ? service->getPlayerValue(ESM4::AV::Fatigue)
                : service->getNonPlayerValue(mController.mPtr, ESM4::AV::Fatigue);
        };
        const float before = fatigue();
        MWWorld::Ptr selectedTarget;
        if (const auto* melee = service->findMeleeState(actor); !counter && melee && melee->mAiIntent)
        {
            const auto key = melee->mAiIntent->mTarget;
            auto* ai = packageService(*world);
            selectedTarget = key == ESM::FormKey::dynamic("player", 1) ? world->getPlayerPtr()
                : ai ? ai->resolveReference(key) : MWWorld::Ptr{};
            if (selectedTarget.isEmpty())
                return; // An unavailable owned target must never enumerate substitutes.
        }
        const auto contact = commitOblivionMeleeContact(*world, strike.mActionId, mController.mPtr, selectedTarget,
            reach, weaponWeight, oblivionNormalizedDifficulty(Settings::game().mDifficulty), mController.isSneaking());
        // Resolve sneak against the pre-contact state. A committed miss
        // also reveals the attacker, unlike a rejected attack request.
        if (contact)
            MWWorld::SpellRules::breakTimedInvisibility(*world, mController.mPtr);
        if (contact && !contact->mVictim.isEmpty() && mController.mPtr == world->getPlayerPtr())
        {
            if (auto* window = MWBase::Environment::get().getWindowManagerOrNull())
                window->setEnemy(contact->mVictim);
        }
        if (contact && contact->mVictim.isEmpty() && !counter)
        {
            // Stock TES4 melee KFs have no sound key. Emit after the contact
            // commits so repeated frames and restored completed strikes cannot replay it.
            // This uses the original Audio INI defaults; custom INI import is separate.
            const auto editorId = ESM4::nativeMeleeSwishSound(weapon
                ? std::optional<ESM4::WeaponSwishInput>{{ weapon->mData.weight, weapon->mData.speed }}
                : std::nullopt);
            if (const auto* sound = MWSound::resolveNativeAnimationSound(world->getStore(), editorId))
            {
                MWBase::Environment::get().getSoundManager()->playSound3D(mController.mPtr, sound->mId, 1.f, 1.f);
                Log(Debug::Verbose) << "M15 melee swish requested: actor=" << actor.serialize()
                                    << " id=" << strike.mActionId << " sound=" << editorId;
            }
        }
        if (contact && !contact->mHitSoundsEmitted)
            emitOblivionMeleeHitSounds(*world, strike.mActionId, mController.mPtr, *contact);
        if (contact)
            Log(Debug::Verbose) << (contact->mVictim.isEmpty() ? "M15 melee miss committed: actor="
                : "M15 melee hit committed: actor=") << actor.serialize()
                                << " id=" << strike.mActionId << " fatigue_cost=" << cost
                                << " before=" << before << " after=" << fatigue()
                                << " action=" << service->getProcessAction(actor)
                                << " health_damage=" << contact->mDamage.mHealth
                                << " fatigue_damage=" << contact->mDamage.mFatigue
                                << " block_fraction=" << contact->mBlockAbsorbedFraction
                                << " block_fatigue=" << contact->mBlockFatigueDebit
                                << " weapon_condition_write=" << contact->mWeaponConditionAfterWear.value_or(-1.f)
                                << " victim=" << (contact->mVictim.isEmpty() ? "none"
                                    : contact->mVictim == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1).serialize()
                                    : contact->mVictim.getCellRef().getFormKey().serialize())
                                << " victim_action=" << (contact->mVictim.isEmpty() ? -1
                                    : service->getProcessAction(contact->mVictim == world->getPlayerPtr()
                                        ? ESM::FormKey::dynamic("player", 1) : contact->mVictim.getCellRef().getFormKey()))
                                << " armor_condition_writes=" << contact->mArmorConditionWrites
                                << " combat_random_draws=" << contact->mRandomDraws;
    }

    bool CharacterController::SessionPlayback::bindOblivionMeleeReaction()
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation) return false;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        const auto* state = service->findMeleeState(actor);
        const auto bodyReaction = state ? state->mReaction : std::nullopt;
        const auto firstReaction = state && state->mFirstPerson ? state->mFirstPerson->mReaction : std::nullopt;
        auto* peer = mController.mAnimation->getPlaybackPeer();
        const auto firstStrike = state && state->mFirstPerson ? state->mFirstPerson->mStrike : std::nullopt;
        const bool firstFinished = firstStrike && (firstStrike->mKind == ESM4::MeleeStrikeKind::Counter
            ? firstStrike->mInactive : firstStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower
                ? firstStrike->mPowerPhase == ESM4::PowerMeleePhase::End
                : firstStrike->mOrdinaryPhase == ESM4::OrdinaryMeleePhase::End);
        if (!peer && (firstStrike || (state && state->mFirstPerson
                && (state->mFirstPerson->mPassiveSequence || !state->mFirstPerson->mRetiringSequences.empty()))))
            throw std::invalid_argument("native first-person strike has no renderer view");
        if (peer && mOblivionFirstPersonRenderedStrike && (!firstStrike || firstFinished
                || firstStrike->mActionId != mOblivionFirstPersonRenderedStrike
                || firstStrike->mAnimationGroup != mOblivionFirstPersonStrikeGroup))
        {
            peer->disable(mOblivionFirstPersonStrikeGroup, MWRender::Animation::PlaybackScope::ThisView);
            mOblivionFirstPersonRenderedStrike = 0;
            mOblivionFirstPersonStrikeGroup.clear();
        }
        // Native paired/Counter frames advance before the ordinary weapon
        // update. A restored body needs its event track as well as pose layers;
        // the uninterrupted contact path already installed this track.
        const auto bodyStrike = state ? state->mStrike : std::nullopt;
        const bool bodyFinished = bodyStrike && (bodyStrike->mKind == ESM4::MeleeStrikeKind::Counter
            ? bodyStrike->mInactive : bodyStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower
                ? bodyStrike->mPowerPhase == ESM4::PowerMeleePhase::End
                : bodyStrike->mOrdinaryPhase == ESM4::OrdinaryMeleePhase::End);
        if (bodyStrike && !bodyFinished && (firstStrike || bodyStrike->mKind == ESM4::MeleeStrikeKind::Counter)
            && !mController.mAnimation->getInfo(bodyStrike->mAnimationGroup))
        {
            const auto playback = nativeMeleePlayback(*mController.mAnimation, bodyStrike->mAnimationGroup,
                bodyStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower,
                bodyStrike->mKind == ESM4::MeleeStrikeKind::Counter);
            if (!playback || bodyStrike->mAnimationTime < playback->mTimelineBegin
                || bodyStrike->mAnimationTime > playback->mTimelineEnd)
                throw std::invalid_argument("native body strike cannot bind saved metadata/time");
            const float fraction = (bodyStrike->mAnimationTime - playback->mTimelineBegin)
                / (playback->mTimelineEnd - playback->mTimelineBegin);
            mController.mAnimation->play(bodyStrike->mAnimationGroup, Priority_Weapon, MWRender::BlendMask_All,
                false, 0.f, "start", "stop", fraction, 0, false, MWRender::Animation::PlaybackScope::ThisView,
                bodyStrike->mKind == ESM4::MeleeStrikeKind::Counter ? std::string_view(mOblivionBlockGroup)
                    : std::string_view{});
            mOblivionRenderedStrike = bodyStrike->mActionId;
            mController.mCurrentWeapon = bodyStrike->mAnimationGroup;
            Log(Debug::Verbose) << "M15 body strike bind: actor=" << actor.serialize()
                << " id=" << bodyStrike->mActionId << " time=" << bodyStrike->mAnimationTime;
        }
        if (firstStrike && !firstFinished && (mOblivionFirstPersonRenderedStrike != firstStrike->mActionId
                || !peer->getInfo(firstStrike->mAnimationGroup)))
        {
            const auto playback = nativeMeleePlayback(*peer, firstStrike->mAnimationGroup,
                firstStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower,
                firstStrike->mKind == ESM4::MeleeStrikeKind::Counter);
            if (!playback || firstStrike->mAnimationTime < playback->mTimelineBegin
                || firstStrike->mAnimationTime > playback->mTimelineEnd)
                throw std::invalid_argument("native first-person strike cannot bind saved metadata/time");
            const float fraction = (firstStrike->mAnimationTime - playback->mTimelineBegin)
                / (playback->mTimelineEnd - playback->mTimelineBegin);
            peer->play(firstStrike->mAnimationGroup, Priority_Weapon, MWRender::BlendMask_All,
                false, 0.f, "start", "stop", fraction, 0, false, MWRender::Animation::PlaybackScope::ThisView,
                firstStrike->mKind == ESM4::MeleeStrikeKind::Counter ? std::string_view(mOblivionBlockGroup)
                    : std::string_view{});
            mOblivionFirstPersonRenderedStrike = firstStrike->mActionId;
            mOblivionFirstPersonStrikeGroup = firstStrike->mAnimationGroup;
            Log(Debug::Verbose) << "M15 first-person strike bind: actor=" << actor.serialize()
                << " id=" << firstStrike->mActionId << " time=" << firstStrike->mAnimationTime;
        }
        if (firstReaction && !peer)
            throw std::invalid_argument("native first-person reaction has no renderer view");
        const std::string oldStrike = mOblivionRenderedStrike ? mController.mCurrentWeapon : std::string{};
        const auto bind = [&](MWRender::Animation& view, const auto& reaction, std::uint64_t& rendered,
                              std::string& group, auto& pose, bool firstPerson) {
            if (rendered && (!reaction || reaction->mContactId != rendered || reaction->mAnimationGroup != group))
            {
                const auto old = std::exchange(group, {});
                rendered = 0;
                pose.reset();
                if (!old.empty()) view.disable(old, MWRender::Animation::PlaybackScope::ThisView);
            }
            if (!reaction || reaction->mInactive) return false;
            if (rendered == reaction->mContactId && view.getInfo(reaction->mAnimationGroup)) return true;
            (void)captureOblivionMeleeSequenceMetadata(view, reaction->mAnimationGroup, true);
            const float start = view.getTextKeyTimeInGroup(reaction->mAnimationGroup,
                reaction->mAnimationGroup + ": start");
            const float stop = view.getTextKeyTimeInGroup(reaction->mAnimationGroup,
                reaction->mAnimationGroup + ": stop");
            if (start < 0 || stop <= start || reaction->mAnimationTime > stop)
                throw std::invalid_argument("native reaction cannot bind its saved renderer time");
            if (!firstPerson)
            {
                mOblivionRenderedStrike = 0;
                mController.mCurrentWeapon.clear();
                if (reaction->mKind != ESM4::MeleeReactionKind::BlockHit)
                {
                    const auto block = std::exchange(mOblivionBlockGroup, {});
                    if (!block.empty()) mController.mAnimation->disable(block);
                }
            }
            if (!oldStrike.empty()) view.disable(oldStrike, MWRender::Animation::PlaybackScope::ThisView);
            rendered = reaction->mContactId;
            group = reaction->mAnimationGroup;
            pose = reaction->mPoseSnapshot
                ? std::make_shared<const ESM4::RuntimeMeleePoseSnapshot>(*reaction->mPoseSnapshot) : nullptr;
            const float fraction = (std::max(start, reaction->mAnimationTime) - start) / (stop - start);
            // Ordinary BlockIdle stays resident; native per-bone priorities
            // project each reaction from its own resource and captured pose.
            if (peer)
                view.play(group, Priority_Hit, MWRender::BlendMask_All,
                    false, 0.f, "start", "stop", fraction, 0, false, MWRender::Animation::PlaybackScope::ThisView);
            else
                mController.playBlendedAnimation(group, Priority_Hit, MWRender::BlendMask_All,
                    false, 0.f, "start", "stop", fraction, 0);
            Log(Debug::Verbose) << "M15 reaction bind: actor=" << actor.serialize()
                                << " cause=" << reaction->mContactId << " group=" << reaction->mAnimationGroup
                                << " pose_tracks=" << (reaction->mPoseSnapshot ? reaction->mPoseSnapshot->mTracks.size() : 0)
                                << " view=" << (firstPerson ? "first" : "body");
            return true;
        };
        const bool body = bind(*mController.mAnimation, bodyReaction, mOblivionRenderedReaction,
            mOblivionReactionGroup, mOblivionPoseSnapshot, false);
        const bool first = peer && bind(*peer, firstReaction, mOblivionFirstPersonRenderedReaction,
            mOblivionFirstPersonReactionGroup, mOblivionFirstPersonPoseSnapshot, true);
        return body || first || (firstStrike && !firstFinished);
    }

    void CharacterController::SessionPlayback::bindOblivionHeldBlock()
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation) return;
        const bool player = mController.mPtr == world->getPlayerPtr();
        const auto actor = player ? ESM::FormKey::dynamic("player", 1) : mController.mPtr.getCellRef().getFormKey();
        const auto* state = service->findMeleeState(actor);
        if (!state) return;
        const auto bind = [&](MWRender::Animation& view, const auto& held) {
            for (const auto& entry : held)
            {
                if (!entry.resident() || view.getInfo(entry.mAnimationGroup)) continue;
                const auto source = captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                if (source.mCycle != ESM4::MeleeSequenceCycle::Loop)
                    throw std::invalid_argument("held-block binding lost its cyclic source");
                const float fraction = (entry.mAnimationTime - source.mTimelineBegin)
                    / (source.mTimelineEnd - source.mTimelineBegin);
                if (!std::isfinite(fraction) || fraction < 0 || fraction > 1)
                    throw std::invalid_argument("held-block binding cannot map its saved sample");
                // The event track follows native clock projection. Its legacy
                // priority must not evict the independent slot3 event track.
                view.play(entry.mAnimationGroup, Priority_Block, MWRender::BlendMask_All, false,
                    0.f, "start", "stop", fraction, std::numeric_limits<std::uint32_t>::max(), true,
                    MWRender::Animation::PlaybackScope::ThisView);
                Log(Debug::Verbose) << "M15 held binding: actor=" << actor.serialize()
                    << " group=" << entry.mAnimationGroup << " time=" << entry.mAnimationTime;
            }
        };
        bind(*mController.mAnimation, state->mHeldBlocks);
        if (state->mFirstPerson)
        {
            auto* peer = mController.mAnimation->getPlaybackPeer();
            if (!peer && std::any_of(state->mFirstPerson->mHeldBlocks.begin(), state->mFirstPerson->mHeldBlocks.end(),
                    [](const auto& held) { return !held.mInactive; }))
                throw std::invalid_argument("held first-person cache has no renderer view");
            if (peer) bind(*peer, state->mFirstPerson->mHeldBlocks);
        }
        const auto& active = player && world->isFirstPerson() && state->mFirstPerson
            ? state->mFirstPerson->mHeldBlocks : state->mHeldBlocks;
        const auto resident = std::find_if(active.begin(), active.end(), [](const auto& entry) { return entry.resident(); });
        if (resident != active.end()) mOblivionBlockGroup = resident->mAnimationGroup;
    }

    bool CharacterController::SessionPlayback::tryOblivionBlockingDodge(unsigned movementFlags)
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || mController.mPtr != world->getPlayerPtr() || !mController.mAnimation || mController.isScriptedAnimPlaying() || mController.mSkipAnim)
            return false;
        const auto input = MWBase::Environment::get().getInputManager();
        const auto* controls = MWBase::Environment::get().getLuaManager()->getActorControls(mController.mPtr);
        const auto actor = ESM::FormKey::dynamic("player", 1);
        const auto group = ESM4::requestedDodgeGroup(movementFlags);
        const auto mastery = MWWorld::resolveOblivionMeleeInputSettings(world->getStore()).mMastery;
        if (!ESM4::blockingDodgeAllowed({service->getPlayerBaseValue(ESM4::AV::Acrobatics), group,
                controls && controls->mBlock, MWBase::Environment::get().getWindowManager()->isGuiMode()
                    || !input->getControlSwitch("playercontrols") || !input->getControlSwitch("playerfighting")
                    || !input->getControlSwitch("playerjumping"),
                service->getProcessAction(actor) != ESM4::ProcessAction::Block, true, true}, mastery)) return false;
        if (packageService(*world) && packageService(*world)->isRidingHorse(mController.mPtr)) return false;
        const std::string name(ESM4::SequenceGroup::dodgeName(group));
        const float nominal = mController.mAnimation->getVelocity("walkforward");
        const float actorSpeed = mController.mPtr.getClass().getCurrentSpeed(mController.mPtr);
        const float rate = nominal > 0 ? actorSpeed / nominal : 1.f;
        if (!std::isfinite(rate) || rate <= 0) return false;
        const auto prepare = [&](MWRender::Animation& view) -> std::optional<ESM4::RuntimeDodgeView> {
            const auto* source = view.getControllerSequenceMetadata(name);
            const float begin = view.getTextKeyTimeInGroup(name, name + ": start");
            const float end = view.getTextKeyTimeInGroup(name, name + ": stop");
            if (!source || source->mCycleType != 2 || begin < 0 || end <= begin
                || source->mFrequency <= 0) return {};
            return ESM4::RuntimeDodgeView{name, begin, begin, end, rate * source->mFrequency};
        };
        const auto body = prepare(*mController.mAnimation);
        auto* peer = mController.mAnimation->getPlaybackPeer();
        const auto first = peer ? prepare(*peer) : std::nullopt;
        if (!body || !first) return false; // Player owns both real stock views.
        std::vector<OblivionMeleeSequenceMetadata> heldSources;
        const auto* previous = service->findMeleeState(actor);
        const auto collect = [&](const auto& held, MWRender::Animation& view, bool firstView) {
            for (const auto& entry : held) if (entry.resident())
            {
                auto source = captureOblivionMeleeSequenceMetadata(view, entry.mAnimationGroup, false);
                source.mFirstPerson = firstView;
                heldSources.push_back(std::move(source));
            }
        };
        if (previous)
        {
            collect(previous->mHeldBlocks, *mController.mAnimation, false);
            if (previous->mFirstPerson) collect(previous->mFirstPerson->mHeldBlocks, *peer, true);
        }
        if (!service->beginBlockingDodge(actor, {0, group, *body, first}, mastery, heldSources)) return false;
        // The ordinary jump impulse is suppressed, so debit its existing native
        // expenditure here exactly once. Rejected requests use the normal path.
        try { MWWorld::Game::spendJumpFatigue(*world, mController.mPtr); }
        catch (...) { service->endBlockingDodge(actor); throw; }
        const auto oldBlock = std::exchange(mOblivionBlockGroup, {});
        if (!oldBlock.empty()) mController.mAnimation->disable(oldBlock);
        bindOblivionBlockingDodge();
        Log(Debug::Verbose) << "M15 blocking dodge begin: group=" << name
            << " id=" << service->findMeleeState(actor)->mDodge->mActionId << " rate=" << rate;
        return true;
    }

    void CharacterController::SessionPlayback::bindOblivionBlockingDodge()
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation) return;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        const auto* state = service->findMeleeState(actor);
        const auto dodge = state ? state->mDodge : std::nullopt;
        if (mController.mDodgeAction && (!dodge || dodge->mActionId != mController.mDodgeAction))
        {
            mController.mDodgeAction = 0;
            const auto old = std::exchange(mOblivionDodgeGroup, {});
            mController.mAnimation->disable(old); // Authority cleared before observers run.
        }
        if (!dodge) return;
        auto* peer = mController.mAnimation->getPlaybackPeer();
        if (dodge->mFirstPerson && !peer) throw std::invalid_argument("blocking dodge lost first-person view");
        const auto bind = [&](MWRender::Animation& view, const ESM4::RuntimeDodgeView& sample) {
            const auto* source = view.getControllerSequenceMetadata(sample.mGroup);
            const float begin = view.getTextKeyTimeInGroup(sample.mGroup, sample.mGroup + ": start");
            const float end = view.getTextKeyTimeInGroup(sample.mGroup, sample.mGroup + ": stop");
            if (!source || begin != sample.mBegin || end != sample.mEnd)
                throw std::invalid_argument("blocking dodge changed its saved resource bounds");
            if (mController.mDodgeAction != dodge->mActionId || !view.getInfo(sample.mGroup))
            {
                // A normalized start can round back above the saved time.
                // Keep the initial track at or below it so even a zero-duration
                // first frame can publish the exact saved sample monotonically.
                float start = (sample.mTime - begin) / (end - begin);
                while (begin + (end - begin) * start > sample.mTime)
                    start = std::nextafter(start, 0.f);
                view.play(sample.mGroup, Priority_Knockdown, MWRender::BlendMask_All, false, 0.f,
                    "start", "stop", start, 0, false, MWRender::Animation::PlaybackScope::ThisView);
                view.setAnimationFrameTime(sample.mGroup, sample.mTime,
                    MWRender::Animation::PlaybackScope::ThisView);
                // Establish the saved accumulation origin without replaying
                // earlier events or displacement on the first continuation.
                view.runAnimation(0.f);
            }
        };
        bind(*mController.mAnimation, dodge->mBody);
        if (dodge->mFirstPerson) bind(*peer, *dodge->mFirstPerson);
        mController.mDodgeAction = dodge->mActionId;
        mOblivionDodgeGroup = dodge->mBody.mGroup;
    }

    bool CharacterController::SessionPlayback::advanceOblivionMeleeReactionFrame(float duration)
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation) return false;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        const auto active = [](const auto* state) {
            return state && (state->mDodge || state->mReaction || state->mPassiveSequence
                || (state->mStrike && (state->mStrike->mPoseSnapshot
                    || state->mStrike->mKind == ESM4::MeleeStrikeKind::Counter)) || !state->mRetiringSequences.empty()
                || std::any_of(state->mHeldBlocks.begin(), state->mHeldBlocks.end(), [](const auto& h) { return !h.mInactive; })
                || (state->mFirstPerson && (state->mFirstPerson->mReaction || state->mFirstPerson->mStrike
                    || state->mFirstPerson->mPassiveSequence || !state->mFirstPerson->mRetiringSequences.empty()
                    || std::any_of(state->mFirstPerson->mHeldBlocks.begin(), state->mFirstPerson->mHeldBlocks.end(),
                        [](const auto& h) { return !h.mInactive; }))));
        };
        const auto* state = service->findMeleeState(actor);
        auto* peer = mController.mAnimation->getPlaybackPeer();
        if (!active(state))
        {
            if (mOblivionMeleeProjection) mController.mAnimation->setNativeSequenceLayers({});
            if (peer && mOblivionFirstPersonMeleeProjection) peer->setNativeSequenceLayers({});
            mOblivionMeleeProjection = mOblivionFirstPersonMeleeProjection = false;
            mOblivionPassivePoseSnapshot.reset();
            mOblivionFirstPersonPassivePoseSnapshot.reset();
            mOblivionHeldPoseBindings.clear();
            mOblivionFirstPersonHeldPoseBindings.clear();
            return false;
        }
        bindOblivionBlockingDodge();
        bindOblivionMeleeReaction();
        bindOblivionHeldBlock();
        state = service->findMeleeState(actor);
        if (!active(state)) return false;
        std::array<std::set<std::string_view>, 2> groups;
        if (state->mDodge)
        {
            groups[0].insert(state->mDodge->mBody.mGroup);
            if (state->mDodge->mFirstPerson) groups[1].insert(state->mDodge->mFirstPerson->mGroup);
        }
        if (state->mReaction) groups[0].insert(state->mReaction->mAnimationGroup);
        if (state->mStrike) groups[0].insert(state->mStrike->mAnimationGroup);
        for (const auto& sequence : state->mRetiringSequences) groups[0].insert(sequence.mAnimationGroup);
        if (state->mFirstPerson && state->mFirstPerson->mReaction)
            groups[1].insert(state->mFirstPerson->mReaction->mAnimationGroup);
        if (state->mFirstPerson && state->mFirstPerson->mStrike)
        {
            groups[1].insert(state->mFirstPerson->mStrike->mAnimationGroup);
            if (state->mStrike) groups[0].insert(state->mStrike->mAnimationGroup);
        }
        if (state->mFirstPerson)
            for (const auto& sequence : state->mFirstPerson->mRetiringSequences)
                groups[1].insert(sequence.mAnimationGroup);
        if (state->mPassiveSequence) groups[0].insert(state->mPassiveSequence->group());
        if (state->mFirstPerson && state->mFirstPerson->mPassiveSequence)
            groups[1].insert(state->mFirstPerson->mPassiveSequence->group());
        for (const auto& held : state->mHeldBlocks) if (!held.mInactive) groups[0].insert(held.mAnimationGroup);
        if (state->mFirstPerson)
            for (const auto& held : state->mFirstPerson->mHeldBlocks)
                if (!held.mInactive) groups[1].insert(held.mAnimationGroup);
        std::vector<OblivionMeleeSequenceMetadata> metadata;
        for (unsigned view = 0; view < groups.size(); ++view)
            for (const auto group : groups[view])
            {
                const auto& reaction = view ? state->mFirstPerson->mReaction : state->mReaction;
                const auto& passive = view ? state->mFirstPerson->mPassiveSequence : state->mPassiveSequence;
                const auto* passiveReaction = passive
                    ? std::get_if<ESM4::RuntimeMeleeReaction>(&passive->mSequence) : nullptr;
                auto source = captureOblivionMeleeSequenceMetadata(view ? *peer : *mController.mAnimation, group,
                    (reaction && reaction->mAnimationGroup == group)
                        || (passiveReaction && passiveReaction->mAnimationGroup == group));
                source.mFirstPerson = view != 0;
                const auto& strike = view ? state->mFirstPerson->mStrike : state->mStrike;
                const auto* passiveStrike = passive
                    ? std::get_if<ESM4::RuntimeMeleeStrike>(&passive->mSequence) : nullptr;
                const auto* advancingStrike = strike && strike->mAnimationGroup == group
                    && ((state->mFirstPerson && state->mFirstPerson->mStrike)
                        || strike->mKind == ESM4::MeleeStrikeKind::Counter) ? &*strike : passiveStrike;
                if (advancingStrike && advancingStrike->mAnimationGroup == group)
                {
                    const bool power = advancingStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower;
                    const auto playback = nativeMeleePlayback(view ? *peer : *mController.mAnimation, group, power,
                        advancingStrike->mKind == ESM4::MeleeStrikeKind::Counter);
                    if (!playback) throw std::invalid_argument("native owned strike metadata is missing");
                    source.mRetirementDuration = playback->retirementDuration();
                    if (power) source.mPowerKeys = playback->mPowerKeys;
                    else source.mOrdinaryKeys = playback->mKeys;
                }
                metadata.push_back(std::move(source));
            }
        auto prepared = service->prepareMeleeReactionFrame(actor, duration, metadata);
        if (!prepared) return false;
        const auto& next = prepared->state();
        const auto project = [&](MWRender::Animation& view, const auto& reaction,
                                 std::span<const ESM4::RuntimeRetiringMeleeSequence> retiring,
                                 const ESM4::RuntimeMeleeStrike* strike, float clock,
                                 const auto& pose, const auto& excludedGroups,
                                 const ESM4::RuntimePassiveMeleeSequence* passive, auto& passivePose,
                                 const auto& held, auto& heldPoses) {
            std::vector<MWRender::Animation::NativeSequenceLayer> layers;
            if ((!reaction || reaction->mInactive) && retiring.empty() && !strike && !passive
                && std::none_of(held.begin(), held.end(), [](const auto& h) { return !h.mInactive; }))
            {
                passivePose.reset();
                heldPoses.clear();
                return layers;
            }
            std::vector<std::string_view> excluded(excludedGroups.begin(), excludedGroups.end());
            if (strike) excluded.push_back(strike->mAnimationGroup);
            for (const auto& sequence : held) excluded.push_back(sequence.mAnimationGroup);
            const bool ownsSlot0 = reaction && reaction->mKind == ESM4::MeleeReactionKind::Stagger
                && !reaction->mRetirement && !reaction->mInactive;
            layers = view.nativePlayingSequenceLayers(excluded, ownsSlot0);
            const auto retirementEase = [&](const auto& span) {
                const float end = *span.mStartClock + span.mDuration;
                return ESM4::sequenceBlendEase(clock, *span.mStartClock, end, true);
            };
            const auto activationEase = [&](const ESM4::MeleeSequenceTiming& timing) {
                return timing.mEasing ? ESM4::sequenceBlendEase(clock, *timing.mEaseStart, timing.mEaseEnd, false) : 1.f;
            };
            const auto append = [&](std::string_view group, float time, float ease) {
                const auto* source = view.getControllerSequenceMetadata(group);
                if (!source) throw std::invalid_argument("native melee layer lost its sequence metadata");
                layers.push_back({std::string(group), MWRender::BlendMask_All, time, source->mWeight, ease});
            };
            for (const auto& sequence : retiring)
                append(sequence.mAnimationGroup, sequence.mAnimationTime, retirementEase(sequence.mRetirement));
            auto passiveLayers = MWRender::oblivionPassiveMeleeLayers(view, passive, clock, passivePose);
            layers.insert(layers.end(), std::make_move_iterator(passiveLayers.begin()),
                std::make_move_iterator(passiveLayers.end()));
            auto heldLayers = MWRender::oblivionHeldBlockLayers(view, held, clock, heldPoses);
            layers.insert(layers.end(), std::make_move_iterator(heldLayers.begin()),
                std::make_move_iterator(heldLayers.end()));
            if (reaction && !reaction->mInactive)
            {
                if (reaction->mPoseSnapshot)
                {
                    if (!pose) throw std::invalid_argument("native reaction lost its captured pose binding");
                    const auto& timing = reaction->mSequenceTiming;
                    layers.push_back({reaction->mAnimationGroup, MWRender::BlendMask_All, 0, 1,
                        ESM4::sequenceBlendEase(clock, *timing.mEaseStart, timing.mEaseEnd, true), false, pose});
                }
                append(reaction->mAnimationGroup, reaction->mAnimationTime, reaction->mRetirement
                    ? retirementEase(*reaction->mRetirement) : activationEase(reaction->mSequenceTiming));
            }
            if (strike && !strike->mInactive)
            {
                if (strike->mPoseSnapshot)
                {
                    const auto& timing = *strike->mSequenceTiming;
                    auto captured = std::make_shared<const ESM4::RuntimeMeleePoseSnapshot>(*strike->mPoseSnapshot);
                    layers.push_back({strike->mAnimationGroup, MWRender::BlendMask_All, 0, 1,
                        ESM4::sequenceBlendEase(clock, *timing.mEaseStart, timing.mEaseEnd, true), false, captured});
                }
                append(strike->mAnimationGroup, strike->mAnimationTime,
                    strike->mRetirement ? retirementEase(*strike->mRetirement)
                        : strike->mSequenceTiming ? activationEase(*strike->mSequenceTiming) : 1.f);
            }
            for (auto& layer : layers) layer.mAccumulateRootMotion = true;
            return layers;
        };
        auto bodyLayers = project(*mController.mAnimation, next.mReaction, next.mRetiringSequences,
            next.mStrike ? &*next.mStrike : nullptr, prepared->clock(), mOblivionPoseSnapshot, groups[0],
            next.mPassiveSequence ? &*next.mPassiveSequence : nullptr, mOblivionPassivePoseSnapshot,
            next.mHeldBlocks, mOblivionHeldPoseBindings);
        const auto firstReaction = next.mFirstPerson ? next.mFirstPerson->mReaction : std::nullopt;
        std::vector<MWRender::Animation::NativeSequenceLayer> firstLayers;
        const auto* firstStrike = next.mFirstPerson && next.mFirstPerson->mStrike ? &*next.mFirstPerson->mStrike : nullptr;
        if (firstStrike && (firstStrike->mKind == ESM4::MeleeStrikeKind::Counter ? firstStrike->mInactive
                : firstStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower
                    ? firstStrike->mPowerPhase == ESM4::PowerMeleePhase::End
                    : firstStrike->mOrdinaryPhase == ESM4::OrdinaryMeleePhase::End)) firstStrike = nullptr;
        const bool firstRetiring = next.mFirstPerson && !next.mFirstPerson->mRetiringSequences.empty();
        const auto* firstPassive = next.mFirstPerson && next.mFirstPerson->mPassiveSequence
            ? &*next.mFirstPerson->mPassiveSequence : nullptr;
        const bool firstHeld = next.mFirstPerson && std::any_of(next.mFirstPerson->mHeldBlocks.begin(),
            next.mFirstPerson->mHeldBlocks.end(), [](const auto& held) { return !held.mInactive; });
        if (firstReaction || firstStrike || firstRetiring || firstPassive || firstHeld)
            firstLayers = project(*peer, firstReaction, next.mFirstPerson->mRetiringSequences, firstStrike, next.mFirstPerson->mClock,
                mOblivionFirstPersonPoseSnapshot, groups[1], firstPassive, mOblivionFirstPersonPassivePoseSnapshot,
                next.mFirstPerson->mHeldBlocks, mOblivionFirstPersonHeldPoseBindings);
        else
        {
            mOblivionFirstPersonPassivePoseSnapshot.reset();
            mOblivionFirstPersonHeldPoseBindings.clear();
        }
        if (next.mDodge)
        {
            const auto layer = [](const ESM4::RuntimeDodgeView& view) {
                MWRender::Animation::NativeSequenceLayer value{view.mGroup, MWRender::BlendMask_All, view.mTime, 1, 1};
                value.mAccumulateRootMotion = true;
                return value;
            };
            // Dodge owns locomotion; ordinary idle/walk must not dilute root curves.
            bodyLayers = {layer(next.mDodge->mBody)};
            if (next.mDodge->mFirstPerson) firstLayers = {layer(*next.mDodge->mFirstPerson)};
        }
        const bool paired = peer && (next.mDodge || firstReaction || firstStrike || firstRetiring || firstPassive
            || firstHeld || mOblivionFirstPersonMeleeProjection);
        if (!(paired ? mController.mAnimation->setNativeSequenceLayersForViews(bodyLayers, firstLayers)
                     : mController.mAnimation->setNativeSequenceLayers(bodyLayers)))
            throw std::invalid_argument("native melee sequence projection could not bind");
        mOblivionMeleeProjection = !bodyLayers.empty();
        mOblivionFirstPersonMeleeProjection = !firstLayers.empty();
        const auto target = [](MWRender::Animation& view, const auto& reaction) {
            if (reaction && !reaction->mInactive
                && !view.setAnimationFrameTime(reaction->mAnimationGroup, reaction->mAnimationTime,
                    MWRender::Animation::PlaybackScope::ThisView))
                throw std::invalid_argument("native reaction event track is missing");
        };
        target(*mController.mAnimation, next.mReaction);
        if (firstReaction) target(*peer, firstReaction);
        if (next.mFirstPerson && next.mFirstPerson->mStrike)
        {
            if (next.mStrike && !mController.mAnimation->setAnimationFrameTime(next.mStrike->mAnimationGroup,
                    next.mStrike->mAnimationTime, MWRender::Animation::PlaybackScope::ThisView))
                throw std::invalid_argument("native body strike event track is missing");
            if (firstStrike && !peer->setAnimationFrameTime(firstStrike->mAnimationGroup,
                    firstStrike->mAnimationTime, MWRender::Animation::PlaybackScope::ThisView))
                throw std::invalid_argument("native first-person strike event track is missing");
        }
        if (next.mDodge)
        {
            if (!mController.mAnimation->setAnimationFrameTime(next.mDodge->mBody.mGroup, next.mDodge->mBody.mTime,
                    MWRender::Animation::PlaybackScope::ThisView))
                throw std::invalid_argument("blocking dodge body event track missing");
            if (next.mDodge->mFirstPerson && !peer->setAnimationFrameTime(next.mDodge->mFirstPerson->mGroup,
                    next.mDodge->mFirstPerson->mTime, MWRender::Animation::PlaybackScope::ThisView))
                throw std::invalid_argument("blocking dodge first-person event track missing");
        }
        const bool bodyInactive = next.mReaction && next.mReaction->mInactive;
        const bool firstInactive = firstReaction && firstReaction->mInactive;
        struct RetiredGroup { std::string mGroup; std::uint64_t mCause; bool mFirstPerson; };
        std::vector<RetiredGroup> retiredGroups;
        const auto collectRetired = [&](const auto& before, const auto& after, bool first) {
            const auto remains = [&](std::string_view group) {
                return (after.mStrike && after.mStrike->mAnimationGroup == group)
                    || (after.mReaction && after.mReaction->mAnimationGroup == group)
                    || (after.mPassiveSequence && after.mPassiveSequence->group() == group)
                    || std::any_of(after.mHeldBlocks.begin(), after.mHeldBlocks.end(),
                        [&](const auto& held) { return !held.mInactive && Misc::StringUtils::ciEqual(held.mAnimationGroup, group); })
                    || std::any_of(after.mRetiringSequences.begin(), after.mRetiringSequences.end(),
                        [&](const auto& sequence) { return sequence.mAnimationGroup == group; });
            };
            for (const auto& held : before.mHeldBlocks)
                if (!held.mInactive && !remains(held.mAnimationGroup))
                    retiredGroups.push_back({held.mAnimationGroup, 0, first});
            for (const auto& sequence : before.mRetiringSequences)
                if (!remains(sequence.mAnimationGroup))
                    retiredGroups.push_back({sequence.mAnimationGroup, sequence.mContactId, first});
            if (before.mPassiveSequence && !remains(before.mPassiveSequence->group()))
                retiredGroups.push_back({std::string(before.mPassiveSequence->group()),
                    before.mPassiveSequence->cause(), first});
        };
        collectRetired(*state, next, false);
        if (state->mFirstPerson && next.mFirstPerson)
            collectRetired(*state->mFirstPerson, *next.mFirstPerson, true);
        if (!service->commitMeleeReactionFrame(*prepared))
            throw std::invalid_argument("native reaction frame lost actor ownership");
        if (bodyInactive && !mOblivionReactionGroup.empty())
            mController.mAnimation->disable(mOblivionReactionGroup, MWRender::Animation::PlaybackScope::ThisView);
        if (firstInactive && !mOblivionFirstPersonReactionGroup.empty())
            peer->disable(mOblivionFirstPersonReactionGroup, MWRender::Animation::PlaybackScope::ThisView);
        for (const auto& retired : retiredGroups)
        {
            auto& view = retired.mFirstPerson ? *peer : *mController.mAnimation;
            view.disable(retired.mGroup, MWRender::Animation::PlaybackScope::ThisView);
            Log(Debug::Verbose) << "M15 native sequence retired: actor=" << actor.serialize()
                << " cause=" << retired.mCause << " group=" << retired.mGroup
                << " view=" << (retired.mFirstPerson ? "first" : "body");
        }
        return true;
    }

    void CharacterController::SessionPlayback::advanceOblivionMeleePlayback(float duration)
    {
        if (mOblivionBowOwnsFrameClock) return;
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation || !mController.mPtr.getClass().isActor())
            return;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        const auto* life = service->findActorLife(actor);
        if (!life || !service->findActorValues(actor))
            return;
        const bool frozen = mController.mSkipAnim && !mController.isScriptedAnimPlaying();
        const auto cancel = [&] {
            std::string group;
            if (const auto* state = service->findMeleeState(actor); state && state->mStrike)
            {
                group = state->mStrike->mAnimationGroup;
                service->cancelMeleeStrike(state->mStrike->mActionId, actor);
            }
            else if (mOblivionRenderedStrike)
                group = mController.mCurrentWeapon;
            mOblivionRenderedStrike = 0;
            mController.mCurrentWeapon.clear();
            mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
            if (life->mPhase == ESM4::ActorLifePhase::Alive && service->findMeleeState(actor))
                service->setMeleeInput(actor, {});
            if (!group.empty())
                mController.mAnimation->disable(group);
        };
        const auto* state = service->findMeleeState(actor);
        if (frozen || life->mPhase != ESM4::ActorLifePhase::Alive)
        {
            cancel();
            cancelOblivionCombatInput();
            service->advanceAnimationClock(actor, frozen ? 0.f : duration);
            return;
        }
        // Contact dispatch can replace this actor's strike after its weapon
        // prefix already ran. Bind the newly published reaction on this pass.
        try
        {
            bindOblivionBlockingDodge();
            bindOblivionMeleeReaction();
            state = service->findMeleeState(actor);
            if (state && state->mDodge)
            {
                if (!advanceOblivionMeleeReactionFrame(duration)) service->advanceAnimationClock(actor, duration);
                return;
            }
            if (state && ((state->mFirstPerson && state->mFirstPerson->mStrike)
                    || (state->mStrike && state->mStrike->mKind == ESM4::MeleeStrikeKind::Counter)))
            {
                if (!advanceOblivionMeleeReactionFrame(duration)) service->advanceAnimationClock(actor, duration);
                return;
            }
            if (state && !state->mStrike && (state->mReaction || state->mPassiveSequence || !state->mRetiringSequences.empty()
                    || std::any_of(state->mHeldBlocks.begin(), state->mHeldBlocks.end(), [](const auto& h) { return !h.mInactive; })
                    || (state->mFirstPerson && (state->mFirstPerson->mReaction
                        || state->mFirstPerson->mPassiveSequence || !state->mFirstPerson->mRetiringSequences.empty()
                        || std::any_of(state->mFirstPerson->mHeldBlocks.begin(), state->mFirstPerson->mHeldBlocks.end(),
                            [](const auto& h) { return !h.mInactive; })))))
            {
                if (!advanceOblivionMeleeReactionFrame(duration)) service->advanceAnimationClock(actor, duration);
                return;
            }
        }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 reaction frame rejected: actor=" << actor.serialize() << " reason=" << error.what();
            cancelOblivionCombatInput();
            service->advanceAnimationClock(actor, duration);
            return;
        }
        if (mOblivionMeleeProjection && (!state || state->mRetiringSequences.empty()))
        {
            mController.mAnimation->setNativeSequenceLayers({});
            mOblivionMeleeProjection = false;
        }
        if (mOblivionFirstPersonMeleeProjection
            && (!state || !state->mFirstPerson || !state->mFirstPerson->mReaction))
        {
            if (auto* peer = mController.mAnimation->getPlaybackPeer()) peer->setNativeSequenceLayers({});
            mOblivionFirstPersonMeleeProjection = false;
        }
        if (!state || !state->mStrike)
        {
            if (mOblivionRenderedStrike)
                cancel();
            service->advanceAnimationClock(actor, duration);
            return;
        }
        const auto strike = *state->mStrike;
        const bool power = strike.mKind >= ESM4::MeleeStrikeKind::StandingPower;
        const auto metadata = nativeMeleePlayback(*mController.mAnimation, strike.mAnimationGroup, power,
            strike.mKind == ESM4::MeleeStrikeKind::Counter);
        if (!metadata || mOblivionRenderedStrike != strike.mActionId)
        {
            Log(Debug::Verbose) << "M15 melee timing rejected: actor=" << actor.serialize()
                                << " id=" << strike.mActionId << " reason=sequence-metadata";
            cancel();
            service->advanceAnimationClock(actor, duration);
            return;
        }
        if (!strike.mSequenceTiming)
        {
            // Explicit legacy migration: preserve displayed raw time and start
            // active history on the durable actor clock, without replaying keys.
            const float clock = service->advanceAnimationClock(actor, 0);
            const float fraction = std::clamp((strike.mAnimationTime - metadata->mTimelineBegin)
                / (metadata->mTimelineEnd - metadata->mTimelineBegin), 0.f, 1.f);
            const float raw = metadata->mBegin + fraction * (metadata->mEnd - metadata->mBegin);
            ESM4::MeleeSequenceTiming timing;
            timing.mOffset = static_cast<float>(double(raw) / metadata->mFrequency - clock);
            timing.mEaseStart = raw;
            timing.mEaseEnd = clock;
            timing.mLastInput = clock + *timing.mOffset;
            timing.mWeightedTime = raw;
            timing.mOutputTime = raw;
            service->setMeleeSequenceTiming(strike.mActionId, actor, timing);
        }
        const auto& current = *service->findMeleeState(actor)->mStrike;
        struct FrameTarget
        {
            float mClock;
            unsigned mPhase;
            ESM4::MeleeSequenceTiming mTiming;
        };
        const auto next = [&]() -> FrameTarget {
            if (power)
            {
                const ESM4::PowerMeleeFrame previous{service->animationClock(actor),
                    current.mPowerPhase.value_or(ESM4::PowerMeleePhase::Start), *current.mSequenceTiming};
                const auto transition = current.mPoseSnapshot
                    ? std::optional(current.mPoseSnapshot->mDestinationFrame) : std::nullopt;
                if (current.mKind == ESM4::MeleeStrikeKind::Counter)
                {
                    const auto counter = ESM4::advanceCounterMeleeFrame({previous.mClock, previous.mPhase,
                        previous.mTiming, current.mRetirement, current.mInactive}, duration, metadata->mFrequency,
                        metadata->mBegin, metadata->mEnd, metadata->mPowerKeys, false, transition,
                        metadata->retirementDuration());
                    return {counter.mClock, unsigned(counter.mPhase), counter.mTiming};
                }
                const auto frame = ESM4::advancePowerMeleeFrame(previous, duration, current.mPlaybackSpeed,
                    metadata->mFrequency, metadata->mBegin, metadata->mEnd, metadata->mPowerKeys, false, transition);
                return {frame.mClock, unsigned(frame.mPhase), frame.mTiming};
            }
            const auto frame = ESM4::advanceOrdinaryMeleeFrame(
                {service->animationClock(actor), current.mOrdinaryPhase, *current.mSequenceTiming},
                duration, current.mPlaybackSpeed, metadata->mFrequency, metadata->mBegin,
                metadata->mEnd, metadata->mKeys, false,
                current.mPoseSnapshot ? std::optional(current.mPoseSnapshot->mDestinationFrame) : std::nullopt);
            return {frame.mClock, unsigned(frame.mPhase), frame.mTiming};
        }();
        const float target = metadata->rendererTime(next.mTiming.mOutputTime);
        // Validate the renderer target before publishing the durable frame.
        // The shared bridge currently admits forward playback only.
        if (target < mController.mAnimation->getCurrentTime(strike.mAnimationGroup))
        {
            Log(Debug::Verbose) << "M15 melee timing rejected: actor=" << actor.serialize()
                                << " id=" << strike.mActionId << " reason=renderer-rewind";
            cancel();
            service->advanceAnimationClock(actor, duration);
            return;
        }
        if (!mController.mAnimation->setAnimationFrameTime(strike.mAnimationGroup, target))
        {
            cancel();
            service->advanceAnimationClock(actor, duration);
            return;
        }
        const bool initialized = !current.mSequenceTiming->mOffset;
        const auto priorPhase = power ? unsigned(current.mPowerPhase.value_or(ESM4::PowerMeleePhase::Start))
            : unsigned(current.mOrdinaryPhase);
        if (power)
            service->advancePowerMeleeSequence(strike.mActionId, actor, duration, metadata->mFrequency,
                metadata->mBegin, metadata->mEnd, metadata->mPowerKeys, false, metadata->retirementDuration());
        else
            service->advanceOrdinaryMeleeSequence(strike.mActionId, actor, duration, metadata->mFrequency,
                metadata->mBegin, metadata->mEnd, metadata->mKeys);
        service->updateMeleeAnimation(strike.mActionId, actor, target);
        // The strike manager advanced the shared clock. Detached layers use
        // that same clock without a second frame-duration increment.
        try { advanceOblivionMeleeReactionFrame(0); }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 outgoing frame rejected: actor=" << actor.serialize() << " reason=" << error.what();
            cancelOblivionCombatInput();
        }
        if (initialized || priorPhase != next.mPhase)
            Log(Debug::Verbose) << "M15 melee frame: actor=" << actor.serialize()
                                << " id=" << strike.mActionId << " phase=" << unsigned(next.mPhase)
                                << " clock=" << next.mClock << " output=" << next.mTiming.mOutputTime;
    }

    void CharacterController::SessionPlayback::finishOblivionMeleePlayback()
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation || !mOblivionRenderedStrike)
            return;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        const auto* state = service->findMeleeState(actor);
        float complete = 0;
        if (!state || !state->mStrike || state->mStrike->mActionId != mOblivionRenderedStrike
            || !mController.mAnimation->getInfo(state->mStrike->mAnimationGroup, &complete)
            || (state->mStrike->mSequenceTiming
                ? (state->mStrike->mKind == ESM4::MeleeStrikeKind::Counter ? !state->mStrike->mInactive
                    : state->mStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower
                        ? state->mStrike->mPowerPhase != ESM4::PowerMeleePhase::End
                        : state->mStrike->mOrdinaryPhase != ESM4::OrdinaryMeleePhase::End) : complete < 1))
            return;
        const auto strike = *state->mStrike;
        if (strike.mKind == ESM4::MeleeStrikeKind::Counter) return; // Actor prefix owns state0 recovery.
        service->finishMeleeStrike(strike.mActionId, actor);
        Log(Debug::Verbose) << "M15 melee finished: actor=" << actor.serialize() << " id=" << strike.mActionId
                            << " action=" << service->getProcessAction(actor);
        mOblivionRenderedStrike = 0;
        mController.mCurrentWeapon.clear();
        mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
        // runAnimation has returned; disabling here cannot invalidate its
        // text-key iterator. Publish cancellation before the Lua end callback.
        mController.mAnimation->disable(strike.mAnimationGroup, state->mFirstPerson && state->mFirstPerson->mStrike
            ? MWRender::Animation::PlaybackScope::ThisView : MWRender::Animation::PlaybackScope::AllViews);
    }

    void CharacterController::SessionPlayback::cancelOblivionCombatInput()
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world && world->getGameProfile() == ESM::GameProfile::Oblivion
            ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation)
            return;
        const auto actor = mController.mPtr == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
            : mController.mPtr.getCellRef().getFormKey();
        if (!MWWorld::Game::cancelHeldBlock(*world, mController.mPtr)) return;
        service->cancelSpellCast(actor);
        if (!mOblivionCastGroup.empty()) mController.mAnimation->disable(std::exchange(mOblivionCastGroup, {}));
        service->endBlockingDodge(actor);
        bindOblivionBlockingDodge();
        std::string strikeGroup;
        if (const auto* state = service->findMeleeState(actor); state && state->mStrike)
        {
            const auto strike = *state->mStrike;
            strikeGroup = strike.mAnimationGroup;
            service->cancelMeleeStrike(strike.mActionId, actor);
            Log(Debug::Verbose) << "M15 melee interrupt: actor=" << actor.serialize()
                                << " id=" << strike.mActionId << " group=" << strikeGroup;
        }
        if (const auto* state = service->findMeleeState(actor); state && state->mReaction)
            service->cancelMeleeReaction(state->mReaction->mContactId, actor);
        if (const auto* state = service->findMeleeState(actor);
            state && state->mFirstPerson && state->mFirstPerson->mReaction)
            service->cancelMeleeReaction(state->mFirstPerson->mReaction->mContactId, actor);
        if (const auto* state = service->findMeleeState(actor);
            state && state->mFirstPerson && state->mFirstPerson->mStrike)
            service->cancelMeleeStrike(state->mFirstPerson->mStrike->mActionId, actor);
        if (auto* peer = mController.mAnimation->getPlaybackPeer(); peer && !mOblivionFirstPersonStrikeGroup.empty())
            peer->disable(mOblivionFirstPersonStrikeGroup, MWRender::Animation::PlaybackScope::ThisView);
        mOblivionFirstPersonRenderedStrike = 0;
        mOblivionFirstPersonStrikeGroup.clear();
        service->clearMeleeVisualHistory(actor);
        const auto reactionGroup = std::exchange(mOblivionReactionGroup, {});
        const auto firstReactionGroup = std::exchange(mOblivionFirstPersonReactionGroup, {});
        mOblivionRenderedReaction = 0;
        mOblivionFirstPersonRenderedReaction = 0;
        mOblivionPoseSnapshot.reset();
        mOblivionFirstPersonPoseSnapshot.reset();
        mOblivionPassivePoseSnapshot.reset();
        mOblivionFirstPersonPassivePoseSnapshot.reset();
        mOblivionHeldPoseBindings.clear();
        mOblivionFirstPersonHeldPoseBindings.clear();
        if (mOblivionMeleeProjection) mController.mAnimation->setNativeSequenceLayers({});
        auto* peer = mController.mAnimation->getPlaybackPeer();
        if (peer && mOblivionFirstPersonMeleeProjection) peer->setNativeSequenceLayers({});
        mOblivionMeleeProjection = false;
        mOblivionFirstPersonMeleeProjection = false;
        service->endBlocking(actor);
        service->clearMeleeInput(actor);
        const std::string blockGroup = std::exchange(mOblivionBlockGroup, {});
        mOblivionRenderedStrike = 0;
        mController.mCurrentWeapon.clear();
        const bool drawn = mController.mPtr.getClass().getCreatureStats(mController.mPtr).getDrawState() == DrawState::Weapon
            || mController.mPtr.getType() == ESM::REC_CREA4;
        mController.mUpperBodyState = drawn ? UpperBodyState::WeaponEquipped : UpperBodyState::None;
        // All authority and renderer identities are cleared before either
        // disable can emit an animation-end observer.
        if (!strikeGroup.empty())
            mController.mAnimation->disable(strikeGroup);
        if (!reactionGroup.empty()) mController.mAnimation->disable(reactionGroup, MWRender::Animation::PlaybackScope::ThisView);
        if (peer && !firstReactionGroup.empty())
            peer->disable(firstReactionGroup, MWRender::Animation::PlaybackScope::ThisView);
        if (!blockGroup.empty())
        {
            Log(Debug::Verbose) << "M15 block release: actor=" << actor.serialize() << " group=" << blockGroup;
            mController.mAnimation->disable(blockGroup);
        }
    }

    bool CharacterController::SessionPlayback::updateOblivionSpellCast(float duration)
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation) return false;
        if (mController.mPtr != world->getPlayerPtr())
            return mController.mPtr.getType() == ESM::REC_CREA4 && updateOblivionCreatureSpellCast(*world, duration);
        const auto actor = ESM::FormKey::dynamic("player", 1);
        if (const auto* cast = service->findSpellCast(actor);
            cast && world->getStore().get<ESM4::Enchantment>().search(cast->mSpell))
        {
            if (duration > 0) Oblivion::playerState(world->getPlayer()).consumeCastRequest();
            return false;
        }
        const bool requested = duration > 0 && Oblivion::playerState(world->getPlayer()).consumeCastRequest();
        const auto stop = [&] {
            service->cancelSpellCast(actor);
            if (!mOblivionCastGroup.empty()) mController.mAnimation->disable(std::exchange(mOblivionCastGroup, {}));
            if (mController.mUpperBodyState == UpperBodyState::Casting) mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
        };
        const auto input = MWBase::Environment::get().getInputManager();
        const auto* life = service->findActorLife(actor);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive || mController.mRecovering
            || mController.mSkipAnim || mController.isScriptedAnimPlaying() || mController.isKnockedOut() || mController.isKnockedDown() || mController.isRecovery()
            || !input->getControlSwitch("playercontrols") || !input->getControlSwitch("playermagic")
            || oblivionParalyzed(*world, mController.mPtr))
        {
            stop();
            return false;
        }
        if (!requested && !service->findSpellCast(actor)) { stop(); return false; }
        const auto windows = MWBase::Environment::get().getWindowManager();
        const auto& store = world->getStore();
        auto* const summonScripts = MWWorld::scriptHost(*world);
        try
        {
            const auto summonHaskillEffect = [&](const ESM4::Spell* spell) {
                const auto* effect = spell ? MWWorld::resolveOblivionSummonHaskill(*spell) : nullptr;
                return effect && summonScripts && summonScripts->supportsUpdatingEffect(effect->mScriptEffect->mScript) ? effect : nullptr;
            };
            const auto ownsSpell = [&](const ESM::FormKey& key) {
                const auto spells = MWWorld::Game::getPlayerKnownSpells(*world);
                return std::ranges::find(spells, key) != spells.end();
            };
            if (requested && !service->findSpellCast(actor))
            {
                // The last cast may have finished on the preceding frame, leaving its final pose bound.
                stop();
                const auto item = windows->getSelectedEnchantItem();
                const auto* scroll = item.isEmpty() ? nullptr
                    : store.get<ESM4::Book>().search(item.getCellRef().getRefId());
                const auto selected = windows->getSelectedSpell();
                const auto key = scroll ? store.get<ESM4::Book>().findFormKey(item.getCellRef().getRefId())
                    : selected.is<ESM::GeneratedRefId>() ? MWWorld::OblivionInventory::sharedKey(selected)
                                                        : store.get<ESM4::Spell>().findFormKey(selected);
                float cost = 0.f;
                bool aimed = false;
                bool touch = false;
                if (scroll)
                {
                    const auto selection = resolvePlayerScrollCast(store, *scroll);
                    if (!selection || !key || item.getCellRef().getCount() < 1)
                    {
                        windows->messageBox(Oblivion::unavailableItem(scroll->mFullName));
                        return false;
                    }
                    aimed = selection->mAimed;
                    touch = selection->mTouch;
                }
                else
                {
                    const auto selection = key && ownsSpell(*key) ? resolvePlayerSpellCast(*world, *key) : std::nullopt;
                    if (!selection)
                    {
                        const auto* spell = key ? store.get<ESM4::Spell>().search(*key) : nullptr;
                        if (service->getPlayerValue(ESM4::AV::Silence) > 0)
                            Oblivion::notifySilenced(store);
                        else
                            windows->messageBox(Oblivion::unavailableItem(spell ? spell->mFullName : std::string{}));
                        return false;
                    }
                    using Result = PlayerSpellCast::Result;
                    switch (selection->check(*world, *key))
                    {
                        case Result::Silenced:
                            Oblivion::notifySilenced(store);
                            return false;
                        case Result::PowerUsed:
                            Oblivion::notifyPowerUsed(store, store.get<ESM4::Spell>().search(*key)->mFullName);
                            Log(Debug::Info) << "M16 " << selection->powerLogName() << " rejected: reason=daily-use";
                            return false;
                        case Result::Skill:
                            Oblivion::notifySkillRequired(store, selection->mSkill,
                                service->getPlayerIntegerValue(selection->mSkill), selection->requiredSkill());
                            return false;
                        case Result::Magicka:
                            Oblivion::notifyMagicCost(store, service->getPlayerValue(ESM4::AV::Magicka), selection->mCost);
                            return false;
                        case Result::Ready:
                            break;
                    }
                    cost = world->getGodModeState() ? 0.f : selection->mCost;
                    aimed = selection->mAimed;
                    touch = selection->mTouch;
                }
                std::string group = aimed ? "casttarget" : touch ? "casttouch" : "castself";
                auto& inventory = mController.mPtr.getClass().getInventoryStore(mController.mPtr);
                const auto weapon = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                if (mController.mPtr.getClass().getCreatureStats(mController.mPtr).getDrawState() == DrawState::Weapon
                    && weapon != inventory.end())
                {
                    const auto id = MWWorld::OblivionProfileServices::nativeItemId(store, weapon->getCellRef().getRefId());
                    if (const auto* definition = store.get<ESM4::Weapon>().search(id);
                        definition && ESM4::WeaponType::oneHanded(definition->mData.type))
                        group = aimed ? "onehandcasttarget"
                            : touch ? "onehandcasttouch" : "onehandcastself";
                }
                const auto* metadata = mController.mAnimation->getControllerSequenceMetadata(group);
                if (!metadata || metadata->mCycleType != 2 || metadata->mFrequency <= 0)
                    throw std::invalid_argument("missing native cast sequence");
                // The cast asset uses the same start/Hit/end text-key layout.
                const auto keys = ESM4::powerMeleeKeyTimes(nativeRawKeys(*metadata));
                if (keys.mMatchedCount != keys.mTimes.size())
                    throw std::invalid_argument("native cast lacks release keys");
                ESM4::SpellCastState cast{*key, group, cost,
                    0.f, (keys.mTimes[1] - keys.mTimes[0]) / metadata->mFrequency,
                    (keys.mTimes[2] - keys.mTimes[0]) / metadata->mFrequency, false};
                if (scroll)
                {
                    if (!MWWorld::beginOblivionScrollCast(*world, item, std::move(cast))) return false;
                }
                else if (!service->beginSpellCast(actor, std::move(cast))) return false;
                // Remove prior invisibility before this cast can grant a new one.
                MWWorld::SpellRules::breakTimedInvisibility(*world, mController.mPtr);
                Log(Debug::Info) << "M16 native cast begin: spell=" << key->serialize() << " group=" << group;
            }
            const auto* pending = service->findSpellCast(actor);
            if (!pending) return false;
            const auto cast = *pending;
            const auto* spell = store.get<ESM4::Spell>().search(cast.mSpell);
            const auto* scroll = store.get<ESM4::Book>().search(cast.mSpell);
            const auto amounts = spell ? MWWorld::resolveOblivionSpellRestoration(store, *spell) : std::nullopt;
            const bool target = scroll ? cast.mCost == 0 && MWWorld::resolveOblivionScrollProjectile(store, *scroll).has_value()
                : spell && (MWWorld::resolveOblivionOpenSpell(store, *spell).has_value()
                    || MWWorld::resolveOblivionTargetSpellDamage(store, *spell).has_value());
            const bool selfScroll = scroll && cast.mCost == 0
                && MWWorld::supportsOblivionSelfScroll(store, *scroll);
            const bool touchScroll = scroll && cast.mCost == 0
                && MWWorld::resolveOblivionTouchMagickaDamageScroll(store, *scroll);
            const bool targetPower = spell && (MWWorld::resolveOblivionVoiceOfEmperor(store, *spell)
                || MWWorld::resolveOblivionDementiaBlessing(store, *spell));
            const bool fortifyPower = spell && MWWorld::supportsOblivionPilgrimsGrace(store, *spell);
            const bool absorbPower = spell && MWWorld::supportsOblivionStarOfWest(store, *spell);
            const bool accessionSummon = spell && MWWorld::resolveOblivionAccessionSummon(store, *spell);
            const auto* scriptedPower = spell
                ? MWWorld::resolveOblivionScriptedGreaterPower(*spell, summonScripts) : nullptr;
            const bool greaterPower = targetPower || fortifyPower || absorbPower || accessionSummon || scriptedPower;
            const bool talosPower = spell && MWWorld::supportsOblivionBlessingOfTalos(store, *spell);
            const bool buoyancy = spell && MWWorld::resolveOblivionBuoyancy(store, *spell).has_value();
            const bool touchCharm = spell && MWWorld::supportsOblivionCaptivate(store, *spell);
            const bool touchRestoration = spell && MWWorld::resolveOblivionTouchRestoration(*spell);
            const auto* summonHaskill = summonHaskillEffect(spell);
            if (touchRestoration && !cast.mReleased && !ownsSpell(cast.mSpell))
            {
                stop();
                return false;
            }
            const bool ordinary = !amounts && !target && !selfScroll && !touchScroll && !greaterPower && !talosPower
                && !buoyancy && !touchCharm && !touchRestoration && !summonHaskill;
            const bool releasing = !cast.mReleased && cast.mElapsed + duration >= cast.mReleaseTime;
            const auto design = ordinary ? MWWorld::resolveAltarCast(*world, cast.mSpell, releasing) : std::nullopt;
            if ((ordinary && !design) || (!scroll && !ownsSpell(cast.mSpell) && !touchRestoration))
                throw std::invalid_argument("pending native cast no longer has an owned supported spell");
            const float nextTime = static_cast<float>(std::min(double(cast.mDuration), double(cast.mElapsed) + duration));
            const auto bind = [&](MWRender::Animation& view) {
                const auto* metadata = view.getControllerSequenceMetadata(cast.mAnimationGroup);
                if (!metadata || metadata->mFrequency <= 0 || metadata->mStopTime <= metadata->mStartTime)
                    throw std::invalid_argument("pending native cast has no animation metadata");
                const auto fraction = [&](float elapsed) {
                    return std::clamp(elapsed * metadata->mFrequency / (metadata->mStopTime - metadata->mStartTime), 0.f, 1.f);
                };
                if (!view.getInfo(cast.mAnimationGroup))
                    view.play(cast.mAnimationGroup, Priority_Weapon, MWRender::BlendMask_UpperBody,
                        false, 0.f, "start", "stop", fraction(cast.mElapsed), 0, false,
                        MWRender::Animation::PlaybackScope::ThisView);
                const float frame = metadata->mTimelineStart
                    + fraction(nextTime) * (metadata->mTimelineStop - metadata->mTimelineStart);
                if (!view.setAnimationFrameTime(cast.mAnimationGroup, frame, MWRender::Animation::PlaybackScope::ThisView))
                    throw std::invalid_argument("native cast renderer refused frame");
            };
            bind(*mController.mAnimation);
            if (auto* peer = mController.mAnimation->getPlaybackPeer()) bind(*peer);
            mOblivionCastGroup = cast.mAnimationGroup;
            mController.mUpperBodyState = UpperBodyState::Casting;
            auto magnitudes = amounts.value_or(std::array<float, 3>{});
            const float power = (scroll || greaterPower || talosPower || summonHaskill
                || (design && spell && spell->mData && spell->mData->mType != ESM4::SpellData::Spell))
                ? 1.f : oblivionCombatSpellPower(*world, mController.mPtr);
            for (float& magnitude : magnitudes) magnitude *= power;
            auto skillUse = amounts && !target && !selfScroll && !greaterPower && !cast.mReleased && nextTime >= cast.mReleaseTime
                ? MWWorld::prepareOblivionCharacterGenerationSkillUse(*world, ESM4::AV::Restoration, 1, 1.f)
                : std::optional<ESM4::CharacterGenerationState>{};
            MWWorld::Ptr powerTarget;
            MWWorld::Ptr restorationRecipient;
            std::vector<MWWorld::OblivionMagicHit> spellHits;
            ESM::FormKey touchTarget, touchEffect;
            bool charmApplied = false;
            const auto update = (design || target || selfScroll || touchScroll || greaterPower || talosPower || buoyancy || touchCharm
                                    || touchRestoration || summonHaskill)
                ? service->advanceItemCast(actor, duration,
                    [&] {
                        if (scriptedPower)
                        {
                            const auto time = world->getTimeStamp();
                            const double hours = ESM4::elapsedGameHours(time.getDay(), time.getHour());
                            if (cast.mCost != 0.f || !service->canUsePlayerPower(cast.mSpell, hours))
                                return false;
                            service->applyPlayerBlessing(world->getPlayer(), {}, {}, {},
                                MWWorld::resolveOblivionPlayerDynamicBaseSettings(store), world->getGodModeState(),
                                ESM4::PowerUseState{cast.mSpell, hours});
                            return true;
                        }
                        return design ? MWWorld::releaseAltarSpell(*world, cast, *design, power, spellHits)
                        : summonHaskill ? cast.mCost == 0
                        : touchCharm ? MWWorld::Game::releasePlayerTouchCharm(*world, cast.mSpell, power, charmApplied)
                        : touchRestoration ? MWWorld::releaseOblivionTouchRestoration(
                              *world, *spell, cast.mCost, power, restorationRecipient)
                        : targetPower ? MWWorld::Game::releasePlayerSpellProjectile(*world, cast.mSpell, 1.f)
                        : fortifyPower ? MWWorld::releaseOblivionPilgrimsGrace(*world, *spell)
                        : talosPower ? MWWorld::releaseOblivionBlessingOfTalos(*world, *spell)
                        : absorbPower ? MWWorld::Game::releasePlayerAbsorbFatiguePower(*world, cast.mSpell, powerTarget)
                        : accessionSummon ? MWWorld::Game::releaseAccessionSummon(*world, *spell)
                        : selfScroll ? MWWorld::releaseOblivionSelfScroll(*world, cast.mSpell)
                        : touchScroll ? MWWorld::releaseOblivionTouchMagickaDamageScroll(
                              *world, cast.mSpell, touchTarget, touchEffect)
                        : buoyancy ? MWWorld::releaseOblivionBuoyancy(*world, *spell, power)
                        : MWWorld::Game::releasePlayerSpellProjectile(*world, cast.mSpell, scroll ? 1.f : power); })
                : service->advanceRestorationCast(mController.mPtr, &world->getPlayer(), duration, magnitudes,
                    MWWorld::resolveOblivionPlayerDynamicBaseSettings(store));
            if (update && update->mReleased)
            {
                if (update->mApplied && skillUse) Oblivion::playerState(world->getPlayer()).swapCharacterGenerationState(skillUse);
                // Successful ordinary self-restoration uses SKIL's spellcast
                // slot, after the saved release owner commits. Powers, scrolls
                // and rejected releases do not train Restoration here.
                if (update->mApplied && design && design->mSkill)
                    MWWorld::Game::usePlayerSkill(*world, design->mSkill, 1);
                if (update->mApplied && amounts && !scroll && !greaterPower)
                    MWWorld::Game::usePlayerSkill(*world, ESM4::AV::Restoration, 1);
                if (update->mApplied && buoyancy)
                    MWWorld::Game::usePlayerSkill(*world, ESM4::AV::Alteration, 1);
                if (update->mApplied && charmApplied)
                    MWWorld::Game::usePlayerSkill(*world, ESM4::AV::Illusion, 1);
                Log(Debug::Info) << "M16 native cast release: spell=" << cast.mSpell.serialize()
                    << " applied=" << update->mApplied << " health=" << service->getPlayerValue(ESM4::AV::Health)
                    << " magicka=" << service->getPlayerValue(ESM4::AV::Magicka);
                if (!update->mApplied)
                {
                    const float available = service->getPlayerValue(ESM4::AV::Magicka);
                    if (available < cast.mCost)
                        Oblivion::notifyMagicCost(store, available, cast.mCost);
                    else
                        windows->messageBox(Oblivion::unavailableItem(
                            scroll ? scroll->mFullName : spell ? spell->mFullName : std::string{}));
                }
                // Release ownership is committed before a hostile response can
                // run authored combat callbacks. No callback can replay the transfer.
                if (update->mApplied && design && std::ranges::any_of(design->mEffects,
                        [](const auto& effect) { return effect.mId == ESM::fourCC("TELE"); }))
                    Oblivion::playerState(world->getPlayer()).requestGrab();
                if (update->mApplied && selfScroll && summonScripts)
                    if (const auto* effect = MWWorld::resolveOblivionScriptedScroll(store, *scroll))
                        summonScripts->dispatchSelfEffect(cast.mSpell, *effect);
                for (const auto& hit : spellHits)
                    hit.notify(*world);
                if (!touchTarget.isNull())
                {
                    if (auto* ai = packageService(*world))
                        MWWorld::OblivionMagicHit{mController.mPtr, ai->resolveReference(touchTarget)}.notify(*world);
                    if (auto* scripts = MWWorld::scriptHost(*world))
                        scripts->dispatchObjectEvent(touchTarget, "onmagiceffecthit", actor, touchEffect);
                }
                if (!restorationRecipient.isEmpty() && spell->mEffects.front().mScriptEffect)
                    if (auto* scripts = MWWorld::scriptHost(*world))
                        scripts->dispatchEffect(spell->mEffects.front().mScriptEffect->mScript,
                            "scripteffectstart", restorationRecipient, mController.mPtr);
                if (update->mApplied && talosPower)
                    if (auto* scripts = MWWorld::scriptHost(*world))
                        scripts->dispatchSelfEffect(spell->mFormKey, spell->mEffects.front());
                if (update->mApplied && summonHaskill)
                {
                    MWWorld::playOblivionSummonHaskillCastSound(*world, *summonHaskill);
                    summonScripts->dispatchSelfEffect(spell->mFormKey, *summonHaskill);
                }
                if (update->mApplied && scriptedPower)
                    summonScripts->dispatchSelfEffect(cast.mSpell, *scriptedPower);
                if (update->mApplied && greaterPower && !powerTarget.isEmpty())
                    MWWorld::OblivionMagicHit{mController.mPtr, powerTarget}.notify(*world);
            }
            return true;
        }
        catch (const std::exception& error)
        {
            Log(Debug::Warning) << "M16 native cast rejected: " << error.what();
            stop();
            return false;
        }
    }

    bool CharacterController::SessionPlayback::updateOblivionCreatureSpellCast(MWWorld::World& world, float duration)
    {
        auto& service = *MWMechanics::combatService(world);
        const auto actor = mController.mPtr.getCellRef().getFormKey();
        const auto* pending = service.findSpellCast(actor);
        if (pending && !world.getStore().get<ESM4::Spell>().search(pending->mSpell)) return false;
        const auto* input = service.findMeleeState(actor);
        if (!pending && (!mController.getAttackingOrSpell() || (input && input->mAiIntent))) return false;
        const auto stop = [&] {
            service.cancelSpellCast(actor);
            if (!mOblivionCastGroup.empty()) mController.mAnimation->disable(std::exchange(mOblivionCastGroup, {}));
            mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
        };
        const auto* life = service.findActorLife(actor);
        const auto target = MWWorld::Game::getCombatTarget(world, actor);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive || !target || target->isNull()
            || mController.mRecovering || mController.mSkipAnim || mController.isScriptedAnimPlaying()
            || mController.isKnockedOut() || mController.isKnockedDown() || mController.isRecovery() || oblivionParalyzed(world, mController.mPtr))
        {
            if (pending) stop();
            return false;
        }

        const auto* values = service.findActorValues(actor);
        const auto spell = values ? MWWorld::resolveOblivionCreatureCombatSpell(
            world.getStore(), values->mBase, pending ? pending->mSpell : ESM::FormKey{}) : std::nullopt;
        if (!spell)
        {
            if (pending) stop();
            return false;
        }
        try
        {
            const std::string group = pending ? pending->mAnimationGroup
                : mController.mAnimation->hasAnimation("casttarget") ? "casttarget" : "casttarget_a";
            const auto* metadata = mController.mAnimation->getControllerSequenceMetadata(group);
            if (!metadata || metadata->mCycleType != 2 || metadata->mFrequency <= 0
                || metadata->mStopTime <= metadata->mStartTime)
                throw std::invalid_argument("missing creature cast sequence");
            if (!pending)
            {
                const auto keys = ESM4::powerMeleeKeyTimes(nativeRawKeys(*metadata));
                if (keys.mMatchedCount != keys.mTimes.size())
                    throw std::invalid_argument("creature cast lacks release keys");
                if (!service.beginSpellCast(actor, {spell->mSpell, group, spell->mCost, 0.f,
                        (keys.mTimes[1] - keys.mTimes[0]) / metadata->mFrequency,
                        (keys.mTimes[2] - keys.mTimes[0]) / metadata->mFrequency, false}))
                    return true;
                MWWorld::SpellRules::breakTimedInvisibility(world, mController.mPtr);
                pending = service.findSpellCast(actor);
            }
            const float nextTime = std::min(pending->mDuration, pending->mElapsed + duration);
            const auto fraction = [&](float time) {
                return std::clamp(time * metadata->mFrequency / (metadata->mStopTime - metadata->mStartTime), 0.f, 1.f);
            };
            if (!mController.mAnimation->getInfo(group))
                mController.mAnimation->play(group, Priority_Weapon, MWRender::BlendMask_All,
                    false, 0.f, "start", "stop", fraction(pending->mElapsed), 0, false);
            const float frame = metadata->mTimelineStart
                + fraction(nextTime) * (metadata->mTimelineStop - metadata->mTimelineStart);
            if (!mController.mAnimation->setAnimationFrameTime(group, frame, MWRender::Animation::PlaybackScope::ThisView))
                throw std::invalid_argument("creature cast renderer refused frame");
            mOblivionCastGroup = group;
            mController.mUpperBodyState = UpperBodyState::Casting;
            const auto update = service.advanceItemCast(actor, duration, [&] {
                return MWWorld::Game::releaseCreatureSpell(world, mController.mPtr, spell->mSpell);
            });
            if (update && update->mFinished) stop();
        }
        catch (const std::exception& error)
        {
            Log(Debug::Warning) << "TES4 creature cast rejected: " << error.what();
            stop();
        }
        return true;
    }

    bool CharacterController::SessionPlayback::updateOblivionStaffCast(float duration)
    {
        auto* world = dynamic_cast<MWWorld::World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        auto* service = world ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation) return false;
        const bool player = mController.mPtr == world->getPlayerPtr();
        const auto actor = player ? ESM::FormKey::dynamic("player", 1) : mController.mPtr.getCellRef().getFormKey();
        const auto* pending = service->findSpellCast(actor);
        if (pending && (world->getStore().get<ESM4::Spell>().search(pending->mSpell)
            || world->getStore().get<ESM4::Book>().search(pending->mSpell))) return false;
        const auto stop = [&] {
            service->cancelSpellCast(actor);
            if (!mOblivionCastGroup.empty()) mController.mAnimation->disable(std::exchange(mOblivionCastGroup, {}));
            if (mController.mUpperBodyState == UpperBodyState::Casting) mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
        };
        const auto* life = service->findActorLife(actor);
        const auto& stats = mController.mPtr.getClass().getCreatureStats(mController.mPtr);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive || mController.mRecovering
            || mController.mSkipAnim || mController.isScriptedAnimPlaying() || mController.isKnockedOut() || mController.isKnockedDown() || mController.isRecovery()
            || oblivionParalyzed(*world, mController.mPtr)) { stop(); return false; }
        if (player)
        {
            const auto input = MWBase::Environment::get().getInputManager();
            if (!input->getControlSwitch("playercontrols") || !input->getControlSwitch("playerfighting"))
            { stop(); return false; }
        }
        auto& inventory = mController.mPtr.getClass().getInventoryStore(mController.mPtr);
        const auto item = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto id = item == inventory.end() ? ESM::RefId{}
            : MWWorld::OblivionProfileServices::nativeItemId(world->getStore(), item->getCellRef().getRefId());
        const auto* weapon = world->getStore().get<ESM4::Weapon>().search(id);
        const auto inputs = weapon
            ? MWWorld::resolveOblivionStaffCastInputs(world->getStore(), *weapon, MWWorld::scriptHost(*world))
            : std::nullopt;
        if (!inputs || stats.getDrawState() != DrawState::Weapon || !stats.getAttackingOrSpell())
            mStaffChargeWarning = false;
        if (!inputs || stats.getDrawState() != DrawState::Weapon)
        { if (pending) stop(); return false; }
        getActiveWeapon(mController.mPtr, &mController.mWeaponType);
        mController.mAnimation->showWeapons(true);
        try
        {
            if (!pending)
            {
                if (!mOblivionCastGroup.empty()) mController.mAnimation->disable(std::exchange(mOblivionCastGroup, {}));
                mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
                if (duration <= 0 || !stats.getAttackingOrSpell()) return true;
                const float charge = item->getCellRef().getEnchantmentCharge();
                if ((charge < 0 ? inputs->mMaximumCharge : charge) < inputs->mAuthoredChargeCost)
                {
                    // Holding attack can retry every frame. Only announce
                    // the refusal once, and only for the player's staff.
                    if (player && !std::exchange(mStaffChargeWarning, true))
                    {
                        const auto windows = MWBase::Environment::get().getWindowManager();
                        const auto label = windows->getGameSettingString("Interface:NoCharge", {});
                        if (!label.empty())
                            windows->messageBox(std::string(label), MWGui::ShowInDialogueMode_Never);
                    }
                    return true;
                }
                const std::string group = "staffattackright";
                const auto* metadata = mController.mAnimation->getControllerSequenceMetadata(group);
                if (!metadata || metadata->mCycleType != 2 || metadata->mFrequency <= 0)
                    throw std::invalid_argument("missing native staff attack sequence");
                const auto keys = ESM4::powerMeleeKeyTimes(nativeRawKeys(*metadata));
                if (keys.mMatchedCount != keys.mTimes.size())
                    throw std::invalid_argument("native staff attack lacks release keys");
                ESM4::SpellCastState cast{inputs->mEnchantment, group, inputs->mAuthoredChargeCost, 0,
                    (keys.mTimes[1] - keys.mTimes[0]) / metadata->mFrequency,
                    (keys.mTimes[2] - keys.mTimes[0]) / metadata->mFrequency, false};
                if (!service->beginSpellCast(actor, std::move(cast), false)) return true;
                MWWorld::SpellRules::breakTimedInvisibility(*world, mController.mPtr);
                Log(Debug::Info) << "M16 staff cast begin: actor=" << actor.serialize();
                pending = service->findSpellCast(actor);
            }
            if (!pending || pending->mSpell != inputs->mEnchantment) { stop(); return true; }
            const auto cast = *pending;
            const float nextTime = static_cast<float>(std::min(double(cast.mDuration), double(cast.mElapsed) + duration));
            const auto bind = [&](MWRender::Animation& view) {
                const auto* metadata = view.getControllerSequenceMetadata(cast.mAnimationGroup);
                if (!metadata || metadata->mStopTime <= metadata->mStartTime || metadata->mFrequency <= 0)
                    throw std::invalid_argument("native staff cast has no animation metadata");
                const auto fraction = [&](float time) {
                    return std::clamp(time * metadata->mFrequency / (metadata->mStopTime - metadata->mStartTime), 0.f, 1.f);
                };
                if (!view.getInfo(cast.mAnimationGroup))
                    view.play(cast.mAnimationGroup, Priority_Weapon, MWRender::BlendMask_UpperBody,
                        false, 0.f, "start", "stop", fraction(cast.mElapsed), 0, false, MWRender::Animation::PlaybackScope::ThisView);
                const float frame = metadata->mTimelineStart
                    + fraction(nextTime) * (metadata->mTimelineStop - metadata->mTimelineStart);
                if (!view.setAnimationFrameTime(cast.mAnimationGroup, frame, MWRender::Animation::PlaybackScope::ThisView))
                    throw std::invalid_argument("native staff cast renderer refused frame");
            };
            bind(*mController.mAnimation);
            if (auto* peer = mController.mAnimation->getPlaybackPeer()) bind(*peer);
            mOblivionCastGroup = cast.mAnimationGroup;
            mController.mUpperBodyState = UpperBodyState::Casting;
            const auto update = service->advanceItemCast(actor, duration, [&] {
                return MWWorld::Game::releaseStaffProjectile(*world, mController.mPtr, cast.mSpell, cast.mCost);
            });
            if (update && update->mReleased)
                Log(Debug::Info) << "M16 staff cast release: actor=" << actor.serialize()
                    << " applied=" << update->mApplied << " charge=" << item->getCellRef().getEnchantmentCharge();
            return true;
        }
        catch (const std::exception& error)
        {
            Log(Debug::Warning) << "M16 native staff rejected: " << error.what();
            stop();
            return true;
        }
    }

    bool CharacterController::SessionPlayback::updateOblivionBow(float duration)
    {
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation) return false;
        const bool player = mController.mPtr == world->getPlayerPtr();
        if (!player && mController.mPtr.getType() != ESM::REC_NPC_4 && mController.mPtr.getType() != ESM::REC_CREA4) return false;
        const auto actor = player ? ESM::FormKey::dynamic("player", 1) : mController.mPtr.getCellRef().getFormKey();
        auto& inventory = mController.mPtr.getClass().getInventoryStore(mController.mPtr);
        const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
        const auto ammo = inventory.getSlot(MWWorld::InventoryStore::Slot_Ammunition);
        const auto bowId = right == inventory.end() ? ESM::RefId{}
            : MWWorld::OblivionProfileServices::nativeItemId(world->getStore(), right->getCellRef().getRefId());
        const auto* definition = world->getStore().get<ESM4::Weapon>().search(bowId);
        const auto stop = [&] {
            if (const auto* state = service->findBowState(actor))
            {
                service->cancelBowDraw(state->mActionId, actor);
                if (player) service->updatePlayerBowTimer(0, -1, ESM4::BowAnimationPhase::End);
            }
            if (!mOblivionBowGroup.empty())
            {
                const auto reset = [&](MWRender::Animation& view) {
                    const auto* metadata = view.getControllerSequenceMetadata(mOblivionBowGroup);
                    if (metadata && view.getObjectRoot())
                        SceneUtil::applySequenceMorphs(*view.getObjectRoot(), *metadata, std::nullopt);
                };
                reset(*mController.mAnimation);
                if (auto* peer = mController.mAnimation->getPlaybackPeer())
                    reset(*peer);
                mController.mAnimation->disable(std::exchange(mOblivionBowGroup, {}));
            }
            mController.mAnimation->detachArrow();
            mController.mAnimation->setPitchFactor(0);
            mOblivionRenderedBow = 0;
            if (mController.mUpperBodyState == UpperBodyState::AttackWindUp || mController.mUpperBodyState == UpperBodyState::AttackRelease)
                mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
        };
        if (!definition || definition->mData.type != ESM4::WeaponType::Bow)
        {
            if (service->findBowState(actor) || mOblivionRenderedBow) stop();
            return false;
        }
        const auto* life = service->findActorLife(actor);
        const auto inputManager = MWBase::Environment::get().getInputManager();
        const auto& stats = mController.mPtr.getClass().getCreatureStats(mController.mPtr);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive || mController.mRecovering
            || mController.mSkipAnim || mController.isScriptedAnimPlaying() || mController.isKnockedOut() || mController.isKnockedDown() || mController.isRecovery()
            || oblivionKnockedState(*world, mController.mPtr) != 0 || oblivionParalyzed(*world, mController.mPtr)
            || (packageService(*world) && packageService(*world)->isRidingHorse(mController.mPtr))
            || (player && (!inputManager->getControlSwitch("playercontrols")
                || !inputManager->getControlSwitch("playerfighting"))))
        {
            stop();
            return false;
        }
        if (const auto* melee = service->findMeleeState(actor); melee
            && (melee->mStrike || melee->mReaction
                || (melee->mFirstPerson && (melee->mFirstPerson->mStrike || melee->mFirstPerson->mReaction))))
        {
            stop();
            return false; // Existing native reactions retain their controller.
        }
        if (stats.getDrawState() != DrawState::Weapon)
        {
            stop();
            if (mController.mWeaponType != ESM::Weapon::None) mController.mAnimation->showWeapons(false);
            mController.mWeapon = {};
            mController.mWeaponType = ESM::Weapon::None;
            mController.mUpperBodyState = UpperBodyState::None;
            return true;
        }
        try
        {
            const auto bowKey = world->getStore().get<ESM4::Weapon>().findFormKey(bowId);
            const auto ammoId = ammo == inventory.end() ? ESM::RefId{}
                : MWWorld::OblivionProfileServices::nativeItemId(world->getStore(), ammo->getCellRef().getRefId());
            const auto ammoKey = world->getStore().get<ESM4::Ammunition>().findFormKey(ammoId);
            if (const auto* state = service->findBowState(actor);
                state && !state->mReleaseCommitted
                    && (!bowKey || !ammoKey || state->mBowBase != *bowKey || state->mAmmoBase != *ammoKey))
                stop();
            if (mController.mWeapon != *right || mController.mWeaponType != ESM::Weapon::MarksmanBow)
            {
                service->endBlocking(actor);
                service->clearMeleeVisualHistory(actor);
                if (!mOblivionBlockGroup.empty()) mController.mAnimation->disable(std::exchange(mOblivionBlockGroup, {}));
                mController.mAnimation->setNativeSequenceLayers({});
                if (auto* peer = mController.mAnimation->getPlaybackPeer()) peer->setNativeSequenceLayers({});
                mOblivionMeleeProjection = mOblivionFirstPersonMeleeProjection = false;
                mController.mWeapon = *right;
                mController.mWeaponType = ESM::Weapon::MarksmanBow;
                mController.mAnimation->showWeapons(true);
            }
            const auto* scripts = mController.mPtr.getRefData().getLuaScripts();
            const bool acceptInput = duration > 0 && (!scripts || scripts->isActive());
            const bool held = mController.getAttackingOrSpell();
            auto input = service->findMeleeState(actor) ? service->findMeleeState(actor)->mInput : ESM4::RuntimeMeleeInput{};
            const bool pressed = acceptInput && held && !input.mInputHeld;
            if (acceptInput)
            {
                input.mInputHeld = held;
                input.mHeldSeconds = 0;
                input.mQueued = ESM4::MeleeQueuedStrike::None;
                if (!held) input.mRequireRelease = false;
                service->setMeleeInput(actor, input);
            }
            if (!service->findBowState(actor) && (player ? pressed && !input.mRequireRelease : held))
            {
                // The HUD already removes the count when the quiver empties.
                // An empty draw neither starts a shot nor reports a broken bow.
                if (ammo == inventory.end() || ammo->getCellRef().getCount() <= 0)
                    return true;
                if (!bowKey || !ammoKey || right->getClass().getItemHealth(*right) <= 0)
                {
                    if (player)
                        MWBase::Environment::get().getWindowManager()->messageBox(
                            Oblivion::unavailableItem(definition->mFullName));
                    return true;
                }
                const auto* ammunition = world->getStore().get<ESM4::Ammunition>().search(*ammoKey);
                if (!MWWorld::oblivionInstantBowEffects(world->getStore(), *definition)
                    || !ammunition || !ammunition->mEnchantment.isZeroOrUnset()
                    || (ammunition->mData.mFlags & ~1u) != 0 || !ammunition->mAmmoEffects.empty())
                {
                    if (player)
                        MWBase::Environment::get().getWindowManager()->messageBox(
                            Oblivion::unavailableItem(ammunition ? ammunition->mFullName : definition->mFullName));
                    return true;
                }
                // Keep the selected draw and its phase keys together for
                // both views, including a held arrow restored from a save.
                std::string bowGroup = "bowattack";
                const auto* peer = mController.mAnimation->getPlaybackPeer();
                if (mController.isSneaking() && mController.mAnimation->hasAnimation("sneakbowattack")
                    && (!peer || peer->hasAnimation("sneakbowattack")))
                    bowGroup = "sneakbowattack";
                else if (!mController.mAnimation->hasAnimation(bowGroup)
                    && mController.mPtr.getType() == ESM::REC_CREA4 && mController.mAnimation->hasAnimation("attackbow"))
                    bowGroup = "attackbow";
                const auto* metadata = mController.mAnimation->getControllerSequenceMetadata(bowGroup);
                if (!metadata || metadata->mCycleType != 2 || metadata->mFrequency <= 0)
                    throw std::invalid_argument("native bowattack sequence is unavailable");
                std::vector<ESM4::MeleeTextKey> textKeys;
                for (const auto& [time, text] : metadata->mTextKeys) textKeys.push_back({time, text});
                const auto keys = ESM4::bowAnimationKeyTimes(textKeys);
                if (keys.mMatchedCount != keys.mTimes.size())
                    throw std::invalid_argument("native bowattack needs five authored phase keys");
                ESM4::RuntimeBowState prepared;
                prepared.mBowBase = *bowKey;
                prepared.mAmmoBase = *ammoKey;
                prepared.mAnimationGroup = bowGroup;
                prepared.mPlaybackRate = definition->mData.speed * metadata->mFrequency;
                prepared.mKeyTimes = keys.mTimes;
                prepared.mProgress.mSequenceOffset = keys.mTimes.front() - service->animationClock(actor);
                const auto id = service->beginBowDraw(actor, std::move(prepared));
                Log(Debug::Info) << (player ? "M15 Player bow draw: id=" : "M15 actor bow draw: id=") << id
                    << (player ? std::string{} : " actor=" + actor.serialize()) << " bow=" << bowKey->serialize()
                    << " ammo=" << ammoKey->serialize();
            }
            const auto* owned = service->findBowState(actor);
            if (!owned)
            {
                mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
                return true;
            }
            // This frame's bow prefix owns the actor clock, even if it
            // completes/withdraws its state before the later idle melee pass.
            mOblivionBowOwnsFrameClock = true;
            if (!service->bindBowPlayback(owned->mActionId, actor))
                throw std::invalid_argument("native bow playback owner is stale");
            const auto id = owned->mActionId;
            if (acceptInput && owned->mProgress.mPhase != ESM4::BowAnimationPhase::End)
            {
                if (player) service->advancePlayerBowPlayback(id, actor, duration, held, pressed, true, false, true);
                else service->advanceBowPlayback(id, actor, duration, false, true);
            }
            else if (acceptInput) service->advanceAnimationClock(actor, duration);
            const auto state = *service->findBowState(actor);
            const float sequenceTime = service->animationClock(actor) + state.mProgress.mSequenceOffset;
            const auto bind = [&](MWRender::Animation& view) {
                const auto* metadata = view.getControllerSequenceMetadata(state.mAnimationGroup);
                if (!metadata || metadata->mStopTime <= metadata->mStartTime)
                    throw std::invalid_argument("native bow view has no authored sequence");
                std::vector<ESM4::MeleeTextKey> textKeys;
                for (const auto& [time, text] : metadata->mTextKeys) textKeys.push_back({time, text});
                const auto keys = ESM4::bowAnimationKeyTimes(textKeys);
                if (keys.mMatchedCount != keys.mTimes.size())
                    throw std::invalid_argument("native bow view lacks phase keys");
                const auto phase
                    = std::min<std::size_t>(static_cast<std::size_t>(state.mProgress.mPhase), keys.mTimes.size() - 2);
                const float span = state.mKeyTimes[phase + 1] - state.mKeyTimes[phase];
                const float fraction = span > 0 ? std::clamp((sequenceTime - state.mKeyTimes[phase]) / span, 0.f, 1.f) : 0;
                const float time = keys.mTimes[phase] + fraction * (keys.mTimes[phase + 1] - keys.mTimes[phase]);
                if (!view.getInfo(state.mAnimationGroup))
                    // The first-person KF turns the shoulders into the
                    // shot using the root and pelvis as well as the arms.
                    // Keep the body's legs available for locomotion.
                    view.play(state.mAnimationGroup, Priority_Weapon,
                        view.isPassivePlayback() ? MWRender::BlendMask_All : MWRender::BlendMask_UpperBody,
                        false, 0.f, "start", "stop", 0, 0, false, MWRender::Animation::PlaybackScope::ThisView);
                const float normalized = std::clamp((time - metadata->mStartTime)
                    / (metadata->mStopTime - metadata->mStartTime), 0.f, 1.f);
                if (!view.setAnimationFrameTime(state.mAnimationGroup, metadata->mTimelineStart
                        + normalized * (metadata->mTimelineStop - metadata->mTimelineStart), MWRender::Animation::PlaybackScope::ThisView))
                    throw std::invalid_argument("native bow renderer refused frame");
                // The KF drives both the bones and the bow's shape. Use
                // this view's source time so the string follows the nock
                // during a held draw, recoil and a restored attack.
                if (auto* model = view.getObjectRoot())
                    SceneUtil::applySequenceMorphs(*model, *metadata, time);
                view.setPitchFactor(1);
            };
            bind(*mController.mAnimation);
            if (auto* peer = mController.mAnimation->getPlaybackPeer()) bind(*peer);
            mOblivionBowGroup = state.mAnimationGroup;
            mOblivionRenderedBow = id;
            mController.mUpperBodyState = state.mReleaseCommitted ? UpperBodyState::AttackRelease : UpperBodyState::AttackWindUp;
            // Reconstruct held geometry after loading without acknowledging a
            // second attachment or spending ammunition.
            if (!state.mReleaseCommitted && state.mProgress.mPhase >= ESM4::BowAnimationPhase::Attach
                && !mController.mAnimation->heldProjectile()) mController.mAnimation->attachArrow();
            const auto event = service->pendingBowEvent(actor, true, true);
            if (event == ESM4::BowActionEvent::Attach)
            {
                if (!mController.mAnimation->heldProjectile()
                    || (mController.mAnimation->getPlaybackPeer() && !mController.mAnimation->getPlaybackPeer()->heldProjectile())
                    || !service->confirmBowAttachment(id, actor))
                    throw std::invalid_argument("native held arrow could not be attached");
                Log(Debug::Info) << (player ? "M15 Player bow attached: id=" : "M15 actor bow attached: id=")
                    << id << (player ? std::string{} : " actor=" + actor.serialize());
            }
            else if (event == ESM4::BowActionEvent::Release)
            {
                if (!MWWorld::Game::releaseArrow(*world, id, *mController.mAnimation))
                    throw std::invalid_argument("native arrow release could not be published");
                MWWorld::SpellRules::breakTimedInvisibility(*world, mController.mPtr);
                mController.mAnimation->detachArrow();
            }
            if (state.mProgress.mPhase == ESM4::BowAnimationPhase::End && acceptInput && (!player || !held))
            {
                if (player) service->updatePlayerBowTimer(0, -1, ESM4::BowAnimationPhase::End);
                if (!service->finishBowPlayback(id, actor)) throw std::invalid_argument("native bow completion is stale");
                stop();
            }
            return true;
        }
        catch (const std::exception& error)
        {
            Log(Debug::Warning) << "M15 native bow rejected: " << error.what();
            stop();
            if (player && mController.getAttackingOrSpell())
            {
                auto input = service->findMeleeState(actor) ? service->findMeleeState(actor)->mInput : ESM4::RuntimeMeleeInput{};
                input.mRequireRelease = true;
                service->setMeleeInput(actor, input);
            }
            return true;
        }
    }

    bool CharacterController::SessionPlayback::updateOblivionWeaponState(float duration)
    {
        if (updateOblivionSpellCast(duration)) return true;
        if (updateOblivionStaffCast(duration)) return true;
        if (updateOblivionBow(duration)) return true;
        if (mController.mRecovering) return true;
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorld().operator MWBase::World*());
        auto* service = world ? MWMechanics::combatService(*world) : nullptr;
        if (!service || !mController.mAnimation)
            return false;
        const bool player = mController.mPtr == world->getPlayerPtr();
        const auto actor = player ? ESM::FormKey::dynamic("player", 1) : mController.mPtr.getCellRef().getFormKey();
        const auto* life = service->findActorLife(actor);
        const auto& cls = mController.mPtr.getClass();
        const auto& stats = cls.getCreatureStats(mController.mPtr);
        const bool drawn = stats.getDrawState() == DrawState::Weapon || mController.mPtr.getType() == ESM::REC_CREA4;
        const auto hasResidentHeld = [](const auto* state) {
            const auto resident = [](const auto& cache) {
                return std::any_of(cache.begin(), cache.end(), [](const auto& entry) { return entry.resident(); });
            };
            return state && (resident(state->mHeldBlocks)
                || (state->mFirstPerson && resident(state->mFirstPerson->mHeldBlocks)));
        };
        const auto releaseBlock = [&] {
            const auto* heldState = service->findMeleeState(actor);
            if (hasResidentHeld(heldState))
            {
                const bool counter = heldState->mStrike && heldState->mStrike->mKind == ESM4::MeleeStrikeKind::Counter;
                const auto cause = counter ? heldState->mStrike->mActionId : 0;
                if (service->getProcessAction(actor) == ESM4::ProcessAction::AttackWindup && counter)
                {
                    Log(Debug::Verbose) << "M15 Counter block release deferred: actor=" << actor.serialize()
                                        << " id=" << cause << " action=2";
                    return false;
                }
                if (!MWWorld::Game::releaseHeldBlock(*world, mController.mPtr)) return false;
                // Slot3 now belongs to the passive cache; clear only its owner
                // bindings so the next pass does not disable its event tracks.
                mOblivionRenderedStrike = mOblivionFirstPersonRenderedStrike = 0;
                mController.mCurrentWeapon.clear(); mOblivionFirstPersonStrikeGroup.clear();
                mOblivionRenderedReaction = mOblivionFirstPersonRenderedReaction = 0;
                mOblivionReactionGroup.clear(); mOblivionFirstPersonReactionGroup.clear();
                mOblivionPoseSnapshot.reset(); mOblivionFirstPersonPoseSnapshot.reset();
                mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
                const auto group = std::exchange(mOblivionBlockGroup, {});
                Log(Debug::Verbose) << "M15 block release: actor=" << actor.serialize() << " group=" << group;
                if (counter) Log(Debug::Verbose) << "M15 Counter block released: actor=" << actor.serialize()
                    << " id=" << cause << " action=" << service->getProcessAction(actor);
                return true;
            }
            if (const auto* state = service->findMeleeState(actor); state && state->mStrike
                && state->mStrike->mKind == ESM4::MeleeStrikeKind::Counter)
            {
                const auto cause = state->mStrike->mActionId;
                if (service->getProcessAction(actor) == ESM4::ProcessAction::AttackWindup)
                {
                    Log(Debug::Verbose) << "M15 Counter block release deferred: actor=" << actor.serialize()
                                        << " id=" << cause << " action=2";
                    return false;
                }
                if (!MWWorld::Game::releaseCounterBlock(*world, mController.mPtr, mOblivionBlockGroup)) return false;
                // The cache now owns Counter's remaining visual lifetime.
                // Keep its renderer state until the native frame retires it.
                mOblivionRenderedStrike = 0;
                mController.mCurrentWeapon.clear();
                mOblivionFirstPersonRenderedStrike = 0;
                mOblivionFirstPersonStrikeGroup.clear();
                mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
                Log(Debug::Verbose) << "M15 Counter block released: actor=" << actor.serialize()
                                    << " id=" << cause << " action=" << service->getProcessAction(actor);
            }
            else
                service->endBlocking(actor);
            // Clear posture before animation-end observers can query/save it.
            const std::string group = std::exchange(mOblivionBlockGroup, {});
            if (!group.empty())
            {
                Log(Debug::Verbose) << "M15 block release: actor=" << actor.serialize() << " group=" << group;
                mController.mAnimation->disable(group);
            }
            return true;
        };
        const auto interrupt = [&] { cancelOblivionCombatInput(); };
        // Scripts can lock combat between input sampling and contact. Withdraw
        // the pending action before dispatch and reject input while locked.
        if (player)
        {
            const auto input = MWBase::Environment::get().getInputManager();
            if (!input->getControlSwitch("playercontrols") || !input->getControlSwitch("playerfighting"))
            {
                interrupt();
                return false;
            }
        }
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
        {
            interrupt();
            return false;
        }
        try { bindOblivionHeldBlock(); }
        catch (const std::invalid_argument& error)
        {
            Log(Debug::Verbose) << "M15 held restore binding rejected: actor=" << actor.serialize() << " reason=" << error.what();
            interrupt();
            return false;
        }
        // Scene construction and the first mechanics frame precede Lua's
        // queued OnActive event. Bind saved ownership until local scripts have
        // activated; interpreting their default controls would manufacture a
        // release on load. Zero-duration renderer refreshes also supply no input.
        const auto* localScripts = mController.mPtr.getRefData().getLuaScripts();
        const auto* initialMelee = service->findMeleeState(actor);
        if ((duration == 0 || (localScripts && !localScripts->isActive()))
            && (hasResidentHeld(initialMelee) || (initialMelee && initialMelee->mInput.mRequireRelease)))
        {
            Log(Debug::Verbose) << "M15 held initialization: actor=" << actor.serialize() << " input deferred";
            return false;
        }
        const auto* earlyControls = MWBase::Environment::get().getLuaManager()->getActorControls(mController.mPtr);
        const auto holdingAiBlock = [&] {
            const auto* state = service->findMeleeState(actor);
            return !player && state && state->mAiIntent && state->mInput.mHeldSeconds > 0
                && service->getProcessAction(actor) == ESM4::ProcessAction::Block;
        };
        if ((!earlyControls || !earlyControls->mBlock) && !holdingAiBlock()
            && service->getProcessAction(actor) == ESM4::ProcessAction::Block
            && hasResidentHeld(service->findMeleeState(actor)))
            if (!releaseBlock()) return false;
        // BlockHit keeps the held BlockIdle channel resident. A fresh renderer
        // has neither layer yet, so reconstruct the held NPC layer before
        // recovery decides whether channel1 is present. This projects existing
        // action6; beginBlocking would reject an owned reaction and must not be
        // used to manufacture another authority transition here.
        if (const auto* state = service->findMeleeState(actor);
            state && state->mReaction && state->mReaction->mKind == ESM4::MeleeReactionKind::BlockHit
            && mOblivionBlockGroup.empty() && !player
            && (mController.mPtr.getType() == ESM::REC_NPC_4 || mController.mPtr.getType() == ESM::REC_CREA4) && drawn
            && service->getProcessAction(actor) == ESM4::ProcessAction::Block
            && !mController.isScriptedAnimPlaying() && !mController.isKnockedOut() && !mController.isKnockedDown() && !mController.isRecovery()
            && oblivionKnockedState(*world, mController.mPtr) == 0 && !oblivionParalyzed(*world, mController.mPtr) && !mController.mSkipAnim)
        {
            const auto* controls = MWBase::Environment::get().getLuaManager()->getActorControls(mController.mPtr);
            if ((controls && controls->mBlock) || holdingAiBlock())
                try
                {
                    const auto cause = state->mReaction->mContactId;
                    auto& inventory = cls.getInventoryStore(mController.mPtr);
                    const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                    const MWWorld::Ptr weapon = right == inventory.end() ? MWWorld::Ptr{} : *right;
                    std::string family = "handtohand";
                    int weaponType = ESM::Weapon::HandToHand;
                    if (!weapon.isEmpty())
                    {
                        const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                            world->getStore(), weapon.getCellRef().getRefId());
                        const auto* form = id.getIf<ESM::FormId>();
                        const auto* record = form ? world->getStore().get<ESM4::Weapon>().search(*form) : nullptr;
                        if (!record || !ESM4::WeaponType::melee(record->mData.type))
                            throw std::invalid_argument("unsupported held BlockHit weapon binding");
                        family = record->mData.type % 2 ? "twohand" : "onehand";
                        weaponType = record->mData.type % 2
                            ? ESM::Weapon::LongBladeTwoHand : ESM::Weapon::LongBladeOneHand;
                    }
                    bool shield = false;
                    if (const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
                        left != inventory.end() && left->getType() == ESM::REC_ARMO)
                    {
                        const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                            world->getStore(), left->getCellRef().getRefId());
                        const auto* form = id.getIf<ESM::FormId>();
                        const auto* armor = form ? world->getStore().get<ESM4::Armor>().search(*form) : nullptr;
                        if (!armor || !(armor->mArmorFlags & ESM4::Armor::TES4_Shield))
                            throw std::invalid_argument("unsupported held BlockHit shield binding");
                        shield = true;
                    }
                    const std::string group = shield ? "blockidle" : family + "blockidle";
                    const auto* metadata = mController.mAnimation->getControllerSequenceMetadata(group);
                    const float start = mController.mAnimation->getTextKeyTimeInGroup(group, group + ": start");
                    const float stop = mController.mAnimation->getTextKeyTimeInGroup(group, group + ": stop");
                    if (!metadata || metadata->mCycleType != 0 || start < 0 || stop <= start)
                        throw std::invalid_argument("held BlockHit requires a cyclic BlockIdle resource");
                    mController.mWeapon = weapon;
                    mController.mWeaponType = weaponType;
                    mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
                    mController.mAnimation->showWeapons(true);
                    mOblivionBlockGroup = group;
                    mController.playBlendedAnimation(group, Priority_Weapon, MWRender::BlendMask_UpperBody,
                        false, 1.f, "start", "stop", 0.f, std::numeric_limits<std::uint32_t>::max(), true);
                    Log(Debug::Verbose) << "M15 block begin: actor=" << actor.serialize() << " group=" << group
                                        << " restored_reaction=" << cause;
                }
                catch (const std::exception& error)
                {
                    Log(Debug::Verbose) << "M15 reaction binding rejected: actor=" << actor.serialize()
                                        << " reason=" << error.what();
                    interrupt();
                    return false;
                }
        }
        const auto* heldState = service->findMeleeState(actor);
        const bool typedHeld = heldState && (!heldState->mHeldBlocks.empty()
            || (heldState->mFirstPerson && !heldState->mFirstPerson->mHeldBlocks.empty()));
        const bool blockIdlePresent = typedHeld ? [&] {
            const bool firstActive = player && world->isFirstPerson();
            const auto& cache = firstActive && heldState->mFirstPerson
                ? heldState->mFirstPerson->mHeldBlocks : heldState->mHeldBlocks;
            return std::any_of(cache.begin(), cache.end(), [](const auto& entry) { return entry.resident(); });
        }() : !mOblivionBlockGroup.empty() && mController.mAnimation->getInfo(mOblivionBlockGroup);
        if (const auto* state = service->findMeleeState(actor); state && state->mStrike
            && state->mStrike->mKind == ESM4::MeleeStrikeKind::Counter && state->mStrike->mInactive)
        {
            const auto strike = *state->mStrike;
            if (service->finishMeleeStrike(strike.mActionId, actor, blockIdlePresent))
            {
                mOblivionRenderedStrike = 0;
                mController.mCurrentWeapon.clear(); mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
                mController.mAnimation->disable(strike.mAnimationGroup, state->mFirstPerson && state->mFirstPerson->mStrike
                    ? MWRender::Animation::PlaybackScope::ThisView : MWRender::Animation::PlaybackScope::AllViews);
                Log(Debug::Verbose) << "M15 counter recovered: actor=" << actor.serialize()
                                    << " id=" << strike.mActionId << " action=" << service->getProcessAction(actor);
            }
        }
        service->finishFirstPersonMeleeStrike(actor);
        const auto* recovering = service->findMeleeState(actor);
        const auto recoveryCause = recovering && recovering->mReaction ? recovering->mReaction->mContactId : 0;
        if (service->recoverInactiveMeleeReaction(actor, blockIdlePresent))
            Log(Debug::Verbose) << "M15 reaction recovered: actor=" << actor.serialize()
                                << " cause=" << recoveryCause << " action=" << service->getProcessAction(actor);
        if (const auto* state = service->findMeleeState(actor);
            state && (state->mReaction || (state->mFirstPerson && state->mFirstPerson->mReaction)))
        {
            if (mController.isScriptedAnimPlaying() || mController.isKnockedOut() || mController.isKnockedDown() || mController.isRecovery()
                || oblivionKnockedState(*world, mController.mPtr) != 0 || oblivionParalyzed(*world, mController.mPtr) || mController.mSkipAnim)
            {
                interrupt();
                return false;
            }
            // Reaction ownership must not keep the removed carried mesh alive.
            // The normal equipment path below is deferred until recovery, while
            // disarm has already published its inventory and world-body change.
            if (mController.mPtr.getType() == ESM::REC_NPC_4)
            {
                auto& inventory = cls.getInventoryStore(mController.mPtr);
                const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                const MWWorld::Ptr equipped = right == inventory.end() ? MWWorld::Ptr{} : *right;
                if (equipped != mController.mWeapon)
                {
                    mController.mAnimation->showWeapons(drawn);
                    mController.mWeapon = equipped;
                    Log(Debug::Verbose) << "M15 reaction equipment refreshed: actor=" << actor.serialize()
                        << " weapon=" << (equipped.isEmpty() ? "none" : equipped.getCellRef().getRefId().toString());
                }
            }
            try { bindOblivionMeleeReaction(); }
            catch (const std::invalid_argument& error)
            {
                Log(Debug::Verbose) << "M15 reaction binding rejected: actor=" << actor.serialize()
                                    << " reason=" << error.what();
                interrupt();
            }
            return false;
        }
        if (!drawn || mController.isScriptedAnimPlaying() || mController.isKnockedOut() || mController.isKnockedDown() || mController.isRecovery()
            || oblivionKnockedState(*world, mController.mPtr) != 0 || oblivionParalyzed(*world, mController.mPtr)
            || mController.mSkipAnim || (player && packageService(*world) && packageService(*world)->isRidingHorse(mController.mPtr)))
        {
            interrupt();
            if (!drawn && mController.mWeaponType != ESM::Weapon::None)
            {
                mController.mAnimation->showWeapons(false);
                mController.mWeaponType = ESM::Weapon::None;
                mController.mWeapon = {};
            }
            return false;
        }
        MWWorld::Ptr weapon;
        const bool creature = mController.mPtr.getType() == ESM::REC_CREA4;
        std::string family = "handtohand";
        bool shield = false;
        ESM::FormKey weaponBase;
        float speed = 1;
        int weaponType = ESM::Weapon::HandToHand;
        std::uint8_t powerSkill = ESM4::AV::HandToHand;
        if (cls.hasInventoryStore(mController.mPtr))
        {
            auto& inventory = cls.getInventoryStore(mController.mPtr);
            const auto left = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedLeft);
            if (left != inventory.end() && left->getType() == ESM::REC_ARMO)
            {
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                    world->getStore(), left->getCellRef().getRefId());
                const auto* form = id.getIf<ESM::FormId>();
                const auto* armor = form ? world->getStore().get<ESM4::Armor>().search(*form) : nullptr;
                if (!armor || !(armor->mArmorFlags & ESM4::Armor::TES4_Shield))
                {
                    interrupt();
                    return false;
                }
                shield = true;
            }
            auto equipped = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            if (equipped != inventory.end())
            {
                weapon = *equipped;
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(
                    world->getStore(), weapon.getCellRef().getRefId());
                const auto* form = id.getIf<ESM::FormId>();
                const auto* record = form ? world->getStore().get<ESM4::Weapon>().search(*form) : nullptr;
                if (!record || !ESM4::WeaponType::melee(record->mData.type) || !std::isfinite(record->mData.speed)
                    || record->mData.speed <= 0)
                {
                    interrupt();
                    return false; // Bow/staff have their own native controller path.
                }
                powerSkill = ESM4::WeaponType::meleeSkill(record->mData.type);
                family = record->mData.type % 2 ? "twohand" : "onehand";
                speed = record->mData.speed;
                weaponBase = ESM::FormKeyResolver(world->getContentFiles()).toFormKey(*form);
                weaponType = record->mData.type % 2 ? ESM::Weapon::LongBladeTwoHand : ESM::Weapon::LongBladeOneHand;
            }
        }
        if (const auto* state = service->findMeleeState(actor); state && state->mStrike
            && (state->mStrike->mWeaponBase != weaponBase || (mOblivionRenderedStrike && weapon != mController.mWeapon)))
            interrupt();
        if (const auto* state = service->findMeleeState(actor);
            state && state->mFirstPerson && state->mFirstPerson->mStrike
                && state->mFirstPerson->mStrike->mWeaponBase != weaponBase)
            interrupt();
        const bool hadEquippedState = mController.mUpperBodyState != UpperBodyState::None;
        const bool equipmentChanged = weapon != mController.mWeapon || weaponType != mController.mWeaponType || !hadEquippedState;
        // Construction seeds the type before the first native item binding.
        // Binding that same item must retain a saved held block; later item
        // and animation-family changes still withdraw the old block.
        const bool initialEquipmentBinding = mController.mWeapon.isEmpty() && !weapon.isEmpty()
            && mController.mWeaponType == weaponType;
        mController.mWeapon = weapon;
        mController.mWeaponType = weaponType;
        mController.mUpperBodyState = UpperBodyState::WeaponEquipped;
        // Hiding a player's weapon clears shared attack intent. Drawn unarmed
        // combat must retain that intent, and an unchanged weapon needs no rebuild.
        if (equipmentChanged)
            mController.mAnimation->showWeapons(true);
        if (const auto* state = service->findMeleeState(actor); state && state->mDodge)
        {
            if ((mController.mDodgeAction && equipmentChanged && !initialEquipmentBinding)
                || state->mDodge->mBody.mTime >= state->mDodge->mBody.mEnd)
            {
                const auto id = state->mDodge->mActionId;
                const bool finished = state->mDodge->mBody.mTime >= state->mDodge->mBody.mEnd;
                service->endBlockingDodge(actor);
                bindOblivionBlockingDodge();
                Log(Debug::Verbose) << "M15 blocking dodge " << (finished ? "finished" : "cancelled")
                    << ": id=" << id << " action=" << service->getProcessAction(actor);
            }
            else
            {
                bindOblivionBlockingDodge();
                return false;
            }
        }
        const auto* controls = player && Oblivion::holdingWithTelekinesis(*world)
            ? nullptr : MWBase::Environment::get().getLuaManager()->getActorControls(mController.mPtr);
        // Shield block animations use the default weapon family.
        const std::string blockGroup = shield ? "blockidle" : family + "blockidle";
        const auto* blockState = service->findMeleeState(actor);
        const bool counterActive = blockState && blockState->mStrike
            && blockState->mStrike->mKind == ESM4::MeleeStrikeKind::Counter;
        // A newly selected Counter already binds the post-break weapon state.
        // Its independent old slot1 cache may still be fading or in NI5.
        // Ordinary weapon swaps still fail the strike-binding checks above.
        if (!counterActive && ((equipmentChanged && hadEquippedState && !initialEquipmentBinding)
            || (!mOblivionBlockGroup.empty() && mOblivionBlockGroup != blockGroup)))
        {
            if (hasResidentHeld(service->findMeleeState(actor)))
            {
                // A broken blocking weapon can leave native slot1 in NI5:
                // its unequip callback preserves that cache and the wear
                // caller's release attempt defers. Keep using the saved group
                // until release succeeds, including after a fresh-process load.
                if (service->getProcessAction(actor) == ESM4::ProcessAction::Block)
                {
                    if (!releaseBlock()) return false;
                }
                else interrupt();
            }
            else releaseBlock();
        }
        bool blockAccepted = false;
        const bool blocking = (controls && controls->mBlock) || holdingAiBlock();
        if (!counterActive && blocking && mController.mAnimation->hasAnimation(blockGroup))
        {
            const bool resident = hasResidentHeld(service->findMeleeState(actor));
            if (resident && service->getProcessAction(actor) == ESM4::ProcessAction::Block)
            {
                bindOblivionHeldBlock();
                return false;
            }
            // Legacy action6 has no recoverable held timing. Keep its existing
            // playback until release; fresh activations use the native cache.
            const bool legacy = !resident && service->getProcessAction(actor) == ESM4::ProcessAction::Block;
            blockAccepted = legacy ? service->beginBlocking(actor) : MWWorld::Game::beginHeldBlock(*world, mController.mPtr, blockGroup);
            if (blockAccepted)
            {
                mOblivionBlockGroup = blockGroup;
                if (legacy)
                {
                    if (!mController.mAnimation->isPlaying(blockGroup))
                        mController.playBlendedAnimation(blockGroup, Priority_Weapon, MWRender::BlendMask_UpperBody,
                            false, 1.f, "start", "stop", 0.f, std::numeric_limits<std::uint32_t>::max(), true);
                }
                else
                {
                    bindOblivionHeldBlock();
                    // Anchor manager state before projection, matching its
                    // ordinary frame path without consuming another delta.
                    advanceOblivionMeleeReactionFrame(0);
                    Log(Debug::Verbose) << "M15 block begin: actor=" << actor.serialize() << " group=" << blockGroup;
                }
                return false;
            }
        }
        // Counter action2 defers release. After contact, action6 can release
        // posture while cached slot3 and held-slot retirement keep advancing.
        if (!counterActive || !blocking) releaseBlock();
        persistOblivionMeleeProgress();
        const auto* saved = service->findMeleeState(actor);
        auto input = saved ? saved->mInput : ESM4::RuntimeMeleeInput{};
        if (player && equipmentChanged && hadEquippedState)
        {
            // The same held key must not turn a cancelled weapon strike into
            // an ordinary or power punch. Retain that release requirement in
            // the native input owner so a save cannot discard it.
            input.mRequireRelease = input.mRequireRelease || mController.getAttackingOrSpell();
            input.mHeldSeconds = 0;
            input.mQueued = ESM4::MeleeQueuedStrike::None;
        }
        bool active = saved && saved->mStrike;
        bool power = active && saved->mStrike->mKind >= ESM4::MeleeStrikeKind::StandingPower;
        bool queueWindow = !active;
        if (active)
        {
            const auto strike = *saved->mStrike;
            mController.mCurrentWeapon = strike.mAnimationGroup;
            const float start = mController.mAnimation->getTextKeyTimeInGroup(strike.mAnimationGroup, strike.mAnimationGroup + ": start");
            const float stop = mController.mAnimation->getTextKeyTimeInGroup(strike.mAnimationGroup, strike.mAnimationGroup + ": stop");
            if (start < 0 || stop <= start || strike.mAnimationTime > stop
                || !service->bindMeleePlayback(strike.mActionId, actor))
            {
                interrupt();
                active = false;
            }
            else
            {
                if (mOblivionRenderedStrike != strike.mActionId || !mController.mAnimation->getInfo(strike.mAnimationGroup))
                {
                    mOblivionRenderedStrike = strike.mActionId;
                    Log(Debug::Verbose) << "M15 melee restore: actor=" << actor.serialize()
                                        << " id=" << strike.mActionId << " time=" << strike.mAnimationTime;
                    const float fraction = (std::max(start, strike.mAnimationTime) - start) / (stop - start);
                    try
                    {
                        if ((saved->mFirstPerson && saved->mFirstPerson->mStrike)
                            || strike.mKind == ESM4::MeleeStrikeKind::Counter)
                            mController.mAnimation->play(strike.mAnimationGroup, Priority_Weapon, MWRender::BlendMask_All,
                                false, 0.f, "start", "stop", fraction, 0, false,
                                MWRender::Animation::PlaybackScope::ThisView,
                                strike.mKind == ESM4::MeleeStrikeKind::Counter ? std::string_view(mOblivionBlockGroup)
                                    : std::string_view{});
                        else
                            mController.playBlendedAnimation(strike.mAnimationGroup, Priority_Weapon, MWRender::BlendMask_All,
                                false, strike.mPlaybackSpeed, "start", "stop", fraction, 0);
                    }
                    catch (...)
                    {
                        interrupt();
                        throw;
                    }
                }
                const float window = mController.mAnimation->getTextKeyTimeInGroup(strike.mAnimationGroup, "a:");
                queueWindow = !power && (strike.mSequenceTiming
                    ? strike.mOrdinaryPhase >= ESM4::OrdinaryMeleePhase::Queue
                    : window >= 0 && strike.mAnimationTime > window);
                float complete = 0;
                if (!mController.mAnimation->getInfo(strike.mAnimationGroup, &complete)
                    || (!strike.mSequenceTiming && complete >= 1))
                {
                    interrupt();
                    active = false;
                    queueWindow = true;
                }
            }
        }
        std::optional<ESM4::MeleeInputSettings> inputSettings;
        const auto settingsForInput = [&]() -> const ESM4::MeleeInputSettings& {
            if (!inputSettings)
                inputSettings = MWWorld::resolveOblivionMeleeInputSettings(world->getStore());
            return *inputSettings;
        };
        const auto powerKindForInput = [&] {
            if (!creature)
            {
                const int baseSkill = player ? service->getPlayerBaseValue(powerSkill)
                    : service->getNonPlayerBaseValue(actor, powerSkill, world->getStore());
                const auto& movement = cls.getMovementSettings(mController.mPtr);
                const auto direction = ESM4::sidePowerAttackDirection(baseSkill,
                    movement.mPosition[0], movement.mPosition[1], settingsForInput().mMastery);
                if (direction)
                    return *direction == ESM4::PowerAttackDirection::Left
                        ? ESM4::MeleeStrikeKind::LeftPower : ESM4::MeleeStrikeKind::RightPower;
                if (const auto longitudinal = ESM4::longitudinalPowerAttackDirection(baseSkill,
                        movement.mPosition[0], movement.mPosition[1], settingsForInput().mMastery))
                    return *longitudinal == ESM4::PowerAttackDirection::Forward
                        ? ESM4::MeleeStrikeKind::ForwardPower : ESM4::MeleeStrikeKind::BackwardPower;
            }
            return ESM4::MeleeStrikeKind::StandingPower;
        };
        const auto airborneForInput = [&] {
            // The shared jump group spans native JumpStart/JumpLoop/JumpLand.
            // Keep that animation predicate ahead of physical state, including
            // landing playback on an already grounded body.
            const std::optional<std::uint8_t> jumpGroup = !mController.mCurrentJump.empty()
                    && mController.mAnimation->isPlaying(mController.mCurrentJump)
                ? std::optional<std::uint8_t>{ESM4::MotionState::FirstJumpGroup} : std::nullopt;
            // Bridge common live motion states; this does not establish every
            // original Havok context transition (climbing, noclip, jump windup).
            const std::uint32_t motion = world->isSwimming(mController.mPtr) ? ESM4::MotionState::Swimming
                : world->isFlying(mController.mPtr)                          ? ESM4::MotionState::Flying
                : world->isOnGround(mController.mPtr)                        ? ESM4::MotionState::Grounded
                                                                             : ESM4::MotionState::Airborne;
            return ESM4::nativeAttackAirborne(jumpGroup, motion);
        };
        const bool held = mController.getAttackingOrSpell();
        if (!held) input.mRequireRelease = false;
        const bool pressed = held && !input.mInputHeld && !input.mRequireRelease;
        std::optional<ESM4::MeleeStrikeKind> selected;
        bool powerSpeechSelected = false;
        bool powerSpeechStarted = false;
        MWWorld::Ptr powerSpeaker;
        std::weak_ptr<const char> powerSpeakerIdentity;
        if (!input.mRequireRelease && input.mQueued != ESM4::MeleeQueuedStrike::None && queueWindow)
            selected = input.mQueued == ESM4::MeleeQueuedStrike::Power
                ? (saved && saved->mAiIntent ? ESM4::MeleeStrikeKind::StandingPower : powerKindForInput())
                : input.mPreferLeft ? ESM4::MeleeStrikeKind::Left : ESM4::MeleeStrikeKind::Right;
        else if (pressed)
        {
            input.mHeldSeconds = 0;
            if (!active)
            {
                if (!player && saved && saved->mAiIntent)
                {
                    const auto policy = service->resolveCombatPolicy(
                        world->getStore(), service->findActorValues(actor)->mBase, actor);
                    // Mobile power inputs were handled by the queue above.
                    selected = isOblivionStationaryMeleeStyle(policy.mStandard)
                        ? selectOblivionStationaryMeleeStrike(policy.mStandard, input.mPreferLeft)
                        : input.mPreferLeft ? ESM4::MeleeStrikeKind::Left : ESM4::MeleeStrikeKind::Right;
                }
                else
                    selected = input.mPreferLeft ? ESM4::MeleeStrikeKind::Left : ESM4::MeleeStrikeKind::Right;
            }
            else if (!stats.getStance(CreatureStats::Stance_Sneak) || world->isSwimming(mController.mPtr))
                input.mQueued = ESM4::MeleeQueuedStrike::Ordinary;
        }
        else if (held && !input.mRequireRelease)
        {
            if (!power && input.mQueued != ESM4::MeleeQueuedStrike::Power)
                input.mHeldSeconds += duration;
            const auto& settings = settingsForInput();
            if (input.mHeldSeconds > settings.mPowerAttackDelay)
            {
                input.mHeldSeconds = 0;
                const int acrobatics = player ? service->getPlayerBaseValue(ESM4::AV::Acrobatics)
                    : service->getNonPlayerBaseValue(actor, ESM4::AV::Acrobatics, world->getStore());
                if (!ESM4::heldPowerAttackAllowed(acrobatics, world->isSwimming(mController.mPtr),
                        airborneForInput(), settings))
                    input.mQueued = ESM4::MeleeQueuedStrike::Ordinary;
                else if (active && saved->mStrike->mAnimationTime > 0)
                    input.mQueued = ESM4::MeleeQueuedStrike::Power;
                else
                    selected = powerKindForInput();
            }
        }
        input.mInputHeld = held;
        if (player && selected && *selected >= ESM4::MeleeStrikeKind::StandingPower)
        {
            powerSpeaker = mController.mPtr;
            powerSpeakerIdentity = mController.mPtr.getRefData().prepareRuntimeIdentity();
            // A failed animation attempt still consumes the draw.
            powerSpeechSelected = MWWorld::Game::rollPlayerPowerAttackSpeech(*world);
        }
        if (selected)
        {
            const int acrobatics = player ? service->getPlayerBaseValue(ESM4::AV::Acrobatics)
                : service->getNonPlayerBaseValue(actor, ESM4::AV::Acrobatics, world->getStore());
            if (!ESM4::airborneMeleeStartAllowed(acrobatics, airborneForInput(), settingsForInput()))
            {
                Log(Debug::Verbose) << "M15 melee start rejected: actor=" << actor.serialize()
                                    << " reason=airborne-acrobatics base=" << acrobatics;
                input.mQueued = ESM4::MeleeQueuedStrike::None;
                selected.reset();
            }
        }
        if (selected)
        {
            // Backward and sneak admission remain separate adapter work.
            constexpr std::array suffixes = {"attackleft", "attackright", "attackpower", "attackforwardpower",
                "attackbackpower", "attackleftpower", "attackrightpower"};
            const std::string group = family + suffixes[static_cast<unsigned>(*selected)];
            Log(Debug::Verbose) << "M15 melee selection: actor=" << actor.serialize()
                                << " group=" << group << " available=" << mController.mAnimation->hasAnimation(group);
            input.mQueued = ESM4::MeleeQueuedStrike::None;
            if (mController.mAnimation->hasAnimation(group))
            {
                const float start = mController.mAnimation->getTextKeyTimeInGroup(group, group + ": start");
                const float stop = mController.mAnimation->getTextKeyTimeInGroup(group, group + ": stop");
                bool nativeKeysValid = true;
                std::optional<NativeMeleePlayback> nativePlayback;
                std::optional<NativeMeleePlayback> firstPlayback;
                std::optional<OblivionMeleeStrikeViews> views;
                float nativeEase = 0;
                {
                    nativePlayback = nativeMeleePlayback(*mController.mAnimation, group,
                        *selected >= ESM4::MeleeStrikeKind::StandingPower);
                    nativeKeysValid = nativePlayback.has_value();
                    if (nativePlayback)
                    {
                        try
                        {
                            std::optional<std::uint8_t> priorFrames;
                            const std::string prior(mController.mAnimation->getActiveAnimationGroup(MWRender::BoneGroup_RightArm));
                            if (!prior.empty())
                                if (const auto* metadata = mController.mAnimation->getControllerSequenceMetadata(prior))
                                    priorFrames = ESM4::meleeBlendFrames(nativeRawKeys(*metadata));
                            nativeEase = ESM4::meleeBlendDuration(priorFrames, nativePlayback->mBlendFrames);
                            const auto* current = service->findMeleeState(actor);
                            const auto prepareView = [&](MWRender::Animation& view, const NativeMeleePlayback& playback,
                                    const OblivionMeleeSlot3Source& old,
                                    std::optional<ESM4::RuntimeRetiringMeleeSequence>& outgoing) {
                                ESM4::RuntimeMeleeStrike incoming{1, *selected, weaponBase, group, speed,
                                    playback.mTimelineBegin, false};
                                if (*selected >= ESM4::MeleeStrikeKind::StandingPower)
                                    incoming.mPowerPhase = ESM4::PowerMeleePhase::Start;
                                incoming.mSequenceTiming = ESM4::MeleeSequenceTiming{};
                                std::optional<std::uint8_t> oldFrames;
                                if (old && !old.mInactive)
                                    if (const auto* metadata = view.getControllerSequenceMetadata(old.mGroup))
                                        oldFrames = ESM4::meleeBlendFrames(nativeRawKeys(*metadata));
                                const float ease = ESM4::meleeBlendDuration(oldFrames, playback.mBlendFrames);
                                incoming.mSequenceTiming->mEasing = ease > 0;
                                incoming.mSequenceTiming->mEaseEnd = ease;
                                if (ease > 0)
                                {
                                    if (old && !old.mInactive && old.mTiming && old.mTiming->mOffset
                                        && !old.mTiming->mEasing && !old.mPose && old.mGroup != group)
                                        outgoing = ESM4::RuntimeRetiringMeleeSequence{old.mCause,
                                            std::string(old.mGroup), old.mAnimationTime, *old.mTiming, {ease, {}}};
                                    else
                                    {
                                        incoming.mPoseSnapshot = view.captureNativeSequencePose(group, 0);
                                        if (!incoming.mPoseSnapshot) throw std::invalid_argument("missing native strike pose");
                                        incoming.mSequenceTiming->mOffset = 0.f;
                                    }
                                }
                                incoming.validate();
                                return incoming;
                            };
                            if (player || oblivionMeleeSlot3Source(current))
                            {
                                views.emplace();
                                views->mBody = prepareView(*mController.mAnimation, *nativePlayback,
                                    oblivionMeleeSlot3Source(current), views->mBodyOutgoing);
                            }
                            if (player)
                            {
                                auto* first = mController.mAnimation->getPlaybackPeer();
                                firstPlayback = first ? nativeMeleePlayback(*first, group,
                                    *selected >= ESM4::MeleeStrikeKind::StandingPower) : std::nullopt;
                                if (!firstPlayback) throw std::invalid_argument("missing paired native strike resource");
                                const auto firstClock = current && current->mFirstPerson
                                    ? current->mFirstPerson->mClock : service->animationClock(actor);
                                views->mFirstPerson = ESM4::RuntimeFirstPersonMeleeState{firstClock, {},
                                    prepareView(*first, *firstPlayback,
                                        oblivionMeleeSlot3Source(current && current->mFirstPerson
                                            ? &*current->mFirstPerson : nullptr), views->mFirstPersonOutgoing)};
                            }
                        }
                        catch (const std::invalid_argument&)
                        {
                            nativeKeysValid = false;
                        }
                    }
                    if (!nativeKeysValid)
                        Log(Debug::Verbose) << "M15 melee start rejected: actor=" << actor.serialize()
                                            << " reason=native-melee-keys group=" << group;
                }
                if (start >= 0 && stop > start && nativeKeysValid)
                {
                    // A rejected replacement must not cancel the current strike.
                    const std::string oldGroup = active ? saved->mStrike->mAnimationGroup : std::string{};
                    if (active && !views) interrupt();
                    const bool nativeActivation = views.has_value();
                    std::uint64_t id;
                    try { id = service->beginMeleeStrike(actor, *selected, group, speed, weaponBase, std::move(views)); }
                    catch (const std::invalid_argument& error)
                    {
                        Log(Debug::Verbose) << "M15 melee start rejected: actor=" << actor.serialize()
                                            << " reason=" << error.what();
                        service->setMeleeInput(actor, input);
                        return false;
                    }
                    service->setMeleeInput(actor, input); // Publish input before text-key/Lua callbacks.
                    mController.mCurrentWeapon = group;
                    mOblivionRenderedStrike = id;
                    try
                    {
                        if (nativePlayback && !firstPlayback && !nativeActivation)
                        {
                            service->advanceAnimationClock(actor, 0);
                            ESM4::MeleeSequenceTiming timing;
                            timing.mEasing = nativeEase > 0;
                            timing.mEaseEnd = nativeEase;
                            service->setMeleeSequenceTiming(id, actor, timing);
                            service->updateMeleeAnimation(id, actor, nativePlayback->mTimelineBegin);
                        }
                        if (!service->bindMeleePlayback(id, actor))
                        {
                            service->cancelMeleeStrike(id, actor);
                            mOblivionRenderedStrike = 0;
                            mController.mCurrentWeapon.clear();
                            return false;
                        }
                        if (firstPlayback)
                        {
                            service->advanceAnimationClock(actor, 0);
                            if (!oldGroup.empty() && oldGroup != group)
                                mController.mAnimation->disable(oldGroup, MWRender::Animation::PlaybackScope::ThisView);
                            mController.mAnimation->play(group, Priority_Weapon, MWRender::BlendMask_All,
                                false, 0.f, "start", "stop", 0, 0, false, MWRender::Animation::PlaybackScope::ThisView);
                            bindOblivionMeleeReaction();
                        }
                        else
                            mController.playBlendedAnimation(group, Priority_Weapon, MWRender::BlendMask_All,
                                false, speed, "start", "stop", 0, 0);
                    }
                    catch (...)
                    {
                        service->cancelMeleeStrike(id, actor);
                        mOblivionRenderedStrike = 0;
                        mController.mCurrentWeapon.clear();
                        mController.mAnimation->disable(group);
                        throw;
                    }
                    powerSpeechStarted = powerSpeechSelected;
                    if (*selected == ESM4::MeleeStrikeKind::Left || *selected == ESM4::MeleeStrikeKind::Right)
                        input.mPreferLeft = *selected != ESM4::MeleeStrikeKind::Left;
                }
            }
        }
        life = service->findActorLife(actor);
        if (life && life->mPhase == ESM4::ActorLifePhase::Alive)
        {
            service->setMeleeInput(actor, input);
            if (const auto* current = service->findMeleeState(actor); current && current->mStrike)
                mController.mUpperBodyState = UpperBodyState::AttackEnd;
        }
        // Publish input before response results can change gameplay state.
        // Replaced references suppress the successful-start continuation.
        if (powerSpeechStarted && !powerSpeakerIdentity.expired())
            MWWorld::Game::dispatchPlayerPowerAttackSpeech(*world, powerSpeaker);
        return false;
    }

}

std::unique_ptr<MWMechanics::CharacterPlayback> Oblivion::makePlayback(MWMechanics::CharacterController& controller)
{
    return std::make_unique<MWMechanics::CharacterController::SessionPlayback>(controller);
}

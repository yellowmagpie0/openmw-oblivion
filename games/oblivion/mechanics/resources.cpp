#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/loadgmst.hpp>
#include <games/oblivion/rules/fall.hpp>
#include <games/oblivion/rules/vampirism.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwmechanics/movement.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include "oblivioncombat.hpp"
#include "grab.hpp"
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivionspelloverrides.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadwatr.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <games/oblivion/rules/water.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace MWWorld
{
    namespace
    {
        ESM4::FallSettings fallSettings(const ESMStore& store)
        {
            ESM4::FallSettings settings;
            const auto read = [&](std::string_view id, float& value) {
                if (const auto key = store.findEsm4FormKey(id))
                    if (const auto* record = store.search<ESM4::GameSetting>(*key))
                        if (const auto* number = std::get_if<float>(&record->mData))
                            value = *number;
            };
            read("fJumpFallVelocityMin", settings.mVelocityMin);
            read("fJumpFallTimeMin", settings.mTimeMin);
            read("fJumpFallTimeBase", settings.mTimeBase);
            read("fJumpFallTimeMult", settings.mTimeMult);
            read("fJumpFallSkillBase", settings.mSkillBase);
            read("fJumpFallSkillMult", settings.mSkillMult);
            return settings;
        }

        void updateLanding(World& world, const Ptr& actor, bool player)
        {
            const auto& cls = actor.getClass();
            auto& stats = cls.getCreatureStats(actor);
            if (stats.getFallHeight() <= 0.f || stats.isDead() || !world.isOnGround(actor))
                return;

            // Physics retains the last descent for one grounded frame. Consume it
            // independently of whether the skeleton has a jump/land sequence.
            const float height = stats.land(player);
            if (world.isSwimming(actor) || world.isFlying(actor) || (player && world.getGodModeState()))
                return;
            const float damage = ESM4::fallDamage(height, cls.getSkill(actor, ESM::Skill::Acrobatics),
                fallSettings(world.getStore()));
            if (damage <= 0.f)
                return;

            auto* combat = MWMechanics::combatService(world);
            const bool essential = cls.isEssential(actor);
            const auto recovery = essential
                ? resolveOblivionEssentialRecoverySettings(world.getStore()) : ESM4::EssentialRecoverySettings{};
            auto adoption = combat->guardLifeAdoption(actor, player ? &world.getPlayer() : nullptr);
            World::Game::adoptActorLife(world, actor);
            const bool changed = player
                ? combat->changePlayerHealth(world.getPlayer(), -damage, {}, essential, recovery,
                    resolveOblivionPlayerDynamicBaseSettings(world.getStore()), world.getGodModeState())
                : combat->changeNonPlayerHealth(actor, -damage, {}, essential, recovery);
            adoption.commit();
            if (changed && player)
                MWBase::Environment::get().getWindowManager()->activateHitOverlay(false);
        }
    }

    bool World::Game::updateBreath(World& gameWorld, const Ptr& actor, float duration)
    {
        if (!MWMechanics::combatService(gameWorld))
            return false;
        // Native high-process breath runs only for physically resident actors.
        if (!actor.isInCell() || !gameWorld.mPhysics->getActor(actor))
            return true;
        const auto* cell = actor.getCell();
        std::uint16_t waterDamage = 0;
        if (gameWorld.isUnderwater(cell, actor.getRefData().getPosition().asVec3()))
        {
            const auto* water = gameWorld.getStore().get<ESM4::Water>().search(cell->getCell()->getWaterType());
            if (water && (water->mWaterFlags & ESM4::Water::Flag_CausesDamage))
                waterDamage = water->mData.mDamage;
        }
        const float height = 2.f * gameWorld.mPhysics->getRenderingHalfExtents(actor).z();
        const bool deep = cell->getCell()->hasWater()
            && ESM4::actorWaterProbe(actor.getRefData().getPosition().pos[2], height, Oblivion::BreathHeightRatio,
                cell->getWaterLevel());
        // The shared character controller uses this same swimming predicate.
        const bool needsAir = ESM4::actorNeedsAir(actor.getClass().isPureWaterCreature(actor), deep, gameWorld.isSwimming(actor));
        const bool player = actor == gameWorld.getPlayerPtr();
        const bool essential = actor.getClass().isEssential(actor);
        const auto recovery = essential
            ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore) : ESM4::EssentialRecoverySettings{};
        const auto settings = resolveOblivionSwimBreathSettings(gameWorld.mStore);
        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(actor, player ? gameWorld.mPlayer.get() : nullptr);
        MWWorld::Game::adoptActorLife(gameWorld, actor);
        const auto update = player
            ? MWMechanics::combatService(gameWorld)->updatePlayerBreath(*gameWorld.mPlayer, duration, needsAir, essential, settings,
                recovery, resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore), gameWorld.getGodModeState(), waterDamage)
            : MWMechanics::combatService(gameWorld)->updateNonPlayerBreath(
                actor, duration, needsAir, essential, settings, recovery, waterDamage);
        adoption.commit(); // Audio/UI notifications run after the native transaction.
        if (update && update->mDamage > 0.f)
        {
            if (update->mDrowning)
            {
                const auto sound = MWBase::Environment::get().getSoundManager();
                if (const auto key = gameWorld.mStore.findEsm4FormKey("NPCHumanDrowning"))
                    if (const auto* record = gameWorld.mStore.search<ESM4::Sound>(*key))
                        if (!sound->getSoundPlaying(actor, record->mId))
                            sound->playSound3D(actor, record->mId, 1.f, 1.f);
            }
            if (player)
                MWBase::Environment::get().getWindowManager()->activateHitOverlay(false);
        }
        return true;
    }

    std::optional<std::pair<float, float>> World::Game::getBreath(const World& gameWorld, const Ptr& actor)
    {
        if (!MWMechanics::combatService(gameWorld))
            return std::nullopt;
        const bool player = actor == gameWorld.mPlayer->getPlayer();
        // Level-up and class changes can raise the maximum while simulation
        // is paused. The last breath sample then looks partially depleted
        // until the next physical update, even on dry land.
        if (player && (!actor.isInCell() || !actor.getCell()->getCell()->hasWater() || !gameWorld.isSwimming(actor)))
            return std::nullopt;
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto remaining = MWMechanics::combatService(gameWorld)->findActorBreath(key);
        if (!remaining)
            return std::nullopt;
        const auto endurance = player
            ? MWMechanics::combatService(gameWorld)->getPlayerIntegerValue(ESM4::AV::Endurance)
            : MWMechanics::combatService(gameWorld)->getNonPlayerIntegerValue(actor, ESM4::AV::Endurance);
        return std::pair{*remaining,
            ESM4::swimBreathMaximum(endurance, resolveOblivionSwimBreathSettings(gameWorld.mStore))};
    }

    void World::Game::advanceActorClock(World& gameWorld, float duration)
    {
        if (MWMechanics::combatService(gameWorld))
            MWMechanics::combatService(gameWorld)->advanceFrameClock(duration);
    }

    bool World::Game::updateFrameResources(World& gameWorld, const Ptr& actor, float duration, bool running)
    {
        if (!MWMechanics::combatService(gameWorld))
            return false;
        const auto settings = resolveOblivionFrameSettings(gameWorld.mStore);
        const bool player = actor == gameWorld.getPlayerPtr();
        if (duration > 0)
            updateLanding(gameWorld, actor, player);
        if (player && duration > 0)
            Oblivion::updateGrab(gameWorld, duration);
        const auto key = player ? ESM::FormKey::dynamic("player", 1)
                                : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        std::optional<std::vector<ESM4::FriendHitEntry>> friendHits;
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
        if (!player && life && life->mPhase == ESM4::ActorLifePhase::Alive
            && gameWorld.runtimeStorage()->mSnapshots.mActive && gameWorld.runtimeStorage()->mSnapshots.mActive->mCombatControllers.contains(key))
        {
            const auto found = gameWorld.runtimeStorage()->mSnapshots.mActive->mFriendHitCounters.find(key);
            if (found != gameWorld.runtimeStorage()->mSnapshots.mActive->mFriendHitCounters.end() && !found->second.empty())
            {
                ESM4::FriendHitCounters counters(true, found->second);
                // Hit timing uses the global clock shared by all actors.
                counters.advance(duration, resolveOblivionFriendHitTimer(gameWorld.mStore));
                friendHits.emplace(counters.entries().begin(), counters.entries().end());
            }
        }
        // Creatures start with Fatigue expenditure disabled.
        const bool canSpend = MWMechanics::OblivionCombatService::canSpendFatigue(actor)
            && (!player || !gameWorld.getGodModeState());
        const MWMechanics::OblivionActorMovement movement{
            ESM4::combatBaseValue(actor.getClass().getEncumbrance(actor)), running, canSpend};
        const bool processEffects = actor.isInCell() && actor.getRefData().getBaseNode()
            && gameWorld.mWorldScene && gameWorld.mWorldScene->isCellActive(*actor.getCell());
        const auto prepareParalysis = [&] {
            // Stop the voice channel without interrupting body animation.
            MWBase::Environment::get().getSoundManager()->stopSay(actor);
        };
        if (player)
            MWMechanics::combatService(gameWorld)->updatePlayerFrameResourcesFromClock(
                *gameWorld.mPlayer, movement, MWMechanics::combatService(gameWorld)->findSpellCast(key) != nullptr, settings, prepareParalysis, processEffects,
                    resolveOblivionEssentialRecoverySettings(gameWorld.mStore), gameWorld.getGodModeState());
        else
            MWMechanics::combatService(gameWorld)->updateNonPlayerFrameResourcesFromClock(
                actor, movement, MWMechanics::combatService(gameWorld)->findSpellCast(key) != nullptr, settings, prepareParalysis, processEffects,
                    resolveOblivionEssentialRecoverySettings(gameWorld.mStore), gameWorld.getGodModeState());
        if (friendHits)
            gameWorld.runtimeStorage()->mSnapshots.mActive->mFriendHitCounters.at(key).swap(*friendHits);
        // Dead and disabled targets release combat intent so a living actor
        // can resume its package. Essential knockout keeps the target eligible.
        const auto* currentLife = MWMechanics::combatService(gameWorld)->findActorLife(key);
        if (!player && currentLife && currentLife->mPhase == ESM4::ActorLifePhase::Alive
            && gameWorld.runtimeStorage()->mSnapshots.mActive)
        {
            const auto controller = gameWorld.runtimeStorage()->mSnapshots.mActive->mCombatControllers.find(key);
            if (controller != gameWorld.runtimeStorage()->mSnapshots.mActive->mCombatControllers.end() && !controller->second.empty())
            {
                auto remaining = controller->second;
                std::erase_if(remaining, [&](const auto& target) {
                    const auto* targetLife = MWMechanics::combatService(gameWorld)->findActorLife(target.mTarget);
                    return (targetLife && targetLife->mPhase == ESM4::ActorLifePhase::Dead)
                        || MWWorld::Game::getReferenceEnabled(gameWorld, target.mTarget) == false;
                });
                if (remaining.size() != controller->second.size())
                {
                    const bool retarget = remaining.empty()
                        || remaining.front().mTarget != controller->second.front().mTarget;
                    if (remaining.empty())
                        MWWorld::Game::executeStopCombat(gameWorld, actor);
                    else
                    {
                        if (retarget)
                        {
                            MWMechanics::combatService(gameWorld)->cancelActorActions(key);
                            MWMechanics::combatService(gameWorld)->clearMeleeAiIntent(key);
                        }
                        controller->second.swap(remaining);
                    }
                    if (retarget)
                    {
                        actor.getClass().getCreatureStats(actor).setAttackingOrSpell(false);
                        auto& combatMovement = actor.getClass().getMovementSettings(actor);
                        std::fill(std::begin(combatMovement.mPosition), std::end(combatMovement.mPosition), 0.f);
                        std::fill(std::begin(combatMovement.mRotation), std::end(combatMovement.mRotation), 0.f);
                        if (gameWorld.mRuntime->mStorage->mActorPackages) MWMechanics::packageService(gameWorld)->clearCombatRoute(actor);
                    }
                    Log(Debug::Info) << "M15 terminal combat targets retired: actor=" << key.serialize()
                                     << " remaining=" << (MWWorld::Game::getCombatTarget(gameWorld, key).has_value()
                                             ? gameWorld.runtimeStorage()->mSnapshots.mActive->mCombatControllers.at(key).size() : 0);
                }
            }
        }
        if (processEffects)
        {
            updateOblivionWornFireDamage(gameWorld, actor, key, player, duration);
            if (!player && duration > 0.f)
            {
                const auto* activeLife = MWMechanics::combatService(gameWorld)->findActorLife(key);
                const bool alive = activeLife && activeLife->mPhase == ESM4::ActorLifePhase::Alive;
                if (gameWorld.mRuntime->mStorage->mScriptRuntime)
                    MWWorld::scriptHost(gameWorld)->updateCreatureWaterHealing(actor, alive);
                const auto* state = MWMechanics::combatService(gameWorld)->findActorValues(key);
                const auto damage = static_cast<std::size_t>(ESM4::ActorValueModifier::Damage);
                if (state && alive)
                {
                    const auto* reference = MWWorld::Game::findSavedReference(gameWorld, key);
                    const double deficit = -state->mValues[ESM4::AV::Health].mModifiers[damage].value_or(0.f);
                    double restore = 0;
                    double harm = 0;
                    if (reference)
                    {
                        for (auto it = reference->mCustomState.lower_bound(OblivionHealthAbilityPrefix);
                            it != reference->mCustomState.end() && it->first.starts_with(OblivionHealthAbilityPrefix); ++it)
                            restore += std::get<double>(it->second);
                        for (auto it = reference->mCustomState.lower_bound(OblivionMagicWeaknessAbilityPrefix);
                            it != reference->mCustomState.end()
                                && it->first.starts_with(OblivionMagicWeaknessAbilityPrefix); ++it)
                            harm += std::get<double>(it->second);
                    }
                    if (harm == 0 && deficit <= 0)
                        return true;
                    const auto& spells = gameWorld.mStore.get<ESM4::Spell>();
                    for (const auto id : oblivionActorBaseSpells(gameWorld.mStore, state->mBase))
                    {
                        const auto* spell = spells.search(id);
                        if (!spell)
                            continue;
                        if (reference && (reference->mCustomState.contains(oblivionRemovedSpellKey(spell->mFormKey))
                                || reference->mCustomState.contains(
                                    std::string(OblivionHealthAbilityPrefix) + spell->mFormKey.serialize())))
                            continue;
                        if (const auto health = resolveOblivionHealthAbility(*spell))
                        {
                            if (health->mFortify == 0.f)
                                restore += health->mRestorePerSecond;
                        }
                        else if (actor.getType() == ESM::REC_CREA4 && state->mPassiveAbilities
                            && std::ranges::any_of(*state->mPassiveAbilities,
                                [&](const auto& ability) { return ability.mSpell == spell->mFormKey; }))
                            restore += oblivionInnateHealthRestoreRate(*spell);
                    }
                    const double change = (restore - harm) * duration;
                    if (change > 0 && deficit > 0)
                        MWMechanics::combatService(gameWorld)->changeNonPlayerHealth(actor,
                            static_cast<float>(std::min(change, deficit)), {}, false, {});
                    else if (change < 0)
                    {
                        const bool essential = actor.getClass().isEssential(actor);
                        const auto recovery = essential ? resolveOblivionEssentialRecoverySettings(gameWorld.mStore)
                                                        : ESM4::EssentialRecoverySettings{};
                        MWMechanics::combatService(gameWorld)->changeNonPlayerHealth(actor, static_cast<float>(change), {}, essential, recovery);
                    }
                }
            }
            if (player && !gameWorld.getGodModeState() && !actor.getClass().getCreatureStats(actor).isDead()
                && duration > 0 && gameWorld.mRuntime->mStorage->mScriptRuntime)
            {
                auto* combat = MWMechanics::combatService(gameWorld);
                const auto* cell = actor.getCell()->getCell();
                if (gameWorld.mWeatherManager && (cell->isExterior() || cell->isQuasiExterior())
                    && combat->getPlayerIntegerValue(ESM4::AV::Vampirism) > 0)
                {
                    const auto* values = combat->findActorValues(key);
                    float damage = 0.f;
                    if (values && values->mPassiveAbilities)
                        for (const auto& ability : *values->mPassiveAbilities)
                            if (const auto* spell = gameWorld.mStore.search<ESM4::Spell>(ability.mSpell))
                                damage += Oblivion::sunlightDamage(
                                    *spell, duration, gameWorld.getSunPercentage(), gameWorld.getSunVisibility());
                    if (damage > 0.f)
                    {
                        combat->changePlayerHealth(
                            *gameWorld.mPlayer, -damage, {}, false, {}, settings.mFatigue.mPlayerBase);
                        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
                            windows->activateHitOverlay(false);
                        if (actor.getClass().getCreatureStats(actor).isDead())
                            return true;
                    }
                }
                for (const auto& spellKey : MWWorld::scriptHost(gameWorld)->playerScriptedAbilities())
                {
                    const auto* spell = gameWorld.mStore.search<ESM4::Spell>(spellKey);
                    if (!spell || !isOblivionFatigueDamageAbility(*spell))
                        continue;
                    const float damage = spell->mEffects.front().mMagnitude * duration;
                    MWMechanics::combatService(gameWorld)->changePlayerValue(*gameWorld.mPlayer, ESM4::AV::Fatigue,
                        ESM4::ActorValueModifier::Damage, -damage, settings.mFatigue.mPlayerBase);
                }
            }
        }
        return true;
    }
}

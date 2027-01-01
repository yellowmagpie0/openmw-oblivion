#include <components/misc/constants.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <games/oblivion/world/enchanting.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <components/esm3/loadench.hpp>
#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/rules/magicsource.hpp>
#include "projectilequery.hpp"
#include "magichit.hpp"
#include <games/oblivion/input/gamepad.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <components/esm4/gamehours.hpp>
#include <games/oblivion/rules/inventorylimits.hpp>
#include <games/oblivion/rules/sociallimits.hpp>
#include <components/esm4/randomdraw.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <games/oblivion/rules/magicprojectilesettings.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/resource/keyframemanager.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../scene/projectiles.hpp"
#include "../world/runtimestorage.hpp"
#include <games/oblivion/mechanics/combatprojection.hpp>
#include <games/oblivion/mechanics/spellrules.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loaddoor.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <components/esm4/loadstat.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>

#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadfact.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwworld/projectilemanager.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include "../scripts/oblivionscriptmanager.hpp"
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include "oblivioncombat.hpp"
#include "oblivionai.hpp"
#include "oblivionbounditems.hpp"
#include "oblivionmelee.hpp"
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/collisiontype.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <components/settings/values.hpp>

#include <games/oblivion/rules/combatmagicprofile.hpp>
#include <components/esm4/ability.hpp>
#include <components/esm4/common.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadacti.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <bit>
#include <set>
#include <cmath>
#include <sstream>
#include <limits>
#include <algorithm>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadbook.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>

namespace MWWorld
{
    using namespace SpellRules;

    namespace
    {
        constexpr float projectileHeightInHalfExtents = 1.5f;
        ESM4::MagicProjectileState makeSpellProjectile(const ESMStore& store, const Ptr& source,
            const ESM::FormKey& caster, const ESM::FormKey& spell, const OblivionTargetDamage& damage,
            float power, const osg::Vec3f& position, const osg::Vec3f& direction);
    }

    static ESM4::RuntimeReferenceState& fireEffectOwner(World& world, ESM4::RuntimeState& state,
        const ESM::FormKey& source)
    {
        auto& references = state.mReferences;
        const auto owner = std::ranges::find(references, source, &ESM4::RuntimeReferenceState::mKey);
        if (owner != references.end()) return *owner;
        // Import only this newly encountered source, preserving other script-owned state.
        auto live = MWWorld::Game::captureRuntimeState(world);
        const auto found = std::ranges::find(live.mReferences, source, &ESM4::RuntimeReferenceState::mKey);
        if (found == live.mReferences.end()) throw std::runtime_error("fire effect owner not captured");
        references.push_back(std::move(*found));
        std::ranges::sort(references, std::less<>{}, &ESM4::RuntimeReferenceState::mKey);
        return *std::ranges::lower_bound(references, source, std::less<>{}, &ESM4::RuntimeReferenceState::mKey);
    }

    bool World::Game::castEnvironmentalFire(World& gameWorld, const Ptr& source, const ESM::FormKey& spell,
        const ESM::FormKey& target)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || source.isEmpty() || source.mRef->isDeleted() || !MWMechanics::combatService(gameWorld))
            return false;
        const auto key = source.getCellRef().getFormKey();
        const bool execution = isSpellMarker(gameWorld.mStore, key);
        if (source.getType() != ESM::REC_ACTI4 && !execution)
            return false;
        const auto targetKey = ESM4::runtimeReferenceKey(target);
        if (execution && !MWMechanics::combatService(gameWorld)->findActorValues(targetKey))
            return false;
        const bool targetsPlayer = targetKey == ESM::FormKey::dynamic("player", 1);
        const bool targetsActor = targetsPlayer || execution;
        const auto recipient = targetsPlayer ? gameWorld.getPlayerPtr()
            : MWMechanics::packageService(gameWorld) ? MWMechanics::packageService(gameWorld)->resolveReference(targetKey) : Ptr();
        if (recipient.isEmpty() || (!targetsPlayer
                && (recipient.getType() != (execution ? ESM::REC_NPC_4 : ESM::REC_ACTI4) || recipient.mRef->isDeleted()
                    || !recipient.isInCell() || !source.isInCell() || source.getCell() != recipient.getCell())))
            return false;

        const auto* definition = gameWorld.mStore.get<ESM4::Spell>().search(spell);
        const auto effect = definition && targetsPlayer
            ? resolveOblivionEnvironmentalFire(gameWorld.mStore, *definition) : std::nullopt;
        if (!key.isContent()) return false;
        if (!effect)
        {
            const auto damage = definition ? environmentalProjectile(gameWorld.mStore, *definition) : std::nullopt;
            if (!damage || !gameWorld.mPhysics || !source.isInCell())
                return false;
            if (targetsActor && recipient.getClass().getCreatureStats(recipient).isDead()) return true;
            const auto origin = source.getRefData().getPosition().asVec3();
            auto direction = recipient.getRefData().getPosition().asVec3() - origin;
            if (targetsActor)
                direction.z() += gameWorld.mPhysics->getRenderingHalfExtents(recipient).z();
            const float targetDistance = direction.normalize();
            if (targetDistance == 0) return false;
            auto projectile = makeSpellProjectile(gameWorld.mStore, source, key, spell, *damage, 1.f, origin, direction);
            if (execution) projectile.mTarget = targetKey;
            if (!targetsActor)
                projectile.mMaximumDistance = std::min(projectile.mMaximumDistance, targetDistance);
            gameWorld.ensureActiveSnapshot();
            const auto serial = activeSnapshot(gameWorld)->mNextMagicProjectile;
            if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("native magic projectile serial exhausted");
            if (!activeSnapshot(gameWorld)->mNativeMagicProjectiles.emplace(serial, std::move(projectile)).second)
                throw std::logic_error("native magic projectile serial reused");
            activeSnapshot(gameWorld)->mNextMagicProjectile = serial + 1;
            Log(Debug::Info) << "TES4 environmental projectile: source=" << key.serialize() << " id=" << serial
                << " spell=" << spell.serialize() << " target=" << targetKey.serialize();
            return true;
        }
        if (recipient.getClass().getCreatureStats(recipient).isDead()) return true;
        gameWorld.ensureActiveSnapshot();
        writeOblivionEnvironmentalFire(fireEffectOwner(gameWorld, *activeSnapshot(gameWorld), key), effect);
        if (gameWorld.mRuntime->mStorage->mReferenceEffects) gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
        Log(Debug::Info) << "TES4 environmental fire cast: source=" << key.serialize()
            << " spell=" << spell.serialize() << " magnitude=" << effect->mMagnitude << " duration=" << effect->mDuration;
        return true;
    }

    std::optional<float> resolveOblivionWornFireDamage(const ESMStore& store, const ESM4::Enchantment& enchantment)
    {
        if ((enchantment.mFlags & ESM4::Rec_Deleted) || !enchantment.mData
            || static_cast<MWWorld::OblivionEnchantmentType>(enchantment.mData->mType) != MWWorld::OblivionEnchantmentType::Apparel || enchantment.mEffects.size() != 1)
            return std::nullopt;
        if (const auto* winner = store.getFormKeyIndex().winner(enchantment.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ENCH))
            return std::nullopt;
        const auto& effect = enchantment.mEffects.front();
        if (effect.mId != ESM::fourCC("FIDG") || effect.mActorValue != ESM4::AV::Health || effect.mRange
            || effect.mArea || effect.mDuration || !effect.mMagnitude || effect.mScriptEffect)
            return std::nullopt;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mAssociatedData != ESM4::AV::Health
            || definition->mData->mResistanceActorValue != ESM4::AV::ResistFire)
            return std::nullopt;
        return static_cast<float>(effect.mMagnitude);
    }

    void updateOblivionWornFireDamage(World& world, const Ptr& actor, const ESM::FormKey& key, bool player, float duration)
    {
        auto& combat = *MWMechanics::combatService(world);
        const auto* life = combat.findActorLife(key);
        if (duration <= 0 || !life || life->mPhase != ESM4::ActorLifePhase::Alive
            || (!player && actor.getType() != ESM::REC_NPC_4) || (player && world.getGodModeState()))
            return;

        const auto& store = world.getStore();
        const auto& inventory = actor.getClass().getInventoryStore(actor);
        float damageRate = 0;
        for (int slot = 0; slot < InventoryStore::Slots; ++slot)
        {
            const auto worn = inventory.getSlot(slot);
            if (worn == inventory.end())
                continue;
            const auto id = OblivionProfileServices::nativeItemId(store, worn->getCellRef().getRefId());
            ESM::FormId enchantmentId;
            if (const auto* clothing = store.get<ESM4::Clothing>().search(id))
                enchantmentId = clothing->mEnchantment;
            else if (const auto* armor = store.get<ESM4::Armor>().search(id))
                enchantmentId = armor->mEnchantment;
            if (enchantmentId.isZeroOrUnset())
                continue;
            if (const auto* enchantment = store.get<ESM4::Enchantment>().search(ESM::RefId(enchantmentId)))
                damageRate += resolveOblivionWornFireDamage(store, *enchantment).value_or(0.f);
        }
        if (damageRate == 0)
            return;

        const auto currentValue = [&](std::uint8_t index) {
            return player ? combat.getPlayerValue(index) : combat.getNonPlayerValue(actor, index);
        };
        const float damage = damageRate * duration * ESM4::resistanceMultiplier(currentValue(ESM4::AV::ResistFire))
            * ESM4::resistanceMultiplier(currentValue(ESM4::AV::ResistMagic));
        if (!std::isfinite(damage))
            throw std::invalid_argument("nonfinite worn fire damage");
        if (damage <= 0)
            return;
        const bool essential = actor.getClass().isEssential(actor);
        const auto recovery = essential ? resolveOblivionEssentialRecoverySettings(store) : ESM4::EssentialRecoverySettings{};
        if (player)
            combat.changePlayerHealth(world.getPlayer(), -damage, key, essential, recovery,
                resolveOblivionPlayerDynamicBaseSettings(store), false);
        else
            combat.changeNonPlayerHealth(actor, -damage, key, essential, recovery);
        Log(Debug::Verbose) << "TES4 worn fire tick: actor=" << key.serialize() << " damage=" << damage;
    }

    void World::Game::updateEnvironmentalFire(World& gameWorld, float duration)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot(gameWorld) || !MWMechanics::combatService(gameWorld)) return;
        if (!std::isfinite(duration) || duration < 0) throw std::invalid_argument("invalid environmental fire frame");
        if (duration == 0) return;
        if (!gameWorld.mRuntime->mStorage->mReferenceEffects)
            gameWorld.mRuntime->mStorage->mReferenceEffects = std::make_unique<OblivionReferenceEffectIndex>();
        const auto sources = gameWorld.mRuntime->mStorage->mReferenceEffects->fire(*activeSnapshot(gameWorld));
        if (sources.empty()) return;
        const auto player = gameWorld.getPlayerPtr();
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        const auto recovery = resolveOblivionEssentialRecoverySettings(gameWorld.mStore);
        const auto playerBase = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
        for (const auto& source : sources)
        {
            const auto findOwner = [&]() {
                return MWWorld::Game::findSavedReference(gameWorld, source);
            };
            const auto owner = findOwner();
            const auto current = owner ? readOblivionEnvironmentalFire(*owner) : std::nullopt;
            if (!current)
            {
                gameWorld.mRuntime->mStorage->mReferenceEffects->forgetFire(source);
                continue;
            }
            auto effect = *current;
            if (!effect.mTargets.empty())
            {
                // Weak Fireball is stored on its recipient. Wizard's Fury and traps
                // store their recipient timers on the caster.
                const auto* spell = gameWorld.mStore.search<ESM4::Spell>(effect.mSpell);
                const auto& caster = spell && weakFireballEffect(*spell) ? playerKey : source;
                for (const auto& [key, exposure] : current->mTargets)
                {
                    const bool isPlayer = key == playerKey;
                    const Ptr actor = isPlayer ? player : MWMechanics::packageService(gameWorld)->resolveReference(key);
                    if (actor.isEmpty() || !actor.isInCell() || !gameWorld.mWorldScene->getActiveCells().contains(actor.getCell())) continue;
                    const float elapsed = std::min(effect.mDuration, exposure.mElapsed + duration);
                    const bool alive = !actor.getClass().getCreatureStats(actor).isDead();
                    if (!alive || elapsed == effect.mDuration) effect.mTargets.erase(key);
                    else effect.mTargets.at(key).mElapsed = elapsed;

                    // Prepare this actor's timer before committing its Health. A retry
                    // must not apply a completed recipient's slice again.
                    auto next = *findOwner();
                    const bool finished = effect.mTargets.empty();
                    writeOblivionEnvironmentalFire(next, finished ? std::nullopt : std::optional(effect));
                    if (alive)
                    {
                        const float damage = effect.mMagnitude * (elapsed - exposure.mElapsed) * exposure.mScale;
                        const bool essential = actor.getClass().isEssential(actor);
                        if (isPlayer)
                            MWMechanics::combatService(gameWorld)->changePlayerHealth(*gameWorld.mPlayer, -damage, caster, essential,
                                recovery, playerBase, gameWorld.getGodModeState());
                        else
                            MWMechanics::combatService(gameWorld)->changeNonPlayerHealth(actor, -damage, caster, essential, recovery);
                    }
                    findOwner()->mCustomState.swap(next.mCustomState);
                    if (finished) gameWorld.mRuntime->mStorage->mReferenceEffects->forgetFire(source);
                }
                continue;
            }
            auto next = *owner;
            const float elapsed = static_cast<float>(std::min(double(effect.mDuration), double(effect.mElapsed) + duration));
            const float time = elapsed - effect.mElapsed;
            effect.mElapsed = elapsed;
            const bool dead = player.getClass().getCreatureStats(player).isDead();
            std::optional<OblivionEnvironmentalFire> pending = effect;
            if (dead || elapsed >= effect.mDuration) pending.reset();
            writeOblivionEnvironmentalFire(next, pending);
            float damage = 0;
            if (!dead)
            {
                damage = effect.mMagnitude * time
                    * ESM4::resistanceMultiplier(
                        MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::ResistFire))
                    * ESM4::resistanceMultiplier(
                        MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::ResistMagic));
                if (!std::isfinite(damage)) throw std::invalid_argument("nonfinite environmental fire damage");
                MWMechanics::combatService(gameWorld)->changePlayerHealth(*gameWorld.mPlayer, -damage, {}, player.getClass().isEssential(player),
                    recovery, playerBase, gameWorld.getGodModeState());
                if (player.getClass().getCreatureStats(player).isDead())
                    std::erase_if(next.mCustomState,
                        [](const auto& entry) { return entry.first.starts_with("native.fire."); });
            }
            // All timer allocation/validation precedes the atomic Health/life
            // write. Re-find after it: lifecycle preparation may grow references.
            findOwner()->mCustomState.swap(next.mCustomState);
            if (!pending || player.getClass().getCreatureStats(player).isDead())
                gameWorld.mRuntime->mStorage->mReferenceEffects->forgetFire(source);
            Log(Debug::Verbose) << "TES4 environmental fire tick: source=" << source.serialize()
                << " damage=" << (gameWorld.getGodModeState() ? 0.f : damage) << " elapsed=" << elapsed
                << " health=" << MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::Health);
        }
    }

    void World::Game::validateEnvironmentalFire(const World& gameWorld, const ESM4::RuntimeState& state)
    {
        for (const auto& reference : state.mReferences)
        {
            const auto effect = readOblivionEnvironmentalFire(reference);
            if (!effect) continue;
            const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(effect->mSpell);
            if (spell && (weakFireballEffect(*spell) || resolveTravenImmolation(gameWorld.mStore, *spell)))
            {
                const ESM4::SpellEffect* authored = nullptr;
                if (weakFireballEffect(*spell) && resolveOblivionTargetSpellDamage(gameWorld.mStore, *spell))
                    authored = weakFireballEffect(*spell);
                else if (resolveTravenImmolation(gameWorld.mStore, *spell))
                    authored = &spell->mEffects.front();
                if (!authored
                    || effect->mMagnitude != authored->mMagnitude || effect->mDuration != authored->mDuration
                    || effect->mTargets.size() != 1 || !effect->mTargets.contains(reference.mKey)
                    || std::ranges::none_of(state.mNativeActorValues, [&](const auto& actor) {
                        return actor.mActor == reference.mKey && actor.mBase == reference.mBase
                            && actor.mOwner == ESM4::ActorValueOwner::NonPlayer;
                    }))
                    throw std::invalid_argument("saved NPC fire effect no longer resolves");
                continue;
            }
            if (const auto fury = spell ? resolveWizardsFury(gameWorld.mStore, *spell) : std::nullopt)
            {
                const auto player = ESM::FormKey::dynamic("player", 1);
                if (reference.mKey != player || effect->mTargets.empty()
                    || effect->mMagnitude != fury->mFire.mMagnitude || effect->mDuration != fury->mFire.mDuration
                    || std::ranges::any_of(effect->mTargets, [&](const auto& recipient) {
                        return std::ranges::none_of(state.mNativeActorValues, [&](const auto& actor) {
                            return actor.mActor == recipient.first && actor.mOwner == ESM4::ActorValueOwner::NonPlayer;
                        });
                    }))
                    throw std::invalid_argument("saved Wizard's Fury burn no longer resolves");
                continue;
            }
            const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, reference.mKey);
            std::optional<OblivionEnvironmentalFire> expected;
            if (spell && effect->mTargets.empty())
                expected = resolveOblivionEnvironmentalFire(gameWorld.mStore, *spell);
            else if (spell)
            {
                const auto fire = areaFire(*spell);
                if (fire && environmentalProjectile(gameWorld.mStore, *spell))
                    expected = OblivionEnvironmentalFire{spell->mFormKey, static_cast<float>(fire->mBurn.mMagnitude),
                        static_cast<float>(fire->mBurn.mDuration), 0};
                for (const auto& [key, scale] : effect->mTargets)
                    if (std::ranges::none_of(state.mNativeActorValues, [&](const auto& actor) { return actor.mActor == key; }))
                        throw std::invalid_argument("saved fire recipient has no actor values");
            }
            if (!reference.mKey.isContent() || !base || *base != reference.mBase
                || !gameWorld.mStore.get<ESM4::Activator>().search(*base) || !expected
                || expected->mMagnitude != effect->mMagnitude || expected->mDuration != effect->mDuration)
                throw std::invalid_argument("saved environmental fire content no longer resolves");
        }
    }

    static std::vector<ESM4::RuntimeReferenceState> prepareCharmRecipient(const ESM4::RuntimeState& state,
        const ESM::FormKey& target, const OblivionCharm& effect, const auto& captureState)
    {
        auto references = state.mReferences;
        auto owner = std::ranges::find(references, target, &ESM4::RuntimeReferenceState::mKey);
        if (owner == references.end())
        {
            const auto live = captureState();
            const auto found = std::ranges::find(live.mReferences, target, &ESM4::RuntimeReferenceState::mKey);
            if (found == live.mReferences.end()) throw std::runtime_error("Charm recipient not captured");
            references.push_back(*found);
            owner = std::prev(references.end());
        }
        writeOblivionCharm(*owner, effect);
        std::ranges::sort(references, [](const auto& left, const auto& right) { return left.mKey < right.mKey; });
        return references;
    }

    static void dismissPlayerSummon(World& world, ESM4::RuntimeReferenceState& reference)
    {
        const auto key = reference.mKey;
        reference.mCustomState.erase(reference.mCustomState.find(sSummonSpell));
        reference.mCustomState.erase(reference.mCustomState.find(sSummonRemaining));
        reference.mEnabled = false;
        world.runtimeStorage()->mReferenceEffects->forgetSummon(key);
        if (const auto actor = world.getWorldModel().getDynamicNativePtr(key); !actor.isEmpty())
        {
            Game::executeStopCombat(world, actor);
            world.disable(actor);
        }
        Log(Debug::Info) << "M16 player summon expired: actor=" << key.serialize();
    }

    void SpellRules::breakTimedInvisibility(World& world, const Ptr& actor)
    {
        auto* service = MWMechanics::combatService(world);
        if (!service || actor.isEmpty())
            return;
        const bool player = actor == world.getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1)
                                : ESM4::runtimeReferenceKey(actor.getCellRef().getFormKey());
        const auto* current = service->findActorValues(key);
        if (!current || std::ranges::none_of(current->mTimedMagic, [](const auto& effect) {
                return effect.mCode == ESM::fourCC("INVI") && effect.mOrigin != ESM4::MagicOrigin::Apparel;
            }))
            return;

        auto values = *current;
        ESM4::removeTimedInvisibility(values);
        if (player)
            service->publishPlayerValues(world.getPlayer(), std::move(values),
                resolveOblivionPlayerDynamicBaseSettings(world.getStore()));
        else
            service->publishNonPlayerValues(actor, std::move(values));
        Log(Debug::Verbose) << "TES4 timed invisibility broken: actor=" << key.serialize();
    }

    bool SpellRules::placePlayerSummon(World& world, const ESM::FormKey& source, const PlayerSummon& summon)
    {
        const auto player = world.getPlayerPtr();
        if (!player.isInCell())
            return false;
        auto position = player.getRefData().getPosition();
        constexpr float summonDistance = 96.f;
        position.pos[0] += summonDistance * std::sin(position.rot[2]);
        position.pos[1] += summonDistance * std::cos(position.rot[2]);
        const auto actor = Game::placeActorAt(world, player, *summon.mDefinition.mData->mAssociatedForm, false, position);
        auto* reference = Game::findSavedReference(world, actor);
        if (!reference)
            return false;
        auto& index = world.runtimeStorage()->mReferenceEffects;
        if (!index)
            index = std::make_unique<OblivionReferenceEffectIndex>();
        reference->mCustomState.emplace(sSummonSpell, source.serialize());
        reference->mCustomState.emplace(sSummonRemaining, double(summon.mDuration));
        index->invalidate();
        // Ordinary spells and scrolls share one slot. Keep the previous actor
        // until its replacement has a live reference and a saved timer.
        const auto isPower = [&](const ESM::FormKey& key) {
            const auto* spell = world.getStore().search<ESM4::Spell>(key);
            return spell && spell->mData && spell->mData->mType == ESM4::SpellData::Power;
        };
        if (!isPower(source))
        {
            const auto summons = index->summons(*activeSnapshot(world));
            for (const auto& key : summons)
                if (key != actor)
                    if (auto* previous = Game::findSavedReference(world, key))
                        if (const auto old = readAccessionSummon(*previous); old && !isPower(old->mSpell))
                            dismissPlayerSummon(world, *previous);
        }
        if (const auto summoned = world.getWorldModel().getDynamicNativePtr(actor); !summoned.isEmpty())
            playOblivionSelfCastEffect(world, summoned, summon.mDefinition);
        Log(Debug::Info) << "M16 player summon: source=" << source.serialize()
                         << " actor=" << actor.serialize() << " duration=" << summon.mDuration;
        return true;
    }

    bool World::Game::releaseAccessionSummon(World& gameWorld, const ESM4::Spell& spell)
    {
        const auto* definition = resolveOblivionAccessionSummon(gameWorld.mStore, spell);
        if (!definition || !MWMechanics::combatService(gameWorld))
            return false;
        const auto playerKey = ESM::FormKey::dynamic("player", 1);
        const auto* cast = MWMechanics::combatService(gameWorld)->findSpellCast(playerKey);
        const auto* owner = MWMechanics::combatService(gameWorld)->findActorValues(playerKey);
        const auto player = gameWorld.getPlayerPtr();
        if (!cast || cast->mSpell != spell.mFormKey || cast->mReleased || cast->mCost != 0 || !owner
            || !player.isInCell())
            return false;
        const auto now = gameWorld.getTimeStamp();
        const double hours = ESM4::elapsedGameHours(now.getDay(), now.getHour());
        if (!MWMechanics::combatService(gameWorld)->canUsePlayerPower(spell.mFormKey, hours))
            return false;
        auto candidate = *owner;
        const auto previous = std::ranges::find(candidate.mUsedPowers, spell.mFormKey, &ESM4::PowerUseState::mSpell);
        const ESM4::PowerUseState use{spell.mFormKey, hours};
        if (previous == candidate.mUsedPowers.end())
            candidate.mUsedPowers.push_back(use);
        else
            *previous = use;
        if (!placePlayerSummon(gameWorld, spell.mFormKey, { *definition, spell.mEffects.front().mDuration }))
            return false;
        MWMechanics::combatService(gameWorld)->publishPlayerValues(
            *gameWorld.mPlayer, std::move(candidate), resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        return true;
    }

    void World::Game::updateAccessionSummons(World& gameWorld, float duration)
    {
        if (!activeSnapshot(gameWorld) || !MWMechanics::combatService(gameWorld) || duration <= 0)
            return;
        if (!gameWorld.mRuntime->mStorage->mReferenceEffects)
            gameWorld.mRuntime->mStorage->mReferenceEffects = std::make_unique<OblivionReferenceEffectIndex>();
        const auto summons = gameWorld.mRuntime->mStorage->mReferenceEffects->summons(*activeSnapshot(gameWorld));
        const auto* owner = MWMechanics::combatService(gameWorld)->findActorLife(ESM::FormKey::dynamic("player", 1));
        for (const auto& key : summons)
        {
            auto* reference = MWWorld::Game::findSavedReference(gameWorld, key);
            const auto effect = reference ? readAccessionSummon(*reference) : std::nullopt;
            if (!effect)
            {
                gameWorld.mRuntime->mStorage->mReferenceEffects->forgetSummon(key);
                continue;
            }
            const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
            if (owner && owner->mPhase == ESM4::ActorLifePhase::Alive
                && (!life || life->mPhase != ESM4::ActorLifePhase::Dead) && effect->mRemaining > duration)
            {
                reference->mCustomState.find(sSummonRemaining)->second = effect->mRemaining - duration;
                continue;
            }
            dismissPlayerSummon(gameWorld, *reference);
        }
    }

    static unsigned charmDuration(const ESMStore& store, const ESM::FormKey& source)
    {
        if (const auto* spell = store.search<ESM4::Spell>(source); spell && spell->mEffects.size() == 1)
            return spell->mEffects.front().mDuration;
        if (const auto* book = store.search<ESM4::Book>(source))
            if (const auto* enchantment = resolveSingleScrollEnchantment(store, *book))
                return enchantment->mEffects.front().mDuration;
        return 0;
    }

    namespace
    {
        std::vector<const ESM4::GameSetting*> magicSettings(const ESMStore& store)
        {
            std::vector<const ESM4::GameSetting*> result;
            std::set<ESM::FormId> seen;
            for (const auto& row : store.get<ESM4::GameSetting>())
                if (seen.insert(row.mId).second)
                    if (const auto* winner = store.get<ESM4::GameSetting>().search(row.mId);
                        winner && !(winner->mFlags & ESM4::Rec_Deleted)) result.push_back(winner);
            return result;
        }


    }

    bool World::Game::releaseStaffProjectile(World& gameWorld, const Ptr& actor, const ESM::FormKey& enchantment, float chargeCost)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPhysics
            || actor.isEmpty() || !actor.isInCell() || !actor.getCell()->getCell()->isEsm4()) return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        const auto item = inventory.getSlot(InventoryStore::Slot_CarriedRight);
        if (item == inventory.end()) return false;
        const auto id = OblivionProfileServices::nativeItemId(gameWorld.mStore, item->getCellRef().getRefId());
        const auto* weapon = gameWorld.mStore.get<ESM4::Weapon>().search(id);
        const auto inputs = weapon ? resolveOblivionStaffCastInputs(gameWorld.mStore, *weapon, scriptHost(gameWorld))
                                   : std::nullopt;
        if (!inputs || inputs->mEnchantment != enchantment || !std::isfinite(chargeCost) || chargeCost < 0
            || inputs->mAuthoredChargeCost != chargeCost || !item->getCellRef().supportsNativeItemCondition()) return false;
        const float rawCharge = item->getCellRef().getEnchantmentCharge();
        const float charge = rawCharge == Oblivion::NoItemCharge ? inputs->mMaximumCharge : rawCharge;
        if (!std::isfinite(charge) || charge < chargeCost) return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        if (!player && (inputs->mDamage.mEffectCode == ESM::fourCC("SEFF")
            || inputs->mDamage.mEffectCode == ESM::fourCC("STRP")))
            return false;
        const auto casterKey = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        osg::Vec3f position = actor.getRefData().getPosition().asVec3();
        position.z() += gameWorld.mPhysics->getRenderingHalfExtents(actor).z() * projectileHeightInHalfExtents;
        osg::Vec3f direction;
        if (player)
        {
            const auto& rotation = actor.getRefData().getPosition().rot;
            direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
                * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
        }
        else
        {
            const auto targetKey = MWWorld::Game::getCombatTarget(gameWorld, casterKey);
            if (!targetKey || targetKey->isNull() || !MWMechanics::packageService(gameWorld)) return false;
            const auto target = *targetKey == ESM::FormKey::dynamic("player", 1)
                ? gameWorld.getPlayerPtr() : MWMechanics::packageService(gameWorld)->resolveReference(*targetKey);
            if (target.isEmpty() || !target.isInCell() || !gameWorld.mPhysics->getActor(target)
                || target.getClass().getCreatureStats(target).isDead()) return false;
            auto aim = target.getRefData().getPosition().asVec3();
            aim.z() += gameWorld.mPhysics->getRenderingHalfExtents(target).z() * projectileHeightInHalfExtents;
            direction = aim - position;
        }
        if (direction.normalize() == 0) return false;
        const auto settings = ESM4::magicProjectileSettings(magicSettings(gameWorld.mStore));
        const float speed = settings.mBaseSpeed
            * inputs->mDamage.mProjectileSpeedFactor;
        ESM4::MagicProjectileState projectile;
        projectile.mCaster = casterKey; projectile.mSource = enchantment;
        projectile.mCell = actor.getCell()->getCell()->getEsm4().mFormKey;
        projectile.mEffectCode = inputs->mDamage.mEffectCode; projectile.mMagnitude = inputs->mDamage.mMagnitude;
        for (std::size_t i = 0; i < 3; ++i) { projectile.mPosition[i] = position[i]; projectile.mVelocity[i] = direction[i] * speed; }
        projectile.mMaximumDistance = settings.mMaximumDistance;
        projectile.mModel = inputs->mDamage.mModel;
        projectile.validate();
        gameWorld.ensureActiveSnapshot();
        const auto serial = activeSnapshot(gameWorld)->mNextMagicProjectile;
        if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("native magic projectile serial exhausted");
        auto projectiles = activeSnapshot(gameWorld)->mNativeMagicProjectiles;
        if (!projectiles.emplace(serial, std::move(projectile)).second)
            throw std::logic_error("native magic projectile serial reused");
        auto nextCharge = item->getCellRef();
        nextCharge.setEnchantmentCharge(charge - chargeCost);
        // All allocation/validation precedes this no-throw publication. The
        // controller publishes its released flag immediately after return.
        item->getCellRef().swapNativeEnchantmentCharge(nextCharge);
        activeSnapshot(gameWorld)->mNativeMagicProjectiles.swap(projectiles);
        activeSnapshot(gameWorld)->mNextMagicProjectile = serial + 1;
        return true;
    }

    static std::optional<Ptr> touchSpellContact(const MWBase::World& world, const Ptr& caster)
    {
        const auto* physics = world.getRayCasting();
        if (!physics) return std::nullopt;
        const float reach
            = ESM4::projectileSetting(magicSettings(world.getStore()), "fMagicDefaultTouchDistance", 256.f);
        osg::Vec3f origin = caster.getRefData().getPosition().asVec3();
        constexpr float touchOriginInHalfHeights = 1.7f;
        origin.z() += world.getHalfExtents(caster, true).z() * touchOriginInHalfHeights;
        const auto& rotation = caster.getRefData().getPosition().rot;
        osg::Vec3f direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
            * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
        if (direction.normalize() == 0) return std::nullopt;
        const auto hit = physics->castRay(origin, origin + direction * reach, {caster}, {},
            Oblivion::ProjectileRayMask, MWPhysics::CollisionType_Projectile);
        return hit.mHit ? hit.mHitObject : Ptr{};
    }

    bool releaseOblivionTouchRestoration(World& world, const ESM4::Spell& spell, float cost, float power, Ptr& recipient)
    {
        auto* combat = MWMechanics::combatService(world);
        const auto* restore = resolveOblivionTouchRestoration(spell);
        if (!combat || !restore || combat->getPlayerValue(ESM4::AV::Magicka) < cost
            || (spell.mEffects.front().mScriptEffect && (!scriptHost(world)
                || !scriptHost(world)->supportsStartEffect(spell.mEffects.front().mScriptEffect->mScript))))
            return false;
        const auto player = world.getPlayerPtr();
        const auto contact = touchSpellContact(world, player);
        if (!contact)
            return false;

        const auto& store = world.getStore();
        combat->changePlayerValue(world.getPlayer(), ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, -cost,
            resolveOblivionPlayerDynamicBaseSettings(store));
        if (contact->isEmpty() || !contact->getClass().isActor())
            return true;
        const auto key = contact->getCellRef().getFormKey();
        const auto* life = combat->findActorLife(key);
        const auto* values = combat->findActorValues(key);
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive || !values)
            return true;

        const auto value = static_cast<std::uint8_t>(restore->mActorValue);
        const float before = combat->getNonPlayerValue(*contact, value);
        const auto damageSlot = static_cast<unsigned>(ESM4::ActorValueModifier::Damage);
        const float damage = -values->mValues[value].mModifiers[damageSlot].value_or(0.f);
        const float amount = std::min(std::max(0.f, damage), restore->mMagnitude * power);
        if (amount > 0.f)
            combat->changeNonPlayerValue(*contact, value, ESM4::ActorValueModifier::Damage, amount);
        recipient = *contact;
        Log(Debug::Info) << "TES4 restorative touch: spell=" << spell.mFormKey.serialize()
                         << " target=" << key.serialize() << " actor_value=" << unsigned(value)
                         << " before=" << before << " after=" << combat->getNonPlayerValue(recipient, value);
        if (const auto* definition = ingredientEffectDefinition(store, ESM::fourCC("REHE")))
        {
            const auto model = oblivionMagicEffectModel(*definition);
            if (auto* animation = world.getAnimation(recipient); animation && !model.empty()
                && MWBase::Environment::get().getResourceSystem()->getVFS()->exists(model))
                animation->addEffect(model.value(), "touch-restoration", false, {}, {}, false, false);
        }
        return true;
    }

    bool releaseOblivionTouchMagickaDamageScroll(
        World& world, const ESM::FormKey& scroll, ESM::FormKey& hitTarget, ESM::FormKey& hitEffect)
    {
        auto* combat = MWMechanics::combatService(world);
        const auto caster = ESM::FormKey::dynamic("player", 1);
        const auto* cast = combat ? combat->findSpellCast(caster) : nullptr;
        const auto& store = world.getStore();
        const auto* book = store.get<ESM4::Book>().search(scroll);
        const auto* damage = book ? resolveOblivionTouchMagickaDamageScroll(store, *book) : nullptr;
        if (!cast || cast->mSpell != scroll || cast->mReleased || cast->mCost != 0 || !damage) return false;
        const auto contact = touchSpellContact(world, world.getPlayerPtr());
        if (!contact) return false;
        if (contact->isEmpty()) return true;
        const auto key = contact->getCellRef().getFormKey();
        if (contact->getClass().isActor())
        {
            const auto* life = combat->findActorLife(key);
            if (!life || life->mPhase != ESM4::ActorLifePhase::Alive) return true;
            const float resistance = combat->getNonPlayerValue(*contact, ESM4::AV::ResistMagic);
            const float magnitude = damage->mMagnitude * ESM4::resistanceMultiplier(resistance);
            if (magnitude <= 0) return true;
            combat->changeNonPlayerValue(*contact, ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, -magnitude);
            MWWorld::Game::recordPlayerFactionOffense(world, key, ESM4::FactionFlag::PlayerAttack);
        }
        hitTarget = key;
        hitEffect = ingredientEffectDefinition(store, damage->mId)->mFormKey;
        Log(Debug::Info) << "M16 Magicka damage touch: scroll=" << scroll.serialize()
            << " target=" << hitTarget.serialize();
        return true;
    }

    bool World::Game::releasePlayerAbsorbFatiguePower(World& gameWorld, const ESM::FormKey& spellKey, Ptr& hitTarget)
    {
        hitTarget = {};
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPhysics) return false;
        const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(spellKey);
        if (!spell || !supportsOblivionStarOfWest(gameWorld.mStore, *spell)) return false;
        const auto actor = gameWorld.getPlayerPtr();
        const auto time = gameWorld.getTimeStamp();
        const double gameHours = ESM4::elapsedGameHours(time.getDay(), time.getHour());
        if (!MWMechanics::combatService(gameWorld)->canUsePlayerPower(spellKey, gameHours)) return false;
        const auto contact = touchSpellContact(gameWorld, actor);
        if (!contact) return false;
        auto target = *contact;
        if (!target.isEmpty() && !target.getClass().isActor()) target = {};
        float magnitude = spell->mEffects.front().mMagnitude;
        if (!target.isEmpty())
        {
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(target.getCellRef().getFormKey());
            const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(target.getCellRef().getFormKey());
            if (!values || !life || life->mPhase != ESM4::ActorLifePhase::Alive) target = {};
            else magnitude *= 1.f - std::clamp(ESM4::composeActorValue(values->mValues[ESM4::AV::ResistMagic],
                values->mOwner, values->mProcess), 0.f, float(ESM4::FullPercent)) / ESM4::FullPercent;
        }
        const auto targetKey = target.isEmpty() ? ESM::FormKey{} : target.getCellRef().getFormKey();
        const auto before = MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::Fatigue);
        const auto targetBefore = target.isEmpty() ? 0.f : MWMechanics::combatService(gameWorld)->getNonPlayerValue(target, ESM4::AV::Fatigue);
        hitTarget = target;
        if (!MWMechanics::combatService(gameWorld)->releasePlayerAbsorbFatiguePower(*gameWorld.mPlayer, target, spellKey, gameHours, magnitude,
                resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore))) return false;
        Log(Debug::Info) << "M16 Star of the West released: spell=" << spellKey.serialize()
            << " target=" << targetKey.serialize() << " magnitude=" << (target.isEmpty() ? 0.f : magnitude)
            << " caster_before=" << before << " caster_after=" << MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::Fatigue)
            << " target_before=" << targetBefore << " target_after="
            << (target.isEmpty() ? 0.f : MWMechanics::combatService(gameWorld)->getNonPlayerValue(target, ESM4::AV::Fatigue))
            << " used_at=" << gameHours;
        return true;
    }

    bool World::Game::releasePlayerTouchCharm(World& gameWorld, const ESM::FormKey& spellKey, float power, bool& applied)
    {
        applied = false;
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPhysics
            || !std::isfinite(power) || power < 0) return false;
        const auto caster = ESM::FormKey::dynamic("player", 1);
        const auto* cast = MWMechanics::combatService(gameWorld)->findSpellCast(caster);
        const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(spellKey);
        const auto* current = MWMechanics::combatService(gameWorld)->findActorValues(caster);
        if (!cast || cast->mSpell != spellKey || cast->mReleased || !current
            || !spell || !supportsOblivionCaptivate(gameWorld.mStore, *spell)) return false;
        auto values = *current;
        if (ESM4::composeActorValue(values.mValues[ESM4::AV::Magicka], values.mOwner, values.mProcess) < cast->mCost) return false;
        values.mValues[ESM4::AV::Magicka] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Magicka], values.mOwner, ESM4::AV::Magicka,
            ESM4::ActorValueModifier::Damage, -cast->mCost);

        const auto contact = touchSpellContact(gameWorld, gameWorld.getPlayerPtr());
        if (!contact) return false;
        const auto target = contact->isEmpty() || !contact->getClass().isActor()
            ? ESM::FormKey{} : contact->getCellRef().getFormKey();
        const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(target);
        const auto* recipient = MWMechanics::combatService(gameWorld)->findActorValues(target);
        float magnitude = 0.f;
        std::optional<std::vector<ESM4::RuntimeReferenceState>> references;
        if (life && life->mPhase == ESM4::ActorLifePhase::Alive && recipient)
        {
            const float resistance = ESM4::composeActorValue(recipient->mValues[ESM4::AV::ResistMagic], recipient->mOwner, recipient->mProcess);
            magnitude = spell->mEffects.front().mMagnitude * std::min(power, 1.f)
                * (1.f - std::clamp(resistance, 0.f, float(ESM4::FullPercent)) / ESM4::FullPercent);
            if (magnitude > 0)
            {
                gameWorld.ensureActiveSnapshot();
                references = prepareCharmRecipient(*activeSnapshot(gameWorld), target,
                    {spellKey, caster, magnitude, 0}, [&] { return MWWorld::Game::captureRuntimeState(gameWorld); });
            }
        }
        MWMechanics::combatService(gameWorld)->publishPlayerValues(*gameWorld.mPlayer, std::move(values), resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        if (references)
        {
            activeSnapshot(gameWorld)->mReferences.swap(*references);
            if (gameWorld.mRuntime->mStorage->mReferenceEffects) gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
            applied = true;
        }
        Log(Debug::Info) << "M16 Captivate released: target=" << target.serialize() << " magnitude=" << magnitude
            << " duration=" << (applied ? spell->mEffects.front().mDuration : 0);
        return true;
    }

    namespace
    {
        ESM4::MagicProjectileState makeSpellProjectile(const ESMStore& store, const Ptr& source,
            const ESM::FormKey& caster, const ESM::FormKey& spell, const OblivionTargetDamage& damage,
            float power, const osg::Vec3f& position, const osg::Vec3f& direction)
        {
            const auto settings = ESM4::magicProjectileSettings(magicSettings(store));
            const float speed = settings.mBaseSpeed
                * damage.mProjectileSpeedFactor;
            ESM4::MagicProjectileState projectile;
            projectile.mCaster = caster;
            projectile.mSource = spell;
            projectile.mCell = source.getCell()->getCell()->getEsm4().mFormKey;
            projectile.mEffectCode = damage.mEffectCode;
            projectile.mMagnitude = damage.mMagnitude * power;
            for (std::size_t i = 0; i < 3; ++i)
            {
                projectile.mPosition[i] = position[i];
                projectile.mVelocity[i] = direction[i] * speed;
            }
            projectile.mMaximumDistance = settings.mMaximumDistance;
            projectile.mModel = damage.mModel;
            projectile.validate();
            return projectile;
        }
    }

    bool World::Game::releaseCreatureSpell(World& gameWorld, const Ptr& actor, const ESM::FormKey& spell)
    {
        if (!MWMechanics::combatService(gameWorld) || !gameWorld.mPhysics || !MWMechanics::packageService(gameWorld) || actor.isEmpty() || actor.getType() != ESM::REC_CREA4
            || !actor.isInCell() || !actor.getCell()->getCell()->isEsm4())
            return false;
        const auto caster = actor.getCellRef().getFormKey();
        const auto* cast = MWMechanics::combatService(gameWorld)->findSpellCast(caster);
        const auto* current = MWMechanics::combatService(gameWorld)->findActorValues(caster);
        if (!cast || cast->mSpell != spell || cast->mReleased || !current) return false;
        const auto inputs = resolveOblivionCreatureCombatSpell(gameWorld.mStore, current->mBase, spell);
        const auto targetKey = MWWorld::Game::getCombatTarget(gameWorld, caster);
        if (!inputs || cast->mCost != inputs->mCost || !targetKey || targetKey->isNull()
            || ESM4::composeActorValue(current->mValues[ESM4::AV::Magicka], current->mOwner, current->mProcess) < cast->mCost)
            return false;
        const auto target = *targetKey == ESM::FormKey::dynamic("player", 1)
            ? gameWorld.getPlayerPtr() : MWMechanics::packageService(gameWorld)->resolveReference(*targetKey);
        if (target.isEmpty() || !target.isInCell() || !gameWorld.mPhysics->getActor(target)
            || target.getClass().getCreatureStats(target).isDead())
            return false;
        auto origin = actor.getRefData().getPosition().asVec3();
        origin.z() += gameWorld.mPhysics->getRenderingHalfExtents(actor).z();
        auto direction = target.getRefData().getPosition().asVec3() - origin;
        direction.z() += gameWorld.mPhysics->getRenderingHalfExtents(target).z();
        if (direction.normalize() == 0) return false;
        auto projectile = makeSpellProjectile(gameWorld.mStore, actor, caster, spell, inputs->mDamage, 1.f, origin, direction);
        auto values = *current;
        values.mValues[ESM4::AV::Magicka] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Magicka], values.mOwner, ESM4::AV::Magicka,
            ESM4::ActorValueModifier::Damage, -cast->mCost);
        gameWorld.ensureActiveSnapshot();
        auto& state = *activeSnapshot(gameWorld);
        const auto serial = state.mNextMagicProjectile;
        if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("native magic projectile serial exhausted");
        auto [flight, inserted] = state.mNativeMagicProjectiles.emplace(serial, std::move(projectile));
        if (!inserted) throw std::logic_error("native magic projectile serial reused");
        try
        {
            MWMechanics::combatService(gameWorld)->publishNonPlayerValues(actor, std::move(values));
        }
        catch (...)
        {
            state.mNativeMagicProjectiles.erase(flight);
            throw;
        }
        ++state.mNextMagicProjectile;
        Log(Debug::Info) << "TES4 creature projectile: caster=" << caster.serialize() << " id=" << serial
                         << " spell=" << spell.serialize();
        return true;
    }

    namespace
    {
        struct ShrineBlessing
        {
            std::vector<ESM4::RuntimeFortifyEffect> mFortify;
            std::array<float, ESM4::AV::RestorableCount> mRestoration{};
            bool mCuresDisease = false;
            bool mCuresPoison = false;
            bool mUsesGeneralEffects = false;
            const ESM4::EffectSetting* mPresentation = nullptr;
        };

        std::optional<ShrineBlessing> resolveShrineBlessing(const ESMStore& store, const ESM::FormKey& key)
        {
            const auto* spell = store.search<ESM4::Spell>(key);
            if (!spell || (spell->mFlags & ESM4::Rec_Deleted) || !spell->mData || spell->mData->mType != ESM4::SpellData::Spell)
                return {};

            ShrineBlessing result;
            for (const auto& effect : spell->mEffects)
            {
                if (effect.mRange != ESM4::SpellEffect::Target || effect.mArea != 0 || effect.mScriptEffect)
                    return {};
                const auto* definition = ingredientEffectDefinition(store, effect.mId);
                if (!definition || !definition->mData)
                    return {};
                const auto& data = *definition->mData;
                namespace Profile = ESM4::EffectProfile;
                if (data.mResistanceActorValue != Profile::NoResistance || data.mAssociatedForm)
                    return {};

                const auto av = effect.mActorValue;
                const bool fortifiesSkill = effect.mId == ESM::fourCC("FOSK") && ESM4::AV::isSkill(av)
                    && data.mSchool == Profile::Restoration && data.mFlags == Profile::FortifySkill
                    && data.mAssociatedData == 0;
                const bool grantsChameleon = effect.mId == ESM::fourCC("CHML") && av == ESM4::AV::Chameleon
                    && data.mSchool == Profile::Illusion && data.mAssociatedData == av
                    && (data.mFlags & Profile::ChameleonRequired) == Profile::ChameleonRequired
                    && (data.mFlags & Profile::ChameleonExcluded) == 0;
                if (fortifiesSkill || grantsChameleon)
                {
                    if (!effect.mMagnitude || !effect.mDuration)
                        return {};
                    result.mUsesGeneralEffects = true;
                    if (!result.mPresentation)
                        result.mPresentation = definition;
                    continue;
                }
                if (data.mSchool != Profile::Restoration)
                    return {};

                if ((effect.mId == ESM::fourCC("FOAT") && ESM4::AV::isAttribute(av))
                    || (effect.mId == ESM::fourCC("FOHE") && av == ESM4::AV::Health)
                    || (effect.mId == ESM::fourCC("FOSP") && av == ESM4::AV::Magicka))
                {
                    const bool attribute = ESM4::AV::isAttribute(av);
                    if (data.mFlags
                            != (attribute ? ESM4::EffectProfile::FortifyAttribute
                                          : ESM4::EffectProfile::FortifyResource)
                        || data.mAssociatedData != (attribute ? 0 : av) || effect.mMagnitude == 0
                        || effect.mDuration == 0 || std::ranges::any_of(result.mFortify, [av](const auto& entry) {
                               return entry.mActorValue == av;
                           }))
                        return {};
                    if (result.mFortify.empty())
                        result.mPresentation = definition;
                    result.mFortify.push_back({ key, static_cast<std::uint8_t>(av),
                        static_cast<float>(effect.mMagnitude), static_cast<float>(effect.mDuration) });
                }
                else if (effect.mId == ESM::fourCC("CUDI") && effect.mMagnitude == 0 && effect.mDuration == 0
                    && data.mFlags == ESM4::EffectProfile::Cure && data.mAssociatedData == 0)
                    result.mCuresDisease = true;
                else if (effect.mId == ESM::fourCC("CUPO") && effect.mMagnitude == 0
                    && effect.mDuration == 0 && data.mFlags == ESM4::EffectProfile::Cure && data.mAssociatedData == 0)
                    result.mCuresPoison = true;
                else if (effect.mDuration == 0
                    && ((effect.mId == ESM::fourCC("REAT") && av < ESM4::AV::Health
                            && data.mFlags == ESM4::EffectProfile::RestoreAttribute && data.mAssociatedData == 0)
                        || (data.mFlags == ESM4::EffectProfile::RestoreResource && data.mAssociatedData == av
                            && ((effect.mId == ESM::fourCC("REHE") && av == ESM4::AV::Health)
                                || (effect.mId == ESM::fourCC("RESP") && av == ESM4::AV::Magicka)
                                || (effect.mId == ESM::fourCC("REFA") && av == ESM4::AV::Fatigue)))))
                {
                    result.mRestoration[av] += static_cast<float>(effect.mMagnitude);
                    if (!result.mPresentation)
                        result.mPresentation = definition;
                }
                else
                    return {};
            }
            if (!result.mPresentation)
                return {};
            return result;
        }
    }

    void validateOblivionFortifyEffects(const ESMStore& store, const ESM4::RuntimeState& state)
    {
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& effect : actor.mFortifyEffects)
            {
                const auto* power = store.search<ESM4::Spell>(effect.mSpell);
                if (power && resolveOblivionXeddefenEmbraceScript(*power)
                    && effect.mActorValue == ESM4::AV::Health
                    && effect.mMagnitude == static_cast<float>(power->mEffects.front().mMagnitude)
                    && effect.mRemaining <= static_cast<float>(power->mEffects.front().mDuration))
                    continue;
                if (power && supportsOblivionBlessingOfTalos(store, *power)
                    && std::ranges::any_of(std::span(power->mEffects).subspan(1), [&](const auto& authored) {
                        return effect.mActorValue == authored.mActorValue
                            && effect.mMagnitude == talosAttributeMagnitude(authored)
                            && effect.mRemaining <= static_cast<float>(authored.mDuration);
                    }))
                    continue;
                if (power && supportsOblivionPilgrimsGrace(store, *power))
                {
                    if (std::ranges::any_of(power->mEffects, [&](const auto& authored) {
                            return effect.mActorValue == authored.mActorValue
                                && effect.mMagnitude == static_cast<float>(authored.mMagnitude)
                                && effect.mRemaining <= static_cast<float>(authored.mDuration);
                        })
                        && std::ranges::any_of(actor.mUsedPowers, [&](const auto& use) {
                            return use.mSpell == effect.mSpell;
                        }))
                        continue;
                    throw std::invalid_argument("Saved Pilgrim's Grace effect differs from its winning power or use");
                }
                const auto spell = resolveShrineBlessing(store, effect.mSpell);
                if (!spell || !std::ranges::any_of(spell->mFortify, [&](const auto& authored) {
                    return effect.mActorValue == authored.mActorValue && effect.mMagnitude == authored.mMagnitude
                        && effect.mRemaining <= authored.mRemaining;
                }))
                    throw std::invalid_argument("Saved TES4 Fortify effect differs from the winning spell");
            }
    }

    static std::optional<OblivionTargetDamage> restorationBolt(
        const ESMStore& store, const ESM4::Spell& spell, bool fromActivator)
    {
        // Single-target activator blessings have their own immediate delivery and presentation.
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mEffects.size() != 3 || (fromActivator && !spell.mEffects.front().mArea))
            return {};
        const auto amounts = resolveInstantRestoration(store, spell.mEffects,
            ESM4::SpellEffect::Target, spell.mEffects.front().mArea);
        if (!amounts || std::ranges::any_of(*amounts, [](float value) { return value <= 0; }))
            return {};
        const auto health = std::ranges::find(spell.mEffects, ESM::fourCC("REHE"), &ESM4::SpellEffect::mId);
        const auto* definition = ingredientEffectDefinition(store, health->mId);
        return definition ? resolveUtilityProjectile(*definition, *health, 0) : std::nullopt;
    }

    static std::vector<Ptr> areaRecipients(const ESMStore& store, const ESM::FormKey& cellKey,
        const osg::Vec3f& position, float radius, const Ptr& directHit, const Ptr& caster);

    bool World::Game::castScriptedUtilitySpell(World& gameWorld, const Ptr& source, const ESM::FormKey& spellKey, const Ptr& target)
    {
        const bool targetsPlayer = target == gameWorld.getPlayerPtr();
        if (!MWMechanics::combatService(gameWorld) || source.isEmpty() || target.isEmpty()
            || !source.isInCell() || !target.isInCell())
            return false;
        if (source.getType() == ESM::REC_NPC_4
            && (!source.getRefData().isEnabled() || source.getClass().getCreatureStats(source).isDead()))
            return true;
        // A scripted scroll can move a marker onto the player, then have the
        // marker cast an area spell. Run the installed effect on each subject.
        // Its own conditions decide which actors change and which quest runs.
        if (targetsPlayer && source.getCell() == target.getCell() && gameWorld.getScriptsEnabled()
            && (source == target || source.getType() == ESM::REC_STAT4))
        {
            const auto* spell = gameWorld.mStore.search<ESM4::Spell>(spellKey);
            if (spell && !(spell->mFlags & ESM4::Rec_Deleted) && spell->mData && spell->mEffects.size() == 1)
            {
                const auto& effect = spell->mEffects.front();
                if (source == target && spell->mData->mType == ESM4::SpellData::Spell
                    && effect.mId == ESM::fourCC("DGAT") && effect.mRange == ESM4::SpellEffect::Self
                    && !effect.mArea && !effect.mDuration && !effect.mScriptEffect)
                    return applyPlayerMagic(gameWorld, target, spellKey, ESM4::MagicOrigin::Spell, spell->mEffects);
                auto* scripts = scriptHost(gameWorld);
                if (source != target && spell->mData->mType == ESM4::SpellData::LesserPower
                    && effect.mId == ESM::fourCC("SEFF") && effect.mRange == ESM4::SpellEffect::Target
                    && effect.mArea && !effect.mDuration && effect.mScriptEffect && scripts
                    && scripts->supportsStartEffect(effect.mScriptEffect->mScript))
                {
                    const auto& cell = target.getCell()->getCell()->getEsm4();
                    const auto actors = areaRecipients(gameWorld.mStore, cell.mFormKey,
                        target.getRefData().getPosition().asVec3(), gameWorld.feetToGameUnits(effect.mArea), target, source);
                    for (const auto& actor : actors)
                        scripts->dispatchEffect(effect.mScriptEffect->mScript, "scripteffectstart", actor, source);
                    return true;
                }
            }
        }
        const bool fromActivator = source.getType() == ESM::REC_ACTI4;
        if (targetsPlayer && (source.getType() == ESM::REC_CONT4 || fromActivator) && source.getCell() == target.getCell())
        {
            const auto* spell = gameWorld.mStore.search<ESM4::Spell>(spellKey);
            if (const auto inputs = spell ? restorationBolt(gameWorld.mStore, *spell, fromActivator) : std::nullopt)
            {
                if (!gameWorld.mPhysics) return false;
                const auto origin = source.getRefData().getPosition().asVec3();
                auto direction = target.getRefData().getPosition().asVec3() - origin;
                direction.z() += gameWorld.mPhysics->getRenderingHalfExtents(target).z();
                if (!direction.normalize()) return false;
                auto projectile = makeSpellProjectile(gameWorld.mStore, source, source.getCellRef().getFormKey(),
                    spellKey, *inputs, 1.f, origin, direction);
                gameWorld.ensureActiveSnapshot();
                auto& state = *activeSnapshot(gameWorld);
                const auto id = state.mNextMagicProjectile;
                if (!id || id == std::numeric_limits<std::uint64_t>::max()
                    || !state.mNativeMagicProjectiles.emplace(id, std::move(projectile)).second)
                    throw std::runtime_error("Invalid restoration projectile serial");
                ++state.mNextMagicProjectile;
                return true;
            }
        }
        if (fromActivator && targetsPlayer
            && (source.getCell() == target.getCell()
                || (source.getCell()->isExterior() && target.getCell()->isExterior()
                    && source.getCell()->getCell()->getWorldSpace() == target.getCell()->getCell()->getWorldSpace())))
        {
            const auto blessing = resolveShrineBlessing(gameWorld.mStore, spellKey);
            const auto player = ESM::FormKey::dynamic("player", 1);
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(player);
            const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(player);
            if (!blessing || !values || !life || life->mPhase != ESM4::ActorLifePhase::Alive)
                return false;

            if (blessing->mUsesGeneralEffects)
            {
                const auto* spell = gameWorld.mStore.search<ESM4::Spell>(spellKey);
                if (!applyPlayerMagic(gameWorld, target, spellKey, ESM4::MagicOrigin::Spell, spell->mEffects))
                    return false;
            }
            else
            {
                std::vector<MWMechanics::OblivionPassiveEffectIdentity> removals;
                if (blessing->mCuresDisease)
                    removals = resolveOblivionPlayerDiseaseRemovalOrder(gameWorld.mStore, *values);
                MWMechanics::combatService(gameWorld)->applyPlayerBlessing(*gameWorld.mPlayer, blessing->mFortify,
                    blessing->mRestoration, removals, resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore),
                    gameWorld.getGodModeState(), {}, blessing->mCuresPoison);
            }
            const auto& presentation = *blessing->mPresentation;
            const auto model = oblivionMagicEffectModel(presentation);
            if (gameWorld.mRendering && !model.empty()
                && MWBase::Environment::get().getResourceSystem()->getVFS()->exists(model))
            {
                const auto* light = presentation.mData->mLight
                    ? gameWorld.mStore.search<ESM4::Light>(*presentation.mData->mLight) : nullptr;
                auto position = source.getRefData().getPosition().asVec3();
                constexpr float effectHeightOffset = 16.f;
                position.z() += effectHeightOffset;
                const auto frames = gameWorld.mRendering->getResourceSystem()->getKeyframeManager()->get(model);
                const auto& sequences = frames->mControllerSequences;
                const auto cast = std::ranges::find(
                    sequences, "specialidle_cast", &SceneUtil::ControllerSequenceMetadata::mGroup);
                const float duration = cast != sequences.end() && cast->mTimelineStart == 0.f ? cast->mTimelineStop : 0.f;
                gameWorld.mRendering->spawnTimedMagicEffect(model, position, light, duration);
            }
            if (presentation.mData->mCastSound)
                if (const auto* sound = gameWorld.mStore.search<ESM4::Sound>(*presentation.mData->mCastSound))
                    MWBase::Environment::get().getSoundManager()->playSound3D(source, ESM::RefId(sound->mId), 1.f, 1.f);
            Log(Debug::Info) << "TES4 shrine blessing: source=" << source.getCellRef().getFormKey().serialize()
                             << " spell=" << spellKey.serialize();
            return true;
        }
        if (source.getType() != ESM::REC_NPC_4 || (target.getType() != ESM::REC_NPC_4 && !targetsPlayer)
            || source.getClass().getCreatureStats(source).isDead()
            || target.getClass().getCreatureStats(target).isDead())
            return false;
        const auto* spell = gameWorld.mStore.search<ESM4::Spell>(spellKey);
        const auto caster = source.getCellRef().getFormKey();
        const auto* current = MWMechanics::combatService(gameWorld)->findActorValues(caster);
        if (!current || !spell)
            return false;

        if (source != target && scriptHost(gameWorld))
            if (const auto* effect = resolveOblivionHerdirTorture(*spell))
            {
                const bool samePlace = source.getCell() == target.getCell()
                    || (source.getCell()->isExterior() && target.getCell()->isExterior()
                        && source.getCell()->getCell()->getWorldSpace() == target.getCell()->getCell()->getWorldSpace());
                constexpr float questioningReach = 1024.f;
                const auto offset = target.getRefData().getPosition().asVec3()
                    - source.getRefData().getPosition().asVec3();
                // Resolve the authored effect directly when Herdir has a clear shot.
                if (scriptHost(gameWorld)->supportsStartFinishEffect(effect->mScriptEffect->mScript)
                    && samePlace && offset.length2() <= questioningReach * questioningReach && gameWorld.getLOS(source, target)
                    && scriptHost(gameWorld)->dispatchTimedEffect(spellKey, caster, *effect, target))
                    if (const auto* visual = ingredientEffectDefinition(gameWorld.mStore, *effect->mScriptEffect->mVisualEffect))
                        playOblivionSelfCastEffect(gameWorld, source, *visual);
                return true;
            }
        if (source.getCell() != target.getCell())
            return false;

        if (source == target && !(spell->mFlags & ESM4::Rec_Deleted) && spell->mData && spell->mData->mType == ESM4::SpellData::Spell
            && spell->mEffects.size() == 1)
        {
            const auto& effect = spell->mEffects.front();
            if (effect.mId == ESM::fourCC("DSPL") && effect.mRange == ESM4::SpellEffect::Self && effect.mArea == 0 && effect.mDuration == 0
                && effect.mMagnitude != 0 && !effect.mScriptEffect)
            {
                auto values = *current;
                float removedMagnitude = 0.f;
                if (values.mPassiveAbilities)
                {
                    std::erase_if(*values.mPassiveAbilities, [&](const ESM4::RuntimePassiveAbility& ability) {
                        if (ability.mSpellType != ESM4::SpellData::Ability || ability.mEffects.size() != 1
                            || ability.mEffects.front().mCode != ESM::fourCC("INVI"))
                            return false;
                        const auto* activeSpell = gameWorld.mStore.search<ESM4::Spell>(ability.mSpell);
                        if (!activeSpell || !activeSpell->mData || activeSpell->mData->mCost > effect.mMagnitude)
                            return false;
                        removedMagnitude += ability.mEffects.front().mStoredMagnitude;
                        return true;
                    });
                }
                if (removedMagnitude > 0.f)
                {
                    values.mValues[ESM4::AV::Invisibility] = ESM4::changeActorValueModifier(
                        values.mValues[ESM4::AV::Invisibility], values.mOwner, ESM4::AV::Invisibility, ESM4::ActorValueModifier::Maximum, -removedMagnitude);
                    MWMechanics::combatService(gameWorld)->publishNonPlayerValues(source, std::move(values));
                }
                Log(Debug::Info) << "TES4 scripted self Dispel: spell=" << spellKey.serialize()
                                 << " actor=" << caster.serialize() << " invisibility_removed=" << removedMagnitude;
                if (scriptHost(gameWorld))
                    if (const auto* definition = ingredientEffectDefinition(gameWorld.mStore, effect.mId))
                        scriptHost(gameWorld)->dispatchObjectEvent(caster, "onmagiceffecthit", caster, definition->mFormKey);
                return true;
            }
        }

        if (source == target && source != gameWorld.getPlayerPtr())
        {
            if (const auto* definition = resolveTravenImmolation(gameWorld.mStore, *spell))
            {
                const auto& effect = spell->mEffects.front();
                const auto resistanceScale = [&](std::uint8_t value) {
                    return ESM4::resistanceMultiplier(
                        MWMechanics::combatService(gameWorld)->getNonPlayerValue(source, value));
                };
                const float scale = resistanceScale(ESM4::AV::ResistFire) * resistanceScale(ESM4::AV::ResistMagic);
                if (scale > 0.f)
                {
                    gameWorld.ensureActiveSnapshot();
                    const OblivionEnvironmentalFire fire{spellKey, static_cast<float>(effect.mMagnitude),
                        static_cast<float>(effect.mDuration), 0.f, {{caster, {scale, 0.f}}}};
                    writeOblivionEnvironmentalFire(fireEffectOwner(gameWorld, *activeSnapshot(gameWorld), caster), fire);
                    if (gameWorld.mRuntime->mStorage->mReferenceEffects)
                        gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
                }
                // FIDG's model is projectile art. This cast applies directly to its caster.
                if (definition->mData->mCastSound)
                    if (const auto* sound = gameWorld.mStore.search<ESM4::Sound>(*definition->mData->mCastSound))
                        MWBase::Environment::get().getSoundManager()->playSound3D(source, ESM::RefId(sound->mId), 1.f, 1.f);
                Log(Debug::Info) << "TES4 scripted Immolation: actor=" << caster.serialize()
                                 << " magnitude=" << effect.mMagnitude << " duration=" << effect.mDuration
                                 << " scale=" << scale;
                return true;
            }
        }

        if (!gameWorld.mPhysics)
            return false;
        const auto inputs = resolveOblivionScriptedUtilitySpell(gameWorld.mStore, *spell);
        if (!inputs || (inputs->mEffectCode == ESM::fourCC("SEFF") && (!targetsPlayer || source == target
                || !scriptHost(gameWorld)
                || !scriptHost(gameWorld)->supportsStartEffect(spell->mEffects.front().mScriptEffect->mScript)))
            || (inputs->mEffectCode != ESM::fourCC("SEFF") && target.getType() != ESM::REC_NPC_4)
            || (inputs->mEffectCode == ESM::fourCC("FOHE") && (!scriptHost(gameWorld)
                || !scriptHost(gameWorld)->supportsFinishEffect(spell->mEffects.back().mScriptEffect->mScript))))
            return false;

        auto origin = source.getRefData().getPosition().asVec3();
        origin.z() += gameWorld.mPhysics->getRenderingHalfExtents(source).z() * projectileHeightInHalfExtents;
        auto destination = target.getRefData().getPosition().asVec3();
        destination.z() += gameWorld.mPhysics->getRenderingHalfExtents(target).z();
        auto direction = destination - origin;
        if (direction.normalize() == 0)
            return false;
        auto projectile = makeSpellProjectile(gameWorld.mStore, source, caster, spellKey, *inputs, 1.f, origin, direction);
        gameWorld.ensureActiveSnapshot();
        auto& state = *activeSnapshot(gameWorld);
        const auto id = state.mNextMagicProjectile;
        if (!id || id == std::numeric_limits<std::uint64_t>::max()
            || !state.mNativeMagicProjectiles.emplace(id, std::move(projectile)).second)
            throw std::runtime_error("Invalid native scripted spell projectile serial");
        ++state.mNextMagicProjectile;
        return true;
    }

    bool World::Game::releasePlayerSpellProjectile(World& gameWorld, const ESM::FormKey& spellKey, float power)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPhysics) return false;
        const auto actor = gameWorld.getPlayerPtr();
        const auto caster = ESM::FormKey::dynamic("player", 1);
        const auto* cast = MWMechanics::combatService(gameWorld)->findSpellCast(caster);
        const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(spellKey);
        const auto* scroll = spell ? nullptr : gameWorld.mStore.get<ESM4::Book>().search(spellKey);
        auto targetPower = spell ? resolveOblivionVoiceOfEmperor(gameWorld.mStore, *spell) : std::nullopt;
        if (spell && !targetPower)
            targetPower = resolveOblivionDementiaBlessing(gameWorld.mStore, *spell);
        const auto open = spell ? resolveOblivionOpenSpell(gameWorld.mStore, *spell) : std::nullopt;
        const auto damage = targetPower ? targetPower : open ? open : spell ? resolveOblivionTargetSpellDamage(gameWorld.mStore, *spell)
            : scroll ? resolveOblivionScrollProjectile(gameWorld.mStore, *scroll) : std::nullopt;
        if (!cast || cast->mSpell != spellKey || cast->mReleased || !damage
            || !std::isfinite(power) || power < 0 || actor.isEmpty() || !actor.isInCell()
            || !actor.getCell()->getCell()->isEsm4()) return false;
        // Cost belongs to the pending cast, even if equipment or selection changes
        // during windup. Prepare resource and projectile owners before publication.
        const auto* current = MWMechanics::combatService(gameWorld)->findActorValues(caster);
        if (!current) return false;
        auto values = *current;
        const auto time = gameWorld.getTimeStamp();
        const double gameHours = ESM4::elapsedGameHours(time.getDay(), time.getHour());
        if (targetPower)
        {
            if (cast->mCost != 0 || !MWMechanics::combatService(gameWorld)->canUsePlayerPower(spellKey, gameHours)) return false;
            const auto use = std::find_if(values.mUsedPowers.begin(), values.mUsedPowers.end(),
                [&](const auto& entry) { return entry.mSpell == spellKey; });
            if (use == values.mUsedPowers.end()) values.mUsedPowers.push_back({spellKey, gameHours});
            else use->mUsedAt = gameHours;
        }
        if (scroll && cast->mCost != 0) return false;
        if (!scroll && ESM4::composeActorValue(values.mValues[ESM4::AV::Magicka], values.mOwner, values.mProcess) < cast->mCost)
            return false;
        if (!scroll)
            values.mValues[ESM4::AV::Magicka] = ESM4::changeActorValueModifier(values.mValues[ESM4::AV::Magicka], values.mOwner, ESM4::AV::Magicka,
                ESM4::ActorValueModifier::Damage, -cast->mCost);
        osg::Vec3f position = actor.getRefData().getPosition().asVec3();
        position.z() += gameWorld.mPhysics->getRenderingHalfExtents(actor).z() * projectileHeightInHalfExtents;
        const auto& rotation = actor.getRefData().getPosition().rot;
        osg::Vec3f direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
            * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
        if (direction.normalize() == 0) return false;
        auto projectile = makeSpellProjectile(gameWorld.mStore, actor, caster, spellKey, *damage,
            scroll ? 1.f : power, position, direction);
        gameWorld.ensureActiveSnapshot();
        const auto serial = activeSnapshot(gameWorld)->mNextMagicProjectile;
        if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("native magic projectile serial exhausted");
        auto projectiles = activeSnapshot(gameWorld)->mNativeMagicProjectiles;
        if (!projectiles.emplace(serial, std::move(projectile)).second)
            throw std::logic_error("native magic projectile serial reused");
        MWMechanics::combatService(gameWorld)->publishPlayerValues(*gameWorld.mPlayer, std::move(values), resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
        // Resource publication is transactional; the remaining ownership swaps
        // cannot throw. advanceItemCast then publishes the released flag once.
        activeSnapshot(gameWorld)->mNativeMagicProjectiles.swap(projectiles);
        activeSnapshot(gameWorld)->mNextMagicProjectile = serial + 1;
        return true;
    }

    static std::vector<Ptr> areaRecipients(const ESMStore& store, const ESM::FormKey& cellKey,
        const osg::Vec3f& position, float radius, const Ptr& directHit, const Ptr& caster)
    {
        std::vector<Ptr> actors;
        if (radius > 0)
            MWBase::Environment::get().getMechanicsManager()->getActorsInRange(position, radius, actors);
        if (!directHit.isEmpty() && directHit.getClass().isActor()
            && std::ranges::find(actors, directHit) == actors.end()) actors.push_back(directHit);
        const auto* cell = store.get<ESM4::Cell>().search(cellKey);
        std::erase_if(actors, [&](const Ptr& actor) {
            if (actor == caster || !actor.isInCell() || !actor.getRefData().isEnabled()
                || actor.getClass().getCreatureStats(actor).isDead()) return true;
            const auto& location = *actor.getCell()->getCell();
            return !location.isEsm4() || (location.getEsm4().mFormKey != cellKey
                && !(cell && cell->isExterior() && location.isExterior() && location.getEsm4().mParentKey == cell->mParentKey));
        });
        return actors;
    }

    static bool applyOpenEffect(World& world, const Ptr& target, float magnitude)
    {
        if (target.isEmpty() || (target.getType() != ESM::REC_DOOR4 && target.getType() != ESM::REC_CONT4)
            || !target.getCellRef().isLocked())
            return false;
        const auto key = target.getCellRef().getFormKey();
        const int level = target.getCellRef().getLockLevel();
        const bool opened = ESM4::openSpellSucceeds(level, magnitude);
        if (opened)
        {
            if (auto* saved = Game::findSavedReference(world, key))
            {
                saved->mCustomState["locked"] = false;
                saved->mLockLevel = -level;
            }
            target.getCellRef().unlock();
        }
        Log(Debug::Info) << "TES4 Open spell impact: target=" << key.serialize()
                         << " level=" << level << " magnitude=" << magnitude << " opened=" << opened;
        return true;
    }

    static void deliverSpell(World& world, const ESM::FormKey& source, std::span<const ESM4::SpellEffect> effects,
        unsigned range, const ESM::FormKey& cell, const osg::Vec3f& position, const Ptr& direct, float power,
        ESM4::MagicOrigin origin, std::vector<OblivionMagicHit>* hits = nullptr)
    {
        const auto caster = world.getPlayerPtr();
        auto& combat = *MWMechanics::combatService(world);
        std::map<Ptr, std::vector<ESM4::SpellEffect>> targets;
        for (const auto& effect : effects)
        {
            if (effect.mRange != range || effect.mId == ESM::fourCC("TELE"))
                continue;
            // A scripted object can react to a touch even when there is no
            // actor to receive the effect. Projectiles have their own hit queue.
            if (hits && range == ESM4::SpellEffect::Touch && !direct.isEmpty() && !direct.getClass().isActor())
                hits->push_back({ caster, direct, false, effect.mId });
            if (origin == ESM4::MagicOrigin::Strike && effect.mId == ESM::fourCC("STRP")
                && !direct.isEmpty() && direct.getClass().isActor() && direct != caster
                && direct.getClass().getCreatureStats(direct).isDead()
                && combat.getNonPlayerValue(direct, ESM4::AV::ResistMagic) < 100)
                combat.markLethalSoulTrap(direct.getCellRef().getFormKey());
            const float radius = static_cast<float>(effect.mArea) * std::ceil(Constants::UnitsPerFoot);
            if (effect.mId == ESM::fourCC("OPEN")
                && (origin == ESM4::MagicOrigin::Scroll || origin == ESM4::MagicOrigin::Spell))
            {
                applyOpenEffect(world, direct, effect.mMagnitude);
                if (radius > 0 && direct.isInCell())
                {
                    const auto nearby = [&](const Ptr& object) {
                        if (object != direct && !object.mRef->isDeleted() && object.getRefData().isEnabled()
                            && (object.getRefData().getPosition().asVec3() - position).length2() <= radius * radius)
                            applyOpenEffect(world, object, effect.mMagnitude);
                        return true;
                    };
                    direct.getCell()->forEachType<ESM4::Door>(nearby);
                    direct.getCell()->forEachType<ESM4::Container>(nearby);
                }
                continue;
            }
            for (const auto& ptr : areaRecipients(world.getStore(), cell, position, radius, direct, caster))
            {
                const auto target = ptr.getCellRef().getFormKey();
                if (!combat.findActorValues(target))
                    continue;
                if (origin == ESM4::MagicOrigin::Spell && effect.mId == ESM::fourCC("SEFF"))
                {
                    if (auto* scripts = scriptHost(world))
                        scripts->dispatchTimedEffect(source, ESM::FormKey::dynamic("player", 1), effect, ptr);
                    continue;
                }
                if (effect.mId == ESM::fourCC("CHRM"))
                {
                    const float resistance = combat.getNonPlayerValue(ptr, ESM4::AV::ResistMagic);
                    const float magnitude = effect.mMagnitude * std::min(1.f, power)
                        * (1.f - std::clamp(resistance * .01f, 0.f, 1.f));
                    if (magnitude <= 0)
                        continue;
                    const OblivionCharm charm{ source, ESM::FormKey::dynamic("player", 1), magnitude, 0 };
                    auto& snapshot = world.runtimeStorage()->mSnapshots.mActive;
                    if (!snapshot)
                        snapshot = std::make_unique<ESM4::RuntimeState>(Game::captureRuntimeState(world));
                    if (auto* recipient = Game::findSavedReference(world, target))
                        writeOblivionCharm(*recipient, charm);
                    else
                        snapshot->mReferences = prepareCharmRecipient(
                            *snapshot, target, charm, [&] { return Game::captureRuntimeState(world); });
                    if (const auto& index = world.runtimeStorage()->mReferenceEffects)
                        index->invalidate();
                    Log(Debug::Info) << "M16 Charm applied: target=" << target.serialize()
                                     << " caster=" << charm.mCaster.serialize() << " magnitude=" << magnitude
                                     << " duration=" << effect.mDuration;
                    continue;
                }
                auto adjusted = effect;
                if (ESM4::harmfulMagic(effect.mId))
                {
                    float factor = std::max(0.f, 1.f - combat.getNonPlayerValue(ptr, ESM4::AV::ResistMagic) * .01f);
                    if (const auto resistance = elementalResistance(effect.mId))
                        factor *= std::max(0.f, 1.f - combat.getNonPlayerValue(ptr, *resistance) * .01f);
                    if (!factor)
                        continue;
                    adjusted.mMagnitude = static_cast<unsigned>(std::clamp(std::round(effect.mMagnitude * factor), 0.f, 65535.f));
                }
                // Disintegrate is delivered on impact from a learned spell,
                // a scroll or an enchanted strike. Its result is item wear.
                if (ESM4::isInstantEquipmentDamage(adjusted))
                {
                    damageEnchantedTargetEquipment(world, ptr, adjusted);
                    if (hits)
                        hits->push_back({ caster, ptr });
                }
                else
                    targets[ptr].push_back(adjusted);
            }
        }
        for (const auto& [recipient, applied] : targets)
        {
            auto adoption = combat.guardLifeAdoption(recipient, nullptr);
            Game::adoptActorLife(world, recipient);
            if (applyPlayerMagic(world, recipient, source, origin, applied, power))
            {
                adoption.commit();
                if (hits && std::ranges::any_of(applied, [](const auto& effect) {
                        return ESM4::harmfulMagic(effect.mId);
                    }))
                    hits->push_back({ caster, recipient });
            }
        }
    }

    void deliverWeaponStrike(World& world, const ESM::RefId& item, const Ptr& direct)
    {
        if (direct.isEmpty() || !direct.isInCell() || !direct.getCell()->getCell()->isEsm4())
            return;
        const auto& store = world.getStore();
        const auto strike = [&](const ESM::FormKey& source, std::span<const ESM4::SpellEffect> effects) {
            deliverSpell(world, source, effects, ESM4::SpellEffect::Touch,
                direct.getCell()->getCell()->getEsm4().mFormKey, direct.getRefData().getPosition().asVec3(), direct,
                1.f, ESM4::MagicOrigin::Strike);
        };
        if (const auto* custom = itemEnchantment(store, item))
        {
            if (const auto source = OblivionInventory::sharedKey(custom->mId))
                strike(*source, ESM4::readCraftedEffects(custom->mEffects));
            return;
        }
        const auto* weapon = store.get<ESM4::Weapon>().search(item);
        if (weapon && !weapon->mEnchantment.isZeroOrUnset())
            if (const auto* enchantment = store.get<ESM4::Enchantment>().search(weapon->mEnchantment);
                enchantment && ESM4::soulTrapStrike(enchantment->mEffects))
                strike(enchantment->mFormKey, enchantment->mEffects);
    }

    bool releaseAltarSpell(World& world, const ESM4::SpellCastState& cast, const AltarCast& source, float power,
        std::vector<OblivionMagicHit>& hits)
    {
        const auto player = world.getPlayerPtr();
        const auto caster = ESM::FormKey::dynamic("player", 1);
        auto& combat = *MWMechanics::combatService(world);
        const auto* current = combat.findActorValues(caster);
        if (!current || !player.isInCell() || cast.mReleased || (source.mScroll && cast.mCost != 0)
            || combat.getPlayerValue(ESM4::AV::Magicka) < cast.mCost)
            return false;
        const auto origin = source.mScroll ? ESM4::MagicOrigin::Scroll : ESM4::MagicOrigin::Spell;
        auto values = *current;
        if (source.mDailyPower)
        {
            const auto time = world.getTimeStamp();
            const auto hours = ESM4::elapsedGameHours(time.getDay(), time.getHour());
            if (cast.mCost != 0 || !combat.canUsePlayerPower(cast.mSpell, hours))
                return false;
            // Publish the cooldown together with the effects, only on release.
            auto use = std::ranges::find(values.mUsedPowers, cast.mSpell, &ESM4::PowerUseState::mSpell);
            if (use == values.mUsedPowers.end())
                values.mUsedPowers.push_back({cast.mSpell, hours});
            else
                use->mUsedAt = hours;
        }
        auto& magicka = values.mValues[ESM4::AV::Magicka];
        magicka = ESM4::changeActorValueModifier(magicka, values.mOwner, ESM4::AV::Magicka,
            ESM4::ActorValueModifier::Damage, -cast.mCost);
        std::vector<ESM4::SpellEffect> self;
        bool touch = false;
        for (const auto& effect : source.mEffects)
        {
            if (effect.mRange == ESM4::SpellEffect::Self || effect.mId == ESM::fourCC("TELE"))
                self.push_back(effect);
            if (effect.mRange == ESM4::SpellEffect::Touch)
                touch = true;
        }
        // Equipment and summoned actors own their timers separately.
        if (!self.empty() && !applyActorMagic(world.getStore(), values, cast.mSpell, origin, self, power)
            && !Game::updatePlayerBoundSpells(world, cast.mSpell, 0.0))
        {
            const auto summon = resolvePlayerSummon(world.getStore(), cast.mSpell);
            if (!summon || !placePlayerSummon(world, cast.mSpell, *summon))
                return false;
        }
        const auto contact = touch ? touchSpellContact(world, player) : std::optional<Ptr>();
        std::map<std::uint64_t, ESM4::MagicProjectileState> flight;
        auto& snapshot = world.runtimeStorage()->mSnapshots.mActive;
        if (std::ranges::any_of(source.mEffects, requiresMagicProjectile))
        {
            const auto projectile = altarProjectile(world.getStore(), cast.mSpell);
            if (!projectile)
                return false;
            osg::Vec3f position = player.getRefData().getPosition().asVec3();
            position.z() += world.getHalfExtents(player, true).z() * projectileHeightInHalfExtents;
            const auto& rotation = player.getRefData().getPosition().rot;
            const auto direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
                * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
            if (!snapshot)
                snapshot = std::make_unique<ESM4::RuntimeState>(Game::captureRuntimeState(world));
            const auto id = snapshot->mNextMagicProjectile;
            if (id == 0 || id == std::numeric_limits<std::uint64_t>::max() || snapshot->mNativeMagicProjectiles.contains(id))
                throw std::overflow_error("Invalid player spell projectile serial");
            flight.emplace(id, makeSpellProjectile(world.getStore(), player, caster, cast.mSpell, *projectile,
                power, position, direction));
        }
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(world.getStore());
        combat.publishPlayerValues(world.getPlayer(), std::move(values), settings);
        if (!flight.empty())
        {
            snapshot->mNativeMagicProjectiles.merge(flight);
            ++snapshot->mNextMagicProjectile;
        }
        if (contact && !contact->isEmpty())
            deliverSpell(world, cast.mSpell, source.mEffects, ESM4::SpellEffect::Touch,
                player.getCell()->getCell()->getEsm4().mFormKey, contact->getRefData().getPosition().asVec3(), *contact,
                power, origin, &hits);
        if (std::ranges::any_of(self, [](const auto& e) { return e.mId == ESM::fourCC("CUDI"); }))
        {
            const auto diseases = resolveOblivionPlayerDiseaseRemovalOrder(world.getStore(), *combat.findActorValues(caster));
            if (!diseases.empty())
                combat.applyPlayerBlessing(world.getPlayer(), {}, {}, diseases, settings, world.getGodModeState());
        }
        return true;
    }

    void OblivionMagicHit::notify(World& world) const
    {
        const auto player = world.getPlayerPtr();
        if (mCaster == mTarget || mCaster.isEmpty() || mTarget.isEmpty()
            || (mCaster != player && mTarget != player))
            return;
        if (mObjectEffect)
        {
            if (mCaster != player || !mTarget.isInCell() || !mTarget.getRefData().isEnabled()
                || mTarget.getCellRef().getCount() <= 0 || mTarget.getClass().isActor())
                return;
            const auto target = mTarget.getCellRef().getFormKey();
            auto* scripts = scriptHost(world);
            if (scripts && !target.isNull())
                if (const auto* effect = ingredientEffectDefinition(world.getStore(), mObjectEffect))
                    scripts->dispatchObjectEvent(target, "onmagiceffecthit", ESM::FormKey::dynamic("player", 1), effect->mFormKey);
            return;
        }
        const auto& other = mCaster == player ? mTarget : mCaster;
        if ((other.getType() != ESM::REC_NPC_4 && other.getType() != ESM::REC_CREA4)
            || !other.isInCell() || !other.getRefData().isEnabled() || other.getCellRef().getCount() <= 0)
            return;
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->setEnemy(other);
        using namespace Oblivion::Gamepad;
        vibrate((mTarget == player) != mReflected ? Feedback::Hit : Feedback::Strike);

        if (mCaster != player || mReflected)
            return;
        const auto key = other.getCellRef().getFormKey();
        const auto source = ESM::FormKey::dynamic("player", 1);
        auto* combat = MWMechanics::combatService(world);
        const auto* life = combat ? combat->findActorLife(key) : nullptr;
        const auto* caster = combat ? combat->findActorLife(source) : nullptr;
        const bool npc = other.getType() == ESM::REC_NPC_4;
        if (!life || life->mPhase != ESM4::ActorLifePhase::Alive
            || !caster || caster->mPhase != ESM4::ActorLifePhase::Alive
            || Game::hasCombatController(world, key).value_or(false)
            || (npc && Game::getIgnoreFriendlyHits(world, key).value_or(false))
            || combat->getNonPlayerIntegerValue(other, ESM4::AV::Confidence) <= 0)
            return;
        if (Game::executeStartCombat(world, other, player) && Game::isCombatTarget(world, key, source).value_or(false))
        {
            if (npc)
                recordOblivionProvocation(world, other);
            Log(Debug::Info) << "M16 hostile spell response: actor=" << key.serialize() << " target=" << source.serialize();
        }
    }

    void World::Game::updateMagicProjectiles(World& gameWorld, float duration)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot(gameWorld) || !MWMechanics::combatService(gameWorld)
            || !gameWorld.mPhysics || !gameWorld.mWorldScene || !gameWorld.mProjectileManager) return;
        if (!std::isfinite(duration) || duration < 0) throw std::invalid_argument("invalid native magic frame");
        if (duration > 0)
        {
            if (!gameWorld.mRuntime->mStorage->mReferenceEffects)
                gameWorld.mRuntime->mStorage->mReferenceEffects = std::make_unique<OblivionReferenceEffectIndex>();
            const auto recipients = gameWorld.mRuntime->mStorage->mReferenceEffects->charm(*activeSnapshot(gameWorld));
            for (const auto& key : recipients)
            {
                auto* reference = MWWorld::Game::findSavedReference(gameWorld, key);
                bool active = false;
                if (reference)
                {
                    const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
                    for (auto effect : readOblivionCharms(*reference))
                    {
                        const auto prefix = std::string(sCharmPrefix) + effect.mSource.serialize();
                        effect.mElapsed += duration;
                        if (effect.mElapsed >= charmDuration(gameWorld.mStore, effect.mSource)
                            || (life && life->mPhase != ESM4::ActorLifePhase::Alive))
                        {
                            reference->mCustomState.erase(prefix + ".elapsed");
                            reference->mCustomState.erase(prefix + ".magnitude");
                            Log(Debug::Info) << "M16 Charm expired: target=" << key.serialize();
                            continue;
                        }
                        reference->mCustomState.at(prefix + ".elapsed") = double(effect.mElapsed);
                        active = true;
                    }
                }
                if (!active) gameWorld.mRuntime->mStorage->mReferenceEffects->forgetCharm(key);
            }
            const auto demoralized = gameWorld.mRuntime->mStorage->mReferenceEffects->demoralized(*activeSnapshot(gameWorld));
            for (const auto& key : demoralized)
            {
                auto* reference = MWWorld::Game::findSavedReference(gameWorld, key);
                const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
                if (reference)
                {
                    auto& values = reference->mCustomState;
                    auto it = values.lower_bound(sDemoralizedPrefix);
                    while (it != values.end() && it->first.starts_with(sDemoralizedPrefix))
                    {
                        auto& remaining = std::get<double>(it->second);
                        remaining -= duration;
                        if (remaining <= 0 || (life && life->mPhase != ESM4::ActorLifePhase::Alive))
                            it = values.erase(it);
                        else
                            ++it;
                    }
                }
                if (!reference || !hasDemoralize(*reference))
                    gameWorld.mRuntime->mStorage->mReferenceEffects->forgetDemoralized(key);
            }
        }
        auto& projectiles = activeSnapshot(gameWorld)->mNativeMagicProjectiles;
        if (projectiles.empty() || duration == 0)
        {
            Oblivion::syncMagic(*gameWorld.mProjectileManager, projectiles);
            return;
        }
        const auto player = gameWorld.getPlayerPtr();
        const auto settings = magicSettings(gameWorld.mStore);
        const auto actorKey = [&](const Ptr& actor) {
            return actor == player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        };
        const auto actorValue = [&](const Ptr& actor, std::uint8_t value) {
            return actor == player ? MWMechanics::combatService(gameWorld)->getPlayerValue(value)
                                   : MWMechanics::combatService(gameWorld)->getNonPlayerValue(actor, value);
        };
        const auto reflects = [&](const Ptr& recipient, const Ptr& caster, const ESM::FormKey& source) {
            if (caster.isEmpty() || caster == recipient || !caster.getClass().isActor()
                || caster.getClass().getCreatureStats(caster).isDead())
                return false;
            const float chance = actorValue(recipient, ESM4::AV::SpellReflectChance);
            if (chance <= 0)
                return false;
            const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(source);
            if (spell && spell->mData && (spell->mData->mFlags & sDisallowAbsorbReflect))
                return false;
            if (static_cast<float>(
                    MWMechanics::combatService(gameWorld)->drawNativeRandom() % ESM4::RandomDraw::PercentileCount)
                >= chance)
                return false;
            Log(Debug::Info) << "TES4 reflected spell: spell=" << source.serialize()
                << " reflector=" << actorKey(recipient).serialize() << " caster=" << actorKey(caster).serialize();
            return true;
        };
        const auto absorbs = [&](const Ptr& recipient, const ESM::FormKey& source) {
            const float chance = actorValue(recipient, ESM4::AV::SpellAbsorbChance);
            if (chance <= 0)
                return false;
            float magicka = 0.f;
            if (const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(source); spell && spell->mData)
            {
                if (spell->mData->mFlags & sDisallowAbsorbReflect)
                    return false;
                magicka = static_cast<float>(spell->mData->mCost);
            }
            else
            {
                const auto* enchantment = gameWorld.mStore.get<ESM4::Enchantment>().search(source);
                if (const auto* scroll = gameWorld.mStore.get<ESM4::Book>().search(source))
                    enchantment = gameWorld.mStore.get<ESM4::Enchantment>().search(scroll->mEnchantment);
                if (!enchantment || !enchantment->mData)
                    return false;
                magicka = static_cast<float>(enchantment->mData->mCost);
            }
            if (static_cast<float>(
                    MWMechanics::combatService(gameWorld)->drawNativeRandom() % ESM4::RandomDraw::PercentileCount)
                >= chance)
                return false;
            if (magicka > 0.f)
            {
                if (recipient == player)
                    MWMechanics::combatService(gameWorld)->changePlayerValue(*gameWorld.mPlayer, ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, magicka,
                        resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
                else
                    MWMechanics::combatService(gameWorld)->changeNonPlayerValue(recipient, ESM4::AV::Magicka, ESM4::ActorValueModifier::Damage, magicka);
            }
            Log(Debug::Info) << "TES4 absorbed spell: spell=" << source.serialize()
                << " recipient=" << actorKey(recipient).serialize() << " magicka=" << magicka;
            return true;
        };
        const auto projectileDamage = [&](const ESM4::MagicProjectileState& projectile, const Ptr& recipient,
                                          const Ptr& attacker) {
            const auto resistance = projectileDamageResistance(projectile.mEffectCode);
            if (resistance < 0)
                throw std::logic_error("native projectile has no damage resistance rule");
            const float elementScale = resistance == ESM4::AV::ResistMagic ? 1.f
                : ESM4::resistanceMultiplier(actorValue(recipient, static_cast<std::uint8_t>(resistance)));
            const float damage = projectile.mMagnitude * elementScale
                * ESM4::resistanceMultiplier(actorValue(recipient, ESM4::AV::ResistMagic));
            const bool recipientIsPlayer = recipient == player;
            const auto role = recipientIsPlayer ? ESM4::PlayerDamageRole::Victim
                : attacker == player ? ESM4::PlayerDamageRole::Attacker : ESM4::PlayerDamageRole::Unaffected;
            return ESM4::difficultyDamage(damage,
                MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                ESM4::buildDifficultyDamageMultiplier(settings), role);
        };
        const auto applyProjectileDamage = [&](const ESM4::MagicProjectileState& projectile, const Ptr& recipient,
                                              const Ptr& attacker, const ESM::FormKey& damageSource) {
            const float adjusted = projectileDamage(projectile, recipient, attacker);
            const bool recipientIsPlayer = recipient == player;
            auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(recipient, recipientIsPlayer ? gameWorld.mPlayer.get() : nullptr);
            MWWorld::Game::adoptActorLife(gameWorld, recipient);
            const auto recovery = resolveOblivionEssentialRecoverySettings(gameWorld.mStore);
            const bool essential = recipient.getClass().isEssential(recipient);
            if (recipientIsPlayer)
                MWMechanics::combatService(gameWorld)->changePlayerHealth(*gameWorld.mPlayer, -adjusted, damageSource, essential, recovery,
                    resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore), gameWorld.getGodModeState());
            else
                MWMechanics::combatService(gameWorld)->changeNonPlayerHealth(recipient, -adjusted, damageSource, essential, recovery);
            adoption.commit();
            return adjusted;
        };
        std::size_t destructionUses = 0;
        std::size_t alterationUses = 0;
        struct ObjectEffectHit
        {
            ESM::FormKey mTarget;
            ESM::FormKey mCaster;
            ESM::FormKey mEffect;
        };
        std::vector<ObjectEffectHit> objectEffectHits;
        std::vector<OblivionMagicHit> hostileHits;
        for (auto it = projectiles.begin(); it != projectiles.end();)
        {
            auto& projectile = it->second;
            const bool active = std::any_of(gameWorld.mWorldScene->getActiveCells().begin(), gameWorld.mWorldScene->getActiveCells().end(),
                [&](const auto* cell) { return cell->getCell()->isEsm4()
                    && cell->getCell()->getEsm4().mFormKey == projectile.mCell; });
            if (!active) { it = projectiles.erase(it); continue; }
            const osg::Vec3f from(projectile.mPosition[0], projectile.mPosition[1], projectile.mPosition[2]);
            const auto caster = projectile.mCaster == ESM::FormKey::dynamic("player", 1) ? player
                : MWMechanics::packageService(gameWorld) ? MWMechanics::packageService(gameWorld)->resolveReference(projectile.mCaster) : Ptr();
            const bool execution = !projectile.mTarget.isNull();
            const bool scripted = projectile.mEffectCode == ESM::fourCC("SEFF");
            const bool staffScript = scripted && projectile.mCaster == ESM::FormKey::dynamic("player", 1);
            if ((scripted && !staffScript) || execution)
            {
                // These scripted scenes name their recipient explicitly. Keep
                // the visual flight aimed at that actor as the scene runs.
                const auto recipient = execution && MWMechanics::packageService(gameWorld) ? MWMechanics::packageService(gameWorld)->resolveReference(projectile.mTarget) : player;
                if (recipient.isEmpty() || !recipient.isInCell() || !recipient.getCell()->getCell()->isEsm4()
                    || recipient.getCell()->getCell()->getEsm4().mFormKey != projectile.mCell
                    || !recipient.getRefData().isEnabled() || recipient.getClass().getCreatureStats(recipient).isDead())
                {
                    it = projectiles.erase(it);
                    continue;
                }
                auto direction = recipient.getRefData().getPosition().asVec3() - from;
                direction.z() += gameWorld.mPhysics->getRenderingHalfExtents(recipient).z();
                const float distance = direction.normalize();
                const osg::Vec3f velocity(
                    projectile.mVelocity[0], projectile.mVelocity[1], projectile.mVelocity[2]);
                const float speed = velocity.length();
                const float remaining = projectile.mMaximumDistance - projectile.mDistance;
                if (distance <= std::min(speed * duration, remaining))
                {
                    const auto serial = it->first;
                    if (execution)
                    {
                        const auto target = projectile.mTarget;
                        const auto source = projectile.mSource;
                        const float damage = applyProjectileDamage(projectile, recipient, caster, projectile.mCaster);
                        it = projectiles.erase(it);
                        if (!recipient.getClass().getCreatureStats(recipient).isDead())
                            if (auto* state = MWWorld::Game::findSavedReference(gameWorld, target))
                                gameWorld.runtimeStorage()->mSnapshots.recordScriptHit(*state, source);
                        Log(Debug::Info) << "TES4 execution shock impact: id=" << serial
                                         << " target=" << target.serialize() << " damage=" << damage;
                        continue;
                    }
                    const auto spellKey = projectile.mSource;
                    it = projectiles.erase(it);
                    const auto* spell = gameWorld.mStore.search<ESM4::Spell>(spellKey);
                    const bool applied = scriptHost(gameWorld) && spell
                        && resolveOblivionScriptedUtilitySpell(gameWorld.mStore, *spell).has_value();
                    if (applied)
                        scriptHost(gameWorld)->dispatchEffect(
                            spell->mEffects.front().mScriptEffect->mScript, "scripteffectstart", player, caster);
                    Log(Debug::Info) << "TES4 scripted spell impact: id=" << serial
                                     << " spell=" << spellKey.serialize() << " applied=" << applied;
                }
                else if (speed * duration >= remaining)
                    it = projectiles.erase(it);
                else
                {
                    projectile.mVelocity = {direction.x() * speed, direction.y() * speed, direction.z() * speed};
                    projectile = ESM4::advanceMagicProjectile(projectile, duration);
                    ++it;
                }
                continue;
            }

            auto next = ESM4::advanceMagicProjectile(projectile, duration);
            const osg::Vec3f to(next.mPosition[0], next.mPosition[1], next.mPosition[2]);
            const auto hit = gameWorld.mPhysics->castRay(from, to, caster.isEmpty() ? std::vector<ConstPtr>{} : std::vector<ConstPtr>{caster},
                {}, Oblivion::ProjectileRayMask, MWPhysics::CollisionType_Projectile);
            if (projectile.mEffectCode == ESM::fourCC("STRP") && hit.mHit)
            {
                const auto flight = projectile;
                it = projectiles.erase(it);
                if (const auto* staff = gameWorld.mStore.search<ESM4::Enchantment>(flight.mSource))
                    deliverSpell(gameWorld, flight.mSource, staff->mEffects, ESM4::SpellEffect::Target,
                        flight.mCell, hit.mHitPos, hit.mHitObject, 1.f, ESM4::MagicOrigin::Strike);
                continue;
            }
            if (projectile.mEffectCode == ESM4::SpellProjectile && hit.mHit)
            {
                const auto flight = projectile;
                it = projectiles.erase(it);
                if (const auto spell = resolveAltarCast(gameWorld, flight.mSource, false))
                    deliverSpell(gameWorld, flight.mSource, spell->mEffects, ESM4::SpellEffect::Target,
                        flight.mCell, hit.mHitPos, hit.mHitObject, flight.mMagnitude,
                        spell->mScroll ? ESM4::MagicOrigin::Scroll : ESM4::MagicOrigin::Spell, &hostileHits);
                Log(Debug::Info) << "Oblivion design impact: spell=" << flight.mSource.serialize()
                                 << " actor=" << (!hit.mHitObject.isEmpty() && hit.mHitObject.getClass().isActor());
                continue;
            }
            if (projectile.mEffectCode == ESM::fourCC("REHE") && hit.mHit)
            {
                const auto flight = projectile;
                it = projectiles.erase(it);
                const auto* spell = gameWorld.mStore.search<ESM4::Spell>(flight.mSource);
                if (!spell || spell->mEffects.empty()) continue;
                const auto area = spell->mEffects.front().mArea;
                const auto amounts = resolveInstantRestoration(gameWorld.mStore, spell->mEffects, ESM4::SpellEffect::Target, area);
                if (!amounts) continue;
                auto* combat = MWMechanics::combatService(gameWorld);
                const auto baseSettings = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
                for (const auto& recipient : areaRecipients(gameWorld.mStore, flight.mCell, hit.mHitPos,
                         gameWorld.feetToGameUnits(static_cast<float>(area)), hit.mHitObject, caster))
                {
                    auto* owner = recipient == player ? gameWorld.mPlayer.get() : nullptr;
                    auto adoption = combat->guardLifeAdoption(recipient, owner);
                    MWWorld::Game::adoptActorLife(gameWorld, recipient);
                    if (combat->restorePotionResources(recipient, owner, *amounts, baseSettings))
                    {
                        adoption.commit();
                        Log(Debug::Info) << "TES4 restoration impact: spell=" << flight.mSource.serialize()
                                         << " target=" << actorKey(recipient).serialize();
                    }
                }
                continue;
            }
            if (staffScript && hit.mHit)
            {
                const auto serial = it->first;
                const auto cell = projectile.mCell;
                const auto& target = hit.mHitObject;
                const auto* enchantment = gameWorld.mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                it = projectiles.erase(it);
                auto* scripts = scriptHost(gameWorld);
                if (!enchantment || !scripts || caster != player)
                    continue;
                if (const auto* effect = resolveOblivionVoiceOfSheogorath(*enchantment))
                {
                    for (const auto& recipient : areaRecipients(gameWorld.mStore, cell, hit.mHitPos,
                             gameWorld.feetToGameUnits(static_cast<float>(effect->mArea)), hit.mHitObject, caster))
                        if (recipient != player && scripts->dispatchVoiceOfSheogorath(enchantment->mFormKey, *effect, recipient))
                            Log(Debug::Info) << "TES4 Voice of Sheogorath impact: id=" << serial
                                             << " target=" << actorKey(recipient).serialize();
                }
                else if (const auto* instant = resolveOblivionInstantScriptedStaff(*enchantment);
                    instant && !target.isEmpty() && target != caster && target.getClass().isActor()
                    && !target.getClass().getCreatureStats(target).isDead())
                {
                    const bool reflected = reflects(target, caster, enchantment->mFormKey);
                    if (reflected || !absorbs(target, enchantment->mFormKey))
                    {
                        const auto recipient = reflected ? caster : target;
                        if (scripts->dispatchInstantStaffEffect(instant->mScriptEffect->mScript, recipient,
                                reflected ? target : caster))
                        {
                            hostileHits.push_back({caster, target, reflected});
                            Log(Debug::Info) << "TES4 instant staff impact: id=" << serial
                                             << " target=" << actorKey(recipient).serialize();
                        }
                    }
                }
                continue;
            }
            if (projectile.mEffectCode == ESM::fourCC("FOHE") && hit.mHit)
            {
                const auto serial = it->first;
                const auto flight = projectile;
                it = projectiles.erase(it);
                const auto* spell = gameWorld.mStore.search<ESM4::Spell>(flight.mSource);
                const auto* script = spell ? resolveOblivionXeddefenEmbraceScript(*spell) : nullptr;
                if (!script)
                    continue;
                const auto& fortify = spell->mEffects.front();
                const ESM4::RuntimeFortifyEffect effect{
                    flight.mSource, 8, flight.mMagnitude, static_cast<float>(fortify.mDuration)};
                for (const auto& recipient : areaRecipients(gameWorld.mStore, flight.mCell, hit.mHitPos,
                         gameWorld.feetToGameUnits(static_cast<float>(fortify.mArea)), hit.mHitObject, caster))
                {
                    const auto key = actorKey(recipient);
                    const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
                    if (!life || life->mPhase != ESM4::ActorLifePhase::Alive)
                        continue;
                    if (recipient == player)
                        MWMechanics::combatService(gameWorld)->applyPlayerBlessing(*gameWorld.mPlayer, std::span(&effect, 1), {}, {},
                            resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore), gameWorld.getGodModeState());
                    else
                        MWMechanics::combatService(gameWorld)->applyNonPlayerFortify(recipient, effect);
                    if (scriptHost(gameWorld))
                        scriptHost(gameWorld)->dispatchTimedEffect(flight.mSource, flight.mCaster, *script, recipient);
                    Log(Debug::Info) << "TES4 Jyggalag's Embrace impact: id=" << serial
                                     << " target=" << key.serialize() << " health=" << effect.mMagnitude;
                }
                continue;
            }
            const ESM4::Enchantment* timedShock = nullptr;
            const ESM4::SpellEffect* areaEffect = nullptr;
            const bool environmental = !caster.isEmpty() && caster.getType() == ESM::REC_ACTI4;
            if (environmental)
            {
                if (const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(projectile.mSource))
                    areaEffect = instantEnvironmentalArea(*spell);
            }
            else if (const auto* enchantment = gameWorld.mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                enchantment && enchantment->mEffects.size() == 1 && enchantment->mEffects.front().mArea
                && projectileDamageResistance(projectile.mEffectCode) >= 0)
                areaEffect = &enchantment->mEffects.front();
            else if (enchantment && isTimedShockStaff(*enchantment))
            {
                timedShock = enchantment;
                areaEffect = &enchantment->mEffects.front();
            }

            // An activator can aim at a marker without a collision shape.
            // In that case the authored endpoint is the center of the area.
            if (areaEffect && (hit.mHit || (environmental && next.mDistance >= next.mMaximumDistance)))
            {
                const auto serial = it->first;
                const auto recipients = areaRecipients(gameWorld.mStore, projectile.mCell, hit.mHit ? hit.mHitPos : to,
                    gameWorld.feetToGameUnits(static_cast<float>(areaEffect->mArea)), hit.mHitObject, caster);
                const auto flight = projectile;
                it = projectiles.erase(it);
                for (const auto& recipient : recipients)
                {
                    const bool reflected = reflects(recipient, caster, flight.mSource);
                    if (!reflected && absorbs(recipient, flight.mSource))
                        continue;
                    const auto& affected = reflected ? caster : recipient;
                    const auto& attacker = reflected ? recipient : caster;
                    const auto damageSource = reflected ? actorKey(recipient) : flight.mCaster;
                    if (timedShock)
                    {
                        const bool isPlayer = affected == player;
                        if (isPlayer && gameWorld.getGodModeState())
                            continue;
                        // Resolve damage before this hit changes Resist Shock. Subsequent hits
                        // refresh the two timers independently for each caster and recipient.
                        const float rate = projectileDamage(flight, affected, attacker);
                        const auto& weakness = timedShock->mEffects.back();
                        const float amount = weakness.mMagnitude
                            * ESM4::resistanceMultiplier(actorValue(affected, ESM4::AV::ResistMagic));
                        if (amount <= 0)
                            continue;
                        auto* combat = MWMechanics::combatService(gameWorld);
                        auto adoption = combat->guardLifeAdoption(affected, isPlayer ? gameWorld.mPlayer.get() : nullptr);
                        MWWorld::Game::adoptActorLife(gameWorld, affected);
                        const auto* current = combat->findActorValues(actorKey(affected));
                        if (!current)
                            throw std::logic_error("timed shock recipient has no native actor values");
                        auto values = *current;
                        if (rate > 0)
                            MWMechanics::CombatDetail::applyTimedEnchantmentModifier(values,
                                {flight.mSource, damageSource, ESM4::AV::Health, -rate, static_cast<float>(areaEffect->mDuration)});
                        MWMechanics::CombatDetail::applyTimedEnchantmentModifier(values,
                            {flight.mSource, damageSource, static_cast<std::uint8_t>(weakness.mActorValue), -amount, static_cast<float>(weakness.mDuration)});
                        if (isPlayer)
                            combat->publishPlayerValues(*gameWorld.mPlayer, std::move(values),
                                resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
                        else
                            combat->publishNonPlayerValues(affected, std::move(values));
                        adoption.commit();
                        hostileHits.push_back({caster, recipient, reflected});
                        if (attacker == player && !reflected)
                            MWWorld::Game::recordPlayerFactionOffense(gameWorld, actorKey(affected), ESM4::FactionFlag::PlayerAttack);
                        Log(Debug::Info) << "TES4 timed shock impact: id=" << serial << " target="
                            << actorKey(affected).serialize() << " rate=" << rate << " weakness=" << amount;
                        continue;
                    }
                    const float damage = applyProjectileDamage(flight, affected, attacker, damageSource);
                    if (damage > 0)
                        hostileHits.push_back({caster, recipient, reflected});
                    if (damage > 0 && attacker == player && !reflected && affected != player
                        && !affected.getClass().getCreatureStats(affected).isDead())
                        MWWorld::Game::recordPlayerFactionOffense(gameWorld, affected.getCellRef().getFormKey(), ESM4::FactionFlag::PlayerAttack);
                    Log(Debug::Info) << (environmental ? "TES4 environmental area impact: id=" : "TES4 area staff impact: id=")
                        << serial << " target=" << actorKey(affected).serialize() << " damage=" << damage;
                }
                continue;
            }
            if (hit.mHit)
            {
                if (projectile.mEffectCode == ESM::fourCC("DEMO"))
                {
                    const auto flight = projectile;
                    it = projectiles.erase(it);
                    const auto* spell = gameWorld.mStore.search<ESM4::Spell>(flight.mSource);
                    if (caster != player || !spell || !resolveOblivionDementiaBlessing(gameWorld.mStore, *spell))
                        continue;
                    for (const auto& recipient : areaRecipients(gameWorld.mStore, flight.mCell, hit.mHitPos,
                             gameWorld.feetToGameUnits(spell->mEffects.front().mArea), hit.mHitObject, caster))
                    {
                        if (recipient.getType() != ESM::REC_NPC_4
                            && (recipient.getType() != ESM::REC_CREA4
                                || recipient.get<ESM4::Creature>()->mBase->mData.creatureType == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Undead)))
                            continue;
                        const auto key = recipient.getCellRef().getFormKey();
                        if (!MWMechanics::combatService(gameWorld)->findActorValues(key)
                            || reflects(recipient, caster, flight.mSource) || absorbs(recipient, flight.mSource))
                            continue;
                        const float effectiveness = ESM4::nativeEffectResistanceMultiplier(
                            MWMechanics::combatService(gameWorld)->getNonPlayerValue(recipient, ESM4::AV::ResistMagic), 0);
                        // Authored magnitude 50 reaches level 12 at full effectiveness.
                        constexpr float levelsPerMagnitude = 0.25f;
                        const float levelLimit = flight.mMagnitude * effectiveness * levelsPerMagnitude;
                        if (recipient.getClass().getCreatureStats(recipient).getLevel() > levelLimit)
                            continue;
                        auto* saved = MWWorld::Game::findSavedReference(gameWorld, key);
                        if (!saved)
                        {
                            const auto live = MWWorld::Game::captureRuntimeState(gameWorld);
                            const auto owner = std::ranges::find(live.mReferences, key, &ESM4::RuntimeReferenceState::mKey);
                            if (owner == live.mReferences.end())
                                continue;
                            activeSnapshot(gameWorld)->mReferences.push_back(*owner);
                            saved = &activeSnapshot(gameWorld)->mReferences.back();
                        }
                        saved->mCustomState.insert_or_assign(
                            std::string(sDemoralizedPrefix) + flight.mSource.serialize(),
                            double(spell->mEffects.front().mDuration));
                        gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
                        Log(Debug::Info) << "M16 Blessing of Dementia applied: target=" << key.serialize();
                    }
                    continue;
                }
                const auto serial = it->first;
                if (scriptHost(gameWorld) && !hit.mHitObject.isEmpty() && !hit.mHitObject.getClass().isActor())
                {
                    const auto target = hit.mHitObject.getCellRef().getFormKey();
                    if (!target.isNull())
                        if (const auto* effect = ingredientEffectDefinition(gameWorld.mStore, projectile.mEffectCode))
                            objectEffectHits.push_back({target, projectile.mCaster, effect->mFormKey});
                }
                if (projectile.mEffectCode == ESM::fourCC("CHML") || projectile.mEffectCode == ESM::fourCC("DSPL"))
                {
                    const auto cast = projectile;
                    it = projectiles.erase(it);
                    const auto* spell = gameWorld.mStore.search<ESM4::Spell>(cast.mSource);
                    if (!spell || !resolveOblivionScriptedUtilitySpell(gameWorld.mStore, *spell))
                        continue;
                    const auto& effect = spell->mEffects.front();
                    const auto* definition = ingredientEffectDefinition(gameWorld.mStore, cast.mEffectCode);
                    const bool dispel = cast.mEffectCode == ESM::fourCC("DSPL");
                    for (const auto& target : areaRecipients(gameWorld.mStore, cast.mCell, hit.mHitPos,
                             gameWorld.feetToGameUnits(static_cast<float>(effect.mArea)), hit.mHitObject, caster))
                    {
                        if (target.getType() != ESM::REC_NPC_4)
                            continue;
                        const auto key = target.getCellRef().getFormKey();
                        const auto* current = MWMechanics::combatService(gameWorld)->findActorValues(key);
                        if (!current)
                            continue;
                        auto values = *current;
                        auto& chameleon = values.mSpellChameleon;
                        float delta = 0;
                        if (dispel)
                        {
                            const float strength = cast.mMagnitude * ESM4::nativeEffectResistanceMultiplier(
                                MWMechanics::combatService(gameWorld)->getNonPlayerValue(target, ESM4::AV::ResistMagic), 0);
                            std::erase_if(chameleon, [&](const auto& applied) {
                                const auto* active = gameWorld.mStore.search<ESM4::Spell>(applied.mSpell);
                                if (!active || !active->mData || strength <= 0 || active->mData->mCost > strength)
                                    return false;
                                delta -= applied.mMagnitude;
                                return true;
                            });
                        }
                        else
                        {
                            const auto existing = std::ranges::find(
                                chameleon, cast.mSource, &ESM4::RuntimeTimedSpellMagnitude::mSpell);
                            delta = cast.mMagnitude;
                            const ESM4::RuntimeTimedSpellMagnitude applied{
                                cast.mSource, cast.mMagnitude, static_cast<float>(effect.mDuration)};
                            if (existing == chameleon.end())
                                chameleon.push_back(applied);
                            else
                            {
                                delta -= existing->mMagnitude;
                                *existing = applied;
                            }
                        }
                        if (delta)
                            values.mValues[ESM4::AV::Chameleon] = ESM4::changeActorValueModifier(
                                values.mValues[ESM4::AV::Chameleon], values.mOwner, ESM4::AV::Chameleon, ESM4::ActorValueModifier::Maximum, delta);
                        MWMechanics::combatService(gameWorld)->publishNonPlayerValues(target, std::move(values));
                        Log(Debug::Info) << "TES4 scripted utility impact: spell=" << cast.mSource.serialize()
                                         << " target=" << key.serialize() << " chameleon_delta=" << delta;
                        if (scriptHost(gameWorld) && definition)
                            scriptHost(gameWorld)->dispatchObjectEvent(
                                key, "onmagiceffecthit", cast.mCaster, definition->mFormKey);
                    }
                    continue;
                }
                float appliedDamage = 0;
                bool trainDestruction = false;
                std::optional<std::pair<ESM::FormKey, float>> appliedCharm;
                auto target = hit.mHitObject;
                const auto* spell = projectile.mEffectCode == ESM::fourCC("FIDG")
                    ? gameWorld.mStore.get<ESM4::Spell>().search(projectile.mSource) : nullptr;
                const auto fire = spell ? areaFire(*spell) : std::nullopt;
                const auto* fireball = spell && caster == player ? weakFireballEffect(*spell) : nullptr;
                const auto* furySpell = caster == player
                    ? gameWorld.mStore.get<ESM4::Spell>().search(projectile.mSource) : nullptr;
                const auto fury = furySpell ? resolveWizardsFury(gameWorld.mStore, *furySpell) : std::nullopt;
                if (projectile.mEffectCode == ESM::fourCC("OPEN"))
                {
                    if (applyOpenEffect(gameWorld, target, projectile.mMagnitude)
                        && gameWorld.mStore.search<ESM4::Spell>(projectile.mSource))
                        ++alterationUses;
                }
                else if (fury)
                {
                    const auto flight = projectile;
                    if (target.isEmpty() || !target.getClass().isActor()
                        || target.getClass().getCreatureStats(target).isDead())
                    {
                        it = projectiles.erase(it);
                        continue;
                    }
                    const auto value = [&](std::uint8_t index) {
                        return MWMechanics::combatService(gameWorld)->getNonPlayerValue(target, index);
                    };
                    if (value(ESM4::AV::SpellAbsorbChance) != 0 || value(ESM4::AV::SpellReflectChance) != 0)
                    {
                        it = projectiles.erase(it);
                        throw std::runtime_error("native projectile absorption and reflection are not implemented");
                    }
                    const float scale = ESM4::difficultyDamage(flight.mMagnitude / fury->mShock.mMagnitude
                            * ESM4::resistanceMultiplier(value(ESM4::AV::ResistMagic)),
                        MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                        ESM4::buildDifficultyDamageMultiplier(settings), ESM4::PlayerDamageRole::Attacker);
                    const auto resistanceScale = [&](std::uint8_t index) {
                        return scale * ESM4::resistanceMultiplier(value(index));
                    };
                    const float frost = fury->mFrost.mMagnitude * resistanceScale(fury->mFrost.mResistanceActorValue);
                    const float shock = fury->mShock.mMagnitude * resistanceScale(fury->mShock.mResistanceActorValue);
                    const float fireScale = resistanceScale(ESM4::AV::ResistFire);
                    const auto key = target.getCellRef().getFormKey();
                    auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(target);
                    MWWorld::Game::adoptActorLife(gameWorld, target);
                    std::optional<ESM4::RuntimeReferenceState> owner;
                    if (fireScale > 0)
                    {
                        owner = fireEffectOwner(gameWorld, *activeSnapshot(gameWorld), flight.mCaster);
                        OblivionEnvironmentalFire burn{flight.mSource, static_cast<float>(fury->mFire.mMagnitude),
                            static_cast<float>(fury->mFire.mDuration), 0};
                        if (auto pending = readOblivionEnvironmentalFire(*owner); pending && pending->mSpell == burn.mSpell)
                            burn.mTargets = std::move(pending->mTargets);
                        burn.mTargets.insert_or_assign(key, OblivionEnvironmentalFire::Target{fireScale});
                        writeOblivionEnvironmentalFire(*owner, burn);
                    }
                    const auto recovery = resolveOblivionEssentialRecoverySettings(gameWorld.mStore);
                    if (frost + shock > 0)
                        MWMechanics::combatService(gameWorld)->changeNonPlayerHealth(target, -(frost + shock), flight.mCaster,
                            target.getClass().isEssential(target), recovery);
                    adoption.commit();
                    it = projectiles.erase(it);
                    if (owner && !target.getClass().getCreatureStats(target).isDead())
                    {
                        MWWorld::Game::findSavedReference(gameWorld, flight.mCaster)->mCustomState.swap(owner->mCustomState);
                        if (gameWorld.mRuntime->mStorage->mReferenceEffects) gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
                    }
                    if (frost + shock > 0 || fireScale > 0)
                    {
                        hostileHits.push_back({caster, target});
                        if (caster == player && !target.getClass().getCreatureStats(target).isDead())
                            MWWorld::Game::recordPlayerFactionOffense(gameWorld, key, ESM4::FactionFlag::PlayerAttack);
                        ++destructionUses;
                    }
                    Log(Debug::Info) << "TES4 Wizard's Fury impact: target=" << key.serialize()
                        << " frost=" << frost << " shock=" << shock
                        << " fire_per_second=" << fury->mFire.mMagnitude * fireScale
                        << " fire_duration=" << fury->mFire.mDuration;
                    continue;
                }
                else if (fireball)
                {
                    const auto flight = projectile;
                    const auto recipients = areaRecipients(gameWorld.mStore, flight.mCell, hit.mHitPos,
                        gameWorld.feetToGameUnits(static_cast<float>(fireball->mArea)), target, caster);
                    it = projectiles.erase(it);
                    const auto hasUnsupportedProtection = [&](const Ptr& recipient) {
                        return MWMechanics::combatService(gameWorld)->getNonPlayerValue(recipient, ESM4::AV::SpellAbsorbChance) != 0
                            || MWMechanics::combatService(gameWorld)->getNonPlayerValue(recipient, ESM4::AV::SpellReflectChance) != 0;
                    };
                    if (std::ranges::any_of(recipients, hasUnsupportedProtection))
                        throw std::runtime_error("native projectile absorption and reflection are not implemented");
                    bool applied = false;
                    for (const auto& recipient : recipients)
                    {
                        const auto key = recipient.getCellRef().getFormKey();
                        const float scale = ESM4::difficultyDamage(
                            ESM4::resistanceMultiplier(MWMechanics::combatService(gameWorld)->getNonPlayerValue(
                                recipient, ESM4::AV::ResistFire))
                                * ESM4::resistanceMultiplier(MWMechanics::combatService(gameWorld)->getNonPlayerValue(
                                    recipient, ESM4::AV::ResistMagic))
                                * flight.mMagnitude / static_cast<float>(fireball->mMagnitude),
                            MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                            ESM4::buildDifficultyDamageMultiplier(settings), ESM4::PlayerDamageRole::Attacker);
                        if (scale <= 0) continue;
                        OblivionEnvironmentalFire burn{flight.mSource, static_cast<float>(fireball->mMagnitude),
                            static_cast<float>(fireball->mDuration), 0.f, {{key, {scale}}}};
                        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(recipient);
                        MWWorld::Game::adoptActorLife(gameWorld, recipient);
                        writeOblivionEnvironmentalFire(fireEffectOwner(gameWorld, *activeSnapshot(gameWorld), key), burn);
                        adoption.commit();
                        hostileHits.push_back({caster, recipient});
                        if (caster == player)
                            MWWorld::Game::recordPlayerFactionOffense(gameWorld, key, ESM4::FactionFlag::PlayerAttack);
                        if (gameWorld.mRuntime->mStorage->mReferenceEffects) gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
                        applied = true;
                        Log(Debug::Info) << "TES4 Weak Fireball impact: target=" << key.serialize()
                            << " damage_per_second=" << burn.mMagnitude * scale << " duration=" << burn.mDuration;
                    }
                    if (applied)
                        ++destructionUses;
                    continue;
                }
                else if (fire)
                {
                    const auto flight = projectile;
                    const auto recipients = areaRecipients(gameWorld.mStore, flight.mCell, hit.mHitPos,
                        gameWorld.feetToGameUnits(static_cast<float>(fire->mImpact.mArea)), target, caster);
                    const auto playerSettings = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
                    OblivionEnvironmentalFire burn{spell->mFormKey, static_cast<float>(fire->mBurn.mMagnitude),
                        static_cast<float>(fire->mBurn.mDuration), 0};
                    // Consume contact once. Each recipient publishes its own instant wound and remaining burn.
                    it = projectiles.erase(it);
                    for (const auto& recipient : recipients)
                    {
                        const bool isPlayer = recipient == player;
                        if (isPlayer && gameWorld.getGodModeState()) continue;
                        const float resistance = isPlayer ? MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::ResistMagic)
                            : MWMechanics::combatService(gameWorld)->getNonPlayerValue(recipient, ESM4::AV::ResistMagic);
                        const auto key = isPlayer ? ESM::FormKey::dynamic("player", 1) : recipient.getCellRef().getFormKey();
                        const float resistFire = isPlayer ? MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::ResistFire)
                            : MWMechanics::combatService(gameWorld)->getNonPlayerValue(recipient, ESM4::AV::ResistFire);
                        const float scale = ESM4::difficultyDamage(ESM4::resistanceMultiplier(resistance)
                                * ESM4::resistanceMultiplier(resistFire),
                            MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                            ESM4::buildDifficultyDamageMultiplier(settings),
                            isPlayer ? ESM4::PlayerDamageRole::Victim : ESM4::PlayerDamageRole::Unaffected);
                        if (scale <= 0 || burn.mTargets.contains(key)) continue;
                        auto adoption = MWMechanics::combatService(gameWorld)->guardLifeAdoption(recipient, isPlayer ? gameWorld.mPlayer.get() : nullptr);
                        MWWorld::Game::adoptActorLife(gameWorld, recipient);
                        burn.mTargets.emplace(key, OblivionEnvironmentalFire::Target{scale});
                        auto saved = fireEffectOwner(gameWorld, *activeSnapshot(gameWorld), flight.mCaster);
                        writeOblivionEnvironmentalFire(saved, burn);
                        const float damage = flight.mMagnitude * scale;
                        const auto recovery = resolveOblivionEssentialRecoverySettings(gameWorld.mStore);
                        const bool essential = recipient.getClass().isEssential(recipient);
                        if (isPlayer)
                            MWMechanics::combatService(gameWorld)->changePlayerHealth(*gameWorld.mPlayer, -damage, flight.mCaster,
                                essential, recovery, playerSettings, gameWorld.getGodModeState());
                        else
                            MWMechanics::combatService(gameWorld)->changeNonPlayerHealth(recipient, -damage, flight.mCaster, essential, recovery);
                        adoption.commit();
                        MWWorld::Game::findSavedReference(gameWorld, flight.mCaster)->mCustomState.swap(saved.mCustomState);
                        if (gameWorld.mRuntime->mStorage->mReferenceEffects) gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
                        appliedDamage += damage;
                        if (damage > 0)
                            hostileHits.push_back({caster, recipient});
                        Log(Debug::Info) << "TES4 area fire impact: id=" << serial << " target=" << key.serialize()
                            << " damage=" << damage << " burn=" << burn.mMagnitude * scale
                            << " duration=" << burn.mDuration;
                    }
                    Log(Debug::Info) << "M16 magic projectile impact: id=" << serial
                        << " actor=" << (!target.isEmpty() && target.getClass().isActor()) << " damage=" << appliedDamage
                        << " destruction_use=0";
                    continue;
                }
                float creatureFatigueDamage = 0.f;
                if (projectile.mEffectCode == ESM::fourCC("DGFA"))
                {
                    const auto* enchantment = gameWorld.mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                    if (!enchantment || enchantment->mEffects.size() != 1)
                        throw std::logic_error("native fatigue projectile lost its staff enchantment");
                    const auto recipients = areaRecipients(gameWorld.mStore, projectile.mCell, hit.mHitPos,
                        gameWorld.feetToGameUnits(static_cast<float>(enchantment->mEffects.front().mArea)), target, caster);
                    const auto playerSettings = resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore);
                    for (const auto& recipient : recipients)
                    {
                        const bool reflected = reflects(recipient, caster, projectile.mSource);
                        const auto& affected = reflected ? caster : recipient;
                        const bool isPlayer = affected == player;
                        if (isPlayer && gameWorld.getGodModeState()) continue;
                        const float resistance = actorValue(affected, ESM4::AV::ResistMagic);
                        const float amount = projectile.mMagnitude * ESM4::resistanceMultiplier(resistance);
                        if (amount <= 0) continue;
                        if (isPlayer)
                            MWMechanics::combatService(gameWorld)->changePlayerValue(*gameWorld.mPlayer, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage,
                                -amount, playerSettings);
                        else
                            MWMechanics::combatService(gameWorld)->changeNonPlayerValue(affected, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, -amount);
                        hostileHits.push_back({caster, recipient, reflected});
                        Log(Debug::Info) << "TES4 staff fatigue impact: id=" << serial
                            << " player=" << isPlayer << " amount=" << amount;
                    }
                }
                // Elevate Magicka uses the scripted object contact above.
                // Timed Fortify Magicka on actors needs an effect owner.
                else if (projectile.mEffectCode != ESM::fourCC("FOSP")
                    && !target.isEmpty() && target.getClass().isActor()
                    && !target.getClass().getCreatureStats(target).isDead())
                {
                    const bool reflected = projectileDamageResistance(projectile.mEffectCode) >= 0
                        && reflects(target, caster, projectile.mSource);
                    if (!reflected && absorbs(target, projectile.mSource))
                    {
                        it = projectiles.erase(it);
                        continue;
                    }
                    const auto damageSource = reflected ? actorKey(target) : projectile.mCaster;
                    if (reflected)
                        target = caster;
                    const bool targetPlayer = target == player;
                    const auto value = [&](std::uint8_t av) { return actorValue(target, av); };
                    if (projectile.mEffectCode == ESM::fourCC("CHRM"))
                    {
                        const float magnitude
                            = projectile.mMagnitude * ESM4::resistanceMultiplier(value(ESM4::AV::ResistMagic));
                        if (magnitude > 0)
                        {
                            if (projectile.mCaster != ESM::FormKey::dynamic("player", 1) || targetPlayer)
                                throw std::runtime_error("unsupported native Charm caster or recipient");
                            const auto key = target.getCellRef().getFormKey();
                            auto references = prepareCharmRecipient(*activeSnapshot(gameWorld), key,
                                {projectile.mSource, projectile.mCaster, magnitude, 0},
                                [&] { return MWWorld::Game::captureRuntimeState(gameWorld); });
                            appliedCharm.emplace(key, magnitude);
                            activeSnapshot(gameWorld)->mReferences.swap(references);
                            if (gameWorld.mRuntime->mStorage->mReferenceEffects) gameWorld.mRuntime->mStorage->mReferenceEffects->invalidate();
                        }
                    }
                    else
                    {
                        // Resolve the learned-spell owner before publishing Health.
                        // Scrolls, powers and nonplayer sources do not train here.
                        const auto* source = !reflected && caster == player && !targetPlayer
                            ? gameWorld.mStore.get<ESM4::Spell>().search(projectile.mSource) : nullptr;
                        const auto* winner = source ? gameWorld.mStore.getFormKeyIndex().winner(projectile.mSource) : nullptr;
                        const bool ordinaryDestruction = source
                            && (!winner || (!winner->mDeleted && winner->mRecordType == ESM4::REC_SPEL))
                            && resolveOblivionTargetSpellDamage(gameWorld.mStore, *source).has_value();
                        const float damage = applyProjectileDamage(projectile, target,
                            reflected ? hit.mHitObject : caster, damageSource);
                        appliedDamage = damage;
                        if (damage > 0)
                            hostileHits.push_back({caster, hit.mHitObject, reflected});
                        trainDestruction = ordinaryDestruction && damage > 0;

                        const auto* casterValues = MWMechanics::combatService(gameWorld)->findActorValues(projectile.mCaster);
                        if (projectile.mEffectCode == ESM::fourCC("FRDG") && casterValues && caster != player
                            && (!targetPlayer || !gameWorld.getGodModeState())
                            && !target.getClass().getCreatureStats(target).isDead())
                        {
                            if (const auto creatureSpell = resolveOblivionCreatureCombatSpell(
                                    gameWorld.mStore, casterValues->mBase, projectile.mSource))
                                creatureFatigueDamage = creatureSpell->mFatigueDamage
                                    * ESM4::resistanceMultiplier(value(ESM4::AV::ResistMagic));
                        }
                    }
                }
                // Removal cannot throw after Health/death publication, so the
                // same contact is never retried even if a later frame fails.
                it = projectiles.erase(it);
                if (appliedDamage > 0 && caster == player && target != caster
                    && !target.getClass().getCreatureStats(target).isDead())
                    MWWorld::Game::recordPlayerFactionOffense(gameWorld, target.getCellRef().getFormKey(), ESM4::FactionFlag::PlayerAttack);
                if (creatureFatigueDamage > 0)
                {
                    if (target == player)
                        MWMechanics::combatService(gameWorld)->changePlayerValue(*gameWorld.mPlayer, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage,
                            -creatureFatigueDamage, resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore));
                    else
                        MWMechanics::combatService(gameWorld)->changeNonPlayerValue(
                            target, ESM4::AV::Fatigue, ESM4::ActorValueModifier::Damage, -creatureFatigueDamage);
                    Log(Debug::Info) << "TES4 creature spell fatigue: id=" << serial
                                     << " amount=" << creatureFatigueDamage;
                }
                if (trainDestruction) ++destructionUses;
                if (appliedCharm)
                    Log(Debug::Info) << "M16 Charm applied: target=" << appliedCharm->first.serialize()
                        << " caster=dynamic:player:0000000000000001 magnitude=" << appliedCharm->second
                        << " duration=" << charmDuration(gameWorld.mStore, next.mSource);
                Log(Debug::Info) << "M16 magic projectile impact: id=" << serial
                    << " actor=" << (!target.isEmpty() && target.getClass().isActor()) << " damage=" << appliedDamage
                    << " destruction_use=" << trainDestruction;
            }
            else if (next.mDistance >= next.mMaximumDistance) it = projectiles.erase(it);
            else { std::swap(it->second, next); ++it; }
        }
        // A script can change the world or launch another projectile. Dispatch
        // after consuming the contacts and leaving the projectile iteration.
        for (const auto& hit : hostileHits)
            hit.notify(gameWorld);
        for (const auto& hit : objectEffectHits)
            scriptHost(gameWorld)->dispatchObjectEvent(hit.mTarget, "onmagiceffecthit", hit.mCaster, hit.mEffect);
        // Every impact owner is consumed before progression or observers can
        // save. Loading a pending flight can award once; a completed hit cannot.
        for (std::size_t i = 0; i < destructionUses; ++i)
            MWWorld::Game::usePlayerSkill(gameWorld, ESM4::AV::Destruction, 1);
        for (std::size_t i = 0; i < alterationUses; ++i)
            MWWorld::Game::usePlayerSkill(gameWorld, ESM4::AV::Alteration, 1);
        Oblivion::syncMagic(*gameWorld.mProjectileManager, projectiles);
    }

    void World::Game::validateMagicProjectiles(const World& gameWorld, const ESM4::RuntimeState& state)
    {
        std::set<ESM::FormKey> activeSummons;
        bool ordinarySummon = false;
        for (const auto& reference : state.mReferences)
        {
            for (auto it = reference.mCustomState.lower_bound(sDemoralizedPrefix);
                 it != reference.mCustomState.end() && it->first.starts_with(sDemoralizedPrefix); ++it)
            {
                const auto source = it->first.substr(sDemoralizedPrefix.size());
                const auto* remaining = std::get_if<double>(&it->second);
                const auto* spell = gameWorld.mStore.search<ESM4::Spell>(ESM::FormKey::deserialize(source));
                const auto* creature = gameWorld.mStore.get<ESM4::Creature>().search(reference.mBase);
                if (!spell || !resolveOblivionDementiaBlessing(gameWorld.mStore, *spell)
                    || spell->mFormKey.serialize() != source || !remaining || !std::isfinite(*remaining)
                    || *remaining <= 0 || *remaining > spell->mEffects.front().mDuration
                    || (!gameWorld.mStore.get<ESM4::Npc>().search(reference.mBase)
                        && (!creature || creature->mData.creatureType == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Undead))))
                    throw std::invalid_argument("saved native Demoralize recipient or source no longer resolves");
            }
            if (const auto summon = readAccessionSummon(reference))
            {
                const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(summon->mSpell);
                const auto ordinary = resolvePlayerSummon(gameWorld.mStore, summon->mSpell);
                if (ordinary && ordinarySummon)
                    throw std::invalid_argument("duplicate saved player summon");
                ordinarySummon |= ordinary.has_value();
                const auto* definition = ordinary ? &ordinary->mDefinition
                    : spell ? resolveOblivionAccessionSummon(gameWorld.mStore, *spell) : nullptr;
                const auto source = reference.mCustomState.find("native.spawn.source");
                const auto* owner = source == reference.mCustomState.end() ? nullptr
                    : std::get_if<std::string>(&source->second);
                const auto requested = reference.mCustomState.find("native.spawn.requested_base");
                const auto* requestedBase = requested == reference.mCustomState.end() ? nullptr
                    : std::get_if<std::string>(&requested->second);
                // Spawn validation checks that the saved leaf was eligible at the recorded player level.
                const bool correctBase = definition
                    && summon->mRemaining <= (ordinary ? ordinary->mDuration : spell->mEffects.front().mDuration)
                    && (gameWorld.mStore.search<ESM4::LevelledCreature>(*definition->mData->mAssociatedForm)
                    ? requestedBase && *requestedBase == definition->mData->mAssociatedForm->serialize()
                        && gameWorld.mStore.search<ESM4::Creature>(reference.mBase)
                    : definition->mData->mAssociatedForm == reference.mBase);
                if (!correctBase
                    || !owner || *owner != state.mPlayer.mReference.serialize()
                    || !reference.mEnabled || reference.mDeleted || !activeSummons.insert(summon->mSpell).second)
                    throw std::invalid_argument("saved native player summon no longer resolves");
            }
            for (const auto& effect : readOblivionCharms(reference))
            {
                const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(effect.mSource);
                const auto* book = gameWorld.mStore.get<ESM4::Book>().search(effect.mSource);
                const auto* scroll = book ? resolveSingleScrollEnchantment(gameWorld.mStore, *book) : nullptr;
                const auto* source = scroll ? &scroll->mEffects.front()
                    : spell && spell->mData && spell->mEffects.size() == 1 && !(spell->mFlags & ESM4::Rec_Deleted)
                        && (spell->mData->mType == ESM4::SpellData::Spell || resolveOblivionVoiceOfEmperor(gameWorld.mStore, *spell))
                    ? &spell->mEffects.front() : nullptr;
                const auto actor = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& values) { return values.mActor == reference.mKey; });
                if (!source || !supportsCharmDelivery(gameWorld.mStore, *source)
                    || effect.mElapsed >= source->mDuration || effect.mMagnitude > source->mMagnitude
                    || actor == state.mNativeActorValues.end() || actor->mBase != reference.mBase
                    || (!gameWorld.mStore.get<ESM4::Npc>().search(reference.mBase)
                        && !gameWorld.mStore.get<ESM4::Creature>().search(reference.mBase)))
                    throw std::invalid_argument("saved native Charm recipient or source no longer resolves");
            }
        }
        const auto* scripts = scriptHost(gameWorld);
        for (const auto& actor : state.mNativeActorValues)
            for (const auto& use : actor.mUsedPowers)
            {
                const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(use.mSpell);
                if (!spell || (!supportsOblivionStarOfWest(gameWorld.mStore, *spell)
                        && !resolveOblivionVoiceOfEmperor(gameWorld.mStore, *spell) && !supportsOblivionPilgrimsGrace(gameWorld.mStore, *spell)
                        && !resolveOblivionDementiaBlessing(gameWorld.mStore, *spell)
                        && !resolveOblivionAccessionSummon(gameWorld.mStore, *spell)
                        && !(actor.mActor == state.mPlayer.mReference && resolveOblivionScriptedGreaterPower(*spell, scripts))
                        && !(supportsPlayerPowerCast(gameWorld.mStore, *spell)
                            && spell->mData->mType == ESM4::SpellData::Power)))
                    throw std::invalid_argument("saved native greater-power source no longer resolves");
            }
        for (const auto& [actor, cast] : state.mNativeSpellCasts)
        {
            if (const auto* spell = gameWorld.mStore.search<ESM4::Spell>(cast.mSpell);
                spell && actor == state.mPlayer.mReference && supportsPlayerPowerCast(gameWorld.mStore, *spell))
            {
                const auto range = std::ranges::max_element(
                    spell->mEffects, {}, &ESM4::SpellEffect::mRange)->mRange;
                const std::string group = range == ESM4::SpellEffect::Target ? "casttarget"
                    : range == ESM4::SpellEffect::Touch ? "casttouch" : "castself";
                if ((cast.mCost != 0 && cast.mCost != static_cast<float>(spell->mData->mCost))
                    || (cast.mAnimationGroup != group && cast.mAnimationGroup != "onehand" + group))
                    throw std::invalid_argument("saved player power no longer matches its source");
                if (spell->mData->mType == ESM4::SpellData::LesserPower)
                    continue;
            }
            if (const auto* spell = gameWorld.mStore.search<ESM4::Spell>(cast.mSpell);
                spell && resolveOblivionSummonHaskill(*spell))
            {
                if (actor != state.mPlayer.mReference
                    || cast.mCost != 0 || (cast.mAnimationGroup != "castself" && cast.mAnimationGroup != "onehandcastself"))
                    throw std::invalid_argument("saved Summon Haskill cast no longer resolves");
                continue;
            }
            if (const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(cast.mSpell);
                spell && spell->mData && spell->mData->mType == ESM4::SpellData::LesserPower)
            {
                if (resolveOblivionTouchRestoration(*spell))
                {
                    if (actor != ESM::FormKey::dynamic("player", 1)
                        || (cast.mAnimationGroup != "casttouch" && cast.mAnimationGroup != "onehandcasttouch"))
                        throw std::invalid_argument("saved restorative touch cast has the wrong caster or animation");
                    continue;
                }
                const auto values = std::ranges::find(state.mNativeActorValues, actor, &ESM4::RuntimeActorValues::mActor);
                const auto inputs = values == state.mNativeActorValues.end() ? std::nullopt
                    : resolveOblivionCreatureCombatSpell(gameWorld.mStore, values->mBase, cast.mSpell);
                if (!inputs || cast.mCost != inputs->mCost
                    || (cast.mAnimationGroup != "casttarget" && cast.mAnimationGroup != "casttarget_a"))
                    throw std::invalid_argument("saved creature cast no longer resolves");
            }
            if (const auto* spell = gameWorld.mStore.search<ESM4::Spell>(cast.mSpell);
                spell && supportsOblivionCaptivate(gameWorld.mStore, *spell) && actor != state.mPlayer.mReference)
                throw std::invalid_argument("saved touch Charm requires player caster");
            if (const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(cast.mSpell);
                spell && spell->mData && spell->mData->mType == ESM4::SpellData::Power)
            {
                const bool accessionSummon = resolveOblivionAccessionSummon(gameWorld.mStore, *spell);
                const bool dementiaBlessing = resolveOblivionDementiaBlessing(gameWorld.mStore, *spell).has_value();
                const bool scriptedPower = resolveOblivionScriptedGreaterPower(*spell, scripts);
                if (actor != ESM::FormKey::dynamic("player", 1) || cast.mCost != 0
                    || (!supportsOblivionStarOfWest(gameWorld.mStore, *spell)
                        && !resolveOblivionVoiceOfEmperor(gameWorld.mStore, *spell) && !supportsOblivionPilgrimsGrace(gameWorld.mStore, *spell)
                        && !accessionSummon && !dementiaBlessing && !scriptedPower
                        && !supportsPlayerPowerCast(gameWorld.mStore, *spell))
                    || (dementiaBlessing && cast.mAnimationGroup != "casttarget" && cast.mAnimationGroup != "onehandcasttarget")
                    || ((accessionSummon || scriptedPower) && cast.mAnimationGroup != "castself"
                        && cast.mAnimationGroup != "onehandcastself"))
                    throw std::invalid_argument("saved native greater-power cast no longer resolves");
                if (cast.mReleased)
                {
                    const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                        [&](const auto& entry) { return entry.mActor == actor; });
                    if (values == state.mNativeActorValues.end()
                        || std::none_of(values->mUsedPowers.begin(), values->mUsedPowers.end(),
                            [&](const auto& use) { return use.mSpell == cast.mSpell; }))
                        throw std::invalid_argument("released native power has no daily-use owner");
                }
            }
            const auto* book = gameWorld.mStore.get<ESM4::Book>().search(cast.mSpell);
            const auto* winner = gameWorld.mStore.getFormKeyIndex().winner(cast.mSpell);
            if (book || (winner && winner->mRecordType == ESM4::REC_BOOK))
                if (!book || actor != ESM::FormKey::dynamic("player", 1) || cast.mCost != 0
                    || !supportsOblivionScrollCast(gameWorld.mStore, *book))
                    throw std::invalid_argument("saved native scroll cast content no longer resolves");
        }
        for (const auto& [id, projectile] : state.mNativeMagicProjectiles)
        {
            if (projectile.mEffectCode == ESM4::SpellProjectile)
                continue; // Validated with the incoming dynamic store by validateSaveStateImpl.
            if (const auto* spell = gameWorld.mStore.search<ESM4::Spell>(projectile.mSource);
                spell && (weakFireballEffect(*spell) || resolveWizardsFury(gameWorld.mStore, *spell))
                && projectile.mCaster != ESM::FormKey::dynamic("player", 1))
                throw std::invalid_argument("saved player spell flight requires a player caster");
            std::optional<OblivionTargetDamage> damage;
            if (std::none_of(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& actor) { return actor.mActor == projectile.mCaster; }))
            {
                const auto* placement = gameWorld.mStore.get<ESM4::Reference>().search(projectile.mCaster);
                const auto* activator = placement ? gameWorld.mStore.get<ESM4::Activator>().search(placement->mBaseObj) : nullptr;
                const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(projectile.mSource);
                const auto* container = placement ? gameWorld.mStore.get<ESM4::Container>().search(placement->mBaseObj) : nullptr;
                const bool fromActivator = activator && !(activator->mFlags & ESM4::Rec_Deleted);
                const bool healing = (fromActivator || (container && !(container->mFlags & ESM4::Rec_Deleted)))
                    && projectile.mEffectCode == ESM::fourCC("REHE");
                if (spell)
                    damage = healing ? restorationBolt(gameWorld.mStore, *spell, fromActivator)
                                     : environmentalProjectile(gameWorld.mStore, *spell);
                const bool executionMarker = isSpellMarker(gameWorld.mStore, projectile.mCaster)
                    && !projectile.mTarget.isNull()
                    && std::ranges::find(state.mNativeActorValues, projectile.mTarget,
                        &ESM4::RuntimeActorValues::mActor) != state.mNativeActorValues.end();
                if (!projectile.mTarget.isNull() && !executionMarker)
                    throw std::invalid_argument("saved explicit projectile target requires a marker caster");
                if ((!healing && !executionMarker && !fromActivator) || !damage
                    || projectile.mMagnitude != damage->mMagnitude)
                    throw std::invalid_argument("saved environmental projectile source no longer resolves");
            }
            else if (const auto* spell = gameWorld.mStore.get<ESM4::Spell>().search(projectile.mSource))
            {
                damage = resolveOblivionVoiceOfEmperor(gameWorld.mStore, *spell);
                if (!damage) damage = resolveOblivionDementiaBlessing(gameWorld.mStore, *spell);
                if (!damage) damage = resolveOblivionOpenSpell(gameWorld.mStore, *spell);
                if (!damage) damage = resolveOblivionTargetSpellDamage(gameWorld.mStore, *spell);
                if (!damage && projectile.mCaster != ESM::FormKey::dynamic("player", 1))
                    damage = resolveOblivionScriptedUtilitySpell(gameWorld.mStore, *spell);
                if (!damage && spell->mData && spell->mData->mType == ESM4::SpellData::LesserPower)
                {
                    const auto values = std::ranges::find(
                        state.mNativeActorValues, projectile.mCaster, &ESM4::RuntimeActorValues::mActor);
                    if (const auto inputs = resolveOblivionCreatureCombatSpell(gameWorld.mStore, values->mBase, projectile.mSource);
                        inputs && inputs->mDamage.mMagnitude == projectile.mMagnitude)
                        damage = inputs->mDamage;
                }
            }
            else if (const auto* scroll = gameWorld.mStore.get<ESM4::Book>().search(projectile.mSource))
                damage = resolveOblivionScrollProjectile(gameWorld.mStore, *scroll);
            else if (const auto* enchantment = gameWorld.mStore.get<ESM4::Enchantment>().search(projectile.mSource);
                enchantment && !(enchantment->mFlags & ESM4::Rec_Deleted)
                && enchantment->mData && static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType) == MWWorld::OblivionEnchantmentType::Staff)
                damage = resolveStaffProjectile(gameWorld.mStore, *enchantment, scriptHost(gameWorld));
            if (projectile.mEffectCode == ESM::fourCC("SEFF")
                && ((projectile.mCaster == state.mPlayer.mReference) != bool(gameWorld.mStore.search<ESM4::Enchantment>(projectile.mSource))))
                throw std::invalid_argument("saved scripted flight has the wrong source type");
            if (projectile.mEffectCode == ESM::fourCC("CHRM"))
            {
                const auto playerKey = ESM::FormKey::dynamic("player", 1);
                const auto values = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& actor) { return actor.mActor == playerKey; });
                if (projectile.mCaster != playerKey || !damage || projectile.mMagnitude != damage->mMagnitude
                    || values == state.mNativeActorValues.end())
                    throw std::invalid_argument("saved native Charm flight has no player owner");
                if (gameWorld.mStore.search<ESM4::Spell>(projectile.mSource)
                    && std::none_of(values->mUsedPowers.begin(), values->mUsedPowers.end(),
                        [&](const auto& use) { return use.mSpell == projectile.mSource; }))
                    throw std::invalid_argument("saved native Charm power flight has no daily-use owner");
            }
            if (projectile.mEffectCode == ESM::fourCC("DEMO"))
            {
                const auto values = std::ranges::find(
                    state.mNativeActorValues, state.mPlayer.mReference, &ESM4::RuntimeActorValues::mActor);
                if (projectile.mCaster != state.mPlayer.mReference
                    || !damage || projectile.mMagnitude != damage->mMagnitude || values == state.mNativeActorValues.end()
                    || std::ranges::none_of(values->mUsedPowers,
                        [&](const auto& use) { return use.mSpell == projectile.mSource; }))
                    throw std::invalid_argument("saved native Demoralize flight has no daily-use owner");
            }
            const auto* cell = gameWorld.mStore.get<ESM4::Cell>().search(projectile.mCell);
            if (!damage || !cell || (cell->mFlags & ESM4::Rec_Deleted)
                || damage->mEffectCode != projectile.mEffectCode || damage->mModel != projectile.mModel
                || (projectile.mEffectCode == ESM::fourCC("FOSP") && damage->mMagnitude != projectile.mMagnitude))
                throw std::invalid_argument("saved native magic projectile content no longer resolves");
        }
    }
}

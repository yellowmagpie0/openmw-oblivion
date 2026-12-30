#include <games/oblivion/world/magicitems.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <games/oblivion/world/enchanting.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <components/esm3/loadench.hpp>
#include "projectilequery.hpp"
#include <components/esm4/weapontype.hpp>
#include <components/esm4/physicsunits.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "../scene/projectiles.hpp"
#include <games/oblivion/scene/heldarrow.hpp>
#include "oblivionai.hpp"
#include <games/oblivion/world/oblivionownership.hpp>
#include "../scripts/oblivionscriptmanager.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>

#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivionarrowrecovery.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/rules/friendhit.hpp>
#include <components/esm4/loadgmst.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/projectilemanager.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include "oblivioncombat.hpp"
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadnpc.hpp>
#include "oblivionmelee.hpp"
#include <games/oblivion/ui/windows.hpp>
#include <apps/openmw/mwphysics/collisiontype.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>

#include <components/debug/debuglog.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/settings/values.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>
#include <osg/io_utils>

namespace MWWorld
{
    namespace
    {
        bool toleratesCrossfire(World& world, const ESM::FormKey& victim, const ESM::FormKey& shooter)
        {
            // Admit only combatants attacking the same opponent. A shooter
            // deliberately engaging the victim is never firing a stray arrow.
            const auto opponent = Game::getCombatTarget(world, shooter);
            if (!opponent || opponent->isNull() || opponent != Game::getCombatTarget(world, victim)
                || Game::isCombatTarget(world, shooter, victim).value_or(false))
                return false;

            const auto factions = Game::getReferenceFactions(world, shooter);
            const ESM::FormKeyResolver resolver(world.getContentFiles());
            for (const auto& member : Game::getReferenceFactions(world, victim))
            {
                if (member.rank < 0 || !std::ranges::any_of(factions, [&](const auto& other) {
                        return other.rank >= 0 && other.faction == member.faction;
                    }))
                    continue;
                const auto faction = resolver.toFormKey(ESM::FormId::fromUint32(member.faction));
                if (Game::getFactionReaction(world, faction, faction).value_or(0) <= 0)
                    continue;
                if (Game::getIgnoreFriendlyHits(world, victim).value_or(false))
                    return true;

                // Notification follows hit scripts. The controller-backed
                // ally threshold uses the new count in the timed victim list.
                auto& entries = activeSnapshot(world)->mFriendHitCounters[victim];
                ESM4::FriendHitCounters counters(true, entries);
                counters.increment(shooter);
                entries.assign(counters.entries().begin(), counters.entries().end());
                const auto count = counters.count(shooter);
                Log(Debug::Info) << "M15 friendly arrow hit: victim=" << victim.serialize()
                    << " shooter=" << shooter.serialize() << " count=" << count;
                return count <= 5;
            }
            return false;
        }

        ESM::FormKey bowSource(const ESMStore& store, const ESM::FormKey& key, const ESMStore* incoming = nullptr)
        {
            if (key.isContent())
                return key;
            const auto id = OblivionInventory::sharedId(key);
            const auto* enchantment = id ? itemEnchantment(store, *id, incoming) : nullptr;
            if (!enchantment || enchantment->mData.mType != ESM::Enchantment::WhenStrikes)
                return {};
            return store.get<ESM4::Weapon>().findFormKey(enchantment->mSourceItem).value_or(ESM::FormKey{});
        }

        bool supportedArrow(const ESMStore& store, const ESM::FormKey& bowKey, const ESM::FormKey& ammoKey)
        {
            const auto* bowWinner = store.getFormKeyIndex().winner(bowKey);
            const auto* ammoWinner = store.getFormKeyIndex().winner(ammoKey);
            if ((bowWinner && (bowWinner->mDeleted || bowWinner->mRecordType != ESM4::REC_WEAP))
                || (ammoWinner && (ammoWinner->mDeleted || ammoWinner->mRecordType != ESM4::REC_AMMO))) return false;
            const auto* bow = store.get<ESM4::Weapon>().search(bowKey);
            const auto* ammo = store.get<ESM4::Ammunition>().search(ammoKey);
            return bow && ammo && !(bow->mFlags & ESM4::Rec_Deleted) && !(ammo->mFlags & ESM4::Rec_Deleted)
                && bow->mData.type == ESM4::WeaponType::Bow && (ammo->mData.mFlags & ~1u) == 0
                && oblivionInstantBowEffects(store, *bow) && ammo->mEnchantment.isZeroOrUnset()
                && ammo->mAmmoEffects.empty() && !ammo->mModel.empty();
        }
    }

    bool World::Game::releaseArrow(World& gameWorld, std::uint64_t draw, MWRender::Animation& animation)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !gameWorld.mPhysics) return false;
        const auto actor = animation.getPtr();
        if (actor.isEmpty() || !actor.isInCell()
            || (actor != gameWorld.getPlayerPtr() && actor.getType() != ESM::REC_NPC_4 && actor.getType() != ESM::REC_CREA4)) return false;
        const bool player = actor == gameWorld.getPlayerPtr();
        const auto caster = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto* state = MWMechanics::combatService(gameWorld)->findBowState(caster);
        if (!state || state->mActionId != draw || state->mReleaseCommitted
            || !supportedArrow(gameWorld.mStore, state->mBowBase, state->mAmmoBase))
        {
            Log(Debug::Info) << "M15 Player arrow release rejected: source/owner";
            return false;
        }
        auto position = Oblivion::heldArrowPosition(animation);
        if (!position || !animation.heldProjectile())
        {
            Log(Debug::Info) << "M15 Player arrow release rejected: held position=" << bool(position)
                << " attached=" << bool(animation.heldProjectile());
            return false;
        }
        if (!activeSnapshot(gameWorld)) gameWorld.runtimeStorage()->mSnapshots.mActive = std::make_unique<ESM4::RuntimeState>();
        const auto serial = activeSnapshot(gameWorld)->mNextArrowProjectile;
        if (!serial || serial == std::numeric_limits<std::uint64_t>::max())
            throw std::runtime_error("native arrow projectile serial exhausted");
        auto release = MWMechanics::combatService(gameWorld)->prepareBowRelease(gameWorld, actor, draw);
        const auto& launch = release->launch();
        const auto& rotation = actor.getRefData().getPosition().rot;
        osg::Vec3f direction = (osg::Quat(rotation[0], osg::Vec3f(-1, 0, 0))
            * osg::Quat(rotation[2], osg::Vec3f(0, 0, -1))) * osg::Vec3f(0, 1, 0);
        if (player && gameWorld.mRendering && gameWorld.mRendering->getCamera()->getTrackingPtr() == actor)
        {
            const auto* camera = gameWorld.mRendering->getCamera();
            const osg::Vec3f forward = camera->getOrient() * osg::Vec3f(0, 1, 0);
            if (camera->getMode() == MWRender::Camera::Mode::FirstPerson)
            {
                // The view model can reach beyond a close target or through cover,
                // particularly at full draw while crouching. Sweep the whole sight
                // line from the eye, including the space occupied by the arrow.
                position = camera->getPosition();
                direction = forward;
            }
            else
            {
                // The third-person camera can be behind cover. Converge from
                // the held arrow on the point under the crosshair.
                constexpr float sightDistance = 12000.f;
                const auto focus = gameWorld.mRendering->castCameraToViewportRay(.5f, .5f, sightDistance, true);
                const osg::Vec3f aim = focus.mHit ? focus.mHitPointWorld
                    : osg::Vec3f(camera->getPosition()) + forward * sightDistance;
                direction = aim - *position;
            }
        }
        if (!player)
        {
            const auto targetKey = MWWorld::Game::getCombatTarget(gameWorld, caster);
            const auto target = !targetKey || targetKey->isNull() ? Ptr()
                : *targetKey == ESM::FormKey::dynamic("player", 1) ? gameWorld.getPlayerPtr()
                : MWMechanics::packageService(gameWorld) ? MWMechanics::packageService(gameWorld)->resolveReference(*targetKey) : Ptr();
            if (target.isEmpty() || !target.isInCell() || !gameWorld.mPhysics->getActor(target)
                || target.getClass().getCreatureStats(target).isDead()) return false;
            auto aim = target.getRefData().getPosition().asVec3();
            aim.z() += gameWorld.mPhysics->getRenderingHalfExtents(target).z();
            direction = aim - *position;
        }
        if (direction.normalize() == 0) return false;
        ESM4::ArrowProjectileState arrow;
        arrow.mCaster = caster;
        arrow.mBow = launch.mBow;
        arrow.mAmmunition = launch.mAmmunition;
        arrow.mCell = actor.getCell()->getCell()->getEsm4().mFormKey;
        arrow.mDamage = launch.mDamage;
        arrow.mEnchanted = launch.mEnchanted;
        arrow.mPoison = launch.mPoison;
        arrow.mGravityFactor = launch.mGravityFactor;
        const auto* ammunition = gameWorld.mStore.get<ESM4::Ammunition>().search(launch.mAmmunition);
        arrow.mModel = Misc::ResourceHelpers::correctMeshPath(ammunition->mModel.getNormalized()).value();
        for (std::size_t i = 0; i < 3; ++i)
        {
            arrow.mPosition[i] = (*position)[i];
            arrow.mVelocity[i] = direction[i] * launch.mSpeed;
        }
        arrow.validate();
        auto projectiles = activeSnapshot(gameWorld)->mNativeArrowProjectiles;
        if (!projectiles.emplace(serial, arrow).second) throw std::logic_error("native arrow serial reused");
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (!MWMechanics::combatService(gameWorld)->validateBowRelease(*release, inventory)
            || !MWMechanics::combatService(gameWorld)->commitBowRelease(*release, inventory))
        {
            Log(Debug::Info) << "M15 Player arrow release rejected: resource validation";
            return false;
        }
        // No callbacks or allocations between the resource transaction and
        // independent flight publication. A save in notification sees both.
        activeSnapshot(gameWorld)->mNativeArrowProjectiles.swap(projectiles);
        activeSnapshot(gameWorld)->mNextArrowProjectile = serial + 1;
        activeSnapshot(gameWorld)->mVersion = ESM4::CurrentRuntimeStateVersion;
        animation.detachArrow();
        Log(Debug::Info) << (player ? "M15 Player arrow released: id=" : "M15 actor arrow released: id=") << serial
                         << " draw=" << draw << (player ? std::string{} : " caster=" + caster.serialize())
                         << " bow=" << launch.mBow.serialize() << " ammo=" << launch.mAmmunition.serialize()
                         << " damage=" << arrow.mDamage << " speed=" << launch.mSpeed
                         << " gravity=" << arrow.mGravityFactor << " position=" << *position << " fatigue="
                         << (player ? MWMechanics::combatService(gameWorld)->getPlayerValue(ESM4::AV::Fatigue)
                                    : MWMechanics::combatService(gameWorld)->getNonPlayerValue(
                                          actor, ESM4::AV::Fatigue));
        MWMechanics::combatService(gameWorld)->notifyBowRelease(*release, inventory);
        return true;
    }

    void World::Game::updateArrowProjectiles(World& gameWorld, float duration)
    {
        if (!std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("native arrow frame requires finite nonnegative duration");
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !activeSnapshot(gameWorld) || !MWMechanics::combatService(gameWorld)
            || !gameWorld.mPhysics || !gameWorld.mWorldScene || !gameWorld.mProjectileManager) return;
        auto& projectiles = activeSnapshot(gameWorld)->mNativeArrowProjectiles;
        const auto active = [&](const ESM::FormKey& cell) {
            return std::any_of(gameWorld.mWorldScene->getActiveCells().begin(), gameWorld.mWorldScene->getActiveCells().end(),
                [&](const auto* resident) { return resident->getCell()->isEsm4()
                    && resident->getCell()->getEsm4().mFormKey == cell; });
        };
        // Settled world items retain their own timer and identity. Pickup and
        // expiry delete that owner; neither path can regenerate the old flight.
        std::vector<ESM::FormKey> settled;
        for (const auto& reference : activeSnapshot(gameWorld)->mReferences)
            if (reference.mKey.isDynamic() && readRecoveredArrow(reference)) settled.push_back(reference.mKey);
        if (!settled.empty() && duration > 0)
        {
            std::vector<const ESM4::GameSetting*> settings;
            std::set<ESM::FormId> seen;
            for (const auto& record : gameWorld.mStore.get<ESM4::GameSetting>())
                if (seen.insert(record.mId).second)
                    if (const auto* winner = gameWorld.mStore.get<ESM4::GameSetting>().search(record.mId);
                        winner && !(winner->mFlags & ESM4::Rec_Deleted)) settings.push_back(winner);
            const auto lifetime = ESM4::buildArrowLifetimeSettings(settings);
            for (const auto& key : settled)
            {
                auto& references = activeSnapshot(gameWorld)->mReferences;
                auto owner = std::find_if(references.begin(), references.end(),
                    [&](const auto& reference) { return reference.mKey == key; });
                if (owner == references.end() || owner->mDeleted || !active(owner->mCell)) continue;
                const auto ptr = gameWorld.mWorldModel.getDynamicNativePtr(key);
                if (ptr.isEmpty()) continue;
                if (ptr.getCellRef().getCount() <= 0)
                {
                    owner->mDeleted = true;
                    owner->mCustomState["count"] = std::int64_t(0);
                    continue;
                }
                auto state = *readRecoveredArrow(*owner);
                const auto step = ESM4::advanceArrowLifetime(state.mLifetime, duration, lifetime);
                state.mLifetime = step.mState;
                auto candidate = *owner;
                writeRecoveredArrow(candidate, state);
                if (step.mRemove)
                {
                    candidate.mDeleted = true;
                    candidate.mCustomState["count"] = std::int64_t(0);
                }
                owner->mCustomState.swap(candidate.mCustomState);
                owner->mDeleted = candidate.mDeleted;
                if (step.mRemove)
                {
                    gameWorld.deleteObject(ptr);
                    Log(Debug::Info) << "M15 recovered arrow expired: ref=" << key.serialize();
                }
                else if (auto* animation = gameWorld.getAnimation(ptr)) animation->setAlpha(state.mLifetime.mOpacity);
            }
        }
        const auto player = gameWorld.getPlayerPtr();
        struct Notification
        {
            Ptr mVictim;
            Ptr mCaster;
            ESM::FormKey mAmmunition;
            ESM::FormKey mPoison;
            std::unique_ptr<MWMechanics::OblivionCombatService::PreparedPhysicalContact> mContact;
            std::vector<MWMechanics::OblivionPhysicalConditionChange> mEquipment;
            bool mTrainMarksman;
            std::optional<ESM::RefId> mEnchantedBow;
            float mSneakMultiplier = 1.f;
            bool mNotifyResistance = false;
        };
        std::vector<Notification> notifications;
        notifications.reserve(projectiles.size());
        // Original interior world-info setup stores this Havok gravity;
        // convert with the native projectile scale (M15 provenance, S5/272).
        const auto gravity = ESM4::projectileHavokToWorld({0, 0, ESM4::PhysicsUnits::DefaultGravityZ});
        for (auto it = projectiles.begin(); duration > 0 && it != projectiles.end();)
        {
            if (!active(it->second.mCell)) { ++it; continue; }
            bool removed = false;
            float remaining = duration;
            while (remaining > 0)
            {
                if (it->second.mDistance >= it->second.mMaximumDistance)
                {
                    it = projectiles.erase(it);
                    removed = true;
                    break;
                }
                constexpr float maxArrowStepSeconds = 1.f / 60;
                const float step = std::min(remaining, maxArrowStepSeconds);
                const auto next = ESM4::advanceArrowProjectile(it->second, step, gravity);
                const osg::Vec3f from(it->second.mPosition[0], it->second.mPosition[1], it->second.mPosition[2]);
                const osg::Vec3f to(next.mPosition[0], next.mPosition[1], next.mPosition[2]);
                const auto caster = it->second.mCaster == ESM::FormKey::dynamic("player", 1) ? player
                    : MWMechanics::packageService(gameWorld) ? MWMechanics::packageService(gameWorld)->resolveReference(it->second.mCaster) : Ptr();
                const auto hit = gameWorld.mPhysics->castRay(from, to,
                    caster.isEmpty() ? std::vector<ConstPtr>{} : std::vector<ConstPtr>{caster},
                    {}, Oblivion::ProjectileRayMask, MWPhysics::CollisionType_Projectile);
                if (!hit.mHit)
                {
                    it->second = next;
                    remaining -= step;
                    continue;
                }
                const auto serial = it->first;
                const auto target = hit.mHitObject;
                float damage = 0;
                if (!target.isEmpty() && target.getClass().isActor())
                {
                    const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(target == player ? ESM::FormKey::dynamic("player", 1) : target.getCellRef().getFormKey());
                    const auto* casterLife = MWMechanics::combatService(gameWorld)->findActorLife(it->second.mCaster);
                    if (!caster.isEmpty() && life && life->mPhase == ESM4::ActorLifePhase::Alive && casterLife
                        && casterLife->mPhase == ESM4::ActorLifePhase::Alive)
                    {
                        const auto source = bowSource(gameWorld.mStore, it->second.mBow);
                        const auto* bow = gameWorld.mStore.get<ESM4::Weapon>().search(source);
                        if (!bow)
                            throw std::runtime_error("Missing bow source for arrow in flight");
                        const auto crafted = OblivionInventory::sharedId(it->second.mBow);
                        std::optional<ESM::RefId> strike;
                        if (caster == player && it->second.mEnchanted)
                            strike = crafted.value_or(ESM::RefId(bow->mId));
                        const auto* ammo = gameWorld.mStore.get<ESM4::Ammunition>().search(it->second.mAmmunition);
                        const bool ignoresResistance = crafted || (bow->mData.flags & 1u) || (ammo->mData.mFlags & 1u);
                        const auto resolved = MWMechanics::resolveOblivionArrowContact(gameWorld, caster, target,
                            it->second.mDamage, ignoresResistance, MWMechanics::oblivionNormalizedDifficulty(Settings::game().mDifficulty),
                            it->second.mEnchanted && !crafted ? bow : nullptr);
                        if (!resolved) throw std::runtime_error("native arrow mitigation is unsupported");
                        MWMechanics::OblivionPhysicalContactDeltas deltas;
                        deltas.mVictimHealth = -(resolved->mHealth + resolved->mEnchantmentHealth);
                        deltas.mVictimMagicka = -resolved->mEnchantmentMagicka;
                        deltas.mVictimBlockFatigue = -resolved->mBlockFatigueDebit;
                        deltas.mConditionChanges = resolved->mVictimConditionChanges;
                        deltas.mRandomTransition = resolved->mRandomTransition;
                        const auto contact = MWMechanics::combatService(gameWorld)->allocateAction(it->second.mCaster);
                        try
                        {
                            auto prepared = MWMechanics::combatService(gameWorld)->preparePhysicalContact(contact, caster, target, deltas,
                                gameWorld.mPlayer.get(), target.getClass().isEssential(target), resolveOblivionEssentialRecoverySettings(gameWorld.mStore),
                                resolveOblivionPlayerDynamicBaseSettings(gameWorld.mStore), gameWorld.getGodModeState());
                            if (!prepared || !prepared->commit()) throw std::runtime_error("stale native arrow contact");
                            notifications.push_back({target, caster, it->second.mAmmunition, it->second.mPoison,
                                std::move(prepared),
                                std::move(deltas.mConditionChanges), caster == player && resolved->mHealth > 0.f, strike,
                                resolved->mSneakMultiplier, caster == player && resolved->mImmune});
                        }
                        catch (...)
                        {
                            MWMechanics::combatService(gameWorld)->consumeAction(contact, it->second.mCaster);
                            throw;
                        }
                        damage = -deltas.mVictimHealth;
                    }
                }
                else if (!target.isEmpty() && !caster.isEmpty() && scriptHost(gameWorld))
                {
                    // Scripted scenery can react to the ammunition that struck it.
                    notifications.push_back({target, caster, it->second.mAmmunition, {}, nullptr, {}, false, {}});
                }
                if (it->second.mCaster == ESM::FormKey::dynamic("player", 1)
                    && !target.isEmpty() && target.getType() == ESM::REC_STAT4 && gameWorld.mRendering)
                {
                    // Recovered ammunition has spent the effect and retains just the original bow type.
                    auto spent = it->second;
                    spent.mBow = bowSource(gameWorld.mStore, spent.mBow);
                    auto recovery = prepareArrowRecovery(gameWorld, gameWorld.mRendering->getObjects(), *gameWorld.mPhysics,
                        target, spent, serial, hit.mHitPos);
                    if (recovery)
                    {
                        const auto key = recovery->reference().mKey;
                        struct Impact
                        {
                            World* mWorld;
                            ESM4::RuntimeState* mState;
                            std::uint64_t mSerial;
                            ESM4::ArrowProjectileState mArrow;
                            std::vector<ESM4::RuntimeReferenceState> mBefore, mAfter;
                            decltype(it)* mIterator;
                        };
                        Impact impact{&gameWorld, activeSnapshot(gameWorld), serial, it->second,
                            activeSnapshot(gameWorld)->mReferences, activeSnapshot(gameWorld)->mReferences, &it};
                        impact.mAfter.push_back(recovery->reference());
                        std::sort(impact.mAfter.begin(), impact.mAfter.end(),
                            [](const auto& a, const auto& b) { return a.mKey < b.mKey; });
                        const auto valid = +[](void* context) noexcept {
                            const auto& data = *static_cast<Impact*>(context);
                            if (activeSnapshot(*data.mWorld) != data.mState
                                || data.mState->mReferences != data.mBefore) return false;
                            const auto entry = data.mState->mNativeArrowProjectiles.find(data.mSerial);
                            return entry != data.mState->mNativeArrowProjectiles.end() && entry->second == data.mArrow;
                        };
                        const auto publish = +[](void* context) noexcept {
                            auto& data = *static_cast<Impact*>(context);
                            data.mState->mReferences.swap(data.mAfter);
                            *data.mIterator = data.mState->mNativeArrowProjectiles.erase(
                                data.mState->mNativeArrowProjectiles.find(data.mSerial));
                        };
                        if (recovery->commit(&impact, valid, publish).isEmpty())
                            throw std::runtime_error("native arrow recovery admission became stale");
                        removed = true;
                        Log(Debug::Info) << "M15 Player arrow recovered reference: projectile=" << serial
                            << " ref=" << key.serialize() << " surface=" << target.getCellRef().getFormKey().serialize();
                        Log(Debug::Info) << "M15 Player arrow impact: id=" << serial
                            << " target=" << target.getCellRef().getFormKey().serialize() << " damage=0";
                        break;
                    }
                }
                // An impact cannot be replayed by callbacks or a later frame.
                it = projectiles.erase(it);
                removed = true;
                Log(Debug::Info) << (caster == player ? "M15 Player arrow impact: id=" : "M15 actor arrow impact: id=") << serial
                    << " target=" << (target.isEmpty() ? ESM::FormKey{}
                        : target == player ? ESM::FormKey::dynamic("player", 1) : target.getCellRef().getFormKey()).serialize()
                    << " damage=" << damage;
                break;
            }
            if (!removed) ++it;
        }
        // Apply released effects after consuming the projectile and before any
        // skill, equipment or script callbacks can save the contact.
        for (const auto& hit : notifications)
            if (hit.mContact && hit.mEnchantedBow)
                deliverWeaponStrike(gameWorld, *hit.mEnchantedBow, hit.mVictim);
        for (const auto& hit : notifications)
            if (hit.mContact && !hit.mPoison.isNull() && hit.mVictim != player)
            {
                const auto effects = mixtureEffects(gameWorld.mStore, hit.mPoison, true);
                if (!effects.empty())
                {
                    const float resist = MWMechanics::combatService(gameWorld)->getNonPlayerValue(
                        hit.mVictim, ESM4::AV::ResistPoison);
                    applyPlayerMagic(gameWorld, hit.mVictim, hit.mPoison, ESM4::MagicOrigin::Poison, effects,
                        std::max(0.f, 1.f - resist * .01f));
                }
            }
        // Give feedback only after consuming every impact owner. An
        // immune target gives no sneak bonus or Marksman training.
        for (const auto& notification : notifications)
        {
            if (notification.mNotifyResistance)
            {
                auto message = Oblivion::resistedWeaponMessage(gameWorld.mStore);
                if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull(); windows && !message.empty())
                    windows->messageBox(message);
            }
            else if (notification.mTrainMarksman)
            {
                Oblivion::notifySneakAttack(notification.mSneakMultiplier);
                MWWorld::Game::usePlayerSkill(gameWorld, ESM4::AV::Marksman, 0);
            }
        }
        // Equipment, combat and script observers can save or change the scene.
        // All impact owners have been consumed before any such callback runs.
        for (auto& notification : notifications)
        {
            for (const auto& item : notification.mEquipment)
                notification.mContact->notifyEquipmentChange(item.mItem);
            const auto& target = notification.mVictim;
            if (scriptHost(gameWorld))
            {
                scriptHost(gameWorld)->dispatchWeaponHit(target, notification.mCaster, notification.mAmmunition);
                if (!notification.mPoison.isNull())
                    scriptHost(gameWorld)->dispatchScriptedWeaponPoison(notification.mPoison, target, notification.mCaster);
            }
            if (!notification.mContact)
                continue;
            if (target == player)
            {
                MWBase::Environment::get().getWindowManager()->setEnemy(notification.mCaster);
                continue;
            }
            const auto key = target.getCellRef().getFormKey();
            const auto casterKey = notification.mCaster == player ? ESM::FormKey::dynamic("player", 1)
                : notification.mCaster.getCellRef().getFormKey();
            const auto* life = MWMechanics::combatService(gameWorld)->findActorLife(key);
            if (life && life->mPhase == ESM4::ActorLifePhase::Alive
                && target.getRefData().isEnabled() && target.getCellRef().getCount() > 0
                && MWMechanics::combatService(gameWorld)->getNonPlayerIntegerValue(target, ESM4::AV::Confidence) > 0
                && !MWWorld::Game::isCombatTarget(gameWorld, key, casterKey).value_or(false)
                && (notification.mCaster == player || !toleratesCrossfire(gameWorld, key, casterKey)))
            {
                const bool idle = notification.mCaster == player && target.getType() == ESM::REC_NPC_4
                    && !MWWorld::Game::hasCombatController(gameWorld, key).value_or(false)
                    && !MWWorld::Game::getIgnoreFriendlyHits(gameWorld, key).value_or(false);
                if (MWWorld::Game::executeStartCombat(gameWorld, target, notification.mCaster) && idle
                    && MWWorld::Game::isCombatTarget(gameWorld, key, casterKey).value_or(false))
                    MWWorld::recordOblivionProvocation(gameWorld, target);
            }
            MWBase::Environment::get().getWindowManager()->setEnemy(target);
        }
        std::map<std::uint64_t, ESM4::ArrowProjectileState> visible;
        for (const auto& [id, projectile] : projectiles)
            if (active(projectile.mCell)) visible.emplace(id, projectile);
        Oblivion::syncArrows(*gameWorld.mProjectileManager, visible);
    }

    void World::Game::validateArrowProjectiles(
        const World& gameWorld, const ESM4::RuntimeState& state, const ESMStore* incoming)
    {
        std::set<std::uint64_t> recovered;
        for (const auto& reference : state.mReferences)
            if (const auto arrow = readRecoveredArrow(reference))
            {
                validateRecoveredArrowSource(gameWorld.mStore, reference, *arrow);
                if (!recovered.insert(arrow->mProjectile).second || arrow->mProjectile >= state.mNextArrowProjectile
                    || state.mNativeArrowProjectiles.contains(arrow->mProjectile))
                    throw std::invalid_argument("duplicate or still-flying recovered arrow owner");
            }
        for (const auto& [id, arrow] : state.mNativeArrowProjectiles)
        {
            const auto source = bowSource(gameWorld.mStore, arrow.mBow, incoming);
            if (source.isNull() || !supportedArrow(gameWorld.mStore, source, arrow.mAmmunition)
                || (arrow.mEnchanted && arrow.mBow.isContent()
                    && gameWorld.mStore.get<ESM4::Weapon>().search(source)->mEnchantment.isZeroOrUnset())
                || !gameWorld.mStore.get<ESM4::Cell>().search(arrow.mCell))
                throw std::invalid_argument("saved native arrow source no longer resolves");
            if (arrow.mPoison.isContent() && mixtureEffects(gameWorld.mStore, arrow.mPoison, true).empty())
            {
                const auto* poison = gameWorld.mStore.search<ESM4::Potion>(arrow.mPoison);
                if (!poison || !scriptHost(gameWorld) || !scriptHost(gameWorld)->supportsScriptedWeaponPoison(*poison))
                    throw std::invalid_argument("saved native arrow poison no longer resolves");
            }
            if (arrow.mCaster != ESM::FormKey::dynamic("player", 1))
            {
                const auto owner = std::find_if(state.mNativeActorValues.begin(), state.mNativeActorValues.end(),
                    [&](const auto& value) { return value.mActor == arrow.mCaster; });
                const auto reference = std::find_if(state.mReferences.begin(), state.mReferences.end(),
                    [&](const auto& value) { return value.mKey == arrow.mCaster; });
                if (!arrow.mCaster.isContent() || owner == state.mNativeActorValues.end()
                    || owner->mOwner != ESM4::ActorValueOwner::NonPlayer || reference == state.mReferences.end()
                    || reference->mBase != owner->mBase
                    || (!gameWorld.mStore.get<ESM4::Npc>().search(owner->mBase) && !gameWorld.mStore.get<ESM4::Creature>().search(owner->mBase)))
                    throw std::invalid_argument("saved native arrow caster has no incoming actor owner");
            }
            const auto* ammo = gameWorld.mStore.get<ESM4::Ammunition>().search(arrow.mAmmunition);
            if (Misc::ResourceHelpers::correctMeshPath(ammo->mModel.getNormalized()).value() != arrow.mModel)
                throw std::invalid_argument("saved native arrow model no longer resolves");
        }
    }
}

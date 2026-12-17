#include <games/oblivion/rules/processcodes.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/scene/idleresources.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/classes/oblivionnpc.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include "oblivionai.hpp"
#include "../scripts/oblivionscriptmanager.hpp"
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/rules/npcplacement.hpp>

#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/mechanics/oblivionnativeidle.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <games/oblivion/state/restorebindings.hpp>
#include "oblivioncombat.hpp"
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/actor.hpp>
#include <games/oblivion/scene/oblivionragdoll.hpp>
#include <games/oblivion/scene/obliviondropplacement.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadrace.hpp>
#include <games/oblivion/rules/nativeclampframe.hpp>
#include <games/oblivion/rules/nativesequencedeactivation.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/misc/strings/conversion.hpp>
#include <components/resource/niffilemanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/sceneutil/actorragdollpose.hpp>
#include <components/sceneutil/workqueue.hpp>
#include <components/nifbullet/ragdollcollisionfilter.hpp>

namespace MWWorld
{
    namespace
    {
        std::string getUpResourceHash(std::string_view bytes)
        {
            constexpr char digits[] = "0123456789abcdef";
            std::string result;
            result.reserve(bytes.size() * 2);
            for (unsigned char c : bytes) { result += digits[c >> 4]; result += digits[c & 15]; }
            return result;
        }
        std::string_view getUpCString(std::string_view text) { return text.substr(0, text.find('\0')); }

        struct OblivionGetUpConditionUnavailable : std::invalid_argument
        {
            using std::invalid_argument::invalid_argument;
        };
    }

    struct OblivionGetUpLoads
    {
        struct CompletionOrder
        {
            std::mutex mMutex;
            std::uint64_t mNext = 0;
        };
        struct Job final : SceneUtil::WorkItem
        {
            Resource::ResourceSystem& mResources;
            const ESM4::RuntimeGetUpPendingRequest mSource;
            const std::shared_ptr<CompletionOrder> mCompletion;
            std::uint64_t mOrder = std::numeric_limits<std::uint64_t>::max();
            std::atomic_bool mCancelled{false};
            std::shared_ptr<const MWRender::Animation::NativeIdleResource> mResult;
            std::exception_ptr mError;
            Job(Resource::ResourceSystem& resources, ESM4::RuntimeGetUpPendingRequest source,
                std::shared_ptr<CompletionOrder> completion)
                : mResources(resources), mSource(std::move(source)), mCompletion(std::move(completion)) {}
            void abort() override { mCancelled = true; }
            void doWork() override
            {
                if (mCancelled) return;
                // Engine joins its WorkQueue before destroying ResourceSystem.
                // No World, actor, combat service or registry is touched here.
                try { mResult = MWRender::Animation::acquireNativeIdleResource(mResources, mSource.mModel); }
                catch (...) { mError = std::current_exception(); }
                const std::lock_guard lock(mCompletion->mMutex);
                mOrder = mCompletion->mNext++;
            }
        };
        using Key = std::pair<ESM::FormKey, std::uint64_t>;
        std::weak_ptr<const char> mIdentity;
        std::shared_ptr<CompletionOrder> mCompletion = std::make_shared<CompletionOrder>();
        std::map<Key, osg::ref_ptr<Job>> mJobs;
        ~OblivionGetUpLoads()
        {
            for (const auto& [key, job] : mJobs) job->abort();
        }
    };

    double World::Game::actorSpineUp(const World& gameWorld, const Ptr& actor, const MWRender::Animation& animation,
        const Nif::NiTransform& placement, bool facing)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || actor.isEmpty() || animation.getPtr() != actor
            || (actor != gameWorld.getPlayerConstPtr() && nativeActorBase(actor).isNull()))
            throw std::invalid_argument("native Spine query requires its actor renderer");
        const bool horse = actor.getType() == ESM::REC_CREA4
            && actor.get<ESM4::Creature>()->mBase->mData.creatureType == static_cast<std::uint8_t>(MWWorld::OblivionRole::CreatureType::Horse);
        auto spine = horse ? std::optional<Nif::NiTransform>{}
                           : animation.captureNativeNodeWorldPose("Bip01 Spine", placement);
        if (!spine) spine = animation.captureNativeNodeWorldPose("Bip02 Spine", placement);
        // Original8975C0 directly compares NiWorld rotation+84, without a
        // process/state gate. Missing Spine is true; both signed zeros are false.
        if (facing)
            return ESM4::nativeIsFacingUp(
                       spine ? std::optional(spine->mRotation.mValues[ESM4::AV::Willpower][1]) : std::nullopt)
                ? 1.0
                : 0.0;
        return !spine || spine->mRotation.mValues[ESM4::AV::Willpower][2] > 0 ? 1.0 : 0.0;
    }

    std::optional<Ptr> World::Game::actorQuerySubject(const World& gameWorld, const ESM::FormKey& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto* values = MWMechanics::combatService(gameWorld) ? MWMechanics::combatService(gameWorld)->findActorValues(key) : nullptr;
        Ptr resident;
        const bool player = key == ESM::FormKey::dynamic("player", 1);
        if (player) resident = gameWorld.mPlayer ? gameWorld.mPlayer->getPlayer() : Ptr{};
        else if (key.isDynamic()) resident = gameWorld.mWorldModel.getDynamicNativePtr(key);
        else if (const auto id = ESM::FormKeyResolver(gameWorld.mContentFiles).toFormId(key))
            resident = gameWorld.mWorldModel.getPtr(*id);
        bool actorClass = !resident.isEmpty() && (player || !nativeActorBase(resident).isNull());
        if (resident.isEmpty())
        {
            actorClass = values != nullptr;
            if (const auto* npcReference = gameWorld.mStore.search<ESM4::ActorCharacter>(key))
            {
                const auto* base = gameWorld.mStore.search<ESM4::Npc>(npcReference->mBaseKey);
                actorClass = base && base->mIsTES4;
            }
            else if (const auto* creatureReference = gameWorld.mStore.search<ESM4::ActorCreature>(key))
            {
                const auto* base = gameWorld.mStore.search<ESM4::Creature>(creatureReference->mBaseKey);
                actorClass = base && base->mAttackReach.has_value();
            }
        }
        if (!actorClass) return std::nullopt;
        return resident;
    }

    std::optional<double> World::Game::scriptSpineUp(const World& gameWorld, const ESM::FormKey& actor, bool facing)
    {
        const auto subject = MWWorld::Game::actorQuerySubject(gameWorld, actor);
        if (!subject) return std::nullopt;
        const auto& resident = *subject;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const bool player = key == ESM::FormKey::dynamic("player", 1);
        // An actor with no resident scene has no matching Spine, as in native.
        const auto* animation = resident.isEmpty() ? nullptr : gameWorld.getAnimation(ConstPtr(resident));
        if (!animation) return 1.0;
        std::optional<Nif::NiTransform> placement;
        if (resident.getType() == ESM::REC_CREA4)
            placement = ESM4::creaturePlacementRoot(resident.getRefData().getPosition(),
                resident.getCellRef().getScale(), resident.get<ESM4::Creature>()->mBase->mBaseScale);
        else if (resident.getType() == ESM::REC_NPC_4)
            placement = MWRender::resolveOblivionActorDropPlacement(resident, gameWorld.mStore);
        else if (player)
        {
            const auto authored = MWWorld::Game::getReferenceBaseKey(gameWorld, key);
            const auto* base = authored ? gameWorld.mStore.search<ESM4::Npc>(*authored) : nullptr;
            if (!base || !base->mIsTES4)
                throw std::invalid_argument("native Player Spine query requires its NPC base");
            const auto* race = gameWorld.mStore.get<ESM4::Race>().search(base->mRace);
            const bool female = base->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female;
            std::optional<ESM4::NpcPlacementMorphology> morphology;
            if (race) morphology = ESM4::NpcPlacementMorphology{
                female ? race->mWeightFemale : race->mWeightMale,
                female ? race->mHeightFemale : race->mHeightMale};
            placement = ESM4::npcPlacementRoot(
                resident.getRefData().getPosition(), resident.getCellRef().getScale(), morphology);
            // The active first-person skeleton cannot stand in for the full
            // actor root used by native4D96F0. Admit the canonical model only.
            auto model = resident.getClass().getCorrectedModel(resident);
            if (resident.getType() == ESM::REC_NPC_ && !resident.get<ESM::NPC>()->mBase->mModel.empty())
                model = Misc::ResourceHelpers::correctActorModelPath(
                    Misc::ResourceHelpers::correctMeshPath(resident.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                    gameWorld.mResourceSystem->getVFS());
            const auto source = animation->captureNativePhysicalSource(model);
            if (!source || !animation->isCurrentNativePhysicalSource(*source))
                throw std::invalid_argument("native Player Spine query requires the canonical full actor root");
        }
        if (!placement) throw std::invalid_argument("native Spine query has no admitted actor placement");
        return MWWorld::Game::actorSpineUp(gameWorld, resident, *animation, *placement, facing);
    }

    double World::Game::getActorIsLeftUp(const World& gameWorld, const Ptr& actor, const MWRender::Animation& animation,
        const Nif::NiTransform& placement)
    {
        return MWWorld::Game::actorSpineUp(gameWorld, actor, animation, placement, false);
    }

    double World::Game::getActorIsFacingUp(const World& gameWorld, const Ptr& actor, const MWRender::Animation& animation,
        const Nif::NiTransform& placement)
    {
        return MWWorld::Game::actorSpineUp(gameWorld, actor, animation, placement, true);
    }

    std::optional<double> World::Game::getScriptIsLeftUp(const World& gameWorld, const ESM::FormKey& actor)
    {
        return MWWorld::Game::scriptSpineUp(gameWorld, actor, false);
    }

    std::optional<double> World::Game::getScriptIsFacingUp(const World& gameWorld, const ESM::FormKey& actor)
    {
        return MWWorld::Game::scriptSpineUp(gameWorld, actor, true);
    }

    std::optional<double> World::Game::getScriptIsWeaponOut(const World& gameWorld, const ESM::FormKey& actor)
    {
        const auto subject = MWWorld::Game::actorQuerySubject(gameWorld, actor);
        if (!subject) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto* values = MWMechanics::combatService(gameWorld) ? MWMechanics::combatService(gameWorld)->findActorValues(key) : nullptr;
        if (!values || values->mProcess == ESM4::ActorValueProcess::Low) return 0.0;
        // An active process's draw view is the same one used by controller
        // input, contact reactions and persistence. Never construct it here.
        if (subject->isEmpty() || !subject->getRefData().getCustomData())
            throw std::invalid_argument("native weapon query requires its active actor draw view");
        const auto draw = subject->getClass().getCreatureStats(*subject).getDrawState();
        return ESM4::nativeIsWeaponOut(true, draw == MWMechanics::DrawState::Weapon) ? 1.0 : 0.0;
    }

    std::optional<double> World::Game::getScriptWeaponAnimationType(const World& gameWorld, const ESM::FormKey& actor)
    {
        const auto subject = MWWorld::Game::actorQuerySubject(gameWorld, actor);
        if (!subject) return std::nullopt;
        const auto key = ESM4::runtimeReferenceKey(actor);
        const auto* values = MWMechanics::combatService(gameWorld) ? MWMechanics::combatService(gameWorld)->findActorValues(key) : nullptr;
        if (!values || values->mProcess == ESM4::ActorValueProcess::Low) return 0.0;
        if (subject->isEmpty() || !subject->getRefData().getCustomData())
            throw std::invalid_argument("native weapon query requires its active actor inventory view");
        const auto& inventory = subject->getClass().getInventoryStore(*subject);
        const auto right = inventory.getSlot(InventoryStore::Slot_CarriedRight);
        if (right == inventory.end() || right->getType() != ESM::REC_WEAP
            || right->getCellRef().getCount() <= 0) return 0.0;
        const auto id = OblivionProfileServices::nativeItemId(gameWorld.mStore, right->getCellRef().getRefId());
        const auto generated = OblivionInventory::sharedKey(id);
        const auto* form = id.getIf<ESM::FormId>();
        const auto* weapon = generated ? gameWorld.mStore.search<ESM4::Weapon>(*generated)
            : form ? gameWorld.mStore.get<ESM4::Weapon>().search(*form) : nullptr;
        if (!weapon || weapon->mData.type > std::numeric_limits<std::uint8_t>::max())
            throw std::invalid_argument("native weapon query requires its winning byte-sized weapon type");
        // The equipped entry qualifies even while sheathed. Projected TES3
        // skill/type fields cannot substitute for the native WEAP category.
        return ESM4::nativeWeaponAnimationType(true, true,
            std::bit_cast<std::int8_t>(static_cast<std::uint8_t>(weapon->mData.type)));
    }

    OblivionNativeIdleSelection World::Game::prepareGetUpIdle(const World& gameWorld, const Ptr& actor)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion || !MWMechanics::combatService(gameWorld) || !MWMechanics::packageService(gameWorld) || actor.isEmpty())
            throw std::invalid_argument("native GetUp selection requires its actor services");
        const bool player = actor == gameWorld.getPlayerConstPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        const auto subject = MWWorld::Game::actorQuerySubject(gameWorld, key);
        const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(key);
        if (!subject || *subject != actor || !values || values->mProcess != ESM4::ActorValueProcess::Active
            || values->mOwner != (player ? ESM4::ActorValueOwner::Player : ESM4::ActorValueOwner::NonPlayer)
            || (!player && values->mBase != nativeActorBase(actor)) || !actor.getRefData().getCustomData())
            throw std::invalid_argument("native GetUp selection requires a resident active actor view");
        std::string_view model;
        if (player)
        {
            // Actor values use the mutable player-base mechanics proxy. The
            // model belongs to the authored NPC resolved by the World.
            const auto authored = MWWorld::Game::getReferenceBaseKey(gameWorld, key);
            const auto* base = authored ? gameWorld.mStore.search<ESM4::Npc>(*authored) : nullptr;
            if (!base || !base->mIsTES4) throw std::invalid_argument("native GetUp Player base is unavailable");
            model = base->mModel.getOriginal();
        }
        else if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto* base = MWClass::OblivionNpc::getTraitsRecord(actor);
            if (!base || !base->mIsTES4) throw std::invalid_argument("native GetUp NPC traits are unavailable");
            model = base->mModel.getOriginal();
        }
        else if (actor.getType() == ESM::REC_CREA4)
            model = actor.get<ESM4::Creature>()->mBase->mModel.getOriginal();
        else throw std::invalid_argument("native GetUp selection requires a native actor class");
        const auto index = buildOblivionNativeIdleIndex(gameWorld.mStore);
        const ESM4::NativeIdleSelector selector(index.mNodes, index.mBanks);
        OblivionNativeIdleSelection result;
        result.mActor = key;
        result.mActorModel = model;
        result.mExpectedRandomState = result.mNextRandomState = MWMechanics::combatService(gameWorld)->combatRandomState();
        MWMechanics::OblivionAiService::DialogueConditionInputs inputs;
        inputs.mRandomDraw = [&]() -> unsigned {
            if (result.mRandomDraws == std::numeric_limits<std::uint32_t>::max())
                throw std::invalid_argument("native idle random draw count overflow");
            const auto draw = ESM4::combatRandomDraw(result.mNextRandomState);
            result.mNextRandomState = draw.mNextState;
            ++result.mRandomDraws;
            return draw.mValue;
        };
        const auto* selected = selector.select(model, [&](const ESM4::IdleAnimation& idle) {
            const auto condition = MWMechanics::packageService(gameWorld)->evaluateNativeIdleConditions(actor, idle.mConditions, inputs);
            if (condition == ESM4::ConditionResult::MissingContext || condition == ESM4::ConditionResult::Unsupported)
                throw OblivionGetUpConditionUnavailable(
                    "native GetUp reached an unavailable IDLE condition: " + idle.mEditorId);
            return condition == ESM4::ConditionResult::True;
        });
        if (selected)
        {
            const auto idleKey = gameWorld.mStore.get<ESM4::IdleAnimation>().findFormKey(ESM::RefId(selected->mId));
            if (!idleKey) throw std::logic_error("native GetUp selected an unindexed record");
            result.mIdle = *idleKey;
            result.mModel = selected->mModel.getOriginal();
        }
        return result;
    }

    MWRender::NativeIdleResourceCache& World::Game::idleResourceCache(const World& gameWorld)
    {
        if (!gameWorld.mResourceSystem) throw std::invalid_argument("Native idle cache requires its resource service");
        if (!gameWorld.runtimeStorage()->mOblivionIdleResourceCache)
            gameWorld.runtimeStorage()->mOblivionIdleResourceCache = std::make_shared<MWRender::NativeIdleResourceCache>(*gameWorld.mResourceSystem);
        return *gameWorld.runtimeStorage()->mOblivionIdleResourceCache;
    }

    std::size_t World::Game::updatePendingGetUpLoads(World& gameWorld, SceneUtil::WorkQueue& queue)
    {
        if (!MWMechanics::combatService(gameWorld) || !gameWorld.mResourceSystem
            || (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached)) return 0;
        const auto identity = MWMechanics::combatService(gameWorld)->getUpLoadIdentity().lock();
        if (!gameWorld.runtimeStorage()->mOblivionGetUpLoads || gameWorld.runtimeStorage()->mOblivionGetUpLoads->mIdentity.lock() != identity)
        {
            auto loads = std::make_shared<OblivionGetUpLoads>();
            loads->mIdentity = identity;
            gameWorld.runtimeStorage()->mOblivionGetUpLoads = std::move(loads);
        }
        auto& jobs = gameWorld.runtimeStorage()->mOblivionGetUpLoads->mJobs;
        for (auto it = jobs.begin(); it != jobs.end();)
        {
            const auto graph = MWMechanics::combatService(gameWorld)->getUpPlaybacks().find(it->first.first);
            bool retained = false;
            if (graph != MWMechanics::combatService(gameWorld)->getUpPlaybacks().end())
                if (const auto pending = graph->second.mPendingRequests.find(it->first.second);
                    pending != graph->second.mPendingRequests.end())
                    retained = pending->second == it->second->mSource && pending->second.mLoadPending;
            if (retained) ++it;
            else { it->second->abort(); it = jobs.erase(it); }
        }
        for (const auto& [actor, graph] : MWMechanics::combatService(gameWorld)->getUpPlaybacks())
        {
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(actor);
            if (!values || values->mProcess == ESM4::ActorValueProcess::Low) continue;
            for (const auto& [request, pending] : graph.mPendingRequests)
            {
                const OblivionGetUpLoads::Key key{actor, request};
                if (!pending.mLoadPending || jobs.contains(key)) continue;
                osg::ref_ptr<OblivionGetUpLoads::Job> job = new OblivionGetUpLoads::Job(
                    *gameWorld.mResourceSystem, pending, gameWorld.runtimeStorage()->mOblivionGetUpLoads->mCompletion);
                jobs.emplace(key, job);
                try { queue.addWorkItem(job); }
                catch (...) { jobs.erase(key); throw; }
            }
        }
        std::size_t admitted = 0;
        // Snapshot completion order under the same lock used by workers. A
        // lower-order result not yet signalled by WorkQueue must precede later
        // results; actor/request IDs never define cache reconciliation order.
        std::vector<decltype(jobs.begin())> completed;
        {
            const std::lock_guard lock(gameWorld.runtimeStorage()->mOblivionGetUpLoads->mCompletion->mMutex);
            for (auto it = jobs.begin(); it != jobs.end(); ++it)
                if (it->second->mOrder != std::numeric_limits<std::uint64_t>::max()) completed.push_back(it);
            std::sort(completed.begin(), completed.end(), [](const auto& a, const auto& b) {
                return a->second->mOrder < b->second->mOrder;
            });
        }
        for (auto it : completed)
        {
            const auto& job = *it->second;
            if (!job.isDone()) break;
            const auto& [actor, request] = it->first;
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(actor);
            if (!values || values->mProcess == ESM4::ActorValueProcess::Low) continue;
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate next;
            next.mPlayback = *MWMechanics::combatService(gameWorld)->getUpPlayback(actor);
            next.mIdle = MWMechanics::combatService(gameWorld)->getUpIdle(actor);
            next.mClock = MWMechanics::combatService(gameWorld)->findAnimationClock(actor);
            next.mKnockedState = values->mProcessKnockedState;
            next.mAction = values->mProcessAction;
            const auto random = MWMechanics::combatService(gameWorld)->combatRandomState();
            next.mRandom = {random, random, 0};
            auto& graph = next.mPlayback;
            std::shared_ptr<const OblivionGetUpResources> resources = gameWorld.runtimeStorage()->mOblivionGetUpResources;
            if (job.mResult)
            {
                auto loaded = MWWorld::Game::idleResourceCache(gameWorld).publishLoaded(job.mSource.mModel, *job.mResult);
                auto staged = resources ? std::make_shared<OblivionGetUpResources>(*resources)
                                        : std::make_shared<OblivionGetUpResources>();
                staged->mCache = gameWorld.runtimeStorage()->mOblivionIdleResourceCache;
                auto& infos = staged->mLoadedInfos[actor];
                std::uint64_t resource = 0;
                for (const auto& [id, info] : infos)
                    if (info == loaded)
                    {
                        if (resource)
                            throw std::invalid_argument("GetUp delivery has ambiguous restored Info identities");
                        resource = id;
                    }
                ESM4::RuntimeGetUpIdle selected{job.mSource.mBase, job.mSource.mIdle,
                    job.mSource.mActorModel, job.mSource.mModel, getUpResourceHash(loaded->fileHash())};
                if (!resource)
                {
                    if (graph.mNextIdentity == std::numeric_limits<std::uint64_t>::max())
                        throw std::overflow_error("GetUp resource identity exhausted");
                    resource = graph.mNextIdentity++;
                    graph.mResources.emplace(resource, selected);
                    staged->mGraphs[actor].emplace(resource, loaded->retainSourceArtifact());
                    infos.emplace(resource, loaded);
                }
                for (auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                         &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
                    if (*slot && (*slot)->mIdentity == request)
                    {
                        (*slot)->mResource = resource;
                        (*slot)->mStatus = ESM4::IdleStatus::Ready;
                    }
                if (selected != graph.mResources.at(resource)) graph.mRequestSelections.emplace(request, selected);
                graph.mPendingRequests.erase(request);
                resources = std::move(staged);
            }
            else
            {
                // Actual native completion removes outstanding ownership even
                // when no Info arrives. The status0 request itself survives.
                if (job.mError)
                {
                    try { std::rethrow_exception(job.mError); }
                    catch (const std::exception& error)
                    { Log(Debug::Warning) << "Native GetUp load failed: " << job.mSource.mModel << ": " << error.what(); }
                    catch (...) { Log(Debug::Warning) << "Native GetUp load failed: " << job.mSource.mModel; }
                }
                graph.mPendingRequests.at(request).mLoadPending = false;
            }
            auto state = MWMechanics::combatService(gameWorld)->prepareGetUpPlayback(actor, std::move(next));
            // A failed preparation/publication retains the completed job; it
            // must not resubmit IO or clear outstanding ownership for a retry.
            if (!state || !state->commit()) break;
            gameWorld.runtimeStorage()->mOblivionGetUpResources.swap(resources);
            jobs.erase(it);
            ++admitted;
        }
        return admitted;
    }

    Nif::NiTransform World::Game::recoveryPlacement(const World& gameWorld, const Ptr& actor)
    {
        if (actor.getType() == ESM::REC_CREA4)
        {
            const auto placement = ESM4::creaturePlacementRoot(actor.getRefData().getPosition(),
                actor.getCellRef().getScale(), actor.get<ESM4::Creature>()->mBase->mBaseScale);
            if (placement) return *placement;
        }
        if (actor.getType() == ESM::REC_NPC_4)
        {
            const auto placement = MWRender::resolveOblivionActorDropPlacement(actor, gameWorld.mStore);
            if (placement) return *placement;
        }
        if (gameWorld.mPlayer && actor == gameWorld.mPlayer->getPlayer())
        {
            const auto base = MWWorld::Game::getReferenceBaseKey(gameWorld, ESM::FormKey::dynamic("player", 1));
            const auto* npc = base ? gameWorld.mStore.search<ESM4::Npc>(*base) : nullptr;
            const auto* race = npc ? gameWorld.mStore.get<ESM4::Race>().search(npc->mRace) : nullptr;
            if (npc && race)
            {
                const bool female = npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female;
                const auto placement = ESM4::npcPlacementRoot(actor.getRefData().getPosition(), actor.getCellRef().getScale(),
                    ESM4::NpcPlacementMorphology{female ? race->mWeightFemale : race->mWeightMale,
                        female ? race->mHeightFemale : race->mHeightMale});
                if (placement) return *placement;
            }
        }
        throw std::invalid_argument("recovery requires native actor placement");
    }

    bool World::Game::updateActorRecovery(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty() || animation.getPtr() != actor
            || !std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("recovery requires its actor renderer and finite duration");
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached) return false;
        auto& service = *MWMechanics::combatService(gameWorld);
        const auto key = actor == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                               : actor.getCellRef().getFormKey();
        const auto* values = service.findActorValues(key); const auto* life = service.findActorLife(key);
        if (!values || !life || values->mProcess == ESM4::ActorValueProcess::Low) return false;
        const bool dead = life->mPhase == ESM4::ActorLifePhase::Dead;
        const auto previousGraph = dead ? service.getUpPlayback(key) : std::nullopt;
        if (previousGraph && (!previousGraph->mResources.empty() || !previousGraph->mPendingRequests.empty()
                || previousGraph->mPhysicalHit))
        {
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate stopped;
            stopped.mPlayback.mNextIdentity = previousGraph->mNextIdentity;
            stopped.mKnockedState = ESM4::Knocked::Upright; stopped.mAction = ESM4::ProcessAction::Idle;
            stopped.mClock = service.findAnimationClock(key); stopped.mResetCombat = true;
            const auto random = service.combatRandomState(); stopped.mRandom = {random, random, 0};
            auto state = service.prepareGetUpPlayback(key, std::move(stopped));
            auto scene = animation.prepareNativeSequenceLayers({});
            auto resources = gameWorld.runtimeStorage()->mOblivionGetUpResources ? std::make_shared<OblivionGetUpResources>(*gameWorld.runtimeStorage()->mOblivionGetUpResources)
                                                   : std::make_shared<OblivionGetUpResources>();
            resources->mActors.erase(key); resources->mGraphs.erase(key); resources->mLoadedInfos.erase(key);
            if (!state || !scene || !state->isValid() || !scene->isValid())
                throw std::invalid_argument("recovery death cleanup changed during preparation");
            if (animation.hasPhysicalPose() && gameWorld.mPhysics && gameWorld.mPhysics->hasActorRagdoll(actor))
            {
                std::vector<NifBullet::RagdollNativeKnockdownControllerSetupRequest> down;
                for (const auto& body : gameWorld.mPhysics->actorRagdollDefinition(actor).mBodies)
                    down.push_back({body.mNodeRecord, {}, .1f});
                gameWorld.mPhysics->prepareActorRagdollKnockdownControllerSetup(actor, down, {0, .1f});
            }
            if (!state->commit() || !scene->commit()) throw std::logic_error("recovery death cleanup publication changed");
            gameWorld.runtimeStorage()->mOblivionGetUpResources = std::move(resources);
            values = service.findActorValues(key); life = service.findActorLife(key);
            if (!values || !life) throw std::logic_error("death cleanup lost actor authority");
        }
        const auto fatigue = actor == gameWorld.getPlayerPtr() ? service.getPlayerValue(ESM4::AV::Fatigue)
                                                               : service.getNonPlayerValue(actor, ESM4::AV::Fatigue);
        const auto paralysis = service.getProcessParalysis(key);
        auto raw = service.getProcessKnockedState(key);
        const auto hitGraph = service.getUpPlayback(key);
        const bool physicalHit = hitGraph && hitGraph->mPhysicalHit;
        const bool pendingHit = physicalHit && !hitGraph->mPhysicalHit->mApplied;
        if (!dead && (raw == ESM4::Knocked::HitDown || raw == ESM4::Knocked::HitEntry) && !physicalHit) return false;
        // Initial restore is observational. A pending contact must retain its
        // exact saved owner until the first advancing frame applies the force.
        if (pendingHit && duration == 0) return true;
        // A sleeper already has an authored full-body furniture pose.
        const bool scriptDown = scriptHost(gameWorld) && scriptHost(gameWorld)->isUnconscious(key)
            && MWWorld::Game::getSitting(gameWorld, key, actor) != 1;
        const bool incapacitated = dead || scriptDown || ESM4::requiresIncapacitation(fatigue, paralysis != 0,
            life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious);
        if (!raw && !incapacitated) return false;
        const auto previous = service.actorRagdoll(key);
        if (duration == 0 && !previous && (dead || !raw)) return false;
        if (!animation.hasPhysicalPose()
            && (previous || pendingHit || dead || (raw == ESM4::Knocked::Upright && incapacitated)))
        {
            if (!gameWorld.mPhysics) throw std::invalid_argument("recovery requires World physics");
            auto model = previous ? VFS::Path::Normalized(previous->mModel) : actor.getClass().getCorrectedModel(actor);
            if (!previous && actor == gameWorld.getPlayerPtr() && actor.getType() == ESM::REC_NPC_
                && !actor.get<ESM::NPC>()->mBase->mModel.empty())
                model = Misc::ResourceHelpers::correctActorModelPath(
                    Misc::ResourceHelpers::correctMeshPath(actor.get<ESM::NPC>()->mBase->mModel.getNormalized()),
                    gameWorld.mResourceSystem->getVFS());
            // A save can outlive the archive that supplied a corpse's skeleton. Keep its
            // last physical pose for that asset and use the ordinary death presentation
            // while a different NIF wins. Compare before constructing a bound ragdoll.
            if (dead && previous && previous->mBase == values->mBase
                && previous->mAssetHash != Misc::StringUtils::toHex(gameWorld.mResourceSystem->getNifFileManager()->get(model)->mHash))
                return false;
            const auto source = animation.captureNativePhysicalSource(model);
            if (dead && !source) return false; // Retain legacy death handling for models without physical bodies.
            if (!source || source->definition()->mBodies.empty())
                throw std::invalid_argument("recovery requires the rendered actor's physical NIF");
            const auto placement = MWWorld::Game::recoveryPlacement(gameWorld, actor);
            const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
            std::vector<std::uint32_t> filters;
            for (const auto& body : source->definition()->mBodies)
                filters.push_back(body.mInfoFilter.mLayer | (std::uint32_t(body.mInfoFilter.mFlags) << 8)
                    | (std::uint32_t(body.mInfoFilter.mGroup) << 16));
            auto definition = std::make_shared<const NifBullet::ActorRagdollDefinition>(
                NifBullet::ragdollDefinitionWithNativeScaledProperties(
                    NifBullet::ragdollDefinitionWithNativeLinkedBlendState(*source->definition(), filters,
                        configuration.mPostLink), placement.mScale));
            const std::weak_ptr<const char> worldIdentity = gameWorld.mWorldLifetime;
            const auto actorIdentity = actor.getRefData().prepareRuntimeIdentity();
            auto renderer = animation.prepareNativeScene(*definition, placement,
                [&gameWorld, worldIdentity, actorIdentity, definition, placement](const Ptr& owner, const auto&, unsigned) {
                    MWRender::Animation::NativeSceneFrame frame; frame.mPlacement = placement;
                    if (worldIdentity.expired() || actorIdentity.expired() || !gameWorld.mPhysics
                        || !gameWorld.mPhysics->hasActorRagdoll(owner)) return frame;
                    frame.mPlacement = MWWorld::Game::recoveryPlacement(gameWorld, owner);
                    if (frame.mPlacement.mScale != placement.mScale)
                        throw std::invalid_argument("physical recovery actor scale changed");
                    const auto time = MWMechanics::combatService(gameWorld)->actorManagerTime();
                    const auto dt = gameWorld.runtimeStorage()->mOblivionPhysicalFrameSeconds;
                    const auto bodies = gameWorld.mPhysics->captureActorRagdoll(owner);
                    const auto blends = gameWorld.mPhysics->captureActorRagdollBlendStates(owner);
                    frame.mCollision = [&gameWorld, owner, definition, bodies, blends, time, dt](std::uint32_t node,
                        const Nif::NiTransform& animated) {
                        using Result = SceneUtil::NifSceneTraversal::CollisionResult;
                        const auto body = std::find_if(definition->mBodies.begin(), definition->mBodies.end(),
                            [&](const auto& value) { return value.mNodeRecord == node; });
                        if (body == definition->mBodies.end()) return Result{};
                        auto matrix = animated.mRotation.toOsgMatrix(); matrix.setTrans(animated.mTranslation);
                        matrix = SceneUtil::rigidActorWorldPose(matrix);
                        if (dt > 0 && body->mBlend)
                        {
                            gameWorld.mPhysics->advanceActorRagdollPhysicalNodeControllers(owner, node, time);
                            const auto published = gameWorld.mPhysics->updateActorRagdollBlendSceneNode(owner, node, matrix, dt, 0);
                            if (published)
                            {
                                Result result{published->mCollisionFlags, {}};
                                if (published->mSceneTarget)
                                {
                                    auto target = animated; target.mTranslation = published->mSceneTarget->getTrans();
                                    for (unsigned i = 0; i < 3; ++i) for (unsigned j = 0; j < 3; ++j)
                                        target.mRotation.mValues[i][j] = (*published->mSceneTarget)(j, i);
                                    result.mPhysicalTarget = target;
                                }
                                return result;
                            }
                            return Result{};
                        }
                        // Paused frames project the saved pose/gains without
                        // advancing controllers or writing physical velocities.
                        const auto current = std::find_if(bodies.begin(), bodies.end(),
                            [&](const auto& value) { return value.mRecord == body->mRecord; });
                        if (current == bodies.end()) throw std::invalid_argument("recovery lost a physical body");
                        const auto q = current->mPose.getRotation(); const auto p = current->mPose.getOrigin();
                        NifBullet::RagdollNativeTargetPose physical{{float(p.x() / NifBullet::RagdollNativeLengthScale),
                            float(p.y() / NifBullet::RagdollNativeLengthScale), float(p.z() / NifBullet::RagdollNativeLengthScale)},
                            {float(q.x()), float(q.y()), float(q.z()), float(q.w())}};
                        physical = NifBullet::ragdollNativeSceneTargetFromBodyPose(physical, *body);
                        auto projected = NifBullet::ragdollBoneWorldFromNativePose(physical);
                        auto flags = body->mCollisionFlags;
                        const auto blend = std::find_if(blends.begin(), blends.end(),
                            [&](const auto& value) { return value.mBodyRecord == body->mRecord; });
                        if (blend != blends.end())
                        {
                            flags = blend->mCollisionFlags;
                            if (blend->mGains.mHierarchy >= 1) return Result{flags, {}};
                            if (blend->mGains.mHierarchy > 0)
                                projected = NifBullet::ragdollNativeBlendPoseTargets(physical, matrix,
                                    blend->mGains.mHierarchy, flags).mSceneTarget;
                        }
                        auto target = animated; target.mTranslation = projected.getTrans();
                        for (unsigned i = 0; i < 3; ++i) for (unsigned j = 0; j < 3; ++j)
                            target.mRotation.mValues[i][j] = projected(j, i);
                        return Result{flags, target};
                    };
                    return frame;
                }, gameWorld.mRendering ? gameWorld.mRendering->getLightRoot() : nullptr, animation.captureNativeAnimationDefaults(*source));
            const auto poses = NifBullet::ragdollBodyWorldPoses(*definition, renderer->initialBones(),
                Nif::NativeTransformPrecision::Single);
            // GetUp updates the same owned native filter words as Down.
            // Give fresh graphs a free nonzero group; snapshot restoration
            // below retains the saved words rather than allocating new IDs.
            NifBullet::RagdollInternalCollisionFilter internal;
            std::set<std::uint16_t> usedGroups;
            for (const auto& owner : gameWorld.mPhysics->actorRagdollOwners())
            {
                const auto ownerKey = owner == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                                              : owner.getCellRef().getFormKey();
                if (const auto cached = service.actorRagdoll(ownerKey); cached && cached->mInternalFilters)
                    for (const auto& filter : *cached->mInternalFilters)
                        usedGroups.insert(static_cast<std::uint16_t>(filter.mPackedFilter >> 16));
            }
            internal.mSystemGroup = NifBullet::FirstRagdollSystemGroup;
            while (usedGroups.contains(internal.mSystemGroup))
            {
                internal.mSystemGroup = NifBullet::nextRagdollSystemGroup(internal.mSystemGroup);
                if (internal.mSystemGroup == NifBullet::FirstRagdollSystemGroup)
                    throw std::overflow_error("recovery collision groups exhausted");
            }
            auto bodies = gameWorld.mPhysics->prepareActorRagdoll(actor, *definition, NifBullet::RagdollNativeLengthScale,
                poses, MWPhysics::CollisionType_Actor,
                MWPhysics::CollisionType_World | MWPhysics::CollisionType_HeightMap | MWPhysics::CollisionType_Actor,
                &internal, MWPhysics::ActorRagdollCapsulePolicy::Retain);
            if (previous)
                MWPhysics::restoreNativeActorRagdollSnapshot(bodies->physics(), *previous, values->mBase,
                    model.value(), *definition);
            else if (!pendingHit)
            {
                std::vector<NifBullet::RagdollNativeKnockdownControllerSetupRequest> down;
                for (std::size_t i = 0; i < definition->mBodies.size(); ++i)
                    down.push_back({definition->mBodies[i].mNodeRecord, {},
                        ESM4::physicalBlendDurationForFilter(configuration.mDurations, filters[i], false)});
                const auto& profile = configuration.mProfiles.mDefault;
                bodies->physics().prepareNativeKnockdownControllerSetup(down,
                    {profile.mPassOutForce, profile.mPassOutTime});
            }
            if (pendingHit)
            {
                const auto hit = MWPhysics::prepareNativeActorPhysicalHitSnapshot(
                    MWPhysics::captureNativeActorRagdollSnapshot(bodies->physics(), values->mBase, model.value(), *definition),
                    *definition, *hitGraph->mPhysicalHit);
                MWPhysics::restoreNativeActorRagdollSnapshot(bodies->physics(), hit, values->mBase, model.value(), *definition);
            }
            auto cache = service.prepareActorRagdollUpdate(key, previous,
                MWPhysics::captureNativeActorRagdollSnapshot(bodies->physics(), values->mBase, model.value(), *definition));
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate entering;
            entering.mPlayback = service.getUpPlayback(key).value_or(ESM4::RuntimeGetUpPlayback{});
            if (pendingHit) entering.mPlayback.mPhysicalHit->mApplied = true;
            entering.mClock = service.findAnimationClock(key);
            entering.mKnockedState
                = raw ? raw : (paralysis ? ESM4::Knocked::Incapacitated : ESM4::Knocked::FatigueEntry);
            entering.mAction = previous && !pendingHit ? values->mProcessAction
                                                       : std::optional<std::int16_t>(ESM4::ProcessAction::Idle);
            entering.mResetCombat = true;
            const auto random = service.combatRandomState(); entering.mRandom = {random, random, 0};
            auto state = dead ? nullptr : service.prepareGetUpPlayback(key, std::move(entering));
            auto* peer = animation.getPlaybackPeer();
            auto first = peer ? peer->prepareNativeSequenceLayers({}) : nullptr;
            if ((!dead && (!state || !state->isValid())) || !cache || !cache->isValid()
                || !renderer->isValid() || !bodies->isValid() || (peer && (!first || !first->isValid())))
                throw std::invalid_argument("recovery body changed during preparation");
            if (!bodies->commit() || !animation.commitNativeScene(*renderer) || !cache->commit()
                || (!dead && !state->commit()))
                throw std::logic_error("recovery body publication changed");
            if (first && !first->commit()) throw std::logic_error("recovery first-person reset changed");
            raw = service.getProcessKnockedState(key);
            Log(Debug::Verbose) << (dead ? "M15 death body admitted: actor=" : "M15 recovery body admitted: actor=")
                                << key.serialize()
                                << " state=" << unsigned(raw) << " restored=" << bool(previous);
        }
        // A corpse keeps its physical owner and saved blend state, without a
        // recovery graph or any route back into GetUp selection.
        if (dead) return false;
        if (pendingHit && !service.getUpPlayback(key)->mPhysicalHit->mApplied)
        {
            // A recovered actor can retain its physical renderer/body. Reuse
            // that owner for the next contact instead of admitting another rig.
            if (!gameWorld.mPhysics || !previous || !gameWorld.mPhysics->hasActorRagdoll(actor))
                throw std::invalid_argument("physical hit lost its existing body");
            const auto definition = gameWorld.mPhysics->actorRagdollDefinition(actor);
            auto hit = MWPhysics::prepareNativeActorPhysicalHitSnapshot(
                gameWorld.mPhysics->captureActorRagdollSnapshot(actor, values->mBase, previous->mModel),
                definition, *hitGraph->mPhysicalHit);
            auto cache = service.prepareActorRagdollUpdate(key, previous, hit);
            MWMechanics::OblivionCombatService::GetUpPlaybackUpdate applied;
            applied.mPlayback = *hitGraph; applied.mPlayback.mPhysicalHit->mApplied = true;
            applied.mClock = service.findAnimationClock(key); applied.mKnockedState = raw;
            applied.mAction = ESM4::ProcessAction::Idle; applied.mResetCombat = true;
            const auto random = service.combatRandomState(); applied.mRandom = {random, random, 0};
            auto state = service.prepareGetUpPlayback(key, std::move(applied));
            auto scene = animation.prepareNativeSequenceLayers({});
            auto* peer = animation.getPlaybackPeer();
            auto first = peer ? peer->prepareNativeSequenceLayers({}) : nullptr;
            if (!state || !state->isValid() || !cache || !cache->isValid() || !scene || !scene->isValid()
                || (peer && (!first || !first->isValid())))
                throw std::invalid_argument("physical hit body changed during preparation");
            gameWorld.mPhysics->restoreActorRagdollSnapshot(actor, hit, values->mBase, previous->mModel);
            if (!cache->commit() || !state->commit() || !scene->commit() || (first && !first->commit()))
                throw std::logic_error("physical hit publication changed");
        }
        if (raw == ESM4::Knocked::FatigueEntry || (raw == ESM4::Knocked::HitEntry && duration > 0))
        {
            const auto snapshot = service.actorRagdoll(key);
            if (!snapshot || !gameWorld.mPhysics) throw std::invalid_argument("knockdown has no physical owner");
            const auto source = animation.captureNativePhysicalSource(VFS::Path::toNormalized(snapshot->mModel));
            if (!source) throw std::invalid_argument("knockdown lost its rendered source");
            const auto root = NifBullet::loadActorRagdollRootBlend(*gameWorld.mResourceSystem->getNifFileManager()->get(source->model()),
                source->reactionRootRecord());
            std::optional<float> gain;
            if (root)
                for (const auto& blend : gameWorld.mPhysics->captureActorRagdollBlendStates(actor))
                    if (blend.mBodyRecord == root->mBodyRecord) gain = blend.mGains.mHierarchy;
            if (ESM4::knockdownBlendEntryReady(source->reactionRootRecord().has_value(), gain))
            {
                const auto next
                    = raw == ESM4::Knocked::HitEntry ? ESM4::Knocked::HitDown : ESM4::Knocked::Incapacitated;
                service.setProcessKnockedState(key, next);
                Log(Debug::Verbose) << "M15 recovery transition: actor=" << key.serialize()
                                    << " from=" << unsigned(raw) << " to=" << next;
                raw = next;
            }
        }
        if (raw == ESM4::Knocked::HitDown && physicalHit && duration > 0)
        {
            const auto action = ESM4::resolvePhysicalHitRecovery({hitGraph->mPhysicalHit->mStartedHour,
                gameWorld.getTimeStamp().getHour(), gameWorld.mTimeManager->getGameTimeScale(), fatigue, paralysis != 0});
            std::optional<float> height;
            if (action == ESM4::PhysicalHitRecoveryAction::CheckRootHeight)
                if (const auto bone = animation.captureNativeNodeWorldPose("Bip01 NonAccum",
                        MWWorld::Game::recoveryPlacement(gameWorld, actor)))
                    height = bone->mTranslation.z() - actor.getRefData().getPosition().pos[2];
            if (action == ESM4::PhysicalHitRecoveryAction::GetUp
                || (action == ESM4::PhysicalHitRecoveryAction::CheckRootHeight
                    && ESM4::physicalHitRootHeightReady(height)))
                service.setProcessKnockedState(
                    key, ESM4::Knocked::Incapacitated); // Existing selector observes native GetUp state3.
        }
        if (duration > 0 && (raw == ESM4::Knocked::HitDown || raw == ESM4::Knocked::Incapacitated)
            && life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious)
        {
            const bool essential = actor.getClass().isEssential(actor);
            const auto settings = resolveOblivionEssentialRecoverySettings(gameWorld.mStore);
            const bool recovered = actor == gameWorld.getPlayerPtr()
                ? service.advancePlayerEssentialRecovery(*gameWorld.mPlayer, duration, raw, essential, settings, gameWorld.getGodModeState())
                : service.advanceNonPlayerEssentialRecovery(actor, duration, raw, essential, settings);
            if (recovered)
                Log(Debug::Verbose) << "M15 essential recovery completed: actor=" << key.serialize()
                                    << " phase=" << unsigned(service.findActorLife(key)->mPhase);
        }
        if (MWWorld::Game::advanceGetUpPlayback(gameWorld, animation, actor, duration)) return true;
        service.advanceAnimationClock(key, duration);
        return true;
    }

    bool World::Game::advanceGetUpPlayback(World& gameWorld, MWRender::Animation& animation, const Ptr& actor, float duration)
    {
        if (!MWMechanics::combatService(gameWorld) || actor.isEmpty() || animation.getPtr() != actor
            || !std::isfinite(duration) || duration < 0)
            throw std::invalid_argument("GetUp frame requires its actor renderer and finite duration");
        if (gameWorld.mRetainedSimulation && !gameWorld.mRetainedSimulation->mDetached) return false;
        auto& service = *MWMechanics::combatService(gameWorld);
        const auto key = actor == gameWorld.getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                                               : actor.getCellRef().getFormKey();
        const auto* values = service.findActorValues(key);
        const auto* life = service.findActorLife(key);
        if (!values || !life || values->mProcess == ESM4::ActorValueProcess::Low) return false;
        const auto raw = service.getProcessKnockedState(key);
        if (raw != ESM4::Knocked::Incapacitated && raw != ESM4::Knocked::GetUpPending
            && raw != ESM4::Knocked::GetUpPlaying)
            return false;
        const auto savedGraph = service.getUpPlayback(key);
        if (duration == 0 && !savedGraph) return false;
        const float fatigue = actor == gameWorld.getPlayerPtr() ? service.getPlayerValue(ESM4::AV::Fatigue)
                                                                : service.getNonPlayerValue(actor, ESM4::AV::Fatigue);
        const bool incapacitated = (scriptHost(gameWorld) && scriptHost(gameWorld)->isUnconscious(key))
            || ESM4::requiresIncapacitation(fatigue, service.getProcessParalysis(key) != 0,
            life->mPhase == ESM4::ActorLifePhase::EssentialUnconscious);
        MWMechanics::OblivionCombatService::GetUpPlaybackUpdate next;
        next.mPlayback = savedGraph.value_or(ESM4::RuntimeGetUpPlayback{});
        next.mKnockedState = raw; next.mAction = values->mProcessAction;
        next.mResetCombat = service.findMeleeState(key) != nullptr;
        const float previousClock = service.animationClock(key);
        next.mClock = duration > 0 ? std::optional(ESM4::advanceMeleeAnimationClock(previousClock, duration))
                                  : service.findAnimationClock(key);
        const auto seed = service.combatRandomState(); next.mRandom = {seed, seed, 0};
        auto& graph = next.mPlayback;
        auto resources = gameWorld.runtimeStorage()->mOblivionGetUpResources ? std::make_shared<OblivionGetUpResources>(*gameWorld.runtimeStorage()->mOblivionGetUpResources)
                                               : std::make_shared<OblivionGetUpResources>();
        resources->mCache = gameWorld.runtimeStorage()->mOblivionIdleResourceCache;
        const auto allocate = [&]() {
            if (graph.mNextIdentity == std::numeric_limits<std::uint64_t>::max())
                throw std::overflow_error("GetUp identity exhausted");
            return graph.mNextIdentity++;
        };
        const auto metadata = [&](std::uint64_t resource) -> const SceneUtil::ControllerSequenceMetadata& {
            return resources->mGraphs.at(key).at(resource)->metadata();
        };
        const auto textKeys = [](const auto& source) {
            std::vector<ESM4::MeleeTextKey> result;
            for (const auto& [time, text] : source.mTextKeys) result.push_back({time, text});
            return result;
        };
        const auto retire = [&](std::uint64_t id) {
            if (!id) return;
            auto& sequence = graph.mSequences.at(id);
            if (sequence.mState.mInactive || sequence.mState.mRetirement) return;
            const auto& source = metadata(sequence.mResource);
            sequence.mState = ESM4::retireNativeClampSequence(sequence.mState, source.mFrequency,
                ESM4::meleeBlendDuration({}, ESM4::meleeBlendFrames(textKeys(source))),
                sequence.mTransitionFrame);
            if (graph.mResidentSequence == id) graph.mResidentSequence = 0;
        };
        bool startPhysical = false;
        float startKey = 0;
        const auto legacy
            = raw == ESM4::Knocked::GetUpPending && !service.getUpPlayback(key) ? service.getUpIdle(key) : std::nullopt;
        if (duration > 0
            && ((!incapacitated && raw == ESM4::Knocked::Incapacitated)
                || (raw == ESM4::Knocked::GetUpPending && !graph.mRequests.mPrimary && legacy)))
        {
            OblivionNativeIdleSelection selected{key, {}, {}, {}, seed, seed, 0};
            if (legacy)
                selected = {key, legacy->mActorModel, legacy->mIdle, legacy->mModel, seed, seed, 0};
            else
            {
                try
                {
                    selected = MWWorld::Game::prepareGetUpIdle(gameWorld, actor);
                }
                catch (const OblivionGetUpConditionUnavailable& error)
                {
                    // Use the existing recovery without a selected idle. Keep
                    // the actor's condition failure from aborting world updates.
                    Log(Debug::Warning) << "M15 GetUp actor=" << key.serialize() << ": " << error.what();
                }
            }
            next.mResetCombat = true; next.mAction = ESM4::ProcessAction::Idle;
            next.mRandom = {selected.mExpectedRandomState, selected.mNextRandomState, selected.mRandomDraws};
            if (selected.mIdle.isNull()) next.mKnockedState = ESM4::Knocked::Upright;
            else
            {
                const auto request = allocate();
                auto change = ESM4::replaceNativeIdleRequest(graph.mRequests, graph.mResidentSequence,
                    ESM4::makeNativeIdleRequest(request, 0));
                for (const auto& effect : change.mEffects)
                {
                    retire(effect.mRequest.mSequence);
                    if (effect.mKind != ESM4::NativeIdleRequestEffectKind::DestroyRequest) continue;
                    if (effect.mRequest.mSequence)
                    {
                        graph.mSequences.at(effect.mRequest.mSequence).mManaged = false;
                        if (graph.mCachedSequence == effect.mRequest.mSequence) graph.mCachedSequence = 0;
                    }
                    graph.mRequestSelections.erase(effect.mRequest.mIdentity);
                    graph.mPendingRequests.erase(effect.mRequest.mIdentity);
                }
                graph.mRequests = std::move(change.mSlots);
                const auto info = gameWorld.runtimeStorage()->mOblivionIdleResourceCache ? gameWorld.runtimeStorage()->mOblivionIdleResourceCache->find(selected.mModel) : nullptr;
                if (info)
                {
                    std::uint64_t resource = 0;
                    for (const auto& [id, held] : resources->mLoadedInfos[key])
                        if (held == info)
                        {
                            if (resource) throw std::invalid_argument("ambiguous GetUp loaded identity");
                            resource = id;
                        }
                    ESM4::RuntimeGetUpIdle binding{values->mBase, selected.mIdle, selected.mActorModel,
                        selected.mModel, getUpResourceHash(info->fileHash())};
                    if (!resource)
                    {
                        resource = allocate(); graph.mResources.emplace(resource, binding);
                        resources->mGraphs[key].emplace(resource, info->retainSourceArtifact());
                        resources->mLoadedInfos[key].emplace(resource, info);
                    }
                    graph.mRequests.mPrimary = ESM4::makeNativeIdleRequest(request, resource);
                    if (binding != graph.mResources.at(resource)) graph.mRequestSelections.emplace(request, binding);
                }
                else graph.mPendingRequests.emplace(request, ESM4::RuntimeGetUpPendingRequest{
                    values->mBase, selected.mIdle, selected.mActorModel, selected.mModel, true});
                next.mKnockedState = ESM4::Knocked::GetUpPending;
            }
        }
        else if (duration > 0 && raw == ESM4::Knocked::GetUpPending && ESM4::nativeIdleRequestReady(graph.mRequests)
            && (!graph.mResidentSequence || (!graph.mSequences.at(graph.mResidentSequence).mState.mTiming.mEasing
                && !graph.mSequences.at(graph.mResidentSequence).mState.mRetirement)))
        {
            auto& request = *graph.mRequests.mPrimary;
            const auto& source = metadata(request.mResource);
            const auto keys = ESM4::reactionKeyTimes(textKeys(source));
            if (source.mCycleType != 2 || ESM4::nativeGetUpSequenceGroup(source.mSequenceName) != 2
                || keys.mMatchedCount != 2 || source.mFrequency <= 0)
                throw std::invalid_argument("GetUp requires a clamp SpecialIdle with Start/End keys");
            std::uint64_t sequence = graph.mCachedSequence;
            if (!sequence || graph.mSequences.at(sequence).mResource != request.mResource)
            {
                sequence = allocate();
                ESM4::RuntimeGetUpSequence created; created.mResource = request.mResource;
                graph.mSequences.emplace(sequence, std::move(created));
                graph.mCachedSequence = sequence;
            }
            auto& ni = graph.mSequences.at(sequence); ni.mState = {}; ni.mManaged = true;
            ni.mTransitionFrame.reset(); ni.mPoseSnapshot.reset();
            ni.mState.mTiming.mEasing = true;
            ni.mState.mTiming.mEaseEnd = ESM4::meleeBlendDuration({}, ESM4::meleeBlendFrames(textKeys(source)));
            if (ni.mState.mTiming.mEaseEnd <= 0) ni.mState.mTiming.mEasing = false;
            // Actor clocks use seconds; an authored nonzero KF start must not
            // add a dead interval before playback begins.
            ni.mState.mTiming.mOffset = source.mStartTime / source.mFrequency - previousClock;
            ni.mState.mTiming.mEaseStart = previousClock;
            ni.mState.mTiming.mEaseEnd += previousClock;
            ni.mState.mTiming.mLastInput = source.mStartTime / source.mFrequency;
            ni.mState.mTiming.mWeightedTime = ni.mState.mTiming.mOutputTime = source.mStartTime;
            const auto started = ESM4::startNativeIdleRequest(request, true, sequence, -1, 0);
            request = started.mRequest; next.mAction = started.mAction;
            graph.mResidentSequence = graph.mActionSequence = started.mActionSequence;
            next.mKnockedState = ESM4::Knocked::GetUpPlaying; next.mResetCombat = true;
            startPhysical = animation.hasPhysicalPose(); startKey = keys.mTimes[0];
        }
        else if (duration > 0 && raw == ESM4::Knocked::GetUpPending && !graph.mRequests.mPrimary
            && !graph.mRequests.mSecondary)
            next.mKnockedState = ESM4::Knocked::Incapacitated;

        for (auto& [id, sequence] : graph.mSequences)
        {
            if (duration == 0 || sequence.mState.mInactive) continue;
            const auto& source = metadata(sequence.mResource);
            const auto keys = ESM4::reactionKeyTimes(textKeys(source));
            const std::array<float, 2> seconds{keys.mTimes[0] / source.mFrequency, keys.mTimes[1] / source.mFrequency};
            const auto retirement = ESM4::meleeBlendDuration({}, ESM4::meleeBlendFrames(textKeys(source)));
            sequence.mState = id == graph.mResidentSequence
                ? ESM4::advanceNativeResidentClampSequence(sequence.mState, previousClock, *next.mClock,
                    source.mFrequency, source.mStartTime, source.mStopTime, seconds, retirement,
                    false, sequence.mTransitionFrame)
                : ESM4::advanceNativeClampSequence(sequence.mState, *next.mClock, source.mFrequency,
                    source.mStartTime, source.mStopTime, seconds, retirement, false, sequence.mTransitionFrame);
            if (!sequence.mState.mTiming.mEasing)
            { sequence.mTransitionFrame.reset(); sequence.mPoseSnapshot.reset(); }
            if (sequence.mState.mRetirement || sequence.mState.mInactive)
                if (graph.mResidentSequence == id) graph.mResidentSequence = 0;
        }
        if (duration > 0 && graph.mRequests.mPrimary && graph.mRequests.mPrimary->mStatus == ESM4::IdleStatus::Playing)
        {
            auto& request = *graph.mRequests.mPrimary;
            const auto done = ESM4::completeNativeIdleRequest(request,
                graph.mSequences.at(request.mSequence).mState.mInactive ? 0u : 1u,
                next.mAction.value_or(ESM4::ProcessAction::Idle));
            request = done.mRequest; next.mAction = done.mAction;
            if (done.mCompleted) graph.mActionSequence = 0;
        }
        if (duration > 0 && raw == ESM4::Knocked::GetUpPlaying && ESM4::nativeIdleRequestDone(graph.mRequests))
            next.mKnockedState = ESM4::Knocked::Upright;

        std::set<std::uint64_t> liveRequests, infos, usedResources;
        for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                 &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
            if (*slot)
            {
                liveRequests.insert((*slot)->mIdentity);
                if ((*slot)->mResource) infos.insert((*slot)->mResource);
            }
        std::erase_if(graph.mPendingRequests, [&](const auto& entry) { return !liveRequests.contains(entry.first); });
        std::erase_if(graph.mRequestSelections, [&](const auto& entry) { return !liveRequests.contains(entry.first); });
        std::erase_if(graph.mSequences, [&](const auto& entry) {
            if (entry.second.mManaged) return false;
            for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                     &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
                if (*slot && (*slot)->mSequence == entry.first) return false;
            return true;
        });
        usedResources = infos;
        for (const auto& [id, sequence] : graph.mSequences) usedResources.insert(sequence.mResource);
        std::erase_if(graph.mResources, [&](const auto& entry) { return !usedResources.contains(entry.first); });
        std::erase_if(resources->mGraphs[key], [&](const auto& entry) { return !usedResources.contains(entry.first); });
        std::erase_if(resources->mLoadedInfos[key], [&](const auto& entry) { return !infos.contains(entry.first); });
        resources->mActors.erase(key);
        std::vector<const MWRender::Animation::NativeIdleResource*> sources;
        std::vector<std::uint64_t> projecting;
        for (const auto& [id, sequence] : graph.mSequences)
            if (!sequence.mState.mInactive)
            {
                projecting.push_back(id); sources.push_back(resources->mGraphs.at(key).at(sequence.mResource).get());
            }
        auto bindings = animation.prepareNativeIdleSources(sources);
        if (!bindings) throw std::invalid_argument("GetUp cannot bind its actor scene");
        std::vector<MWRender::Animation::NativeSequenceLayer> layers;
        for (std::size_t i = 0; i < projecting.size(); ++i)
        {
            const auto& sequence = graph.mSequences.at(projecting[i]); const auto& timing = sequence.mState.mTiming;
            const auto& source = metadata(sequence.mResource);
            const auto ease = sequence.mState.mRetirement
                ? ESM4::sequenceBlendEase(*next.mClock, *sequence.mState.mRetirement->mStartClock,
                    timing.mEaseEnd, true)
                : timing.mEasing ? ESM4::sequenceBlendEase(*next.mClock, *timing.mEaseStart, timing.mEaseEnd, false) : 1.f;
            if (sequence.mPoseSnapshot)
                layers.push_back({bindings->group(i), MWRender::BlendMask_All, 0, 1, 1 - ease, false,
                    std::make_shared<const ESM4::RuntimeMeleePoseSnapshot>(*sequence.mPoseSnapshot)});
            const auto& bound = bindings->metadata(i);
            const MWMechanics::OblivionMeleeSequenceMetadata coordinates{bindings->group(i), source.mFrequency,
                source.mStartTime, source.mStopTime, bound.mTimelineStart, bound.mTimelineStop};
            layers.push_back({bindings->group(i), MWRender::BlendMask_All,
                coordinates.rendererTime(timing.mOutputTime), source.mWeight, ease});
        }
        for (auto& layer : layers) layer.mDefaultPose = animation.nativeSceneAnimationDefaults();
        auto scene = animation.prepareNativeSequenceLayers(layers, std::move(bindings));
        auto* peer = animation.getPlaybackPeer();
        auto first = peer ? peer->prepareNativeSequenceLayers({}) : nullptr;
        auto state = service.prepareGetUpPlayback(key, std::move(next));
        if (!scene || !state || !scene->isValid() || !state->isValid() || (peer && (!first || !first->isValid())))
            throw std::invalid_argument("GetUp frame changed during preparation");
        const auto publish = [&] {
            if (!state->commit() || !scene->commit()) throw std::logic_error("GetUp publication lost its prepared owner");
            if (first && !first->commit()) throw std::logic_error("GetUp first-person reset changed");
            std::shared_ptr<const OblivionGetUpResources> published = resources;
            gameWorld.runtimeStorage()->mOblivionGetUpResources.swap(published);
        };
        if (startPhysical)
        {
            const auto previous = service.actorRagdoll(key);
            if (!previous || !gameWorld.mPhysics) throw std::invalid_argument("GetUp physical owner is missing");
            const auto source = animation.captureNativePhysicalSource(VFS::Path::toNormalized(previous->mModel));
            if (!source) throw std::invalid_argument("GetUp physical source changed");
            const auto plan = animation.captureNativeGetUpPlan(*source);
            const auto& configuration = MWWorld::Game::getPhysicalBlendConfiguration(gameWorld);
            gameWorld.mPhysics->setupActorRagdollGetUpSnapshot(actor, values->mBase, previous->mModel, plan,
                configuration.mDurations, configuration.mPostLink, startKey, [&](const auto& snapshot) {
                    auto cache = service.prepareActorRagdollUpdate(key, previous, snapshot);
                    if (!cache || !cache->isValid() || !state->isValid() || !scene->isValid())
                        throw std::invalid_argument("GetUp body changed during preparation");
                    if (!cache->commit()) throw std::logic_error("GetUp body publication changed");
                    publish();
                });
        }
        else publish();
        if (service.getProcessKnockedState(key) != raw)
            Log(Debug::Verbose) << "M15 recovery transition: actor=" << key.serialize()
                                << " from=" << unsigned(raw)
                                << " to=" << unsigned(service.getProcessKnockedState(key))
                                << " action=" << service.getProcessAction(key);
        if (service.getProcessKnockedState(key) == 0 && animation.hasPhysicalPose())
            MWWorld::Game::endActorPhysicalPose(gameWorld, animation, actor);
        return true;
    }

    struct World::Game::PreparedOblivionGetUpIdle::Data
    {
        World* mWorld;
        std::weak_ptr<const char> mIdentity;
        std::uint64_t mClearGeneration;
        Ptr mActor;
        OblivionNativeIdleSelection mSelection;
        std::unique_ptr<MWRender::Animation::PreparedNativeIdleSource> mBinding;
        std::unique_ptr<MWMechanics::OblivionCombatService::PreparedGetUpIdle> mState;
        std::shared_ptr<const OblivionGetUpResources> mExpected;
        std::shared_ptr<const OblivionGetUpResources> mNext;
        bool mConsumed = false;
    };
    World::Game::PreparedOblivionGetUpIdle::PreparedOblivionGetUpIdle(std::unique_ptr<Data> data)
        : mData(std::move(data)) {}
    World::Game::PreparedOblivionGetUpIdle::~PreparedOblivionGetUpIdle() = default;
    const OblivionNativeIdleSelection& World::Game::PreparedOblivionGetUpIdle::selection() const
    { return mData->mSelection; }
    bool World::Game::PreparedOblivionGetUpIdle::isValid() const noexcept
    {
        const auto* data = mData.get();
        if (!data || data->mConsumed || data->mIdentity.expired() || !data->mState || !data->mBinding)
            return false;
        const auto& world = *data->mWorld;
        if (data->mIdentity.lock() != world.mWorldLifetime
            || data->mClearGeneration != world.mClearGeneration
            || data->mExpected != world.runtimeStorage()->mOblivionGetUpResources
            || (world.mRetainedSimulation && !world.mRetainedSimulation->mDetached)
            || !data->mState->isValid() || !data->mBinding->isValid()) return false;
        try
        {
            const auto subject = MWWorld::Game::actorQuerySubject(world, data->mSelection.mActor);
            if (!subject || *subject != data->mActor || subject->isInCell() != data->mActor.isInCell()
                || (subject->isInCell() && subject->getCell() != data->mActor.getCell())) return false;
            // IDLE conditions also read draw/equipment/package/World inputs
            // outside actor values. Revalidate the result with the same local
            // CRT seed; this never consumes live RNG or acquires another KF.
            // Saved resource readmission deliberately does not run this path.
            const auto current = MWWorld::Game::prepareGetUpIdle(world, data->mActor);
            const auto& selected = data->mSelection;
            return current.mActor == selected.mActor
                && getUpCString(current.mActorModel) == getUpCString(selected.mActorModel)
                && current.mIdle == selected.mIdle && getUpCString(current.mModel) == getUpCString(selected.mModel)
                && current.mExpectedRandomState == selected.mExpectedRandomState
                && current.mNextRandomState == selected.mNextRandomState
                && current.mRandomDraws == selected.mRandomDraws;
        }
        catch (...) { return false; }
    }
    bool World::Game::PreparedOblivionGetUpIdle::commit() noexcept
    {
        if (!isValid() || !mData->mState->commit()) return false;
        mData->mWorld->runtimeStorage()->mOblivionGetUpResources.swap(mData->mNext);
        mData->mConsumed = true;
        return true;
    }
    std::unique_ptr<World::Game::PreparedOblivionGetUpIdle> World::Game::prepareGetUpIdleRequest(World& gameWorld,
        MWRender::Animation& animation, const Ptr& actor)
    {
        const auto owner = animation.getPtr();
        if (owner != actor || owner.isInCell() != actor.isInCell()
            || (owner.isInCell() && owner.getCell() != actor.getCell()))
            throw std::invalid_argument("GetUp request requires its actor renderer");
        auto data = std::make_unique<PreparedOblivionGetUpIdle::Data>();
        data->mWorld = &gameWorld; data->mIdentity = gameWorld.mWorldLifetime;
        data->mClearGeneration = gameWorld.mClearGeneration; data->mActor = actor;
        data->mSelection = MWWorld::Game::prepareGetUpIdle(gameWorld, actor);
        const auto& selected = data->mSelection;
        if (!selected.mIdle.isNull())
        {
            const auto resource = MWWorld::Game::idleResourceCache(gameWorld).acquire(selected.mModel);
            if (!resource) throw std::invalid_argument("Selected GetUp KF is unavailable or unsupported");
            data->mBinding = animation.prepareNativeIdleSource(*resource);
            if (!data->mBinding) throw std::invalid_argument("Selected GetUp KF cannot bind its actor scene");
            const auto* values = MWMechanics::combatService(gameWorld)->findActorValues(selected.mActor);
            ESM4::RuntimeGetUpIdle idle{values->mBase, selected.mIdle,
                std::string(getUpCString(selected.mActorModel)), std::string(getUpCString(selected.mModel)),
                getUpResourceHash(resource->fileHash())};
            data->mState = MWMechanics::combatService(gameWorld)->prepareGetUpIdle(selected.mActor, idle,
                {selected.mExpectedRandomState, selected.mNextRandomState, selected.mRandomDraws});
            if (!data->mState) throw std::logic_error("GetUp selection became stale during preparation");
            data->mExpected = gameWorld.runtimeStorage()->mOblivionGetUpResources;
            auto next = data->mExpected ? std::make_shared<OblivionGetUpResources>(*data->mExpected)
                                      : std::make_shared<OblivionGetUpResources>();
            next->mCache = gameWorld.runtimeStorage()->mOblivionIdleResourceCache;
            next->mActors.insert_or_assign(selected.mActor, std::pair{std::move(idle), resource});
            data->mNext = std::move(next);
        }
        // Null IDLE selections retain their staged random transition for the
        // caller's distinct reset path, but this ready-resource commit rejects them.
        return std::unique_ptr<PreparedOblivionGetUpIdle>(new PreparedOblivionGetUpIdle(std::move(data)));
    }

    std::shared_ptr<const OblivionGetUpResources> World::Game::prepareGetUpResources(const World& gameWorld,
        const ESM4::RuntimeState& state, const ESMStore* incoming)
    {
        if (state.mNativeGetUpIdles.empty() && state.mNativeGetUpPlayback.empty()) return {};
        if (!gameWorld.mResourceSystem) throw std::invalid_argument("Saved GetUp has no resource service");
        auto result = std::make_shared<OblivionGetUpResources>();
        // Incoming resources belong to a staged simulation, not the current
        // live cache. Neither admission failure nor validation-only reads may
        // replace a resident info or constrain an otherwise valid incoming KF.
        result->mCache = std::make_shared<MWRender::NativeIdleResourceCache>(*gameWorld.mResourceSystem);
        const auto index = buildOblivionNativeIdleIndex(gameWorld.mStore);
        const auto lookup = [&]<class T>(const ESM::FormKey& key) -> const T* {
            if (incoming) if (const auto* record = incoming->search<T>(key)) return record;
            return gameWorld.mStore.search<T>(key);
        };
        const auto validateBinding = [&](const ESM::FormKey& actor, const auto& idle) {
            idle.validate();
            const auto* record = lookup.template operator()<ESM4::IdleAnimation>(idle.mIdle);
            if (!record || getUpCString(record->mModel.getOriginal()) != idle.mModel)
                throw std::invalid_argument("Saved GetUp IDLE differs from winning content");
            auto base = idle.mBase;
            if (actor == state.mPlayer.mReference)
            {
                const auto authored = gameWorld.mStore.findEsm4FormKey("Player");
                if (!authored) throw std::invalid_argument("Saved GetUp Player model has no authored NPC");
                base = *authored;
            }
            std::string_view model;
            if (const auto* npc = lookup.template operator()<ESM4::Npc>(base); npc && npc->mIsTES4)
                model = npc->mModel.getOriginal();
            else if (const auto* creature = lookup.template operator()<ESM4::Creature>(base))
                model = creature->mModel.getOriginal();
            else throw std::invalid_argument("Saved GetUp has no native actor model");
            if (getUpCString(model) != idle.mActorModel)
                throw std::invalid_argument("Saved GetUp actor model differs from winning content");
            const auto key = ESM4::nativeIdleModelKey(model);
            std::vector<std::size_t> pending;
            for (const auto& bank : index.mBanks)
                if (Misc::StringUtils::ciEqual(key, bank.mKey)) pending = bank.mRoots;
            bool member = false;
            while (!pending.empty())
            {
                const auto node = pending.back(); pending.pop_back();
                const auto& entry = index.mNodes.at(node);
                member |= entry.mRecord->mId == record->mId;
                pending.insert(pending.end(), entry.mChildren.begin(), entry.mChildren.end());
            }
            if (!member) throw std::invalid_argument("Saved GetUp IDLE is outside its actor model bank");
        };
        const auto acquire = [&](const ESM::FormKey& actor, const ESM4::RuntimeGetUpIdle& idle) {
            validateBinding(actor, idle);
            const auto resource = MWRender::Animation::acquireNativeIdleResource(*gameWorld.mResourceSystem, idle.mModel);
            if (!resource || getUpResourceHash(resource->fileHash()) != idle.mAssetHash)
                throw std::invalid_argument("Saved GetUp KF differs from acquired bytes");
            return resource;
        };
        for (const auto& [actor, idle] : state.mNativeGetUpIdles)
        {
            auto resource = acquire(actor, idle);
            // The legacy ready-resource profile owns its selected info. With
            // an explicit graph, request slots determine info ownership instead.
            if (!state.mNativeGetUpPlayback.contains(actor))
                resource = result->mCache->admit(idle.mModel, *resource);
            result->mActors.emplace(actor, std::pair{idle, std::move(resource)});
        }
        for (const auto& [actor, graph] : state.mNativeGetUpPlayback)
        {
            for (const auto& [id, idle] : graph.mResources)
                result->mGraphs[actor].emplace(id, acquire(actor, idle));
            for (const auto* slot : {&graph.mRequests.mPrimary, &graph.mRequests.mSecondary,
                     &graph.mRequests.mRetired[0], &graph.mRequests.mRetired[1]})
                if (*slot && (*slot)->mStatus != ESM4::IdleStatus::Loading)
                {
                    const auto resource = (*slot)->mResource;
                    result->mLoadedInfos[actor].try_emplace(resource,
                        result->mCache->admit(graph.mResources.at(resource).mModel,
                            *result->mGraphs.at(actor).at(resource)));
                }
            for (const auto& [request, selection] : graph.mRequestSelections)
                acquire(actor, selection);
            // Pending provenance has no loaded bytes to audit. Admission must
            // not run selection, consume RNG or turn a queued/failed job into IO.
            for (const auto& [request, pending] : graph.mPendingRequests)
                validateBinding(actor, pending);
            for (const auto& [id, sequence] : graph.mSequences)
            {
                const auto& metadata = result->mGraphs.at(actor).at(sequence.mResource)->metadata();
                std::vector<ESM4::MeleeTextKey> keys;
                for (const auto& [time, text] : metadata.mTextKeys) keys.push_back({time, text});
                if (ESM4::nativeGetUpSequenceGroup(metadata.mSequenceName) != 2
                    || !ESM4::reactionKeyTimes(keys).mMatchedCount || metadata.mCycleType != 2
                    || !std::isfinite(metadata.mFrequency) || metadata.mFrequency <= 0
                    || !std::isfinite(metadata.mStartTime) || !std::isfinite(metadata.mStopTime)
                    || metadata.mStopTime < metadata.mStartTime
                    || !std::isfinite(metadata.mStopTime - metadata.mStartTime))
                    throw std::invalid_argument("Saved GetUp sequence has unsupported KF metadata");
            }
        }
        return result;
    }
}

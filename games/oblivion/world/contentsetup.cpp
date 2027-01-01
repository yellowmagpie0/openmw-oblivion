#include "actorbounds.hpp"
#include <games/oblivion/scene/grass.hpp>
#include <games/oblivion/world/pathgrids.hpp>
#include <games/oblivion/scene/climate.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "playerstate.hpp"
#include "../mechanics/classrules.hpp"
#include <apps/openmw/mwphysics/knockbackview.hpp>
#include "../input/playeractions.hpp"
#include "start.hpp"
#include "../mechanics/playback.hpp"
#include "../scene/rules.hpp"
#include "../scripts/bindings.hpp"
#include "../scripts/visualabilities.hpp"

#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/contentsetup.hpp>
#include <games/oblivion/world/equipmentnotifications.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include "oblivionprofileservices.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/state/restorebindings.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/debug/debuglog.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/loadtree.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/esm/formkey.hpp>
#include <games/oblivion/state/observation.hpp>
#include <games/oblivion/rules/pathgriddata.hpp>
#include <components/esm4/physicalblendsettings.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/files/collections.hpp>
#include <components/files/conversion.hpp>
#include <components/files/hash.hpp>
#include <components/files/openfile.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <algorithm>

MWPhysics::KnockbackView MWMechanics::OblivionCombatService::knockbackView(const MWWorld::Ptr& player)
{
    if (mActorKnockback.empty())
        return {};
    return { mActorKnockback, player, ESM::FormKey::dynamic("player", 1) };
}

namespace MWWorld
{
    namespace
    {
        void registerTreeModels(const ESMStore& store, Resource::SceneManager& scenes)
        {
            for (const auto& tree : store.get<ESM4::Tree>())
            {
                if (!tree.mGeneratedModel.empty())
                    scenes.registerTreeModel(
                        Misc::ResourceHelpers::correctMeshPath(tree.mGeneratedModel),
                        { tree.mModel.getNormalized(), VFS::Path::Normalized(tree.mLeafTexture),
                            tree.mBillboardWidth, tree.mBillboardHeight });
            }
        }

        const std::pair<GlobalVariableName, GlobalVariableName> calendarAliases[] = {
            { GlobalVariableName(std::string_view("gamedayspassed")), Globals::sDaysPassed },
            { Globals::sGameHour, Globals::sGameHour },
            { GlobalVariableName(std::string_view("gameday")), Globals::sDay },
            { GlobalVariableName(std::string_view("gamemonth")), Globals::sMonth },
            { GlobalVariableName(std::string_view("gameyear")), Globals::sYear },
            { Globals::sTimeScale, Globals::sTimeScale },
        };
    }

    void synchronizeOblivionCalendarGlobals(Globals& globals)
    {
        for (const auto& [alias, canonical] : calendarAliases)
            if (alias != canonical && globals.getType(alias) != ' ')
                globals[alias] = globals[canonical];
    }

    void World::Game::setLockpickPrompt(World& world, std::function<LockpickResult(const LockpickRequest&)> prompt)
    {
        // Interactive sessions connect windows before the loading thread starts.
        if (!world.mRuntime)
            world.mRuntime.emplace();
        world.runtimeStorage()->mLockpickPrompt = std::move(prompt);
    }

    ContentSetup World::Game::contentSetup()
    {
        ContentSetup setup;
        // Shrine stairs exceed the TES3 slope limit. Humanoids need about
        // 46 units of lateral clearance to pass one another.
        setup.mClimate = &climateRules();
        setup.mActorGeometry = { 50.f, 23.f, &Oblivion::actorHull };
        setup.mSupportsBackendStaging = true;
        setup.mKnockback = [](World& world) {
            auto* service = MWMechanics::combatService(world);
            return service ? service->knockbackView(world.getPlayerPtr()) : MWPhysics::KnockbackView{};
        };
        // WRLD bit 0x10 suppresses LOD water here, not landscape.
        setup.mRenderRules.mUseNoLandscapeFlag = false;
        setup.mRenderRules.mAnimateEmbeddedControllers = true;
        setup.mRenderRules.mSkipMissingPreloads = true;
        setup.mRenderRules.mExcludeUpdateOnlyNodes = true;
        setup.mRenderRules.mGrassSampler = &MWRender::grassSampler();
        static constexpr MWRender::SkyTextures sky{ "textures/sky/", "textures/sky/moonshadow.dds",
            "textures/sky/sun.dds", "textures/sky/sunglare.dds", "textures/sky/raindrop.dds" };
        setup.mRenderRules.mLayeredSky = &sky;
        // Oblivion.ini uses quadratic falloff for both interior and exterior lights.
        setup.mRenderRules.mQuadraticFalloff = 16.f;
        setup.mRenderRules.mUseHdrLighting = true;
        // Oblivion.ini [BlurShaderHDRInterior]
        setup.mRenderRules.mInteriorBloom.set(0.225f, 2.25f, 7.f, 1.f);
        setup.mRenderRules.mInteriorExposure.set(1.f, 1.f, 0.5f, 1.f);
        setup.mClassRules = &Oblivion::classRules();
        setup.mCreatePlayerSession = []() -> std::unique_ptr<PlayerSession> {
            return std::make_unique<Oblivion::PlayerState>();
        };
        setup.mPlayerActions = &Oblivion::playerActions();
        setup.mPlayback = &Oblivion::makePlayback;
        setup.mVisualAbilities = &scriptedVisualAbilities();
        setup.mBindings = &Oblivion::bindingRules();
        setup.mScene = &Oblivion::sceneRules();
        setup.mInitializeClimateBeforeSky = true;
        setup.mPreparePhysics = [](World& world, MWPhysics::PhysicsSystem& physics) {
            if (const auto* state = activeSnapshot(world); state && state->mNativePhysicalBlendTimeCache)
                physics.restoreNativeBlendTimeCache(*state->mNativePhysicalBlendTimeCache);
        };
        setup.mBeforePhysics = [](World& world, float seconds) {
            world.runtimeStorage()->mOblivionPhysicalFrameSeconds = seconds;
            if (world.mRendering)
                world.mRendering->updateNativeScenesBeforePhysics();
        };
        setup.mObserveRest = [](int flags, bool grounded, float fallHeight) {
            Log(Debug::Info) << "M16 native wait eligibility: flags=" << flags
                             << " solid_ground=" << grounded << " fall_height=" << fallHeight;
        };
        setup.mUnsupportedSpell = [] { Log(Debug::Warning) << "M16 native magic: spell execution is unsupported"; };
        setup.mBeforeJail = [] { throw std::logic_error("TES4 custody cannot use the TES3 jail transition"); };
        setup.mProfile = ESM::GameProfile::Oblivion;
        setup.mBegin = [](World& world) {
            if (!world.mRuntime)
                world.mRuntime.emplace();
            world.runtimeStorage()->mOblivionEnableChildren.reset();
        };
        setup.mAfterContent = [](World& world, const Files::Collections& fileCollections) {
            world.runtimeStorage()->mOblivionContentIdentities.clear();
            for (const std::string& contentFile : world.mContentFiles)
            {
                if (Misc::StringUtils::ciEqual(contentFile, "builtin.omwscripts"))
                    continue;
                const std::filesystem::path path = fileCollections.getPath(contentFile);
                const std::string pathName = Files::pathToUnicodeString(path);
                const auto stream = Files::openBinaryInputFileStream(path);
                world.runtimeStorage()->mOblivionContentIdentities.emplace_back(
                    ESM::normalizePluginName(contentFile), "sha256:" + Files::getSha256(pathName, *stream));
            }
            std::sort(world.runtimeStorage()->mOblivionContentIdentities.begin(), world.runtimeStorage()->mOblivionContentIdentities.end());
        };
        setup.mBeforeGlobals = [](ESMStore& store) { OblivionProfileServices::install(store); };
        // The tutorial has several generic headings, including one below the floor.
        static constexpr std::pair<std::string_view, std::string_view> entryMarkers[] = {
            { "ImperialDungeon01", "CGPlayerStartMarker" },
        };
        setup.mInteriorEntryMarkers = entryMarkers;
        setup.mAfterValidation = [](World& world) {
            indexGamePathgrids(world.mStore);
            if (world.mResourceSystem)
                registerTreeModels(world.mStore, *world.mResourceSystem->getSceneManager());
            if (const auto key = world.mStore.findEsm4FormKey("Tamriel"))
            {
                const ESM::FormKeyResolver resolver(world.mContentFiles);
                if (const auto id = resolver.toFormId(*key))
                    world.mContentSetup.mExteriorWorldspace = ESM::RefId(*id);
            }

            // The native configuration producers run even when VERSION blocks
            // file reads. Start from owned compiled settings; the OS/path
            // adapter supplies any separately resolved overrides later.
            world.runtimeStorage()->mOblivionPhysicalBlendConfiguration
                = std::make_unique<ESM4::PhysicalBlendProfilesConfiguration>(
                    ESM4::loadPhysicalBlendProfiles({}, 0, {}));
            world.mRuntime->mStorage->mActorPackages = std::make_unique<MWMechanics::OblivionAiService>(world);
            auto combat = std::make_unique<MWMechanics::OblivionCombatService>();
            World::RuntimeStorage::swapCombat(world, combat);
            world.mRuntime->mEventRecorder = ESM4::ObservationStream::fromEnvironment();
            world.mRuntime->mStorage->mScriptRuntime = std::make_unique<OblivionScriptManager>(world, world.mStore, world.mContentFiles);
        };
        setup.mGlobalAliases = calendarAliases;
        setup.mAfterGlobals = [](World& world, int elapsedDays) {
            synchronizeOblivionCalendarGlobals(world.mGlobalVariables);
            if (elapsedDays > 0 && getVampire(world, ESM::FormKey::dynamic("player", 1)).value_or(false))
                ESM4::incrementPlayerStat(activeSnapshot(world), ESM4::MiscStat::DaysAsVampire, elapsedDays);
        };
        setup.mPrepareClear = [](World& world) -> std::unique_ptr<PreparedClear> {
            // Static graph registrations outlive the game. Stage their initial
            // overlay before invalidating references or touching the old scene.
            struct Reset final : PreparedClear
            {
                ESM4::PathgridService::PreparedOverlayRestore mPathgrids;

                explicit Reset(World& owner)
                    : mPathgrids(MWWorld::gamePathgrids(owner.mStore).prepareOverlayRestore({}))
                {
                }

                void commit(World& owner) override
                {
                    owner.runtimeStorage()->mSnapshots.mActive.reset();
                    owner.runtimeStorage()->mSnapshots.resetReferenceQueries();
                    owner.mRuntime->mStorage->mReferenceEffects.reset();
                    owner.runtimeStorage()->mOblivionLooseWeaponStates.reset();
                    owner.runtimeStorage()->mOblivionAnimatedReferenceStates.reset();
                    owner.runtimeStorage()->mOblivionFurnitureResources.reset();
                    owner.runtimeStorage()->mOblivionGetUpResources.reset();
                    owner.runtimeStorage()->mOblivionGetUpLoads.reset();
                    owner.runtimeStorage()->mOblivionIdleResourceCache.reset();
                    owner.runtimeStorage()->mSnapshots.mPending.reset();
                    owner.mRuntime->mStorage->mSnapshots.mPrepared.reset();
                    mPathgrids.commit();
                    if (MWMechanics::combatService(owner))
                        MWMechanics::combatService(owner)->clear();
                    if (owner.mRuntime->mStorage->mActorPackages)
                        MWMechanics::packageService(owner)->clear();
                    owner.runtimeStorage()->mNextOblivionDynamicSerial = 1;
                    owner.runtimeStorage()->mLastOblivionScriptSeconds = 0;
                    if (owner.mRuntime->mStorage->mScriptRuntime)
                        MWWorld::scriptHost(owner)->clear();
                }
            };
            auto reset = std::make_unique<Reset>(world);
            world.runtimeStorage()->mOblivionEquipmentNotifications.reset();
            world.runtimeStorage()->mOblivionDynamicReferenceIdentity.reset();
            return reset;
        };
        setup.mNewGame.mBegin = [](World& world, bool bypass) {
            if (MWMechanics::combatService(world))
                MWMechanics::combatService(world)->clear();
            if (world.mRuntime->mStorage->mScriptRuntime)
            {
                if (bypass)
                    MWWorld::scriptHost(world)->clear();
                else
                    MWWorld::scriptHost(world)->startNewGame();
            }
            if (world.mRuntime->mStorage->mActorPackages)
                MWMechanics::packageService(world)->clear();
        };
        setup.mNewGame.mBeforeRender = [](World& world) {
            // The first-person controller queries the process before actor registration.
            if (MWMechanics::combatService(world))
                MWWorld::Game::activateActor(world, world.getPlayerPtr());
        };
        setup.mNewGame.mStartAtReference = &Oblivion::startAtReference;
        setup.mNewGame.mDefaultStart = [](World& world) {
            constexpr std::string_view cell = "ImperialDungeon01";
            ESM::Position pos;
            world.findInteriorPosition(cell, pos);
            world.changeToInteriorCell(cell, pos, true);
            Log(Debug::Info) << "M10 native new-game start: " << cell;
        };
        setup.mNewGame.mAfterPlacement = [](World& world) {
            // Bound equipment requires the player to have entered the cell.
            for (CellStore* cell : world.mWorldScene->getActiveCells())
                cell->forEach([&](const Ptr& actor) {
                    if (!actor.mRef->isDeleted() && actor.getRefData().isEnabled())
                        MWWorld::Game::updateBoundEquipment(world, actor);
                    return true;
                });

            // DefaultPlayerSpell is a role in the master. Resolve the winning
            // spell only at new game creation. A loaded game owns its ASPL
            // selection, including the absence of one.
            if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            {
                const auto key = ESM::FormKey::content("Oblivion.esm", 0x136);
                const auto* spell = world.getStore().get<ESM4::Spell>().search(key);
                if (spell && spell->mData && spell->mData->mType == ESM4::SpellData::Spell
                    && !(spell->mFlags & ESM4::Rec_Deleted))
                {
                    const auto known = World::Game::getPlayerKnownSpells(world);
                    if (std::ranges::find(known, key) != known.end())
                        windows->setSelectedSpell(ESM::RefId(spell->mId), 100);
                }
            }
        };
        setup.mNewGame.mIntro = "OblivionIntro.bik";
        return setup;
    }
}

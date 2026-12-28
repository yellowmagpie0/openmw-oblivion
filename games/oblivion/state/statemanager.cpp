#include <games/oblivion/state/weatherstate.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/state/playermetadata.hpp>
#include "quickkeys.hpp"
#include "statemanager.hpp"

#include "nativeloadtransaction.hpp"
#include "saveadmission.hpp"
#include "saveinput.hpp"

#include <apps/openmw/mwbase/dialoguemanager.hpp>
#include <apps/openmw/mwbase/cellloadinglistener.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/scriptmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestatsrestore.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwscript/globalscripts.hpp>
#include <apps/openmw/mwworld/preparedsaverecords.hpp>
#include <apps/openmw/mwworld/sharedactorinitialization.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm3/dialoguestate.hpp>
#include <components/esm3/fogstate.hpp>
#include <components/esm3/queststate.hpp>
#include <components/esm3/objectstate.hpp>
#include <apps/openmw/mwworld/containerstore.hpp>
#include <components/esm3/globalscript.hpp>
#include <components/esm3/stolenitems.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/state/observation.hpp>
#include <components/debug/debuglog.hpp>

namespace Oblivion
{
    void StateManager::quickSave(std::string name)
    {
        // Sleep, Wait and travel autosaves have their own timing. The
        // pause restriction only applies to the player's shortcut.
        if (name == "Quicksave" || name == "Autosave")
        {
            if (getState() != State_Running)
                return;
            const auto windows = MWBase::Environment::get().getWindowManager();
            const bool paused = name == "Quicksave" && windows->isGuiMode();
            const auto key = name == "Autosave" ? "Interface:Autosaving"
                : paused ? "Interface:QuicksavePaused" : "Interface:Quicksaving";
            if (const auto label = windows->getGameSettingString(key, {}); !label.empty())
                windows->messageBox(label, MWGui::ShowInDialogueMode_Never);
            if (paused)
                return;
        }
        MWState::StateManager::quickSave(std::move(name));
    }

    void StateManager::quickLoad()
    {
        const auto windows = MWBase::Environment::get().getWindowManager();
        if (getState() == State_Running && windows->isGuiMode())
        {
            if (const auto label = windows->getGameSettingString("Interface:QuickloadPaused", {}); !label.empty())
                windows->messageBox(label, MWGui::ShowInDialogueMode_Never);
            return;
        }
        MWState::StateManager::quickLoad();
    }

    void StateManager::openSave(ESM::ESMReader& reader, const std::filesystem::path& path)
    {
        reader.open(MWState::openSaveSnapshot(path), path);
    }

    ESM::SavedGame StateManager::preflight(ESM::ESMReader& reader, MWBase::World& world)
    {
        // Decoding and validating the save can take several seconds before
        // the incoming UI exists. Draw once on the current UI and close its
        // loading mode before any missing-content prompt or runtime exchange.
        auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
        auto* screen = windows ? dynamic_cast<MWBase::CellLoadingListener*>(windows->getLoadingScreen()) : nullptr;
        if (screen)
        {
            screen->setLabel("#{OMWEngine:LoadingInProgress}");
            screen->setProgressRange(100);
        }
        Loading::ScopedLoad loading(screen);
        if (screen)
            screen->setProgress(0);
        auto missing = MWState::missingRequiredContent(reader, world.getContentFiles());
        if (!missing.empty())
        {
            const auto reason = "TES4 runtime state requires missing content file " + ESM::normalizePluginName(missing.front());
            throw RequiredContentError(reason, std::move(missing));
        }
        return MWState::admitSave(reader, world.getGameProfile(),
            [](const ESM4::RuntimeState& state) { state.validate(); }, &world.getStore());
    }

    void StateManager::prepareSave(MWBase::World& world)
    {
        dynamic_cast<MWWorld::World&>(world).prepareSave();
    }

    void StateManager::writeProfile(ESM::SavedGame& profile) const
    {
        profile.mRuntimeStateVersion = ESM4::CurrentRuntimeStateVersion;
    }

    void StateManager::saveEvent(MWBase::World& world, std::string_view event, const std::filesystem::path& path)
    {
        auto& owner = dynamic_cast<MWWorld::World&>(world);
        if (auto* observation = static_cast<ESM4::ObservationStream*>(owner.eventRecorder()))
        {
            try
            {
                observation->stateBoundary(event, path, MWWorld::Game::captureRuntimeState(owner));
            }
            catch (const std::exception& error)
            {
                // Evidence failure fails the course through both the missing
                // acknowledgment and this diagnostic. It must not roll back or
                // interrupt the normal save/load operation being observed.
                Log(Debug::Error) << "M15 state observation failed: " << error.what();
            }
        }
        if (event == "save-complete")
        {
            // Manual saves leave the player in Pause. Only publish the
            // receipt once the archive was closed without an error.
            auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
            if (windows && windows->containsMode(MWGui::GM_MainMenu))
            {
                const auto message = windows->getGameSettingString("Interface:SaveSuccessful", {});
                if (!message.empty())
                    windows->scheduleMessageBox(std::string(message));
            }
        }
    }

    struct StateManager::Plan final : LoadPlan
    {
        // Declared first so every incoming plan is destroyed before rollback,
        // including when construction fails partway through admission.
        MWState::NativeLoadTransaction transaction;
        MWWorld::World& world;
        std::unique_ptr<MWWorld::World::Game::PreparedOblivionSaveState> preparedNative;
        std::function<void()> preparedGlobalMap;
        std::function<bool()> preparedWeather;
        std::function<bool()> preparedProjectiles;
        std::function<bool()> preparedDialogue;
        std::function<bool()> preparedStolen;
        std::function<bool()> preparedDeaths;
        std::vector<std::function<bool()>> preparedGlobalScripts;
        std::size_t nextPreparedGlobalScript = 0;
        std::map<ESM::RefId, std::unique_ptr<ESM::FogState>> preparedFog;
        MWWorld::WorldModel::PreparedInventoryStates preparedInventories;
        MWWorld::WorldModel::PreparedCellReferences preparedCellReferences;
        std::unique_ptr<MWWorld::LiveCellRefBase::PreparedState> preparedPlayerReference;
        std::unique_ptr<MWWorld::PreparedSaveRecords> decodedRecords;
        MWWorld::WorldModel::PreparedNpcStates preparedNpcStats;
        MWWorld::WorldModel::PreparedCreatureStates preparedCreatureStats;
        MWWorld::SharedActorInitialization preparedActorCustomData;
        std::optional<ESM::NPC> canonicalPlayer;
        std::optional<MWWorld::ESMStore::PreparedSpellLists> preparedSpellLists;
        std::optional<ESM::ESM_Context> deferredQuickKeys;

        Plan(StateManager& manager, MWWorld::World& activeWorld, ESM::ESMReader& reader)
            : transaction(manager, activeWorld)
            , world(activeWorld)
            , decodedRecords(std::make_unique<MWWorld::PreparedSaveRecords>(reader))
            , preparedActorCustomData(*MWBase::Environment::get().getWorldModel(), world.getStore())
        {
            MWState::admitSave(reader, world.getGameProfile(), {}, &world.getStore(),
                [&](const ESM4::RuntimeState& native, std::unique_ptr<MWWorld::ESMStore> definitions) {
                    preparedNative = MWWorld::Game::prepareSaveState(world, native, std::move(definitions));
                }, [&](const ESM::GlobalMap& map) {
                    preparedGlobalMap = MWBase::Environment::get().getWindowManager()->prepareGlobalMap(map);
                }, [&](const ESM4::WeatherState& state) {
                    preparedWeather = MWWorld::Game::prepareWeather(world, state);
                }, [&](const auto& projectiles, const auto& bolts, const auto& incoming) {
                    preparedProjectiles = world.prepareProjectiles(projectiles, bolts, incoming);
                }, [&](const ESM::RefId& cell, ESM::FogState fog) {
                    preparedFog.emplace(cell, std::make_unique<ESM::FogState>(std::move(fog)));
                }, prepareQuickKeys, [&](ESM::ObjectState& owner, const MWWorld::ESMStore& incoming, const ESM4::RuntimeState* native) {
                    if (owner.mRef.mRefID != "Player" && !reader.applyContentFileMapping(owner.mRef.mRefNum))
                        return; // Same removed-owner path as CellStore.
                    auto& model = *MWBase::Environment::get().getWorldModel();
                    if (native && !canonicalPlayer)
                        canonicalPlayer = MWWorld::prepareRestoredPlayerMetadata(world.getStore(),
                            *native, incoming, world.getContentFiles());
                    preparedActorCustomData.prepare(owner, incoming, canonicalPlayer ? &*canonicalPlayer : nullptr);
                    auto core = model.prepareCreatureState(owner, &incoming);
                    if (core && !preparedCreatureStats.emplace(model.preparedInventoryKey(owner), std::move(core)).second)
                        throw std::runtime_error("Duplicate shared creature stats owner");
                    auto stats = model.prepareNpcState(owner, incoming);
                    if (stats && !preparedNpcStats.emplace(model.preparedInventoryKey(owner), std::move(stats)).second)
                        throw std::runtime_error("Duplicate shared NPC stats owner");
                    auto inventory = model.prepareInventoryState(owner, incoming);
                    if (inventory && !preparedInventories.emplace(
                        MWWorld::WorldModel::preparedInventoryKey(owner), std::move(inventory)).second)
                        throw std::runtime_error("Duplicate shared inventory owner");
                }, [&](std::unique_ptr<MWWorld::ESMStore> incoming) {
                    preparedNative = MWWorld::Game::prepareSharedDefinitions(world, std::move(incoming));
                    if (!preparedNative)
                        throw std::runtime_error("World cannot prepare native-profile shared definitions");
                }, [&](const ESM::RefId& cell) {
                    return MWBase::Environment::get().getWorldModel()->canRestoreCell(cell);
                }, [&](const ESM::ObjectState& state, const MWWorld::ESMStore& incoming) {
                    auto ref = state.mRef;
                    if (!reader.applyContentFileMapping(ref.mRefNum)) return;
                    auto& model = *MWBase::Environment::get().getWorldModel();
                    auto prepared = model.prepareCellReference(state, incoming);
                    if (prepared)
                        preparedCellReferences.emplace(
                            MWWorld::WorldModel::PreparedInventoryKey{ref.mRefNum, ref.mRefID}, std::move(prepared));
                }, [&](const ESM::ObjectState& state) {
                    preparedPlayerReference = std::make_unique<MWWorld::LiveCellRefBase::PreparedState>(state);
                }, decodedRecords.get(), [&](ESM::DialogueState&& state, const MWWorld::ESMStore& incoming) {
                    preparedDialogue = MWBase::Environment::get().getDialogueManager()->prepareDialogueState(
                        std::move(state), incoming);
                    if (!preparedDialogue) throw std::runtime_error("Dialogue manager cannot prepare saved state");
                }, [&](ESM::StolenItems&& state) {
                    preparedStolen = MWBase::Environment::get().getMechanicsManager()->prepareStolenItems(std::move(state));
                    if (!preparedStolen) throw std::runtime_error("Mechanics manager cannot prepare stolen items");
                }, [&](std::map<ESM::RefId, int>&& state, const MWWorld::ESMStore& incoming) {
                    preparedDeaths = MWBase::Environment::get().getMechanicsManager()->prepareDeathCounts(
                        std::move(state), incoming);
                    if (!preparedDeaths) throw std::runtime_error("Mechanics manager cannot prepare death counts");
                }, [&](ESM::GlobalScript&& state) {
                    preparedGlobalScripts.push_back(
                        MWBase::Environment::get().getScriptManager()->getGlobalScripts().prepareRecord(std::move(state)));
                });
            preparedSpellLists.emplace(world.getStore().prepareSpellLists(preparedActorCustomData.spellListRequests()));
        }

        void install() override
        {
            transaction.startIncomingScripts();
            if (preparedNative && !preparedNative->install())
                throw std::runtime_error("TES4 prepared save no longer matches the cleared World");
            if (preparedSpellLists && !preparedSpellLists->install(world.getStore()))
                throw std::runtime_error("Shared spell lists no longer match the cleared World");
            MWBase::Environment::get().getWorldModel()->setPreparedFogStates(std::move(preparedFog));
            MWBase::Environment::get().getWorldModel()->setPreparedInventoryStates(std::move(preparedInventories));
            MWBase::Environment::get().getWorldModel()->setPreparedCellReferences(std::move(preparedCellReferences));
            MWBase::Environment::get().getWorldModel()->setPreparedSaveRecords(std::move(decodedRecords));
            MWBase::Environment::get().getWorldModel()->setPreparedPlayerState(
                std::move(preparedPlayerReference), world.getPlayerPtr());
            MWBase::Environment::get().getWorldModel()->setPreparedNpcStates(std::move(preparedNpcStats));
            MWBase::Environment::get().getWorldModel()->setPreparedCreatureStates(std::move(preparedCreatureStats));
            preparedActorCustomData.install(world.getPlayerPtr());
        }

        bool readRecord(ESM::ESMReader& reader, std::uint32_t type) override
        {
            const auto applyOnce = [&](std::function<bool()>& plan, const char* error) {
                if (!plan)
                    return false;
                reader.skipRecord();
                auto apply = std::move(plan);
                if (!apply())
                    throw std::runtime_error(error);
                return true;
            };
            switch (type)
            {
                case ESM::TrackedQuest::sRecordId:
                    MWBase::Environment::get().getWindowManager()->readRecord(reader, type);
                    return true;
                case ESM::REC_T4ST:
                    if (!preparedNative)
                        MWWorld::Game::readState(world, reader);
                    else
                        reader.skipRecord();
                    return true;
                case ESM::REC_DIAS:
                    return applyOnce(preparedDialogue, "Prepared dialogue no longer matches cleared manager");
                case ESM::REC_GSCR:
                    if (nextPreparedGlobalScript >= preparedGlobalScripts.size())
                        throw std::runtime_error("Global script record has no admitted plan");
                    return applyOnce(preparedGlobalScripts[nextPreparedGlobalScript++],
                        "Prepared global script no longer matches cleared manager");
                case ESM::REC_PROJ:
                case ESM::REC_MPRJ:
                    if (!preparedProjectiles)
                        return false;
                    reader.skipRecord();
                    return true;
                case ESM::REC_WTHR:
                    return applyOnce(preparedWeather, "Prepared weather no longer matches the cleared World");
                case ESM::REC_GMAP:
                    if (!preparedGlobalMap)
                        return false;
                    reader.skipRecord();
                    std::exchange(preparedGlobalMap, {})();
                    return true;
                case ESM::REC_KEYS:
                    // Bind item handles only after the final player inventory is installed.
                    deferredQuickKeys = reader.getContext();
                    reader.skipRecord();
                    return true;
                case ESM::REC_DCOU:
                    return applyOnce(preparedDeaths, "Prepared deaths no longer match cleared manager");
                case ESM::REC_STLN:
                    return applyOnce(preparedStolen, "Prepared stolen items no longer match cleared manager");
                default:
                    return false;
            }
        }

        void finishRecords(const ESM::ESMReader& reader) override
        {
            if (preparedProjectiles)
            {
                auto apply = std::move(preparedProjectiles);
                if (!apply())
                    throw std::runtime_error("Prepared projectiles no longer match the cleared World");
            }
            world.saveLoaded(reader);
            MWWorld::Game::applyRuntimeState(world);
        }

        void playerRestored(ESM::ESMReader& reader) override
        {
            if (deferredQuickKeys)
            {
                const auto end = reader.getContext();
                reader.restoreContext(*deferredQuickKeys);
                MWBase::Environment::get().getWindowManager()->readRecord(reader, ESM::REC_KEYS);
                reader.restoreContext(end);
            }
        }

        void commit() override
        {
            world.finishSaveLoad();
            if (preparedSpellLists)
            {
                world.getStore().finishSpellListRestore();
                MWBase::Environment::get().getWorldModel()->finishActorCustomDataRestore();
                MWBase::Environment::get().getWorldModel()->finishCellReferenceRestore();
            }
            transaction.commit();
        }
    };

    std::unique_ptr<MWState::StateManager::LoadPlan> StateManager::prepareLoad(
        ESM::ESMReader& reader, MWBase::World& world)
    {
        auto* owner = dynamic_cast<MWWorld::World*>(&world);
        if (!owner)
            throw std::logic_error("Native load requires the native World implementation");
        return std::make_unique<Plan>(*this, *owner, reader);
    }
}

#include "statemanagerimp.hpp"

#include "saveinput.hpp"
#include "nativeloadtransaction.hpp"
#include "../mwworld/worldimp.hpp"

#include <filesystem>
#include <stdexcept>

#include <SDL_clipboard.h>

#include <components/debug/debuglog.hpp>

#include <components/esm3/actoridconverter.hpp>
#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/queststate.hpp>
#include <components/esm3/loadcell.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/fogstate.hpp>
#include <components/esm3/objectstate.hpp>
#include <components/esm3/dialoguestate.hpp>
#include <components/esm3/stolenitems.hpp>
#include <components/esm3/globalscript.hpp>
#include <components/esm3/npcstate.hpp>
#include <components/esm3/creaturestate.hpp>
#include <components/esm4/runtimestate.hpp>

#include <components/l10n/manager.hpp>

#include <components/loadinglistener/loadinglistener.hpp>

#include <components/files/conversion.hpp>
#include <components/misc/algorithm.hpp>
#include <components/settings/values.hpp>

#include <osg/Image>

#include <osgDB/Registry>

#include "../mwbase/dialoguemanager.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/journal.hpp"
#include "../mwbase/luamanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/scriptmanager.hpp"
#include "../mwbase/soundmanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwgui/mainmenu.hpp"

#include "../mwworld/cellstore.hpp"
#include "../mwworld/preparedsaverecords.hpp"
#include "../mwworld/containerstore.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/datetimemanager.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/globals.hpp"
#include "../mwworld/scene.hpp"
#include "../mwworld/sharedactorinitialization.hpp"
#include "../mwworld/worldmodel.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwmechanics/creaturestatsrestore.hpp"

#include "../mwscript/globalscripts.hpp"

#include "quicksavemanager.hpp"
#include "saveadmission.hpp"

struct MWState::StateManager::RetainedRuntime::Data
{
    StateManager* mOwner;
    State mState = State_NoGame;
    Character* mCharacter = nullptr;
    double mTimePlayed = 0;
    std::filesystem::path mLastSavegame;
    LoadPrompt mLoadPrompt = LoadPrompt::None;
    bool mAutosaveRequested = false;
    bool mDetached = false;
    bool mOriginalSelected = false;
    explicit Data(StateManager& owner) : mOwner(&owner) {}
    void exchange() noexcept
    {
        using std::swap;
        swap(mOwner->mState, mState);
        swap(mOwner->mTimePlayed, mTimePlayed);
        swap(mOwner->mLastSavegame, mLastSavegame);
        swap(mOwner->mLoadPrompt, mLoadPrompt);
        swap(mOwner->mAutosaveRequested, mAutosaveRequested);
        auto* current = mOwner->mCharacterManager.getCurrentCharacter();
        mOwner->mCharacterManager.setCurrentCharacter(mCharacter);
        mCharacter = current;
    }
};

MWState::StateManager::RetainedRuntime::RetainedRuntime(std::unique_ptr<Data> data) : mData(std::move(data)) {}
MWState::StateManager::RetainedRuntime::~RetainedRuntime() { restore(); }
MWState::StateManager::RetainedRuntime::RetainedRuntime(RetainedRuntime&&) noexcept = default;
MWState::StateManager::RetainedRuntime& MWState::StateManager::RetainedRuntime::operator=(RetainedRuntime&& other) noexcept
{
    if (this != &other) { restore(); mData = std::move(other.mData); }
    return *this;
}
MWState::StateManager::RetainedRuntime MWState::StateManager::retainRuntime()
{
    if (mRetainedRuntime) throw std::logic_error("State runtime retention is already active");
    auto data = std::make_unique<RetainedRuntime::Data>(*this);
    mRetainedRuntime = data.get();
    return RetainedRuntime(std::move(data));
}
bool MWState::StateManager::RetainedRuntime::detach() noexcept
{
    if (!mData || !mData->mOwner || mData->mDetached) return false;
    mData->exchange(); mData->mDetached = true;
    return true;
}
bool MWState::StateManager::RetainedRuntime::exchange() noexcept
{
    if (!mData || !mData->mOwner || !mData->mDetached) return false;
    mData->exchange(); mData->mOriginalSelected = !mData->mOriginalSelected;
    return true;
}
bool MWState::StateManager::RetainedRuntime::restore() noexcept
{
    if (!mData || !mData->mOwner) return false;
    if (mData->mDetached && !mData->mOriginalSelected) mData->exchange();
    mData->mOwner->mRetainedRuntime = nullptr;
    mData->mOwner = nullptr;
    mData.reset();
    return true;
}
void MWState::StateManager::RetainedRuntime::discard() noexcept
{
    if (!mData || !mData->mOwner) return;
    if (!mData->mDetached) { restore(); return; }
    if (mData->mOriginalSelected) mData->exchange();
    mData->mOwner->mRetainedRuntime = nullptr;
    mData->mOwner = nullptr;
    mData.reset();
}
MWState::StateManager::~StateManager()
{
    if (mRetainedRuntime) mRetainedRuntime->mOwner = nullptr;
}

void MWState::StateManager::cleanup(bool force)
{
    mAutosaveRequested = false;
    if (mState != State_NoGame || force)
    {
        MWBase::Environment::get().getSoundManager()->clear();
        MWBase::Environment::get().getDialogueManager()->clear();
        MWBase::Environment::get().getJournal()->clear();
        MWBase::Environment::get().getScriptManager()->clear();
        MWBase::Environment::get().getWindowManager()->clear();
        MWBase::Environment::get().getWorld()->clear();
        MWBase::Environment::get().getInputManager()->clear();
        MWBase::Environment::get().getMechanicsManager()->clear();

        mCharacterManager.setCurrentCharacter(nullptr);
        mTimePlayed = 0;
        mLastSavegame.clear();
        mLoadPrompt = LoadPrompt::None;

        mState = State_NoGame;
        MWBase::Environment::get().getLuaManager()->noGame();
    }
    else
    {
        // TODO: do we need this cleanup?
        MWBase::Environment::get().getLuaManager()->clear();
    }
}

std::map<int, int> MWState::StateManager::buildContentFileIndexMap(const ESM::ESMReader& reader) const
{
    const std::vector<std::string>& current = MWBase::Environment::get().getWorld()->getContentFiles();

    const std::vector<ESM::Header::MasterData>& prev = reader.getGameFiles();

    std::map<int, int> map;

    for (int iPrev = 0; iPrev < static_cast<int>(prev.size()); ++iPrev)
    {
        for (int iCurrent = 0; iCurrent < static_cast<int>(current.size()); ++iCurrent)
            if (Misc::StringUtils::ciEqual(prev[iPrev].name, current[iCurrent]))
            {
                map.insert(std::make_pair(iPrev, iCurrent));
                break;
            }
    }

    return map;
}

MWState::StateManager::StateManager(const std::filesystem::path& saves, const std::vector<std::string>& contentFiles)
    : mQuitRequest(false)
    , mState(State_NoGame)
    , mCharacterManager(saves, contentFiles)
    , mTimePlayed(0)
{
}

void MWState::StateManager::requestQuit()
{
    mQuitRequest = true;
}

bool MWState::StateManager::hasQuitRequest() const
{
    return mQuitRequest;
}

void MWState::StateManager::requestDefeatReload(std::string_view message)
{
    if (mLoadPrompt != LoadPrompt::None || mState != State_Running)
        return;
    MWBase::Environment::get().getWindowManager()->interactiveMessageBox(message, { "#{Interface:OK}" });
    mLoadPrompt = LoadPrompt::Defeat;
}

void MWState::StateManager::askLoadRecent()
{
    if (MWBase::Environment::get().getWindowManager()->getMode() == MWGui::GM_MainMenu)
        return;

    if (mLoadPrompt == LoadPrompt::None)
    {
        if (mLastSavegame.empty()) // no saves
        {
            MWBase::Environment::get().getWindowManager()->pushGuiMode(MWGui::GM_MainMenu);
        }
        else
        {
            std::string saveName = Files::pathToUnicodeString(mLastSavegame.filename());
            // Assume the last saved game belongs to the current character's slot list.
            const Character* character = getCurrentCharacter();
            if (character)
            {
                for (const auto& slot : *character)
                {
                    if (slot.mPath == mLastSavegame)
                    {
                        saveName = slot.mProfile.mDescription;
                        break;
                    }
                }
            }

            std::vector<std::string> buttons;
            buttons.emplace_back("#{Interface:Yes}");
            buttons.emplace_back("#{Interface:No}");
            auto l10n = MWBase::Environment::get().getL10nManager()->getContext("OMWEngine");
            std::string message = l10n->formatMessage("AskLoadLastSave", { "save" }, { L10n::toUnicode(saveName) });
            MWBase::Environment::get().getWindowManager()->interactiveMessageBox(message, buttons);
            mLoadPrompt = LoadPrompt::Recent;
        }
    }
}

MWState::StateManager::State MWState::StateManager::getState() const
{
    return mState;
}

void MWState::StateManager::newGame(bool bypass)
{
    cleanup();

    if (!bypass)
        MWBase::Environment::get().getWindowManager()->setNewGame(true);

    try
    {
        Log(Debug::Info) << "Starting a new game";
        MWBase::Environment::get().getScriptManager()->getGlobalScripts().addStartup();
        MWBase::Environment::get().getWorld()->startNewGame(bypass);

        mState = State_Running;
        MWBase::Environment::get().getLuaManager()->gameLoaded();

        MWBase::Environment::get().getWindowManager()->fadeScreenOut(0);
        MWBase::Environment::get().getWindowManager()->fadeScreenIn(1);
    }
    catch (std::exception& e)
    {
        std::stringstream error;
        error << "Failed to start new game: " << e.what();

        Log(Debug::Error) << error.str();
        cleanup(true);

        MWBase::Environment::get().getWindowManager()->pushGuiMode(MWGui::GM_MainMenu);

        std::vector<std::string> buttons;
        buttons.emplace_back("#{Interface:OK}");
        MWBase::Environment::get().getWindowManager()->interactiveMessageBox(error.str(), buttons);
    }
}

void MWState::StateManager::endGame()
{
    mState = State_Ended;
    MWBase::Environment::get().getLuaManager()->gameEnded();
}

void MWState::StateManager::resumeGame()
{
    mState = State_Running;
    MWBase::Environment::get().getLuaManager()->gameLoaded();
}

void MWState::StateManager::saveGame(std::string_view description, const Slot* slot)
{
    if (mRetainedRuntime) throw std::logic_error("Saving requires a completed runtime load transaction");
    MWBase::Environment::get().getLuaManager()->applyDelayedActions();

    MWState::Character* character = getCurrentCharacter();

    try
    {
        const auto start = std::chrono::steady_clock::now();

        MWBase::World& world = *MWBase::Environment::get().getWorld();
        world.prepareSave();
        MWBase::Environment::get().getWindowManager()->asyncPrepareSaveMap();

        if (!character)
        {
            MWWorld::ConstPtr player = MWMechanics::getPlayer();
            const std::string& name = player.get<ESM::NPC>()->mBase->mName;

            character = mCharacterManager.createCharacter(name);
            mCharacterManager.setCurrentCharacter(character);
        }

        ESM::SavedGame profile;

        MWWorld::Ptr player = world.getPlayerPtr();

        profile.mContentFiles = world.getContentFiles();

        profile.mPlayerName = player.get<ESM::NPC>()->mBase->mName;
        profile.mPlayerLevel = player.getClass().getNpcStats(player).getLevel();

        const ESM::RefId& classId = player.get<ESM::NPC>()->mBase->mClass;
        if (world.getStore().get<ESM::Class>().isDynamic(classId))
            profile.mPlayerClassName = world.getStore().get<ESM::Class>().find(classId)->mName;
        else
            profile.mPlayerClassId = classId;

        const MWMechanics::CreatureStats& stats = player.getClass().getCreatureStats(player);

        profile.mPlayerCellName = world.getCellName();
        profile.mInGameTime = world.getTimeManager()->getEpochTimeStamp();
        profile.mTimePlayed = mTimePlayed;
        profile.mDescription = description;
        profile.mCurrentDay = world.getTimeManager()->getTimeStamp().getDay();
        profile.mCurrentHealth = stats.getHealth().getCurrent();
        profile.mMaximumHealth = stats.getHealth().getModified();
        profile.mGameProfile = world.getGameProfile();
        if (profile.mGameProfile == ESM::GameProfile::Oblivion)
            profile.mRuntimeStateVersion = ESM4::CurrentRuntimeStateVersion;

        Log(Debug::Info) << "Making a screenshot for saved game '" << description << "'";
        writeScreenshot(profile.mScreenshot);

        if (!slot)
            slot = character->createSlot(profile);
        else
            slot = character->updateSlot(slot, profile);

        // Make sure the animation state held by references is up to date before saving the game.
        MWBase::Environment::get().getMechanicsManager()->persistAnimationStates();

        Log(Debug::Info) << "Writing saved game '" << description << "' for character '" << profile.mPlayerName << "'";

        // Write to a memory stream first. If there is an exception during the save process, we don't want to trash the
        // existing save file we are overwriting.
        std::stringstream stream;

        ESM::ESMWriter writer;

        for (const std::string& contentFile : MWBase::Environment::get().getWorld()->getContentFiles())
            writer.addMaster(contentFile, 0); // not using the size information anyway -> use value of 0

        writer.setFormatVersion(ESM::CurrentSaveGameFormatVersion);

        // all unused
        writer.setVersion(0);
        writer.setType(0);
        writer.setAuthor("");
        writer.setDescription("");

        size_t recordCount = 1 // saved game header
            + MWBase::Environment::get().getJournal()->countSavedGameRecords()
            + MWBase::Environment::get().getLuaManager()->countSavedGameRecords()
            + MWBase::Environment::get().getWorld()->countSavedGameRecords()
            + MWBase::Environment::get().getScriptManager()->getGlobalScripts().countSavedGameRecords()
            + MWBase::Environment::get().getDialogueManager()->countSavedGameRecords()
            + MWBase::Environment::get().getMechanicsManager()->countSavedGameRecords()
            + MWBase::Environment::get().getInputManager()->countSavedGameRecords()
            + MWBase::Environment::get().getWindowManager()->countSavedGameRecords();
        writer.setRecordCount(static_cast<int>(recordCount));

        writer.save(stream);

        Loading::Listener& listener = *MWBase::Environment::get().getWindowManager()->getLoadingScreen();
        // Using only Cells for progress information, since they typically have the largest records by far
        listener.setProgressRange(MWBase::Environment::get().getWorld()->countSavedGameCells());
        listener.setLabel("#{OMWEngine:SavingInProgress}", true);

        Loading::ScopedLoad load(&listener);

        writer.startRecord(ESM::REC_SAVE);
        slot->mProfile.save(writer);
        writer.endRecord(ESM::REC_SAVE);

        MWBase::Environment::get().getJournal()->write(writer, listener);
        MWBase::Environment::get().getDialogueManager()->write(writer, listener);
        // LuaManager::write should be called before World::write because world also saves
        // local scripts that depend on LuaManager.
        MWBase::Environment::get().getLuaManager()->write(writer, listener);
        MWBase::Environment::get().getWorld()->write(writer, listener);
        MWBase::Environment::get().getScriptManager()->getGlobalScripts().write(writer, listener);
        MWBase::Environment::get().getMechanicsManager()->write(writer, listener);
        MWBase::Environment::get().getInputManager()->write(writer, listener);
        MWBase::Environment::get().getWindowManager()->write(writer, listener);

        // Ensure we have written the number of records that was estimated
        if (static_cast<size_t>(writer.getRecordCount()) != recordCount + 1) // 1 extra for TES3 record
            Log(Debug::Warning) << "Warning: number of written savegame records does not match. Estimated: "
                                << recordCount + 1 << ", written: " << writer.getRecordCount();

        writer.close();

        if (stream.fail())
            throw std::runtime_error(
                "Write operation failed (memory stream): " + std::generic_category().message(errno));

        // All good, write to file
        std::ofstream filestream(slot->mPath, std::ios::binary);
        filestream << stream.rdbuf();

        if (filestream.fail())
            throw std::runtime_error("Write operation failed (file stream): " + std::generic_category().message(errno));

        filestream.close();
        if (filestream.fail())
            throw std::runtime_error("Closing saved game failed: " + std::generic_category().message(errno));
        world.observeOblivionState("save-complete", slot->mPath);

        Settings::saves().mCharacter.set(Files::pathToUnicodeString(slot->mPath.parent_path().filename()));
        mLastSavegame = slot->mPath;

        const auto finish = std::chrono::steady_clock::now();

        Log(Debug::Info) << '\'' << description << "' is saved in "
                         << std::chrono::duration_cast<std::chrono::duration<float, std::milli>>(finish - start).count()
                         << "ms";
    }
    catch (const std::exception& e)
    {
        std::stringstream error;
        error << "Failed to save game: " << e.what();

        Log(Debug::Error) << error.str();

        std::vector<std::string> buttons;
        buttons.emplace_back("#{Interface:OK}");
        MWBase::Environment::get().getWindowManager()->interactiveMessageBox(error.str(), buttons);

        // If no file was written, clean up the slot
        if (character && slot && !std::filesystem::exists(slot->mPath))
        {
            character->deleteSlot(slot);
            character->cleanup();
        }
    }
}

void MWState::StateManager::requestAutosave()
{
    if (mState == State_Running && !mQuitRequest && Settings::saves().mAutosave)
        mAutosaveRequested = true;
}

void MWState::StateManager::quickSave(std::string name)
{
    const MWBase::World* world = MWBase::Environment::get().getWorld();
    // No game's globals are available at the main menu. Keep this guard
    // ahead of profile/global queries, as well as the actual save operation.
    if (!(mState == State_Running
            && (world->getGameProfile() == ESM::GameProfile::Oblivion
                || world->getGlobalInt(MWWorld::Globals::sCharGenState) == -1)
            && MWBase::Environment::get().getWindowManager()->isSavingAllowed()))
    {
        // You can not save your game right now
        MWBase::Environment::get().getWindowManager()->messageBox("#{OMWEngine:SaveGameDenied}");
        return;
    }

    Character* currentCharacter = getCurrentCharacter(); // Get current character
    QuickSaveManager saveFinder(name, Settings::saves().mMaxQuicksaves);

    if (currentCharacter)
    {
        for (auto& save : *currentCharacter)
        {
            // Visiting slots allows the quicksave finder to find the oldest quicksave
            saveFinder.visitSave(&save);
        }
    }

    // Once all the saves have been visited, the save finder can tell us which
    // one to replace (or create)
    saveGame(name, saveFinder.getNextQuickSaveSlot());
}

void MWState::StateManager::loadGame(const std::filesystem::path& filepath)
{
    for (const auto& character : mCharacterManager)
    {
        for (const auto& slot : character)
        {
            if (std::filesystem::equivalent(slot.mPath, filepath))
            {
                loadGame(&character, slot.mPath);
                return;
            }
        }
    }

    MWState::Character* character = getCurrentCharacter();
    loadGame(character, filepath);
}

struct SaveFormatVersionError : public std::exception
{
    using std::exception::exception;

    SaveFormatVersionError(ESM::FormatVersion savegameFormat, const std::string& message)
        : mSavegameFormat(savegameFormat)
        , mErrorMessage(message)
    {
    }

    const char* what() const noexcept override { return mErrorMessage.c_str(); }
    ESM::FormatVersion getFormatVersion() const { return mSavegameFormat; }

protected:
    ESM::FormatVersion mSavegameFormat = ESM::DefaultFormatVersion;
    std::string mErrorMessage;
};

struct SaveVersionTooOldError : SaveFormatVersionError
{
    SaveVersionTooOldError(ESM::FormatVersion savegameFormat)
        : SaveFormatVersionError(savegameFormat, "format version " + std::to_string(savegameFormat) + " is too old")
    {
    }
};

struct SaveVersionTooNewError : SaveFormatVersionError
{
    SaveVersionTooNewError(ESM::FormatVersion savegameFormat)
        : SaveFormatVersionError(savegameFormat, "format version " + std::to_string(savegameFormat) + " is too new")
    {
    }
};

void MWState::StateManager::loadGame(const Character* character, const std::filesystem::path& filepath)
{
    bool restorationStarted = false;
    std::unique_ptr<NativeLoadTransaction> transaction;
    const auto rollback = [&] {
        if (transaction)
        {
            transaction->rollback();
            transaction.reset();
            restorationStarted = false;
        }
    };
    try
    {
        Log(Debug::Info) << "Reading save file " << filepath.filename();

        auto& world = *MWBase::Environment::get().getWorld();
        ESM::ESMReader reader;
        if (world.getGameProfile() == ESM::GameProfile::Oblivion)
            reader.open(openSaveSnapshot(filepath), filepath);
        else
            reader.open(filepath);

        ESM::FormatVersion version = reader.getFormatVersion();
        if (version > ESM::CurrentSaveGameFormatVersion)
            throw SaveVersionTooNewError(version);
        else if (version < ESM::MinSupportedSaveGameFormatVersion)
            throw SaveVersionTooOldError(version);

        std::map<int, int> contentFileMap = buildContentFileIndexMap(reader);
        reader.setContentFileMapping(&contentFileMap);
        if (world.getGameProfile() == ESM::GameProfile::Oblivion)
        {
            // Confirm content changes against the live frontend. Admission has
            // no publication callbacks here; real plans target incoming owners.
            const auto preflight = admitSave(reader, world.getGameProfile(),
                [](const ESM4::RuntimeState& native) { native.validate(); }, &world.getStore());
            const auto missing = preflight.getMissingContentFiles(world.getContentFiles());
            if (!missing.empty() && !confirmLoading(missing)) return;
            auto* nativeWorld = dynamic_cast<MWWorld::World*>(&world);
            if (!nativeWorld) throw std::logic_error("Native load requires the native World implementation");
            transaction = std::make_unique<NativeLoadTransaction>(*this, *nativeWorld);
        }
        std::unique_ptr<MWBase::World::PreparedOblivionSaveState> preparedNative;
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
        if (world.getGameProfile() == ESM::GameProfile::Oblivion)
            decodedRecords = std::make_unique<MWWorld::PreparedSaveRecords>(reader);
        MWWorld::WorldModel::PreparedNpcStates preparedNpcStats;
        MWWorld::WorldModel::PreparedCreatureStates preparedCreatureStats;
        MWWorld::SharedActorInitialization preparedActorCustomData(
            *MWBase::Environment::get().getWorldModel(), world.getStore());
        std::optional<ESM::NPC> canonicalPlayer;
        std::optional<MWWorld::ESMStore::PreparedSpellLists> preparedSpellLists;
        std::optional<ESM::ESM_Context> deferredQuickKeys;
        const auto admittedProfile = admitSave(reader, world.getGameProfile(), {}, &world.getStore(),
            [&](const ESM4::RuntimeState& native, std::unique_ptr<MWWorld::ESMStore> definitions) {
                preparedNative = world.prepareOblivionSaveState(native, std::move(definitions));
            }, [&](const ESM::GlobalMap& map) {
                preparedGlobalMap = MWBase::Environment::get().getWindowManager()->prepareGlobalMap(map);
            }, [&](const ESM::WeatherState& state) {
                preparedWeather = world.prepareWeather(state);
            }, [&](const auto& projectiles, const auto& bolts, const auto& incoming) {
                preparedProjectiles = world.prepareProjectiles(projectiles, bolts, incoming);
            }, [&](const ESM::RefId& cell, ESM::FogState fog) {
                preparedFog.emplace(cell, std::make_unique<ESM::FogState>(std::move(fog)));
            }, [&](const ESM::QuickKeys& keys, const MWWorld::ESMStore& incoming, const ESM4::RuntimeState* native) {
                MWBase::Environment::get().getWindowManager()->prepareQuickKeys(keys, incoming, native);
            }, [&](ESM::ObjectState& owner, const MWWorld::ESMStore& incoming, const ESM4::RuntimeState* native) {
                if (owner.mRef.mRefID != "Player" && !reader.applyContentFileMapping(owner.mRef.mRefNum))
                    return; // Same removed-owner path as CellStore.
                auto& model = *MWBase::Environment::get().getWorldModel();
                if (native && !canonicalPlayer)
                    canonicalPlayer = world.getStore().prepareRestoredPlayerMetadata(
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
                preparedNative = world.prepareOblivionSharedDefinitions(std::move(incoming));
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
        if (world.getGameProfile() == ESM::GameProfile::Oblivion)
            preparedSpellLists.emplace(world.getStore().prepareSpellLists(preparedActorCustomData.spellListRequests()));
        const auto missingFiles = admittedProfile.getMissingContentFiles(world.getContentFiles());
        if (!transaction && !missingFiles.empty() && !confirmLoading(missingFiles))
            return;

        // Native restoration only clears the detached incoming domain. The
        // complete outgoing game remains owned until the final commit.
        restorationStarted = true;
        // Prepared native and weather plans require one reset for both initial
        // menu loads and in-game loads. Other shared-only loads retain their lifecycle.
        cleanup(preparedNative != nullptr || bool(preparedWeather) || bool(preparedProjectiles) || bool(preparedSpellLists)
            || !preparedGlobalScripts.empty());
        if (transaction) transaction->startIncomingScripts();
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
        if (world.getGameProfile() == ESM::GameProfile::Oblivion)
            preparedActorCustomData.install(world.getPlayerPtr());

        MWBase::Environment::get().getLuaManager()->setContentFileMapping(contentFileMap);

        ESM::ActorIdConverter actorIdConverter;
        if (version <= ESM::MaxActorIdSaveGameFormatVersion)
            reader.mActorIdConverter = &actorIdConverter;

        Loading::Listener& listener = *MWBase::Environment::get().getWindowManager()->getLoadingScreen();

        listener.setProgressRange(100);
        listener.setLabel("#{OMWEngine:LoadingInProgress}");

        Loading::ScopedLoad load(&listener);

        bool firstPersonCam = false;

        size_t total = reader.getFileSize();
        int currentPercent = 0;
        while (reader.hasMoreRecs())
        {
            ESM::NAME n = reader.getRecName();
            reader.getRecHeader();

            switch (n.toInt())
            {
                case ESM::REC_SAVE:
                {
                    ESM::SavedGame profile;
                    profile.load(reader);
                    const ESM::GameProfile activeProfile
                        = MWBase::Environment::get().getWorld()->getGameProfile();
                    if (profile.mGameProfile != activeProfile)
                        throw std::runtime_error("Saved game profile '" + std::string(ESM::toString(profile.mGameProfile))
                            + "' cannot be loaded by active profile '" + std::string(ESM::toString(activeProfile))
                            + "'");
                    mTimePlayed = profile.mTimePlayed;
                    Log(Debug::Info) << "Loading saved game '" << profile.mDescription << "' for character '"
                                     << profile.mPlayerName << "'";
                }
                break;

                case ESM::REC_JOUR:
                case ESM::REC_QUES:

                    MWBase::Environment::get().getJournal()->readRecord(reader, n.toInt());
                    break;

                case ESM::REC_DIAS:
                    if (preparedDialogue)
                    {
                        reader.skipRecord();
                        auto apply = std::move(preparedDialogue);
                        if (!apply()) throw std::runtime_error("Prepared dialogue no longer matches cleared manager");
                    }
                    else MWBase::Environment::get().getDialogueManager()->readRecord(reader, n.toInt());
                    break;

                case ESM::REC_ALCH:
                case ESM::REC_MISC:
                case ESM::REC_ACTI:
                case ESM::REC_ARMO:
                case ESM::REC_BOOK:
                case ESM::REC_CLAS:
                case ESM::REC_CLOT:
                case ESM::REC_ENCH:
                case ESM::REC_NPC_:
                case ESM::REC_SPEL:
                case ESM::REC_WEAP:
                case ESM::REC_GLOB:
                case ESM::REC_PLAY:
                case ESM::REC_CSTA:
                case ESM::REC_DYNA:
                case ESM::REC_ACTC:
                case ESM::REC_ENAB:
                case ESM::REC_LEVC:
                case ESM::REC_LEVI:
                case ESM::REC_LIGH:
                case ESM::REC_CREA:
                case ESM::REC_CONT:
                case ESM::REC_RAND:
                case ESM::REC_STAT:
                case ESM::REC_DOOR:
                case ESM::REC_PROB:
                case ESM::REC_INGR:
                    MWBase::Environment::get().getWorld()->readRecord(reader, n.toInt());
                    break;

                case ESM::REC_T4ST:
                    if (preparedNative)
                        reader.skipRecord(); // The admitted DTO and service plans are already pending.
                    else
                        world.readRecord(reader, n.toInt());
                    break;

                case ESM::REC_CAM_:
                    reader.getHNT(firstPersonCam, "FIRS");
                    break;

                case ESM::REC_GSCR:

                    if (world.getGameProfile() == ESM::GameProfile::Oblivion)
                    {
                        reader.skipRecord();
                        if (nextPreparedGlobalScript >= preparedGlobalScripts.size())
                            throw std::runtime_error("Global script record has no admitted plan");
                        auto apply = std::move(preparedGlobalScripts[nextPreparedGlobalScript++]);
                        if (!apply()) throw std::runtime_error("Prepared global script no longer matches cleared manager");
                    }
                    else MWBase::Environment::get().getScriptManager()->getGlobalScripts().readRecord(reader, n.toInt());
                    break;

                case ESM::REC_PROJ:
                case ESM::REC_MPRJ:
                    if (preparedProjectiles)
                        reader.skipRecord();
                    else
                        world.readRecord(reader, n.toInt());
                    break;

                case ESM::REC_WTHR:
                    if (preparedWeather)
                    {
                        reader.skipRecord();
                        auto apply = std::move(preparedWeather);
                        if (!apply())
                            throw std::runtime_error("Prepared weather no longer matches the cleared World");
                    }
                    else
                        world.readRecord(reader, n.toInt());
                    break;

                case ESM::REC_GMAP:
                    if (preparedGlobalMap)
                    {
                        reader.skipRecord();
                        auto apply = std::move(preparedGlobalMap);
                        apply();
                        break;
                    }
                    MWBase::Environment::get().getWindowManager()->readRecord(reader, n.toInt());
                    break;
                case ESM::REC_KEYS:
                    if (world.getGameProfile() == ESM::GameProfile::Oblivion)
                    {
                        // Native apply replaces the Player inventory after the
                        // record loop. Bind GUI item handles only to the final
                        // restored inventory, and publish its hotkeys there.
                        deferredQuickKeys = reader.getContext();
                        reader.skipRecord();
                        break;
                    }
                    MWBase::Environment::get().getWindowManager()->readRecord(reader, n.toInt());
                    break;
                case ESM::REC_ASPL:
                case ESM::TrackedQuest::sRecordId:
                case ESM::REC_MARK:

                    MWBase::Environment::get().getWindowManager()->readRecord(reader, n.toInt());
                    break;

                case ESM::REC_DCOU:
                    if (preparedDeaths)
                    {
                        reader.skipRecord();
                        auto apply = std::move(preparedDeaths);
                        if (!apply()) throw std::runtime_error("Prepared deaths no longer match cleared manager");
                        break;
                    }
                    MWBase::Environment::get().getMechanicsManager()->readRecord(reader, n.toInt());
                    break;
                case ESM::REC_STLN:
                    if (preparedStolen)
                    {
                        reader.skipRecord();
                        auto apply = std::move(preparedStolen);
                        if (!apply()) throw std::runtime_error("Prepared stolen items no longer match cleared manager");
                    }
                    else MWBase::Environment::get().getMechanicsManager()->readRecord(reader, n.toInt());
                    break;

                case ESM::REC_INPU:
                    MWBase::Environment::get().getInputManager()->readRecord(reader, n.toInt());
                    break;

                case ESM::REC_LUAM:
                    MWBase::Environment::get().getLuaManager()->readRecord(reader, n.toInt());
                    break;

                default:

                    // ignore invalid records
                    Log(Debug::Warning) << "Warning: Ignoring unknown record: " << n.toStringView();
                    reader.skipRecord();
            }
            int progressPercent = static_cast<int>(float(reader.getFileOffset()) / total * 100);
            if (progressPercent > currentPercent)
            {
                listener.increaseProgress(progressPercent - currentPercent);
                currentPercent = progressPercent;
            }
        }
        mCharacterManager.setCurrentCharacter(character);

        mState = State_Running;

        mLastSavegame = filepath;

        MWBase::Environment::get().getWindowManager()->setNewGame(false);
        if (preparedProjectiles)
        {
            auto apply = std::move(preparedProjectiles);
            if (!apply())
                throw std::runtime_error("Prepared projectiles no longer match the cleared World");
        }
        MWBase::Environment::get().getWorld()->saveLoaded(reader);
        actorIdConverter.apply();
        MWBase::Environment::get().getWorld()->setupPlayer();
        MWBase::Environment::get().getWorld()->renderPlayer();
        MWBase::Environment::get().getWindowManager()->updatePlayer();
        MWBase::Environment::get().getMechanicsManager()->playerLoaded();
        MWBase::Environment::get().getWorld()->toggleVanityMode(false);

        if (firstPersonCam != MWBase::Environment::get().getWorld()->isFirstPerson())
            MWBase::Environment::get().getWorld()->togglePOV();

        MWWorld::ConstPtr ptr = MWMechanics::getPlayer();

        if (ptr.isInCell())
        {
            const ESM::RefId cellId = ptr.getCell()->getCell()->getId();

            // Use detectWorldSpaceChange=false, otherwise some of the data we just loaded would be cleared again
            MWBase::Environment::get().getWorld()->changeToCell(cellId, ptr.getRefData().getPosition(), false, false);
        }
        else
        {
            // Cell no longer exists (i.e. changed game files), choose a default cell
            Log(Debug::Warning) << "Player character's cell no longer exists, changing to the default cell";
            ESM::ExteriorCellLocation cellIndex(0, 0, ESM::Cell::sDefaultWorldspaceId);
            MWWorld::CellStore& cell = MWBase::Environment::get().getWorldModel()->getExterior(cellIndex);
            const osg::Vec2f posFromIndex = ESM::indexToPosition(cellIndex, false);
            ESM::Position pos;
            pos.pos[0] = posFromIndex.x();
            pos.pos[1] = posFromIndex.y();
            pos.pos[2] = 0; // should be adjusted automatically (adjustPlayerPos=true)
            pos.rot[0] = 0;
            pos.rot[1] = 0;
            pos.rot[2] = 0;
            MWBase::Environment::get().getWorld()->changeToCell(cell.getCell()->getId(), pos, true, false);
        }

        MWBase::Environment::get().getWorld()->updateProjectilesCasters();

        if (deferredQuickKeys)
        {
            const auto end = reader.getContext();
            reader.restoreContext(*deferredQuickKeys);
            MWBase::Environment::get().getWindowManager()->readRecord(reader, ESM::REC_KEYS);
            reader.restoreContext(end);
        }

        // Vanilla MW will restart startup scripts when a save game is loaded. This is unintuitive,
        // but some mods may be using it as a reload detector.
        MWBase::Environment::get().getScriptManager()->getGlobalScripts().addStartup();

        // Since we passed "changeEvent=false" to changeCell, we shouldn't have triggered the cell change flag.
        // But make sure the flag is cleared anyway in case it was set from an earlier game.
        MWBase::Environment::get().getWorldScene()->markCellAsUnchanged();

        MWBase::Environment::get().getLuaManager()->gameLoaded();
        for (int actorId : actorIdConverter.mGraveyard)
        {
            auto mapped = actorIdConverter.mMappings.find(actorId);
            if (mapped != actorIdConverter.mMappings.end())
                MWBase::Environment::get().getMechanicsManager()->cleanupSummonedCreature(mapped->second);
        }
        world.finishSaveLoad();
        if (preparedSpellLists)
        {
            world.getStore().finishSpellListRestore();
            MWBase::Environment::get().getWorldModel()->finishActorCustomDataRestore();
            MWBase::Environment::get().getWorldModel()->finishCellReferenceRestore();
        }
        if (transaction)
        {
            transaction->commit();
            // Once published, later reporting/preference failures must not
            // clear the newly committed game as if installation had failed.
            restorationStarted = false;
            transaction.reset();
        }
        if (character)
            Settings::saves().mCharacter.set(Files::pathToUnicodeString(character->getPath().filename()));
        MWBase::Environment::get().getWorld()->observeOblivionState("load-complete", filepath);
    }
    catch (const SaveVersionTooNewError& e)
    {
        rollback();
        std::string error = "#{OMWEngine:LoadingRequiresNewVersionError}";
        printSavegameFormatError(e.what(), error, restorationStarted);
    }
    catch (const SaveVersionTooOldError& e)
    {
        rollback();
        const char* release;
        // Report the last version still capable of reading this save
        if (e.getFormatVersion() < ESM::OpenMW0_49MinSaveGameFormatVersion)
            release = "OpenMW 0.48.0";
        else
        {
            // Insert additional else if statements above to cover future releases
            static_assert(ESM::MinSupportedSaveGameFormatVersion <= ESM::OpenMW0_49MinSaveGameFormatVersion);
            release = "OpenMW 0.52.0";
        }
        auto l10n = MWBase::Environment::get().getL10nManager()->getContext("OMWEngine");
        std::string error = l10n->formatMessage("LoadingRequiresOldVersionError", { "version" }, { release });
        printSavegameFormatError(e.what(), error, restorationStarted);
    }
    catch (const std::exception& e)
    {
        rollback();
        std::string error = "#{OMWEngine:LoadingFailed}: " + std::string(e.what());
        printSavegameFormatError(e.what(), error, restorationStarted);
    }
}

void MWState::StateManager::printSavegameFormatError(
    const std::string& exceptionText, const std::string& messageBoxText, bool restorationStarted)
{
    Log(Debug::Error) << "Failed to load saved game: " << exceptionText;

    if (restorationStarted)
        cleanup(true);
    if (restorationStarted || mState == State_NoGame)
        MWBase::Environment::get().getWindowManager()->pushGuiMode(MWGui::GM_MainMenu);

    std::vector<std::string> buttons;
    buttons.emplace_back("#{Interface:OK}");

    MWBase::Environment::get().getWindowManager()->interactiveMessageBox(messageBoxText, buttons);
}

void MWState::StateManager::quickLoad()
{
    if (Character* currentCharacter = getCurrentCharacter())
    {
        if (currentCharacter->begin() == currentCharacter->end())
            return;
        // use requestLoad, otherwise we can crash by loading during the wrong part of the frame
        requestLoad(currentCharacter, currentCharacter->begin()->mPath);
    }
}

void MWState::StateManager::deleteGame(const MWState::Character* character, const MWState::Slot* slot)
{
    if (mRetainedRuntime) throw std::logic_error("Save deletion requires a completed runtime load transaction");
    const std::filesystem::path savePath = slot->mPath;
    mCharacterManager.deleteSlot(slot, character);
    if (mLastSavegame == savePath)
    {
        if (character != nullptr)
            mLastSavegame = character->begin()->mPath;
        else
            mLastSavegame.clear();
    }
}

MWState::Character* MWState::StateManager::getCurrentCharacter()
{
    return mCharacterManager.getCurrentCharacter();
}

MWState::StateManager::CharacterIterator MWState::StateManager::characterBegin()
{
    return mCharacterManager.begin();
}

MWState::StateManager::CharacterIterator MWState::StateManager::characterEnd()
{
    return mCharacterManager.end();
}

void MWState::StateManager::update(float duration)
{
    mTimePlayed += duration;

    // Note: It would be nicer to trigger this from InputManager, i.e. the very beginning of the frame update.
    if (mLoadPrompt != LoadPrompt::None)
    {
        int iButton = MWBase::Environment::get().getWindowManager()->readPressedButton();
        MWState::Character* curCharacter = getCurrentCharacter();
        if (iButton >= 0 && mLoadPrompt == LoadPrompt::Defeat)
        {
            mLoadPrompt = LoadPrompt::None;
            endGame();
            const auto windows = MWBase::Environment::get().getWindowManager();
            windows->pushGuiMode(MWGui::GM_MainMenu);
            if (characterBegin() != characterEnd())
                for (auto* window : windows->getGuiModeWindows(MWGui::GM_MainMenu))
                    if (auto* menu = dynamic_cast<MWGui::MainMenu*>(window))
                        menu->showSaveGameDialog(true);
        }
        else if (iButton == 0 && curCharacter)
        {
            mLoadPrompt = LoadPrompt::None;
            // Load last saved game for current character
            // loadGame resets the game state along with mLastSavegame so we want to preserve it
            const std::filesystem::path filePath = std::move(mLastSavegame);
            loadGame(curCharacter, filePath);
        }
        else if (iButton == 1)
        {
            mLoadPrompt = LoadPrompt::None;
            MWBase::Environment::get().getWindowManager()->pushGuiMode(MWGui::GM_MainMenu);
        }
    }

    if (mNewGameRequest)
    {
        MWBase::Environment::get().getWindowManager()->removeGuiMode(MWGui::GM_MainMenu);
        newGame();
        mNewGameRequest = false;
    }

    if (mLoadRequest)
    {
        MWBase::Environment::get().getWindowManager()->removeGuiMode(MWGui::GM_MainMenu);
        const Character* character = mLoadRequest->first;
        // The character may have been deleted after the request was made
        const bool validCharacter = std::ranges::find_if(mCharacterManager, [=](const Character& c) {
            return &c == character;
        }) != mCharacterManager.end();
        if (!validCharacter)
            character = getCurrentCharacter();
        loadGame(character, mLoadRequest->second);
        mLoadRequest = std::nullopt;
    }

    // Original quest scripts request Autosave while a dialogue result is still
    // executing. Open windows cannot be serialized here: keep the request until
    // the normal UI gate permits saving, after all load/new-game work above.
    if (mAutosaveRequested && !mRetainedRuntime)
    {
        if (mState != State_Running || mQuitRequest || !Settings::saves().mAutosave)
            mAutosaveRequested = false;
        else if (MWBase::Environment::get().getWindowManager()->isSavingAllowed())
        {
            // Consume before save callbacks, including a failed write. Repeated
            // requests while blocked coalesce; a later new request can retry.
            mAutosaveRequested = false;
            quickSave("Autosave");
        }
    }
}

bool MWState::StateManager::confirmLoading(const std::vector<std::string_view>& missingFiles) const
{
    std::ostringstream stream;
    for (auto& contentFile : missingFiles)
    {
        Log(Debug::Warning) << "Warning: Saved game dependency " << contentFile << " is missing.";
        stream << contentFile << "\n";
    }

    auto fullList = stream.str();
    if (!fullList.empty())
        fullList.pop_back();

    constexpr size_t missingPluginsDisplayLimit = 12;

    std::vector<std::string> buttons;
    buttons.emplace_back("#{Interface:Yes}");
    buttons.emplace_back("#{Interface:Copy}");
    buttons.emplace_back("#{Interface:No}");
    std::string message = "#{OMWEngine:MissingContentFilesConfirmation}";

    auto l10n = MWBase::Environment::get().getL10nManager()->getContext("OMWEngine");
    message += l10n->formatMessage("MissingContentFilesList", { "files" }, { static_cast<int>(missingFiles.size()) });
    auto cappedSize = std::min(missingFiles.size(), missingPluginsDisplayLimit);
    if (cappedSize == missingFiles.size())
    {
        message += fullList;
    }
    else
    {
        for (size_t i = 0; i < cappedSize - 1; ++i)
        {
            message += missingFiles[i];
            message += "\n";
        }

        message += "...";
    }

    message
        += l10n->formatMessage("MissingContentFilesListCopy", { "files" }, { static_cast<int>(missingFiles.size()) });

    int selectedButton = -1;
    while (true)
    {
        auto windowManager = MWBase::Environment::get().getWindowManager();
        windowManager->interactiveMessageBox(message, buttons, true, selectedButton);
        selectedButton = windowManager->readPressedButton();
        if (selectedButton == 0)
            break;

        if (selectedButton == 1)
        {
            SDL_SetClipboardText(fullList.c_str());
            continue;
        }

        return false;
    }

    return true;
}

void MWState::StateManager::writeScreenshot(std::vector<char>& imageData) const
{
    int screenshotW = 259 * 2, screenshotH = 133 * 2; // *2 to get some nice antialiasing

    osg::ref_ptr<osg::Image> screenshot(new osg::Image);

    MWBase::Environment::get().getWorld()->screenshot(screenshot.get(), screenshotW, screenshotH);

    osgDB::ReaderWriter* readerwriter = osgDB::Registry::instance()->getReaderWriterForExtension("jpg");
    if (!readerwriter)
    {
        Log(Debug::Error) << "Error: Unable to write screenshot, can't find a jpg ReaderWriter";
        return;
    }

    std::ostringstream ostream;
    osgDB::ReaderWriter::WriteResult result = readerwriter->writeImage(*screenshot, ostream);
    if (!result.success())
    {
        Log(Debug::Error) << "Error: Unable to write screenshot: " << result.message() << " code " << result.status();
        return;
    }

    std::string data = ostream.str();
    imageData = std::vector<char>(data.begin(), data.end());
}

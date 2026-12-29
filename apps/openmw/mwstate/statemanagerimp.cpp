#include "statemanagerimp.hpp"

#include "saveheader.hpp"

#include <filesystem>
#include <stdexcept>

#include <SDL_clipboard.h>

#include <components/debug/debuglog.hpp>

#include <components/esm3/actoridconverter.hpp>
#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/loadcell.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/fogstate.hpp>
#include <components/esm3/objectstate.hpp>
#include <components/esm3/dialoguestate.hpp>
#include <components/esm3/stolenitems.hpp>
#include <components/esm3/globalscript.hpp>
#include <components/esm3/npcstate.hpp>
#include <components/esm3/creaturestate.hpp>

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
#include "../mwworld/containerstore.hpp"
#include "../mwworld/class.hpp"
#include "../mwworld/datetimemanager.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/globals.hpp"
#include "../mwworld/scene.hpp"
#include "../mwworld/worldmodel.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/npcstats.hpp"

#include "../mwscript/globalscripts.hpp"

#include "quicksavemanager.hpp"

struct MWState::StateManager::RetainedRuntime::Data
{
    StateManager* mOwner;
    State mState = State_NoGame;
    Character* mCharacter = nullptr;
    double mTimePlayed = 0;
    std::filesystem::path mLastSavegame;
    LoadPrompt mLoadPrompt = LoadPrompt::None;
    std::optional<AutosaveSource> mAutosaveRequest;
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
        swap(mOwner->mAutosaveRequest, mAutosaveRequest);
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
    mAutosaveRequest.reset();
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

void MWState::StateManager::askLeaveGame(std::string_view message, std::string returnLabel, std::string exitLabel)
{
    if (mLoadPrompt != LoadPrompt::None || mState == State_NoGame)
        return;
    MWBase::Environment::get().getWindowManager()->interactiveMessageBox(
        message, { "#{sCancel}", std::move(returnLabel), std::move(exitLabel) }, false, 0);
    mLoadPrompt = LoadPrompt::LeaveGame;
}

bool MWState::StateManager::shouldEndBlockingMenu(int pressedButton)
{
    // Loading or clearing a world must wait until Activate has unwound.
    // Only consume a cancellation here. The normal update owns any
    // accepted request, including its message box result.
    if (mLoadPrompt == LoadPrompt::LeaveGame && pressedButton == 0)
    {
        MWBase::Environment::get().getWindowManager()->readPressedButton();
        mLoadPrompt = LoadPrompt::None;
    }
    return mLoadRequest || mNewGameRequest || (mLoadPrompt == LoadPrompt::LeaveGame && pressedButton > 0);
}

void MWState::StateManager::askLoadRecent()
{
    if (MWBase::Environment::get().getWindowManager()->getMode() == MWGui::GM_MainMenu)
        return;

    if (mLoadPrompt == LoadPrompt::None)
    {
        // A game with a separate pause menu keeps the death scene behind
        // its Load page. Returning from the list must leave the game ended.
        const auto windows = MWBase::Environment::get().getWindowManager();
        for (auto* window : windows->getGuiModeWindows(MWGui::GM_MainMenu))
        {
            auto* menu = dynamic_cast<MWGui::MainMenu*>(window);
            if (!menu || !menu->hasPauseMenu())
                continue;
            if (mState == State_Running)
                endGame();
            windows->pushGuiMode(MWGui::GM_MainMenu);
            menu->showSaveGameDialog(true, true);
            return;
        }

        if (mLastSavegame.empty()) // no saves
        {
            windows->pushGuiMode(MWGui::GM_MainMenu);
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

            auto l10n = MWBase::Environment::get().getL10nManager()->getContext("OMWEngine");
            const auto message = l10n->formatMessage("AskLoadLastSave", { "save" }, { L10n::toUnicode(saveName) });
            windows->interactiveMessageBox(message, { "#{Interface:Yes}", "#{Interface:No}" });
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
        prepareSave(world);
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
        writeProfile(profile);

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
            + world.countSavedGameRecords() + extraRecordCount()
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
        writeExtraRecords(world, writer);
        world.write(writer, listener);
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
        saveEvent(world, "save-complete", slot->mPath);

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

void MWState::StateManager::requestAutosave(AutosaveSource source)
{
    if (mState != State_Running || mQuitRequest
        || (source == AutosaveSource::Script && !Settings::saves().mAutosave))
        return;

    if (mAutosaveRequest)
    {
        // One write serves both requests. A later change to the general
        // setting must not cancel travel approved by the map.
        if (source == AutosaveSource::Travel)
            mAutosaveRequest = source;
        return;
    }
    mAutosaveRequest = source;
    // A quest result may immediately open a journal notice. Announce the
    // request alongside it, but leave the write to the normal saving gate.
    auto* windows = MWBase::Environment::get().getWindowManagerOrNull();
    if (windows && !mRetainedRuntime)
        if (const auto label = windows->getGameSettingString("Interface:Autosaving", {}); !label.empty())
            windows->messageBox(label, MWGui::ShowInDialogueMode_Never);
}

bool MWState::StateManager::canQuickSave(const MWBase::World& world) const
{
    return world.getGlobalInt(MWWorld::Globals::sCharGenState) == -1;
}

void MWState::StateManager::openSave(ESM::ESMReader& reader, const std::filesystem::path& path)
{
    reader.open(path);
}

ESM::SavedGame MWState::StateManager::preflight(ESM::ESMReader& reader, MWBase::World& world)
{
    return inspectSave(reader, world.getGameProfile()).mProfile;
}

void MWState::StateManager::quickSave(std::string name)
{
    writeQuickSave(std::move(name));
}

void MWState::StateManager::writeQuickSave(std::string name)
{
    const MWBase::World* world = MWBase::Environment::get().getWorld();
    // No game's globals are available at the main menu. Keep this guard
    // ahead of profile/global queries, as well as the actual save operation.
    if (!(mState == State_Running
            && canQuickSave(*world)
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
    try
    {
        Log(Debug::Info) << "Reading save file " << filepath.filename();

        auto& world = *MWBase::Environment::get().getWorld();
        ESM::ESMReader reader;
        openSave(reader, filepath);

        ESM::FormatVersion version = reader.getFormatVersion();
        if (version > ESM::CurrentSaveGameFormatVersion)
            throw SaveVersionTooNewError(version);
        else if (version < ESM::MinSupportedSaveGameFormatVersion)
            throw SaveVersionTooOldError(version);

        std::map<int, int> contentFileMap = buildContentFileIndexMap(reader);
        reader.setContentFileMapping(&contentFileMap);
        const auto admittedProfile = preflight(reader, world);
        const auto missing = admittedProfile.getMissingContentFiles(world.getContentFiles());
        if (!missing.empty() && !confirmLoading(missing))
            return;

        auto plan = prepareLoad(reader, world);
        // Staged loads restore the outgoing game on unwinding. Only a
        // destructive, in-place load needs cleanup from the error handler.
        restorationStarted = !plan;
        cleanup(bool(plan));
        if (plan)
            plan->install();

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

            if (!plan || !plan->readRecord(reader, n.toInt()))
            {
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
                        MWBase::Environment::get().getDialogueManager()->readRecord(reader, n.toInt());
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

                    case ESM::REC_CAM_:
                        reader.getHNT(firstPersonCam, "FIRS");
                        break;

                    case ESM::REC_GSCR:
                        MWBase::Environment::get().getScriptManager()->getGlobalScripts().readRecord(reader, n.toInt());
                        break;

                    case ESM::REC_PROJ:
                    case ESM::REC_MPRJ:
                    case ESM::REC_WTHR:
                        world.readRecord(reader, n.toInt());
                        break;

                    case ESM::REC_GMAP:
                    case ESM::REC_KEYS:
                    case ESM::REC_ASPL:
                    case ESM::REC_MARK:

                        MWBase::Environment::get().getWindowManager()->readRecord(reader, n.toInt());
                        break;

                    case ESM::REC_DCOU:
                    case ESM::REC_STLN:
                        MWBase::Environment::get().getMechanicsManager()->readRecord(reader, n.toInt());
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
        if (plan)
            plan->finishRecords(reader);
        else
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

        if (plan)
            plan->playerRestored(reader);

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
        if (plan)
            plan->commit();
        if (character)
            Settings::saves().mCharacter.set(Files::pathToUnicodeString(character->getPath().filename()));
        saveEvent(*MWBase::Environment::get().getWorld(), "load-complete", filepath);
    }
    catch (const RequiredContentError& e)
    {
        // Preflight has already restored the reader. The current game and
        // save slots are untouched. Keep the file list available for copying.
        Log(Debug::Error) << "Failed to load saved game: " << e.what();
        if (mState == State_NoGame)
            MWBase::Environment::get().getWindowManager()->pushGuiMode(MWGui::GM_MainMenu);
        confirmLoading({ e.mFiles.begin(), e.mFiles.end() }, true);
    }
    catch (const SaveVersionTooNewError& e)
    {
        std::string error = "#{OMWEngine:LoadingRequiresNewVersionError}";
        printSavegameFormatError(e.what(), error, restorationStarted);
    }
    catch (const SaveVersionTooOldError& e)
    {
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
        if (iButton >= 0 && mLoadPrompt == LoadPrompt::LeaveGame)
        {
            mLoadPrompt = LoadPrompt::None;
            if (iButton == 1)
            {
                // Clear the live game only after the modal and its input
                // callbacks have unwound. Keep the save list and application.
                cleanup();
                MWBase::Environment::get().getWindowManager()->pushGuiMode(MWGui::GM_MainMenu);
                return;
            }
            if (iButton == 2)
                requestQuit();
        }
        else if (iButton >= 0 && mLoadPrompt == LoadPrompt::Defeat)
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
        else if (iButton == 0)
        {
            mLoadPrompt = LoadPrompt::None;
            // A save opened by path may not have a registered character.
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
        auto windows = MWBase::Environment::get().getWindowManager();
        windows->removeGuiMode(MWGui::GM_MainMenu);
        newGame();
        mNewGameRequest = false;
        // A menu-started game with an independent race editor opens it after
        // the intro and player placement, before the first tutorial update.
        // Script-driven character creation registers no standalone race window.
        if (mState == State_Running && !windows->getGuiModeWindows(MWGui::GM_Race).empty()
            && !windows->containsMode(MWGui::GM_Race))
            windows->pushGuiMode(MWGui::GM_Race);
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
    if (mAutosaveRequest && !mRetainedRuntime)
    {
        if (mState != State_Running || mQuitRequest
            || (*mAutosaveRequest == AutosaveSource::Script && !Settings::saves().mAutosave))
            mAutosaveRequest.reset();
        else if (MWBase::Environment::get().getWindowManager()->isSavingAllowed())
        {
            // Consume before save callbacks, including a failed write. Repeated
            // requests while blocked coalesce; a later new request can retry.
            mAutosaveRequest.reset();
            // The request already displayed its notice. The player can
            // spend long enough reading a quest for that notice to expire.
            // Write the slot without reissuing the menu command.
            writeQuickSave("Autosave");
        }
    }
}

bool MWState::StateManager::confirmLoading(const std::vector<std::string_view>& missingFiles, bool required) const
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
    std::string message, copyHint;
    auto windowManager = MWBase::Environment::get().getWindowManager();
    if (required)
    {
        message = windowManager->getGameSettingString("Interface:MissingContent", {});
        message += '\n';
        const auto copy = windowManager->getGameSettingString("Interface:Copy", {});
        buttons.emplace_back(copy.empty() ? "#{sOK}" : "#{sCancel}");
        if (!copy.empty())
            buttons.emplace_back(copy);
    }
    else
    {
        buttons = { "#{Interface:Yes}", "#{Interface:Copy}", "#{Interface:No}" };
        message = "#{OMWEngine:MissingContentFilesConfirmation}";
        auto l10n = MWBase::Environment::get().getL10nManager()->getContext("OMWEngine");
        const int count = static_cast<int>(missingFiles.size());
        message += l10n->formatMessage("MissingContentFilesList", { "files" }, { count });
        copyHint = l10n->formatMessage("MissingContentFilesListCopy", { "files" }, { count });
    }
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

    message += copyHint;

    int selectedButton = -1;
    while (true)
    {
        windowManager->interactiveMessageBox(message, buttons, true, selectedButton);
        selectedButton = windowManager->readPressedButton();
        if (selectedButton == 0)
            return !required;

        if (selectedButton == 1)
        {
            SDL_SetClipboardText(fullList.c_str());
            continue;
        }

        return false;
    }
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

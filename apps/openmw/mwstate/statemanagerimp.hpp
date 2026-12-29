#ifndef GAME_STATE_STATEMANAGER_H
#define GAME_STATE_STATEMANAGER_H

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../mwbase/statemanager.hpp"

#include "charactermanager.hpp"

namespace ESM { struct SavedGame; class ESMWriter; }
namespace MWBase { class World; }

namespace MWState
{
    class StateManager : public MWBase::StateManager
    {
    public:
        // Runtime selection leaves the save library and queued process requests in place.
        // Stop update/input users before selection. Saves/deletions require a finished load.
        class RetainedRuntime
        {
            friend class StateManager;
            struct Data;
            std::unique_ptr<Data> mData;
            explicit RetainedRuntime(std::unique_ptr<Data> data);
        public:
            ~RetainedRuntime();
            RetainedRuntime(RetainedRuntime&&) noexcept;
            RetainedRuntime& operator=(RetainedRuntime&&) noexcept;
            RetainedRuntime(const RetainedRuntime&) = delete;
            bool detach() noexcept;
            bool exchange() noexcept;
            bool restore() noexcept;
            void discard() noexcept;
        };
        RetainedRuntime retainRuntime();

    protected:
        // Some saves require all recorded definitions. Never offer to
        // proceed when loading without one of them would fail unconditionally.
        struct RequiredContentError : std::runtime_error
        {
            std::vector<std::string> mFiles;
            RequiredContentError(const std::string& reason, std::vector<std::string> files)
                : std::runtime_error(reason)
                , mFiles(std::move(files))
            {
            }
        };

        // A staged load owns the outgoing game until commit. On exceptions
        // release incoming plans before rolling back the retained services.
        struct LoadPlan
        {
            virtual ~LoadPlan() = default;
            virtual void install() = 0;
            virtual bool readRecord(ESM::ESMReader& reader, std::uint32_t type) = 0;
            virtual void finishRecords(const ESM::ESMReader& reader) = 0;
            virtual void playerRestored(ESM::ESMReader& reader) = 0;
            virtual void commit() = 0;
        };

        virtual void openSave(ESM::ESMReader& reader, const std::filesystem::path& path);
        virtual ESM::SavedGame preflight(ESM::ESMReader& reader, MWBase::World& world);
        virtual std::unique_ptr<LoadPlan> prepareLoad(ESM::ESMReader&, MWBase::World&) { return {}; }
        virtual void prepareSave(MWBase::World&) {}
        virtual std::size_t extraRecordCount() const { return 0; }
        virtual void writeExtraRecords(MWBase::World&, ESM::ESMWriter&) const {}
        virtual void writeProfile(ESM::SavedGame&) const {}
        bool canQuickSave(const MWBase::World& world) const override;
        virtual void saveEvent(MWBase::World&, std::string_view, const std::filesystem::path&) {}

    private:
        RetainedRuntime::Data* mRetainedRuntime = nullptr;
        bool mQuitRequest;
        enum class LoadPrompt { None, Recent, Defeat, LeaveGame };
        LoadPrompt mLoadPrompt = LoadPrompt::None;
        bool mNewGameRequest = false;
        std::optional<AutosaveSource> mAutosaveRequest;
        std::optional<std::pair<const Character*, std::filesystem::path>> mLoadRequest;
        State mState;
        CharacterManager mCharacterManager;
        double mTimePlayed;
        std::filesystem::path mLastSavegame;

    private:
        void cleanup(bool force = false);
        void writeQuickSave(std::string name);

        void printSavegameFormatError(
            const std::string& exceptionText, const std::string& messageBoxText, bool restorationStarted);

        bool confirmLoading(const std::vector<std::string_view>& missingFiles, bool required = false) const;

        void writeScreenshot(std::vector<char>& imageData) const;

        std::map<int, int> buildContentFileIndexMap(const ESM::ESMReader& reader) const;

    public:
        StateManager(const std::filesystem::path& saves, const std::vector<std::string>& contentFiles);
        ~StateManager() override;

        void requestQuit() override;

        bool hasQuitRequest() const override;

        void askLoadRecent() override;
        void requestDefeatReload(std::string_view message) override;
        void askLeaveGame(std::string_view message, std::string returnLabel, std::string exitLabel);
        bool shouldEndBlockingMenu(int pressedButton) override;

        void requestNewGame() override { mNewGameRequest = true; }
        void requestLoad(const Character* character, const std::filesystem::path& filepath) override
        {
            mLoadRequest.emplace(character, filepath);
        }

        State getState() const override;

        void newGame(bool bypass = false) override;
        ///< Start a new game.
        ///
        /// \param bypass Skip new game mechanics.

        void endGame();

        void resumeGame() override;

        void deleteGame(const MWState::Character* character, const MWState::Slot* slot) override;
        ///< Delete a saved game slot from this character. If all save slots are deleted, the character will be deleted
        ///< too.

        void saveGame(std::string_view description, const Slot* slot = nullptr) override;
        ///< Write a saved game to \a slot or create a new slot if \a slot == 0.
        ///
        /// \note Slot must belong to the current character.

        /// Saves a file, using supplied filename, overwritting if needed
        /** This is mostly used for quicksaving and autosaving, for they use the same name over and over again
            \param name Name of save, defaults to "Quicksave"**/
        void quickSave(std::string name = "Quicksave") override;
        void requestAutosave(AutosaveSource source = AutosaveSource::Script) override;

        /// Loads the last saved file
        /** Used for quickload **/
        void quickLoad() override;

        void loadGame(const std::filesystem::path& filepath) override;
        ///< Load a saved game directly from the given file path. This will search the CharacterManager
        /// for a Character containing this save file, and set this Character current if one was found.
        /// Otherwise, a new Character will be created.

        void loadGame(const Character* character, const std::filesystem::path& filepath) override;
        ///< Load a saved game file belonging to the given character.

        Character* getCurrentCharacter() override;
        ///< @note May return null.

        CharacterIterator characterBegin() override;
        ///< Any call to SaveGame and getCurrentCharacter can invalidate the returned
        /// iterator.

        CharacterIterator characterEnd() override;

        void update(float duration);
    };
}

#endif

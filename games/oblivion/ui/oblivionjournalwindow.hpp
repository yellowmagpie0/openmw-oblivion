#ifndef OPENMW_MWGUI_OBLIVIONJOURNALWINDOW_H
#define OPENMW_MWGUI_OBLIVIONJOURNALWINDOW_H

#include "questguidance.hpp"
#include <apps/openmw/mwgui/gamejournal.hpp>
#include <components/esm3/queststate.hpp>

namespace MWGui
{
    class OblivionJournalWindow final : public GameJournal
    {
    public:
        OblivionJournalWindow();
        const ESM::FormKey& tracked() const { return mState.mQuest; }
        void trackQuest(const ESM::FormKey& quest) { mState.mQuest = quest; }
        void recordDate(ESM::TrackedQuest::Entry entry, ESM::TrackedQuest::Date date);
        std::string entryDate(const ESM::FormKey& quest, const MWWorld::OblivionJournalStep& note) const;

        void onOpen() override;
        void onResChange(int width, int height) override;
        void clear() override;
        MyGUI::Widget* getDefaultKeyFocus() override;
        bool onControllerButtonEvent(const SDL_ControllerButtonEvent& arg) override;
        std::string_view getWindowIdForLua() const override { return "Journal"; }

        std::optional<MWWorld::QuestObjective> refreshObjective() override;
        std::size_t countSavedGameRecords() const override { return mState.mQuest.isNull() && mState.mDates.empty() ? 0 : 1; }
        void write(ESM::ESMWriter& writer) const override;
        void readRecord(ESM::ESMReader& reader, std::uint32_t type) override;

    private:
        void checkTrackedQuest(const std::optional<MWWorld::QuestObjective>& objective);
        void populate();
        void showSelection();
        void layoutNotes();
        void selectTab(MyGUI::Widget* sender);
        void selectQuest(MyGUI::ListBox*, std::size_t index);
        void toggleDebug(MyGUI::Widget*);
        void track(MyGUI::Widget*);
        void close(MyGUI::Widget*);

        MyGUI::ListBox* mList;
        MyGUI::TextBox* mTitle;
        MyGUI::EditBox* mNotes;
        MyGUI::EditBox* mDebug;
        MyGUI::Button* mActiveButton;
        MyGUI::Button* mFinishedButton;
        MyGUI::Button* mDebugButton;
        MyGUI::Button* mTrackButton;
        std::vector<MWWorld::OblivionJournalQuest> mQuests;
        std::vector<std::size_t> mRows;
        ESM::FormKey mSelected;
        ESM::TrackedQuest mState;
        bool mFinished = false;
        bool mShowDebug = false;
    };
}

#endif

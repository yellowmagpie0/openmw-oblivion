#ifndef OPENMW_GAME_MWGUI_HUD_H
#define OPENMW_GAME_MWGUI_HUD_H

#include <array>
#include <memory>
#include <vector>

#include "mapwindow.hpp"
#include "menuview.hpp"
#include "presentationrules.hpp"
#include "spellicons.hpp"
#include "statswatcher.hpp"

namespace MWWorld
{
    class Ptr;
}

namespace MWGui
{
    enum class HudEventKind;
    class DragAndDrop;
    class ItemWidget;
    class SpellWidget;

    class HUD : public WindowBase, public LocalMapBase, public StatsListener
    {
    public:
        HUD(CustomMarkerCollection& customMarkers, DragAndDrop* dragAndDrop, MWRender::LocalMap* localMapRender);
        virtual ~HUD();
        void initViews(CreateMenuView create, const VFS::Manager& vfs);
        void setWorldPrompt(bool active);
        void setValue(std::string_view id, const MWMechanics::DynamicStat<float>& value) override;

        /// Set time left for the player to start drowning
        /// @param time time left to start drowning
        /// @param maxTime how long we can be underwater (in total) until drowning starts
        void setDrowningTimeLeft(float time, float maxTime);
        void setDrowningBarVisible(bool visible);

        void setHmsVisible(bool visible);
        void setWeapVisible(bool visible);
        void setSpellVisible(bool visible);
        void setSneakVisible(bool visible);

        void setEffectVisible(bool visible);
        void setMinimapVisible(bool visible);

        void setSelectedSpell(const ESM::RefId& spellId, int successChancePercent);
        void setSelectedEnchantItem(const MWWorld::Ptr& item, int chargePercent);
        const MWWorld::Ptr& getSelectedEnchantItem();
        void setSelectedWeapon(const MWWorld::Ptr& item, int durabilityPercent);
        void unsetSelectedSpell();
        void unsetSelectedWeapon();

        void setCrosshairVisible(bool visible);
        void setCrosshairOwned(bool owned);
        bool setTarget(const MWWorld::Ptr& target);
        float getSubtitleBottom() const;

        void setMouseEmulationCursorVisible(bool visible);
        void setMouseEmulationCursorPosition(int left, int top);

        void addEvent(HudEventKind kind, std::string text);
        void onFrame(float dt) override;
        void setQuestObjective(const std::optional<MWWorld::QuestObjective>& objective);
        int getQuestObjectiveBottom() const;

        void setCellName(const std::string& cellName);

        bool getWorldMouseOver() { return mWorldMouseOver; }

        MyGUI::Widget* getEffectBox() { return mEffectBox; }

        void setEnemy(const MWWorld::Ptr& enemy);

        void clear() override;

        void dropDraggedItem(float mouseX, float mouseY);

    private:
        std::unique_ptr<MenuView> mStatusView;
        std::unique_ptr<MenuView> mReticleView;
        std::unique_ptr<MenuView> mTargetView;
        HudTarget mTarget;
        std::unique_ptr<MenuView> mBreathView;
        bool mShowReticle = false;
        bool mShowBreath = false;
        bool mWorldPrompt = false;
        bool mShowSneak = false;
        bool mOwned = false;
        void updateViews(float dt);
        void updateEffectViews();
        std::vector<ESM::RefId> mEffectViewIds;

        struct EventRow
        {
            MyGUI::TextBox* mText = nullptr;
            float mTimeLeft = 0.f;
        };
        std::array<EventRow, 4> mEventRows{};
        void updateEvents(float dt);

        MyGUI::ProgressBar *mHealth = nullptr, *mMagicka = nullptr, *mStamina = nullptr, *mEnemyHealth = nullptr,
                           *mDrowning = nullptr;
        MyGUI::Widget* mHealthFrame = nullptr;
        MyGUI::Widget *mWeapBox = nullptr, *mSpellBox = nullptr, *mSneakBox = nullptr;
        ItemWidget* mWeapImage = nullptr;
        SpellWidget* mSpellImage = nullptr;
        MyGUI::ProgressBar *mWeapStatus = nullptr, *mSpellStatus = nullptr;
        MyGUI::Widget *mEffectBox = nullptr, *mMinimapBox = nullptr;
        MyGUI::Button* mMinimapButton = nullptr;
        MyGUI::ScrollView* mMinimap = nullptr;
        MyGUI::ImageBox* mCrosshair = nullptr;
        MyGUI::ImageBox* mMouseEmulationCursor = nullptr;
        MyGUI::TextBox* mCellNameBox = nullptr;
        MyGUI::TextBox* mWeaponSpellBox = nullptr;
        MyGUI::Widget* mQuestObjective = nullptr;
        int mQuestViewWidth = 0;
        MyGUI::EditBox* mQuestObjectiveText = nullptr;
        MyGUI::ImageBox* mQuestBearing = nullptr;
        MyGUI::TextBox* mQuestDistance = nullptr;
        std::optional<MWWorld::QuestMarker> mQuestBearingMarker;
        MyGUI::Widget *mDrowningBar = nullptr, *mDrowningFrame = nullptr, *mDrowningFlash = nullptr;
        DragAndDrop* mDragAndDrop;
        std::string mCellName;
        std::string mWeaponName;
        std::string mSpellName;
        std::unique_ptr<SpellIcons> mSpellIcons;
        ESM::RefNum mEnemyActor;

        // bottom left elements
        int mHealthManaStaminaBaseLeft, mWeapBoxBaseLeft, mSpellBoxBaseLeft, mSneakBoxBaseLeft;
        // bottom right elements
        int mMinimapBoxBaseRight, mEffectBoxBaseRight;

        float mCellNameTimer = 0.f;
        float mWeaponSpellTimer = 0.f;
        float mEnemyHealthTimer = -1;
        float mDrowningFlashTheta = 0.f;

        bool mMapVisible = true;
        bool mWeaponVisible = true;
        bool mSpellVisible = true;
        bool mWorldMouseOver = false;
        bool mIsDrowning = false;

        void onWorldClicked(MyGUI::Widget* sender);
        void onWorldMouseOver(MyGUI::Widget* sender, int x, int y);
        void onWorldMouseLostFocus(MyGUI::Widget* sender, MyGUI::Widget* newWidget);
        void onHMSClicked(MyGUI::Widget* sender);
        void onWeaponClicked(MyGUI::Widget* sender);
        void onMagicClicked(MyGUI::Widget* sender);
        void onMapClicked(MyGUI::Widget* sender);

        // LocalMapBase
        void customMarkerCreated(MyGUI::Widget* marker) override;
        void doorMarkerCreated(MyGUI::Widget* marker) override;

        void updateEnemyHealthBar();

        void updatePositions();
    };
}

#endif

#include "hud.hpp"

#include <algorithm>
#include <limits>
#include <utility>

#include <MyGUI_Button.h>
#include <MyGUI_TextIterator.h>
#include <MyGUI_EditBox.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_ProgressBar.h>
#include <MyGUI_RenderManager.h>
#include <MyGUI_RotatingSkin.h>
#include <MyGUI_ScrollView.h>

#include <components/esm3/loadgmst.hpp>
#include <components/esm3/loadmgef.hpp>
#include "presentationrules.hpp"
#include "tooltips.hpp"
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/settings/values.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/inputmanager.hpp"
#include "../mwbase/mechanicsmanager.hpp"
#include "../mwbase/statemanager.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwworld/class.hpp"
#include "../mwworld/inventorystore.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/worldmodel.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwrender/camera.hpp"

#include "draganddrop.hpp"
#include "inventorywindow.hpp"
#include "itemwidget.hpp"
#include "questbearing.hpp"
#include "spellicons.hpp"
#include "worlditemmodel.hpp"

namespace MWGui
{
    HUD::HUD(CustomMarkerCollection& customMarkers, DragAndDrop* dragAndDrop, MWRender::LocalMap* localMapRender)
        : WindowBase("openmw_hud.layout")
        , LocalMapBase(customMarkers, localMapRender, Settings::map().mLocalMapHudFogOfWar)
        , mDragAndDrop(dragAndDrop)
    {
        // Energy bars
        getWidget(mHealthFrame, "HealthFrame");
        getWidget(mHealth, "Health");
        getWidget(mMagicka, "Magicka");
        getWidget(mStamina, "Stamina");
        getWidget(mEnemyHealth, "EnemyHealth");
        mHealthManaStaminaBaseLeft = mHealthFrame->getLeft();

        MyGUI::Widget *healthFrame, *magickaFrame, *fatigueFrame;
        getWidget(healthFrame, "HealthFrame");
        getWidget(magickaFrame, "MagickaFrame");
        getWidget(fatigueFrame, "FatigueFrame");
        healthFrame->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onHMSClicked);
        magickaFrame->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onHMSClicked);
        fatigueFrame->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onHMSClicked);

        // Drowning bar
        getWidget(mDrowningBar, "DrowningBar");
        getWidget(mDrowningFrame, "DrowningFrame");
        getWidget(mDrowning, "Drowning");
        getWidget(mDrowningFlash, "Flash");
        mDrowning->setProgressRange(200);

        const MyGUI::IntSize& viewSize = MyGUI::RenderManager::getInstance().getViewSize();

        // Item and spell images and status bars
        getWidget(mWeapBox, "WeapBox");
        getWidget(mWeapImage, "WeapImage");
        getWidget(mWeapStatus, "WeapStatus");
        mWeapBoxBaseLeft = mWeapBox->getLeft();
        mWeapBox->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onWeaponClicked);

        getWidget(mSpellBox, "SpellBox");
        getWidget(mSpellImage, "SpellImage");
        getWidget(mSpellStatus, "SpellStatus");
        mSpellBoxBaseLeft = mSpellBox->getLeft();
        mSpellBox->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onMagicClicked);

        getWidget(mSneakBox, "SneakBox");
        mSneakBoxBaseLeft = mSneakBox->getLeft();

        getWidget(mEffectBox, "EffectBox");
        mEffectBoxBaseRight = viewSize.width - mEffectBox->getRight();

        getWidget(mMinimapBox, "MiniMapBox");
        mMinimapBoxBaseRight = viewSize.width - mMinimapBox->getRight();
        getWidget(mMinimap, "MiniMap");
        getWidget(mCompass, "Compass");
        getWidget(mMinimapButton, "MiniMapButton");
        mMinimapButton->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onMapClicked);

        getWidget(mCellNameBox, "CellName");
        getWidget(mWeaponSpellBox, "WeaponSpellName");

        getWidget(mCrosshair, "Crosshair");
        getWidget(mQuestObjective, "QuestObjective");
        getWidget(mQuestObjectiveText, "QuestObjectiveText");
        getWidget(mQuestBearing, "QuestBearing");
        getWidget(mQuestDistance, "QuestDistance");
        mQuestBearing->getSubWidgetMain()->castType<MyGUI::RotatingSkin>()->setCenter({ 16, 16 });
        getWidget(mMouseEmulationCursor, "MouseEmulationCursor");

        mLocalMapZoom = 0.5f;

        LocalMapBase::init(mMinimap, mCompass);

        mMainWidget->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onWorldClicked);
        mMainWidget->eventMouseMove += MyGUI::newDelegate(this, &HUD::onWorldMouseOver);
        mMainWidget->eventMouseLostFocus += MyGUI::newDelegate(this, &HUD::onWorldMouseLostFocus);

        mSpellIcons = std::make_unique<SpellIcons>();
    }

    void HUD::initViews(CreateMenuView create, const VFS::Manager& vfs)
    {
        mStatusView = create(*mMainWidget, vfs, "menus/main/hud_main_menu.xml");
        mReticleView = create(*mMainWidget, vfs, "menus/main/hud_reticle.xml");
        mTargetView = create(*mMainWidget, vfs, "menus/main/hud_info_menu.xml");
        if (mTargetView)
        {
            mTargetView->setVisible(false);
            mTargetView->set("hudinfomenu", "visible", 2);
        }
        mBreathView = create(*mMainWidget, vfs, "menus/breath_meter_menu.xml");
        if (mStatusView)
        {
            const auto bind = [&](std::string_view name, auto handler) {
                if (auto* button = mStatusView->button(name))
                {
                    button->setNeedKeyFocus(false);
                    button->eventMouseButtonClick += MyGUI::newDelegate(this, handler);
                }
            };
            bind("hudmain_bars_cover", &HUD::onHMSClicked);
            bind("hudmain_weapon_cover", &HUD::onWeaponClicked);
            bind("hudmain_magic_cover", &HUD::onMagicClicked);
            bind("hudmain_compass_cover", &HUD::onMapClicked);
            mStatusView->instantiate("hudmain_compass_icon", "hudmain_compass_heading", "player_marker");
            // The compass template uses type 99 for both goals. Its subtype
            // selects the quest or player marker image and user12 the tint.
            mStatusView->set("player_marker", "user5", 99);
            mStatusView->set("player_marker", "user6", 2);
            mStatusView->set("player_marker", "user9", 1);
            mStatusView->set("player_marker", "user11", 1);
            mStatusView->set("player_marker", "user12", 2);
            mStatusView->set("player_marker", "visible", 1);
            // Keep the existing controls as the authoritative state for the
            // stats listener, equipment changes and temporary visibility.
            for (auto* widget : { mHealthFrame, mMagicka->getParent(), mStamina->getParent(), mWeapBox,
                     mSpellBox, mMinimapBox, mEffectBox })
            {
                widget->setAlpha(0);
                widget->setNeedMouseFocus(false);
            }
            mWeaponSpellBox->setAlpha(0);
            mCellNameBox->setAlpha(0);
        }
        if (mReticleView)
        {
            mCrosshair->setVisible(false);
            mSneakBox->setVisible(false);
        }
        if (mBreathView)
            mDrowningBar->setVisible(false);
    }

    void HUD::setWorldPrompt(bool active)
    {
        if (mWorldPrompt == active)
            return;
        mWorldPrompt = active;
        if (mStatusView)
            mStatusView->setVisible(!active);
        if (mTargetView)
            mTargetView->setVisible(!active && mTarget.mVisible);
        if (active && mReticleView)
            mReticleView->setVisible(false);
    }

    bool HUD::setTarget(const MWWorld::Ptr& target)
    {
        if (!mTargetView)
            return false;
        if (target.isEmpty())
        {
            mTarget = {};
            mTargetView->setVisible(false);
            return true;
        }

        auto& world = *MWBase::Environment::get().getWorld();
        const auto* rules = presentationRules(world);
        if (!rules || !rules->mTarget)
            return false;

        const auto next = rules->mTarget(world, *mTargetView, target);
        if (next.mShowHealth && (!mTarget.mShowHealth || mEnemyActor != target.getCellRef().getRefNum()))
            setEnemy(target);
        mTarget = next;
        mTargetView->setVisible(!mWorldPrompt && mTarget.mVisible);
        if (mTarget.mVisible)
        {
            const auto size = MyGUI::RenderManager::getInstance().getViewSize();
            mTargetView->render(size.width, size.height);
        }
        return true;
    }

    float HUD::getSubtitleBottom() const
    {
        // The subtitle program takes the top edge of the active HUD labels
        // in menu units. The measured bounds already include wrapped lines
        // and the adjustment for the shadow font.
        const auto height = MyGUI::RenderManager::getInstance().getViewSize().height;
        float bottom = height / (mStatusView ? mStatusView->scale() : 1.f);
        auto reserve = [&](const MenuView& view, std::string_view name) {
            const auto box = view.bounds(name);
            if (box.width > 0 && box.height > 0)
                bottom = std::min(bottom, box.top / view.scale());
        };
        if (mStatusView && mCellNameTimer > 0 && mMapVisible)
            reserve(*mStatusView, "hudmain_region");
        if (mTargetView && mTarget.mVisible)
        {
            reserve(*mTargetView, "hudinfo_name");
            if (mTargetView->number("hudinfomenu", "user2") == 2)
                reserve(*mTargetView, "hudinfo_action_icon");
        }
        return bottom;
    }

    void HUD::updateEffectViews()
    {
        auto& world = *MWBase::Environment::get().getWorld();
        const auto* rules = presentationRules(world);
        if (!rules)
            return;
        auto& view = *mStatusView;
        std::size_t index = 0;
        if (mEffectBox->getVisible())
        {
            for (const auto& active : rules->mActive(world))
            {
                // Permanent racial and birthsign abilities belong on the
                // Active Effects page. Keep the HUD for expiring effects.
                if (!active.mRemaining)
                    continue;
                const auto tile = "effect" + std::to_string(index);
                if (index == mEffectViewIds.size())
                {
                    if (!view.instantiate("icon_template", "magic_icons", tile))
                        break;
                    view.set(tile, "user0", index);
                    view.set(tile, "zoom", -1);
                    mEffectViewIds.emplace_back();
                }
                const auto& iconId = active.mIconId.empty() ? active.mId : active.mIconId;
                if (mEffectViewIds[index] != iconId)
                {
                    const auto display = rules->mDisplay(world, iconId);
                    std::string path;
                    if (!display.mIcon.empty())
                        path = Misc::ResourceHelpers::correctIconPath(VFS::Path::Normalized(display.mIcon),
                            *MWBase::Environment::get().getResourceSystem()->getVFS()).value();
                    view.set(tile, "filename", std::move(path));
                    mEffectViewIds[index] = iconId;
                }
                view.set(tile, "visible", 2);
                view.set(tile, "user1", std::ceil(*active.mRemaining));
                view.set(tile + "/icon_timer", "user2",
                    active.mDuration > 0 ? *active.mRemaining / active.mDuration : 1.f);
                view.set(tile, "alpha", std::clamp(*active.mRemaining * 255.f, 0.f, 255.f));
                ++index;
            }
        }
        for (; index < mEffectViewIds.size(); ++index)
            view.set("effect" + std::to_string(index), "visible", 1);
    }

    void HUD::updateViews(float dt)
    {
        const auto& size = MyGUI::RenderManager::getInstance().getViewSize();
        if (mBreathView)
        {
            mBreathView->setVisible(mShowBreath);
            if (mShowBreath)
            {
                mBreathView->set("breathmenu", "visible", 2);
                mBreathView->set("breath_progress_ribbon", "user1", mDrowning->getProgressPosition() / 2.f);
                mBreathView->render(size.width, size.height);
            }
        }
        // The breath meter remains over the world during an underwater
        // message. The status strip, target and reticle stay hidden.
        if (mWorldPrompt)
            return;
        if (mReticleView)
        {
            const auto& env = MWBase::Environment::get();
            const bool inGame = env.getWindowManager()->getMode() == GM_None
                && env.getStateManager()->getState() == MWBase::StateManager::State_Running;
            const bool enemy = inGame && mEnemyActor.isSet() && mEnemyHealthTimer > 0;
            // mShowSneak means undetected. The reticle also needs the
            // player's stance so it can show the eye while spotted.
            const bool sneaking = inGame && env.getMechanicsManager()->isSneaking(env.getWorld()->getPlayerPtr());
            mReticleView->setVisible(mShowReticle || sneaking || enemy);
            if (mShowReticle || sneaking || enemy)
            {
                if (enemy)
                    updateEnemyHealthBar();
                else
                    mReticleView->set("hudreticle_enemy_health", "user8", 0);
                mReticleView->set("hudreticle", "visible", 2);
                mReticleView->set("hudreticle_reticle", "visible", mShowReticle ? 2 : 1);
                mReticleView->set("hudreticle_reticle", "user1", mOwned ? 2 : 1);
                mReticleView->set("hudreticle_reticle", "user5", mTarget.mIcon);
                if (mTarget.mIcon)
                    mReticleView->set("hudreticle_reticle", "user2", 255);
                else
                    mReticleView->reset("hudreticle_reticle", "user2");
                float alpha = 0;
                if (sneaking)
                {
                    constexpr float dim = 96.f;
                    const float target = mShowSneak ? dim : 255.f;
                    const float previous = std::max(dim, mReticleView->number("hudreticle_sneak", "user8"));
                    const float fade = mReticleView->number("hudreticle_sneak", "user9");
                    const float step = fade > 0 ? 255.f * std::max(0.f, dt) / fade : 255.f;
                    alpha = std::clamp(target, previous - step, previous + step);
                }
                mReticleView->set("hudreticle_sneak", "user8", alpha);
                mReticleView->render(size.width, size.height);
            }
        }
        if (!mStatusView)
            return;

        auto& view = *mStatusView;
        const auto windows = MWBase::Environment::get().getWindowManager();
        const auto mode = windows->getMode();
        const bool browsing = mode == GM_Inventory || mode == GM_Journal
            || ((mode == GM_MainMenu || mode == GM_Book || mode == GM_Scroll)
                && (windows->containsMode(GM_Inventory) || windows->containsMode(GM_Journal)));
        // The menu extends behind the HUD strip. Pass clicks outside the
        // strip through to its rows, and retain normal world drag/drop.
        mMainWidget->setInheritsPick(browsing);
        view.set("hudmainmenu", "user3", browsing ? 0 : 1);
        view.set("hudmain_frame", "visible", browsing ? 2 : 1);
        const auto bar = [&](std::string_view name, const MyGUI::ProgressBar& progress) {
            const float maximum = progress.getProgressRange();
            view.set(name, "user0", maximum > 0 ? progress.getProgressPosition() / maximum : 0);
        };
        bar("hudmain_health_full", *mHealth);
        bar("hudmain_magic_full", *mMagicka);
        bar("hudmain_fatigue_full", *mStamina);
        view.set("hudmain_statusbars", "visible", mHealth->getVisible() ? 2 : 1);
        view.set("hudmain_compass_layout", "visible", mMapVisible ? 2 : 1);
        view.set("hudmainmenu", "user7", !browsing && mCellNameTimer > 0 && mMapVisible ? 255 : 0);
        view.set("hudmainmenu", "user8", mCellName);
        const auto icon = [&](std::string_view name, const ItemWidget& item, bool visible) {
            view.set(name, "visible", visible ? 2 : 1);
            const auto path = item.getIconPath();
            if (path.empty() || path == "icons/k/stealth_handtohand.dds")
                view.reset(name, "filename");
            else
                view.set(name, "filename", std::string(path));
        };
        icon("hudmain_weapon_icon", *mWeapImage, mWeaponVisible);
        icon("hudmain_magic_icon", *mSpellImage, mSpellVisible);
        view.set("hudmain_weapon_icon", "user2",
            mWeapBox->getUserString("ToolTipType") == "ItemPtr" ? mWeapStatus->getProgressPosition() : 100);
        auto& world = *MWBase::Environment::get().getWorld();
        const auto player = world.getPlayerPtr();
        if (!player.isEmpty() && player.isInCell())
        {
            updateEffectViews();
            const auto forward = world.getCamera()->getOrient() * osg::Vec3f(0, 1, 0);
            const auto degrees = [](float x, float y) {
                return std::fmod(osg::RadiansToDegrees(std::atan2(x, y)) + 360.f, 360.f);
            };
            view.set("hudmain_compass_window", "_bearing", degrees(forward.x(), forward.y()));
            const auto* waypoint = mCustomMarkers.waypointIn(player.getCell()->getCell()->getWorldSpace());
            view.set("player_marker", "visible", waypoint ? 2 : 1);
            if (waypoint)
            {
                const auto pos = player.getRefData().getPosition().asVec3();
                view.set("player_marker", "_bearing", degrees(waypoint->mWorldX - pos.x(), waypoint->mWorldY - pos.y()));
            }
            if (const auto* rules = presentationRules(world); rules && rules->mStatus)
                rules->mStatus(world, view);
        }
        view.render(size.width, size.height);
    }

    HUD::~HUD()
    {
        mMainWidget->eventMouseLostFocus.clear();
        mMainWidget->eventMouseMove.clear();
        mMainWidget->eventMouseButtonClick.clear();
    }

    void HUD::setValue(std::string_view id, const MWMechanics::DynamicStat<float>& value)
    {
        int current = static_cast<int>(value.getCurrent());
        int modified = static_cast<int>(value.getModified());
        // Fatigue can be negative
        if (id != "FBar")
            current = std::max(0, current);

        MyGUI::Widget* w;
        std::string valStr = MyGUI::utility::toString(current) + " / " + MyGUI::utility::toString(modified);
        if (id == "HBar")
        {
            mHealth->setProgressRange(std::max(0, modified));
            mHealth->setProgressPosition(std::max(0, current));
            getWidget(w, "HealthFrame");
            w->setUserString("Caption_HealthDescription", "#{sHealthDesc}\n" + valStr);
        }
        else if (id == "MBar")
        {
            mMagicka->setProgressRange(std::max(0, modified));
            mMagicka->setProgressPosition(std::max(0, current));
            getWidget(w, "MagickaFrame");
            w->setUserString("Caption_HealthDescription", "#{sMagDesc}\n" + valStr);
        }
        else if (id == "FBar")
        {
            mStamina->setProgressRange(std::max(0, modified));
            mStamina->setProgressPosition(std::max(0, current));
            getWidget(w, "FatigueFrame");
            w->setUserString("Caption_HealthDescription", "#{sFatDesc}\n" + valStr);
        }
    }

    void HUD::setDrowningTimeLeft(float time, float maxTime)
    {
        size_t progress = static_cast<size_t>(time / maxTime * 200);
        mDrowning->setProgressPosition(progress);

        bool isDrowning = (progress == 0);
        if (isDrowning && !mIsDrowning) // Just started drowning
            mDrowningFlashTheta = 0.0f; // Start out on bright red every time.

        mDrowningFlash->setVisible(isDrowning);
        mIsDrowning = isDrowning;
    }

    void HUD::setDrowningBarVisible(bool visible)
    {
        mShowBreath = visible;
        mDrowningBar->setVisible(visible && !mBreathView);
    }

    void HUD::dropDraggedItem(float mouseX, float mouseY)
    {
        if (!mDragAndDrop->mIsOnDragAndDrop)
            return;

        if (mDragAndDrop->mItem.mFlags & ItemStack::Flag_Quest)
        {
            MWBase::Environment::get().getWindowManager()->messageBox("#{Interface:QuestItemRemovalDenied}");
            return;
        }

        MWBase::Environment::get().getWorld()->breakInvisibility(MWMechanics::getPlayer());

        WorldItemModel drop(mouseX, mouseY);
        mDragAndDrop->drop(&drop, nullptr);
    }

    void HUD::onWorldClicked(MyGUI::Widget* /*sender*/)
    {
        if (!MWBase::Environment::get().getWindowManager()->isGuiMode())
            return;

        MWBase::WindowManager* winMgr = MWBase::Environment::get().getWindowManager();
        if (mDragAndDrop->mIsOnDragAndDrop)
        {
            if (mDragAndDrop->mItem.mFlags & ItemStack::Flag_Quest)
            {
                winMgr->messageBox("#{Interface:QuestItemRemovalDenied}");
                return;
            }
            const MyGUI::IntSize viewSize = MyGUI::RenderManager::getInstance().getViewSize();
            const MyGUI::IntPoint cursorPosition = MyGUI::InputManager::getInstance().getMousePosition();
            const float cursorX = cursorPosition.left / static_cast<float>(viewSize.width);
            const float cursorY = cursorPosition.top / static_cast<float>(viewSize.height);

            // drop item into the gameworld
            WorldItemModel worldItemModel(cursorX, cursorY);
            mDragAndDrop->drop(&worldItemModel, nullptr);

            winMgr->changePointer("arrow");
        }
        else
        {
            GuiMode mode = winMgr->getMode();

            if (!winMgr->isConsoleMode() && (mode != GM_Container) && (mode != GM_Inventory))
                return;

            MWWorld::Ptr object = MWBase::Environment::get().getWorld()->getFocusObject();

            if (winMgr->isConsoleMode())
                winMgr->setConsoleSelectedObject(object);
            else // if ((mode == GM_Container) || (mode == GM_Inventory))
            {
                // pick up object
                if (!object.isEmpty())
                    winMgr->getInventoryWindow()->pickUpObject(object);
            }
        }
    }

    void HUD::onWorldMouseOver(MyGUI::Widget* /*sender*/, int x, int y)
    {
        if (mDragAndDrop->mIsOnDragAndDrop)
        {
            mWorldMouseOver = false;

            MyGUI::IntSize viewSize = MyGUI::RenderManager::getInstance().getViewSize();
            MyGUI::IntPoint cursorPosition = MyGUI::InputManager::getInstance().getMousePosition();
            float mouseX = cursorPosition.left / float(viewSize.width);
            float mouseY = cursorPosition.top / float(viewSize.height);

            MWBase::World* world = MWBase::Environment::get().getWorld();

            // if we can't drop the object at the wanted position, show the "drop on ground" cursor.
            bool canDrop = world->canPlaceObject(mouseX, mouseY);

            if (!canDrop)
                MWBase::Environment::get().getWindowManager()->changePointer("drop_ground");
            else
                MWBase::Environment::get().getWindowManager()->changePointer("arrow");
        }
        else
        {
            MWBase::Environment::get().getWindowManager()->changePointer("arrow");
            mWorldMouseOver = true;
        }
    }

    void HUD::onWorldMouseLostFocus(MyGUI::Widget* /*sender*/, MyGUI::Widget* newWidget)
    {
        MWBase::Environment::get().getWindowManager()->changePointer("arrow");
        mWorldMouseOver = false;
    }

    void HUD::onHMSClicked(MyGUI::Widget* /*sender*/)
    {
        MWBase::Environment::get().getWindowManager()->toggleVisible(GW_Stats);
    }

    void HUD::onMapClicked(MyGUI::Widget* /*sender*/)
    {
        MWBase::Environment::get().getWindowManager()->toggleVisible(GW_Map);
    }

    void HUD::onWeaponClicked(MyGUI::Widget* /*sender*/)
    {
        const MWWorld::Ptr& player = MWMechanics::getPlayer();
        if (player.getClass().getNpcStats(player).isWerewolf())
        {
            MWBase::Environment::get().getWindowManager()->messageBox("#{sWerewolfRefusal}");
            return;
        }

        MWBase::Environment::get().getWindowManager()->toggleVisible(GW_Inventory);
    }

    void HUD::onMagicClicked(MyGUI::Widget* /*sender*/)
    {
        const MWWorld::Ptr& player = MWMechanics::getPlayer();
        if (player.getClass().getNpcStats(player).isWerewolf())
        {
            MWBase::Environment::get().getWindowManager()->messageBox("#{sWerewolfRefusal}");
            return;
        }

        MWBase::Environment::get().getWindowManager()->toggleVisible(GW_Magic);
    }

    void HUD::setCellName(const std::string& cellName)
    {
        if (mCellName != cellName)
        {
            mCellNameTimer = 5.0f;
            mCellName = cellName;

            mCellNameBox->setCaptionWithReplacing("#{sCell=" + mCellName + "}");
            mCellNameBox->setVisible(mMapVisible);
        }
    }

    void HUD::addEvent(HudEventKind kind, std::string text)
    {
        // Keep the newest at the top, recycling the oldest row during bursts.
        std::rotate(mEventRows.rbegin(), mEventRows.rbegin() + 1, mEventRows.rend());
        auto& row = mEventRows.front();
        if (!row.mText)
        {
            row.mText = mMainWidget->createWidget<MyGUI::TextBox>("SandText", {}, MyGUI::Align::Default);
            row.mText->setNeedMouseFocus(false);
            row.mText->setTextAlign(MyGUI::Align::Left | MyGUI::Align::VCenter);
            row.mText->setTextShadowColour(MyGUI::Colour::Black);
            row.mText->setTextShadow(true);
        }
        for (char& c : text)
            if (c == '\n' || c == '\r' || c == '\t')
                c = ' ';
        row.mText->setCaption(MyGUI::TextIterator::toTagsString(text));
        switch (kind)
        {
            case HudEventKind::Gain: row.mText->setTextColour({ 0.75f, 0.95f, 0.72f }); break;
            case HudEventKind::Loss: row.mText->setTextColour({ 1.f, 0.77f, 0.68f }); break;
            case HudEventKind::Quest: row.mText->setTextColour({ 1.f, 0.88f, 0.59f }); break;
            case HudEventKind::Discovery: row.mText->setTextColour({ 0.75f, 0.88f, 1.f }); break;
        }
        row.mTimeLeft = 6.f;
        updateEvents(0.f);
    }

    void HUD::updateEvents(float dt)
    {
        if (mEventRows.front().mTimeLeft <= 0.f)
            return;
        const bool visible = mMainWidget->getInheritedVisible() && !MWBase::Environment::get().getWindowManager()->isGuiMode();
        int top = mMainWidget->getHeight() / 3;
        for (auto& row : mEventRows)
        {
            if (!row.mText)
                continue;
            if (visible)
                row.mTimeLeft = std::max(0.f, row.mTimeLeft - dt);
            row.mText->setVisible(visible && row.mTimeLeft > 0.f);
            if (visible && row.mTimeLeft > 0.f)
            {
                const int height = row.mText->getFontHeight() + 6;
                row.mText->setCoord(12, top, std::min(480, mMainWidget->getWidth() * 2 / 5), height);
                row.mText->setAlpha(std::min(1.f, row.mTimeLeft));
                top += height;
            }
        }
    }

    void HUD::onFrame(float dt)
    {
        updateViews(dt);
        updateEvents(dt);
        LocalMapBase::onFrame(dt);

        bool bearingVisible = false;
        bool distanceVisible = false;
        if (mQuestBearingMarker)
        {
            auto& world = *MWBase::Environment::get().getWorld();
            const auto player = world.getPlayerPtr();
            if (!player.isEmpty() && player.isInCell()
                && mQuestBearingMarker->mSpace == player.getCell()->getCell()->getWorldSpace())
            {
                const auto& position = player.getRefData().getPosition();
                const auto offset = mQuestBearingMarker->mPosition - position.asVec3();
                const osg::Vec2f horizontal{ offset.x(), offset.y() };
                const auto forward = world.getCamera()->getOrient() * osg::Vec3f(0.f, 1.f, 0.f);
                auto bearing = questBearing(horizontal, { forward.x(), forward.y() });
                if (!bearing && forward.x() * forward.x() + forward.y() * forward.y() <= 1e-6f)
                    bearing = questBearing(horizontal, { std::sin(position.rot[2]), std::cos(position.rot[2]) });

                distanceVisible = true;
                mQuestDistance->setCaption(questDistance(horizontal));
                if (bearing)
                {
                    mQuestBearing->getSubWidgetMain()->castType<MyGUI::RotatingSkin>()->setAngle(*bearing);
                    bearingVisible = true;
                }
            }
        }
        mQuestBearing->setVisible(bearingVisible);
        mQuestDistance->setVisible(distanceVisible);

        mCellNameTimer -= dt;
        mWeaponSpellTimer -= dt;
        if (mCellNameTimer < 0)
            mCellNameBox->setVisible(false);
        if (mWeaponSpellTimer < 0)
            mWeaponSpellBox->setVisible(false);

        // The timer starts on loss of focus. Hits at range still start it
        // directly, even when the victim is outside activation distance.
        if (!mTarget.mShowHealth)
            mEnemyHealthTimer -= dt;
        if (mEnemyHealth->getVisible() && mEnemyHealthTimer < 0)
        {
            mEnemyHealth->setVisible(false);
            mWeaponSpellBox->setPosition(mWeaponSpellBox->getPosition() + MyGUI::IntPoint(0, 20));
        }

        if (!mStatusView)
            mSpellIcons->updateWidgets(mEffectBox, true);

        if (mEnemyActor.isSet() && mEnemyHealth->getVisible())
        {
            updateEnemyHealthBar();
        }

        if (mDrowningBar->getVisible())
            mDrowningBar->setPosition(
                mMainWidget->getWidth() / 2 - mDrowningFrame->getWidth() / 2, mMainWidget->getTop());

        if (mIsDrowning)
        {
            mDrowningFlashTheta += dt * osg::PIf * 2;

            float intensity = (cos(mDrowningFlashTheta) + 2.0f) / 3.0f;

            mDrowningFlash->setAlpha(intensity);
        }
    }

    void HUD::setQuestObjective(const std::optional<MWWorld::QuestObjective>& objective)
    {
        mQuestBearingMarker.reset();
        if (mStatusView)
        {
            mQuestObjective->setVisible(false);
            mStatusView->setQuestObjective(objective ? &*objective : nullptr);
            return;
        }
        mQuestObjective->setVisible(objective.has_value() && !MWBase::Environment::get().getWindowManager()->isGuiMode());
        if (objective)
        {
            std::string caption = objective->mTitle;
            if (!objective->mDestinations.empty())
            {
                const auto player = MWBase::Environment::get().getWorld()->getPlayerPtr();
                const auto& destinations = objective->mDestinations;
                auto nearest = destinations.begin();
                if (destinations.size() > 1 && !player.isEmpty() && player.isInCell())
                {
                    const auto position = player.getRefData().getPosition().asVec3();
                    // Finish a lead in this room before suggesting an exit. Outside,
                    // guide the player to the closest available approach.
                    const auto rank = [&](const MWWorld::QuestDestination& lead) {
                        return std::pair{ !lead.mInCurrentInterior, lead.mNearby
                            ? (lead.mNearby->mPosition - position).length2() : std::numeric_limits<float>::infinity() };
                    };
                    nearest = std::min_element(destinations.begin(), destinations.end(),
                        [&](const auto& left, const auto& right) { return rank(left) < rank(right); });
                }
                const auto& destination = *nearest;
                mQuestBearingMarker = destination.mNearby;
                if (!destination.mLabel.empty())
                    caption = destination.mLabel;
            }
            const int viewWidth = mMainWidget->getWidth();
            if (mQuestObjectiveText->getCaption() != caption || mQuestViewWidth != viewWidth)
            {
                mQuestViewWidth = viewWidth;
                mQuestObjectiveText->setEditWordWrap(false);
                mQuestObjectiveText->setCaption(caption);
                const int left = mQuestObjectiveText->getLeft();
                const int right = mQuestDistance->getWidth() + 12;
                const int width = std::min(viewWidth, left + mQuestObjectiveText->getTextSize().width + 4 + right);
                const int textWidth = std::max(1, width - left - right);
                mQuestObjectiveText->setSize(textWidth, mQuestObjectiveText->getHeight());
                mQuestObjectiveText->setEditWordWrap(true);
                const int height = std::max(32, mQuestObjectiveText->getTextSize().height + 6);
                mQuestObjective->setCoord((viewWidth - width) / 2, mQuestObjective->getTop(), width, height);
                mQuestObjectiveText->setSize(textWidth, height - 6);
                mQuestDistance->setPosition(width - right + 3, 3);
            }
        }
        setLocalQuestMarkers(objective ? &*objective : nullptr);
    }

    int HUD::getQuestObjectiveBottom() const
    {
        return mQuestObjective->getInheritedVisible() ? mQuestObjective->getAbsoluteCoord().bottom() : 0;
    }

    void HUD::setSelectedSpell(const ESM::RefId& spellId, int successChancePercent)
    {
        auto& world = *MWBase::Environment::get().getWorld();
        if (const auto* rules = presentationRules(world))
        {
            const auto presentation = rules->mDisplay(world, spellId);
            if (presentation.mName != mSpellName && mSpellVisible)
            {
                mWeaponSpellTimer = 5.f;
                mSpellName = presentation.mName;
                mWeaponSpellBox->setCaption(mSpellName);
                mWeaponSpellBox->setVisible(true);
            }
            mSpellStatus->setProgressRange(100);
            mSpellStatus->setProgressPosition(successChancePercent);
            ToolTipInfo info;
            info.caption = presentation.mName;
            info.text = presentation.mDescription;
            mSpellBox->setUserString("ToolTipType", "ToolTipInfo");
            mSpellBox->setUserData(info);
            mSpellImage->setSpellIcon(presentation.mIcon.empty() ? VFS::Path::Normalized{}
                : Misc::ResourceHelpers::correctIconPath(VFS::Path::Normalized(presentation.mIcon),
                    *MWBase::Environment::get().getResourceSystem()->getVFS()));
            return;
        }
        const ESM::Spell* spell = MWBase::Environment::get().getESMStore()->get<ESM::Spell>().find(spellId);

        const std::string& spellName = spell->mName;
        if (spellName != mSpellName && mSpellVisible)
        {
            mWeaponSpellTimer = 5.0f;
            mSpellName = spellName;
            mWeaponSpellBox->setCaption(mSpellName);
            mWeaponSpellBox->setVisible(true);
        }

        mSpellStatus->setProgressRange(100);
        mSpellStatus->setProgressPosition(successChancePercent);

        mSpellBox->setUserString("ToolTipType", "Spell");
        mSpellBox->setUserString("Spell", spellId.serialize());
        mSpellBox->setUserData(MyGUI::Any::Null);

        if (!spell->mEffects.mList.empty())
        {
            // use the icon of the first effect
            const ESM::MagicEffect* effect = MWBase::Environment::get().getESMStore()->get<ESM::MagicEffect>().find(
                spell->mEffects.mList.front().mData.mEffectID);
            const VFS::Path::Normalized iconPath = Misc::ResourceHelpers::correctBigIconPath(
                effect->mIcon.getNormalized(), *MWBase::Environment::get().getResourceSystem()->getVFS());
            mSpellImage->setSpellIcon(iconPath);
        }
        else
            mSpellImage->setSpellIcon({});
    }

    void HUD::setSelectedEnchantItem(const MWWorld::Ptr& item, int chargePercent)
    {
        std::string_view itemName = item.getClass().getName(item);
        if (itemName != mSpellName && mSpellVisible)
        {
            mWeaponSpellTimer = 5.0f;
            mSpellName = itemName;
            mWeaponSpellBox->setCaption(mSpellName);
            mWeaponSpellBox->setVisible(true);
        }

        mSpellStatus->setProgressRange(100);
        mSpellStatus->setProgressPosition(chargePercent);

        mSpellBox->setUserString("ToolTipType", "ItemPtr");
        mSpellBox->setUserData(MWWorld::Ptr(item));

        // A scroll keeps its inventory artwork in the list and its
        // tooltip still describes the item. The HUD shows its effect.
        auto& world = *MWBase::Environment::get().getWorld();
        if (const auto* rules = presentationRules(world))
        {
            const auto display = rules->mDisplay(world, item.getCellRef().getRefId());
            if (!display.mIcon.empty())
            {
                mSpellImage->setSpellIcon(Misc::ResourceHelpers::correctIconPath(VFS::Path::Normalized(display.mIcon),
                    *MWBase::Environment::get().getResourceSystem()->getVFS()));
                return;
            }
        }
        mSpellImage->setItem(item);
    }

    void HUD::setSelectedWeapon(const MWWorld::Ptr& item, int durabilityPercent)
    {
        std::string_view itemName = item.getClass().getName(item);
        if (itemName != mWeaponName && mWeaponVisible)
        {
            mWeaponSpellTimer = 5.0f;
            mWeaponName = itemName;
            mWeaponSpellBox->setCaption(mWeaponName);
            mWeaponSpellBox->setVisible(true);
        }

        mWeapBox->clearUserStrings();
        mWeapBox->setUserString("ToolTipType", "ItemPtr");
        mWeapBox->setUserData(MWWorld::Ptr(item));

        mWeapStatus->setProgressRange(100);
        mWeapStatus->setProgressPosition(durabilityPercent);

        mWeapImage->setItem(item);
    }

    void HUD::unsetSelectedSpell()
    {
        std::string_view spellName = "#{Interface:None}";
        if (spellName != mSpellName && mSpellVisible)
        {
            mWeaponSpellTimer = 5.0f;
            mSpellName = spellName;
            mWeaponSpellBox->setCaptionWithReplacing(mSpellName);
            mWeaponSpellBox->setVisible(true);
        }

        mSpellStatus->setProgressRange(100);
        mSpellStatus->setProgressPosition(0);
        mSpellImage->setItem(MWWorld::Ptr());
        mSpellBox->clearUserStrings();
        mSpellBox->setUserData(MyGUI::Any::Null);
    }

    void HUD::unsetSelectedWeapon()
    {
        std::string itemName = "#{sSkillHandtohand}";
        if (itemName != mWeaponName && mWeaponVisible)
        {
            mWeaponSpellTimer = 5.0f;
            mWeaponName = itemName;
            mWeaponSpellBox->setCaptionWithReplacing(mWeaponName);
            mWeaponSpellBox->setVisible(true);
        }

        mWeapStatus->setProgressRange(100);
        mWeapStatus->setProgressPosition(0);

        MWBase::World* world = MWBase::Environment::get().getWorld();
        MWWorld::Ptr player = world->getPlayerPtr();

        mWeapImage->setItem(MWWorld::Ptr());

        constexpr VFS::Path::NormalizedView werewolfHand("icons/k/tx_werewolf_hand.dds");
        constexpr VFS::Path::NormalizedView stealthHandToHand("icons/k/stealth_handtohand.dds");

        const VFS::Path::NormalizedView icon
            = (player.getClass().getNpcStats(player).isWerewolf()) ? werewolfHand : stealthHandToHand;

        mWeapImage->setIcon(icon);

        mWeapBox->clearUserStrings();
        mWeapBox->setUserString("ToolTipType", "Layout");
        mWeapBox->setUserString("ToolTipLayout", "HandToHandToolTip");
        mWeapBox->setUserString("Caption_HandToHandText", itemName);
        mWeapBox->setUserString("ImageTexture_HandToHandImage", icon.value());
        mWeapBox->setUserData(MyGUI::Any::Null);
    }

    void HUD::setCrosshairVisible(bool visible)
    {
        mShowReticle = visible;
        mCrosshair->setVisible(visible && !mReticleView);
    }

    void HUD::setCrosshairOwned(bool owned)
    {
        mOwned = owned;
        if (owned)
        {
            mCrosshair->changeWidgetSkin("HUD_Crosshair_Owned");
        }
        else
        {
            mCrosshair->changeWidgetSkin("HUD_Crosshair");
        }
    }

    void HUD::setMouseEmulationCursorVisible(bool visible)
    {
        mMouseEmulationCursor->setVisible(visible);
    }

    void HUD::setMouseEmulationCursorPosition(int left, int top)
    {
        mMouseEmulationCursor->setPosition(
            left - mMouseEmulationCursor->getWidth() / 2, top - mMouseEmulationCursor->getHeight() / 2);
    }

    void HUD::setHmsVisible(bool visible)
    {
        mHealth->setVisible(visible);
        mMagicka->setVisible(visible);
        mStamina->setVisible(visible);
        updatePositions();
    }

    void HUD::setWeapVisible(bool visible)
    {
        mWeapBox->setVisible(visible);
        updatePositions();
    }

    void HUD::setSpellVisible(bool visible)
    {
        mSpellBox->setVisible(visible);
        updatePositions();
    }

    void HUD::setSneakVisible(bool visible)
    {
        mShowSneak = visible;
        mSneakBox->setVisible(visible && !mReticleView);
        updatePositions();
    }

    void HUD::setEffectVisible(bool visible)
    {
        mEffectBox->setVisible(visible);
        updatePositions();
    }

    void HUD::setMinimapVisible(bool visible)
    {
        mMinimapBox->setVisible(visible);
        updatePositions();
    }

    void HUD::updatePositions()
    {
        int weapDx = 0, spellDx = 0, sneakDx = 0;
        if (!mHealth->getVisible())
            sneakDx = spellDx = weapDx = mWeapBoxBaseLeft - mHealthManaStaminaBaseLeft;

        if (!mWeapBox->getVisible())
        {
            spellDx += mSpellBoxBaseLeft - mWeapBoxBaseLeft;
            sneakDx = spellDx;
        }

        if (!mSpellBox->getVisible())
            sneakDx += mSneakBoxBaseLeft - mSpellBoxBaseLeft;

        mWeaponVisible = mWeapBox->getVisible();
        mSpellVisible = mSpellBox->getVisible();
        if (!mWeaponVisible && !mSpellVisible)
            mWeaponSpellBox->setVisible(false);

        mWeapBox->setPosition(mWeapBoxBaseLeft - weapDx, mWeapBox->getTop());
        mSpellBox->setPosition(mSpellBoxBaseLeft - spellDx, mSpellBox->getTop());
        mSneakBox->setPosition(mSneakBoxBaseLeft - sneakDx, mSneakBox->getTop());

        const MyGUI::IntSize& viewSize = MyGUI::RenderManager::getInstance().getViewSize();

        // effect box can have variable width -> variable left coordinate
        int effectsDx = 0;
        if (!mMinimapBox->getVisible())
            effectsDx = mEffectBoxBaseRight - mMinimapBoxBaseRight;

        mMapVisible = mMinimapBox->getVisible();
        if (!mMapVisible)
            mCellNameBox->setVisible(false);

        mEffectBox->setPosition(
            (viewSize.width - mEffectBoxBaseRight) - mEffectBox->getWidth() + effectsDx, mEffectBox->getTop());
    }

    void HUD::updateEnemyHealthBar()
    {
        MWWorld::Ptr enemy = MWBase::Environment::get().getWorldModel()->getPtr(mEnemyActor);
        if (mReticleView)
        {
            constexpr std::string_view tile = "hudreticle_enemy_health";
            const float ratio = enemy.isEmpty() ? 0.f
                : enemy.getClass().getCreatureStats(enemy).getHealth().getRatio();
            const float fade = mReticleView->number(tile, "user9");
            const float alpha = fade > 0 ? std::clamp(mEnemyHealthTimer / fade, 0.f, 1.f) : 1.f;
            mReticleView->set(tile, "user2", ratio);
            mReticleView->set(tile, "user8", ratio > 0 ? 255.f * alpha : 0.f);
            return;
        }
        if (enemy.isEmpty())
            return;
        MWMechanics::CreatureStats& stats = enemy.getClass().getCreatureStats(enemy);
        mEnemyHealth->setProgressRange(100);
        // Health is usually cast to int before displaying. Actors die whenever they are < 1 health.
        // Therefore any value < 1 should show as an empty health bar. We do the same in statswindow :)
        mEnemyHealth->setProgressPosition(static_cast<size_t>(stats.getHealth().getRatio() * 100));

        if (const auto* rules = presentationRules(*MWBase::Environment::get().getWorld()); rules && !rules->mFade)
        {
            mEnemyHealth->setAlpha(1.f);
            return;
        }
        static const float fNPCHealthBarFade = MWBase::Environment::get()
                                                   .getESMStore()
                                                   ->get<ESM::GameSetting>()
                                                   .find("fNPCHealthBarFade")
                                                   ->mValue.getFloat();
        if (fNPCHealthBarFade > 0.f)
            mEnemyHealth->setAlpha(std::clamp(mEnemyHealthTimer / fNPCHealthBarFade, 0.f, 1.f));
    }

    void HUD::setEnemy(const MWWorld::Ptr& enemy)
    {
        mEnemyActor = enemy.getCellRef().getRefNum();
        const auto& environment = MWBase::Environment::get();
        if (const auto* rules = presentationRules(*environment.getWorld()))
            mEnemyHealthTimer = rules->mHealthBarTime(*environment.getWorld());
        else
            mEnemyHealthTimer = environment.getESMStore()->get<ESM::GameSetting>()
                                   .find("fNPCHealthBarTime")->mValue.getFloat();
        if (mReticleView)
            return;
        if (!mEnemyHealth->getVisible())
            mWeaponSpellBox->setPosition(mWeaponSpellBox->getPosition() - MyGUI::IntPoint(0, 20));
        mEnemyHealth->setVisible(true);
        updateEnemyHealthBar();
    }

    void HUD::clear()
    {
        std::fill(mEffectViewIds.begin(), mEffectViewIds.end(), ESM::RefId{});
        for (auto& row : mEventRows)
        {
            row.mTimeLeft = 0.f;
            if (row.mText)
                row.mText->setVisible(false);
        }
        setQuestObjective(std::nullopt);
        mTarget = {};
        mEnemyActor = {};
        mEnemyHealthTimer = -1;

        mWeaponSpellTimer = 0.f;
        mWeaponName.clear();
        mSpellName.clear();
        mWeaponSpellBox->setVisible(false);

        mWeapStatus->setProgressRange(100);
        mWeapStatus->setProgressPosition(0);
        mSpellStatus->setProgressRange(100);
        mSpellStatus->setProgressPosition(0);

        mWeapImage->setItem(MWWorld::Ptr());
        mSpellImage->setItem(MWWorld::Ptr());

        mWeapBox->clearUserStrings();
        mWeapBox->setUserData(MyGUI::Any::Null);
        mSpellBox->clearUserStrings();
        mSpellBox->setUserData(MyGUI::Any::Null);

        mActiveCell = nullptr;
    }

    void HUD::customMarkerCreated(MyGUI::Widget* marker)
    {
        marker->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onMapClicked);
    }

    void HUD::doorMarkerCreated(MyGUI::Widget* marker)
    {
        marker->eventMouseButtonClick += MyGUI::newDelegate(this, &HUD::onMapClicked);
    }

}

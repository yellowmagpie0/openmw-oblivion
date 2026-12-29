#include "oblivionlockpick.hpp"

#include "lockpickrules.hpp"
#include "locktext.hpp"
#include "menumodel.hpp"
#include "menusprite.hpp"
#include "tileview.hpp"

#include <games/oblivion/audio/menusound.hpp>
#include <games/oblivion/rules/scriptqueries.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <MyGUI_LayerManager.h>
#include <components/debug/debuglog.hpp>
#include <components/resource/resourcesystem.hpp>

#include <bit>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        using Action = MWWorld::LockpickAction;
        using Result = MWWorld::LockpickResult;
        using MWBase::Environment;
        namespace Pin = Oblivion::Lockpick;

        class LockPanel final : public Panel
        {
            struct Slot
            {
                MenuSprite mSpring;
                MenuSprite mPin;
                float mCenter = 0;
                float mLeft = 0;
            };

            const MWWorld::ESMStore& mStore;
            const MWWorld::LockpickRequest mLock;
            std::optional<Result>& mResult;
            const MenuModel mGears;
            const MenuModel mTumbler;
            const MenuModel mPick;
            std::array<Slot, Pin::MaxTumblers> mSlots;
            MenuSprite mBolt;
            MenuSprite mLoop;
            MenuSprite mGearLeft;
            MenuSprite mGearRight;
            MenuSprite mPlate;
            MenuSprite mHandle;
            MenuSprite mTip;
            MyGUI::Widget* mLayer;
            MyGUI::Widget* mHit;
            unsigned mSet;
            unsigned mLifts = 0;
            int mSelected = 0;
            int mLifting = -1;
            float mElapsed = 0;
            float mRise = 0;
            float mHold = 0;
            std::optional<Action> mFinishing;
            float mFinishTime = 0;
            float mLeft = 0;
            float mTop = 0;
            int mLastY = -1;

            bool fixed(int index) const { return index < 0 || (mSet & (1u << index)); }

            void finish()
            {
                // Closing during the animation may skip the remaining frames,
                // but the attempt has already succeeded or broken a pick.
                if (!mResult)
                    mResult = Result{ mFinishing.value_or(Action::Cancel), mSet };
            }

            float liftHeight() const
            {
                // Play the model over the current skill-dependent catch window.
                const float top = mTumbler.sample(1, "Tumbler_01", mTumbler.duration(1)).mY;
                if (mElapsed < mRise)
                    return mTumbler.sample(1, "Tumbler_01", mTumbler.duration(1) * mElapsed / mRise).mY;
                if (mElapsed < mRise + mHold)
                    return top;
                const float fall = (mElapsed - mRise - mHold) / Pin::FallSeconds;
                return std::max(0.f, top + mTumbler.sample(2, "Tumbler_01", mTumbler.duration(2) * fall).mY);
            }

            void draw()
            {
                const auto scale = mView->scale();
                // Orthographic X/-Z offsets of the textured planes in
                // BoltGearsLoop01, Tumbler02, Pick and SkeletonKeyPick.
                // Keep the DDS padding, including the pick's off-centre grip.
                const float opening = mFinishing == Action::Picked ? mFinishTime : 0;
                const auto bolt = mGears.sample(1, "Bolt", opening);
                mBolt.place(scale, mLeft + 102 + bolt.mX, mTop + 358 - bolt.mY, 1024, 256);
                mLoop.place(scale, mLeft + 720, mTop + 345, 128, 256);
                mGearLeft.place(scale, mLeft + 279, mTop + 506, 128, 128);
                mGearRight.place(scale, mLeft + 420, mTop + 506, 128, 128);
                mGearLeft.rotate(scale, mLeft + 343, mTop + 570, -mGears.sample(1, "gear_left", opening).mRotateZ);
                mGearRight.rotate(scale, mLeft + 484, mTop + 570, -mGears.sample(1, "gear_right", opening).mRotateZ);

                // At rest the shaft runs through the slot in the bolt,
                // with a six-unit gap between the tip and the free pins.
                // The nudge takes up that gap before lifting a tumbler.
                constexpr float contact = 40.f;
                float offset = contact - 6.f;
                const float raised = mTumbler.sample(1, "Tumbler_01", mTumbler.duration(1)).mY;
                for (int i = 0; i < int(mSlots.size()); ++i)
                {
                    auto& slot = mSlots[i];
                    const int index = Pin::tumbler(mLock.mTumblers, i);
                    float height = fixed(index) ? raised : 0.f;
                    if (mLifting != -1 && index == mLifting)
                    {
                        height = liftHeight();
                        offset = height + contact;
                        if (mFinishing == Action::Broken)
                            height *= std::max(0.f, 1 - mFinishTime / Pin::FallSeconds);
                    }
                    slot.mSpring.place(scale, slot.mLeft + 9.76f, mTop + 231, 64, 115.27f - height);
                    slot.mPin.place(scale, slot.mLeft + 8.35f, mTop + 330.26f - height, 64, 128);
                }
                mPlate.place(scale, mLeft + 262, mTop + 188, 512, 256);
                const float x = mSlots[Pin::column(mLock.mTumblers, mSelected)].mCenter;
                const auto pose = [&](MenuSprite& piece, std::string_view node, float left, float top,
                                      float width, float height, float pivot) {
                    const auto part = mPick.sample(mFinishing == Action::Broken ? 2 : 1, node, mFinishTime);
                    const float px = x + part.mX;
                    const float py = mTop - offset - part.mY;
                    piece.place(scale, px + left, py + top, width, height);
                    piece.rotate(scale, px + pivot, py + 505, -part.mRotateZ);
                };
                if (mLock.mSkeletonKey)
                    pose(mHandle, "pickB", -789.2f, 440, 1024, 128, -349.4f);
                else
                    pose(mHandle, "pickB", -482.8f, 471.9f, 1024, 64, -43.f);
                pose(mTip, "pickC", -56.5f, 470.4f, 128, 64, -43.2f);
            }

            void select(int index)
            {
                if (mResult || mFinishing || index == mSelected || index < 0 || index >= mLock.mTumblers)
                    return;
                mSelected = index;
                mLifting = -1;
                playMenuSound(mStore, "UILockPickScrape");
                draw();
            }

            void automatic()
            {
                if (mResult || mFinishing)
                    return;
                playMenuSound(mStore, "UILockPickAttempt");
                mResult = Result{ Action::AutoAttempt, mSet };
            }

            void pick(bool set)
            {
                if (mResult || mFinishing || fixed(mSelected))
                    return;
                if (mLifting == -1)
                {
                    playMenuSound(mStore, "UILockTumblerNudge");
                    mLifting = mSelected;
                    mElapsed = 0;
                    mRise = Pin::riseSeconds(mLifts++, mSelected);
                    mHold = Pin::holdSeconds(mLock.mSecurity);
                    draw();
                    return;
                }
                if (!set)
                    return;
                if (mElapsed >= mRise && mElapsed <= mRise + mHold)
                {
                    playMenuSound(mStore, "UILockTumblerLock");
                    mSet |= 1u << mSelected;
                    Log(Debug::Verbose) << "M5 lockpick: set tumbler " << mSelected + 1;
                    mLifting = -1;
                    if (std::popcount(mSet) == mLock.mTumblers)
                        mFinishing = Action::Picked;
                    draw();
                    return;
                }
                for (int i = 0; i < Pin::droppedTumblers(mLock.mSecurity) && mSet; ++i)
                    mSet &= mSet - 1;
                mFinishing = Action::Broken;
                if (mLock.mSkeletonKey)
                    finish();
                else
                    playMenuSound(mStore, "UILockPickBreak");
            }

            void move(MyGUI::Widget*, int x, int y)
            {
                const float scale = mView->scale();
                const int slot = int(std::round((x / scale - mSlots.front().mCenter) / 51.f));
                if (slot >= 0 && slot < int(mSlots.size()))
                    select(Pin::tumbler(mLock.mTumblers, slot));
                if (mLastY > 0 && y < mLastY - 2 * scale)
                    pick(false);
                mLastY = y;
            }

            void click(MyGUI::Widget*) { pick(true); }
            void leave(MyGUI::Widget*, MyGUI::Widget*) { mLastY = -1; }

        public:
            LockPanel(MyGUI::Widget& parent, MWGui::MenuFactory menus, const MWWorld::LockpickRequest& lock,
                std::optional<Result>& result)
                : Panel(parent, menus, "menus/lockpick_menu.xml")
                , mStore(Environment::get().getWorld()->getStore())
                , mLock(lock)
                , mResult(result)
                , mGears(*menus.mVfs, tiles(*mView), "lockpick_bolt")
                , mTumbler(*menus.mVfs, tiles(*mView), "lockpick_tumbler_1")
                , mPick(*menus.mVfs, tiles(*mView), "lockpick_pick",
                    lock.mSkeletonKey ? "lockpicking/skeletonkeypick.nif" : "")
                , mSet(lock.mSetTumblers)
            {
                const auto texture = [](std::string_view name) { return std::format("textures/menus/lockpicking/{}.dds", name); };
                mView->set("lockpick_background", "filename", texture("base"));
                mView->set("lockpick_background", "user2", lockLabel(mStore, mLock.mLevel));
                mView->set("lockpick_background", "user3", mLock.mPicks);
                mView->set("lockpick_background", "user4", mLock.mSecurity);
                mView->set("lockpick_mech", "visible", 1);
                bind("lockpick_exit", [this] { finish(); });
                bind("lockpick_auto_attempt", [this] { automatic(); });
                mLayer = mHost->createWidget<MyGUI::Widget>(MyGUI::WidgetStyle::Overlapped, {}, {}, MyGUI::Align::Default);
                mLayer->setInheritsPick(true);
                mBolt.create(*mLayer, mGears.texture("Bolt"));
                // The moving bolt slides behind the fixed keeper.
                mLoop.create(*mLayer, mGears.texture("Loop"));
                mGearLeft.create(*mLayer, mGears.texture("gear_left"), true);
                mGearRight.create(*mLayer, mGears.texture("gear_right"), true);
                for (auto& slot : mSlots)
                {
                    slot.mSpring.create(*mLayer, mTumbler.texture("spring01"));
                    slot.mPin.create(*mLayer, mTumbler.texture("Tumbler_01"));
                }
                mPlate.create(*mLayer, texture("mech"));
                mHandle.create(*mLayer, mPick.texture("pickB"), true);
                mTip.create(*mLayer, mPick.texture("pickC"), true);
                mHit = mLayer->createWidget<MyGUI::Button>({}, {}, MyGUI::Align::Default);
                mHit->eventMouseMove += MyGUI::newDelegate(this, &LockPanel::move);
                mHit->eventMouseLostFocus += MyGUI::newDelegate(this, &LockPanel::leave);
                mHit->eventMouseButtonClick += MyGUI::newDelegate(this, &LockPanel::click);
                while (mSelected + 1 < lock.mTumblers && fixed(mSelected))
                    ++mSelected;
            }

            void redraw() override
            {
                Panel::redraw();
                mLayer->setSize(mHost->getSize());
                const auto scale = mView->scale();
                const auto plate = mView->bounds("lockpick_background");
                mLeft = plate.left / scale;
                mTop = plate.top / scale;
                for (int i = 0; i < int(mSlots.size()); ++i)
                {
                    mSlots[i].mCenter = mLeft + mView->number("lockpick_pick", std::format("user{}", i + 11));
                    mSlots[i].mLeft = mLeft + mView->number(std::format("lockpick_tumbler_{}_cover", i + 1), "x");
                }
                mHit->setCoord(plate.left + int(255 * scale), plate.top + int(215 * scale),
                    int(340 * scale), int(345 * scale));
                draw();
            }

            void update(float dt) override
            {
                if (mResult)
                    return;
                if (mFinishing)
                {
                    mFinishTime += dt;
                    if (mFinishTime >= (mFinishing == Action::Picked ? mGears.duration(1) : mPick.duration(2)))
                        finish();
                }
                else if (mLifting != -1)
                {
                    const float previous = mElapsed;
                    mElapsed += dt;
                    if (previous < mRise && mElapsed >= mRise)
                    {
                        playMenuSound(mStore, "UILockClickNow");
                        Log(Debug::Verbose) << "M5 lockpick: click tumbler " << mSelected + 1;
                    }
                    if (mElapsed >= mRise + mHold + Pin::FallSeconds)
                    {
                        playMenuSound(mStore, "UILockTumblerFall");
                        mLifting = -1;
                    }
                }
                else
                    return;
                draw();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::ArrowLeft || code == Key::ArrowRight)
                    select(mSelected + (code == Key::ArrowLeft ? -1 : 1));
                else if (code >= Key::One && code <= Key::Five)
                    select(code.getValue() - Key::One);
                else if (code == Key::ArrowUp || code == Key::Space || code == Key::Return)
                {
                    if (!repeat)
                        pick(code != Key::ArrowUp);
                }
                // This blocking panel bypasses ModeWindow's Backspace
                // handling. Escape opens Pause in the enclosing dialog.
                else if (code == Key::Backspace || code == Key::Escape)
                    finish();
                else if (code == Key::A && !repeat)
                    automatic();
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(MyGUI::KeyCode::ArrowLeft, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(MyGUI::KeyCode::ArrowRight, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(MyGUI::KeyCode::ArrowUp, false);
                    case SDL_CONTROLLER_BUTTON_A: return key(MyGUI::KeyCode::Return, false);
                    case SDL_CONTROLLER_BUTTON_X: automatic(); return true;
                    default: return false;
                }
            }
        };
    }
}

namespace MWGui
{
    OblivionLockpickDialog::OblivionLockpickDialog(MWWorld::World& world, const MWWorld::LockpickRequest& request)
        : mWorld(world)
    {
        const auto* vfs = MWBase::Environment::get().getResourceSystem()->getVFS();
        mPanel = std::make_unique<Oblivion::Ui::LockPanel>(
            *mMainWidget, MenuFactory{ Oblivion::Ui::createView, vfs }, request, mResult);
    }

    void OblivionLockpickDialog::onOpen()
    {
        Oblivion::Ui::PanelDialog::onOpen();
        // The lock owns a nested input loop during Activate. There is no
        // regular script phase between this point and resolving the lock.
        if (mWorld.getScriptsEnabled())
            if (auto* scripts = MWWorld::scriptHost(mWorld))
                scripts->dispatchBlockingMenu(ESM4::ScriptQuery::LockpickMenu);
    }

    void OblivionLockpickDialog::pause()
    {
        if (mPaused || mResult)
            return;
        suspendForPause();
        MWBase::Environment::get().getWindowManager()->pushGuiMode(GM_MainMenu);
    }

    void OblivionLockpickDialog::suspendForPause()
    {
        if (mPaused || mResult)
            return;
        // Release modal input without closing or reinitialising the panel.
        // It stays behind Pause with exactly the same pin and catch times.
        WindowModal::onClose();
        mPaused = true;
        mMainWidget->setEnabledSilent(false);
        MyGUI::LayerManager::getInstance().attachToLayerNode("Windows", mMainWidget);
    }

    void OblivionLockpickDialog::onFrame(float dt)
    {
        if (!mPaused)
            return Oblivion::Ui::PanelDialog::onFrame(dt);
        if (MWBase::Environment::get().getWindowManager()->containsMode(GM_MainMenu))
            return;
        MyGUI::LayerManager::getInstance().attachToLayerNode("Modal", mMainWidget);
        mMainWidget->setEnabledSilent(true);
        WindowModal::onOpen();
        mPaused = false;
    }

    void OblivionLockpickDialog::onClose()
    {
        if (mPaused)
            mPanel->close(); // Loading or leaving the current game.
        else
            Oblivion::Ui::PanelDialog::onClose();
    }

    bool OblivionLockpickDialog::keyPress(MyGUI::KeyCode code, bool repeat)
    {
        if (code != MyGUI::KeyCode::Escape)
            return Oblivion::Ui::PanelDialog::keyPress(code, repeat);
        if (!repeat)
            pause();
        return true;
    }

    bool OblivionLockpickDialog::onControllerButtonEvent(const SDL_ControllerButtonEvent& event)
    {
        if (event.button != SDL_CONTROLLER_BUTTON_START)
            return Oblivion::Ui::PanelDialog::onControllerButtonEvent(event);
        pause();
        return true;
    }

    bool OblivionLockpickDialog::exit()
    {
        mPanel->key(MyGUI::KeyCode::Escape, false);
        return true;
    }
}

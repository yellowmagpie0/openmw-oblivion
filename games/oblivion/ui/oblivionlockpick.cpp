#include "oblivionlockpick.hpp"

#include "lockpickrules.hpp"
#include "menusprite.hpp"
#include "tileview.hpp"

#include <games/oblivion/audio/menusound.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <components/esm4/loadbook.hpp>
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

        // The English master supplies all five localized levels as part of
        // the corresponding Open scroll names. Strip only shared words at
        // both ends. If the records differ in structure, show the lock rating.
        std::string difficulty(const MWWorld::ESMStore& store, const MWWorld::LockpickRequest& request)
        {
            constexpr std::string_view ids[]{ "ScrollStandardOpen1Novice", "ScrollStandardOpen2Apprentice",
                "ScrollStandardOpen3Journeyman", "ScrollStandardOpen4Expert", "ScrollStandardOpen5Master" };
            std::array<std::string_view, Pin::MaxTumblers> names;
            for (std::size_t i = 0; i < names.size(); ++i)
            {
                const auto key = store.findEsm4FormKey(ids[i]);
                const auto* book = key ? store.search<ESM4::Book>(*key) : nullptr;
                if (!book || book->mFullName.empty())
                    return std::to_string(request.mLevel);
                names[i] = book->mFullName;
            }
            const auto name = names[request.mTumblers - 1];
            const auto begin = name.find(' ');
            const auto end = name.rfind(' ');
            if (begin < end && std::ranges::all_of(names, [&](auto other) {
                    return other.starts_with(name.substr(0, begin + 1)) && other.ends_with(name.substr(end));
                }))
                return std::string(name.substr(begin + 1, end - begin - 1));
            return std::to_string(request.mLevel);
        }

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
            float mOpenTime = 0;
            float mLeft = 0;
            float mTop = 0;
            int mLastY = -1;

            bool fixed(int index) const { return index < 0 || (mSet & (1u << index)); }

            void draw()
            {
                const auto scale = mView->scale();
                // Orthographic X/-Z offsets of the textured planes in
                // BoltGearsLoop01, Tumbler02, Pick and SkeletonKeyPick.
                // Keep the DDS padding, including the pick's off-centre grip.
                const float opening = std::min(1.f, mOpenTime * 3);
                mBolt.place(scale, mLeft + 102 + 110 * opening, mTop + 358, 1024, 256);
                mLoop.place(scale, mLeft + 720, mTop + 345, 128, 256);
                mGearLeft.place(scale, mLeft + 279, mTop + 506, 128, 128);
                mGearRight.place(scale, mLeft + 420, mTop + 506, 128, 128);
                mGearLeft.rotate(scale, mLeft + 343, mTop + 570, opening * 2.2f);
                mGearRight.rotate(scale, mLeft + 484, mTop + 570, opening * 2.2f);

                float offset = 0;
                for (int i = 0; i < int(mSlots.size()); ++i)
                {
                    auto& slot = mSlots[i];
                    const int index = Pin::tumbler(mLock.mTumblers, i);
                    float height = fixed(index) ? 74.f : 0.f;
                    if (mLifting != -1 && index == mLifting)
                    {
                        height = 74.f * (mElapsed < mRise ? mElapsed / mRise
                            : 1.f - std::max(0.f, mElapsed - mRise - mHold) / Pin::FallSeconds);
                        offset = height + 40;
                    }
                    slot.mSpring.place(scale, slot.mLeft + 9.76f, mTop + 231, 64, 115.27f - height);
                    slot.mPin.place(scale, slot.mLeft + 8.35f, mTop + 330.26f - height, 64, 128);
                }
                mPlate.place(scale, mLeft + 262, mTop + 188, 512, 256);
                const float x = mSlots[Pin::column(mLock.mTumblers, mSelected)].mCenter;
                if (mLock.mSkeletonKey)
                    mHandle.place(scale, x - 789.2f, mTop + 440 - offset, 1024, 128);
                else
                    mHandle.place(scale, x - 482.8f, mTop + 471.9f - offset, 1024, 64);
                mTip.place(scale, x - 56.5f, mTop + 470.4f - offset, 128, 64);
            }

            void select(int index)
            {
                if (mResult || mOpenTime > 0 || index == mSelected || index < 0 || index >= mLock.mTumblers)
                    return;
                mSelected = index;
                mLifting = -1;
                playMenuSound(mStore, "UILockPickScrape");
                draw();
            }

            void automatic()
            {
                if (mResult || mOpenTime > 0)
                    return;
                playMenuSound(mStore, "UILockPickAttempt");
                mResult = Result{ Action::AutoAttempt, mSet };
            }

            void pick(bool set)
            {
                if (mResult || mOpenTime > 0 || fixed(mSelected))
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
                    mLifting = -1;
                    if (std::popcount(mSet) == mLock.mTumblers)
                        mOpenTime = 0.001f;
                    draw();
                    return;
                }
                for (int i = 0; i < Pin::droppedTumblers(mLock.mSecurity) && mSet; ++i)
                    mSet &= mSet - 1;
                mResult = Result{ Action::Broken, mSet };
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
                , mSet(lock.mSetTumblers)
            {
                const auto texture = [](std::string_view name) { return std::format("textures/menus/lockpicking/{}.dds", name); };
                mView->set("lockpick_background", "filename", texture("base"));
                mView->set("lockpick_background", "user2", difficulty(mStore, mLock));
                mView->set("lockpick_background", "user3", mLock.mPicks);
                mView->set("lockpick_background", "user4", mLock.mSecurity);
                mView->set("lockpick_mech", "visible", 1);
                bind("lockpick_exit", [this] { mResult = Result{}; });
                bind("lockpick_auto_attempt", [this] { automatic(); });
                mLayer = mHost->createWidget<MyGUI::Widget>(MyGUI::WidgetStyle::Overlapped, {}, {}, MyGUI::Align::Default);
                mLayer->setInheritsPick(true);
                mLoop.create(*mLayer, texture("loop"));
                mBolt.create(*mLayer, texture("bolt"));
                mGearLeft.create(*mLayer, texture("gearleft"), true);
                mGearRight.create(*mLayer, texture("gearriht"), true);
                for (auto& slot : mSlots)
                {
                    slot.mSpring.create(*mLayer, texture("spring"));
                    slot.mPin.create(*mLayer, texture("tumbler"));
                }
                mPlate.create(*mLayer, texture("mech"));
                mHandle.create(*mLayer, texture(mLock.mSkeletonKey ? "skeletonkeypickb" : "pickb"));
                mTip.create(*mLayer, texture("pickc"));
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
                if (mOpenTime > 0)
                {
                    mOpenTime += dt;
                    if (mOpenTime >= 0.37f)
                        mResult = Result{ Action::Picked, mSet };
                }
                else if (mLifting != -1)
                {
                    const float previous = mElapsed;
                    mElapsed += dt;
                    if (previous < mRise && mElapsed >= mRise)
                        playMenuSound(mStore, "UILockClickNow");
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
                else if (code == Key::Escape)
                    mResult = Result{};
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
    OblivionLockpickDialog::OblivionLockpickDialog(const MWWorld::LockpickRequest& request)
    {
        const auto* vfs = MWBase::Environment::get().getResourceSystem()->getVFS();
        mPanel = std::make_unique<Oblivion::Ui::LockPanel>(
            *mMainWidget, MenuFactory{ Oblivion::Ui::createView, vfs }, request, mResult);
    }

    bool OblivionLockpickDialog::exit()
    {
        mResult = MWWorld::LockpickResult{};
        return true;
    }
}

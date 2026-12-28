#include "dialogue.hpp"
#include "menumodel.hpp"
#include "menusprite.hpp"
#include "modewindow.hpp"
#include "persuasionrules.hpp"
#include "tileview.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/referenceinterface.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/myguiplatform/myguitexture.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/resource/scenemanager.hpp>
#include <components/shader/shadermanager.hpp>
#include <MyGUI_RenderManager.h>
#include <osg/StateSet>
#include <osg/Texture2D>
#include <games/oblivion/scene/oblivionnpcanimation.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/state/miscstats.hpp>
#include <games/oblivion/world/runtimestorage.hpp>

#include <MyGUI_InputManager.h>
#include <SDL_gamecontroller.h>

#include <numbers>

namespace Oblivion::Ui
{
    namespace
    {
        using namespace MWGui;
        using MWBase::Environment;
        using MWWorld::Game;
        using MWWorld::Ptr;
        using namespace Persuasion;

        BribeSettings bribeSettings(const MWWorld::ESMStore& store)
        {
            BribeSettings settings;
            const auto read = [&](std::string_view name, float& field) {
                const auto key = store.findEsm4FormKey(name);
                const auto* record = key ? store.search<ESM4::GameSetting>(*key) : nullptr;
                const auto* value = record ? std::get_if<float>(&record->mData) : nullptr;
                if (value && std::isfinite(*value) && *value > 0)
                    field = *value;
            };
            read("fBribeBase", settings.mBase);
            read("fBribeScale", settings.mScale);
            read("fBribeCurve", settings.mCurve);
            read("fPersuasionMod", settings.mPersuasionMod);
            return settings;
        }

        class PersuasionPage final : public Panel, public ReferenceInterface
        {
            static constexpr float Turn = std::numbers::pi_v<float> / 2;
            static constexpr float Radius = 188.f;
            static constexpr std::array<std::string_view, 4> sButtons{ "persuasion_start_button",
                "persuasion_rotate_button", "persuasion_bribe_button", "persuasion_exit_button" };

            MyGUI::Widget& mLayer;
            const std::array<MenuModel, ActionCount> mGradients;
            const MenuModel mDimmer;
            const MenuModel mCursor;
            MenuSprite mFrame;
            MenuSprite mSelector;
            MyGUI::ImageBox* mGlass = nullptr;
            std::unique_ptr<MyGUIPlatform::OSGTexture> mGlassTexture;
            std::array<MenuSprite, ActionCount> mWedges;
            std::array<MenuSprite, ActionCount> mCovers;
            Round mRound;
            int mDisposition = 0;
            int mLevel = 1;
            int mSelected = -1;
            int mLastSector = Admire;
            int mButton = 0;
            float mTurnTime = 0.f;
            float mTurnDuration = 0.f;
            float mCenterX = 0.f;
            float mCenterY = 0.f;
            int mReaction = 0;
            float mReactTime = 0.f;
            float mSubtitleTime = 0.f;

            void respond(std::string_view topic)
            {
                std::string subtitle;
                playMenuResponse(mPtr, topic, false, &subtitle);
                mSubtitleTime = subtitle.empty() ? 0 : std::clamp(float(subtitle.size()) / 14, 2.f, 8.f);
                mView->set("persuasion_reaction_text", "string", std::move(subtitle));
            }

            static MWWorld::World& world()
            {
                return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld());
            }

            static MWWorld::InventoryStore& inventory()
            {
                const auto player = world().getPlayerPtr();
                return player.getClass().getInventoryStore(player);
            }

            void onReferenceUnavailable() override
            {
                Environment::get().getWindowManager()->removeGuiMode(GM_Persuasion);
            }

            bool modify(int delta)
            {
                const auto next = Game::modifyDispositionModifier(world(), mPtr.getCellRef().getFormKey(),
                    ESM::FormKey::dynamic("player", 1), static_cast<float>(delta));
                if (!next)
                    return false;
                mDisposition = *next;
                Log(Debug::Verbose) << "TES4 persuasion: change=" << delta << " disposition=" << mDisposition;
                return true;
            }

            void face(float dt, int reaction)
            {
                if (!mPtr.isEmpty())
                    if (auto* actor = dynamic_cast<MWRender::OblivionNpcAnimation*>(world().getAnimation(mPtr)))
                        actor->updateFace(dt, reaction);
            }

            void bribe()
            {
                // A bribe can interrupt the speechcraft game without
                // using a sector, restarting the round or rotating it.
                if (mPtr.isEmpty())
                    return;
                const int cost = mRound.bribeCost(mLevel);
                const int gain = mRound.bribeGain(mDisposition);
                if (!gain)
                    return;
                auto debit = inventory().prepareItemRemoval(MWWorld::ContainerStore::sGoldId, cost);
                if (debit->getCount() != cost || !debit->isValid())
                {
                    respond("BribeNoMoney");
                    redraw();
                    return;
                }
                if (!modify(gain))
                    return;
                if (!debit->commit())
                    throw std::logic_error("Prepared TES4 bribe payment changed during publication");
                debit->notify();
                respond("BribeSuccess");
                redraw();
            }

            void start()
            {
                if (mPtr.isEmpty() || !mRound.start(mDisposition, world().getPrng()()))
                    return;
                mTurnDuration = 0;
                mSelected = Admire;
                mButton = -1;
                redraw();
            }

            const MenuModel& gradient(int index) const
            {
                return mGradients[mRound.mSizes[index] - 1];
            }

            void beginTurn()
            {
                // The round has already advanced the sizes. Each sequence
                // is named for its destination and starts one sector earlier.
                mTurnDuration = 0;
                mTurnTime = 0;
                if (mRound.mPlaying)
                    for (int i = 0; i < ActionCount; ++i)
                        mTurnDuration = std::max(mTurnDuration, gradient(i).duration(i + 1));
            }

            void rotate()
            {
                if (mRound.rotate())
                {
                    beginTurn();
                    redraw();
                }
            }

            void choose(int index)
            {
                if (!mRound.selectable(index) || mPtr.isEmpty())
                    return;
                static constexpr std::array actions{ "Admire", "Joke", "Coerce", "Boast" };
                static constexpr std::array responses{ "Hate", "Dislike", "", "Like", "Love" };
                const auto before = mRound;
                const int delta = mRound.choose(index, mDisposition);
                if (delta && !modify(delta))
                {
                    mRound = before;
                    return;
                }
                if (index == 1)
                    ESM4::incrementPlayerStat(MWWorld::activeSnapshot(world()), ESM4::MiscStat::JokesTold);
                mReaction = mRound.mReactions[index];
                mLastSector = index;
                mReactTime = 1.2f;
                beginTurn();
                respond(std::string(actions[index]) + responses[2 + mReaction]);
                if (!mRound.mPlaying)
                {
                    Game::usePlayerSkill(world(), ESM4::AV::Speechcraft, 0);
                    mSelected = -1;
                    mButton = 0;
                }
                redraw();
            }

            void run(int i)
            {
                switch (i)
                {
                    case 0: start(); break;
                    case 1: rotate(); break;
                    case 2: bribe(); break;
                    case 3:
                        if (!mRound.mPlaying)
                            onReferenceUnavailable();
                        break;
                }
            }

            int hitTest(int x, int y) const
            {
                const auto scale = mView->scale();
                return hit((x / scale - mCenterX) / Radius, (y / scale - mCenterY) / Radius);
            }

            void move(MyGUI::Widget*, int x, int y)
            {
                const auto i = hitTest(x, y);
                if (i != mSelected && mRound.mPlaying)
                {
                    mSelected = i;
                    mButton = -1;
                    showWedges();
                }
            }

            void showWedges()
            {
                const float scale = mView->scale();
                for (int i = 0; i < ActionCount; ++i)
                {
                    mWedges[i].show(mRound.mPlaying);
                    const auto& model = gradient(i);
                    const auto t = mTurnTime < mTurnDuration ? mTurnTime : model.duration(i + 1);
                    const auto pose = model.sample(i + 1, "Gr", t);
                    // The DDS wedges face up at a quarter turn in model space.
                    mWedges[i].rotate(scale, mCenterX, mCenterY, pose.mRotateY - Turn);
                    mCovers[i].show(mRound.mPlaying && !mRound.selectable(i));
                }
                const auto index = mSelected < 0 ? mLastSector : mSelected;
                mSelector.rotate(scale, mCenterX, mCenterY, mCursor.sample(index + 1, "Selector", 0).mRotateY - Turn);
            }

            void createGlass()
            {
                auto& shaders = Environment::get().getResourceSystem()->getSceneManager()->getShaderManager();
                auto vertex = shaders.getShader("gui.vert");
                auto fragment = shaders.getShader("oblivionpersuasion.frag");
                if (!vertex || !fragment)
                    return;
                auto* image = dynamic_cast<MyGUIPlatform::OSGTexture*>(
                    MyGUI::RenderManager::getInstance().getTexture(mCursor.texture("Circle01")));
                if (!image || !image->getTexture())
                    return;
                osg::ref_ptr<osg::StateSet> state = new osg::StateSet;
                state->setAttributeAndModes(shaders.getProgram(vertex, fragment), osg::StateAttribute::ON);
                state->addUniform(new osg::Uniform("diffuseMap", 0));
                mGlassTexture = std::make_unique<MyGUIPlatform::OSGTexture>(image->getTexture(), state);
                mGlass = mLayer.createWidget<MyGUI::ImageBox>(
                    MyGUI::WidgetStyle::Overlapped, "ImageBox", {}, MyGUI::Align::Default);
                mGlass->setNeedMouseFocus(false);
                mGlass->setRenderItemTexture(mGlassTexture.get());
            }

        public:
            PersuasionPage(MyGUI::Widget& parent, MenuFactory menus, MyGUI::Widget& layer)
                : Panel(parent, menus, "menus/dialog/persuasion_menu.xml")
                , mLayer(layer)
                , mGradients{ { { *menus.mVfs, tiles(*mView), "gradient_25" },
                    { *menus.mVfs, tiles(*mView), "gradient_50" }, { *menus.mVfs, tiles(*mView), "gradient_75" },
                    { *menus.mVfs, tiles(*mView), "gradient_100" } } }
                , mDimmer(*menus.mVfs, tiles(*mView), "dimmer_1")
                , mCursor(*menus.mVfs, tiles(*mView), "gradient_image")
            {
                for (auto& wedge : mWedges)
                    wedge.create(layer, {}, true);
                for (auto& dark : mCovers)
                    dark.create(layer, mDimmer.texture("dimer"), true);
                createGlass();
                mFrame.create(layer, mCursor.texture("Frame"));
                mSelector.create(layer, mCursor.texture("Selector"), true);
                // The PC menu leaves potential gain hidden. Its bribe
                // caption moves down only for the disposition cap notice.
                mView->set("persuasion_maxaward_text", "alpha", 0);
                for (int i = 0; i < int(sButtons.size()); ++i)
                    bind(sButtons[i], [this, i] { run(i); }, [this, i] { mButton = i; });
                // The hover target follows the original wheel's centre in
                // logical menu coordinates. Ignore corners and the central hub.
                auto* wheel = mHost->createWidget<MyGUI::Button>({}, {}, MyGUI::Align::Default);
                wheel->eventMouseMove += MyGUI::newDelegate(this, &PersuasionPage::move);
                wheel->eventMouseButtonClick += MyGUI::newDelegate(this, &PersuasionPage::click);
                mWheel = wheel;
            }

            ~PersuasionPage() override
            {
                if (mGlass)
                    mGlass->setRenderItemTexture(nullptr);
            }

            void prepare(const Ptr& actor)
            {
                mPtr = actor;
                if (mPtr.isEmpty() || actor.getType() != ESM::REC_NPC_4)
                    return onReferenceUnavailable();
                const auto value = Game::getDisposition(world(), mPtr.getCellRef().getFormKey(),
                    ESM::FormKey::dynamic("player", 1));
                if (!value)
                    return onReferenceUnavailable();
                mDisposition = *value;
                const auto player = world().getPlayerPtr();
                mLevel = player.getClass().getNpcStats(player).getLevel();
                mRound.prepare(actor.getCellRef().getRefNum().toUint32(),
                    static_cast<int>(player.getClass().getSkill(player, ESM::Skill::Speechcraft)),
                    static_cast<int>(actor.getClass().getSkill(actor, ESM::Skill::Speechcraft)),
                    actor.getClass().getNpcStats(actor).getLevel(), bribeSettings(world().getStore()));
                mView->set("persuasion_npc_name", "string", std::string(mPtr.getClass().getName(mPtr)));
                mButton = mDisposition < mRound.mLimit ? 0 : 3;
                mSelected = -1;
                mLastSector = Admire;
                mReactTime = 0;
                mTurnDuration = 0;
                respond("PersuasionEnter");
                redraw();
                setFocus(sButtons[mButton]);
            }

            bool exit() const { return !mRound.mPlaying; }
            void clear() override
            {
                resetReference();
                mRound = {};
            }

            void close() override
            {
                Panel::close();
                if (!Environment::get().getWindowManager()->containsMode(GM_Persuasion))
                {
                    face(0, 0);
                    clear();
                }
            }

            void click(MyGUI::Widget*)
            {
                const auto point = MyGUI::InputManager::getInstance().getMousePosition();
                choose(hitTest(point.left, point.top));
            }

            void update(float dt) override
            {
                checkReferenceAvailable();
                if (mPtr.isEmpty())
                    return;
                if (mSubtitleTime > 0 && (mSubtitleTime -= dt) <= 0)
                    redraw();
                mReactTime = std::max(0.f, mReactTime - dt);
                face(dt, mRound.selectable(mSelected) ? mRound.mReactions[mSelected]
                        : mReactTime > 0 ? mReaction : 0);
                if (mTurnTime < mTurnDuration)
                {
                    mTurnTime += dt;
                    showWedges();
                }
                if (const auto loss = mRound.decay(dt); loss > 0 && mDisposition > 0)
                {
                    modify(-std::min(loss, mDisposition));
                    redraw();
                }
            }

            void redraw() override
            {
                if (mPtr.isEmpty())
                    return;
                const bool capped = mDisposition >= mRound.mLimit;
                const bool playing = mRound.mPlaying;
                const int price = mRound.bribeCost(mLevel);
                const int gain = mRound.bribeGain(mDisposition);
                mView->set("persuasion_reaction_text", "alpha", mSubtitleTime > 0 ? 255 : 0);
                mView->set("persuasion_reaction_text", "y", -80);
                mView->set("persuasion_reaction_text", "wrapwidth", 1160);
                mView->set("persuasion_disposition_text", "string", std::to_string(mDisposition));
                mView->set("persuasion_no_play_text", "alpha", capped && !playing ? 255 : 0);
                mView->set("persuasion_bribe_words", "user0", price);
                mView->set("persuasion_bribe_words", "user1", gain);
                mView->set("persuasion_bribe_words", "alpha", gain > 0 ? 255 : 0);
                mView->set(sButtons[0], "visible", !playing && !capped ? 2 : 1);
                mView->set(sButtons[1], "visible", mRound.mSpeech >= 25 ? 2 : 1);
                const std::array available{ !playing && !capped, playing && mRound.mCanRotate,
                    gain > 0 && inventory().count(MWWorld::ContainerStore::sGoldId) >= price, !playing };
                for (std::size_t i = 0; i < sButtons.size(); ++i)
                    mView->set(sButtons[i], "user1", available[i] ? 2 : 1);
                if (!playing && (mButton < 0 || !available[mButton]))
                    mButton = capped ? 3 : 0;
                Panel::redraw();
                const float scale = mView->scale();
                mLayer.setSize(mHost->getSize());
                const auto label = mView->bounds("persuasion_disposition_text");
                mCenterX = (label.left + label.width / 2.f) / scale;
                mCenterY = (label.top + label.height / 2.f) / scale;
                const auto center = [&](MenuSprite& sprite) {
                    sprite.place(scale, mCenterX - 235, mCenterY - 235, 470, 470);
                };
                center(mFrame);
                if (mGlass)
                {
                    // Circle01 occupies 265 of the frame's 480 model units.
                    const int size = std::lround(scale * 260);
                    mGlass->setCoord(std::lround((mCenterX - 133) * scale),
                        std::lround((mCenterY - 126) * scale), size, size);
                    mGlass->getSubWidgetMain()->_setUVSet(MyGUI::FloatRect(0, 0, 1, 1));
                }
                for (int i = 0; i < ActionCount; ++i)
                {
                    center(mWedges[i]);
                    mWedges[i].setTexture(gradient(i).texture("Gr"));
                    mCovers[i].place(scale, mCenterX - 94, mCenterY - 135, 235, 127);
                    mCovers[i].rotate(scale, mCenterX, mCenterY, mDimmer.sample(i + 1, "dimer", 0).mRotateY - Turn);
                }
                mSelector.place(scale, mCenterX - 108, mCenterY - 166, 230, 230);
                mWheel->setCoord((mCenterX - Radius) * scale, (mCenterY - Radius) * scale, Radius * 2 * scale,
                    Radius * 2 * scale);
                showWedges();
            }

            bool key(MyGUI::KeyCode code, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (code == Key::R || code == Key::B)
                {
                    if (!repeat)
                        run(code == Key::R ? 1 : 2);
                    return true;
                }
                if (code == Key::Return || code == Key::NumpadEnter || code == Key::Space)
                {
                    if (!repeat)
                    {
                        if (mRound.mPlaying)
                            choose(mSelected);
                        else
                            run(mButton);
                    }
                    return true;
                }
                if (code >= Key::One && code <= Key::Four && mRound.mPlaying)
                {
                    if (!repeat)
                        choose(code.getValue() - Key::One);
                    return true;
                }
                if (code != Key::ArrowUp && code != Key::ArrowDown && code != Key::ArrowLeft
                    && code != Key::ArrowRight && code != Key::Tab)
                    return false;
                if (mRound.mPlaying)
                {
                    mSelected = code == Key::ArrowUp ? Admire : code == Key::ArrowDown ? Coerce
                        : code == Key::ArrowLeft ? Boast : code == Key::ArrowRight ? Joke : (mSelected + 1) % ActionCount;
                    showWedges();
                }
                else
                {
                    const int step = code == Key::ArrowUp || code == Key::ArrowLeft ? -1 : 1;
                    for (std::size_t i = 0; i < sButtons.size(); ++i)
                    {
                        mButton = (mButton + 4 + step) % 4;
                        if (mView->number(sButtons[mButton], "user1") > 1)
                            break;
                    }
                    setFocus(sButtons[mButton]);
                }
                return true;
            }

            bool controller(int button) override
            {
                using Key = MyGUI::KeyCode;
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_A:
                        if (mRound.mPlaying)
                            choose(mSelected);
                        else
                            start();
                        return true;
                    case SDL_CONTROLLER_BUTTON_X: rotate(); return true;
                    case SDL_CONTROLLER_BUTTON_Y: bribe(); return true;
                    case SDL_CONTROLLER_BUTTON_B: run(3); return true;
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(Key::ArrowUp, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(Key::ArrowDown, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
                    default: return false;
                }
            }

        private:
            MyGUI::Button* mWheel = nullptr;
        };

        class PersuasionWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override
            {
                auto* layer = mMainWidget->createWidget<MyGUI::Widget>(
                    MyGUI::WidgetStyle::Overlapped, {}, {}, MyGUI::Align::Default);
                layer->setInheritsPick(true);
                return std::make_unique<PersuasionPage>(*mMainWidget, mMenus, *layer);
            }

        public:
            explicit PersuasionWindow(MenuFactory menus)
                : ModeWindow(menus)
            {
                // The installed layout assigns A to Start, even on the
                // first controller press after a mouse or keyboard input.
                mDisableGamepadCursor = true;
            }
            void setPtr(const Ptr& actor) override { static_cast<PersuasionPage&>(*mPanel).prepare(actor); }
            bool exit() override { return !mPanel || static_cast<PersuasionPage&>(*mPanel).exit(); }
            std::string_view getWindowIdForLua() const override { return "Persuasion"; }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createPersuasionWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<PersuasionWindow>(menus);
    }
}

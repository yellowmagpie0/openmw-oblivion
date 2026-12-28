#include "modewindow.hpp"
#include "characterdata.hpp"
#include "faceoptions.hpp"
#include "racedata.hpp"
#include "recordlabels.hpp"
#include "textentry.hpp"

#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/playerstate.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/inventorywindow.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwrender/characterpreview.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadrace.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/myguiplatform/myguitexture.hpp>
#include <components/vfs/manager.hpp>

#include <MyGUI_EditBox.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <osg/Texture2D>
#include <osgViewer/Viewer>
#include <SDL_gamecontroller.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <numbers>
#include <optional>

namespace Oblivion::Ui
{
    namespace
    {
        using MWBase::Environment;
        using namespace MWGui;

        class Portrait final : public MWRender::RaceSelectionPreview
        {
        public:
            Portrait(osg::Group* parent, Resource::ResourceSystem* resources)
                : RaceSelectionPreview(parent, resources)
            {
                // Frame the face above centre with room for the shoulders.
                mPosition.set(0, 132, 4.5f);
                mLookAt.set(0, 0, 4.5f);
            }
        };

        class RacePage final : public Panel
        {
            enum class Page { Main, Race, Hair, Face, Shape, Tone, ShapeControls, ToneControls };
            enum class Kind { Button, Toggle, Slider, Description };
            static constexpr int Rows = 6;
            struct Entry
            {
                Kind mKind;
                std::string mLabel;
                std::string mValue;
                float mPosition = 0;
                std::function<void(int)> mClick;
                std::function<void(float)> mSlide;
            };

            RaceData mData;
            RaceDraft mOriginal;
            const bool mReview;
            ESM4::FaceGenControls mControls;
            std::deque<RaceDraft> mHistory;
            std::vector<Entry> mEntries;
            std::unique_ptr<NameDialog> mName;
            MyGUI::EditBox* mNameField;
            MyGUI::ImageBox* mImage;
            std::unique_ptr<MWRender::RaceSelectionPreview> mPreview;
            std::unique_ptr<MyGUIPlatform::OSGTexture> mTexture;
            float mAngle = 0;
            int mLastX = 0;
            bool mDirty = false;
            Page mPage = Page::Main;
            std::vector<FaceSection> mShape;
            std::vector<FaceSection> mTone;
            std::size_t mSection = 0;
            std::string mFace;
            std::string mColour;
            std::string mNamePrompt;
            int mTop = 0;
            int mSelected = 0;
            int mDrag = -1;
            bool mEditing = false;
            std::optional<float> mPreviousYaw;

            void restoreView()
            {
                if (mPreviousYaw)
                {
                    if (auto* camera = world().getCamera())
                        camera->setExtraYaw(*mPreviousYaw);
                    mPreviousYaw.reset();
                }
            }

            static MWWorld::World& world() { return dynamic_cast<MWWorld::World&>(*Environment::get().getWorld()); }

            void releasePreview()
            {
                mImage->setRenderItemTexture(nullptr);
                mTexture.reset();
                mPreview.reset();
            }

            void placePreview()
            {
                // Crop the square render target on narrow displays. Scaling
                // it down would leave the bottom of the torso floating.
                const auto size = mHost->getSize();
                const int edge = mView->bounds("race_background").right();
                const int width = std::clamp(size.width - edge, 0, size.height);
                mImage->setCoord((edge + size.width - width) / 2, 0, width, size.height);
                const float inset = .5f * (1.f - static_cast<float>(width) / std::max(1, size.height));
                mImage->getSubWidgetMain()->_setUVSet(MyGUI::FloatRect(inset, 1, 1 - inset, 0));
            }

            void rebuildPreview()
            {
                mDirty = false;
                auto& game = world();
                if (!mPreview)
                {
                    auto* viewer = game.getRuntimeViewer();
                    if (!viewer || !viewer->getSceneData())
                        return;
                    mPreview = std::make_unique<Portrait>(
                        viewer->getSceneData()->asGroup(), MWWorld::Game::resources(game));
                }
                const PlayerState::Preview draft(playerState(game.getPlayer()), mData.mDraft.mFace);
                mPreview->setPrototype(mData.prototype(game));
                mPreview->setAngle(mAngle);
                if (!mTexture)
                {
                    mTexture = std::make_unique<MyGUIPlatform::OSGTexture>(
                        mPreview->getTexture(), mPreview->getTextureStateSet());
                    mImage->setRenderItemTexture(mTexture.get());
                    placePreview();
                }
            }

            void rotate(float angle)
            {
                mAngle += angle;
                if (mPreview)
                    mPreview->setAngle(mAngle);
            }

            void startRotate(MyGUI::Widget*, int x, int, MyGUI::MouseButton) { mLastX = x; }

            void turn(MyGUI::Widget*, int x, int, MyGUI::MouseButton button)
            {
                if (button == MyGUI::MouseButton::Left)
                    rotate((x - mLastX) * 4.f / std::max(1, mImage->getWidth()));
                mLastX = x;
            }

            void button(std::string text, Command action, std::string label = {})
            {
                mEntries.push_back({ Kind::Button, std::move(label), std::move(text), 0,
                    [action = std::move(action)](int) { action(); }, {} });
            }

            void toggle(std::string label, std::string text, std::function<void(int)> action, bool enabled = true)
            {
                if (!enabled)
                    action = {};
                mEntries.push_back({ Kind::Toggle, std::move(label), std::move(text), 0, std::move(action), {} });
            }

            void slider(std::string label, float value, std::function<void(float)> action, bool enabled = true)
            {
                if (!enabled)
                    action = {};
                mEntries.push_back({ Kind::Slider, std::move(label), {}, std::clamp(value, 0.f, 1.f), {},
                    std::move(action) });
            }

            void save()
            {
                if (mHistory.size() >= 64)
                    mHistory.pop_front();
                mHistory.push_back(mData.mDraft);
            }

            void changed()
            {
                mDirty = true;
                populate();
                redraw();
            }

            void edit(Command action)
            {
                save();
                action();
                changed();
            }

            void undo()
            {
                if (mHistory.empty())
                    return;
                mData.mDraft = std::move(mHistory.back());
                mHistory.pop_back();
                mData.refresh(world());
                changed();
            }

            void nameChanged(MyGUI::EditBox*) { redraw(); }

            void finishName(bool commit)
            {
                if (!mEditing)
                    return;
                mEditing = false;
                std::string name = mNameField->getOnlyText();
                Misc::StringUtils::trim(name);
                if (commit && name != mData.mDraft.mName)
                {
                    save();
                    mData.mDraft.mName = std::move(name);
                }
                mNameField->setVisible(false);
                mView->reset("race_name", "alpha");
                mView->reset("race_name_marker", "alpha");
                redraw();
            }

            void nameEntered(MyGUI::EditBox*)
            {
                Environment::get().getWindowManager()->injectKeyRelease(MyGUI::KeyCode::None);
                finishName(true);
                focus(-1);
            }

            void nameKey(MyGUI::Widget*, MyGUI::KeyCode key, MyGUI::Char)
            {
                if (key == MyGUI::KeyCode::Escape)
                {
                    finishName(false);
                    focus(-1);
                }
            }

            void editName()
            {
                if (mReview)
                    return rename();
                mEditing = true;
                mNameField->setOnlyText(mData.mDraft.mName);
                mNameField->setVisible(true);
                redraw();
                Environment::get().getWindowManager()->setKeyFocusWidget(mNameField);
                mNameField->setTextSelection(0, mNameField->getTextLength());
            }

            void rename()
            {
                if (mReview)
                    return Environment::get().getWindowManager()->pushGuiMode(GM_Name);
                if (!mName)
                    mName = std::make_unique<NameDialog>(mMenus);
                mName->show(mView->string("_name"), mData.mDraft.mName, [this](std::string name) {
                    save();
                    mData.mDraft.mName = std::move(name);
                    redraw();
                });
            }

            bool confirm(const std::string& question)
            {
                const auto windows = Environment::get().getWindowManager();
                const bool named = !windows->getGameSettingString("sNo", {}).empty()
                    && !windows->getGameSettingString("sYes", {}).empty();
                windows->interactiveMessageBox(question,
                    { named ? "#{sNo}" : "#{sCancel}", named ? "#{sYes}" : "#{sOK}" }, true, 0);
                return windows->readPressedButton() == 1;
            }

            std::string raceQuestion() const
            {
                const auto& store = world().getStore();
                const auto& race = mData.mDraft.mRace->mFullName;
                const auto prefix = recordWord(textSetting(store, "sLoadWhilePlaying"), "Are you sure you want to");
                const RecordLabels words{ store };
                const auto be = words.reply(0x1fb31, "be");
                const bool vowel = !race.empty() && std::string_view("AEIOUaeiou").find(race.front()) != std::string_view::npos;
                const auto article = vowel ? words.reply(0x81dce, "an") : recordWord(mView->string("_selectclass"), "a");
                if (prefix.empty() || be.empty() || article.empty())
                    return mView->string("_race") + " " + race + "?";
                return prefix + " " + Misc::StringUtils::lowerCase(be + " " + article) + " " + race + "?";
            }

            std::string emptyNameMessage() const
            {
                const RecordLabels words{ world().getStore() };
                if (auto message = textSetting(words.mStore, "sInvalidName"); !message.empty())
                    return message;
                const auto prefix = words.reply(0x1d243, "You must");
                const std::array parts{ words.reply(0x1d243, "first"), words.reply(0x2c6d8, "enter"),
                    recordWord(mView->string("_selectclass"), "a"), words.reply(0x89610, "valid"),
                    recordWord(mView->string("_name"), "name") };
                if (prefix.empty() || std::ranges::any_of(parts, [](const auto& word) { return word.empty(); }))
                    return mNamePrompt;
                std::string message = prefix;
                for (const auto& word : parts)
                    message += " " + Misc::StringUtils::lowerCase(word);
                return message + ".";
            }

            void accept()
            {
                finishName(true);
                switch (mPage)
                {
                    case Page::ShapeControls: return show(Page::Shape);
                    case Page::ToneControls: return show(Page::Tone);
                    case Page::Shape:
                    case Page::Tone: return show(Page::Face);
                    case Page::Race:
                    case Page::Hair:
                    case Page::Face: return show(Page::Main);
                    case Page::Main: break;
                }
                if (mData.mDraft.mName.empty())
                {
                    Environment::get().getWindowManager()->interactiveMessageBox(
                        emptyNameMessage(), { mView->string("_ok") }, false, 0);
                    return;
                }
                if (!mReview && !confirm(raceQuestion()))
                    return;
                releasePreview();
                const auto windows = Environment::get().getWindowManager();
                if (mReview)
                    playerState(world().getPlayer()).reviewCompleted();
                else
                {
                    mData.commit(world());
                    // The inventory owns a separate skeleton, created before
                    // the player chose a race. Changing parts alone leaves
                    // beast tails attached to the original humanoid rig.
                    windows->getInventoryWindow()->rebuildAvatar();
                }
                windows->popGuiMode();
            }

            void choose(bool hair, int step)
            {
                auto& list = hair ? mData.mHair : mData.mEyes;
                auto& face = mData.mDraft.mFace;
                auto& key = hair ? face.mHair : face.mEyes;
                const int count = static_cast<int>(list.size()) + (hair ? 1 : 0);
                if (count < 2)
                    return;
                const auto index = std::ranges::find(list, key, &RaceChoice::mId) - list.begin();
                const auto next = (index + step + count) % count;
                edit([&] { key = next == static_cast<int>(list.size()) ? ESM::FormKey{} : list[next].mId; });
            }

            void hairOptions()
            {
                auto& face = mData.mDraft.mFace;
                const auto it = std::ranges::find(mData.mHair, face.mHair, &RaceChoice::mId);
                const bool hair = it != mData.mHair.end();
                const bool colour = hair && !it->mFixedColour;
                toggle(mView->string("_style"), hair ? it->mName : mView->string("_bald"),
                    [this](int step) { choose(true, step); }, !mData.mHair.empty());
                const auto& palette = mData.mColours;
                const auto match = std::ranges::find(palette, face.mHairColour, &HairColour::mRgb);
                std::string value;
                if (colour)
                    value = match == palette.end() ? recordWord(mView->string("_customclass"), "Custom") : match->mName;
                const int index = static_cast<int>(match - palette.begin());
                toggle(mColour, std::move(value), [this, index](int step) {
                    const int size = static_cast<int>(mData.mColours.size());
                    const int next = index == size ? (step > 0 ? 0 : size - 1) : (index + step + size) % size;
                    edit([&] { mData.mDraft.mFace.mHairColour = mData.mColours[next].mRgb; });
                }, colour && !palette.empty());
                constexpr std::array channels{ "_red", "_green", "_blue" };
                for (std::size_t i = 0; i < channels.size(); ++i)
                    slider(mView->string(channels[i]), face.mHairColour[i] / 255.f, [this, i](float v) {
                        mData.mDraft.mFace.mHairColour[i] = static_cast<std::uint8_t>(std::lround(v * 255.f));
                    }, colour);
                slider(mView->string("_length"), face.mHairLength,
                    [this](float v) { mData.mDraft.mFace.mHairLength = v; }, hair);
            }

            void faceOptions()
            {
                const RecordLabels words{ world().getStore() };
                if (!mShape.empty())
                {
                    auto label = words.reply(0x14ac4, "Shape");
                    button(label.empty() ? mFace : std::move(label), [this] { show(Page::Shape); });
                }
                if (!mTone.empty())
                {
                    auto label = words.reply(0x1356d, "Tone");
                    button(label.empty() ? mView->string("_complexion") : std::move(label), [this] { show(Page::Tone); });
                }
                button(mView->string("_random"), [this] {
                    if (confirm(mView->string("_random") + " " + Misc::StringUtils::lowerCase(mFace) + "?"))
                        edit([this] { mData.randomize(world()); });
                });
                button(mView->string("_reset"), [this] {
                    if (!confirm(mView->string("_reset") + " " + Misc::StringUtils::lowerCase(mFace) + "?"))
                        return;
                    edit([this] {
                        auto& face = mData.mDraft.mFace;
                        face.mShape = mOriginal.mFace.mShape;
                        face.mAsymmetry = mOriginal.mFace.mAsymmetry;
                        face.mTexture = mOriginal.mFace.mTexture;
                        if (mData.mDraft.mFemale != mOriginal.mFemale)
                            mData.flipGender(mControls);
                    });
                });
            }

            void sections(bool tone)
            {
                const auto& groups = tone ? mTone : mShape;
                for (std::size_t i = 0; i < groups.size(); ++i)
                    button(std::string(groups[i].mName), [this, tone, i] {
                        mSection = i;
                        show(tone ? Page::ToneControls : Page::ShapeControls);
                    });
            }

            void axisSlider(std::string label, FaceAxis axis)
            {
                slider(std::move(label), 0.5f + mData.value(axis.mGroup, *axis.mControl) / 6.f, [this, axis](float v) {
                    mData.setValue(axis.mGroup, *axis.mControl, (v - 0.5f) * 6.f);
                });
            }

            void populate()
            {
                mEntries.clear();
                if (mPage == Page::Hair)
                    return hairOptions();
                if (mPage == Page::Face)
                    return faceOptions();
                if (mPage == Page::Shape || mPage == Page::Tone)
                    return sections(mPage == Page::Tone);
                if (mPage == Page::ShapeControls || mPage == Page::ToneControls)
                {
                    const auto& section = (mPage == Page::ShapeControls ? mShape : mTone).at(mSection);
                    for (const auto axis : section.mAxes)
                        axisSlider(axis.mControl->mName, axis);
                    return;
                }
                if (mPage == Page::Race)
                    return raceOptions();
                if (mReview)
                {
                    button(mView->string("_name") + " " + mData.mDraft.mName, [this] { rename(); });
                    constexpr std::array labels{ "_race", "_birthsign", "_class" };
                    constexpr std::array modes{ GM_Race, GM_Birth, GM_ClassPick };
                    const auto identity = characterIdentity(world());
                    for (std::size_t i = 0; i < identity.size(); ++i)
                    {
                        const auto& name = identity[i].mName;
                        auto value = name.empty() ? mView->string("_none") : name;
                        button(mView->string(labels[i]) + "  " + value, [mode = modes[i]] {
                            Environment::get().getWindowManager()->pushGuiMode(mode);
                        });
                    }
                    button(mView->string("_skills"), [this] {
                        std::string text;
                        for (const auto& skill : characterSkills(world()))
                            if (skill.mMajor)
                                text += skill.mName + "  " + std::to_string(skill.mValue) + "\n";
                        if (!text.empty())
                            Environment::get().getWindowManager()->interactiveMessageBox(
                                text, { mView->string("_ok") }, false, 0);
                    });
                    return;
                }
                button(mData.mDraft.mRace->mFullName, [this] { show(Page::Race); }, mView->string("_race"));
                button(mFace, [this] { show(Page::Face); });
                const auto hair = std::ranges::find(mData.mHair, mData.mDraft.mFace.mHair, &RaceChoice::mId);
                button(hair == mData.mHair.end() ? mView->string("_bald") : hair->mName,
                    [this] { show(Page::Hair); }, mView->string("_hair"));
                const auto eye = std::ranges::find(mData.mEyes, mData.mDraft.mFace.mEyes, &RaceChoice::mId);
                toggle(mView->string("_eyes"), eye == mData.mEyes.end() ? mView->string("_none") : eye->mName,
                    [this](int step) { choose(false, step); }, mData.mEyes.size() > 1);
                if (!mControls.mAge.mShapeWeights.empty())
                    slider(mView->string("_age"), (mData.age(mControls.mAge) - 18.f) / 62.f,
                        [this](float v) { mData.setAge(mControls, 18.f + v * 62.f); });
                const auto& tones = mControls.mGroups[2];
                const auto shade = std::ranges::find(tones, "Skin Shade Dark / Light", &ESM4::FaceGenControl::mName);
                if (shade != tones.end())
                    axisSlider(mView->string("_complexion"), { 2, &*shade });
            }

            void raceOptions()
            {
                toggle(mView->string("_gender"), mData.genderName(), [this](int step) {
                    edit([&] {
                        mData.select(world(), step, true);
                        mData.flipGender(mControls);
                    });
                });
                toggle(mView->string("_race"), mData.mDraft.mRace->mFullName, [this](int step) {
                    edit([&] { mData.select(world(), step, false); });
                });
                mEntries.push_back({ Kind::Description, {}, mData.mDraft.mRace->mDesc, 0,
                    [this](int) {
                        Environment::get().getWindowManager()->interactiveMessageBox(mData.description(world()),
                            { mView->string("_ok") }, false, 0);
                    }, {} });
            }

            int count() const { return static_cast<int>(mEntries.size()); }
            int last() const { return std::max(0, count() - Rows); }

            static std::string tile(Kind kind, int slot)
            {
                if (kind == Kind::Description)
                    return "race_description";
                constexpr std::array names{ "action", "option", "bar" };
                return names[static_cast<int>(kind)] + std::to_string(slot);
            }

            void highlight(int slot)
            {
                if (mTop + slot < count())
                    mSelected = mTop + slot;
            }

            void focus(int index)
            {
                mSelected = std::clamp(index, -1, count());
                if (mSelected < 0 || mSelected == count())
                {
                    setFocus(mSelected < 0 ? "race_name" : "race_button_done");
                    return;
                }
                mTop = std::clamp(mTop, mSelected - Rows + 1, mSelected);
                redraw();
                setFocus(tile(mEntries[mSelected].mKind, mSelected - mTop));
            }

            void show(Page page)
            {
                mPage = page;
                mTop = 0;
                populate();
                focus(0);
            }

            void activate(int index, int step = 1)
            {
                if (index < 0)
                    return rename();
                if (index >= count())
                    return accept();
                mSelected = index;
                const auto entry = mEntries[index];
                if (entry.mClick)
                    entry.mClick(step);
                else if (entry.mSlide)
                    edit([&] { entry.mSlide(std::clamp(entry.mPosition + 0.025f * step, 0.f, 1.f)); });
            }

            void scroll(int step) override
            {
                mTop = std::clamp(mTop + step, 0, last());
                mSelected = std::clamp(mSelected, mTop, std::min(count() - 1, mTop + Rows - 1));
                redraw();
            }

            void scrollTo(int y)
            {
                const auto bar = mView->bounds("race_scroll_bar");
                scroll(std::lround(last() * static_cast<float>(y - bar.top) / std::max(1, bar.height)) - mTop);
            }

            void slide(int slot, int x, bool dragging)
            {
                const int index = mTop + slot;
                if (index >= count() || !mEntries[index].mSlide)
                    return;
                const auto name = tile(Kind::Slider, slot);
                const auto bar = mView->bounds(name + "/race_template_slider_bar");
                const auto thumb = mView->bounds(name + "/horizontal_scroll_marker").width;
                const float value = static_cast<float>(x - bar.left - thumb / 2) / std::max(1, bar.width - thumb);
                if (mDrag != index)
                    save();
                mDrag = dragging ? index : -1;
                mSelected = index;
                mEntries[index].mSlide(std::clamp(value, 0.f, 1.f));
                changed();
            }

            void drag(MyGUI::Widget* sender, int x, int y) override
            {
                if (sender == mView->button("race_scroll_bar")
                    || sender == mView->button("race_scroll_bar/vertical_scroll_marker"))
                    return scrollTo(y);
                for (int i = 0; i < Rows; ++i)
                    for (auto* suffix : { "/race_template_slider_bar", "/horizontal_scroll_marker",
                             "/horizontal_scroll_leftside", "/horizontal_scroll_rightside" })
                        if (sender == mView->button(tile(Kind::Slider, i) + suffix))
                            return slide(i, x, true);
            }

            void beginDrag(MyGUI::Widget*, int, int, MyGUI::MouseButton) { mDrag = -1; }

            void bindRow(int i)
            {
                const auto hover = [this, i] { highlight(i); };
                const auto inc = [this, i] { activate(mTop + i); };
                const auto dec = [this, i] { activate(mTop + i, -1); };
                const auto action = tile(Kind::Button, i);
                const auto option = tile(Kind::Toggle, i);
                const auto bar = tile(Kind::Slider, i);
                mView->instantiate("race_template_button", "pane", action);
                mView->instantiate("race_template_toggle", "pane", option);
                mView->instantiate("race_template_slider", "pane", bar);
                bind(action, inc, hover);
                bind(option, inc, hover);
                bind(option + "/race_template_toggle_left", dec, hover);
                bind(option + "/race_template_toggle_right", inc, hover);
                const auto move = [this, i] { slide(i, MyGUI::InputManager::getInstance().getMousePosition().left, false); };
                bind(bar, move, hover);
                for (auto* suffix : { "/race_template_slider_bar", "/horizontal_scroll_marker",
                         "/horizontal_scroll_leftside", "/horizontal_scroll_rightside" })
                    if (auto* widget = bind(bar + suffix, move, hover))
                        widget->eventMouseButtonPressed += MyGUI::newDelegate(this, &RacePage::beginDrag);
                bind(bar + "/horizontal_scroll_left", dec, hover);
                bind(bar + "/horizontal_scroll_right", inc, hover);
            }

        public:
            RacePage(MyGUI::Widget& parent, MenuFactory menus, bool review)
                : Panel(parent, menus, "menus/chargen/race_sex_menu.xml")
                , mReview(review)
                , mNameField(createTextField(*mHost))
                , mImage(mHost->createWidget<MyGUI::ImageBox>(MyGUI::WidgetStyle::Overlapped,
                    "ImageBox", {}, MyGUI::Align::Default))
            {
                mNameField->setVisible(false);
                mNameField->eventEditSelectAccept += MyGUI::newDelegate(this, &RacePage::nameEntered);
                mNameField->eventEditTextChange += MyGUI::newDelegate(this, &RacePage::nameChanged);
                mNameField->eventKeyButtonPressed += MyGUI::newDelegate(this, &RacePage::nameKey);
                mImage->eventMouseButtonPressed += MyGUI::newDelegate(this, &RacePage::startRotate);
                mImage->eventMouseDrag += MyGUI::newDelegate(this, &RacePage::turn);
                mView->instantiate("race_template_pane", "race_window", "pane");
                mView->instantiate("race_template_text", "pane", "race_description");
                bind("race_description", [this] { activate(2); }, [this] { highlight(2); });
                bind("race_background", {});
                bind("race_name", [this] { editName(); }, [this] { mSelected = -1; });
                bind("race_button_done", [this] { accept(); }, [this] { mSelected = count(); });
                bind("race_scroll_bar", [this] { scrollTo(MyGUI::InputManager::getInstance().getMousePosition().top); });
                bind("race_scroll_bar/vertical_scroll_top", [this] { scroll(-1); });
                bind("race_scroll_bar/vertical_scroll_bottom", [this] { scroll(1); });
                bind("race_scroll_bar/vertical_scroll_marker", {});
                for (int i = 0; i < Rows; ++i)
                    bindRow(i);
                if (auto stream = menus.mVfs->find(VFS::Path::NormalizedView("facegen/si.ctl")))
                    mControls = ESM4::loadFaceGenControls(*stream);
                mFace = mView->string("_complexion");
                mColour = mView->string("_hair");
                const RecordLabels words{ *Environment::get().getESMStore() };
                mNamePrompt = mView->string("_name");
                const auto enter = words.reply(0x2c6d8, "enter");
                const auto character = words.hint(0xcb620, "character");
                const auto name = recordWord(mNamePrompt, "name");
                if (!enter.empty() && !character.empty() && !name.empty())
                    mNamePrompt = enter + " " + Misc::StringUtils::lowerCase(character + " " + name) + ".";
                if (const auto label = words.reply(0x48969, "Color"); !label.empty() && mColour.ends_with(':'))
                    mColour.insert(mColour.size() - 1, " " + label);
                mShape = faceSections(mControls, false);
                mTone = faceSections(mControls, true);
                if (!mShape.empty() && mShape.front().mName == "Face")
                    mFace = mShape.front().mName;
            }

            ~RacePage() override { releasePreview(); }

            void start()
            {
                mData.start(world());
                if (!mReview && !playerState(world().getPlayer()).appearance())
                    mData.mDraft.mName.clear();
                mOriginal = mData.mDraft;
                mHistory.clear();
                mAngle = 0;
                mDrag = -1;
                mDirty = true;
                // Start with the first action available to the controller.
                // Leave the highlight clear until actual input arrives.
                mPage = Page::Main;
                mSelected = 0;
                mTop = 0;
                populate();
                redraw();
            }

            void open() override
            {
                if (mReview)
                    start();
                // Face the player from the front while rendering the
                // portrait. Leave player rotation and the saved view alone.
                if (!mReview && !mPreviousYaw)
                {
                    if (auto* camera = world().getCamera())
                    {
                        mPreviousYaw = camera->getExtraYaw();
                        camera->setExtraYaw(*mPreviousYaw + std::numbers::pi_v<float>);
                    }
                }
                Panel::open();
            }

            void clear() override
            {
                restoreView();
                finishName(false);
                releasePreview();
                mEntries.clear();
                mHistory.clear();
                mData = {};
                mOriginal = {};
                mDirty = false;
            }

            void close() override
            {
                restoreView();
                finishName(false);
                if (mName)
                    mName->setVisible(false);
                if (mReview)
                    releasePreview();
                Panel::close();
            }

            void update(float) override
            {
                // Camera scripts clear the transient look offsets each
                // frame. Project the reversed view through the centre of
                // the portrait area to allow for the left-hand panel.
                if (mPreviousYaw && mHost->getInheritedVisible())
                {
                    auto* camera = world().getCamera();
                    auto* viewer = world().getRuntimeViewer();
                    if (camera && viewer && viewer->getCamera())
                    {
                        const auto focal = viewer->getCamera()->getProjectionMatrix()(0, 0) * mHost->getWidth();
                        const float angle = std::atan2(mView->bounds("race_background").right(), focal);
                        camera->setExtraYaw(*mPreviousYaw + std::numbers::pi_v<float> + angle);
                    }
                }
                if (mEditing && MyGUI::InputManager::getInstance().getKeyFocusWidget() != mNameField)
                    finishName(true);
                if (mDirty && mHost->getInheritedVisible())
                    rebuildPreview();
            }

            void redraw() override
            {
                if (mEntries.empty())
                    return Panel::redraw();
                if (mEditing)
                {
                    // Keep the XML tile measured so its selection frame
                    // follows the typed name while the edit box owns the caret.
                    mView->set("race_name", "string", mNameField->getOnlyText().asUTF8());
                    mView->set("race_name", "alpha", 0);
                    mView->set("race_name_marker", "alpha", 255);
                }
                else
                    mView->set("race_name", "string", mData.mDraft.mName.empty() ? mNamePrompt : mData.mDraft.mName);
                mView->set("race_button_done", "user0", mView->string(mPage == Page::Main ? "_done" : "_return"));
                mView->set("RaceSexMenu", "user1", count());
                mTop = std::clamp(mTop, 0, last());
                mView->set("race_scroll_bar", "user2", last());
                mView->set("race_scroll_bar", "user5", mTop);
                mView->set("race_scroll_bar", "user7", mTop);
                mView->set("race_scroll_bar", "visible", last() > 0 ? 2 : 1);
                mView->set("pane", "width", last() ? 460 : 500);
                mView->set("race_description", "visible", mPage == Page::Race ? 2 : 1);
                for (int i = 0; i < Rows; ++i)
                {
                    const int index = mTop + i;
                    for (const auto kind : { Kind::Button, Kind::Toggle, Kind::Slider })
                        mView->set(tile(kind, i), "visible", index < count() && mEntries[index].mKind == kind ? 2 : 1);
                    if (index >= count())
                        continue;
                    const auto& entry = mEntries[index];
                    const auto name = tile(entry.mKind, i);
                    mView->set(name, "listindex", index);
                    mView->set(name, "user2", entry.mLabel);
                    if (entry.mKind == Kind::Toggle || entry.mKind == Kind::Slider)
                        mView->set(name, "user13", entry.mClick || entry.mSlide ? 2 : 1);
                    if (entry.mKind != Kind::Slider)
                        mView->set(name, "user6", entry.mValue);
                    else
                    {
                        const auto bar = name + "/race_template_slider_bar";
                        mView->set(bar, "user5", entry.mPosition);
                        mView->set(bar, "user7", entry.mPosition);
                        mView->set(name + "/horizontal_scroll_marker", "_value_scrolled_to", entry.mPosition);
                    }
                }
                Panel::redraw();
                const auto size = mHost->getSize();
                if (mEditing)
                {
                    const auto marker = mView->bounds("race_name_marker");
                    const auto width = static_cast<int>(std::round(mView->number("race_name", "wrapwidth") * mView->scale()));
                    mNameField->setCoord(marker.left + (marker.width - width) / 2, marker.top, width, marker.height);
                    styleTextField(*mNameField, *mView, "race_name");
                }
                placePreview();
                if (mName)
                    mName->onResChange(size.width, size.height);
            }

            bool key(MyGUI::KeyCode key, bool repeat) override
            {
                using Key = MyGUI::KeyCode;
                if (key == Key::ArrowDown || key == Key::ArrowUp)
                    focus(mSelected + (key == Key::ArrowDown ? 1 : -1));
                else if (key == Key::PageDown || key == Key::PageUp)
                    focus(std::clamp(mSelected + (key == Key::PageDown ? Rows : -Rows), 0, count() - 1));
                else if (key == Key::Home || key == Key::End)
                    focus(key == Key::Home ? 0 : count() - 1);
                else if (key == Key::ArrowLeft || key == Key::ArrowRight)
                {
                    if (mSelected >= 0 && mSelected < count()
                        && (mEntries[mSelected].mKind == Kind::Toggle || mEntries[mSelected].mKind == Kind::Slider))
                        activate(mSelected, key == Key::ArrowLeft ? -1 : 1);
                }
                else if (key == Key::Return || key == Key::Space || key == Key::NumpadEnter)
                {
                    if (!repeat)
                    {
                        if (mSelected < 0)
                            editName();
                        else
                            activate(mSelected);
                    }
                }
                else if (key == Key::N && !repeat)
                    rename();
                else if (key == Key::Z && !repeat)
                    undo();
                else if (key == Key::Tab && !repeat)
                    focus(mSelected == count() ? -1 : count());
                else if (key == Key::Backspace && mPage != Page::Main && !repeat)
                    accept();
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                using Key = MyGUI::KeyCode;
                if (mEditing)
                {
                    finishName(button != SDL_CONTROLLER_BUTTON_B);
                    focus(-1);
                    if (button == SDL_CONTROLLER_BUTTON_Y)
                        rename();
                    return true;
                }
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(Key::ArrowUp, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(Key::ArrowDown, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: rotate(-0.25f); return true;
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: rotate(0.25f); return true;
                    case SDL_CONTROLLER_BUTTON_A: activate(mSelected); return true;
                    case SDL_CONTROLLER_BUTTON_B: accept(); return true;
                    case SDL_CONTROLLER_BUTTON_X: undo(); return true;
                    case SDL_CONTROLLER_BUTTON_Y: rename(); return true;
                    default: return false;
                }
            }
        };

        class RaceWindow final : public ModeWindow
        {
            const bool mReview;
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<RacePage>(*mMainWidget, mMenus, mReview);
            }

        public:
            RaceWindow(MenuFactory menus, bool review)
                : ModeWindow(menus)
                , mReview(review)
            {
                // The sheet has direct navigation. A must activate its
                // selection even when a mouse cursor is still visible.
                mDisableGamepadCursor = true;
            }

            bool exit() override { return false; }
            void setPtr(const MWWorld::Ptr&) override
            {
                if (!mReview)
                    static_cast<RacePage&>(*mPanel).start();
            }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createRaceWindow(MWGui::MenuFactory menus, bool review)
    {
        return std::make_unique<RaceWindow>(menus, review);
    }
}

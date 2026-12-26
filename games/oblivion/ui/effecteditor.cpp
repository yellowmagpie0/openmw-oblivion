#include "effecteditor.hpp"

#include "characterdata.hpp"

#include <games/oblivion/world/game.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/vfs/manager.hpp>

#include <MyGUI_InputManager.h>

#include <algorithm>
#include <cmath>

namespace Oblivion::Ui
{
    namespace
    {
        using Effect = ESM4::SpellEffect;
        using Kind = ESM4::AltarKind;
        using Design = ESM4::MagicDesign;
        using Key = MyGUI::KeyCode;

        // The stock desktop archive lists these labels in tab order in the
        // magic menu's type trait. A localized strings.xml can supply them directly.
        std::array<std::string, 3> rangeLabels(const MWGui::MenuFactory& menus, MWGui::MenuView& view)
        {
            std::array<std::string, 3> result{ view.string("_self"), view.string("_touch"), view.string("_target") };
            auto stream = menus.mVfs->get(VFS::Path::Normalized("menus/main/magic_menu.xml"));
            std::string line;
            while (std::getline(*stream, line))
            {
                const auto marker = line.find("type (");
                if (marker == std::string::npos || line.find("user9") == std::string::npos)
                    continue;
                std::size_t from = marker + 6;
                for (int i = 2; i >= 0; --i)
                {
                    const auto to = line.find(',', from);
                    if (to == std::string::npos)
                        break;
                    if (result[i].empty())
                    {
                        result[i] = line.substr(from, to - from);
                        Misc::StringUtils::trim(result[i]);
                        if (!result[i].empty() && result[i][0] >= 'a' && result[i][0] <= 'z')
                            result[i][0] -= 'a' - 'A';
                    }
                    from = to + 1;
                }
                break;
            }
            return result;
        }

        class EditorPage final : public Panel
        {
            enum Field { Attribute, Skill, Range, Magnitude, Area, Duration, Count };
            const std::array<std::string, Count> mFields{ "effset_attribute", "effset_skill", "effset_range",
                "effset_magnitude", "effset_area", "effset_duration" };
            const std::array<std::string, 3> mRanges;
            std::vector<CharacterSkill> mSkills;
            Design mDesign;
            Effect mEffect;
            Kind mKind{};
            bool mEditing = false;
            int mGold = 0;
            int mSelected = 0;
            EffectEditor::Quote mQuote;
            EffectEditor::Apply mFinish;

            bool enabled(int i) const
            {
                switch (i)
                {
                    case Attribute: return mDesign.mFlags & Design::UseAttribute;
                    case Skill: return mDesign.mFlags & Design::UseSkill;
                    case Range: return mKind == Kind::Spell;
                    case Magnitude: return mKind != Kind::Apparel && !(mDesign.mFlags & ESM4::EffectProfile::NoMagnitude);
                    case Area: return mKind != Kind::Apparel && mEffect.mRange != Effect::Self
                            && !(mDesign.mFlags & ESM4::EffectProfile::NoArea);
                    case Duration: return mKind != Kind::Apparel && !(mDesign.mFlags & ESM4::EffectProfile::NoDuration);
                    default: return false;
                }
            }

            void move(int delta)
            {
                for (int i = 0; i < Count; ++i)
                {
                    mSelected = (mSelected + delta + Count) % Count;
                    if (enabled(mSelected))
                    {
                        setFocus(mFields[mSelected] + "_layout");
                        break;
                    }
                }
            }

            int maximum(int i) const { return i == Duration ? 120 : 100; }
            int minimum(int i) const { return i == Area ? 0 : 1; }
            unsigned& number(int i)
            {
                return i == Magnitude ? mEffect.mMagnitude : i == Area ? mEffect.mArea : mEffect.mDuration;
            }

            void change(int i, int delta)
            {
                if (!enabled(i))
                    return;
                mSelected = i;
                if (i == Range)
                {
                    for (int n = 0; n < 3; ++n)
                    {
                        mEffect.mRange = (static_cast<int>(mEffect.mRange) + (delta > 0 ? 1 : 2)) % 3;
                        if (mDesign.allowsRange(mKind, mEffect.mRange))
                            break;
                    }
                    if (mEffect.mRange == Effect::Self)
                        mEffect.mArea = 0;
                }
                else if (i == Attribute || i == Skill)
                {
                    const int start = i == Skill ? int(ESM4::AV::Armorer) : int(ESM4::AV::Strength);
                    const int count = i == Skill ? int(ESM4::AV::SkillCount) : 8;
                    const int index = static_cast<int>(mEffect.mActorValue) - start;
                    mEffect.mActorValue = start + (index + count + (delta > 0 ? 1 : -1)) % count;
                }
                else
                    number(i) = std::clamp(static_cast<int>(number(i)) + delta, minimum(i), maximum(i));
                redraw();
            }

            void slide(int i, int x)
            {
                const auto name = mFields[i] + "_scroll";
                const auto bar = mView->bounds(name);
                const auto thumb = mView->bounds(name + "/horizontal_scroll_marker").width;
                const auto ratio = std::clamp(double(x - bar.left - thumb / 2) / std::max(1, bar.width - thumb), 0., 1.);
                const int value = minimum(i) + static_cast<int>(std::round(ratio * (maximum(i) - minimum(i))));
                change(i, value - static_cast<int>(number(i)));
            }

            void drag(MyGUI::Widget* sender, int x, int) override
            {
                for (int i = Magnitude; i < Count; ++i)
                    for (const auto* suffix : { "", "/horizontal_scroll_marker", "/horizontal_scroll_leftside",
                             "/horizontal_scroll_rightside" })
                        if (sender == mView->button(mFields[i] + "_scroll" + suffix))
                        {
                            slide(i, x);
                            return;
                        }
            }

            void scroll(int delta) override { change(mSelected, -delta); }

            void accept()
            {
                if (mQuote && mQuote(mEffect))
                    mFinish(mEffect);
            }

            void erase()
            {
                if (mEditing)
                    mFinish({});
            }

        public:
            EditorPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, EffectEditor::Apply finish, Command cancel)
                : Panel(parent, menus, "menus/dialog/enchantmentsetting_menu.xml")
                , mRanges(rangeLabels(menus, *mView))
                , mFinish(std::move(finish))
            {
                bind("effset_background", {});
                for (int i = 0; i < Count; ++i)
                {
                    const auto& field = mFields[i];
                    const auto hover = [this, i] { mSelected = i; };
                    bind(field + "_layout", [this, i] { change(i, 1); }, hover);
                    if (i < Magnitude)
                        continue;
                    const auto slider = field + "_scroll";
                    for (const auto* suffix : { "", "/horizontal_scroll_marker", "/horizontal_scroll_leftside",
                             "/horizontal_scroll_rightside" })
                        bind(slider + suffix, [this, i] { slide(i, MyGUI::InputManager::getInstance().getMousePosition().left); }, hover);
                    bind(slider + "/horizontal_scroll_left", [this, i] { change(i, -1); }, hover);
                    bind(slider + "/horizontal_scroll_right", [this, i] { change(i, 1); }, hover);
                }
                bind("effset_button_ok", [this] { accept(); });
                bind("effset_button_cancel", std::move(cancel));
                bind("effset_button_delete", [this] { erase(); });
            }

            void prepare(const Design& design, Effect effect, Kind kind, std::string name, std::string icon,
                bool editing, int gold, EffectEditor::Quote quote)
            {
                mDesign = design;
                mEffect = effect;
                mKind = kind;
                mEditing = editing;
                mGold = gold;
                mQuote = std::move(quote);
                mSelected = -1;
                mView->set("effset_icon", "filename", std::move(icon));
                mView->set("effset_icon", "zoom", -1);
                mView->set("effset_name", "string", std::move(name));
                if (enabled(Skill))
                    mSkills = characterSkills(static_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld()));
            }

            void clear() override { mQuote = {}; }

            void open() override
            {
                Panel::open();
                move(1);
                if (!enabled(mSelected))
                    setFocus("effset_button_ok");
            }

            void redraw() override
            {
                if (!mQuote)
                    return;
                for (int i = 0; i < Count; ++i)
                {
                    const auto& field = mFields[i];
                    mView->set(field + "_layout", "visible", enabled(i) ? 2 : 1);
                    mView->set(field + "_layout", "target", enabled(i) ? 2 : 1);
                    if (i < Magnitude)
                        continue;
                    const auto slider = field + "_scroll";
                    mView->set(slider, "visible", enabled(i) ? 2 : 1);
                    mView->set(slider, "target", enabled(i) ? 2 : 1);
                    mView->set(slider, "user1", minimum(i));
                    mView->set(slider, "user2", maximum(i));
                    mView->set(slider, "user5", number(i));
                    mView->set(slider, "user7", number(i));
                    mView->set(slider, "user13", 2);
                    mView->set(slider + "/horizontal_scroll_marker", "_value_scrolled_to", number(i));
                }
                constexpr std::array attributes{ "_strength", "_intelligence", "_willpower", "_agility",
                    "_speed", "_endurance", "_personality", "_luck" };
                if (enabled(Attribute))
                    mView->set("effset_attribute_layout", "user0", mView->string(attributes.at(mEffect.mActorValue)));
                if (enabled(Skill))
                    for (const auto& skill : mSkills)
                        if (skill.mId == mEffect.mActorValue)
                            mView->set("effset_skill_layout", "user0", skill.mName);
                mView->set("effset_range_layout", "user0", mRanges.at(mEffect.mRange));
                mView->set("effset_magnitude_layout", "user2", mView->string("_magnitude"));
                mView->set("effset_area_layout", "user0", std::to_string(mEffect.mArea));
                const auto quote = mQuote(mEffect);
                const auto& menu = "effectsettingmenu";
                mView->set(menu, "user1", quote ? quote->mCost : 0);
                mView->set(menu, "user2", quote ? quote->mGold : 0);
                mView->set(menu, "user3", quote && mKind == Kind::Weapon ? quote->mUses : -1);
                mView->set(menu, "user4", !quote || !quote->mAffordableCharge ? 2 : 1);
                mView->set(menu, "user5", !quote || quote->mGold > mGold ? 2 : 1);
                mView->set(menu, "user9", mGold);
                mView->set("effset_button_ok", "user1", quote ? 2 : 1);
                mView->set("effset_button_ok", "target", quote ? 2 : 1);
                mView->set("effset_button_delete", "user1", mEditing ? 2 : 1);
                mView->set("effset_button_delete", "target", mEditing ? 2 : 1);
                Panel::redraw();
            }

            bool key(Key key, bool repeat) override
            {
                if (key == Key::ArrowUp || key == Key::ArrowDown || key == Key::Tab)
                    move(key == Key::ArrowUp ? -1 : 1);
                else if (key == Key::ArrowLeft || key == Key::ArrowRight)
                    change(mSelected, key == Key::ArrowLeft ? -1 : 1);
                else if (key == Key::PageUp || key == Key::PageDown || key == Key::Home || key == Key::End)
                    change(mSelected, key == Key::PageUp ? 5 : key == Key::PageDown ? -5 : key == Key::End ? 120 : -120);
                else if (key == Key::Return || key == Key::NumpadEnter || key == Key::Space || key == Key::Delete)
                {
                    if (!repeat)
                        key == Key::Delete ? erase() : accept();
                }
                else
                    return false;
                return true;
            }

            bool controller(int button) override
            {
                switch (button)
                {
                    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(Key::ArrowUp, false);
                    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(Key::ArrowDown, false);
                    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return key(Key::PageDown, false);
                    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return key(Key::PageUp, false);
                    case SDL_CONTROLLER_BUTTON_X:
                    case SDL_CONTROLLER_BUTTON_A: accept(); return true;
                    case SDL_CONTROLLER_BUTTON_Y: erase(); return true;
                    default: return false;
                }
            }
        };
    }

    EffectEditor::EffectEditor(MWGui::MenuFactory menus)
    {
        mPanel = std::make_unique<EditorPage>(*mMainWidget, menus, [this](std::optional<Effect> effect) {
            auto apply = std::exchange(mApply, {});
            setVisible(false);
            if (apply)
                apply(effect);
        }, [this] { setVisible(false); });
    }

    void EffectEditor::show(const Design& design, Effect effect, Kind kind, std::string name, std::string icon,
        bool editing, int gold, Quote quote, Apply apply)
    {
        static_cast<EditorPage&>(*mPanel).prepare(
            design, effect, kind, std::move(name), std::move(icon), editing, gold, std::move(quote));
        mApply = std::move(apply);
        setVisible(true);
    }

    void EffectEditor::onClose()
    {
        mPanel->clear();
        mApply = {};
        PanelDialog::onClose();
    }
}

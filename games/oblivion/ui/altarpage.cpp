#include "altarpage.hpp"

#include "characterdata.hpp"

#include <games/oblivion/world/game.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <MyGUI_InputManager.h>

#include <algorithm>
#include <cmath>

namespace Oblivion::Ui
{
    namespace
    {
        using Key = MyGUI::KeyCode;
        void leave() { MWBase::Environment::get().getWindowManager()->exitCurrentGuiMode(); }

        bool hasSubjects(const ESM4::MagicDesign& design)
        {
            return design.mFlags & (ESM4::MagicDesign::UseSkill | ESM4::MagicDesign::UseAttribute);
        }

        class SpellmakingWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<AltarPage>(*mMainWidget, mMenus, AltarPage::Type::Spell);
            }

        public:
            using ModeWindow::ModeWindow;
            void setPtr(const MWWorld::Ptr&) override
            {
                mPanel->clear();
                mPanel->open();
            }
        };
    }

    MWWorld::World& AltarPage::world()
    {
        return static_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
    }

    AltarPage::AltarPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, Type type)
        : Panel(parent, menus, type == Type::Spell ? "menus/dialog/spellmaking.xml"
              : type == Type::Enchantment ? "menus/dialog/enchantment.xml" : "menus/dialog/sigilstone.xml")
        , mType(type)
        , mPrefix(type == Type::Spell ? "spell_" : type == Type::Enchantment ? "ench_" : "sigil_")
        , mPopup(*mHost, menus)
        , mRows(type == Type::Spell ? 5 : 4)
        , mNameField(*this, mPrefix, [this](std::string name) { mName = std::move(name); })
    {
        bind(mPrefix + "background", {});
        bind(mPrefix + "name_background", [this] { mNameField.begin(mName); });
        for (int column = 0; column < 2; ++column)
        {
            const auto section = mPrefix + (column ? "added_effect" : "known_effect");
            const auto owner = section + (type == Type::Spell ? "s_pane" : type == Type::Sigil ? "_list" : "_pane");
            const auto& bar = mBars[column] = section + (type == Type::Sigil ? "_list_scroll_bar" : "s_scroll_bar");
            auto hover = [this, column] { mColumn = column; };
            bind(owner, {}, hover);
            bind(bar, [this, column] { slide(column, MyGUI::InputManager::getInstance().getMousePosition().top); }, hover);
            bind(bar + "/vertical_scroll_top", [this, column] { mColumn = column; scroll(-1); }, hover);
            bind(bar + "/vertical_scroll_bottom", [this, column] { mColumn = column; scroll(1); }, hover);
            bind(bar + "/vertical_scroll_marker", {}, hover);
            for (int slot = 0; slot < mRows; ++slot)
            {
                const auto tile = row(column, slot);
                if (!mView->instantiate(column ? "added_effect_template" : "known_effect_template", owner, tile))
                    throw std::runtime_error("Missing altar effect list " + owner);
                bind(tile, [this, column, slot] { edit(column, mTop[column] + slot); },
                    [this, column, slot] {
                        mColumn = column;
                        mIndex[column] = mTop[column] + slot;
                    });
            }
        }
        bind(mPrefix + "button_create", [this] { create(); });
        bind(mPrefix + "button_exit", leave);
    }

    int AltarPage::count(int column) const { return static_cast<int>(column ? mEffects.size() : mChoices.size()); }

    std::string AltarPage::row(int column, int slot) const
    {
        return (column ? "applied" : "known") + std::to_string(slot);
    }

    void AltarPage::clear()
    {
        mNameField.reset();
        mName.clear();
        mEffects.clear();
        mChoices.clear();
        mAltar = {};
        mTop = {};
        mIndex = {};
        mColumn = 0;
        mQuote.reset();
    }

    void AltarPage::open()
    {
        mAltar = MWWorld::magicAltar(world());
        populate();
        Panel::open();
    }

    void AltarPage::close()
    {
        mNameField.reset();
        if (mEditor)
            mEditor->setVisible(false);
        if (mNaming)
            mNaming->setVisible(false);
        Panel::close();
    }

    void AltarPage::update(float) { mNameField.update(); }

    bool AltarPage::editable() const { return true; }

    void AltarPage::populate()
    {
        mChoices.clear();
        for (const auto& design : mAltar.mKnown)
        {
            if (!design.allows(mKind))
                continue;
            // The spell list filters already added effects. The weapon
            // altar retains the full list. An effect with selectable skills
            // or attributes can still have other subjects on either altar.
            if (mKind == Kind::Spell && !hasSubjects(design)
                && std::ranges::find(mEffects, design.mCode, &Effect::mId) != mEffects.end())
                continue;
            auto effect = design.initial(mKind, mSoul, mAltar.mSettings);
            // Show the generic record name before the attribute/skill is chosen.
            if (hasSubjects(design))
                effect.mActorValue = 0xffffffffu;
            auto lines = mPopup.describe(std::span(&effect, 1));
            if (!lines.empty())
                mChoices.push_back({ design, std::move(lines.front()) });
        }
        std::ranges::sort(mChoices, [](const Choice& a, const Choice& b) {
            return Misc::StringUtils::ciLess(a.mLine.mName, b.mLine.mName);
        });
    }

    void AltarPage::refresh()
    {
        populate();
        redraw();
    }

    void AltarPage::rename()
    {
        if (!mNaming)
            mNaming = std::make_unique<NameDialog>(mMenus);
        mNaming->show(mView->string(mType == Type::Spell ? "_spellnameenter" : "_nameenchantment"),
            mName, [this](std::string name) { mName = std::move(name); redraw(); });
    }

    void AltarPage::revise(int index, std::optional<Effect> effect)
    {
        if (index < 0 || index > count(1))
            return;
        if (!effect)
        {
            if (index == count(1))
                return;
            mEffects.erase(mEffects.begin() + index);
        }
        else if (index == count(1))
            mEffects.push_back(*effect);
        else
            mEffects[index] = *effect;
        if (mKind == Kind::Apparel)
            mColumn = mEffects.empty() ? 0 : 1;
        mIndex[1] = std::clamp(index, 0, std::max(0, count(1) - 1));
        mTop[1] = std::max(mTop[1], mIndex[1] + 1 - mRows);
        refresh();
    }

    void AltarPage::edit(int column, int index)
    {
        if (index < 0 || index >= count(column) || !editable())
            return;
        mColumn = column;
        mIndex[column] = index;
        // Apparel has a single fixed effect. Selecting it in the right
        // column removes it and restores the applicable effects on the left.
        if (mKind == Kind::Apparel && column)
            return revise(index, {});
        const auto code = column ? mEffects[index].mId : mChoices[index].mDesign.mCode;
        const auto it = std::ranges::find(mAltar.mKnown, code, &ESM4::MagicDesign::mCode);
        if (it == mAltar.mKnown.end())
            return;
        int target = column ? index : count(1);
        if (!column && mKind == Kind::Weapon && !hasSubjects(*it))
            target = static_cast<int>(std::ranges::find(mEffects, code, &Effect::mId) - mEffects.begin());
        const bool editing = target < count(1);
        auto effect = editing ? mEffects[target] : it->initial(mKind, mSoul, mAltar.mSettings);
        if (!editing && mKind != Kind::Apparel)
        {
            if (effect.mMagnitude)
                effect.mMagnitude = 3;
            if (it->allowsRange(mKind, Effect::Touch))
                effect.mRange = Effect::Touch;
        }
        const auto lines = mPopup.describe(std::span(&effect, 1), EffectPopup::Details::Name);
        if (lines.empty())
            return;
        const auto& label = column ? lines.front() : mChoices[index].mLine;
        if (!mEditor)
            mEditor = std::make_unique<EffectEditor>(mMenus);
        mEditor->show(*it, effect, mKind, label.mName, label.mIcon, editing, mAltar.mGold,
            [this, target](const Effect& updated) {
                auto proposed = mEffects;
                if (target == count(1))
                    proposed.push_back(updated);
                else
                    proposed[target] = updated;
                return ESM4::designQuote(mKind, mSoul, mAltar.mKnown, proposed, mAltar.mSettings);
            }, [this, target](std::optional<Effect> updated) { revise(target, updated); });
    }

    void AltarPage::drawList(int column)
    {
        const int size = count(column);
        const auto last = std::max(0, size - mRows);
        const auto& bar = mBars[column];
        auto& top = mTop[column];
        top = std::clamp(top, 0, last);
        mIndex[column] = std::clamp(mIndex[column], top, std::max(top, std::min(size, top + mRows) - 1));
        mView->set(bar, "user2", last);
        mView->set(bar, "user5", top);
        mView->set(bar, "user7", top);
        mView->set(bar, "user8", mRows);
        mView->set(bar, "visible", last ? 2 : 1);
        for (int slot = 0; slot < mRows; ++slot)
        {
            const auto tile = row(column, slot);
            const int index = top + slot;
            mView->set(tile, "visible", index < size ? 2 : 1);
            mView->set(tile, "target", index < size ? 2 : 1);
            mView->set(tile, "listindex", index);
            if (index >= size)
                continue;
            if (column)
            {
                const auto details = mKind == Kind::Weapon ? EffectPopup::Details::Strike : EffectPopup::Details::Spell;
                auto lines = mPopup.describe(std::span(&mEffects[index], 1), details);
                mView->set(tile, "user1", lines.empty() ? "" : lines.front().mIcon);
                mView->set(tile, "user2", lines.empty() ? "" : lines.front().mText);
            }
            else
            {
                const auto& choice = mChoices[index];
                mView->set(tile, "user1", choice.mLine.mIcon);
                mView->set(tile, mType == Type::Spell ? "user3" : "user2", choice.mLine.mName);
            }
        }
    }

    void AltarPage::details()
    {
        mQuote = ESM4::designQuote(mKind, mSoul, mAltar.mKnown, mEffects, mAltar.mSettings);
        mView->set("spellmakingmenu", "user4", mQuote ? mQuote->mCost : 0);
        mView->set("spellmakingmenu", "user5", mQuote ? mQuote->mGold : 0);
        mView->set("spellmakingmenu", "user7", mAltar.mGold);
        std::string required;
        if (mQuote && mQuote->mRank)
            for (const auto& skill : characterSkills(world()))
                if (skill.mId == ESM4::AV::Alteration + mQuote->mSchool)
                    required = skill.mName + " " + mView->string("_skilllevel") + " " + std::to_string(mQuote->mRank * 25);
        mView->set("spellmakingmenu", "user6", required.empty() ? 1 : 2);
        mView->set("spellmakingmenu", "user3", std::move(required));
    }

    void AltarPage::redraw()
    {
        drawList(0);
        drawList(1);
        details();
        if (mName.empty())
            mView->reset(mPrefix + "name_text", "string");
        else
            mView->set(mPrefix + "name_text", "string", mName);
        Panel::redraw();
        mNameField.place();
    }

    bool AltarPage::publish() { return mQuote && MWWorld::makeSpell(world(), mName, mEffects, *mQuote); }

    std::string_view AltarPage::creationError() const
    {
        if (mName.empty())
            return "Interface:NameSpell";
        if (!mQuote)
            return "Interface:AddSpellEffect";
        if (mQuote->mGold > mAltar.mGold)
            return "Interface:NotEnoughGold";
        return {};
    }

    void AltarPage::create()
    {
        mNameField.finish(true);
        Misc::StringUtils::trim(mName);
        if (const auto error = creationError(); !error.empty())
        {
            const auto windows = MWBase::Environment::get().getWindowManager();
            const auto text = windows->getGameSettingString(error, {});
            if (!text.empty())
                windows->interactiveMessageBox(std::string(text), { mView->string("_ok") }, true, 0);
            else if (mName.empty())
                rename();
            return;
        }
        if (publish())
        {
            if (mType != Type::Sigil)
            {
                const auto windows = MWBase::Environment::get().getWindowManager();
                const auto key = mType == Type::Spell ? "Interface:SpellCreated" : "Interface:ItemEnchanted";
                if (const auto message = windows->getGameSettingString(key, {}); !message.empty())
                    windows->messageBox(message);
            }
            clear();
            leave();
            return;
        }
        mAltar = MWWorld::magicAltar(world());
        refresh();
    }

    void AltarPage::focus()
    {
        setFocus(count(mColumn) ? row(mColumn, mIndex[mColumn] - mTop[mColumn]) : mPrefix + "name_background");
    }

    void AltarPage::select(int column, int index)
    {
        mColumn = column;
        auto& cursor = mIndex[column];
        cursor = std::clamp(index, 0, std::max(0, count(column) - 1));
        mTop[column] = std::clamp(mTop[column], std::max(0, cursor + 1 - mRows), cursor);
        redraw();
        focus();
    }

    void AltarPage::scroll(int delta)
    {
        mTop[mColumn] += delta;
        redraw();
    }

    void AltarPage::slide(int column, int y)
    {
        const auto& bar = mBars[column];
        const auto bounds = mView->bounds(bar);
        const int thumb = mView->bounds(bar + "/vertical_scroll_marker").height;
        const double ratio = double(y - bounds.top - thumb / 2) / std::max(1, bounds.height - thumb);
        mTop[column] = static_cast<int>(std::round(ratio * std::max(0, count(column) - mRows)));
        redraw();
    }

    void AltarPage::drag(MyGUI::Widget* sender, int, int y)
    {
        for (int i = 0; i < 2; ++i)
            if (sender == mView->button(mBars[i] + "/vertical_scroll_marker"))
                slide(i, y);
    }

    bool AltarPage::key(Key key, bool repeat)
    {
        if (key == Key::Escape)
            return mNameField.finish(false);
        const int index = mIndex[mColumn];
        if (key == Key::ArrowLeft || key == Key::ArrowRight || key == Key::Tab)
            select(1 - mColumn, mIndex[1 - mColumn]);
        else if (key == Key::ArrowUp || key == Key::ArrowDown)
            select(mColumn, index + (key == Key::ArrowUp ? -1 : 1));
        else if (key == Key::Home || key == Key::End || key == Key::PageUp || key == Key::PageDown)
            select(mColumn, key == Key::Home ? 0 : key == Key::End ? count(mColumn)
                : index + (key == Key::PageUp ? -mRows : mRows));
        else if (key == Key::Return || key == Key::NumpadEnter || key == Key::Space)
        {
            if (!repeat)
                edit(mColumn, index);
        }
        else if (key == Key::Delete && mColumn && editable())
        {
            if (!repeat)
                revise(index, {});
        }
        else if (key == Key::N || key == Key::C || key == Key::X)
        {
            if (!repeat)
                key == Key::N ? rename() : create();
        }
        else
            return false;
        return true;
    }

    bool AltarPage::controller(int button)
    {
        switch (button)
        {
            case SDL_CONTROLLER_BUTTON_A: return key(Key::Return, false);
            case SDL_CONTROLLER_BUTTON_X: return key(Key::C, false);
            case SDL_CONTROLLER_BUTTON_Y: return key(Key::N, false);
            case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return key(Key::ArrowRight, false);
            case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return key(Key::ArrowLeft, false);
            case SDL_CONTROLLER_BUTTON_DPAD_UP: return key(Key::ArrowUp, false);
            case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return key(Key::ArrowDown, false);
            case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return key(Key::PageUp, false);
            case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return key(Key::PageDown, false);
            default: return false;
        }
    }

    std::unique_ptr<MWGui::GameWindow> createSpellmakingWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<SpellmakingWindow>(menus);
    }
}

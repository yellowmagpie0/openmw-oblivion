#include "textentry.hpp"
#include "controllertext.hpp"
#include "modewindow.hpp"
#include "tilemenu.hpp"
#include "tileview.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/ptr.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/misc/strings/algorithm.hpp>

#include <MyGUI_EditBox.h>
#include <MyGUI_FontManager.h>
#include <MyGUI_IFont.h>
#include <MyGUI_InputManager.h>

#include <algorithm>
#include <cmath>

namespace Oblivion::Ui
{
    MyGUI::EditBox* createTextField(MyGUI::Widget& parent)
    {
        auto* edit = parent.createWidget<MyGUI::EditBox>(
            MyGUI::WidgetStyle::Overlapped, "MW_TextBoxEdit", {}, MyGUI::Align::Default);
        edit->setNeedKeyFocus(true);
        edit->setVisibleVScroll(false);
        edit->setEditStatic(false);
        edit->setEditReadOnly(false);
        edit->setMaxTextLength(64);
        edit->setTextAlign(MyGUI::Align::Center);
        return edit;
    }

    void styleTextField(MyGUI::EditBox& edit, const MWGui::MenuView& view, std::string_view name)
    {
        const auto& menu = tiles(view);
        const auto* tile = menu.find(name);
        if (!tile)
            return;
        const auto channel = [&](std::string_view key, float value) { return menu.number(*tile, key, value) / 255.f; };
        edit.setTextColour({ channel("red", 117), channel("green", 59), channel("blue", 33) });
        const auto& font = sMenuFonts[static_cast<int>(std::clamp(view.number(name, "font"), 1.f, 5.f)) - 1];
        const auto* face = MyGUI::FontManager::getInstance().getByName(font);
        edit.setFontName(font);
        edit.setFontHeight(std::max(1, static_cast<int>(std::round(face->getDefaultHeight() * view.scale()))));
    }

    CraftNameField::CraftNameField(Panel& page, const std::string& prefix, std::function<void(std::string)> submit)
        : mPage(page)
        , mBackground(prefix + "name_background")
        , mText(prefix + "name_text")
        , mEdit(createTextField(page.host()))
        , mSubmit(std::move(submit))
    {
        mEdit->setTextAlign(MyGUI::Align::Left | MyGUI::Align::VCenter);
        mEdit->setVisible(false);
        mEdit->eventEditSelectAccept += MyGUI::newDelegate(this, &CraftNameField::entered);
    }

    void CraftNameField::begin(const std::string& value)
    {
        mEdit->setOnlyText(value);
        mEdit->setVisible(true);
        mPage.view().set(mText, "alpha", 0);
        mPage.redraw();
        MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mEdit);
        mEdit->setTextSelection(0, mEdit->getTextLength());
    }

    void CraftNameField::place()
    {
        if (!mEdit->getVisible())
            return;
        const auto& view = mPage.view();
        const auto box = view.bounds(mBackground);
        const int inset = static_cast<int>(std::round(view.number(mText, "x") * view.scale()));
        const int width = static_cast<int>(std::round(view.number(mText, "wrapwidth") * view.scale()));
        mEdit->setCoord(box.left + inset, box.top, std::max(1, std::min(width, box.width - inset)), box.height);
        styleTextField(*mEdit, view, mText);
    }

    void CraftNameField::reset()
    {
        if (!mEdit->getVisible())
            return;
        mEdit->setVisible(false);
        mPage.view().reset(mText, "alpha");
    }

    bool CraftNameField::finish(bool accept)
    {
        if (!mEdit->getVisible())
            return false;
        const bool focused = MyGUI::InputManager::getInstance().getKeyFocusWidget() == mEdit;
        reset();
        if (accept)
        {
            std::string value = mEdit->getOnlyText();
            Misc::StringUtils::trim(value);
            mSubmit(std::move(value));
        }
        mPage.redraw();
        if (focused)
            mPage.setFocus(mBackground);
        return true;
    }

    void CraftNameField::entered(MyGUI::EditBox*)
    {
        MWBase::Environment::get().getWindowManager()->injectKeyRelease(MyGUI::KeyCode::None);
        finish(true);
    }

    void CraftNameField::update()
    {
        if (mEdit->getVisible() && MyGUI::InputManager::getInstance().getKeyFocusWidget() != mEdit)
            finish(true);
    }

    TextEntry::TextEntry(MyGUI::Widget& parent, MWGui::MenuFactory menus, Submit submit, Command cancel)
        : Panel(parent, menus, "menus/dialog/texteditmenu.xml")
        , mEdit(createTextField(*mHost))
        , mSubmit(std::move(submit))
    {
        mEdit->eventEditSelectAccept += MyGUI::newDelegate(this, &TextEntry::accept);
        mEdit->eventEditTextChange += MyGUI::newDelegate(this, &TextEntry::changed);
        bind("textedit_button_ok", [this] { accept(mEdit); });
        mView->set("textedit_button_back", "visible", cancel ? 2 : 1);
        bind("textedit_button_back", std::move(cancel));
    }

    void TextEntry::prepare(std::string prompt, const std::string& value)
    {
        mView->set("TextEditMenu", "user0", std::move(prompt));
        mEdit->setOnlyText(value);
        changed(mEdit);
        if (mHost->getInheritedVisible())
            focus();
    }

    void TextEntry::focus()
    {
        MWBase::Environment::get().getWindowManager()->setKeyFocusWidget(mEdit);
        mEdit->setTextSelection(0, mEdit->getTextLength());
    }

    void TextEntry::open()
    {
        Panel::open();
        focus();
        mFocusPending = true;
    }

    void TextEntry::update(float)
    {
        if (mFocusPending)
        {
            mFocusPending = false;
            focus();
        }
    }

    void TextEntry::redraw()
    {
        Panel::redraw();
        const auto panel = mView->bounds("textedit_background");
        const auto prompt = mView->bounds("textedit_prompt");
        const auto button = mView->bounds("textedit_button_ok");
        const int pad = static_cast<int>(std::round(mView->scale() * 32));
        mEdit->setCoord(panel.left + pad, prompt.bottom(), panel.width - pad * 2, std::max(1, button.top - prompt.bottom()));
        styleTextField(*mEdit, *mView, "textedit_text");
    }

    void TextEntry::changed(MyGUI::EditBox*)
    {
        std::string value = mEdit->getOnlyText();
        Misc::StringUtils::trim(value);
        mView->set("textedit_button_ok", "user1", value.empty() ? 1 : 2);
        redraw();
    }

    void TextEntry::accept(MyGUI::EditBox*)
    {
        std::string value = mEdit->getOnlyText();
        Misc::StringUtils::trim(value);
        if (value.empty())
            return focus();
        MWBase::Environment::get().getWindowManager()->injectKeyRelease(MyGUI::KeyCode::None);
        mSubmit(std::move(value));
    }

    bool TextEntry::controller(int button)
    {
        if (button == SDL_CONTROLLER_BUTTON_A)
        {
            accept(mEdit);
            return true;
        }

        const auto value = mEdit->getOnlyText().asUTF32();
        ControllerText text{ { value.begin(), value.end() }, mEdit->getTextCursor(), 0 };
        if (mEdit->isTextSelection())
        {
            text.mStart = std::min(mEdit->getTextSelectionStart(), mEdit->getTextSelectionEnd());
            text.mLength = mEdit->getTextSelectionLength();
        }
        if (!text.press(button, mEdit->getMaxTextLength()))
            return false;
        if (!std::ranges::equal(text.mText, value))
        {
            mEdit->setOnlyText(MyGUI::UString(MyGUI::UString::utf32string(text.mText.begin(), text.mText.end())));
            changed(mEdit);
        }
        mEdit->setTextCursor(text.mStart + text.mLength);
        mEdit->setTextSelection(text.mStart, text.mStart + text.mLength);
        return true;
    }

    NameDialog::NameDialog(MWGui::MenuFactory menus)
    {
        mPanel = std::make_unique<TextEntry>(*mMainWidget, menus, [this](std::string value) {
            const auto submit = std::move(mSubmit);
            mBack = {};
            setVisible(false);
            submit(std::move(value));
        }, [this] { setVisible(false); });
    }

    void NameDialog::show(std::string prompt, const std::string& value, TextEntry::Submit submit, Panel::Command back)
    {
        mSubmit = std::move(submit);
        mBack = std::move(back);
        static_cast<TextEntry&>(*mPanel).prepare(std::move(prompt), value);
        setVisible(true);
    }

    void NameDialog::onClose()
    {
        mSubmit = {};
        const auto back = std::move(mBack);
        PanelDialog::onClose();
        if (back)
            back();
    }

    namespace
    {
        class PlayerNameWindow final : public ModeWindow
        {
            std::unique_ptr<Panel> makePanel() override
            {
                return std::make_unique<TextEntry>(*mMainWidget, mMenus, [](std::string value) {
                    auto& env = MWBase::Environment::get();
                    env.getMechanicsManager()->setPlayerName(value);
                    env.getWindowManager()->popGuiMode();
                });
            }

        public:
            using ModeWindow::ModeWindow;
            bool exit() override { return false; }

            void setPtr(const MWWorld::Ptr&) override
            {
                const auto player = MWBase::Environment::get().getWorld()->getPlayerPtr();
                static_cast<TextEntry&>(*mPanel).prepare(mPanel->view().string("_name"),
                    player.get<ESM::NPC>()->mBase->mName);
            }
        };
    }

    std::unique_ptr<MWGui::GameWindow> createNameWindow(MWGui::MenuFactory menus)
    {
        return std::make_unique<PlayerNameWindow>(menus);
    }
}

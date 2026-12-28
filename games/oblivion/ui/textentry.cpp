#include "textentry.hpp"
#include "controllertext.hpp"
#include "modewindow.hpp"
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

#include <algorithm>
#include <cmath>

namespace Oblivion::Ui
{
    TextEntry::TextEntry(MyGUI::Widget& parent, MWGui::MenuFactory menus, Submit submit, Command cancel)
        : Panel(parent, menus, "menus/dialog/texteditmenu.xml")
        , mEdit(mHost->createWidget<MyGUI::EditBox>(MyGUI::WidgetStyle::Overlapped,
            "MW_TextBoxEdit", {}, MyGUI::Align::Default))
        , mSubmit(std::move(submit))
    {
        mEdit->setNeedKeyFocus(true);
        mEdit->setVisibleVScroll(false);
        mEdit->setEditStatic(false);
        mEdit->setEditReadOnly(false);
        mEdit->setMaxTextLength(64);
        mEdit->setTextAlign(MyGUI::Align::Center);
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
        const auto channel = [&](std::string_view key) { return mView->number("textedit_text", key) / 255.f; };
        mEdit->setTextColour({ channel("red"), channel("green"), channel("blue") });
        const auto& font = sMenuFonts[static_cast<int>(std::clamp(mView->number("textedit_text", "font"), 1.f, 5.f)) - 1];
        const auto* face = MyGUI::FontManager::getInstance().getByName(font);
        mEdit->setFontName(font);
        mEdit->setFontHeight(std::max(1, static_cast<int>(std::round(face->getDefaultHeight() * mView->scale()))));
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
            setVisible(false);
            submit(std::move(value));
        }, [this] { setVisible(false); });
    }

    void NameDialog::show(std::string prompt, const std::string& value, TextEntry::Submit submit)
    {
        mSubmit = std::move(submit);
        static_cast<TextEntry&>(*mPanel).prepare(std::move(prompt), value);
        setVisible(true);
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

#pragma once

#include "paneldialog.hpp"

namespace MyGUI
{
    class EditBox;
}

namespace Oblivion::Ui
{
    MyGUI::EditBox* createTextField(MyGUI::Widget& parent);
    void styleTextField(MyGUI::EditBox& edit, const MWGui::MenuView& view, std::string_view tile);

    class TextEntry final : public Panel
    {
    public:
        using Submit = std::function<void(std::string)>;
        TextEntry(MyGUI::Widget& parent, MWGui::MenuFactory menus, Submit submit, Command cancel = {});
        void prepare(std::string prompt, const std::string& value);
        void open() override;
        void update(float dt) override;
        void redraw() override;
        bool controller(int button) override;

    private:
        MyGUI::EditBox* mEdit;
        bool mFocusPending = false;
        Submit mSubmit;

        void focus();
        void accept(MyGUI::EditBox*);
        void changed(MyGUI::EditBox*);
    };

    class NameDialog final : public PanelDialog
    {
    public:
        explicit NameDialog(MWGui::MenuFactory menus);
        void show(std::string prompt, const std::string& value, TextEntry::Submit submit);

    private:
        TextEntry::Submit mSubmit;
    };
}

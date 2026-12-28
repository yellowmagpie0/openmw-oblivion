#pragma once

#include "effecteditor.hpp"
#include "effectpopup.hpp"
#include "modewindow.hpp"
#include "textentry.hpp"

#include <games/oblivion/world/magicaltar.hpp>

namespace Oblivion::Ui
{
    class AltarPage : public Panel
    {
    public:
        enum class Type { Spell, Enchantment, Sigil };
        AltarPage(MyGUI::Widget& parent, MWGui::MenuFactory menus, Type type);
        void open() override;
        void clear() override;
        void close() override;
        void update(float dt) override;
        void redraw() override;
        bool key(MyGUI::KeyCode key, bool repeat) override;
        bool controller(int button) override;

    protected:
        using Effect = ESM4::SpellEffect;
        using Kind = ESM4::AltarKind;
        using Quote = ESM4::DesignQuote;
        struct Choice
        {
            ESM4::MagicDesign mDesign;
            EffectLine mLine;
        };

        Type mType;
        Kind mKind = Kind::Spell;
        int mSoul = 0;
        std::string mPrefix;
        std::string mName;
        MWWorld::MagicAltar mAltar;
        std::vector<Choice> mChoices;
        std::vector<Effect> mEffects;
        EffectPopup mPopup;
        std::optional<Quote> mQuote;
        std::array<int, 2> mTop{};
        std::array<int, 2> mIndex{};
        int mColumn = 0;
        static MWWorld::World& world();
        virtual void populate();
        virtual void details();
        virtual std::string_view creationError() const;
        virtual bool publish();
        virtual bool editable() const;
        void refresh();
        void focus();
        void rename();
        void create();
        void scroll(int delta) override;

    private:
        int mRows;
        std::array<std::string, 2> mBars;
        CraftNameField mNameField;
        std::unique_ptr<NameDialog> mNaming;
        std::unique_ptr<EffectEditor> mEditor;
        int count(int column) const;
        std::string row(int column, int slot) const;
        void drawList(int column);
        void edit(int column, int index);
        void revise(int index, std::optional<Effect> effect);
        void select(int column, int index);
        void slide(int column, int y);
        void drag(MyGUI::Widget* sender, int x, int y) override;
    };
}

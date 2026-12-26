#pragma once

#include "panel.hpp"
#include <components/esm/formkey.hpp>
#include <games/oblivion/mechanics/oblivionmagiccaster.hpp>

#include <array>
#include <optional>

namespace MWGui
{
    class SpellWindow;
}

namespace Oblivion::Ui
{
    class ReadiedMagic
    {
        // Price changes with the six schools and Luck. Current resources,
        // silence and power cooldowns are evaluated against the live actor.
        std::array<int, 7> mSkills{};
        std::optional<ESM::FormKey> mSpell;
        std::optional<MWMechanics::PlayerSpellCast> mCast;

    public:
        bool canCast();
    };

    std::unique_ptr<Panel> createMagicPage(MyGUI::Widget& parent, MWGui::MenuFactory menus,
        MWGui::SpellWindow& spells);
}

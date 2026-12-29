#pragma once

#include "tilemenu.hpp"

#include <string>
#include <vector>

namespace Oblivion::Ui
{
    // Both confirmations and interactive messages use message_menu.xml.
    // Each text block reserves one extra button gap, independent of the
    // number of wrapped lines. Start from the XML sizes on every layout.
    inline void layoutMessage(TileMenu& menu, float width, float height, const TileMenu::Measure& measure)
    {
        const auto* body = menu.find("message_text");
        std::vector<const TileMenu::Tile*> buttons;
        while (const auto* button = menu.find("button_" + std::to_string(buttons.size() + 1)))
            buttons.push_back(button);
        if (!body || buttons.size() < 2)
            return menu.layout(width, height, measure);

        menu.reset("message_text", "height");
        for (const auto* button : buttons)
            menu.reset(TileMenu::name(*button), "height");
        menu.layout(width, height, measure);
        const float gap = menu.number(*buttons[1], "y") - menu.number(*buttons[0], "y")
            - menu.number(*buttons[0], "height");
        if (gap <= 0)
            return;
        menu.set("message_text", "height", menu.number(*body, "height") + gap);
        for (const auto* button : buttons)
            if (menu.visible(*button))
                menu.set(TileMenu::name(*button), "height", menu.number(*button, "height") + gap);
        menu.layout(width, height, measure);
    }
}

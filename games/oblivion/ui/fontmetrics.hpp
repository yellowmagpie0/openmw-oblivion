#pragma once

#include <MyGUI_IFont.h>

#include <algorithm>

namespace Oblivion::Ui
{
    // The bitmap font stores the line advance and the individual glyph
    // boxes separately. Kingthings, for instance, advances 28 units but
    // uses a 38-unit cell. A paragraph needs the extra space only once.
    inline float fontCellHeight(const MyGUI::IFont& face)
    {
        float height = face.getDefaultHeight();
        for (unsigned code = 32; code < 256; ++code)
            if (const auto* glyph = face.getGlyphInfo(code))
                height = std::max(height, glyph->height);
        return height;
    }
}

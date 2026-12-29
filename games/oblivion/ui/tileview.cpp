#include "compass.hpp"
#include "fontmetrics.hpp"
#include "hudbrackets.hpp"
#include "hudmeter.hpp"
#include "magicpage.hpp"
#include "messagelayout.hpp"
#include "tileview.hpp"
#include "tilemenu.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <format>
#include <ios>
#include <limits>
#include <map>
#include <set>
#include <vector>

#include <MyGUI_Button.h>
#include <MyGUI_EditText.h>
#include <MyGUI_FontManager.h>
#include <MyGUI_Gui.h>
#include <MyGUI_IFont.h>
#include <MyGUI_ImageBox.h>
#include <MyGUI_InputManager.h>
#include <MyGUI_TextBox.h>
#include <MyGUI_RotatingSkin.h>
#include <MyGUI_TextIterator.h>
#include <MyGUI_TextureUtility.h>
#include <MyGUI_ISubWidgetText.h>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <games/oblivion/audio/menusound.hpp>
#include <components/debug/debuglog.hpp>
#include <components/nif/controller.hpp>
#include <components/nif/data.hpp>
#include <components/nif/niffile.hpp>
#include <components/nif/node.hpp>
#include <components/nif/texture.hpp>
#include <components/vfs/manager.hpp>

#include <osg/BoundingBox>

namespace Oblivion::Ui
{
    namespace
    {
        using Tile = TileMenu::Tile;

        bool usesControllerHints(std::string_view name)
        {
            // The title, settings index and video menu also use &xbox;
            // to remove PC features. Only switch panels with corresponding
            // controller actions and a compatible layout.
            static constexpr std::string_view menus[]{
                "inventorymenu", "magicmenu", "statsmenu", "mapmenu", "questaddedmenu", "skillperkmenu",
                "classmenu", "racesexmenu", "skillsmenu", "levelupmenu", "containermenu", "alchemymenu",
                "enchantmentmenu", "effectsettingmenu", "bookmenu", "dialogmenu",
                "persuasionmenu", "sigilstonemenu", "spellpurchasemenu", "spellmakingmenu", "lockpickmenu",
                "negotiatemenu", "audiomenu", "downloadsmenu", "gameplaymenu", "loadmenu", "pausemenu",
                "savemenu", "quantitymenu", "rechargemenu", "repairmenu", "sleepwaitmenu", "trainingmenu"
            };
            return std::ranges::find(menus, name) != std::end(menus);
        }

        class View : public MWGui::MenuView
        {
            const VFS::Manager& mVfs;
            TileMenu mMenu;
            const bool mControllerHints;
            MyGUI::Widget* mCanvas;
            std::map<const Tile*, MyGUI::Widget*> mWidgets;
            std::map<const Tile*, MyGUI::Button*> mButtons;
            std::map<const Tile*, std::string> mTextures;
            struct Meter
            {
                std::vector<std::string> mFrames;
                float mWidth = 0, mHeight = 0;
            };
            std::map<VFS::Path::Normalized, Meter> mMeters;
            std::map<const Tile*, const Meter*> mMeterTiles;
            std::map<const Tile*, MyGUI::IntCoord> mBounds;
            MyGUI::Widget* mFocus = nullptr;
            std::string mListFocus;
            bool mRendering = false;
            bool mDirty = true;
            const bool mAuditText = std::getenv("OPENMW_OBLIVION_UI_AUDIT") != nullptr;
            bool mAuditPending = false;
            std::array<int, 4> mLastAudit{};
            std::map<const Tile*, std::string> mMissingImages;
            std::set<std::pair<std::string, std::string>> mReportedImages;
            std::set<std::pair<const Tile*, const Tile*>> mReportedOverlaps;
            std::map<std::pair<std::string, std::string>, std::string> mInputs;
            float mScale = 1;
            int mWidth = 0;
            int mHeight = 0;

            bool inputChanged()
            {
                return mControllerHints
                    && mMenu.setController(MWBase::Environment::get().getInputManager()->joystickLastUsed());
            }

            // Mouse motion over empty space and stick motion can both
            // switch devices without sending a widget focus event.
            void updateHints(float)
            {
                if (mWidth > 0 && mCanvas->getInheritedVisible() && inputChanged())
                {
                    mDirty = true;
                    render(mWidth, mHeight);
                }
            }

            // The ammo counter draws its drop shadow as a second text tile.
            // Both layers still need bounds checks and tests against other labels.
            bool isTextShadow(const Tile& label, const Tile& shadow) const
            {
                constexpr std::string_view suffix = "_shadow";
                const auto name = TileMenu::name(shadow);
                return name.ends_with(suffix) && name.substr(0, name.size() - suffix.size()) == TileMenu::name(label)
                    && mMenu.number(shadow, "depth") < mMenu.number(label, "depth")
                    && mMenu.number(shadow, "x") == mMenu.number(label, "x") + 2
                    && mMenu.number(shadow, "y") == mMenu.number(label, "y") + 2
                    && mMenu.number(shadow, "font") == mMenu.number(label, "font")
                    && mMenu.value(shadow, "string") == mMenu.value(label, "string");
            }

            // Wait for the completed layout. A panel may measure and position
            // a popup several times before it is shown in the same frame.
            void auditText(float)
            {
                if (!mAuditPending || !mCanvas->getInheritedVisible())
                    return;
                mAuditPending = false;
                int count = 0;
                int images = 0;
                std::map<const Tile*, std::vector<std::pair<const Tile*, MyGUI::IntCoord>>> siblings;
                for (const auto& [tile, path] : mMissingImages)
                {
                    const auto name = TileMenu::name(*tile);
                    if (mReportedImages.emplace(name, path).second)
                        Log(Debug::Info) << "TES4 UI missing image: menu=" << TileMenu::name(mMenu.root())
                                         << " tile=" << name << " file=" << path;
                }
                for (const auto& [tile, widget] : mWidgets)
                {
                    if (!widget->getInheritedVisible())
                        continue;
                    if (TileMenu::type(*tile) != "text")
                    {
                        ++images;
                        continue;
                    }
                    auto* label = widget->castType<MyGUI::TextBox>();
                    if (label->getCaption().empty())
                        continue;
                    ++count;
                    const auto size = label->getTextSize();
                    const auto bounds = label->getAbsoluteCoord();
                    const auto clip = label->getParent()->getAbsoluteCoord();
                    const int x = bounds.left
                        + (label->getTextAlign().isHCenter() ? (bounds.width - size.width) / 2 : 0);
                    // Scrollable paragraphs intentionally pass through the
                    // top and bottom of a smaller clipping window.
                    const bool scroll = clip.height < mHeight;
                    // A label can grow its own bounds and still run into
                    // artwork below the row. Check the XML line budget too.
                    const auto* text = label->getSubWidgetText()->castType<MyGUI::EditText>(false);
                    const auto lines = text ? text->getLineInfo().size() : 0;
                    const auto limit = mMenu.number(*tile, "wraplines");
                    constexpr int tolerance = 2;
                    if ((limit > 0 && static_cast<float>(lines) > limit)
                        || size.width > bounds.width + tolerance || size.height > bounds.height + tolerance
                        || x < clip.left - tolerance || x + size.width > clip.right() + tolerance
                        || (!scroll && (bounds.top < clip.top - tolerance
                            || bounds.top + size.height > clip.bottom() + tolerance)))
                        Log(Debug::Info) << "TES4 UI text overflow: menu=" << TileMenu::name(mMenu.root())
                            << " tile=" << TileMenu::name(*tile) << " at=" << std::dec << x << "," << bounds.top
                            << " text=" << size.width << "x" << size.height << " box=" << bounds.width << "x"
                            << bounds.height << " clip=" << clip.left << "," << clip.top << "," << clip.width
                            << "," << clip.height << " lines=" << lines << " limit=" << limit;
                    // A wrapped caption can have a shorter final line beside
                    // another value (for example, unarmed damage). Test the
                    // actual line extents instead of the enclosing rectangle.
                    const auto check = [&](int y, int width, int height) {
                        const int lineX = bounds.left
                            + (label->getTextAlign().isHCenter() ? (bounds.width - width) / 2 : 0);
                        const int left = std::max(lineX, clip.left);
                        const int top = std::max(y, clip.top);
                        const int right = std::min(lineX + width, clip.right());
                        const int bottom = std::min(y + height, clip.bottom());
                        if (left >= right || top >= bottom)
                            return;
                        auto& row = siblings[TileMenu::parent(*tile)];
                        for (const auto& [other, previous] : row)
                        {
                            const int dx = std::min(right, previous.right()) - std::max(left, previous.left);
                            const int dy = std::min(bottom, previous.bottom()) - std::max(top, previous.top);
                            if (dx > tolerance && dy > std::max(tolerance, std::min(previous.height, bottom - top) / 2)
                                && !isTextShadow(*other, *tile) && !isTextShadow(*tile, *other)
                                && mReportedOverlaps.emplace(other, tile).second)
                                Log(Debug::Info) << "TES4 UI text overlap: menu=" << TileMenu::name(mMenu.root())
                                    << " tiles=" << TileMenu::name(*other) << "," << TileMenu::name(*tile)
                                    << " overlap=" << std::dec << dx << "x" << dy;
                        }
                        row.emplace_back(tile, MyGUI::IntCoord(left, top, right - left, bottom - top));
                    };
                    if (!text || lines < 2)
                        check(bounds.top, size.width, size.height);
                    else
                    {
                        int y = bounds.top;
                        for (const auto& line : text->getLineInfo())
                        {
                            check(y, line.width, label->getFontHeight());
                            y += label->getFontHeight();
                        }
                    }
                }
                // Include image-only displays such as the breath meter. A
                // resize also needs a receipt if the labels did not change.
                const std::array measured{ count, images, mWidth, mHeight };
                if ((count || images) && measured != mLastAudit)
                    Log(Debug::Info) << "TES4 UI text check: menu=" << TileMenu::name(mMenu.root())
                                     << " labels=" << std::dec << count << " images=" << images << " canvas="
                                     << mWidth << "x" << mHeight;
                mLastAudit = measured;
            }

            int pixels(float n) const
            {
                return static_cast<int>(std::round(std::clamp(n * mScale, -65536.f, 65536.f)));
            }

            void readMeter(const VFS::Path::Normalized& path, Meter& meter)
            {
                if (!mVfs.exists(path))
                    return;
                try
                {
                    Nif::NIFFile file(path);
                    Nif::Reader(file, nullptr).parse(mVfs.get(path));
                    osg::BoundingBoxf bounds;
                    for (const auto& record : file.mRecords)
                    {
                        if (const auto* flip = dynamic_cast<const Nif::NiFlipController*>(record.get()))
                        {
                            for (const auto& source : flip->mSources)
                                if (!source.empty())
                                    meter.mFrames.push_back(source->mFile);
                        }
                        else if (const auto* quad = dynamic_cast<const Nif::NiGeometry*>(record.get());
                            quad && !quad->mData.empty())
                        {
                            osg::Matrixf matrix;
                            auto remaining = file.mRecords.size();
                            for (const Nif::NiAVObject* node = quad; node;
                                 node = node->mParents.empty() ? nullptr : node->mParents.front())
                            {
                                if (remaining-- == 0)
                                    throw std::runtime_error("Cyclic meter model hierarchy");
                                matrix = matrix * node->mTransform.toMatrix();
                            }
                            for (const auto& vertex : quad->mData->mVertices)
                                bounds.expandBy(vertex * matrix);
                        }
                    }
                    if (bounds.valid())
                    {
                        meter.mWidth = bounds.xMax() - bounds.xMin();
                        meter.mHeight = bounds.zMax() - bounds.zMin();
                    }
                }
                catch (const std::exception& e)
                {
                    Log(Debug::Warning) << "Cannot load HUD meter " << path.value() << ": " << e.what();
                }
            }

            void bindMeter(const Tile& tile)
            {
                // The reticle and every instance of the magic icon template
                // use the same animated quad. Only the fraction is per tile.
                const VFS::Path::Normalized path("meshes/menus/" + mMenu.value(tile, "filename"));
                auto [it, inserted] = mMeters.try_emplace(path);
                auto& meter = it->second;
                if (inserted)
                    readMeter(path, meter);
                if (meter.mFrames.empty() || meter.mWidth <= 0 || meter.mHeight <= 0)
                    return;
                mMenu.set(tile, "width", std::to_string(meter.mWidth));
                mMenu.set(tile, "height", std::to_string(meter.mHeight));
                mMenu.set(tile, "zoom", "-1");
                mMeterTiles.emplace(&tile, &meter);
            }

            void create(const Tile& root)
            {
                // Depth is relative to the parent. A descendant of an
                // otherwise low-depth group (for instance a tab icon) can
                // therefore be in front of an adjacent sheet of parchment.
                std::vector<std::pair<float, const Tile*>> layers;
                const auto collect = [&](const auto& self, const Tile& tile, float base) -> void {
                    const float depth = base + mMenu.number(tile, "depth");
                    const auto name = TileMenu::name(tile);
                    if (name == "hudreticle_enemy_health" || name == "icon_timer")
                        bindMeter(tile);
                    if (TileMenu::type(tile) == "image" || TileMenu::type(tile) == "text"
                        || mMeterTiles.contains(&tile)
                        || name == "background_selector_image2" || name == "selector_image"
                        || name == "map_local_map_window" || name == "map_world_map_window")
                        layers.emplace_back(depth, &tile);
                    for (auto* child : TileMenu::children(tile))
                        self(self, *child, depth);
                };
                collect(collect, root, 0);
                std::stable_sort(layers.begin(), layers.end(), [](const auto& a, const auto& b) {
                    return a.first < b.first;
                });
                for (const auto& entry : layers)
                {
                    const auto* tile = entry.second;
                    if (TileMenu::type(*tile) == "rect")
                    {
                        auto* slot = mCanvas->createWidget<MyGUI::Button>(
                            MyGUI::WidgetStyle::Overlapped, {}, {}, MyGUI::Align::Default);
                        slot->setInheritsPick(true);
                        mButtons[tile] = slot;
                        continue;
                    }
                    MyGUI::Widget* widget;
                    if (TileMenu::type(*tile) != "text")
                        widget = mCanvas->createWidget<MyGUI::ImageBox>(MyGUI::WidgetStyle::Overlapped,
                            TileMenu::name(*tile) == "selector_image" ? "RotatingSkin" : "ImageBox", {}, MyGUI::Align::Default);
                    else
                    {
                        // Text needs an actual clipping parent. Merely
                        // shrinking a wrapped label reflows the paragraph.
                        auto* clip = mCanvas->createWidget<MyGUI::Widget>(
                            MyGUI::WidgetStyle::Overlapped, {}, {}, MyGUI::Align::Default);
                        clip->setNeedMouseFocus(false);
                        widget = clip->createWidget<MyGUI::TextBox>("NormalText", {}, MyGUI::Align::Default);
                    }
                    widget->setNeedMouseFocus(false);
                    widget->setVisible(false);
                    mWidgets[tile] = widget;
                }
            }

            std::pair<float, float> measure(const Tile& tile)
            {
                const auto it = mWidgets.find(&tile);
                if (it == mWidgets.end())
                    return {};
                auto* text = it->second->castType<MyGUI::TextBox>();
                const auto& font = sMenuFonts[static_cast<int>(std::clamp(mMenu.number(tile, "font", 1), 1.f, 5.f)) - 1];
                text->setFontName(font);
                const auto* face = MyGUI::FontManager::getInstance().getByName(font);
                const int height = face->getDefaultHeight();
                const float logicalHeight = height * mMenu.number(tile, "zoom", 100) / 100;
                const int normalHeight = std::max(1, pixels(logicalHeight));
                const float width = mMenu.number(tile, "wrapwidth");
                int wrap = pixels(width);
                // The magic popup sizes its paper around the measured lines. MyGUI
                // rounds the font height before advancing the glyphs (e.g. 16.5 to
                // 17 at 720p). Keep the XML line length in the same font units.
                if (wrap > 0 && logicalHeight > 0 && TileMenu::name(mMenu.root()) == "magicpopupmenu")
                    wrap = static_cast<int>(std::clamp(std::round(width * normalHeight / logicalHeight), 1.f, 65536.f));
                const auto alignment = wrap > 0 && mMenu.value(tile, "justify") == "center"
                    ? MyGUI::Align::HCenter : MyGUI::Align::Left;
                text->setTextAlign(alignment | MyGUI::Align::Top);
                text->setSize(wrap > 0 ? wrap : 16384, 16384);
                // One-line fields such as the merchant's name sit just above
                // other controls. The birthsign, attribute and major skill
                // rows also have a selection mark sized for one line.
                const auto limit = mMenu.number(tile, "wraplines");
                const bool singleLine = wrap > 0 && (limit == 1 || TileMenu::name(tile) == "skills_template_name");
                text->getSubWidgetText()->setWordWrap(wrap > 0 && !singleLine);
                const MyGUI::UString caption(mMenu.value(tile, "string"));
                const auto tagged = MyGUI::TextIterator::toTagsString(caption);
                const auto layout = [&](int fontHeight) {
                    text->setFontHeight(fontHeight);
                    text->setCaption(tagged);
                    const auto size = text->getTextSize();
                    if (wrap > 0 && !singleLine && size.width > wrap && height > 0)
                        return splitWords(*text, caption, *face, height, wrap);
                    return size;
                };
                auto size = layout(normalHeight);
                if (wrap > 0 && (singleLine || limit > 0))
                {
                    // Fixed-height rows reserve space for at most wraplines.
                    // Test the actual wrapped lines, including glyph rounding,
                    // and keep the largest size that shows the complete name.
                    const auto* edit = text->getSubWidgetText()->castType<MyGUI::EditText>(false);
                    const auto fits = [&] {
                        return size.width <= wrap
                            && (singleLine || !edit || static_cast<float>(edit->getLineInfo().size()) <= limit);
                    };
                    if (!fits())
                    {
                        int low = 1;
                        int high = normalHeight;
                        while (low + 1 < high)
                        {
                            const int mid = (low + high) / 2;
                            size = layout(mid);
                            if (fits())
                                low = mid;
                            else
                                high = mid;
                        }
                        if (text->getFontHeight() != low)
                            size = layout(low);
                    }
                }
                // The XML positions the quest actions and successive training
                // rows relative to the bottom of the last line's glyph cell.
                const auto name = TileMenu::name(tile);
                const auto root = TileMenu::name(mMenu.root());
                if ((root == "questaddedmenu" && name == "map_item_body")
                    || (root == "trainingmenu" && (name == "trainer_level_text" || name == "player_level_text"
                        || name == "times_trained_text" || name == "cost_text")))
                {
                    const float tail = (fontCellHeight(*face) - height) * mMenu.number(tile, "zoom", 100) / 100;
                    return { size.width / mScale, size.height / mScale + tail };
                }
                return { size.width / mScale, size.height / mScale };
            }

            static MyGUI::IntSize splitWords(MyGUI::TextBox& text, const MyGUI::UString& caption,
                const MyGUI::IFont& face, int height, int wrap)
            {
                // MyGUI wraps at whitespace only. One long filename or
                // character name must not shift the entire paragraph outside
                // the paper, especially in the missing-save-content prompt.
                MyGUI::UString split;
                float word = 0;
                for (const auto c : caption.asUTF32())
                {
                    const auto* glyph = face.getGlyphInfo(c);
                    const float advance = glyph ? glyph->advance * text.getFontHeight() / height : 0;
                    if (c <= ' ')
                        word = 0;
                    else
                    {
                        if (word > 0 && word + advance > wrap - 2)
                        {
                            split.push_back('\n');
                            word = 0;
                        }
                        word += advance;
                    }
                    split.push_back(c);
                }
                text.setCaption(MyGUI::TextIterator::toTagsString(split));
                return text.getTextSize();
            }

            bool image(const Tile& tile, MyGUI::ImageBox& widget, float w, float h, float dx, float dy)
            {
                auto file = mMenu.value(tile, "filename");
                if (const auto meter = mMeterTiles.find(&tile); meter != mMeterTiles.end())
                {
                    const auto& frames = meter->second->mFrames;
                    file = frames[meterFrame(mMenu.number(tile, "user2"), frames.size())];
                }
                if (file.empty())
                    return false;
                VFS::Path::Normalized path(file);
                if (!path.value().starts_with("textures/") && !path.value().starts_with("icons/"))
                    path = VFS::Path::Normalized("textures/" + std::string(path.value()));
                if (!mVfs.exists(path))
                {
                    if (mAuditText)
                        mMissingImages[&tile] = path.value();
                    return false;
                }
                auto& current = mTextures[&tile];
                if (current != path.value())
                {
                    current = path.value();
                    widget.setImageTexture(current);
                }
                // Unzoomed tiles sample a rectangle of an atlas. A zoom
                // of -1 explicitly stretches the entire texture.
                const auto zoom = mMenu.number(tile, "zoom", 100);
                if (zoom > 0)
                {
                    const auto coord = [&](float n) {
                        return static_cast<int>(std::round(std::clamp(n * 100 / zoom, -65536.f, 65536.f)));
                    };
                    const MyGUI::IntCoord crop(coord(mMenu.number(tile, "cropx") + dx),
                        coord(mMenu.number(tile, "cropy") + dy), std::max(1, coord(w)), std::max(1, coord(h)));
                    widget.setImageTile(crop.size());
                    widget.setImageCoord(crop);
                }
                return true;
            }

            struct Clip
            {
                float left, top, right, bottom;
            };

            void draw(const Tile& tile, float ox, float oy, bool shown, Clip clip)
            {
                shown = shown && mMenu.visible(tile);
                float x = ox + mMenu.number(tile, "x");
                float y = oy + mMenu.number(tile, "y");
                const float w = mMenu.number(tile, "width");
                const float h = mMenu.number(tile, "height");
                if (mMeterTiles.contains(&tile))
                {
                    x -= w / 2;
                    y -= h / 2;
                }
                const bool text = TileMenu::type(tile) == "text";
                if (text)
                {
                    // Apply the same baseline correction to each line, including
                    // the controller verb centered beside the action icon.
                    const auto name = TileMenu::name(tile);
                    if (name == "hudinfo_action_text" || name == "hudinfo_name" || name == "hudinfo_dest"
                        || name == "hudmain_region")
                        y -= MyGUI::FontManager::getInstance().getByName("ShadowFont")->getDefaultHeight() / 2.f;
                    const auto justify = mMenu.value(tile, "justify");
                    if (justify == "center")
                        x -= w / 2;
                    else if (justify == "right")
                        x -= w;
                }
                if (TileMenu::name(tile) == "map_log_mapit" || TileMenu::name(tile) == "map_log_back")
                    clip = { 0, 0, mWidth / mScale, mHeight / mScale };
                const float left = std::max(clip.left, x);
                const float top = std::max(clip.top, y);
                const float right = std::min(clip.right, x + w);
                const float bottom = std::min(clip.bottom, y + h);
                const MyGUI::IntCoord bounds(pixels(left), pixels(top), std::max(0, pixels(right) - pixels(left)),
                    std::max(0, pixels(bottom) - pixels(top)));
                mBounds[&tile] = bounds;
                const bool drawTile = shown && bounds.width > 0 && bounds.height > 0;
                if (auto it = mButtons.find(&tile); it != mButtons.end())
                {
                    it->second->setCoord(bounds);
                    it->second->setVisible(drawTile);
                    it->second->setEnabled(mMenu.number(tile, "target", 2) > 1);
                }
                if (auto it = mWidgets.find(&tile); it != mWidgets.end())
                {
                    auto* widget = it->second;
                    const auto channel = [&](std::string_view key, float fallback) {
                        return std::clamp(mMenu.number(tile, key, fallback) / 255.f, 0.f, 1.f);
                    };
                    const float alpha = channel("alpha", 255);
                    const bool visible = drawTile && alpha > 0
                        && (text || image(tile, *widget->castType<MyGUI::ImageBox>(), right - left, bottom - top,
                            left - x, top - y));
                    widget->setVisible(visible);
                    if (visible)
                    {
                        widget->setAlpha(alpha);
                        if (text)
                        {
                            auto* label = widget->castType<MyGUI::TextBox>();
                            measure(tile);
                            const int wrap = pixels(mMenu.number(tile, "wrapwidth")) > 0 ? label->getWidth() : 0;
                            const bool centered = mMenu.value(tile, "justify") == "center" && wrap > 0;
                            label->getParent()->setCoord(pixels(clip.left), pixels(clip.top),
                                pixels(clip.right - clip.left), pixels(clip.bottom - clip.top));
                            label->setCoord(pixels(x) - pixels(clip.left) - (centered ? (wrap - pixels(w)) / 2 : 0),
                                pixels(y) - pixels(clip.top),
                                wrap > 0 ? wrap : pixels(w) + 2, pixels(h) + label->getFontHeight() / 2);
                            label->setTextColour({ channel("red", 117), channel("green", 59), channel("blue", 33) });
                        }
                        else
                        {
                            widget->setCoord(bounds);
                            if (TileMenu::name(tile) == "selector_image")
                            {
                                auto* skin = widget->getSubWidgetMain()->castType<MyGUI::RotatingSkin>();
                                skin->setCenter({ bounds.width / 2, bounds.height / 2 });
                                skin->setAngle(mMenu.number(tile, "rotation"));
                            }
                            widget->setColour({ channel("red", 255), channel("green", 255), channel("blue", 255) });
                        }
                    }
                }
                if (mMenu.number(tile, "clipwindow") > 1)
                    clip = { left, top, right, bottom };
                const bool locus = mMenu.number(tile, "locus") > 1;
                for (auto* child : TileMenu::children(tile))
                    draw(*child, locus ? x : ox, locus ? y : oy, shown, clip);
            }

            void focus(MyGUI::Widget* sender, MyGUI::Widget*)
            {
                mFocus = sender;
                mDirty = true;
                if (mWidth > 0 && !mRendering)
                    render(mWidth, mHeight);
            }

            void defaultKeyFocus(MyGUI::Widget* sender, MyGUI::Widget*)
            {
                // The PC title, quest notice and dialogue accept Enter immediately.
                // Only highlight after pointer or directional navigation.
                if (MWBase::Environment::get().getInputManager()->joystickLastUsed())
                    focus(sender, nullptr);
            }

            void defaultKeyBlur(MyGUI::Widget* sender, MyGUI::Widget* next)
            {
                // MyGUI supplies the destination on the losing button.
                if (next && next->getParent() == mCanvas)
                    focus(next, nullptr);
                else
                    blur(sender, nullptr);
            }

            void blur(MyGUI::Widget* sender, MyGUI::Widget* next)
            {
                if (sender == mFocus)
                    focus(next, nullptr);
            }

        protected:
            MyGUI::Widget& canvas() const { return *mCanvas; }
            const TileMenu& menu() const { return mMenu; }

        public:
            View(MyGUI::Widget& parent, const VFS::Manager& vfs, std::string_view path)
                : mVfs(vfs)
                , mMenu(vfs, path)
                , mControllerHints(usesControllerHints(TileMenu::name(mMenu.root())))
                , mCanvas(parent.createWidget<MyGUI::Widget>({}, {}, MyGUI::Align::Default))
            {
                mCanvas->setInheritsPick(true);
                // The message highlight is positioned by the executable. Draw
                // it over the parchment, which is in a separate sibling tile.
                if (mMenu.find("message_focus_box"))
                {
                    mMenu.set("message_focus_box", "depth", 8);
                    mMenu.set("focus_center", "visible", 1);
                }
                // The two-piece selection background has depths 1 and 2.
                // Keep each controller icon with its label above the highlight.
                if (mMenu.find("qadd_button"))
                {
                    mMenu.set("qadd_button/button_no_background_icon", "depth", 3);
                    mMenu.set("qadd_button_2/button_no_background_icon", "depth", 3);
                }
                // Resolution List shares the Return highlight with the mode
                // rows. Set its layer before create() sorts the widgets.
                if (mMenu.find("video_display_return_button"))
                    mMenu.set("video_display_return_button", "depth", 2);
                for (const auto* child : TileMenu::children(mMenu.root()))
                {
                    const auto name = TileMenu::name(*child);
                    if ((name.ends_with("focusbox") || name.ends_with("focus_box")) && name != "message_focus_box")
                    {
                        mListFocus = name;
                        mMenu.set(mListFocus, "depth", name == "dialog_focus_box" ? 1 : 100);
                        mMenu.set("focus_center", "visible", 1);
                        break;
                    }
                }
                // The stock PC lock menu omits a caption for its automatic
                // action. Use the two words supplied by the XML tile itself.
                if (const auto* tile = mMenu.find("lockpick_auto_attempt"); tile && mMenu.value(*tile, "user0").empty())
                {
                    std::string caption(TileMenu::name(*tile).substr(std::string_view("lockpick_").size()));
                    bool first = true;
                    for (char& c : caption)
                    {
                        if (first && c >= 'a' && c <= 'z')
                            c -= 'a' - 'A';
                        if (c == '_')
                            c = ' ';
                        first = c == ' ';
                    }
                    mMenu.set(*tile, "user0", std::move(caption));
                }
                if (mMenu.find("map_world_icon_paper"))
                {
                    // The engine inserts both terrain surfaces above the page
                    // extension but beneath the torn-paper edges.
                    mMenu.set("map_local_map_window", "depth", 5);
                    mMenu.set("map_world_map_window", "depth", 5);
                    mMenu.set("map_world_icon_paper", "user0", 115);
                }
                create(mMenu.root());
                if (mControllerHints)
                    MyGUI::Gui::getInstance().eventFrameStart += MyGUI::newDelegate(this, &View::updateHints);
                if (mAuditText)
                    MyGUI::Gui::getInstance().eventFrameStart += MyGUI::newDelegate(this, &View::auditText);
            }

            ~View() override
            {
                if (mControllerHints)
                    MyGUI::Gui::getInstance().eventFrameStart -= MyGUI::newDelegate(this, &View::updateHints);
                if (mAuditText)
                    MyGUI::Gui::getInstance().eventFrameStart -= MyGUI::newDelegate(this, &View::auditText);
                mWidth = 0;
                // MyGUI sends lost-focus events while unlinking the focused
                // child. Its owning panel may already have destroyed the
                // popup or released this view, so it must not redraw here.
                for (const auto& [tile, button] : mButtons)
                {
                    button->eventMouseLostFocus.clear();
                    button->eventKeyLostFocus.clear();
                }
                MyGUI::Gui::getInstance().destroyWidget(mCanvas);
            }

            bool instantiate(std::string_view name, std::string_view parent, std::string_view instance) override
            {
                if (const auto* tile = mMenu.instantiate(name, parent, instance))
                {
                    mDirty = true;
                    create(*tile);
                    return true;
                }
                return false;
            }

            void set(std::string_view tile, std::string_view key, std::string value) override
            {
                auto [it, inserted] = mInputs.try_emplace(std::pair{ std::string(tile), std::string(key) }, value);
                if (inserted || it->second != value)
                {
                    mDirty = true;
                    it->second = value;
                    mMenu.set(tile, key, std::move(value));
                }
            }
            void set(std::string_view tile, std::string_view key, float value) override
            {
                set(tile, key, std::format("{}", value));
            }
            void reset(std::string_view tile, std::string_view key) override
            {
                if (mInputs.erase({ std::string(tile), std::string(key) }))
                {
                    mDirty = true;
                    mMenu.reset(tile, key);
                }
            }
            std::string string(std::string_view key) const override { return mMenu.string(key); }
            void setVisible(bool visible) override { mCanvas->setVisible(visible); }

            MyGUI::IntCoord bounds(std::string_view name) const override
            {
                const auto it = mBounds.find(mMenu.find(name));
                return it == mBounds.end() ? MyGUI::IntCoord{} : it->second;
            }

            float number(std::string_view name, std::string_view trait) const override
            {
                const auto* tile = mMenu.find(name);
                return tile ? mMenu.number(*tile, trait) : 0;
            }

            const TileMenu& tiles() const { return mMenu; }
            float scale() const override { return mScale; }

            MyGUI::Button* button(std::string_view name) override
            {
                const auto* tile = mMenu.find(name);
                if (!tile)
                    return nullptr;
                auto& result = mButtons[tile];
                if (!result)
                {
                    result = mCanvas->createWidget<MyGUI::Button>({}, {}, MyGUI::Align::Default);
                    mDirty = true;
                    result->setNeedKeyFocus(true);
                    result->eventMouseSetFocus += MyGUI::newDelegate(this, &View::focus);
                    result->eventMouseLostFocus += MyGUI::newDelegate(this, &View::blur);
                    const auto root = TileMenu::name(mMenu.root());
                    const bool quietDefault = root == "mainmenu" || root == "questaddedmenu" || root == "dialogmenu";
                    result->eventKeySetFocus
                        += MyGUI::newDelegate(this, quietDefault ? &View::defaultKeyFocus : &View::focus);
                    result->eventKeyLostFocus
                        += MyGUI::newDelegate(this, quietDefault ? &View::defaultKeyBlur : &View::blur);
                }
                return result;
            }

            void render(int width, int height) override
            {
                if (inputChanged())
                    mDirty = true;
                if (width <= 0 || height <= 0 || (!mDirty && width == mWidth && height == mHeight))
                    return;
                mRendering = true;
                mDirty = false;
                mWidth = width;
                mHeight = height;
                mCanvas->setSize(width, height);
                mScale = menuScale(width, height);
                for (const auto& [tile, button] : mButtons)
                    mMenu.set(*tile, "mouseover", mFocus == button ? "1" : "0");
                const bool message = TileMenu::name(mMenu.root()) == "messagemenu";
                const auto layout = [&] {
                    const auto metrics = [&](const Tile& tile) { return measure(tile); };
                    if (message)
                        layoutMessage(mMenu, width / mScale, height / mScale, metrics);
                    else
                        mMenu.layout(width / mScale, height / mScale, metrics);
                };
                const bool perk = TileMenu::name(mMenu.root()) == "skillperkmenu";
                if (perk)
                    mMenu.reset("skillperk_background", "user0");
                const auto* tip = mMenu.find("load_text");
                if (tip && mMenu.find("load_main"))
                {
                    // Both loading menus use the same framed LSCR textures. The in-game
                    // XML positions the tip for the blank 4:3 placeholder instead.
                    const float page = width / mScale;
                    const float heightUnits = height / mScale;
                    mMenu.set("load_main", "width", page);
                    mMenu.set("load_main", "height", heightUnits);
                    mMenu.set("load_progress", "x", (page - 218) / 2);
                    mMenu.set("load_progress", "y", heightUnits * (772.f / 960));
                    if (!mMenu.find("load_title_page"))
                        mMenu.set("load_loading", "y", heightUnits * (802.f / 960));
                    mMenu.set("load_text", "wrapwidth", page * .48f);
                    for (int zoom = 100; zoom >= 60; zoom -= 5)
                    {
                        mMenu.set("load_text", "zoom", zoom);
                        layout();
                        if (mMenu.number(*tip, "height") <= heightUnits * .119f)
                            break;
                    }
                    mMenu.set("load_text", "x", (page - mMenu.number(*tip, "width")) / 2);
                    mMenu.set("load_text", "y", heightUnits * (606.f / 960) - mMenu.number(*tip, "height") / 2);
                }
                layout();
                if (perk)
                {
                    // Keep long mastery messages clear of the acknowledgement button.
                    const auto* description = mMenu.find("skillperk_description");
                    const auto* ok = mMenu.find("skillperk_ok_button");
                    for (int paper = 880; description && ok && paper <= 1120; paper += 80)
                    {
                        const float bottom = mMenu.number(*description, "y") + mMenu.number(*description, "height");
                        if (bottom + 16 <= mMenu.number(*ok, "y"))
                            break;
                        mMenu.set("skillperk_background", "user0", paper);
                        layout();
                    }
                }
                if (message || TileMenu::name(mMenu.root()) == "questaddedmenu")
                {
                    const auto* paper = mMenu.find(message ? "background" : "qadd_background");
                    // Keep the entire border and the last reply on screen,
                    // including for long translated messages.
                    for (unsigned i = 0; paper && i < 3; ++i)
                    {
                        const float full = mMenu.number(*paper, "height")
                            + 2 * mMenu.number(*paper, "_border_thickness");
                        if (full <= height / mScale)
                            break;
                        mScale = height / (full + 8);
                        layout();
                    }
                    if (message && paper)
                    {
                        const auto it = std::ranges::find_if(mButtons,
                            [this](const auto& item) { return item.second == mFocus; });
                        mMenu.set("message_focus_box", "visible", it == mButtons.end() ? 1 : 2);
                        if (it != mButtons.end())
                        {
                            const auto& button = *it->first;
                            mMenu.set("message_focus_box", "x",
                                mMenu.number(*paper, "x") + mMenu.number(button, "x") - 10);
                            mMenu.set("message_focus_box", "y",
                                mMenu.number(*paper, "y") + mMenu.number(button, "y") + 4);
                            mMenu.set("message_focus_box", "width", mMenu.number(button, "width") + 20);
                            mMenu.set("message_focus_box", "height", mMenu.number(button, "height"));
                        }
                    }
                    else if (paper)
                    {
                        // The prefab shifts its text by 40 units but retains
                        // the PC focus width. Centre the whole icon and label.
                        for (const std::string name : { "qadd_button", "qadd_button_2" })
                        {
                            const auto* button = mMenu.find(name);
                            const auto* text = mMenu.find(name + "/button_no_background_text");
                            if (button && text && mMenu.number(*button, "_is_xbox") > 1)
                                mMenu.set(name, "width", mMenu.number(*text, "width") + 120);
                            else
                                mMenu.reset(name, "width");
                        }
                        layout();
                    }
                }
                if (!mListFocus.empty())
                {
                    mMenu.set(mListFocus, "visible", 1);
                    for (const auto& [tile, button] : mButtons)
                    {
                        if (button != mFocus)
                            continue;
                        const auto box = mMenu.focusBox(*tile);
                        if (!box)
                            break;
                        mMenu.set(mListFocus, "x", box->mLeft);
                        mMenu.set(mListFocus, "y", box->mTop);
                        mMenu.set(mListFocus, "width", box->mWidth);
                        mMenu.set(mListFocus, "height", box->mHeight);
                        mMenu.set(mListFocus, "visible", 2);
                        break;
                    }
                }
                if (mAuditText)
                    mMissingImages.clear();
                draw(mMenu.root(), 0, 0, true, { 0, 0, width / mScale, height / mScale });
                mAuditPending = mAuditText;
                mRendering = false;
            }
        };

        class HudView final : public View
        {
            Compass mCompass;
            ReadiedMagic mReadiedMagic;
            std::unique_ptr<MWGui::MenuView> mSafeZone;
            std::unique_ptr<HudBrackets> mBrackets;
            std::array<MyGUI::ImageBox*, 2> mSides{};
            std::chrono::steady_clock::time_point mStart;
            int mPrevious = 0, mPage = 0;

            void createBrackets(const VFS::Manager& vfs)
            {
                if (!menu().find("hudmain_brackets"))
                    return;
                try
                {
                    auto brackets = std::make_unique<HudBrackets>(vfs, menu());
                    for (std::size_t i = 0; i < mSides.size(); ++i)
                    {
                        const auto& image = brackets->images()[i];
                        const auto size = MyGUI::texture_utility::getTextureSize(image.mTexture);
                        const auto& uv = image.mCrop;
                        const MyGUI::IntCoord crop(std::lround(uv.mLeft * size.width), std::lround(uv.mTop * size.height),
                            std::lround(uv.mWidth * size.width), std::lround(uv.mHeight * size.height));
                        auto* side = canvas().createWidget<MyGUI::ImageBox>(
                            MyGUI::WidgetStyle::Overlapped, "ImageBox", {}, MyGUI::Align::Default);
                        side->setVisible(false);
                        side->setNeedMouseFocus(false);
                        side->setImageTexture(image.mTexture);
                        side->setImageTile(crop.size());
                        side->setImageCoord(crop);
                        mSides[i] = side;
                    }
                    mBrackets = std::move(brackets);
                }
                catch (const std::exception& e)
                {
                    Log(Debug::Warning) << "Cannot load HUD brackets: " << e.what();
                }
            }

            void updateBrackets()
            {
                if (!mBrackets)
                    return;
                if (number("hudmainmenu", "user3") != 0)
                {
                    if (mPage)
                        for (auto* side : mSides)
                            side->setVisible(false);
                    mPage = 0;
                    return;
                }
                const auto& env = MWBase::Environment::get();
                const auto& windows = *env.getWindowManager();
                const int page = windows.isWindowVisible("Map") ? 4 : windows.isWindowVisible("Magic") ? 3
                    : windows.isWindowVisible("Inventory") ? 2 : 1;
                const auto now = std::chrono::steady_clock::now();
                if (mPage != page)
                {
                    // Directly opening a page starts at its resting pose. The
                    // transitions and their sound cues belong to page changes.
                    mPrevious = mPage ? mPage : (page == 1 ? 2 : 1);
                    mStart = mPage ? now : std::chrono::steady_clock::time_point{};
                    if (mPage)
                        if (const auto sound = mBrackets->sound(mPrevious, page); !sound.empty())
                            playMenuSound(*env.getESMStore(), sound);
                    mPage = page;
                    set("hudmainmenu", "user4", mPage);
                    set("hudmainmenu", "user5", mPrevious);
                }
                const float elapsed = mStart == std::chrono::steady_clock::time_point{}
                    ? std::numeric_limits<float>::max() : std::chrono::duration<float>(now - mStart).count();
                const auto pose = mBrackets->sample(mPrevious, mPage, elapsed);
                const auto x = number("hudmain_background", "x") + number("hudmain_brackets", "x");
                const auto y = number("hudmain_background", "y") + number("hudmain_brackets", "y");
                for (std::size_t i = 0; i < mSides.size(); ++i)
                {
                    const auto& box = pose[i];
                    mSides[i]->setCoord(std::lround((x + box.mLeft) * scale()), std::lround((y + box.mTop) * scale()),
                        std::lround(box.mWidth * scale()), std::lround(box.mHeight * scale()));
                    mSides[i]->setVisible(true);
                }
            }

        public:
            HudView(MyGUI::Widget& parent, const VFS::Manager& vfs, std::string_view path)
                : View(parent, vfs, path)
            {
                createBrackets(vfs);
                // The stock overscan guide is an optional diagnostic. Parent it
                // to the HUD so it follows visibility and uses the same insets.
                if (std::getenv("OPENMW_OBLIVION_UI_SAFE_ZONE"))
                {
                    mSafeZone = createView(canvas(), vfs, "menus/main/safe_zone.xml");
                    if (mSafeZone)
                        mSafeZone->set("hudsafezone", "visible", 2);
                }
            }

            void setQuestObjective(const MWWorld::QuestObjective* objective) override
            {
                mCompass.setQuestObjective(objective);
            }

            void render(int width, int height) override
            {
                mCompass.update(*this);
                set("hudmain_magic_icon", "user2", mReadiedMagic.canCast() ? 2 : 1);
                View::render(width, height);
                updateBrackets();
                if (mSafeZone)
                {
                    for (const auto* inset : { "cropx", "cropy" })
                        mSafeZone->set("screen()", inset, number("screen()", inset));
                    mSafeZone->render(width, height);
                }
            }
        };
    }

    float menuScale(int width, int height)
    {
        return std::min(width / 1280.f, height / 960.f);
    }

    const TileMenu& tiles(const MWGui::MenuView& view)
    {
        return dynamic_cast<const View&>(view).tiles();
    }

    std::unique_ptr<MWGui::MenuView> createView(MyGUI::Widget& parent, const VFS::Manager& vfs, std::string_view path)
    {
        try
        {
            if (path == "menus/main/hud_main_menu.xml")
                return std::make_unique<HudView>(parent, vfs, path);
            return std::make_unique<View>(parent, vfs, path);
        }
        catch (const std::exception& e)
        {
            Log(Debug::Error) << "Failed to open menu " << path << ": " << e.what();
            return nullptr;
        }
    }
}

#include "tilemenu.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <deque>
#include <format>
#include <map>
#include <stdexcept>

#include <boost/property_tree/detail/rapidxml.hpp>

#include <components/misc/strings/algorithm.hpp>
#include <components/toutf8/toutf8.hpp>
#include <components/vfs/manager.hpp>

namespace Oblivion::Ui
{
    namespace
    {
        namespace Xml = boost::property_tree::detail::rapidxml;
        using Node = Xml::xml_node<>;
        using Misc::StringUtils::lowerCase;

        std::string attribute(const Node& node, const char* key)
        {
            const auto* attr = node.first_attribute(key, 0, false);
            return attr ? lowerCase(attr->value()) : std::string();
        }

        float numeric(std::string_view text, float fallback = 0)
        {
            float result;
            const auto parsed = std::from_chars(text.data(), text.data() + text.size(), result);
            return parsed.ec == std::errc() && std::isfinite(result) ? result : fallback;
        }

        // Boolean traits use 1 for false and 2 for true. Mouse state, on
        // the other hand, is a numeric 0/1 value tested with <eq>.
        std::string boolean(bool value) { return value ? "2" : "1"; }
        bool truth(float value) { return value > 1; }
        bool alignment(std::string_view value) { return value == "center" || value == "left" || value == "right"; }

        std::string literal(std::string_view text, bool controller)
        {
            if (text == "&true;" || text == "true")
                return "2";
            if (text == "&xbox;")
                return boolean(controller);
            if (text == "&false;" || text == "false" || text == "&xenon;")
                return "1";
            if (text.starts_with("&xbutton") && text.ends_with(';'))
            {
                // Style 1 draws the PC button. The other styles are relative
                // to A in the prefab programs, not SDL or binding indices.
                constexpr std::array<std::string_view, 10> buttons{ "&xbuttona;", "&xbuttonb;", "&xbuttonx;",
                    "&xbuttony;", "&xbuttonlt;", "&xbuttonrt;", "&xbuttonlb;", "&xbuttonrb;", "&xbuttonls;",
                    "&xbuttonrs;" };
                if (controller)
                {
                    if (auto it = std::ranges::find(buttons, text); it != buttons.end())
                        return std::to_string(2 + (it - buttons.begin()));
                }
                return "1";
            }
            if (text == "&center;" || text == "&left;" || text == "&right;")
                return std::string(text.substr(1, text.size() - 2));
            return std::string(text);
        }

        struct Document
        {
            std::string mBytes;
            Xml::xml_document<> mXml;

            explicit Document(std::string bytes)
                : mBytes(std::move(bytes))
            {
                // Retail HUD and video menus repeat their opening trait
                // instead of closing it. The enchantment menu closes the
                // green channel twice. Repair only those malformed patterns.
                for (const std::string_view tag : { "<_handonly>", "<y>" })
                {
                    std::size_t pos = 0;
                    while ((pos = mBytes.find(tag, pos)) != std::string::npos)
                    {
                        const auto end = mBytes.find("</" + std::string(tag.substr(1)), pos);
                        pos += tag.size();
                        const auto next = mBytes.find(tag, pos);
                        if (next < end)
                        {
                            mBytes.insert(next + 1, "/");
                            pos = next + tag.size() + 1;
                        }
                    }
                }
                if (auto pos = mBytes.find("<green></green><copy"); pos != std::string::npos)
                    mBytes.erase(pos + 7, 8);

                // Prefabs contain several top-level siblings. The dialect
                // also reserves entity syntax for engine-defined constants.
                mXml.parse<Xml::parse_trim_whitespace | Xml::parse_no_entity_translation | Xml::parse_no_data_nodes>(
                    mBytes.data());
            }
        };
    }

    struct TileMenu::Tile
    {
        using Names = std::map<std::string, const Tile*, std::less<>>;
        const Names* mScope = nullptr;
        std::string mName;
        std::string mType;
        const Tile* mParent = nullptr;
        std::vector<const Tile*> mChildren;
        std::map<std::string, const Node*, std::less<>> mTraits;
        mutable std::map<std::string, std::string, std::less<>> mBindings;
        mutable std::map<std::string, std::string, std::less<>> mCache;
    };

    struct TileMenu::Data
    {
        std::map<std::string, std::unique_ptr<Document>, std::less<>> mDocuments;
        std::deque<Tile> mTiles;
        Tile::Names mNames;
        std::deque<Tile::Names> mScopes;
        std::map<std::string, const Node*, std::less<>> mTemplates;
        Loader mLoad;
        Tile mScreen;
        Tile mStrings;
        Measure mMeasure;
        bool mController = false;
        mutable unsigned mDepth = 0;

        const Node& document(const Loader& load, const std::string& path)
        {
            auto& doc = mDocuments[path];
            if (!doc)
            {
                try
                {
                    doc = std::make_unique<Document>(load(path));
                }
                catch (const Xml::parse_error& error)
                {
                    throw std::runtime_error(path + ": " + error.what());
                }
            }
            return doc->mXml;
        }

        void parse(const Loader& load, Tile& tile, const Node& node, unsigned depth)
        {
            if (depth > 64 || mTiles.size() > 16384)
                throw std::runtime_error("Excessive menu nesting or recursive prefab");
            for (const auto* child = node.first_node(); child; child = child->next_sibling())
            {
                const auto type = lowerCase(child->name());
                if (type == "include")
                {
                    const auto file = attribute(*child, "src");
                    if (file.find_first_of("/\\:") != std::string::npos || !file.ends_with(".xml"))
                        throw std::runtime_error("Invalid menu prefab name: " + file);
                    parse(load, tile, document(load, "menus/prefabs/" + file), depth + 1);
                }
                else if (type == "image" || type == "rect" || type == "text" || type == "nif" || type == "menu")
                {
                    auto& item = mTiles.emplace_back();
                    item.mType = type;
                    item.mName = attribute(*child, "name");
                    item.mParent = &tile;
                    tile.mChildren.push_back(&item);
                    mNames.try_emplace(item.mName, &item);
                    // Different pages can include identical prefabs. Expose
                    // each local child for direct bindings as well as the
                    // first unqualified occurrence used by the XML.
                    if (!tile.mName.empty() && !item.mName.empty())
                        mNames.try_emplace(tile.mName + "/" + item.mName, &item);
                    parse(load, item, *child, depth + 1);
                }
                else if (type == "template")
                    mTemplates[attribute(*child, "name")] = child;
                else
                    tile.mTraits.insert_or_assign(type, child);
            }
        }

        // Some menus supply a fixed set of rows instead of a template.
        // Reuse their trait programs, never runtime bindings or cached
        // values from the original row.
        void repeatRow(const Tile& source, Tile& owner)
        {
            if (mTiles.size() >= 16384)
                throw std::runtime_error("Excessive menu size");
            auto& tile = mTiles.emplace_back();
            tile.mName = source.mName;
            tile.mType = source.mType;
            tile.mTraits = source.mTraits;
            tile.mParent = &owner;
            owner.mChildren.push_back(&tile);
            for (const auto* child : source.mChildren)
                repeatRow(*child, tile);
        }

        const Tile* resolve(const Tile& tile, std::string_view src) const
        {
            if (src == "me()" || src == "me")
                return &tile;
            if (src == "parent()" || src == "parent")
                return tile.mParent;
            if (src == "strings()")
                return &mStrings;
            if (src == "screen()")
                return &mScreen;
            if (src.starts_with("child(") || src.starts_with("sibling("))
            {
                const auto* from = src.starts_with("child(") ? &tile : tile.mParent;
                if (!from || !src.ends_with(')'))
                    return nullptr;
                src.remove_prefix(src.find('(') + 1);
                src.remove_suffix(1);
                for (const auto* child : from->mChildren)
                    if (child->mName == src)
                        return child;
                return nullptr;
            }
            // A named reference inside a cloned template refers to this
            // row's own widgets before falling back to the enclosing menu.
            if (tile.mScope)
                if (auto it = tile.mScope->find(src); it != tile.mScope->end())
                    return it->second;
            auto it = mNames.find(src);
            return it == mNames.end() ? nullptr : it->second;
        }

        std::string evaluate(const Tile& tile, const Node& node, unsigned level) const
        {
            if (level > 64)
                return {};
            std::string result = literal(node.value(), mController);
            for (const auto* op = node.first_node(); op; op = op->next_sibling())
            {
                const std::string_view code(op->name());
                const float a = numeric(result);
                std::string argument;
                if (op->first_attribute("src"))
                {
                    const auto* target = resolve(tile, attribute(*op, "src"));
                    auto key = attribute(*op, "trait");
                    if (key.ends_with('_') && !result.empty())
                        key += result;
                    if (target)
                        argument = get(*target, key);
                }
                else
                    argument = evaluate(tile, *op, level + 1);
                const float b = numeric(argument);
                if (code == "copy" || code == "ref")
                    result = std::move(argument);
                // Prefabs choose a symbolic justification by adding two
                // mutually exclusive branches. The inactive one evaluates to zero.
                else if (code == "add" && alignment(argument))
                    result = std::move(argument);
                else if (code == "add" && alignment(result) && b == 0)
                    continue;
                else if (code == "onlyif")
                {
                    if (!truth(b))
                        result = "0";
                }
                else if (code == "onlyifnot" || code == "onlynotif")
                {
                    if (truth(b))
                        result = "0";
                }
                else if (code == "eq")
                    result = boolean(a == b);
                else if (code == "neq")
                    result = boolean(a != b);
                else if (code == "lt")
                    result = boolean(a < b);
                else if (code == "lte")
                    result = boolean(a <= b);
                else if (code == "gt")
                    result = boolean(a > b);
                else if (code == "gte")
                    result = boolean(a >= b);
                else if (code == "and")
                    result = boolean(truth(a) && truth(b));
                else if (code == "or")
                    result = boolean(truth(a) || truth(b));
                else if (code == "not")
                    result = boolean(!truth(b));
                else
                {
                    float value = a;
                    if (code == "add")
                        value += b;
                    else if (code == "sub")
                        value -= b;
                    else if (code == "mul" || code == "mult")
                        value *= b;
                    else if (code == "div")
                        value = b == 0 ? 0 : a / b;
                    else if (code == "mod")
                        value = b == 0 ? 0 : std::fmod(a, b);
                    else if (code == "min")
                        value = std::min(a, b);
                    else if (code == "max")
                        value = std::max(a, b);
                    else if (code == "ceil")
                        value = std::ceil(a);
                    else if (code == "floor")
                        value = std::floor(a);
                    else if (code == "abs")
                        value = std::abs(a);
                    result = std::format("{}", std::isfinite(value) ? value : 0.f);
                }
            }
            return result;
        }

        std::string get(const Tile& tile, std::string_view key) const
        {
            if (const auto it = tile.mBindings.find(key); it != tile.mBindings.end())
                return it->second;
            if (const auto it = tile.mCache.find(key); it != tile.mCache.end())
                return it->second;
            if (mDepth > 128)
                return {};
            // Seed the cache before following dependencies to break cycles.
            auto& result = tile.mCache[std::string(key)];
            ++mDepth;
            if (auto it = tile.mTraits.find(key); it != tile.mTraits.end())
                result = evaluate(tile, *it->second, 0);
            else if (tile.mType == "text" && (key == "width" || key == "height") && mMeasure)
            {
                const auto size = mMeasure(tile);
                result = std::format("{}", key == "width" ? size.first : size.second);
            }
            --mDepth;
            return result;
        }
    };

    TileMenu::TileMenu(const Loader& load, std::string_view path)
        : mData(std::make_unique<Data>())
    {
        mData->mLoad = load;
        // The PC defaults for iSafeZoneX/Y and their Wide variants are
        // expressed in the menu's 960-high space. The XML applies each
        // margin once or twice depending on the tile.
        set(mData->mScreen, "cropx", "20");
        set(mData->mScreen, "cropy", "20");
        const auto* strings = mData->document(load, "menus/strings.xml").first_node();
        const auto* menu = mData->document(load, std::string(path)).first_node();
        if (!strings || !menu)
            throw std::runtime_error("Empty menu or strings document");
        mData->parse(load, mData->mStrings, *strings, 0);
        auto& rootTile = mData->mTiles.emplace_back();
        rootTile.mName = attribute(*menu, "name");
        rootTile.mType = lowerCase(menu->name());
        mData->mNames.emplace(rootTile.mName, &rootTile);
        mData->parse(load, rootTile, *menu, 0);
    }

    TileMenu::TileMenu(const VFS::Manager& vfs, std::string_view path)
        : TileMenu([&](std::string_view file) {
            auto stream = vfs.get(VFS::Path::Normalized(file));
            std::string bytes(std::istreambuf_iterator<char>(*stream), {});
            if (bytes.starts_with("\xef\xbb\xbf"))
                return bytes.substr(3);
            ToUTF8::Utf8Encoder encoder(ToUTF8::WINDOWS_1252);
            return std::string(encoder.getUtf8(bytes));
        }, path)
    {
    }

    TileMenu::~TileMenu() = default;

    const TileMenu::Tile* TileMenu::find(std::string_view name) const
    {
        return mData->resolve(root(), lowerCase(name));
    }
    const TileMenu::Tile& TileMenu::root() const { return mData->mTiles.front(); }
    std::string_view TileMenu::name(const Tile& tile) { return tile.mName; }
    std::string_view TileMenu::type(const Tile& tile) { return tile.mType; }
    const std::vector<const TileMenu::Tile*>& TileMenu::children(const Tile& tile) { return tile.mChildren; }
    const TileMenu::Tile* TileMenu::parent(const Tile& tile) { return tile.mParent; }

    const TileMenu::Tile* TileMenu::instantiate(
        std::string_view name, std::string_view parentName, std::string_view instance)
    {
        const auto it = mData->mTemplates.find(lowerCase(name));
        auto* owner = const_cast<Tile*>(find(parentName));
        if (!owner || find(instance))
            return nullptr;
        const auto index = owner->mChildren.size();
        const auto first = mData->mTiles.size();
        if (it != mData->mTemplates.end())
            mData->parse(mData->mLoad, *owner, *it->second, 0);
        else
        {
            const auto* row = find(name);
            if (!row || row->mParent != owner || row->mType != "rect")
                return nullptr;
            mData->repeatRow(*row, *owner);
        }
        if (owner->mChildren.size() == index)
            return nullptr;
        const auto* child = owner->mChildren[index];
        const auto alias = lowerCase(instance);
        mData->mNames.emplace(alias, child);
        auto& scope = mData->mScopes.emplace_back();
        for (auto i = first; i < mData->mTiles.size(); ++i)
        {
            auto& tile = mData->mTiles[i];
            tile.mScope = &scope;
            scope.try_emplace(tile.mName, &tile);
            mData->mNames.try_emplace(alias + "/" + tile.mName, &tile);
        }
        return child;
    }

    void TileMenu::set(const Tile& tile, std::string_view key, std::string value)
    {
        tile.mBindings[std::string(key)] = std::move(value);
    }
    void TileMenu::set(std::string_view tile, std::string_view key, std::string value)
    {
        if (const auto* item = find(tile))
            set(*item, key, std::move(value));
    }
    void TileMenu::set(std::string_view tile, std::string_view key, float value)
    {
        set(tile, key, std::format("{}", value));
    }
    void TileMenu::reset(std::string_view tile, std::string_view key)
    {
        if (const auto* item = find(tile))
            item->mBindings.erase(std::string(key));
    }

    bool TileMenu::setController(bool enabled)
    {
        if (mData->mController == enabled)
            return false;
        mData->mController = enabled;
        for (const auto& tile : mData->mTiles)
            tile.mCache.clear();
        mData->mStrings.mCache.clear();
        return true;
    }

    void TileMenu::layout(float width, float height, Measure measure)
    {
        mData->mMeasure = std::move(measure);
        set(mData->mScreen, "width", std::format("{}", width));
        set(mData->mScreen, "height", std::format("{}", height));
        for (const auto& tile : mData->mTiles)
            tile.mCache.clear();
    }
    std::string TileMenu::value(const Tile& tile, std::string_view key) const { return mData->get(tile, key); }
    float TileMenu::number(const Tile& tile, std::string_view key, float fallback) const
    {
        return numeric(value(tile, key), fallback);
    }
    bool TileMenu::visible(const Tile& tile) const { return truth(number(tile, "visible", 2)); }

    std::optional<TileMenu::FocusBox> TileMenu::focusBox(const Tile& tile) const
    {
        if (!visible(tile) || value(tile, "focusinset").empty())
            return std::nullopt;

        // A list's focus box is outside its scrolling pane. Follow the
        // same origins and clip windows as the row itself, from inside out.
        float left = number(tile, "x");
        float top = number(tile, "y");
        float right = left + number(tile, "width");
        float bottom = top + number(tile, "height");
        for (const auto* p = parent(tile); p && p != &root(); p = parent(*p))
        {
            if (!visible(*p))
                return std::nullopt;
            const float x = number(*p, "x");
            const float y = number(*p, "y");
            if (number(*p, "locus") > 1)
            {
                left += x;
                right += x;
                top += y;
                bottom += y;
            }
            if (number(*p, "clipwindow") > 1)
            {
                left = std::max(left, x);
                top = std::max(top, y);
                right = std::min(right, x + number(*p, "width"));
                bottom = std::min(bottom, y + number(*p, "height"));
            }
        }
        const float inset = number(tile, "focusinset");
        if (right - left <= 2 * inset || bottom - top <= 2 * inset)
            return std::nullopt;
        return FocusBox{ left + inset, top + inset, right - left - 2 * inset, bottom - top - 2 * inset };
    }

    std::string TileMenu::string(std::string_view key) const { return value(mData->mStrings, key); }
}

#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace VFS
{
    class Manager;
}

namespace Oblivion::Ui
{
    // Bethesda menu XML uses ordered programs for traits, with forward
    // references, prefab fragments, and values supplied by the game.
    class TileMenu
    {
    public:
        struct Tile;
        struct FocusBox
        {
            float mLeft, mTop, mWidth, mHeight;
        };
        using Measure = std::function<std::pair<float, float>(const Tile&)>;
        using Loader = std::function<std::string(std::string_view)>;

        TileMenu(const Loader& load, std::string_view path);
        TileMenu(const VFS::Manager& vfs, std::string_view path);
        ~TileMenu();

        const Tile* find(std::string_view name) const;
        const Tile& root() const;
        static std::string_view name(const Tile& tile);
        static std::string_view type(const Tile& tile);
        static const std::vector<const Tile*>& children(const Tile& tile);
        static const Tile* parent(const Tile& tile);

        const Tile* instantiate(std::string_view name, std::string_view parent, std::string_view instance);
        void set(const Tile& tile, std::string_view key, std::string value);
        void set(std::string_view tile, std::string_view key, std::string value);
        void set(std::string_view tile, std::string_view key, float value);
        void reset(std::string_view tile, std::string_view key);
        // Change input devices without replacing the loaded menu, its
        // bound values, or instantiated rows. Returns true on a change.
        bool setController(bool enabled);
        void layout(float width, float height, Measure measure = {});
        std::string value(const Tile& tile, std::string_view key) const;
        float number(const Tile& tile, std::string_view key, float fallback = 0) const;
        bool visible(const Tile& tile) const;
        std::optional<FocusBox> focusBox(const Tile& tile) const;
        std::string string(std::string_view key) const;

    private:
        struct Data;
        std::unique_ptr<Data> mData;
    };
}

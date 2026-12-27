#pragma once

#include <MyGUI_Types.h>

#include <memory>
#include <string>
#include <string_view>

namespace MyGUI
{
    class Button;
    class Widget;
}

namespace VFS
{
    class Manager;
}

namespace MWWorld
{
    struct QuestObjective;
}

namespace MWGui
{
    // A session can supply a presentation backed by its own menu resources.
    // Actions and game state remain owned by the corresponding engine window.
    class MenuView
    {
    public:
        virtual ~MenuView() = default;
        virtual bool instantiate(std::string_view name, std::string_view parent, std::string_view instance) = 0;
        virtual void set(std::string_view tile, std::string_view trait, std::string value) = 0;
        virtual void set(std::string_view tile, std::string_view trait, float value) = 0;
        virtual void reset(std::string_view tile, std::string_view trait) = 0;
        virtual std::string string(std::string_view key) const = 0;
        virtual MyGUI::Button* button(std::string_view tile) = 0;
        virtual void render(int width, int height) = 0;
        virtual void setVisible(bool visible) = 0;
        virtual MyGUI::IntCoord bounds(std::string_view tile) const = 0;
        virtual float number(std::string_view tile, std::string_view trait) const = 0;
        virtual float scale() const = 0;
        virtual void setQuestObjective(const MWWorld::QuestObjective*) {}
    };

    using CreateMenuView = std::unique_ptr<MenuView> (*)(MyGUI::Widget&, const VFS::Manager&, std::string_view);

    struct MenuFactory
    {
        CreateMenuView mCreate = nullptr;
        const VFS::Manager* mVfs = nullptr;

        explicit operator bool() const { return mCreate && mVfs; }

        std::unique_ptr<MenuView> operator()(MyGUI::Widget& parent, std::string_view path) const
        {
            return *this ? mCreate(parent, *mVfs, path) : nullptr;
        }
    };
}

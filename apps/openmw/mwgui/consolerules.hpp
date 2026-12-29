#pragma once

#include <iosfwd>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace MyGUI { class EditBox; class Widget; }
namespace MWWorld { class Ptr; }

namespace MWGui
{
    class ConsoleOverlay
    {
    public:
        virtual ~ConsoleOverlay() = default;
        virtual MyGUI::EditBox* commandLine() = 0;
        virtual void resize(int width, int height) = 0;
        virtual void select(const MWWorld::Ptr& object, std::string_view mode) = 0;
        virtual void print(std::string_view message) = 0;
        virtual void scroll(int direction) = 0;
    };

    struct ConsoleRules
    {
        std::string_view mSelectCommand;
        MWWorld::Ptr (*mResolve)(std::istream&);
        void (*mReport)(const MWWorld::Ptr&);
        std::unique_ptr<ConsoleOverlay> (*mCreateOverlay)(MyGUI::Widget&) = nullptr;
        // A disengaged result leaves the command to the engine console.
        std::optional<std::string> (*mExecute)(std::string_view, const MWWorld::Ptr&) = nullptr;
        // Keep the console expression evaluator, but let a game with a separate
        // script runtime own assignments to its globals. False uses the world setter.
        bool (*mSetGlobal)(std::string_view, std::variant<int, float>) = nullptr;
    };
}

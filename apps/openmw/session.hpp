#ifndef OPENMW_SESSION_H
#define OPENMW_SESSION_H

#include <filesystem>
#include <memory>
#include <string>
#include <vector>
#include <osg/Timer>
#include <components/esm/gameprofile.hpp>
#include <components/settings/categories.hpp>

namespace Compiler { class Extensions; }
namespace Translation { class Storage; }
namespace MWDialogue { class DialogueManager; }
namespace Files { class Collections; }
namespace osg { class Stats; }
namespace osgViewer { class Viewer; }
namespace MWBase { class Environment; class WindowManager; class SoundManager; }
namespace MWMechanics { class MechanicsManager; }
namespace MWGui { class WindowManager; struct MenuAssets; }
namespace MWLua { struct LuaRules; }
namespace MWInput { class InputManager; struct InputRules; }
namespace MWState { class StateManager; }
namespace MWScript { class ScriptManager; }
namespace MWWorld { class World; struct ContentSetup; }
namespace MWSound { struct AudioSettings; }
namespace VFS { class Manager; }

namespace OMW
{
    struct FrameContext
    {
        osg::Timer_t mStart;
        unsigned mNumber;
        osg::Stats& mStats;
        MWBase::Environment& mEnvironment;
    };

    // The executable chooses one session before loading settings. It survives
    // new game and reload, so never cache pointers into a particular save here.
    class Session
    {
    public:
        virtual ~Session() = default;
        virtual Settings::CategorySettingValueMap defaults() const { return {}; }
        virtual std::unique_ptr<MWState::StateManager> createStateManager(
            const std::filesystem::path& saves, const std::vector<std::string>& content);
        virtual std::unique_ptr<MWMechanics::MechanicsManager> createMechanicsManager();
        virtual std::unique_ptr<MWDialogue::DialogueManager> createDialogueManager(
            const Compiler::Extensions& extensions, Translation::Storage& translation);
        virtual MWWorld::ContentSetup contentSetup() const;
        virtual MWLua::LuaRules luaRules() const;
        virtual MWInput::InputRules controls() const;
        virtual MWSound::AudioSettings audio(const VFS::Manager& vfs) const;
        virtual const MWGui::MenuAssets* menuAssets() const { return nullptr; }
        virtual void connect(MWWorld::World&, MWGui::WindowManager&) {}
        virtual void registerClasses();
        virtual void configureViewer(osgViewer::Viewer&) {}
        virtual void prepareResources(VFS::Manager&) {}
        virtual std::vector<std::string> defaultArchives(
            const Files::Collections&, const std::vector<std::string>&) const { return {}; }
        virtual bool useGameStrings() const { return true; }
        virtual void playIntro(VFS::Manager&, MWBase::WindowManager&);
        virtual void openMenu(VFS::Manager&, MWBase::WindowManager&, MWBase::SoundManager&);

        virtual bool controlsFrameTime() const { return false; }
        virtual void updateInput(MWWorld::World&, MWInput::InputManager&, MWBase::WindowManager&, float&, FrameContext);
        virtual void beforeLua(MWWorld::World&) {}
        virtual void beforeScripts(MWWorld::World&, bool /*paused*/, bool /*inGame*/) {}
        virtual void runScripts(MWWorld::World&, MWScript::ScriptManager&, float);
        virtual void updatePhysics(MWWorld::World&, float, bool, FrameContext);
        virtual void reportError(MWWorld::World&, const char*) {}
        virtual void finish(MWWorld::World&) {}
    };

    // Defined by the executable, outside openmw-lib.
    std::unique_ptr<Session> makeSession(ESM::GameProfile profile);
}

#endif

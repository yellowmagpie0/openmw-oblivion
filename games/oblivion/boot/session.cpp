#include "resourcepaths.hpp"
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/scripts/luarules.hpp>
#include "../ui/dialogue.hpp"
#include <apps/openmw/mwdialogue/dialoguemanagerimp.hpp>
#include "session.hpp"
#include "../classes/classes.hpp"
#include <apps/openmw/mwworld/contentsetup.hpp>
#include "../input/controls.hpp"
#include "../audio/music.hpp"
#include "../mechanics/actors.hpp"
#include <apps/openmw/mwmechanics/mechanicsmanagerimp.hpp>
#include "../ui/windows.hpp"
#include "../ui/tileview.hpp"
#include "../ui/loading.hpp"
#include "../ui/menubackground.hpp"
#include "../ui/playermenu.hpp"
#include "../ui/dialogs.hpp"
#include "../ui/modewindow.hpp"
#include "../ui/videopreferences.hpp"
#include <apps/openmw/mwgui/menuassets.hpp>
#include <components/fontloader/fontloader.hpp>
#include <components/debug/debuglog.hpp>
#include "../scene/rules.hpp"
#include "archives.hpp"
#include "../state/statemanager.hpp"

#include <optional>
#include <SDL.h>
#include <osgViewer/Viewer>

#include <apps/openmw/session.hpp>
#include <games/oblivion/boot/nativeframeclock.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwinput/inputmanagerimp.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwsound/constants.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <games/oblivion/state/observation.hpp>
#include <games/oblivion/ui/oblivionui.hpp>
#include <components/sceneutil/postphysicsupdatevisitor.hpp>
#include <components/settings/values.hpp>
#include <components/vfs/archive.hpp>
#include <components/vfs/manager.hpp>

namespace Oblivion
{
    class Session final : public OMW::Session
    {
        std::optional<OMW::NativeFrameClock> mClock;
        Settings::SceneDetail mDetail;
        ESM4::PhysicalFrameResult mFrame{};

        void registerClasses() override { Oblivion::registerClasses(); }

        Settings::CategorySettingValueMap defaults() const override
        {
            return { { { "Post Processing", "enabled" }, "true" },
                { { "Post Processing", "chain" }, "oblivionhdr" },
                { { "Shaders", "clamp lighting" }, "false" },
                { { "Shaders", "match sunlight to sun" }, "true" }, { { "Shaders", "auto use terrain normal maps" }, "true" },
                { { "Shaders", "minimum interior brightness" }, "0" }, { { "Shadows", "enable shadows" }, "true" },
                { { "Shadows", "object shadows" }, "true" }, { { "Shadows", "actor shadows" }, "true" },
                { { "Shadows", "enable indoor shadows" }, "false" }, { { "Shadows", "number of shadow maps" }, "1" },
                { { "Shadows", "maximum shadow map distance" }, "4096" }, { { "Shadows", "shadow fade start" }, "0.65" } };
        }

        std::unique_ptr<MWState::StateManager> createStateManager(
            const std::filesystem::path& saves, const std::vector<std::string>& content) override
        {
            return std::make_unique<StateManager>(saves, content);
        }

        std::unique_ptr<MWMechanics::MechanicsManager> createMechanicsManager() override
        {
            return std::make_unique<MWMechanics::MechanicsManager>(actorRules());
        }

        const MWGui::MenuAssets* menuAssets() const override
        {
            // SFontFile_1 through SFontFile_5 in Oblivion_default.ini.
            static constexpr Gui::BitmapFont fonts[]{
                { "DefaultFont", "kingthings_regular" },
                { "ShadowFont", "kingthings_shadowed" },
                { "MonoFont", "tahoma_bold_small" },
                { "ScrollFont", "daedric_font" },
                { "HandwrittenFont", "handwritten" },
            };
            static constexpr MWGui::MenuAssets assets{
                VFS::Path::NormalizedView("video/map loop.bik"),
                VFS::Path::NormalizedView("textures/menus/loading/"),
                [](std::size_t count) { Log(Debug::Info) << "M10 native loading media: images=" << count; },
                fonts,
                Ui::createView,
                Ui::createPlayerMenu,
                Ui::createDialog,
                Ui::createWindow,
                Ui::createCountDialog,
                Ui::loadingImage,
                Ui::menuTint,
                Ui::sPlayerCamera,
                [](MWGui::GuiMode mode) {
                    switch (mode)
                    {
                        case MWGui::GM_Inventory:
                        case MWGui::GM_Journal:
                        case MWGui::GM_QuickKeysMenu:
                        case MWGui::GM_Barter:
                        case MWGui::GM_Container:
                        case MWGui::GM_Rest:
                            return true;
                        default:
                            return false;
                    }
                },
            };
            return &assets;
        }

        void connect(MWWorld::World& world, MWGui::WindowManager& windows) override
        {
            connectWindows(world, windows);
        }

        void configureViewer(osgViewer::Viewer& viewer) override
        {
            Ui::loadVideoPreferences(mDetail);
            mDetail.install();
            viewer.setUpdateVisitor(new SceneUtil::PostPhysicsUpdateVisitor);
        }

        void prepareResources(VFS::Manager& vfs) override
        {
            mClock.emplace(SDL_GetTicks(), Settings::physics().mOblivionFixedSubstep,
                Settings::physics().mOblivionChaseDeltaMult,
                static_cast<std::uint32_t>(Settings::physics().mOblivionUpdateType.get()));
            vfs.setResourceFallbacks(Oblivion::resourceFallbacks());
            vfs.addArchive(Resource::makeOblivionUiArchive(vfs));
        }

        std::vector<std::string> defaultArchives(
            const Files::Collections& files, const std::vector<std::string>& content) const override
        {
            return discoverDefaultArchives(ESM::GameProfile::Oblivion, files, content);
        }

        bool useGameStrings() const override { return false; }

        void playIntro(VFS::Manager& vfs, MWBase::WindowManager& window) override
        {
            // The native intro sequence is ordered data in Oblivion_default.ini. Keep the complete
            // official sequence here until general INI import exposes that list to the engine.
            for (const VFS::Path::NormalizedView video : { VFS::Path::NormalizedView("video/bethesda softworks hd720p.bik"),
                     VFS::Path::NormalizedView("video/2k games.bik"),
                     VFS::Path::NormalizedView("video/game studios.bik"),
                     VFS::Path::NormalizedView("video/oblivion legal.bik") })
            {
                if (vfs.exists(video))
                    window.playVideo(video.filename().value(), true);
            }
        }

        std::unique_ptr<MWDialogue::DialogueManager> createDialogueManager(
            const Compiler::Extensions& extensions, Translation::Storage& translation) override
        {
            return Oblivion::createDialogueManager(extensions, translation);
        }

        MWLua::LuaRules luaRules() const override { return Oblivion::luaRules(); }
        MWWorld::ContentSetup contentSetup() const override { return MWWorld::World::Game::contentSetup(); }

        MWInput::InputRules controls() const override { return Oblivion::controls(); }

        MWSound::AudioSettings audio(const VFS::Manager& vfs) const override
        {
            return audioSettings(vfs);
        }

        void openMenu(VFS::Manager& vfs, MWBase::WindowManager& window, MWBase::SoundManager& sound) override
        {
            const auto title = audio(vfs).mTitle;
            if (vfs.exists(title))
                sound.streamMusic(title, MWSound::MusicType::Normal);
            else
                Log(Debug::Warning) << "Title music not found";

            if (vfs.exists(VFS::Path::NormalizedView("video/oblivion iv logo.bik")))
                window.playVideo("Oblivion iv logo.bik", true, false);
        }

        bool controlsFrameTime() const override { return true; }

        void updateInput(MWWorld::World& world, MWInput::InputManager& input, MWBase::WindowManager& window,
            float& frametime, OMW::FrameContext frame) override
        {
            frametime = 0.f;
            input.captureEvents(false);
            const auto* combat = MWMechanics::combatService(world);
            const bool sceneComplex = combat && combat->sceneIsComplex();
            mFrame = mClock->advance(SDL_GetTicks(),
                world.getTimeManager()->getSimulationTimeScale(), !window.isWindowVisible(), sceneComplex);
            if (sceneComplex && window.isWindowVisible())
                if (auto* observation = static_cast<ESM4::ObservationStream*>(world.eventRecorder()))
                    observation->record("scene-complex-frame", {{"limited", sceneComplex},
                        {"substeps", std::uint64_t(mFrame.mSubstepCount)},
                        {"input_seconds", double(mFrame.mInputDelta)},
                        {"step_seconds", double(mFrame.mSubstepSeconds)}});
            frametime = mFrame.mInputDelta;
            frame.mEnvironment.setFrameDuration(frametime);
            input.updateControls(frametime, false);
            frame.mStats.setAttribute(frame.mNumber, "NativeFrameInputDelta", frametime);
            frame.mStats.setAttribute(frame.mNumber, "NativeFrameSubstepSeconds", mFrame.mSubstepSeconds);
            frame.mStats.setAttribute(frame.mNumber, "NativeFrameSubstepCount", mFrame.mSubstepCount);
            frame.mStats.setAttribute(frame.mNumber, "NativeFrameRemaining", mClock->remaining());
        }

        void beforeLua(MWWorld::World& world) override
        {
            // Lua needs the recovery camera mode before it positions the camera.
            updateRecoveryView(world);
        }

        void beforeScripts(MWWorld::World& world, bool paused, bool inGame) override
        {
            if (auto* observation = static_cast<ESM4::ObservationStream*>(world.eventRecorder()))
                observation->advance(paused || !inGame);

            // Consume last frame's complexity in updateInput, then clear it
            // before actors run, even when script processing is disabled.
            if (inGame)
                if (auto* combat = MWMechanics::combatService(world))
                    combat->beginScriptActorFrame();
        }

        void runScripts(MWWorld::World& world, MWScript::ScriptManager&, float dt) override
        {
            if (auto* scripts = MWWorld::scriptHost(world))
                scripts->runPhase(dt);
        }

        void updatePhysics(MWWorld::World& world, float, bool paused, OMW::FrameContext frame) override
        {
            world.updatePreparedNativePhysics(mFrame, mClock->remaining(), paused, frame.mStart, frame.mNumber, frame.mStats);
        }

        void reportError(MWWorld::World& world, const char* error) override
        {
            if (auto* observation = static_cast<ESM4::ObservationStream*>(world.eventRecorder()))
                observation->diagnostic(error);
        }

        void finish(MWWorld::World& world) override
        {
            if (auto* observation = static_cast<ESM4::ObservationStream*>(world.eventRecorder()))
                observation->finish(0, 0, 0);
        }
    };

    std::unique_ptr<OMW::Session> makeSession()
    {
        return std::make_unique<Session>();
    }
}

#include "session.hpp"
#include "../ui/oblivionjournalwindow.hpp"
#include <apps/openmw/mwworld/oblivioncombatmagic.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadspel.hpp>
#include "../ui/oblivionlockpick.hpp"
#include <apps/openmw/mwgui/windowmanagerimp.hpp>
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
#include <apps/openmw/mwmechanics/oblivioncombat.hpp>
#include <apps/openmw/mwrender/camera.hpp>
#include <apps/openmw/mwsound/constants.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/oblivionscriptmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/observation.hpp>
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
        ESM4::PhysicalFrameResult mFrame{};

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

        void connect(MWWorld::World& world, MWGui::WindowManager& windows) override
        {
            world.setLockpickPrompt([&windows](const MWWorld::LockpickRequest& request) {
                MWGui::OblivionLockpickDialog dialog(request.mName, request.mLevel, request.mTumblers,
                    request.mSecurity, request.mPicks, request.mSetTumblers);
                windows.showBlockingModal(dialog, [&] { return !dialog.result(); });
                return dialog.result().value_or(MWWorld::LockpickResult{});
            });
            static constexpr std::string_view labels[] = {
                "sArmorRating", "sCondition", "sLight", "sMedium", "sHeavy", "sWeight", "sValue"
            };
            MWGui::WindowManager::GameWindows ui;
            ui.mCreateJournal = []() -> std::unique_ptr<MWGui::GameJournal> {
                return std::make_unique<MWGui::OblivionJournalWindow>();
            };
            ui.mScriptedMenuUnlock = false;
            ui.mRestRequiresChargen = false;
            ui.mEncumbranceMessage = "#{sOverEncumbered}";
            ui.mInterfaceLabels = labels;
            ui.mSpellName = [](const MWWorld::ESMStore& store, const ESM::RefId& id) -> const std::string& {
                return store.get<ESM4::Spell>().find(id)->mFullName;
            };
            ui.mHasSpell = [](const MWWorld::ESMStore& store, const ESM::RefId& id) {
                return store.get<ESM4::Spell>().search(id) != nullptr;
            };
            ui.mItemCharge = [](const MWWorld::ESMStore& store, const MWWorld::Ptr& item) {
                const auto* book = item.isEmpty() ? nullptr : store.get<ESM4::Book>().search(item.getCellRef().getRefId());
                if (!book || !MWWorld::supportsOblivionScrollCast(store, *book))
                    throw std::invalid_argument("unsupported native selected magic item");
                return 100;
            };
            windows.configure(ui);
        }

        void configureViewer(osgViewer::Viewer& viewer) override
        {
            viewer.setUpdateVisitor(new SceneUtil::PostPhysicsUpdateVisitor);
        }

        void prepareResources(VFS::Manager& vfs) override
        {
            mClock.emplace(SDL_GetTicks(), Settings::physics().mOblivionFixedSubstep,
                Settings::physics().mOblivionChaseDeltaMult,
                static_cast<std::uint32_t>(Settings::physics().mOblivionUpdateType.get()));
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

        void openMenu(VFS::Manager& vfs, MWBase::WindowManager& window, MWBase::SoundManager& sound) override
        {
            if (vfs.exists(MWSound::oblivionTitleMusic))
                sound.streamMusic(MWSound::oblivionTitleMusic, MWSound::MusicType::Normal);
            else if (vfs.exists(MWSound::titleMusic))
                sound.streamMusic(MWSound::titleMusic, MWSound::MusicType::Normal);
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
            const auto* combat = world.getOblivionCombatService();
            const bool sceneComplex = combat && combat->sceneIsComplex();
            mFrame = mClock->advance(SDL_GetTicks(),
                world.getTimeManager()->getSimulationTimeScale(), !window.isWindowVisible(), sceneComplex);
            if (sceneComplex && window.isWindowVisible())
                if (auto* observation = world.getOblivionObservation())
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
            world.getCamera()->updateNativeRecoveryView();
        }

        void beforeScripts(MWWorld::World& world, bool paused, bool inGame) override
        {
            if (auto* observation = world.getOblivionObservation())
                observation->advance(paused || !inGame);

            // Consume last frame's complexity in updateInput, then clear it
            // before actors run, even when script processing is disabled.
            if (inGame)
                if (auto* combat = world.getOblivionCombatService())
                    combat->beginScriptActorFrame();
        }

        void runScripts(MWWorld::World& world, MWScript::ScriptManager&, float dt) override
        {
            if (auto* scripts = world.getOblivionScriptManager())
                scripts->runPhase(dt);
        }

        void updatePhysics(MWWorld::World& world, float, bool paused, OMW::FrameContext frame) override
        {
            world.updatePreparedNativePhysics(mFrame, mClock->remaining(), paused, frame.mStart, frame.mNumber, frame.mStats);
        }

        void reportError(MWWorld::World& world, const char* error) override
        {
            if (auto* observation = world.getOblivionObservation())
                observation->diagnostic(error);
        }

        void finish(MWWorld::World& world) override
        {
            if (auto* observation = world.getOblivionObservation())
                observation->finish(0, 0, 0);
        }
    };

    std::unique_ptr<OMW::Session> makeSession()
    {
        return std::make_unique<Session>();
    }
}

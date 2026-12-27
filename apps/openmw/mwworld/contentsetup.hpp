#pragma once

#include "../mwmechanics/characterplayback.hpp"
#include "../mwphysics/actorgeometry.hpp"
#include <components/esm/gameprofile.hpp>
#include "../mwrender/renderrules.hpp"
#include <components/esm/refid.hpp>
#include "globalvariablename.hpp"
#include <memory>
#include <span>
#include <utility>
#include <string_view>

namespace MWClass { struct ActorRules; }
namespace MWPhysics { class KnockbackView; class PhysicsSystem; }
namespace Files { class Collections; }

namespace MWWorld
{
    class World;
    class ESMStore;

    class Globals;

    // Prepared before shared teardown. The owner can release a staged reset
    // without publishing it if any earlier operation fails.
    struct PreparedClear
    {
        virtual ~PreparedClear() = default;
        virtual void commit(World& world) = 0;
    };

    struct NewGameRules
    {
        void (*mBegin)(World&, bool bypass) = nullptr;
        void (*mBeforeRender)(World&) = nullptr;
        bool (*mStartAtReference)(World&, std::string_view) = nullptr;
        void (*mDefaultStart)(World&) = nullptr;
        void (*mAfterPlacement)(World&) = nullptr;
        std::string_view mIntro;
    };

    // Load stages run on the loading thread. Keep the session's new-game,
    // global initialization and reset policies for the lifetime of the world.
    struct ClimateRules;
    struct SceneRules;
    struct BindingRules;
    struct VisualAbilityRules;
    struct PlayerSession;
    struct PlayerActions;
    struct ContentSetup
    {
        MWPhysics::ActorGeometry mActorGeometry;
        bool mSupportsBackendStaging = false;
        MWPhysics::KnockbackView (*mKnockback)(World&) = nullptr;
        MWRender::RenderRules mRenderRules;
        const MWClass::ActorRules* mClassRules = nullptr;
        std::unique_ptr<PlayerSession> (*mCreatePlayerSession)() = nullptr;
        const PlayerActions* mPlayerActions = nullptr;
        MWMechanics::PlaybackFactory mPlayback = nullptr;
        const VisualAbilityRules* mVisualAbilities = nullptr;
        const BindingRules* mBindings = nullptr;
        const ClimateRules* mClimate = nullptr;
        const SceneRules* mScene = nullptr;
        bool mInitializeClimateBeforeSky = false;
        void (*mPreparePhysics)(World&, MWPhysics::PhysicsSystem&) = nullptr;
        void (*mBeforePhysics)(World&, float frameSeconds) = nullptr;
        void (*mObserveRest)(int flags, bool grounded, float fallHeight) = nullptr;
        void (*mUnsupportedSpell)() = nullptr;
        void (*mBeforeJail)() = nullptr;
        NewGameRules mNewGame;
        ESM::RefId mExteriorWorldspace;
        std::span<const std::pair<std::string_view, std::string_view>> mInteriorEntryMarkers{};
        // Stable names owned by the selected game, in alias-to-canonical order.
        std::span<const std::pair<GlobalVariableName, GlobalVariableName>> mGlobalAliases{};
        GlobalVariableName canonicalGlobal(GlobalVariableName name) const;
        // Elapsed days come only from advancing the clock. Setting a global
        // or loading an existing calendar must not replay daily events.
        void (*mAfterGlobals)(World&, int elapsedDays) = nullptr;
        std::unique_ptr<PreparedClear> (*mPrepareClear)(World&) = nullptr;
        ESM::GameProfile mProfile = ESM::GameProfile::Morrowind;
        void (*mBegin)(World&) = nullptr;
        void (*mAfterContent)(World&, const Files::Collections&) = nullptr;
        void (*mBeforeGlobals)(ESMStore&) = nullptr;
        void (*mAfterValidation)(World&) = nullptr;
    };
}

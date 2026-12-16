#ifndef OPENMW_WORLD_RESTOREBINDINGS_H
#define OPENMW_WORLD_RESTOREBINDINGS_H

#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwrender/animation.hpp>

namespace MWMechanics { class OblivionCombatService; }

namespace MWWorld
{
    struct World::OblivionGetUpResources
    {
        using Resource = std::shared_ptr<const MWRender::Animation::NativeIdleResource>;
        std::shared_ptr<MWRender::NativeIdleResourceCache> mCache;
        std::map<ESM::FormKey, std::pair<ESM4::RuntimeGetUpIdle, Resource>> mActors;
        // Source provenance can outlive the native loaded info when a cloned
        // NI remains in its manager/cache after the final request is destroyed.
        std::map<ESM::FormKey, std::map<std::uint64_t, Resource>> mGraphs;
        std::map<ESM::FormKey, std::map<std::uint64_t, Resource>> mLoadedInfos;
    };

    struct NativePhysicalBindings
    {
        std::vector<std::string> mModels;
        std::vector<MWPhysics::NativeRagdollSnapshotBinding> mBindings;
        NativePhysicalBindings() = default;
        NativePhysicalBindings(const NativePhysicalBindings&) = delete;
        NativePhysicalBindings& operator=(const NativePhysicalBindings&) = delete;
        NativePhysicalBindings(NativePhysicalBindings&&) noexcept = default;
        NativePhysicalBindings& operator=(NativePhysicalBindings&&) noexcept = default;
    };

    void synchronizeOblivionCalendarGlobals(Globals& globals);
    std::optional<ESM4::ActorDrawState> savedActorDrawState(
        const ESMStore& store, const Ptr& actor, const ESM4::RuntimeState& state);
    NativePhysicalBindings resolveNativePhysicalBindings(MWPhysics::PhysicsSystem& physics,
        const MWMechanics::OblivionCombatService& service, const ESM4::RuntimeState& state,
        const Ptr& player, const VFS::Manager* vfs);
}

#endif

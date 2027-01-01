#pragma once

#include "scene.hpp"
#include "doorstate.hpp"

#include <optional>

#include <components/vfs/pathutil.hpp>

namespace ESM4 { struct Cell; }
namespace MWRender { class Camera; class Objects; }

namespace MWWorld
{
    struct FocusQuery
    {
        float mMaxDistance;
        float mCameraDistance;
        bool mInGui;
        bool mIgnorePlayer;
        bool mIgnoreTerrain;
        bool mHitSurface;
        bool mUseDefaultReach;
    };

    // Static lifetime. The live scene and any staged replacement share only
    // policy. Each call uses the world, navigator and cell of that scene.
    struct SceneRules
    {
        void (*mConfigureObjects)(MWRender::Objects&) = nullptr;
        void (*mConfigureCamera)(MWRender::Camera&) = nullptr;
        osg::Quat (*mActorRotation)(const ConstPtr&) = nullptr;
        bool (*mRestoreObject)(const World&, const Ptr&, MWRender::Objects&, MWPhysics::PhysicsSystem&,
            const VFS::Path::Normalized&, const osg::Quat&) = nullptr;
        void (*mAfterInsert)(const World&, const Ptr&) = nullptr;
        void (*mRetain)(World&) = nullptr;
        void (*mRecordCellDeparture)(World&, CellStore&) = nullptr;
        void (*mResetCell)(World&, CellStore&) = nullptr;
        void (*mBeforeInsertCell)(World&, CellStore&) = nullptr;
        void (*mLoadPathgrid)(World&, DetourNavigator::Navigator&, const ESM4::Cell&) = nullptr;
        void (*mUnloadPathgrid)(World&, DetourNavigator::Navigator&, const ESM4::Cell&,
            const DetourNavigator::UpdateGuard*) = nullptr;
        void (*mRefreshPathgrid)(World&, DetourNavigator::Navigator&, const Scene::CellStoreCollection&,
            const ESM::FormKey&) = nullptr;
        bool (*mAnimateDoor)(World&, const Ptr&, std::optional<DoorState>) = nullptr;
        Ptr (*mRefineFocus)(World&, MWPhysics::PhysicsSystem*, const FocusQuery&, Ptr, float& distance) = nullptr;
        bool mLimitInteriorDrop = false;
        bool mLimitActorDrop = false;
    };
}

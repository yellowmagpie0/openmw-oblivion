#pragma once

#include <algorithm>
#include <atomic>

namespace Settings
{
    // A profile may supply additional scene quality controls. Cull and
    // resource loading threads need a snapshot, never the settings parser.
    struct SceneDetail
    {
        std::atomic<float> mTreeDistance{ 0 };
        std::atomic<float> mActorDistance{ 0 };
        std::atomic<float> mItemDistance{ 0 };
        std::atomic<float> mObjectDistance{ 0 };
        std::atomic<int> mTextureMip{ 0 };
        std::atomic<int> mIndoorShadowDistance{ 0 };
        std::atomic<bool> mBuildings{ true };
        std::atomic<bool> mTrees{ true };
        std::atomic<bool> mGrassShadows{ false };
        std::atomic<bool> mCanopyShadows{ true };
        std::atomic<bool> mShadowFiltering{ true };
        std::atomic<bool> mWindowReflections{ true };
        std::atomic<bool> mBloodDecals{ true };

        // Full detail delegates to the camera's far plane. Keep objects
        // within reach even at the lowest distance setting.
        static float distance(int percent, float farPlane)
        {
            if (percent >= 100)
                return 0;
            return 512.f + (std::max(512.f, farPlane) - 512.f) * std::max(0, percent) / 100;
        }

        static SceneDetail* active() { return sActive; }

        // The session outlives the viewer and all its loading threads.
        void install() { sActive = this; }
        ~SceneDetail()
        {
            if (sActive == this)
                sActive = nullptr;
        }

    private:
        inline static SceneDetail* sActive = nullptr;
    };
}

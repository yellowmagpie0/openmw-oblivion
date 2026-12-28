#pragma once

#include <algorithm>
#include <atomic>

namespace Settings
{
    // A profile may supply additional scene quality controls. Cull and
    // resource loading threads need a snapshot, never the settings parser.
    struct SceneDetail
    {
        enum class Quality
        {
            Off,
            Low,
            High
        };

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
        std::atomic<Quality> mShadowFiltering{ Quality::High };
        std::atomic<bool> mWindowReflections{ true };
        std::atomic<Quality> mBloodDecals{ Quality::High };

        static bool showBloodDecal(Quality level, float distance)
        {
            // At low detail only keep nearby decals. High detail leaves
            // the draw distance entirely to the scene's ordinary culling.
            return level == Quality::High || (level == Quality::Low && distance <= 2048.f);
        }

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

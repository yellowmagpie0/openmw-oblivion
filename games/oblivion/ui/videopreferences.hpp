#pragma once

#include <components/settings/scenedetail.hpp>
#include <components/settings/settings.hpp>
#include <components/settings/values.hpp>

namespace Oblivion::Ui
{
    struct VideoQuality
    {
        std::string_view mSetting;
        std::string_view mOldToggle;

        Settings::SceneDetail::Quality get() const
        {
            using Settings::Manager;
            using Quality = Settings::SceneDetail::Quality;
            // Profiles written with a checkbox used the full effect when enabled.
            const int fallback = Manager::getOrDefault<bool>(mOldToggle, "Oblivion", true) ? 2 : 0;
            return static_cast<Quality>(std::clamp(Manager::getOrDefault<int>(mSetting, "Oblivion", fallback), 0, 2));
        }

        void set(int level) const { Settings::Manager::setInt(mSetting, "Oblivion", level); }
    };

    inline constexpr VideoQuality bloodDecals{ "blood decal quality", "blood decals" };
    inline constexpr VideoQuality shadowFiltering{ "shadow filter quality", "shadow filtering" };

    inline void loadVideoPreferences(Settings::SceneDetail& detail)
    {
        using Settings::Manager;
        const auto distance = [](std::string_view name) {
            return Settings::SceneDetail::distance(
                Manager::getOrDefault<int>(name, "Oblivion", 100), Settings::camera().mViewingDistance.get());
        };
        detail.mTreeDistance = distance("tree distance");
        detail.mActorDistance = distance("actor distance");
        detail.mItemDistance = distance("item distance");
        detail.mObjectDistance = distance("object distance");
        detail.mTextureMip = std::clamp(Manager::getOrDefault<int>("texture mip", "Oblivion", 0), 0, 2);
        detail.mIndoorShadowDistance = 512 * std::clamp(Manager::getOrDefault<int>("indoor shadows", "Oblivion", 8), 1, 16);
        detail.mBuildings = Manager::getOrDefault<bool>("distant buildings", "Oblivion", true);
        detail.mTrees = Manager::getOrDefault<bool>("distant trees", "Oblivion", true);
        detail.mGrassShadows = Manager::getOrDefault<bool>("grass shadows", "Oblivion", false);
        detail.mCanopyShadows = Manager::getOrDefault<bool>("canopy shadows", "Oblivion", true);
        detail.mShadowFiltering = shadowFiltering.get();
        detail.mWindowReflections = Manager::getOrDefault<bool>("window reflections", "Oblivion", true);
        detail.mBloodDecals = bloodDecals.get();
    }
}

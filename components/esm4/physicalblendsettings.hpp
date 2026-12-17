#ifndef OPENMW_ESM4_PHYSICALBLENDSETTINGS_H
#define OPENMW_ESM4_PHYSICALBLENDSETTINGS_H

#include "physicalmotion.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ESM4
{
    // Initial values before loading authored settings.
    struct PhysicalBlendCollisionState
    {
        std::uint16_t mFlags = 0x41;
        PhysicalBlendGains mGains{0.f, 1.f};
        std::uint32_t mRequestedMotion = 8;
    };

    using PhysicalBlendGainTable = std::array<PhysicalBlendGains, 32>;
    inline constexpr PhysicalBlendGainTable InitialPhysicalBlendGainTable = [] {
        PhysicalBlendGainTable result{};
        for (auto& gains : result)
            gains = {1.f, 1.f};
        return result;
    }();

    // HIT configuration is a different table from the all-one post-link
    // table above. Settings are already parsed by the configuration adapter.
    struct PhysicalHitBlendSettings
    {
        PhysicalBlendGains mHead{.4f, .6f};
        PhysicalBlendGains mBody{1.f, 1.f};
        PhysicalBlendGains mSpine1{.6f, .8f};
        PhysicalBlendGains mSpine2{.5f, .7f};
        PhysicalBlendGains mLUpperArm{.2f, .5f};
        PhysicalBlendGains mLForeArm{1.f, 1.f};
        PhysicalBlendGains mLHand{1.f, 1.f};
        PhysicalBlendGains mRUpperArm{.2f, .5f};
        PhysicalBlendGains mRForeArm{1.f, 1.f};
        PhysicalBlendGains mRHand{1.f, 1.f};
        float mMinimumHierarchy = .3f;
        float mMinimumVelocity = .95f;
    };

    inline constexpr PhysicalBlendGainTable InitialPhysicalHitBlendGainTable = [] {
        PhysicalBlendGainTable result{};
        for (auto& gain : result)
            gain = {.2f, .9f};
        result[1] = {.3f, .9f};
        for (std::size_t i : {2u, 3u, 4u})
            result[i] = {.2f, .8f};
        for (std::size_t i : {5u, 6u, 7u, 11u, 12u, 13u})
            result[i] = {.4f, .9f};
        result[22] = {1.f, 1.f};
        return result;
    }();

    struct PhysicalHitBlendConfiguration
    {
        PhysicalBlendGainTable mGains;
        float mMinimumHierarchy;
        float mMinimumVelocity;
    };

    // Preserve unconfigured body IDs, including ID22. Finite raw gains and
    // minima are stored without clamping; this does not parse/discover INI files.
    PhysicalHitBlendConfiguration resolvePhysicalHitBlendConfiguration(
        const PhysicalBlendGainTable& previous, const PhysicalHitBlendSettings& settings);

    struct PhysicalBlendFloatSettingResult
    {
        float mValue;
        bool mAccepted;
    };

    PhysicalBlendFloatSettingResult readPhysicalBlendFloatSetting(
        float previous, std::optional<std::string_view> processedProfileValue);

    PhysicalBlendCollisionState resolvePhysicalBlendCollisionAfterLink(
        PhysicalBlendCollisionState loaded, bool hasResolvedBody, std::uint32_t packedFilter,
        const PhysicalBlendGainTable& resolvedGains);

    // Original BlendSettings.ini HIT values, not TES4 GMSTs. Configuration
    // import supplies explicit finite overrides to the table resolver.
    struct PhysicalBlendDurationSettings
    {
        float mGetUpTime = 1.f;
        float mKnockdownTime = 0.25f;
    };

    struct PhysicalBlendDurationTables
    {
        std::array<float, 32> mGetUp;
        std::array<float, 32> mKnockdown;
    };

    inline constexpr PhysicalBlendDurationTables InitialPhysicalBlendDurationTables = [] {
        PhysicalBlendDurationTables result{};
        for (std::size_t i = 0; i < 32; ++i)
        {
            result.mGetUp[i] = i < 25 ? 1.f : -1.f;
            result.mKnockdown[i] = i < 25 ? 0.25f : -1.f;
        }
        return result;
    }();

    // Negative entries stay disabled across settings updates.
    PhysicalBlendDurationTables resolvePhysicalBlendDurationTables(
        const PhysicalBlendDurationTables& previous, const PhysicalBlendDurationSettings& settings);

    // Keep the HIT settings as strings until both gains can be parsed together.
    struct PhysicalHitBlendProfile
    {
        std::array<std::string, 10> mGains{
            "1.0, 1.0", "1.0, 1.0", "0.2, 0.5", "1.0, 1.0", "1.0, 1.0",
            "0.2, 0.5", "0.5, 0.7", "0.6, 0.8", "1.0, 1.0", "0.4, 0.6"};
        PhysicalBlendDurationSettings mDurations;
        float mMinimumHierarchy = .3f;
        float mMinimumVelocity = .95f;
    };

    struct PhysicalHitBlendProfileValues
    {
        std::array<std::optional<std::string_view>, 10> mGains;
        std::optional<std::string_view> mGetUpTime;
        std::optional<std::string_view> mKnockdownTime;
        std::optional<std::string_view> mMinimumHierarchy;
        std::optional<std::string_view> mMinimumVelocity;
    };

    struct PhysicalHitBlendProfileConfiguration
    {
        PhysicalHitBlendProfile mProfile;
        PhysicalHitBlendConfiguration mHit;
        PhysicalBlendDurationTables mDurations;
    };

    // The caller resolves the bare VERSION query separately from processed
    // text read from the prefixed collection path. Version<14 skips all profile
    // reads but still runs the HIT producers. Return an owned candidate: no
    // partial publication if any supported float input is nonfinite.
    PhysicalHitBlendProfileConfiguration loadPhysicalHitBlendProfile(
        const PhysicalHitBlendProfile& previous, const PhysicalBlendGainTable& previousGains,
        const PhysicalBlendDurationTables& previousDurations, std::uint32_t version,
        const PhysicalHitBlendProfileValues& processedValues);

    struct PhysicalDefaultBlendProfile
    {
        // Head through BackWeapon map to IDs1-21; PonyTail maps to23.
        std::array<std::string, 22> mGains = [] {
            std::array<std::string, 22> result;
            result.fill("1.0, 1.0");
            result[12] = "1.0f, 1.0"; // Original compiled RHand literal.
            return result;
        }();
        float mHighTranslation = .07f;
        float mHighRotation = .005f;
        float mLowTranslation = .7f;
        float mLowRotation = .2f;
        float mPassOutTime = 1.2f;
        float mPassOutForce = -10.f;
    };

    struct PhysicalQuadHitBlendProfile
    {
        // RCalf, RThigh, RForeArm, RUpperArm, LCalf, LThigh, LForeArm,
        // LUpperArm, Spine2, Spine1, Body, Head: original setting-object order.
        std::array<std::string, 12> mGains = [] {
            std::array<std::string, 12> result;
            result.fill("1.0, 1.0");
            result[11] = "0.3, 0.9";
            return result;
        }();
    };

    inline constexpr PhysicalBlendGainTable InitialPhysicalQuadHitBlendGainTable = [] {
        PhysicalBlendGainTable result{};
        for (auto& gain : result)
            gain = {.2f, .9f};
        result[1] = {.3f, .9f};
        for (std::size_t i = 2; i <= 16; ++i)
            result[i] = {1.f, 1.f};
        result[22] = {1.f, 1.f};
        return result;
    }();

    struct PhysicalBlendProfiles
    {
        PhysicalHitBlendProfile mHit;
        PhysicalDefaultBlendProfile mDefault;
        PhysicalQuadHitBlendProfile mQuadHit;
    };

    struct PhysicalBlendProfilesValues
    {
        PhysicalHitBlendProfileValues mHit;
        std::array<std::optional<std::string_view>, 22> mDefaultGains;
        std::array<std::optional<std::string_view>, 12> mQuadHitGains;
        std::optional<std::string_view> mHighTranslation;
        std::optional<std::string_view> mHighRotation;
        std::optional<std::string_view> mLowTranslation;
        std::optional<std::string_view> mLowRotation;
        std::optional<std::string_view> mPassOutTime;
        std::optional<std::string_view> mPassOutForce;
    };

    struct PhysicalBlendProfilesConfiguration
    {
        PhysicalBlendProfiles mProfiles;
        PhysicalBlendGainTable mPostLink = InitialPhysicalBlendGainTable;
        PhysicalHitBlendConfiguration mHit{InitialPhysicalHitBlendGainTable, .3f, .95f};
        PhysicalBlendGainTable mQuadHit = InitialPhysicalQuadHitBlendGainTable;
        PhysicalBlendDurationTables mDurations = InitialPhysicalBlendDurationTables;
    };

    PhysicalBlendProfilesConfiguration loadPhysicalBlendProfiles(
        const PhysicalBlendProfilesConfiguration& previous, std::uint32_t version,
        const PhysicalBlendProfilesValues& processedValues);

    struct PhysicalTransitionBlend
    {
        std::array<PhysicalBlendKey, 2> mKeys;
        float mStartKey;
        float mStopKey;
        std::uint16_t mControllerFlags;
        PhysicalBlendClock mClock;
    };
    using PhysicalKnockdownBlend = PhysicalTransitionBlend;

    PhysicalKnockdownBlend preparePhysicalKnockdownBlend(PhysicalBlendGains current,
        float duration, float startKey, std::uint16_t controllerFlags, PhysicalBlendClock previousClock);

    // GetUp blends from zero to the configured default gains.
    PhysicalTransitionBlend preparePhysicalGetUpBlend(PhysicalBlendGains configured,
        float duration, float startKey, std::uint16_t controllerFlags, PhysicalBlendClock previousClock);

    struct PhysicalBlendKeyBounds
    {
        float mStartKey, mStopKey;
    };

    // Use the first and last keys as the inherited bounds.
    PhysicalBlendKeyBounds resolvePhysicalBlendKeyBounds(
        PhysicalBlendKeyBounds previous, std::span<const PhysicalBlendKey> keys);

    struct PhysicalBlendControllerState
    {
        PhysicalBlendTiming mTiming{0, 1.f, 0.f, 0.f, 0.f};
        std::vector<PhysicalBlendKey> mKeys;
        PhysicalBlendClock mClock;
        std::uint32_t mCursor = 0;
        PhysicalBlendGains mCachedGains{-1.f, -1.f};
        std::uint32_t mSetupState = 0;
        friend bool operator==(const PhysicalBlendControllerState&, const PhysicalBlendControllerState&) = default;
    };

    PhysicalBlendControllerState preparePhysicalHitBlendController(
        const PhysicalBlendControllerState& previous, PhysicalBlendGains current, PhysicalBlendGains configured);

    struct PhysicalBlendControllerUpdate
    {
        PhysicalBlendControllerState mController;
        PhysicalBlendTimeCache mTimeCache;
        std::optional<PhysicalBlendGains> mTargetGains;
        bool mRemoveVelocityController;
    };

    PhysicalBlendControllerUpdate advancePhysicalBlendController(const PhysicalBlendControllerState& controller,
        const PhysicalBlendTimeCache& timeCache, bool hasTarget, std::optional<PhysicalBlendGains> targetGains,
        bool hasVelocityController, float inputTime);

    // The body ID is bits8..12 of the packed native world-object filter.
    // Negative results mean native transition setup skips that body.
    float physicalBlendDurationForFilter(
        const PhysicalBlendDurationTables& tables, std::uint32_t filter, bool getUp);
}

#endif

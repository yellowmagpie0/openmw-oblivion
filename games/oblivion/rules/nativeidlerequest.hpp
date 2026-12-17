#ifndef OPENMW_COMPONENTS_ESM4_NATIVEIDLEREQUEST_H
#define OPENMW_COMPONENTS_ESM4_NATIVEIDLEREQUEST_H

#include "sequencegroup.hpp"
#include <games/oblivion/rules/processcodes.hpp>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace ESM4
{
    // Policy1/logical-slot5 request protocol. Identities are caller-owned
    // references to requests/resources/sequences, not combat contact IDs.
    // Zero is a null native pointer; distinct requests may share a sequence.
    namespace IdleStatus
    {
        enum Code : std::uint32_t { Loading, Ready, Playing, Completed };
    }

    struct NativeIdleRequest
    {
        std::uint64_t mIdentity = 0;
        std::uint64_t mResource = 0;
        std::uint64_t mSequence = 0;
        std::uint32_t mStatus = IdleStatus::Loading;
        bool mActorBound = false;
        friend bool operator==(const NativeIdleRequest&, const NativeIdleRequest&) = default;
    };

    struct NativeIdleRequestSlots
    {
        std::optional<NativeIdleRequest> mPrimary;
        std::optional<NativeIdleRequest> mSecondary;
        std::array<std::optional<NativeIdleRequest>, 2> mRetired;
        friend bool operator==(const NativeIdleRequestSlots&, const NativeIdleRequestSlots&) = default;
    };

    // The caller owns resource acquisition, reference counts and NI playback.
    // These operations publish no live objects or actor state.
    NativeIdleRequest makeNativeIdleRequest(std::uint64_t identity, std::uint64_t loadedResource);
    NativeIdleRequest acceptNativeIdleRequestResource(const NativeIdleRequest& request, std::uint64_t resource);

    enum class NativeIdleRequestEffectKind { RetireSequence, DestroyRequest };
    struct NativeIdleRequestEffect
    {
        NativeIdleRequestEffectKind mKind;
        NativeIdleRequest mRequest;
        friend bool operator==(const NativeIdleRequestEffect&, const NativeIdleRequestEffect&) = default;
    };
    struct NativeIdleRequestSlotChange
    {
        NativeIdleRequestSlots mSlots;
        // Apply in order to a staged ownership graph before publishing it.
        std::vector<NativeIdleRequestEffect> mEffects;
    };
    // Retire the matching primary without disturbing other residents.
    NativeIdleRequestSlotChange replaceNativeIdleRequest(const NativeIdleRequestSlots& slots,
        std::uint64_t residentSlot0, std::optional<NativeIdleRequest> replacement);
    NativeIdleRequestSlotChange clearNativeIdleRequest(const NativeIdleRequestSlots& slots,
        std::uint64_t residentSlot0, bool clearSecondary, bool immediate);

    struct NativeIdleRequestStart
    {
        NativeIdleRequest mRequest;
        std::int16_t mAction;
        std::uint64_t mActionSequence;
        bool mStarted;
    };
    NativeIdleRequestStart startNativeIdleRequest(const NativeIdleRequest& request,
        bool registered, std::uint64_t selectedSequence, std::int16_t action, std::uint64_t actionSequence);

    struct NativeIdleRequestCompletion
    {
        NativeIdleRequest mRequest;
        std::int16_t mAction;
        bool mCompleted;
    };
    // Missing and inactive sequences both count as complete.
    NativeIdleRequestCompletion completeNativeIdleRequest(const NativeIdleRequest& request,
        std::optional<std::uint32_t> sequenceState, std::int16_t action);
    bool nativeIdleRequestReady(const NativeIdleRequestSlots& slots) noexcept;
    bool nativeIdleRequestDone(const NativeIdleRequestSlots& slots) noexcept;

    struct NativeIdleRequestDestruction
    {
        std::uint64_t mDetachSequence = 0;
        // Cancel the loader job using the request's key.
        bool mCancelPendingLoad = false;
        // Resulting cache mutation. Native can repeat a group erasure;
        // the second erase has no entry left to remove.
        bool mEraseCacheGroup = false;
        std::uint16_t mCacheGroup = SequenceGroup::Missing;
        std::int16_t mAction = ESM4::ProcessAction::Idle;
        std::uint64_t mActionSequence = 0;
    };
    NativeIdleRequestDestruction destroyNativeIdleRequest(const NativeIdleRequest& request,
        std::optional<std::uint16_t> resourceGroup, std::optional<std::uint64_t> cachedSequence,
        std::int16_t action, std::uint64_t actionSequence);
}

#endif

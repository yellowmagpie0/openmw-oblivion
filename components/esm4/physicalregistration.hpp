#ifndef OPENMW_ESM4_PHYSICALREGISTRATION_H
#define OPENMW_ESM4_PHYSICALREGISTRATION_H

#include <cstdint>
#include <cstddef>
#include <optional>
#include <span>
#include <vector>

namespace ESM4
{
    enum class PhysicalBodyWorldMembership : std::uint8_t { Absent, Desired, Other };

    struct PhysicalBodyBlendRegistration
    {
        float mHierarchyGain, mVelocityGain;
        std::int32_t mCounter;
        bool mRegistrationOverride;
        friend bool operator==(const PhysicalBodyBlendRegistration&, const PhysicalBodyBlendRegistration&) = default;
    };

    struct PhysicalBodyRegistrationPlan
    {
        bool mRemoveCurrentWorld, mAddDesiredWorld;
        bool mRememberDesiredWorld, mDeferred, mReturnsTrue;
        friend bool operator==(const PhysicalBodyRegistrationPlan&, const PhysicalBodyRegistrationPlan&) = default;
    };

    PhysicalBodyRegistrationPlan resolvePhysicalBodyRegistration(PhysicalBodyWorldMembership membership,
        const std::optional<PhysicalBodyBlendRegistration>& blend);

    enum class PhysicalBlendCounterOperation : std::uint8_t { Increment, Decrement };
    enum class PhysicalBlendCounterSceneOperation : std::uint8_t { None, DirectSync, Virtual64Update };

    struct PhysicalBlendCounterState
    {
        std::int32_t mCounter;
        std::uint16_t mCollisionFlags;
        friend bool operator==(const PhysicalBlendCounterState&, const PhysicalBlendCounterState&) = default;
    };

    struct PhysicalBlendCounterContext
    {
        std::int32_t mRawMode;
        bool mHasBodyWrapper, mHasNativeBody;
        std::uint32_t mPackedFilter;
        bool mHasRememberedWorldOwner;
    };

    struct PhysicalBlendCounterStep
    {
        PhysicalBlendCounterState mState;
        PhysicalBlendCounterSceneOperation mSceneOperation;
        bool mRequestNormalBodyRegistration;
        friend bool operator==(const PhysicalBlendCounterStep&, const PhysicalBlendCounterStep&) = default;
    };

    // Counter overflow wraps independently of the flags.
    PhysicalBlendCounterStep resolvePhysicalBlendCounterStep(PhysicalBlendCounterState state,
        PhysicalBlendCounterOperation operation, const PhysicalBlendCounterContext& context);

    struct PhysicalRegistrationBody
    {
        bool mRegistered = false;
        std::uint32_t mPackedFilter = 0;
        bool mHasRememberedWorldOwner = false;
        std::optional<PhysicalBodyBlendRegistration> mBlend;
        std::vector<std::size_t> mAssociatedConstraints;
        friend bool operator==(const PhysicalRegistrationBody&, const PhysicalRegistrationBody&) = default;
    };

    struct PhysicalRegistrationConstraint
    {
        std::size_t mBodyA, mBodyB;
        bool mRegistered;
        friend bool operator==(const PhysicalRegistrationConstraint&, const PhysicalRegistrationConstraint&) = default;
    };

    struct PhysicalRegistrationGraph
    {
        std::vector<PhysicalRegistrationBody> mBodies;
        std::vector<PhysicalRegistrationConstraint> mConstraints;
        friend bool operator==(const PhysicalRegistrationGraph&, const PhysicalRegistrationGraph&) = default;
    };

    enum class PhysicalRegistrationEventKind : std::uint8_t
    {
        NormalBodyRequest, ForcedBodyRequest, ConstraintRequest, BodyAdded,
        BodyRemoved, IncidentConstraintRemoved, ConstraintAdded, ForcedAdmissionDiagnostic,
    };

    struct PhysicalRegistrationEvent
    {
        PhysicalRegistrationEventKind mKind;
        // Body index for body events, constraint index otherwise.
        std::size_t mIndex;
        // The filter at admission, before any later removal/re-admission.
        std::uint32_t mPackedFilter = 0;
        friend bool operator==(const PhysicalRegistrationEvent&, const PhysicalRegistrationEvent&) = default;
    };

    struct PhysicalRegistrationGraphPlan
    {
        PhysicalRegistrationGraph mGraph;
        std::vector<PhysicalRegistrationEvent> mEvents;
        std::vector<unsigned char> mReturnsTrue;
    };

    // Stage ordered normal body requests against one resolved World, with all
    // endpoint wrappers present and World operation gates/queues zero. Follow
    // actual authored lists; do not add an undirected graph closure. Retain
    // removals/re-admissions even when final membership is unchanged.
    // Validates every endpoint, association and initial membership before work.
    // A bounded iterative traversal throws length_error on exhaustion, leaving
    // input untouched. No partial result is published; a native nonreturning
    // prefix is not treated as a completed plan. No solver, queue, scene,
    // low-velocity sleep or callback list mutation is implemented here.
    PhysicalRegistrationGraphPlan preparePhysicalRegistrationGraph(const PhysicalRegistrationGraph& graph,
        std::span<const std::size_t> normalRequests, std::size_t operationLimit = 4096);
}

#endif

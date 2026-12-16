#pragma once

#include "../mwworld/ptr.hpp"

#include <components/esm4/aiconditions.hpp>
#include <components/esm4/detection.hpp>
#include <components/esm4/runtimestate.hpp>

#include <functional>
#include <optional>
#include <span>

namespace MWMechanics
{
    // Native package operations used by placement, travel and combat.
    // Per-actor and per-frame updates stay with the concrete session.
    class ActorPackages
    {
    public:
        virtual ~ActorPackages() = default;

        struct DialogueConditionInputs
        {
            // Original raw CRT sample, before modulo100. A supplied context
            // without a draw provider rejects a reached random condition.
            std::function<unsigned()> mRandomDraw;
            // nullopt uses the normal native query. A supplied MissingContext
            // rejects an expired projection instead of reading pre-hit state.
            std::function<std::optional<ESM4::ConditionValue>(const MWWorld::Ptr&, std::uint8_t)> mActorValue;
        };

        virtual bool handles(const MWWorld::ConstPtr& actor) const = 0;
        virtual void onExternalPlacement(const MWWorld::Ptr& actor) = 0;
        virtual void applyPendingDoorLockProjection(const MWWorld::Ptr& door) = 0;
        virtual void fastForward(float gameHours) = 0;
        virtual bool evaluatePackage(const MWWorld::Ptr& actor) = 0;
        virtual bool isPackageWaiting(const ESM::FormKey& package) const = 0;
        virtual bool isHorse(const MWWorld::ConstPtr& actor) const = 0;
        virtual bool mountHorse(const MWWorld::Ptr& rider, const MWWorld::Ptr& horse) = 0;
        virtual bool dismountHorse(const MWWorld::Ptr& rider) = 0;
        virtual const ESM4::RuntimeActorAiState* state(const MWWorld::ConstPtr& actor) const = 0;
        virtual const ESM4::RuntimeActorAiState* state(const ESM::FormKey& actor) const = 0;
        virtual bool referenceInCell(const ESM::FormKey& reference, const ESM::FormKey& cell) const = 0;
        virtual bool isRestrained(const MWWorld::ConstPtr& actor) const = 0;
        virtual bool isRidingHorse(const MWWorld::ConstPtr& actor) const = 0;
        virtual ESM4::ConditionResult evaluateNativeIdleConditions(const MWWorld::Ptr& actor,
            std::span<const ESM4::PackageCondition> conditions, const DialogueConditionInputs& inputs) const = 0;
        virtual ESM4::DetectionResult detection(const MWWorld::ConstPtr& observer, const MWWorld::ConstPtr& target) const = 0;
        virtual MWWorld::Ptr resolveReference(const ESM::FormKey& key) const = 0;
        virtual void approachCombatTarget(const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float duration) = 0;
        virtual void retreatFromCombatTarget(const MWWorld::Ptr& actor, const MWWorld::Ptr& target, float duration) = 0;
        virtual void clearCombatRoute(const MWWorld::Ptr& actor) = 0;
        virtual void capture(ESM4::RuntimeState& state) const = 0;
    };
}

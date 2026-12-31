#ifndef OPENMW_MWMECHANICS_OBLIVIONAIDESTINATION_H
#define OPENMW_MWMECHANICS_OBLIVIONAIDESTINATION_H

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <vector>
#include <set>
#include <span>

#include <osg/Vec3f>

#include <components/esm4/loadpack.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/pathgriddata.hpp>

namespace MWMechanics
{
    inline constexpr float sOblivionFurnitureUseDistance = 128.f;

    // A one-way descent is not a walking edge. Only consider a nearby
    // platform above this particular Travel goal, never the reverse trip.
    inline bool oblivionTravelDropApproach(const ESM4::AIPackage& package, const osg::Vec3f& platform,
        const osg::Vec3f& goal, float approachDistance)
    {
        const auto delta = platform - goal;
        // Approach the edge of the authored arrival area. Its radius does
        // not increase the height of a drop the planner may consider.
        const float reach = approachDistance + std::max(0, package.mLocationData.mRadius);
        return package.mPackageType == ESM4::AIPackageType::Travel
            && package.mPackageFlags.has(ESM4::PackageFlag::AllowFalls)
            && delta.z() > 64.f && delta.z() <= approachDistance
            && delta.x() * delta.x() + delta.y() * delta.y() <= reach * reach;
    }

    inline bool oblivionAmbushGreetingInRange(
        const osg::Vec3f& target, const std::optional<osg::Vec3f>& location, std::int32_t radius)
    {
        return !location || radius <= 0 || (target - *location).length() <= radius;
    }

    inline bool oblivionResidentTargetNeedsRepath(const ESM::FormKey& previousTarget,
        const ESM::FormKey& target, const ESM::FormKey& previousCell, const ESM::FormKey& cell,
        const osg::Vec3f& previousDestination, const osg::Vec3f& destination, float repathSeconds,
        bool continuingDescent)
    {
        // Rebuilding an exhausted partial path can project the actor back
        // onto its platform before an allowed descent finishes. Keep that
        // physical movement until its target/context changes or it loses the
        // fall permission or downward separation.
        return previousTarget != target || previousCell != cell || (repathSeconds == 0.f && !continuingDescent)
            || (destination - previousDestination).length2() > 64.f * 64.f;
    }

    // A replan can start behind the actor at a doorway or across an exterior
    // cell edge. Keep the next shared waypoint on a continuous approach.
    inline std::size_t oblivionTargetRouteCursor(std::span<const osg::Vec3f> previous, std::size_t cursor,
        std::span<const osg::Vec3f> route, bool sameCell, bool linkedExterior)
    {
        if ((!sameCell && !linkedExterior) || cursor >= previous.size())
            return 0;
        for (std::size_t i = 0; i < route.size(); ++i)
            if ((previous[cursor] - route[i]).length2() <= 1.f)
                return i;
        return 0;
    }

    inline std::optional<osg::Vec3f> oblivionResidentTargetStep(std::span<const osg::Vec3f> route,
        std::size_t cursor, const osg::Vec3f& position, const osg::Vec3f& destination,
        ESM4::PackageFlags flags, bool visible)
    {
        if (cursor < route.size())
            return route[cursor];
        // An isolated platform may have no navigation points at all. The
        // authored fall permission still permits pursuing a visible target
        // below it through ordinary movement and gravity. A consumed nonempty
        // approach may also finish around an occluding platform edge. Requiring
        // fresh sight there can strand the actor at the projected route end.
        // The waypoint height allowance must not end a planned drop midway:
        // replanning there can steer the actor back onto its upper platform.
        // Finish that approach near the target floor instead.
        const float minimumDrop = route.empty() ? 64.f : 16.f;
        if (destination.z() < position.z() - minimumDrop
            && flags.has(ESM4::PackageFlag::AllowFalls) && (visible || !route.empty()))
            return destination;
        return std::nullopt;
    }

    inline bool oblivionDestinationReached(const ESM::FormKey& cell, const osg::Vec3f& position,
        const ESM::FormKey& destinationCell, const osg::Vec3f& destination, float tolerance,
        ESM4::AIPackageType type = ESM4::AIPackageType::Unknown, float travelRadius = 0.f,
        bool sharedExteriorSpace = false)
    {
        // A positive native Travel radius defines the arrival region; a
        // zero-radius marker specifies a standing place, unlike route nodes.
        // Keep the vertical allowance for authored markers below the settled
        // actor's feet, without allowing an actor to occupy a neighbour's slot.
        if (type == ESM4::AIPackageType::Travel || (travelRadius > 0.f
                && (type == ESM4::AIPackageType::UseItemAt || type == ESM4::AIPackageType::Eat
                    || type == ESM4::AIPackageType::Escort)))
        {
            const osg::Vec3f delta = position - destination;
            const float horizontal = travelRadius > 0.f ? travelRadius : std::min(16.f, tolerance);
            const bool inDestinationSpace = cell == destinationCell
                || (type == ESM4::AIPackageType::Travel && travelRadius > 0.f && sharedExteriorSpace);
            return !cell.isNull() && !destinationCell.isNull() && inDestinationSpace
                && std::isfinite(tolerance) && tolerance >= 0.f
                && std::isfinite(travelRadius) && travelRadius >= 0.f
                && std::abs(delta.z()) <= tolerance
                && delta.x() * delta.x() + delta.y() * delta.y() <= horizontal * horizontal;
        }
        if (type == ESM4::AIPackageType::Sleep)
        {
            const auto delta = position - destination;
            return !cell.isNull() && cell == destinationCell && std::isfinite(tolerance)
                && std::abs(delta.z()) <= tolerance
                && delta.length2() <= sOblivionFurnitureUseDistance * sOblivionFurnitureUseDistance;
        }
        return !cell.isNull() && cell == destinationCell && std::isfinite(tolerance) && tolerance >= 0.f
            && (position - destination).length2() <= tolerance * tolerance;
    }

    inline bool oblivionFollowDestinationReached(const ESM::FormKey& targetCell,
        const osg::Vec3f& targetPosition, const ESM::FormKey& destinationCell,
        const osg::Vec3f& destination, std::int32_t radius)
    {
        return radius >= 0 && oblivionDestinationReached(targetCell, targetPosition,
            destinationCell, destination, 64.f, ESM4::AIPackageType::Travel,
            static_cast<float>(radius));
    }

    inline constexpr float sOblivionPathgridVerticalTolerance = 64.f;

    // Resident fallback paths must reach the interior of a corner before
    // turning toward its successor. Authored node Z can differ from the
    // collision surface, so keep vertical tolerance separate from XY.
    inline bool oblivionPathgridWaypointReached(
        const osg::Vec3f& position, const osg::Vec3f& waypoint, bool swimming = false)
    {
        const auto delta = position - waypoint;
        // Exterior road points can follow the seabed. A swimmer passes
        // above them at the surface and must not dive to reach the bottom.
        if (swimming && delta.z() > 0.f)
            return delta.x() * delta.x() + delta.y() * delta.y() <= 64.f * 64.f;
        return delta.x() * delta.x() + delta.y() * delta.y() <= 16.f * 16.f
            && std::abs(delta.z()) <= sOblivionPathgridVerticalTolerance;
    }

    inline bool oblivionRouteTailWithinDirectApproach(
        const osg::Vec3f& position, const osg::Vec3f& destination, float maximumDistance)
    {
        return std::isfinite(maximumDistance) && maximumDistance >= 0.f
            && (position - destination).length2() <= maximumDistance * maximumDistance;
    }

    // A paired load door's arrival point identifies the walkable side and
    // floor of its interior approach even when the nearest PGRD node lies
    // in a separate component.
    inline bool oblivionLocalDoorApproach(const osg::Vec3f& node, const osg::Vec3f& door,
        const osg::Vec3f& arrival, float maximumDistance)
    {
        const auto inward = arrival - door;
        const auto fromDoor = node - door;
        return inward.x() * fromDoor.x() + inward.y() * fromDoor.y() > 0.f
            && std::abs(node.z() - arrival.z()) <= sOblivionPathgridVerticalTolerance / 2.f
            && oblivionRouteTailWithinDirectApproach(node, arrival, maximumDistance);
    }

    inline bool oblivionRouteAffectedByOverlay(ESM4::PackagePhase phase,
        const ESM::FormKey& currentPathgrid, std::span<const ESM4::PathgridNodeKey> route,
        const std::set<ESM::FormKey>& changedPathgrids)
    {
        if (phase != ESM4::PackagePhase::Path)
            return false;
        if (changedPathgrids.contains(currentPathgrid))
            return true;
        for (const auto& node : route)
            if (changedPathgrids.contains(node.mPathgrid))
                return true;
        return false;
    }

    inline bool preserveOblivionAbstractPosition(bool dirty, bool hasObservedPosition,
        const ESM::FormKey& observedCell, const ESM::FormKey& previousObservedCell,
        const osg::Vec3f& observedPosition, const osg::Vec3f& previousObservedPosition)
    {
        return dirty && (!hasObservedPosition || (observedCell == previousObservedCell
            && (observedPosition - previousObservedPosition).length2() <= 64.f * 64.f));
    }

    // The persisted destination is the last committed route intent, not the
    // last sampled target position. Keep it fixed until cumulative movement
    // warrants a new route, including across process-tier changes and reloads.
    inline bool updateOblivionMovingDestination(
        ESM4::RuntimeActorAiState& state, const ESM::FormKey& cell, const osg::Vec3f& position)
    {
        if (state.mHasDestination && state.mDestinationCell == cell
            && (state.mDestinationPosition.asVec3() - position).length2() <= 96.f * 96.f)
            return false;

        state.mDestinationCell = cell;
        state.mDestinationPosition.pos[0] = position.x();
        state.mDestinationPosition.pos[1] = position.y();
        state.mDestinationPosition.pos[2] = position.z();
        state.mHasDestination = true;
        return true;
    }
    // Recast may route around a short authored drop through a scripted opening.
    // A nearby complete native path can steer around occluding scenery;
    // it only supplies steering points. Collision and actual contact still own
    // movement and hits. Keep the continuous route unless the improvement exceeds
    // two waypoint arrival tolerances, avoiding churn between equivalent paths.
    inline std::optional<std::vector<osg::Vec3f>> shorterOblivionPathgridApproach(
        const ESM4::PathgridService& service, const ESM::FormKey& cell,
        const osg::Vec3f& position, const osg::Vec3f& destination,
        std::span<const osg::Vec3f> continuous, const ESM::FormKey& destinationCell = {},
        const std::function<bool(const ESM::FormKey&)>& inExteriorWorld = {},
        const std::function<std::vector<ESM::FormKey>(const osg::Vec3f&, float)>& nearbyExteriorCells = {})
    {
        if (cell.isNull()) return std::nullopt;
        // Exterior grids are more widely spaced than room layouts.
        const float endpointTolerance = inExteriorWorld ? 384.f : 256.f;
        const auto anchor = [&](const ESM::FormKey& endpointCell, const osg::Vec3f& point, float radius) {
            const ESM4::PathgridPoint world{point.x(), point.y(), point.z()};
            if (const auto* graph = service.graphForCell(endpointCell))
                if (auto node = service.nearestEnabledNode(graph->pathgridKey(), world, radius))
                    return node;

            std::optional<ESM4::PathgridNodeKey> best;
            if (!inExteriorWorld || !nearbyExteriorCells)
                return best;
            // A road may be just across a cell edge from an actor's feet.
            float bestDistance = radius * radius;
            for (const auto& candidate : nearbyExteriorCells(point, radius))
            {
                const auto* graph = service.graphForCell(candidate);
                if (!graph || candidate == endpointCell || !inExteriorWorld(candidate))
                    continue;
                const auto node = service.nearestEnabledNode(graph->pathgridKey(), world, radius);
                if (!node)
                    continue;
                const auto projected = graph->worldPoint(node->mNode);
                const float distance = (osg::Vec3f(projected.mX, projected.mY, projected.mZ) - point).length2();
                if (!best || distance < bestDistance)
                {
                    best = node;
                    bestDistance = distance;
                }
            }
            return best;
        };
        auto start = anchor(cell, position, endpointTolerance);
        // A pursuer can veer off a sparse exterior road while avoiding an
        // obstacle. Try a wider start search only after checking both sides
        // of the cell edge at normal range. Keep the target tolerance tight.
        if (!start && inExteriorWorld)
            start = anchor(cell, position, 512.f);
        const auto end = anchor(destinationCell.isNull() ? cell : destinationCell, destination, endpointTolerance);
        if (!start || !end) return std::nullopt;
        const auto path = service.route(*start, *end);
        if (!path) return std::nullopt;
        std::vector<osg::Vec3f> points;
        points.reserve(path.mRoute->mNodes.size() + 1);
        for (const auto& node : path.mRoute->mNodes)
        {
            const auto* part = service.graph(node.mPathgrid);
            if (!part || (inExteriorWorld ? !inExteriorWorld(part->cellKey()) : part->cellKey() != cell))
                return std::nullopt;
            const auto point = part->worldPoint(node.mNode);
            points.emplace_back(point.mX, point.mY, point.mZ);
        }
        points.push_back(destination);
        const auto length = [&](std::span<const osg::Vec3f> route) {
            float result = 0;
            auto previous = position;
            for (const auto& point : route)
            {
                result += (point - previous).length();
                previous = point;
            }
            return result + (destination - previous).length();
        };
        if (!continuous.empty() && length(points) + 32.f >= length(continuous))
            return std::nullopt;
        return points;
    }

}

#endif

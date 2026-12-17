#include "ragdolllimits.hpp"
#include "actorragdoll.hpp"
#include "actorragdollphysics.hpp"

#include <cmath>
#include <algorithm>
#include <limits>
#include <map>
#include <stdexcept>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>

#include <components/nif/node.hpp>
#include <components/nif/controller.hpp>
#include <components/nif/physics.hpp>
#include <components/nif/data.hpp>
#include <components/misc/strings/algorithm.hpp>

namespace NifBullet
{
    namespace
    {
        void require(bool condition, const char* message)
        {
            if (!condition)
                throw std::runtime_error(std::string("Invalid actor ragdoll: ") + message);
        }

        template<class V> osg::Vec3f xyz(const V& value)
        {
            osg::Vec3f result(value[0], value[1], value[2]);
            require(std::isfinite(result.x()) && std::isfinite(result.y()) && std::isfinite(result.z()),
                "nonfinite vector");
            return result;
        }

        void nonnegative(float value)
        {
            require(std::isfinite(value) && value >= 0, "invalid nonnegative coefficient");
        }
        void positive(float value)
        {
            require(std::isfinite(value) && value > 0, "invalid positive coefficient");
        }
        using RagdollLimits::MaxShapeDepth;
        using RagdollLimits::MaxShapeNodes;

        RagdollShape loadConvexStrips(const Nif::bhkNiTriStripsShape& shape,
            const std::unordered_set<const Nif::Record*>& members)
        {
            // Small closed convex proxies (including the original Lockpick)
            // can use the existing convex-body solver. Never fill the cavities
            // of a general triangle mesh by silently taking its convex hull.
            require(shape.mData.size() == 1 && !shape.mData.front().empty()
                && members.contains(shape.mData.front().getPtr()), "convex strips require one owned geometry");
            require(shape.mScale.x() == 1 && shape.mScale.y() == 1 && shape.mScale.z() == 1,
                "unsupported convex strip scale");
            require(shape.mHavokFilters.empty() || shape.mHavokFilters.size() == 1,
                "invalid convex strip filters");
            nonnegative(shape.mRadius);
            const auto& data = shape.mData.front().get();
            require(!data.mVertices.empty() && data.mVertices.size() <= RagdollLimits::MaxStripVertices,
                "convex strip vertex budget exceeded");
            std::map<std::array<float, 3>, std::size_t> unique;
            std::vector<osg::Vec3d> vertices;
            std::vector<std::size_t> indices;
            for (const auto& point : data.mVertices)
            {
                const auto value = xyz(point);
                const auto [entry, inserted] = unique.emplace(
                    std::array{value.x(), value.y(), value.z()}, vertices.size());
                if (inserted) vertices.emplace_back(value);
                indices.push_back(entry->second);
            }
            require(vertices.size() >= RagdollLimits::MinimumHullVertices
                    && vertices.size() <= RagdollLimits::MaxUniqueVertices,
                "invalid convex strip vertex count");
            auto low = vertices.front(), high = low;
            osg::Vec3d center;
            for (const auto& point : vertices)
            {
                center += point;
                for (unsigned axis = 0; axis < 3; ++axis)
                {
                    low[axis] = std::min(low[axis], point[axis]);
                    high[axis] = std::max(high[axis], point[axis]);
                }
            }
            center /= double(vertices.size());
            const double epsilon = std::max(1e-7, (high - low).length() * 1e-6);
            std::vector<std::array<std::size_t, 3>> triangles;
            std::size_t stripIndices = 0;
            for (const auto& strip : data.mStrips)
            {
                require(strip.size() <= RagdollLimits::MaxStripIndices - stripIndices,
                    "convex strip index budget exceeded");
                stripIndices += strip.size();
                for (auto index : strip) require(index < indices.size(), "convex strip index outside geometry");
                for (std::size_t i = 2; i < strip.size(); ++i)
                {
                    std::array triangle{indices[strip[i - 2]], indices[strip[i - 1]], indices[strip[i]]};
                    if (i & 1) std::swap(triangle[1], triangle[2]);
                    const auto normal = (vertices[triangle[1]] - vertices[triangle[0]])
                        ^ (vertices[triangle[2]] - vertices[triangle[0]]);
                    // Strip connectors repeat vertices and have no surface.
                    if (normal.length2() <= epsilon * epsilon * epsilon * epsilon) continue;
                    require(
                        triangles.size() < RagdollLimits::MaxStripTriangles, "convex strip triangle budget exceeded");
                    triangles.push_back(triangle);
                }
            }
            require(triangles.size() >= RagdollLimits::MinimumClosedFaces, "convex strip has no closed volume");
            std::map<std::pair<std::size_t, std::size_t>, std::array<int, 2>> edges;
            double volume = 0;
            for (const auto& triangle : triangles)
            {
                const auto& a = vertices[triangle[0]];
                const auto& b = vertices[triangle[1]];
                const auto& c = vertices[triangle[2]];
                auto normal = (b - a) ^ (c - a);
                normal.normalize();
                double minimum = 0, maximum = 0;
                for (const auto& point : vertices)
                {
                    const double side = normal * (point - a);
                    minimum = std::min(minimum, side);
                    maximum = std::max(maximum, side);
                }
                require(minimum >= -epsilon || maximum <= epsilon, "nonconvex triangle strip proxy");
                volume += (a - center) * ((b - center) ^ (c - center));
                for (unsigned i = 0; i < 3; ++i)
                {
                    const auto from = triangle[i], to = triangle[(i + 1) % 3];
                    auto& edge = edges[{std::min(from, to), std::max(from, to)}];
                    ++edge[0]; edge[1] += from < to ? 1 : -1;
                }
            }
            for (const auto& [key, edge] : edges)
                require(edge[0] == 2 && edge[1] == 0, "open or inconsistently wound convex strip proxy");
            require(std::isfinite(volume) && std::abs(volume) > epsilon * epsilon * epsilon,
                "convex strip has no finite volume");
            RagdollHull hull{{}, shape.mRadius};
            // NiTriStripsData stores NetImmerse coordinates; ordinary Havok
            // hull vertices and the rigid body's COM use native length units.
            for (const auto& point : vertices)
                hull.mVertices.push_back(ragdollWorldToNativePosition(osg::Vec3f(point)));
            if (shape.mHavokFilters.empty()) return hull;
            const auto& filter = shape.mHavokFilters.front();
            return RagdollList{{RagdollShape{std::move(hull)}}, {{filter.mLayer, filter.mFlags, filter.mGroup}}};
        }

        void shapeBudget(const RagdollShape& source)
        {
            std::vector<std::pair<const RagdollShape*, std::size_t>> pending{{&source, 0}};
            std::size_t nodes = 0;
            while (!pending.empty())
            {
                const auto [shape, depth] = pending.back(); pending.pop_back();
                require(depth <= MaxShapeDepth && ++nodes <= MaxShapeNodes, "shape hierarchy exceeds limits");
                std::visit([&](const auto& value) {
                    using T = std::decay_t<decltype(value)>;
                    if constexpr (std::is_same_v<T, RagdollList> || std::is_same_v<T, RagdollTransform>)
                    {
                        if constexpr (std::is_same_v<T, RagdollTransform>)
                            require(value.mChildren.size() == 1, "transform requires exactly one child");
                        else
                            require(!value.mChildren.empty() && (value.mFilters.empty()
                                || value.mFilters.size() == value.mChildren.size()), "invalid list children/filters");
                        require(value.mChildren.size() <= MaxShapeNodes - nodes, "shape hierarchy exceeds limits");
                        for (const auto& child : value.mChildren) pending.emplace_back(&child, depth + 1);
                    }
                }, *shape);
            }
        }

        RagdollShape loadShape(const Nif::bhkShape* source,
            const std::unordered_set<const Nif::Record*>& members, bool fixedReference)
        {
            std::unordered_set<const Nif::Record*> path;
            std::size_t nodes = 0;
            const auto load = [&](auto&& self, const Nif::bhkShape* shape, std::size_t depth) -> RagdollShape {
                require(shape && members.contains(shape), "shape outside source file");
                require(depth <= MaxShapeDepth && ++nodes <= MaxShapeNodes, "shape hierarchy exceeds limits");
                require(path.insert(shape).second, "cyclic shape hierarchy");
                RagdollShape result;
                if (shape->mRecordType == Nif::RC_bhkSphereShape)
                {
                    const auto* value = dynamic_cast<const Nif::bhkSphereShape*>(shape);
                    require(value, "invalid sphere record"); positive(value->mRadius);
                    result = RagdollSphere{value->mRadius};
                }
                else if (const auto* spheres = dynamic_cast<const Nif::bhkMultiSphereShape*>(shape))
                {
                    // Native multi-spheres are a compound of individual spheres,
                    // not the convex envelope produced by Bullet's multi-sphere.
                    require(!spheres->mSpheres.empty() && depth + 2 <= MaxShapeDepth
                        && spheres->mSpheres.size() <= (MaxShapeNodes - nodes) / 2,
                        "invalid multi-sphere children or hierarchy limits");
                    RagdollList output;
                    for (const auto& sphere : spheres->mSpheres)
                    {
                        const auto& center = sphere.center();
                        for (unsigned axis = 0; axis < 3; ++axis)
                            require(std::isfinite(center[axis]), "nonfinite sphere center");
                        positive(sphere.radius());
                        output.mChildren.emplace_back(RagdollTransform{
                            osg::Matrixf::translate(center), 0, {RagdollSphere{sphere.radius()}}});
                        nodes += 2;
                    }
                    result = std::move(output);
                }
                else if (const auto* capsule = dynamic_cast<const Nif::bhkCapsuleShape*>(shape))
                {
                    positive(capsule->mRadius1); positive(capsule->mRadius2);
                    result = RagdollCapsule{xyz(capsule->mPoint1), xyz(capsule->mPoint2), capsule->mRadius1, capsule->mRadius2};
                }
                else if (const auto* hull = dynamic_cast<const Nif::bhkConvexVerticesShape*>(shape))
                {
                    nonnegative(hull->mRadius);
                    require(hull->mVertices.size() >= RagdollLimits::MinimumHullVertices, "insufficient hull vertices");
                    RagdollHull output{{}, hull->mRadius};
                    for (const auto& vertex : hull->mVertices) output.mVertices.push_back(xyz(vertex));
                    result = std::move(output);
                }
                else if (const auto* box = dynamic_cast<const Nif::bhkBoxShape*>(shape))
                {
                    const auto extents = xyz(box->mExtents);
                    for (unsigned axis = 0; axis < 3; ++axis)
                        require(std::isfinite(extents[axis]) && extents[axis] >= 0
                            && double(extents[axis]) + box->mRadius > 0, "invalid box half extents");
                    nonnegative(box->mRadius); result = RagdollBox{extents, box->mRadius};
                }
                else if (const auto* strips = dynamic_cast<const Nif::bhkNiTriStripsShape*>(shape))
                    result = loadConvexStrips(*strips, members);
                else if (const auto* tree = dynamic_cast<const Nif::bhkMoppBvTreeShape*>(shape);
                    fixedReference && tree)
                {
                    // A fixed scenery body can use the packed triangles directly.
                    // The moving shards keep their authored convex shapes.
                    const auto* packed = tree->mShape.empty() ? nullptr
                        : dynamic_cast<const Nif::bhkPackedNiTriStripsShape*>(tree->mShape.getPtr());
                    require(packed && members.contains(packed) && !packed->mData.empty()
                            && members.contains(packed->mData.getPtr()),
                        "fixed MOPP requires owned packed triangle data");
                    require(tree->mScale == 1 && packed->mScale.x() == 1 && packed->mScale.y() == 1
                            && packed->mScale.z() == 1,
                        "unsupported fixed MOPP scale");
                    nonnegative(packed->mRadius);
                    const auto& data = packed->mData.get();
                    require(data.mVertices.size() >= RagdollLimits::TriangleVertices
                            && data.mVertices.size() <= RagdollLimits::MaxIndexedElements && !data.mTriangles.empty()
                            && data.mTriangles.size() <= RagdollLimits::MaxIndexedElements,
                        "fixed packed triangle budget exceeded");
                    RagdollFixedMesh output{{}, {}, packed->mRadius};
                    output.mVertices.reserve(data.mVertices.size());
                    output.mTriangles.reserve(data.mTriangles.size());
                    for (const auto& point : data.mVertices)
                        output.mVertices.push_back(xyz(point));
                    for (const auto& triangle : data.mTriangles)
                    {
                        for (auto index : triangle.mTriangle)
                            require(index < output.mVertices.size(), "fixed triangle index outside geometry");
                        output.mTriangles.push_back(triangle.mTriangle);
                    }
                    result = std::move(output);
                }
                else if (const auto* list = dynamic_cast<const Nif::bhkListShape*>(shape))
                {
                    require(!list->mSubshapes.empty() && list->mSubshapes.size() <= MaxShapeNodes - nodes
                        && (list->mHavokFilters.empty() || list->mHavokFilters.size() == list->mSubshapes.size()),
                        "invalid list children/filters");
                    RagdollList output;
                    for (const auto& child : list->mSubshapes)
                    {
                        require(!child.empty(), "null list child");
                        output.mChildren.push_back(self(self, child.getPtr(), depth + 1));
                    }
                    for (const auto& filter : list->mHavokFilters)
                        output.mFilters.push_back({filter.mLayer, filter.mFlags, filter.mGroup});
                    result = std::move(output);
                }
                else if (const auto* transformed = dynamic_cast<const Nif::bhkConvexTransformShape*>(shape))
                {
                    require(!transformed->mShape.empty(), "null transformed child");
                    for (unsigned i = 0; i < 16; ++i)
                        require(std::isfinite(transformed->mTransform.ptr()[i]), "nonfinite shape transform");
                    nonnegative(transformed->mRadius);
                    result = RagdollTransform{transformed->mTransform, transformed->mRadius,
                        {self(self, transformed->mShape.getPtr(), depth + 1)}};
                }
                else require(false, "unsupported body shape");
                path.erase(shape);
                return result;
            };
            return load(load, source, 0);
        }

        void limits(float low, float high)
        {
            require(std::isfinite(low) && std::isfinite(high) && low <= high, "invalid joint limits");
        }
        RagdollJointFrame frame(const osg::Vec4f& pivot, const osg::Vec4f& axis, const osg::Vec4f& plane)
        {
            RagdollJointFrame result{ xyz(pivot), xyz(axis), xyz(plane) };
            require(result.mAxis.length2() > 0 && result.mPlane.length2() > 0
                && (result.mAxis ^ result.mPlane).length2() > 0, "degenerate joint frame");
            return result;
        }
        RagdollConeJoint cone(const Nif::bhkRagdollConstraintCInfo& value)
        {
            nonnegative(value.mConeMaxAngle);
            limits(value.mPlaneMinAngle, value.mPlaneMaxAngle);
            limits(value.mTwistMinAngle, value.mTwistMaxAngle);
            nonnegative(value.mMaxFriction);
            // Oblivion does not serialize the later motor fields.
            return { frame(value.mDataA.mPivot, value.mDataA.mTwist, value.mDataA.mPlane),
                frame(value.mDataB.mPivot, value.mDataB.mTwist, value.mDataB.mPlane),
                value.mConeMaxAngle, value.mPlaneMinAngle, value.mPlaneMaxAngle,
                value.mTwistMinAngle, value.mTwistMaxAngle, value.mMaxFriction };
        }
        RagdollHingeJoint hinge(const Nif::bhkLimitedHingeConstraintCInfo& value)
        {
            limits(value.mMinAngle, value.mMaxAngle);
            nonnegative(value.mMaxFriction);
            return { frame(value.mDataA.mPivot, value.mDataA.mAxis, value.mDataA.mPerpAxis1),
                // The Oblivion layout stores B's second perpendicular axis only.
                // Reconstruct the first; never read the uninitialized later field.
                frame(value.mDataB.mPivot, value.mDataB.mAxis,
                    osg::Vec4f(xyz(value.mDataB.mPerpAxis2) ^ xyz(value.mDataB.mAxis), 0)),
                value.mMinAngle, value.mMaxAngle, value.mMaxFriction };
        }
    }

    RagdollBodyDefinition ragdollBodyWithNativeScaledProperties(
        const RagdollBodyDefinition& source, float resolvedActorScale)
    {
        positive(resolvedActorScale);
        const double scale = resolvedActorScale;
        // Original 8A2D60 stores the cube only after both x87 multiplies.
        const float inertiaScale = static_cast<float>(scale * scale * scale);
        positive(inertiaScale);
        const auto multiply = [](float value, double factor) {
            require(std::isfinite(value), "nonfinite scaled property input");
            const float result = static_cast<float>(double(value) * factor);
            require(std::isfinite(result), "nonfinite scaled property result");
            return result;
        };
        const auto vector = [&](const osg::Vec3f& value) {
            return osg::Vec3f(multiply(value[0], scale), multiply(value[1], scale),
                multiply(value[2], scale));
        };
        // Own the complete copy before changing any property. Caller state and
        // shared authored definitions survive rejected and successful scaling.
        shapeBudget(source.mShape);
        RagdollBodyDefinition result = source;
        if (source.mFixed) nonnegative(source.mMass);
        else positive(source.mMass);
        result.mMass = multiply(source.mMass, scale);
        if (!source.mFixed) positive(result.mMass);
        result.mCenter = vector(source.mCenter);
        for (std::size_t i = 0; i < result.mInertia.size(); ++i)
            result.mInertia[i] = multiply(source.mInertia[i], inertiaScale);
        const auto scaleShape = [&](auto&& self, RagdollShape& value) -> void {
            std::visit([&](auto& shape) {
                using Shape = std::decay_t<decltype(shape)>;
                if constexpr (std::is_same_v<Shape, RagdollSphere>)
                {
                    positive(shape.mRadius);
                    shape.mRadius = multiply(shape.mRadius, scale);
                    positive(shape.mRadius);
                }
                else if constexpr (std::is_same_v<Shape, RagdollCapsule>)
                {
                    positive(shape.mRadius1);
                    positive(shape.mRadius2);
                    shape.mPoint1 = vector(shape.mPoint1);
                    shape.mPoint2 = vector(shape.mPoint2);
                    shape.mRadius1 = multiply(shape.mRadius1, scale);
                    shape.mRadius2 = multiply(shape.mRadius2, scale);
                    positive(shape.mRadius1);
                    positive(shape.mRadius2);
                }
                else if constexpr (std::is_same_v<Shape, RagdollBox>)
                {
                    nonnegative(shape.mRadius);
                    for (unsigned i = 0; i < 3; ++i)
                        require(std::isfinite(shape.mHalfExtents[i]) && shape.mHalfExtents[i] >= 0
                            && double(shape.mHalfExtents[i]) + shape.mRadius > 0, "invalid box half extents");
                    shape.mHalfExtents = vector(shape.mHalfExtents);
                    for (unsigned i = 0; i < 3; ++i)
                        require(std::isfinite(shape.mHalfExtents[i]) && shape.mHalfExtents[i] >= 0
                            && double(shape.mHalfExtents[i]) + shape.mRadius > 0, "invalid box half extents");
                    // Original 8B7F40 scales cached extents, retaining convex radius.
                }
                else if constexpr (std::is_same_v<Shape, RagdollList> || std::is_same_v<Shape, RagdollTransform>)
                {
                    if constexpr (std::is_same_v<Shape, RagdollTransform>)
                    {
                        nonnegative(shape.mRadius);
                        for (unsigned i = 0; i < 16; ++i)
                            require(std::isfinite(shape.mTransform.ptr()[i]), "nonfinite shape transform");
                        shape.mTransform.setTrans(vector(shape.mTransform.getTrans()));
                    }
                    for (auto& child : shape.mChildren) self(self, child);
                }
                else if constexpr (std::is_same_v<Shape, RagdollHull>)
                {
                    nonnegative(shape.mRadius);
                    require(shape.mVertices.size() >= RagdollLimits::MinimumHullVertices, "insufficient hull vertices");
                    for (auto& vertex : shape.mVertices)
                        vertex = vector(vertex);
                    // Original 8C8AA0 leaves convex-hull collision radius intact.
                    // Its plane-normal/offset array is not retained by this graph.
                }
                else if constexpr (std::is_same_v<Shape, RagdollFixedMesh>)
                {
                    require(source.mFixed, "fixed mesh attached to a moving body");
                    for (auto& vertex : shape.mVertices)
                        vertex = vector(vertex);
                }
            }, value);
        };
        scaleShape(scaleShape, result.mShape);
        return result;
    }

    ActorRagdollDefinition ragdollDefinitionWithNativeScaledProperties(
        const ActorRagdollDefinition& source, float resolvedActorScale)
    {
        positive(resolvedActorScale);
        const auto vector = [&](const osg::Vec3f& value) {
            osg::Vec3f result;
            for (unsigned i = 0; i < 3; ++i)
            {
                require(std::isfinite(value[i]), "nonfinite scaled graph coordinate");
                result[i] = static_cast<float>(double(value[i]) * double(resolvedActorScale));
                require(std::isfinite(result[i]), "nonfinite scaled graph result");
            }
            return result;
        };
        ActorRagdollDefinition result = source;
        auto* relocation = result.mReferenceCollisionSource ? &*result.mReferenceCollisionSource : nullptr;
        if (relocation)
            require(result.mReferenceRoot && relocation->mNodeRecord != *result.mReferenceRoot,
                "invalid reference relocation source");
        unsigned relocated = 0;
        for (auto& body : result.mBodies)
        {
            body = ragdollBodyWithNativeScaledProperties(body, resolvedActorScale);
            if (relocation && body.mRecord == relocation->mBodyRecord)
            {
                require(++relocated == 1 && body.mNodeRecord == *result.mReferenceRoot
                        && body.mUsesRigidBodyTransform, "invalid relocated body identity");
                // Reconstruct the clone's source wrapper offset, then execute
                // registration again. Ni child locals are not clone-scaled.
                if (relocation->mUsesRigidBodyTransform)
                    relocation->mBodyTranslation = vector(relocation->mBodyTranslation);
                body.mUsesRigidBodyTransform = relocation->mUsesRigidBodyTransform;
                body.mTranslation = relocation->mBodyTranslation;
                body.mRotation = relocation->mBodyRotation;
                const auto offset = ragdollNativeRelocatedBodyOffset(
                    relocation->mNodeLocal, body, Nif::NativeTransformPrecision::Single);
                body.mUsesRigidBodyTransform = true;
                body.mTranslation = offset.mPosition;
                body.mRotation = osg::Quat(offset.mRotation[0], offset.mRotation[1],
                    offset.mRotation[2], offset.mRotation[3]);
                continue;
            }
            // Ordinary bhkRigidBody uses its target bone. Original 8B8E70
            // scales the separate translation only for bhkRigidBodyT.
            if (body.mUsesRigidBodyTransform)
                body.mTranslation = vector(body.mTranslation);
        }
        require(!relocation || relocated == 1, "missing relocated body");
        for (auto& joint : result.mJoints)
        {
            require(joint.mBodyA < result.mBodies.size() && joint.mBodyB < result.mBodies.size()
                && joint.mBodyA != joint.mBodyB, "invalid scaled joint endpoints");
            std::visit([&](auto& value) {
                if constexpr (std::is_same_v<std::decay_t<decltype(value)>, RagdollLockedJoint>)
                    value.mFrameB.setTrans(vector(value.mFrameB.getTrans()));
                else
                {
                    value.mA.mPivot = vector(value.mA.mPivot);
                    value.mB.mPivot = vector(value.mB.mPivot);
                }
                // Native cone/hinge copy preserves directions, angular limits
                // and friction. Malleable copy dispatches the same nested
                // operation, retaining its separate tau/damping coefficients.
            }, joint.mJoint);
        }
        return result;
    }

    std::optional<RagdollRootBlendDefinition> loadActorRagdollRootBlend(
        Nif::FileView file, std::optional<std::uint32_t> rootRecord)
    {
        require((file.getVersion() == 0x14000004 || file.getVersion() == Nif::NIFFile::VER_OB)
            && file.getBethVersion() <= 16, "unsupported NIF version");
        if (!rootRecord)
            return std::nullopt;
        require(*rootRecord < file.numRecords(), "root record outside source file");
        const auto member = [&](const Nif::Record* record) {
            require(record && record->mRecordIndex < file.numRecords()
                && file.getRecord(record->mRecordIndex) == record, "reference outside source file");
        };
        const auto blendAt = [&](const Nif::NiAVObject* node) -> std::optional<RagdollRootBlendDefinition> {
            member(node);
            if (node->mCollision.empty())
                return std::nullopt;
            member(node->mCollision.getPtr());
            const auto* blend = dynamic_cast<const Nif::bhkBlendCollisionObject*>(node->mCollision.getPtr());
            if (!blend)
                return std::nullopt;
            require(!blend->mTarget.empty() && blend->mTarget.getPtr() == node && !blend->mBody.empty(),
                "invalid root blend target");
            member(blend->mBody.getPtr());
            const auto* body = dynamic_cast<const Nif::bhkRigidBody*>(blend->mBody.getPtr());
            require(body, "invalid root blend body");
            require(std::isfinite(blend->mHeirGain) && std::isfinite(blend->mVelGain),
                "nonfinite authored blend gain");
            return RagdollRootBlendDefinition{file.getHash(), node->mRecordIndex, body->mRecordIndex,
                {blend->mRecordIndex, blend->mFlags, blend->mHeirGain, blend->mVelGain}};
        };
        const auto childSlots = [](const Nif::NiNode* node) -> const Nif::NiAVObjectList& {
            require(node && node->mChildren.size() <= RagdollLimits::MaxChildCount, "invalid native child array");
            return node->mChildren;
        };

        const auto* root = dynamic_cast<const Nif::NiAVObject*>(file.getRecord(*rootRecord));
        if (auto value = blendAt(root))
            return value;
        const auto& roots = childSlots(dynamic_cast<const Nif::NiNode*>(root));
        // The original dereferences the first slot unconditionally after its
        // extent check. Diagnose malformed absent/null first children safely.
        require(!roots.empty() && !roots.front().empty(), "missing first root child");
        const auto* first = roots.front().getPtr();
        if (auto value = blendAt(first))
            return value;
        const auto& children = childSlots(dynamic_cast<const Nif::NiNode*>(first));
        std::size_t nonnull = 0;
        for (const auto& child : children)
            nonnull += !child.empty();
        const std::size_t selected = nonnull == 1 ? 0 : 1;
        if (selected >= children.size() || children[selected].empty())
            return std::nullopt;
        const auto* node = children[selected].getPtr();
        if (auto value = blendAt(node))
            return value;
        if (const auto* branch = dynamic_cast<const Nif::NiNode*>(node))
            for (const auto& child : childSlots(branch))
            {
                require(!child.empty(), "null root blend search child");
                if (auto value = blendAt(child.getPtr()))
                    return value;
            }
        return std::nullopt;
    }

    RagdollGetUpPlan loadActorRagdollGetUpPlan(
        Nif::FileView file, std::optional<std::uint32_t> rootRecord)
    {
        require((file.getVersion() == 0x14000004 || file.getVersion() == Nif::NIFFile::VER_OB)
            && file.getBethVersion() <= 16, "unsupported NIF version");
        RagdollGetUpPlan result{file.getHash(), std::nullopt, {}};
        if (!rootRecord) return result;
        require(*rootRecord < file.numRecords(), "GetUp root outside source file");
        const auto member = [&](const Nif::Record* record) {
            require(record && record->mRecordIndex < file.numRecords()
                && file.getRecord(record->mRecordIndex) == record, "GetUp reference outside source file");
        };
        const auto firstChild = [&](const Nif::NiAVObject* object) -> const Nif::NiAVObject* {
            member(object);
            const auto* node = dynamic_cast<const Nif::NiNode*>(object);
            if (!node) return nullptr;
            require(node->mChildren.size() <= RagdollLimits::MaxChildCount, "GetUp child array exceeds native extent");
            if (node->mChildren.empty() || node->mChildren.front().empty()) return nullptr;
            member(node->mChildren.front().getPtr());
            return node->mChildren.front().getPtr();
        };
        const auto* root = dynamic_cast<const Nif::NiAVObject*>(file.getRecord(*rootRecord));
        member(root);
        const Nif::NiAVObject* resetNode = nullptr;
        if (const auto* first = firstChild(root)) resetNode = firstChild(first);
        std::vector<const Nif::NiAVObject*> pending{root};
        std::unordered_set<const Nif::NiAVObject*> visited;
        while (!pending.empty())
        {
            const auto* node = pending.back(); pending.pop_back();
            member(node);
            require(visited.insert(node).second, "cyclic or shared GetUp scene node");
            RagdollGetUpNode selected{node->mRecordIndex, RagdollGetUpCollision::None, {}, {}};
            if (!node->mCollision.empty())
            {
                member(node->mCollision.getPtr());
                if (const auto* collision = dynamic_cast<const Nif::bhkCollisionObject*>(node->mCollision.getPtr()))
                {
                    selected.mCollision = dynamic_cast<const Nif::bhkBlendCollisionObject*>(collision)
                        ? RagdollGetUpCollision::Blend : RagdollGetUpCollision::Ordinary;
                    if (!collision->mBody.empty())
                    {
                        member(collision->mBody.getPtr());
                        require(dynamic_cast<const Nif::bhkRigidBody*>(collision->mBody.getPtr()),
                            "GetUp collision body is not an admitted rigid body");
                        selected.mBodyRecord = collision->mBody->mRecordIndex;
                        if (node == resetNode) result.mVelocityResetBody = selected.mBodyRecord;
                    }
                    if (selected.mCollision == RagdollGetUpCollision::Blend)
                    {
                        std::unordered_set<const Nif::NiTimeController*> chain;
                        for (auto controller = node->mController; !controller.empty(); controller = controller->mNext)
                        {
                            member(controller.getPtr());
                            require(chain.insert(controller.getPtr()).second, "cyclic GetUp controller chain");
                            if (dynamic_cast<const Nif::bhkBlendController*>(controller.getPtr()))
                            {
                                selected.mControllerRecord = controller->mRecordIndex;
                                break;
                            }
                        }
                    }
                }
            }
            result.mNodes.push_back(selected);
            if (const auto* branch = dynamic_cast<const Nif::NiNode*>(node))
            {
                require(branch->mChildren.size() <= RagdollLimits::MaxChildCount,
                    "GetUp child array exceeds native extent");
                for (auto it = branch->mChildren.rbegin(); it != branch->mChildren.rend(); ++it)
                    if (!it->empty()) pending.push_back(it->getPtr());
            }
        }
        return result;
    }

    std::optional<std::uint32_t> findWeaponScabbard(
        Nif::FileView file, std::optional<std::uint32_t> rootRecord)
    {
        if (!rootRecord) return std::nullopt;
        require(*rootRecord < file.numRecords(), "scabbard search root outside source file");
        auto* root = dynamic_cast<const Nif::NiNode*>(file.getRecord(*rootRecord));
        require(root && root->mRecordIndex == *rootRecord, "scabbard search requires an identified node root");
        std::unordered_set<const Nif::NiNode*> visited;
        while (root)
        {
            require(visited.insert(root).second, "cyclic scabbard search");
            const Nif::NiNode* descend = nullptr;
            for (const auto& slot : root->mChildren)
            {
                if (slot.empty()) continue;
                const auto* child = slot.getPtr();
                require(child->mRecordIndex < file.numRecords() && file.getRecord(child->mRecordIndex) == child,
                    "scabbard search child outside source file");
                const std::string_view name(child->mName.c_str());
                if (Misc::StringUtils::ciEqual(name, "Scb")) return child->mRecordIndex;
                if (Misc::StringUtils::ciStartsWith(name, "FadeNode "))
                {
                    // A non-node prefix terminates the search too; native does
                    // not retry later siblings after its failed node cast.
                    descend = dynamic_cast<const Nif::NiNode*>(child);
                    break;
                }
            }
            root = descend;
        }
        return std::nullopt;
    }

    static ActorRagdollDefinition loadRagdollDefinition(
        Nif::FileView file, bool referencePlacement, bool weapon = false)
    {
        // Stock Oblivion CTrapLogs01 uses 10.2.0.0. The NIF reader already
        // decodes its rigid bodies and convex hulls into the same typed data.
        const bool olderReference = referencePlacement && file.getVersion() == 0x0a020000;
        require((olderReference || file.getVersion() == 0x14000004 || file.getVersion() == Nif::NIFFile::VER_OB)
            && file.getBethVersion() <= 16, "unsupported NIF version");
        ActorRagdollDefinition result;
        result.mSourceHash = file.getHash();
        std::unordered_set<const Nif::Record*> records;
        for (std::size_t i = 0; i < file.numRecords(); ++i)
        {
            const auto* record = file.getRecord(i);
            require(record && record->mRecordIndex == i && records.insert(record).second,
                "invalid record membership");
        }
        const auto member = [&](const Nif::Record* record) {
            require(record && records.contains(record), "reference outside source file");
        };
        const Nif::NiAVObject* scabbard = nullptr;
        if (referencePlacement)
        {
            require(file.numRoots() == 1, "reference placement requires one asset root");
            const auto* root = dynamic_cast<const Nif::NiAVObject*>(file.getRoot(0));
            member(root);
            if (weapon)
            {
                result.mReferenceScabbard = findWeaponScabbard(file, root->mRecordIndex);
                if (result.mReferenceScabbard)
                    scabbard = static_cast<const Nif::NiAVObject*>(file.getRecord(*result.mReferenceScabbard));
            }
            result.mReferenceRoot = root->mRecordIndex;
            // Original BSFadeNode constructor4A133E..4A13CB tests controller
            // presence and rotation only. Translation/scale do not prevent an
            // ordinary identity-rotation root from being folded into its wrapper.
            // Retained roots remain a literal first child during registration.
            if (typeid(*root) == typeid(Nif::NiNode))
            {
                bool identity = true;
                for (unsigned row = 0; row < 3; ++row)
                    for (unsigned column = 0; column < 3; ++column)
                        identity &= root->mTransform.mRotation.mValues[row][column] == (row == column ? 1.f : 0.f);
                if (!root->mController.empty() || !identity)
                {
                    require(file.numRecords() < std::numeric_limits<std::uint32_t>::max(),
                        "reference wrapper identity exceeds record range");
                    result.mReferenceAssetRoot = root->mRecordIndex;
                    result.mReferenceRoot = static_cast<std::uint32_t>(file.numRecords());
                }
            }
        }

        // Traverse iteratively: corrupt cycles or extremely deep hierarchies must
        // not overflow the stack. A bone must have one unambiguous bind matrix.
        struct Pending { const Nif::NiAVObject* mNode; osg::Matrixf mParent; };
        std::vector<Pending> pending;
        for (std::size_t i = 0; i < file.numRoots(); ++i)
        {
            member(file.getRoot(i));
            if (const auto* node = dynamic_cast<const Nif::NiAVObject*>(file.getRoot(i)))
                pending.push_back({ node, osg::Matrixf::identity() });
        }
        std::unordered_map<const Nif::NiAVObject*, osg::Matrixf> bind;
        std::unordered_map<const Nif::bhkRigidBody*, const Nif::NiAVObject*> targets;
        while (!pending.empty())
        {
            const auto [node, parent] = pending.back();
            pending.pop_back();
            member(node);
            const auto matrix = result.mReferenceRoot == node->mRecordIndex
                ? parent : node->mTransform.toMatrix() * parent;
            for (unsigned i = 0; i < 16; ++i)
                require(std::isfinite(matrix.ptr()[i]), "nonfinite bind matrix");
            require(bind.emplace(node, matrix).second, "cyclic or ambiguous bone hierarchy");
            if (!node->mCollision.empty())
            {
                member(node->mCollision.getPtr());
                const auto* collision = dynamic_cast<const Nif::bhkCollisionObject*>(node->mCollision.getPtr());
                require(collision && !collision->mTarget.empty() && collision->mTarget.getPtr() == node
                    && !collision->mBody.empty(), "invalid collision target");
                member(collision->mBody.getPtr());
                const auto* object = collision->mBody.getPtr();
                if (const auto* body = dynamic_cast<const Nif::bhkRigidBody*>(object))
                    require(targets.emplace(body, node).second, "duplicate collision body");
                else
                    // Animated scenery can also have a separately registered trigger volume.
                    require(referencePlacement && !weapon && dynamic_cast<const Nif::bhkSimpleShapePhantom*>(object),
                        "invalid collision body");
            }
            if (const auto* branch = dynamic_cast<const Nif::NiNode*>(node))
                for (const auto& child : branch->mChildren)
                    if (!child.empty() && child.getPtr() != scabbard)
                        pending.push_back({ child.getPtr(), matrix });
        }
        std::unordered_map<const Nif::bhkRigidBody*, std::size_t> bodies;
        std::unordered_set<std::string> names;
        for (std::size_t i = 0; i < file.numRecords(); ++i)
        {
            const auto* body = dynamic_cast<const Nif::bhkRigidBody*>(file.getRecord(i));
            if (!body)
                continue;
            require(targets.contains(body), "body has no reachable target");
            const auto* node = targets.at(body);
            require(!node->mName.empty() && names.insert(node->mName).second, "missing or duplicate bone name");
            require(!body->mShape.empty(), "body has no shape");
            member(body->mShape.getPtr());
            RagdollBodyDefinition value;
            value.mRecord = body->mRecordIndex;
            value.mNodeRecord = node->mRecordIndex;
            value.mBone = node->mName;
            value.mBoneBind = bind.at(node);
            value.mUsesRigidBodyTransform = body->mRecordType == Nif::RC_bhkRigidBodyT;
            value.mCollisionFlags
                = static_cast<const Nif::bhkCollisionObject*>(node->mCollision.getPtr())->mFlags;
            if (const auto* blend = dynamic_cast<const Nif::bhkBlendCollisionObject*>(node->mCollision.getPtr()))
            {
                require(std::isfinite(blend->mHeirGain) && std::isfinite(blend->mVelGain),
                    "nonfinite authored blend gain");
                value.mBlend = RagdollBlendDefinition{blend->mRecordIndex, blend->mFlags,
                    blend->mHeirGain, blend->mVelGain};
                // Original700010 searches the attached chain in order and
                // returns at the first matching RTTI. Its target is metadata,
                // not a selection predicate; later controllers are unused.
                std::unordered_set<const Nif::NiTimeController*> controllers;
                for (const auto* current = node->mController.empty() ? nullptr : node->mController.getPtr(); current;
                     current = current->mNext.empty() ? nullptr : current->mNext.getPtr())
                {
                    member(current);
                    require(controllers.insert(current).second, "cyclic native blend controller lookup");
                    if (const auto* controller = dynamic_cast<const Nif::bhkBlendController*>(current))
                    {
                        std::optional<std::uint32_t> target;
                        if (!controller->mTarget.empty())
                        {
                            member(controller->mTarget.getPtr());
                            target = controller->mTarget->mRecordIndex;
                        }
                        value.mBlendController = RagdollBlendControllerDefinition{controller->mRecordIndex,
                            target, controller->mFlags, controller->mFrequency, controller->mPhase,
                            controller->mTimeStart, controller->mTimeStop, {}};
                        auto& keys = value.mBlendController->mKeys;
                        keys.reserve(controller->mKeys.size());
                        for (const auto& key : controller->mKeys)
                            keys.push_back({key.mTime, key.mHierarchyGain, key.mVelocityGain});
                        break;
                    }
                }
            }
            const auto& info = body->mInfo;
            value.mWorldObjectFilter = { body->mHavokFilter.mLayer, body->mHavokFilter.mFlags,
                body->mHavokFilter.mGroup };
            value.mInfoFilter = { info.mHavokFilter.mLayer, info.mHavokFilter.mFlags,
                info.mHavokFilter.mGroup };
            value.mTranslation = xyz(info.mTranslation);
            value.mCenter = xyz(info.mCenter);
            value.mRotation = info.mRotation;
            for (unsigned j = 0; j < 4; ++j)
                require(std::isfinite(value.mRotation[j]), "nonfinite body rotation");
            require(value.mRotation.length2() > 0, "zero body rotation");
            for (unsigned row = 0; row < 3; ++row)
                for (unsigned col = 0; col < 3; ++col)
                {
                    const float entry = info.mInertiaTensor.mValues[row][col];
                    require(std::isfinite(entry), "nonfinite inertia tensor");
                    value.mInertia[row * 3 + col] = entry;
                }
            value.mFixed = referencePlacement && info.mMotionType == Nif::HkMotionType::Motion_Fixed;
            if (value.mFixed) nonnegative(info.mMass);
            else positive(info.mMass);
            nonnegative(info.mLinearDamping);
            nonnegative(info.mAngularDamping);
            nonnegative(info.mFriction);
            nonnegative(info.mRestitution);
            positive(info.mMaxLinearVelocity);
            positive(info.mMaxAngularVelocity);
            value.mMass = info.mMass;
            value.mLinearDamping = info.mLinearDamping;
            value.mAngularDamping = info.mAngularDamping;
            value.mFriction = info.mFriction;
            value.mRestitution = info.mRestitution;
            value.mMaxLinearVelocity = info.mMaxLinearVelocity;
            value.mMaxAngularVelocity = info.mMaxAngularVelocity;
            value.mShape = loadShape(body->mShape.getPtr(), records, value.mFixed && !weapon);
            bodies.emplace(body, result.mBodies.size());
            result.mBodies.push_back(std::move(value));
        }

        std::unordered_set<const Nif::bhkConstraint*> referenced;
        for (const auto& entry : bodies)
        {
            const auto* body = entry.first;
            for (const auto& reference : body->mConstraints)
            {
                require(!reference.empty(), "null constraint reference");
                member(reference.getPtr());
                const auto* joint = dynamic_cast<const Nif::bhkConstraint*>(reference.getPtr());
                require(joint, "unsupported constraint reference");
                require(!joint->mInfo.mEntityA.empty() && !joint->mInfo.mEntityB.empty()
                    && (joint->mInfo.mEntityA.getPtr() == body || joint->mInfo.mEntityB.getPtr() == body),
                    "constraint attached to unrelated body");
                result.mBodies[entry.second].mAssociatedConstraints.push_back(joint->mRecordIndex);
                referenced.insert(joint);
            }
        }
        // Source order makes the owned representation deterministic, independent
        // of unordered traversal and constraints listed by both bodies.
        for (std::size_t i = 0; i < file.numRecords(); ++i)
        {
            const auto* joint = dynamic_cast<const Nif::bhkConstraint*>(file.getRecord(i));
            if (!joint)
                continue;
            require(referenced.contains(joint), "unreferenced constraint");
            require(!joint->mInfo.mEntityA.empty() && !joint->mInfo.mEntityB.empty(), "missing constraint endpoint");
            const auto* a = dynamic_cast<const Nif::bhkRigidBody*>(joint->mInfo.mEntityA.getPtr());
            const auto* b = dynamic_cast<const Nif::bhkRigidBody*>(joint->mInfo.mEntityB.getPtr());
            require(a && b && a != b && bodies.contains(a) && bodies.contains(b), "invalid constraint endpoints");
            RagdollJointDefinition value;
            value.mRecord = joint->mRecordIndex;
            value.mBodyA = bodies.at(a);
            value.mBodyB = bodies.at(b);
            if (const auto* ragdoll = dynamic_cast<const Nif::bhkRagdollConstraint*>(joint))
                value.mJoint = cone(ragdoll->mConstraint);
            else if (const auto* limited = dynamic_cast<const Nif::bhkLimitedHingeConstraint*>(joint))
                value.mJoint = hinge(limited->mConstraint);
            else if (const auto* prismatic = dynamic_cast<const Nif::bhkPrismaticConstraint*>(joint))
            {
                const auto& constraint = prismatic->mConstraint;
                require(constraint.mMinDistance == 0.f && constraint.mMaxDistance == 0.f,
                    "nonzero-travel prismatic joint is unsupported");
                nonnegative(constraint.mFriction);
                // With translation and all rotations locked, the anchor choice
                // cannot change the relative pose. Preserve the identified
                // asset's body bind relation instead of inventing a slider axis
                // from redundant Oblivion export direction fields.
                const auto& bodyA = result.mBodies[value.mBodyA];
                const auto& bodyB = result.mBodies[value.mBodyB];
                const auto bindA = ragdollBoneWorldFromNativePose(
                    ragdollNativeSceneBodyTargetPose(bodyA.mBoneBind, bodyA));
                const auto bindB = ragdollBoneWorldFromNativePose(
                    ragdollNativeSceneBodyTargetPose(bodyB.mBoneBind, bodyB));
                osg::Matrixf inverse;
                require(inverse.invert(bindB), "noninvertible locked joint bind");
                auto frameB = bindA * inverse;
                (void)ragdollNativeSceneTargetPose(frameB);
                frameB.setTrans(frameB.getTrans() / RagdollNativeLengthScale);
                value.mJoint = RagdollLockedJoint{frameB};
            }
            else if (const auto* malleable = dynamic_cast<const Nif::bhkMalleableConstraint*>(joint))
            {
                const auto& wrapped = malleable->mConstraint;
                // Stock Oblivion wrappers leave both inner endpoints empty.
                // A populated pair must agree with the authoritative outer pair.
                require((wrapped.mInfo.mEntityA.empty() && wrapped.mInfo.mEntityB.empty())
                    || (!wrapped.mInfo.mEntityA.empty() && !wrapped.mInfo.mEntityB.empty()
                        && wrapped.mInfo.mEntityA.getPtr() == a && wrapped.mInfo.mEntityB.getPtr() == b),
                    "malleable endpoint disagreement");
                value.mMalleable = true;
                nonnegative(wrapped.mTau);
                nonnegative(wrapped.mDamping);
                value.mTau = wrapped.mTau;
                value.mDamping = wrapped.mDamping;
                if (wrapped.mType == Nif::HkConstraintType::Ragdoll)
                    value.mJoint = cone(wrapped.mRagdollInfo);
                else if (wrapped.mType == Nif::HkConstraintType::LimitedHinge)
                    value.mJoint = hinge(wrapped.mLimitedHingeInfo);
                else
                    require(false, "unsupported malleable joint");
            }
            else
                require(false, "unsupported joint");
            result.mJoints.push_back(std::move(value));
        }
        if (referencePlacement)
        {
            const auto* root = static_cast<const Nif::NiAVObject*>(file.getRoot(0));
            const auto* selected = root;
            // Original4E1FD0 selects the root, literal first child, or literal
            // second child. It does not search recursively for a physical node.
            if (!result.mReferenceAssetRoot && root->mCollision.empty())
                if (const auto* branch = dynamic_cast<const Nif::NiNode*>(root);
                    branch && !branch->mChildren.empty() && !branch->mChildren[0].empty()
                    && branch->mChildren[0].getPtr() != scabbard)
                {
                    selected = branch->mChildren[0].getPtr();
                    if (selected->mCollision.empty() && branch->mChildren.size() > 1
                        && !branch->mChildren[1].empty() && branch->mChildren[1].getPtr() != scabbard)
                        selected = branch->mChildren[1].getPtr();
                }
            if ((result.mReferenceAssetRoot || selected != root) && !selected->mCollision.empty())
            {
                const auto* collision = static_cast<const Nif::bhkCollisionObject*>(selected->mCollision.getPtr());
                const auto* body = dynamic_cast<const Nif::bhkRigidBody*>(collision->mBody.getPtr());
                // Original88C740 leaves fixed/keyframed wrappers on the child.
                if (body && body->mInfo.mMotionType != Nif::HkMotionType::Motion_Keyframed
                    && body->mInfo.mMotionType != Nif::HkMotionType::Motion_Fixed)
                {
                    auto& value = result.mBodies[bodies.at(body)];
                    auto local = selected->mTransform.mRotation.toOsgMatrix();
                    local.setTrans(selected->mTransform.mTranslation);
                    const auto offset = ragdollNativeRelocatedBodyOffset(local, value, Nif::NativeTransformPrecision::Single);
                    result.mReferenceCollisionSource = ActorRagdollDefinition::ReferenceCollisionSource{
                        selected->mRecordIndex, selected->mName, value.mRecord, local,
                        value.mUsesRigidBodyTransform, value.mTranslation, value.mRotation};
                    value.mUsesRigidBodyTransform = true;
                    value.mTranslation = offset.mPosition;
                    value.mRotation = osg::Quat(offset.mRotation[0], offset.mRotation[1],
                        offset.mRotation[2], offset.mRotation[3]);
                    value.mNodeRecord = *result.mReferenceRoot;
                    value.mBone = result.mReferenceAssetRoot ? std::string() : root->mName;
                    value.mBoneBind = osg::Matrixf::identity();
                }
            }
        }
        return result;
    }

    ActorRagdollDefinition loadActorRagdollDefinition(Nif::FileView file)
    {
        return loadRagdollDefinition(file, false);
    }

    ActorRagdollDefinition loadReferenceRagdollDefinition(Nif::FileView file)
    {
        return loadRagdollDefinition(file, true);
    }

    ActorRagdollDefinition loadWeaponReferenceRagdollDefinition(Nif::FileView file)
    {
        return loadRagdollDefinition(file, true, true);
    }
}

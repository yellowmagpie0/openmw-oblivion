#include "ragdollconecoordinates.hpp"

#include <cmath>
#include <limits>
#include <stdexcept>

namespace NifBullet
{
    namespace
    {
        void require(bool valid)
        {
            if (!valid)
                throw std::invalid_argument("Invalid ragdoll angular coordinates");
        }

        void validate(const osg::Vec3f& vector)
        {
            for (unsigned i = 0; i < 3; ++i)
                require(std::isfinite(vector[i]));
        }

        float angle(float y, float x)
        {
            return x == 0.f && y == 0.f ? 0.f : std::atan2(y, x);
        }
    }

    std::vector<RagdollAngularLimit> ragdollConeCoordinates(const RagdollConeJoint& joint,
        const RagdollJointFrame& worldA, const RagdollJointFrame& worldB)
    {
        validate(worldA.mAxis);
        validate(worldA.mPlane);
        validate(worldB.mAxis);
        validate(worldB.mPlane);
        for (float value : { joint.mConeAngle, joint.mPlaneMin, joint.mPlaneMax,
                 joint.mTwistMin, joint.mTwistMax })
            require(std::isfinite(value));
        require(joint.mConeAngle >= 0 && joint.mPlaneMin <= joint.mPlaneMax
            && joint.mTwistMin <= joint.mTwistMax);
        require((worldA.mAxis * worldA.mAxis) > 0 && (worldB.mAxis * worldB.mAxis) > 0
            && (worldA.mPlane * worldA.mPlane) > 0 && (worldB.mPlane * worldB.mPlane) > 0);

        std::vector<RagdollAngularLimit> result;
        auto append = [&](const osg::Vec3f& axis, float minimum, float maximum, bool cone) {
            const float squared = (axis * axis);
            require(std::isfinite(squared));
            if (squared <= std::numeric_limits<float>::epsilon())
                return;
            const float length = std::sqrt(squared);
            const float inverse = (1.f / length);
            const auto normal = axis * inverse;
            const float value = cone ? -angle(length, (worldA.mAxis * worldB.mAxis))
                                     : angle((worldA.mAxis * worldB.mPlane), length);
            result.push_back({ normal, minimum, maximum, value });
        };
        append((worldA.mAxis ^ worldB.mAxis), -joint.mConeAngle, 100, true);
        append((worldA.mAxis ^ worldB.mPlane), joint.mPlaneMin, joint.mPlaneMax, false);

        const auto sum = worldA.mAxis + worldB.mAxis;
        const float squared = (sum * sum);
        require(std::isfinite(squared));
        const float length = std::sqrt(squared);
        const auto twistAxis = length > 1e-16f
            ? sum * (1.f / length) : worldB.mAxis;
        const auto perpendicular = (twistAxis ^ worldB.mPlane);
        const auto projected = (perpendicular ^ twistAxis);
        const float twist = angle((perpendicular * worldA.mPlane), (projected * worldA.mPlane));
        result.push_back({ twistAxis, joint.mTwistMin, joint.mTwistMax, twist });
        for (const auto& row : result)
        {
            validate(row.mAxis);
            require(std::isfinite(row.mAngle));
        }
        return result;
    }
}

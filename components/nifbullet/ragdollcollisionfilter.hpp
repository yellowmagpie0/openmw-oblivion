#ifndef OPENMW_COMPONENTS_NIFBULLET_RAGDOLLCOLLISIONFILTER_HPP
#define OPENMW_COMPONENTS_NIFBULLET_RAGDOLLCOLLISIONFILTER_HPP

#include <components/nif/tes4collision.hpp>
#include <array>
#include <cstdint>
#include <stdexcept>

namespace NifBullet
{
    // Original 1.2.0416 initializer 008a83c0 and predicate 008a7f70.
    // Callers own the mask state: later native mask changes and actor system
    // group allocation are separate from this predicate. Layers 32..63 are
    // outside the verified table domain and are rejected before any lookup.
    struct RagdollCollisionFilter
    {
        std::array<std::uint32_t, 32> mLayerMasks;
        std::array<std::uint32_t, Nif::Tes4Collision::Filter::BoneCount> mBoneMasks;

        bool enabled(std::uint32_t left, std::uint32_t right) const
        {
            const unsigned a = Nif::Tes4Layer::index(left);
            const unsigned b = Nif::Tes4Layer::index(right);
            if (a >= mLayerMasks.size() || b >= mLayerMasks.size())
                throw std::invalid_argument("unverified native collision layer");
            if (a != Nif::Tes4Collision::Filter::SuppressionExemptLayer
                && ((left | right) & Nif::Tes4Collision::Filter::Suppressed))
                return false;
            if (!(left & Nif::Tes4Collision::Filter::SystemGroup) || !(right & Nif::Tes4Collision::Filter::SystemGroup))
                return true;
            const bool differentGroup = ((left ^ right) & Nif::Tes4Collision::Filter::SystemGroup) != 0;
            const unsigned boneA = Nif::Tes4Collision::Filter::bone(left);
            const unsigned boneB = Nif::Tes4Collision::Filter::bone(right);
            if (a == Nif::Tes4Collision::Filter::BodyLayer && b == Nif::Tes4Collision::Filter::BodyLayer
                && !differentGroup)
                return (mBoneMasks[boneA] & (std::uint32_t{1} << boneB)) != 0;
            if (differentGroup)
                return (mLayerMasks[a] & (std::uint32_t{1} << b)) != 0;
            if ((left & right) & Nif::Tes4Collision::Filter::ExcludeAdjacent)
            {
                const unsigned distance = boneA > boneB ? boneA - boneB : boneB - boneA;
                return (mLayerMasks[a] & (std::uint32_t{1} << b)) != 0 && distance != 1;
            }
            return false;
        }
    };

    inline constexpr RagdollCollisionFilter InitialRagdollCollisionFilter{
        {
            0xffffffffu, 0xbfdb6fffu, 0xfffb6fffu, 0xbbfb6f3fu,
            0x77db7fffu, 0x77db7fffu, 0x37da7f37u, 0xb0da7f37u,
            0xf7cb7fffu, 0xbfdb6fffu, 0xf7db6fffu, 0x39db6fffu,
            0x70f051f1u, 0xbfdb6fffu, 0xf7fb7fffu, 0x82c00001u,
            0xf7fb6f3fu, 0xbfdb6fffu, 0x82c00001u, 0xbfdb6fffu,
            0xf3fb7effu, 0x30d1500du, 0xffffffffu, 0xffffffffu,
            0x36db6f7fu, 0xb7dfe77fu, 0x37cb6777u, 0x38ca2a0fu,
            0xbffb7fffu, 0xbffb7fffu, 0x00d15535u, 0xb2dfe78fu,
        },
        {
            0x00000000u, 0x010230c0u, 0x014030c0u, 0x014030c0u,
            0x014230c0u, 0x01403000u, 0x0142791eu, 0x0141ff1eu,
            0x014df0c0u, 0x014de080u, 0x014ce080u, 0x010000c0u,
            0x010241feu, 0x0109c7feu, 0x014837c0u, 0x01482780u,
            0x01482380u, 0x01001052u, 0x01000700u, 0x0141e700u,
            0x00000000u, 0x00000000u, 0x0109c7fcu, 0x01000000u,
            0x00cffffeu, 0x00000000u, 0x00000000u, 0x00000000u,
            0x00000000u, 0x00000000u, 0x00000000u, 0x00000000u,
        },
    };

    // Full original allocator 00531d80. Allocation/reuse ownership belongs to
    // the caller; this operation does not reserve a unique live group.
    inline constexpr std::uint16_t FirstRagdollSystemGroup = 10;

    inline std::uint16_t nextRagdollSystemGroup(std::uint16_t previous)
    {
        const auto next = static_cast<std::uint16_t>(std::uint32_t(previous) + 1);
        return next == 0 ? FirstRagdollSystemGroup : next;
    }

    struct RagdollInternalCollisionFilter
    {
        RagdollCollisionFilter mMasks = InitialRagdollCollisionFilter;
        std::uint16_t mSystemGroup = 0;
    };
}

#endif

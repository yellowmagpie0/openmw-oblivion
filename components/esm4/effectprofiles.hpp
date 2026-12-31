#pragma once

#include "loadmgef.hpp"

namespace ESM4::EffectProfile
{
    // ENIT stores its flags in the low byte. Preserve exact supported combinations.
    constexpr std::uint8_t itemFlags(std::uint32_t enit) { return static_cast<std::uint8_t>(enit); }
    inline constexpr std::uint8_t ManualValue = 1;
    inline constexpr std::uint8_t ManualFood = ManualValue | 2;
    inline constexpr std::uint8_t ManualSpellCost = 1;

    enum School : std::uint32_t { Alteration, Conjuration, Destruction, Illusion, Mysticism, Restoration };
    inline constexpr std::int32_t NoResistance = -1;
    inline constexpr std::uint32_t StaticActorValue = 0x01000000;
    inline constexpr std::uint32_t NoMagnitude = 0x100;
    inline constexpr std::uint32_t NoDuration = 0x80;

    inline constexpr std::uint32_t NoArea = 0x200;
    inline constexpr std::uint32_t SkipAutoCost = 0x400000;
    inline constexpr std::uint32_t Hostile = 0x01;
    inline constexpr std::uint32_t Recover = 0x02;
    inline constexpr std::uint32_t Detrimental = 0x04;
    inline constexpr std::uint32_t AssociatedWeapon = 0x10000;
    inline constexpr std::uint32_t AssociatedArmor = 0x20000;
    inline constexpr std::uint32_t AssociationMask = 0x70000;
    inline constexpr std::uint32_t AllowSelf = 0x10;
    inline constexpr std::uint32_t AllowTouch = 0x20;
    inline constexpr std::uint32_t AllowTarget = 0x40;
    inline constexpr std::uint32_t HostileProjectile = Hostile | AllowTarget;
    inline constexpr std::uint32_t EnvironmentalFire = HostileProjectile | AllowSelf;
    inline constexpr std::uint32_t FortifyProjectile = Recover | AllowTarget;
    inline constexpr std::uint32_t HostileTouch = Hostile | AllowTouch;
    inline constexpr std::uint32_t Cure = 0x9f0;
    inline constexpr std::uint32_t CompiledParalysis = 0x01000173;
    inline constexpr std::uint32_t LoadedParalysis = 0x01000d73;

    // Exact MGEF flags accepted by the corresponding gameplay path. Chameleon alone uses masks.
    inline constexpr std::uint32_t Summon = 0x00042112;
    inline constexpr std::uint32_t RestoreAttribute = 0x00100870;
    inline constexpr std::uint32_t FortifyAttribute = 0x00101c72;
    inline constexpr std::uint32_t FortifySkill = 0x00081c72;
    inline constexpr std::uint32_t DrainAttribute = 0x00101c77;
    inline constexpr std::uint32_t ChameleonRequired = 0x0100001a;
    inline constexpr std::uint32_t RestoreResource = 0x01000870;
    inline constexpr std::uint32_t Charm = 0x01000c62;
    inline constexpr std::uint32_t Feather = 0x01001876;
    inline constexpr std::uint32_t WaterBreathing = 0x01001972;
    inline constexpr std::uint32_t FortifyResource = 0x01001c72;
    inline constexpr std::uint32_t DamageFatigue = 0x01001c75;
    inline constexpr std::uint32_t DrainHealth = 0x01001c77;
    inline constexpr std::uint32_t FrostShield = 0x01001c7a;
    inline constexpr std::uint32_t AbsorbFatigue = 0x01003825;
    inline constexpr std::uint32_t Light = 0x80001872;
    inline constexpr std::uint32_t ChameleonExcluded = 0x185;

    inline constexpr float DamageFatigueCost = 4.4f;
    inline constexpr float RestoreHealthCost = 10.f;
    inline constexpr float RestoreAttributeCost = 38.f;

    inline bool matchesRestoration(const EffectSettingData& data, std::uint32_t flags, std::uint32_t associated)
    {
        return data.mFlags == flags && !data.mAssociatedForm && data.mAssociatedData == associated
            && data.mSchool == Restoration && data.mResistanceActorValue == NoResistance;
    }
}

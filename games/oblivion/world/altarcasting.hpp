#pragma once

#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/rules/magiccaster.hpp>

namespace ESM { class RefId; }

namespace MWWorld
{
    class World;
    struct OblivionMagicHit;

    struct AltarCast
    {
        std::vector<ESM4::SpellEffect> mEffects;
        unsigned mRange = 0;
        unsigned mRank = 0;
        std::uint8_t mSkill = 0;
        float mCost = 0;
        bool mDailyPower = false;
        bool mScroll = false;
    };

    // Data-defined self and touch powers can use the same release operation
    // as spells. Neither kind of power has a school skill requirement.
    bool supportsPlayerTimedPower(const ESM4::Spell& spell);
    bool supportsPlayerPowerCast(const ESMStore& store, const ESM4::Spell& spell);
    bool requiresMagicProjectile(const ESM4::SpellEffect& effect);
    std::optional<AltarCast> resolveAltarDelivery(const ESMStore& store, const ESM::FormKey& key, bool checkProjectile);
    std::optional<AltarCast> resolveAltarCast(World& world, const ESM::FormKey& key, bool price);
    std::optional<OblivionTargetDamage> altarProjectile(
        const ESMStore& store, const ESM::FormKey& key, const ESMStore* incoming = nullptr);
    bool releaseAltarSpell(World& world, const ESM4::SpellCastState& cast, const AltarCast& source, float power,
        std::vector<OblivionMagicHit>& hits);
    void deliverWeaponStrike(World& world, const ESM::RefId& item, const Ptr& direct);
}

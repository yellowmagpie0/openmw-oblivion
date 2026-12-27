#ifndef OPENMW_MWMECHANICS_OBLIVIONMAGICCASTER_H
#define OPENMW_MWMECHANICS_OBLIVIONMAGICCASTER_H

#include <cstdint>
#include <optional>
#include <string_view>

namespace ESM { struct FormKey; }
namespace ESM4 { struct Book; }
namespace MWBase { class World; }
namespace MWWorld { class ESMStore; class Ptr; class World; }

namespace MWMechanics
{
    // Use current equipment. NPCs, creatures and players in god mode cast at full power.
    float oblivionCombatSpellPower(MWBase::World& world, const MWWorld::Ptr& actor);

    // The action and the HUD use the same cost, rank, power and range.
    // A preview must never consume Magicka or start a power's cooldown.
    struct PlayerSpellCast
    {
        float mCost = 0;
        std::uint8_t mSkill = 0;
        unsigned int mRank = 0;
        bool mAimed = false;
        bool mTouch = false;
        enum class Power { None, Voice, Dementia, Grace, Star, Accession, Timed };
        Power mPower = Power::None;
        std::string_view powerLogName() const;

        enum class Result { Ready, Silenced, PowerUsed, Skill, Magicka };
        unsigned int requiredSkill() const { return mRank * 25; }
        Result check(int skill, float magicka, bool silenced, bool powerReady, bool godMode) const;
        Result check(MWWorld::World& world, const ESM::FormKey& key) const;
    };

    std::optional<PlayerSpellCast> resolvePlayerSpellCast(MWWorld::World& world, const ESM::FormKey& key);
    std::optional<PlayerSpellCast> resolvePlayerScrollCast(const MWWorld::ESMStore& store, const ESM4::Book& scroll);
}

#endif

#pragma once

#include <games/oblivion/rules/appearance.hpp>
#include <games/oblivion/rules/facegen.hpp>
#include <components/esm3/loadnpc.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ESM4
{
    struct Race;
    struct Npc;
}

namespace MWWorld
{
    class World;
}

namespace Oblivion::Ui
{
    struct RaceChoice
    {
        ESM::FormKey mId;
        std::string mName;
        bool mFixedColour = false;
    };

    struct HairColour
    {
        unsigned mIndex;
        std::string mName;
        std::array<std::uint8_t, 3> mRgb;
    };

    struct RaceDraft
    {
        const ESM4::Race* mRace = nullptr;
        bool mFemale = false;
        std::string mName;
        ESM4::PlayerAppearance mFace;
    };

    // Own a draft until the race menu's Done command is accepted. Neither
    // the winning NPC_ record nor the live player is edited during preview.
    class RaceData
    {
    public:
        void start(MWWorld::World& world);
        void refresh(MWWorld::World& world);
        void select(MWWorld::World& world, int step, bool gender);
        void randomize(MWWorld::World& world);
        void commit(MWWorld::World& world) const;
        std::string genderName() const;
        ESM::NPC prototype(MWWorld::World& world) const;
        float age(const ESM4::FaceGenAgeControl& age) const;
        void setAge(const ESM4::FaceGenControls& controls, float value);
        void flipGender(const ESM4::FaceGenControls& controls);
        std::string description(MWWorld::World& world) const;
        float value(int group, const ESM4::FaceGenControl& control) const;
        void setValue(int group, const ESM4::FaceGenControl& control, float value);

        RaceDraft mDraft;
        std::vector<RaceChoice> mHair;
        std::vector<HairColour> mColours;
        std::vector<RaceChoice> mEyes;
        std::vector<const ESM4::Race*> mRaces;

    private:
        void defaultColour();
        void copyTraits(const ESM4::Npc& npc, MWWorld::World& world);
    };
}

#pragma once

#include <components/esm4/actorvalueids.hpp>

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace ESM4
{
    struct RawSubRecord;
    struct Skill;
}

namespace MWWorld
{
    class ESMStore;
    class World;
}

namespace MWGui
{
    class MenuView;
}

namespace Oblivion::Ui
{
    enum class CharacterChoice { Race, BirthSign, Class };

    bool confirmCharacter(const std::string& question, bool yesFirst = false);
    bool confirmChoice(const MWWorld::ESMStore& store, const MWGui::MenuView& view, CharacterChoice choice,
        const std::string& name);

    std::string textSetting(const MWWorld::ESMStore& store, std::string_view key);
    std::string skillLabel(const MWWorld::ESMStore& store, const ESM4::Skill& definition);
    std::string skillLabel(const MWWorld::ESMStore& store, unsigned actorValue);
    std::string recordText(const ESM4::RawSubRecord& sub);
    std::string specializationIcon(unsigned specialization);

    inline constexpr std::array<std::string_view, ESM4::AV::AttributeCount> sAttributeNames{
        "strength", "intelligence", "willpower", "agility", "speed", "endurance", "personality", "luck"
    };

    struct CharacterField
    {
        std::string mName;
        std::string mDescription;
        std::string mIcon;
    };

    // Race, birthsign and class in the order used by the character sheet.
    std::array<CharacterField, 3> characterIdentity(MWWorld::World& world);

    struct CharacterSkill : CharacterField
    {
        unsigned mId = 0;
        unsigned mSpecialization = 0;
        unsigned mGoverningAttribute = 0;
        int mValue = 0;
        int mBase = 0;
        float mExperience = 0;
        float mRequirement = 0;
        bool mMajor = false;
    };

    std::vector<CharacterSkill> characterSkills(MWWorld::World& world);

    struct FactionRank
    {
        std::string mName;
        std::string mRank;
        std::string mNext;
        std::string mIcon;
    };

    std::vector<FactionRank> characterFactions(const MWWorld::World& world);
}

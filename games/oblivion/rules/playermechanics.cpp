#include <games/oblivion/rules/movementdefaults.hpp>
#include <games/oblivion/rules/characterdefaults.hpp>
#include <components/esm4/actorvalueids.hpp>
#include "playermechanics.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <string>

#include <components/misc/constants.hpp>

#include <components/esm4/actor.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadclas.hpp>
#include <components/esm4/loadrace.hpp>

namespace
{
    std::array<float, ESM4::AV::AttributeCount> attributes(const ESM4::AttributeValues& value)
    {
        return { static_cast<float>(value.strength), static_cast<float>(value.intelligence),
            static_cast<float>(value.willpower), static_cast<float>(value.agility), static_cast<float>(value.speed),
            static_cast<float>(value.endurance), static_cast<float>(value.personality), static_cast<float>(value.luck) };
    }

    std::string lower(std::string_view value)
    {
        std::string result(value);
        std::ranges::transform(result, result.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return result;
    }

    void applyBirthSign(ESM4::PlayerCharacterStats& result, const ESM4::BirthSign* sign)
    {
        if (sign == nullptr)
            return;
        std::string id = lower(sign->mEditorId);
        if (id.starts_with("birthsign"))
            id.erase(0, std::string_view("birthsign").size());
        constexpr float attributeBonus = 10.f;
        constexpr float steedSpeedBonus = 20.f;
        constexpr float mageMagicka = 50.f;
        constexpr float apprenticeMagicka = 100.f;
        constexpr float atronachMagicka = 150.f;
        if (id == "warrior")
        {
            result.mAttributes[ESM4::AV::Strength] += attributeBonus;
            result.mAttributes[ESM4::AV::Endurance] += attributeBonus;
        }
        else if (id == "steed")
            result.mAttributes[ESM4::AV::Speed] += steedSpeedBonus;
        else if (id == "thief")
        {
            result.mAttributes[ESM4::AV::Agility] += attributeBonus;
            result.mAttributes[ESM4::AV::Speed] += attributeBonus;
            result.mAttributes[ESM4::AV::Luck] += attributeBonus;
        }
        else if (id == "lady")
        {
            result.mAttributes[ESM4::AV::Willpower] += attributeBonus;
            result.mAttributes[ESM4::AV::Endurance] += attributeBonus;
        }
        else if (id == "mage")
            result.mMagicka += mageMagicka;
        else if (id == "apprentice")
            result.mMagicka += apprenticeMagicka;
        else if (id == "atronach")
        {
            result.mMagicka += atronachMagicka;
            result.mStuntedMagicka = true;
        }
    }
}

int ESM4::playerSkillIndex(std::uint32_t nativeSkill)
{
    return AV::isSkill(nativeSkill)
        ? static_cast<int>(AV::skillIndex(nativeSkill))
        : -1;
}

std::string_view ESM4::playerSkillName(std::size_t index)
{
    static constexpr std::array names{ "Armorer", "Athletics", "Blade", "Block", "Blunt", "Hand to Hand",
        "Heavy Armor", "Alchemy", "Alteration", "Conjuration", "Destruction", "Illusion", "Mysticism",
        "Restoration", "Acrobatics", "Light Armor", "Marksman", "Mercantile", "Security", "Sneak",
        "Speechcraft" };
    return index < names.size() ? names[index] : std::string_view{};
}

ESM4::PlayerCharacterStats ESM4::buildPlayerCharacterStats(
    const Race& race, const Class& characterClass, const BirthSign* birthSign, bool female)
{
    PlayerCharacterStats result;
    result.mAttributes = attributes(female ? race.mAttribFemale : race.mAttribMale);
    constexpr float favoredAttributeBonus = 5.f;
    constexpr float specializationBonus = 5.f;
    constexpr float majorSkillBonus = 20.f;
    result.mSkills.fill(ESM4::InitialPlayerSkill);

    for (const auto& [nativeSkill, bonus] : race.mSkillBonus)
        if (const int index = playerSkillIndex(nativeSkill); index >= 0)
            result.mSkills[index] += bonus;

    for (const std::uint32_t attribute : characterClass.mData.mFavoredAttributes)
        if (attribute < result.mAttributes.size())
            result.mAttributes[attribute] += favoredAttributeBonus;

    for (std::size_t i = 0; i < result.mSkills.size(); ++i)
    {
        const int specialization = static_cast<int>(i / AV::SkillsPerSpecialization);
        if (specialization == static_cast<int>(characterClass.mData.mSpecialization))
            result.mSkills[i] += specializationBonus;
    }
    for (const std::uint32_t nativeSkill : characterClass.mData.mMajorSkills)
        if (const int index = playerSkillIndex(nativeSkill); index >= 0)
            result.mSkills[index] += majorSkillBonus;

    applyBirthSign(result, birthSign);
    result.mHealth = result.mAttributes[ESM4::AV::Endurance] * 2.f;
    result.mMagicka += result.mAttributes[ESM4::AV::Intelligence] * 2.f;
    result.mFatigue = result.mAttributes[ESM4::AV::Strength] + result.mAttributes[ESM4::AV::Willpower]
        + result.mAttributes[ESM4::AV::Agility] + result.mAttributes[ESM4::AV::Endurance];
    result.mCapacity = ESM4::Movement::carryingCapacity(result.mAttributes[ESM4::AV::Strength]);
    result.mBreathTime = ESM4::Movement::breathSeconds(result.mAttributes[ESM4::AV::Endurance]);
    return result;
}

float ESM4::playerEncumbranceFactor(float encumbrance, float capacity)
{
    if (capacity <= 0.f)
        return 0.f;
    return std::clamp(encumbrance / capacity, 0.f, 1.f);
}

float ESM4::playerWalkSpeed(float speed, float encumbrance, float capacity, bool sneaking)
{
    if (encumbrance > std::max(0.f, capacity))
        return 0.f;
    const float base
        = Movement::BaseWalkSpeed + std::clamp(speed, 0.f, float(AttributeCap)) * Movement::SpeedContribution;
    return base * (1.f - Movement::FullLoadPenalty * playerEncumbranceFactor(encumbrance, capacity))
        * (sneaking ? Movement::SneakMultiplier : 1.f);
}

float ESM4::playerRunSpeed(float speed, float encumbrance, float capacity)
{
    return playerWalkSpeed(speed, encumbrance, capacity, false) * Movement::RunMultiplier;
}

float ESM4::playerJumpHeight(float acrobatics, float encumbrance, float capacity)
{
    if (encumbrance > std::max(0.f, capacity))
        return 0.f;
    return (Movement::BaseJumpHeight + std::clamp(acrobatics, 0.f, float(AV::SkillCap)))
        * (1.f - Movement::FullLoadPenalty * playerEncumbranceFactor(encumbrance, capacity));
}

float ESM4::playerJumpVelocity(float acrobatics, float encumbrance, float capacity)
{
    const float height = playerJumpHeight(acrobatics, encumbrance, capacity);
    return std::sqrt(2.f * Constants::GravityConst * Constants::UnitsPerMeter * height);
}

float ESM4::playerRunFatigueCost(float seconds) { return std::max(0.f, seconds) * Movement::RunFatiguePerSecond; }
float ESM4::playerJumpFatigueCost() { return Movement::JumpFatigue; }
float ESM4::playerFatigueRecovery(float seconds) { return std::max(0.f, seconds) * Movement::FatigueRecoveryPerSecond; }

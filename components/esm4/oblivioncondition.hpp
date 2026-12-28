#pragma once

#include "script.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

namespace ESM4::OblivionCondition
{
    // The shared function enum includes other games, some with different meanings at the same ID.
    inline constexpr std::uint16_t GetCrimeGold = 116;
    inline constexpr std::uint16_t CanPayCrimeGold = 127;
    inline constexpr std::uint16_t IsPlayerInJail = 171;
    inline constexpr std::uint16_t GetPCFactionSteal = 197;
    inline constexpr std::uint16_t GetPCFactionSubmitAuthority = 201;
    inline constexpr std::uint16_t GetIsPlayerBirthsign = 224;
    inline constexpr std::uint16_t GetPCFame = 249;
    inline constexpr std::uint16_t GetPCInfamy = 251;
    inline constexpr std::uint16_t GetInvestmentGold = 305;
    inline constexpr std::uint16_t IsTurnArrest = 329;

    enum FormParameters : std::uint8_t { Numeric = 0, First = 1, Second = 2, Both = First | Second };

    struct Function
    {
        std::uint16_t mId;
        std::string_view mName;
        FormParameters mForms;
    };

    // Evaluation uses the existing package lookup labels, including legacy aliases.
    // Parameter masks follow xEdit TES4 wbConditionFunctions except where noted.
    inline constexpr Function Functions[]{
        { FUN_GetDistance, "GetDistance", First },
        { FUN_GetLocked, "GetLocked", Numeric },
        { FUN_GetPos, "GetPos", Numeric },
        { FUN_GetAngle, "GetAngle", Numeric },
        { FUN_GetStartingPos, "GetStartingPos", Numeric },
        { FUN_GetStartingAngle, "GetStartingAngle", Numeric },
        { FUN_GetSecondsPassed, "GetSecondsPassed", Numeric },
        { FUN_GetActorValue, "GetActorValue", Numeric },
        { FUN_GetCurrentTime, "GetCurrentTime", Numeric },
        { FUN_GetScale, "GetScale", Numeric },
        { FUN_IsMoving, "IsMoving", Numeric },
        { FUN_IsTurning, "IsTurning", Numeric },
        { FUN_GetLineOfSight, "GetLineOfSight", First },
        { FUN_GetIsInSameCell, "GetIsInSameCell", First },
        { FUN_GetDisabled, "GetDisabled", Numeric },
        { FUN_GetMenuMode, "GetMenuMode", Numeric },
        { FUN_GetDisease, "GetDisease", Numeric },
        { FUN_GetVampire, "GetVampire", Numeric },
        { FUN_GetClothingValue, "GetClothingValue", Numeric },
        { FUN_SameFaction, "SameFaction", First },
        { FUN_SameRace, "SameRace", First },
        { FUN_SameSex, "SameSex", First },
        { FUN_GetDetected, "GetDetected", First },
        { FUN_GetDead, "GetDead", Numeric },
        { FUN_GetItemCount, "GetItemCount", First },
        { FUN_GetGold, "GetGold", Numeric },
        { FUN_GetSleeping, "GetSleeping", Numeric },
        { FUN_GetTalkedToPC, "GetTalkedToPC", Numeric },
        { FUN_GetScriptVariable, "GetScriptVariable", First },
        { FUN_GetQuestRunning, "GetQuestRunning", First },
        { FUN_GetStage, "GetStage", First },
        { FUN_GetStageDone, "GetStageDone", First },
        { FUN_GetFactionRankDifference, "GetFactionRankDifference", Both },
        { FUN_GetAlarmed, "GetAlarmed", Numeric },
        { FUN_IsRaining, "IsRaining", Numeric },
        { FUN_GetAttacked, "GetAttacked", Numeric },
        { FUN_GetIsCreature, "GetIsCreature", Numeric },
        { FUN_GetLockLevel, "GetLockLevel", Numeric },
        { FUN_GetShouldAttack, "GetShouldAttack", First },
        { FUN_GetInCell, "GetInCell", First },
        { FUN_GetIsClass, "GetIsClass", First },
        { FUN_GetIsRace, "GetIsRace", First },
        { FUN_GetIsSex, "GetIsSex", Numeric },
        { FUN_GetInFaction, "GetInFaction", First },
        { FUN_GetIsID, "GetIsID", First },
        { FUN_GetFactionRank, "GetFactionRank", First },
        { FUN_GetGlobalValue, "GetGlobalValue", First },
        { FUN_IsSnowing, "IsSnowing", Numeric },
        { FUN_GetDisposition, "GetDisposition", First },
        { FUN_GetRandomPercent, "GetRandomPercent", Numeric },
        { FUN_GetQuestVariable, "GetQuestVariable", First },
        { FUN_GetLevel, "GetLevel", Numeric },
        { FUN_GetArmorRating, "GetArmorRating", Numeric },
        { FUN_GetDeadCount, "GetDeadCount", First },
        { FUN_GetIsAlerted, "GetIsAlerted", Numeric },
        { FUN_GetPlayerControlsDisabled, "GetPlayerControlsDisabled", Numeric },
        { FUN_GetHeadingAngle, "GetHeadingAngle", First },
        { FUN_IsWeaponOut, "IsWeaponOut", Numeric },
        { FUN_IsTorchOut, "IsTorchOut", Numeric },
        { FUN_IsShieldOut, "IsShieldOut", Numeric },
        { FUN_IsFacingUp, "IsFacingUp", Numeric },
        { FUN_GetKnockedState, "GetKnockedState", Numeric },
        { FUN_GetWeaponAnimType, "GetWeaponAnimType", Numeric },
        { FUN_IsWeaponSkillType, "IsWeaponSkillType", Numeric },
        { FUN_GetCurrentAIPackage, "GetCurrentAIPackage", Numeric },
        { FUN_IsWaiting, "IsWaiting", Numeric },
        { FUN_IsIdlePlaying, "IsIdlePlaying", Numeric },
        { GetCrimeGold, "GetCrimeGold", Numeric },
        { FUN_GetMajorCrimeCount, "GetMajorCrimeCount", Numeric },
        { FUN_GetActorAggroRadiusViolated, "GetActorAggroRadiusViolated", Numeric },
        { FUN_GetCrime, "GetCrime", First },
        { FUN_IsGreetingPlayer, "IsGreetingPlayer", Numeric },
        { FUN_IsGuard, "IsGuard", Numeric },
        { CanPayCrimeGold, "CanPayCrimeGold", Numeric },
        { FUN_GetFatiguePercentage, "GetFatiguePercentage", Numeric },
        { FUN_GetPCIsClass, "GetPCIsClass", First },
        { FUN_GetPCIsRace, "GetPCIsRace", First },
        { FUN_GetPCIsSex, "GetPCIsSex", Numeric },
        { FUN_GetPCInFaction, "GetPCInFaction", First },
        { FUN_SameFactionAsPC, "SameFactionAsPC", Numeric },
        { FUN_SameRaceAsPC, "SameRaceAsPC", Numeric },
        { FUN_SameSexAsPC, "SameSexAsPC", Numeric },
        { FUN_GetIsReference, "GetIsReference", First },
        { FUN_IsTalking, "IsTalking", Numeric },
        { FUN_GetWalkSpeed, "GetWalkSpeed", Numeric },
        { FUN_GetCurrentAIProcedure, "GetCurrentAIProcedure", Numeric },
        { FUN_GetTrespassWarningLevel, "GetTrespassWarningLevel", Numeric },
        { FUN_IsTrespassing, "IsTrespassing", Numeric },
        { FUN_IsInMyOwnedCell, "IsInMyOwnedCell", Numeric },
        { FUN_GetWindSpeed, "GetWindSpeed", Numeric },
        { FUN_GetCurrentWeatherPercent, "GetCurrentWeatherPercent", Numeric },
        { FUN_GetIsCurrentWeather, "GetIsCurrentWeather", First },
        { FUN_IsContinuingPackagePCNear, "IsContinuingPackagePCNear", Numeric },
        { FUN_CanHaveFlames, "CanHaveFlames", Numeric },
        { FUN_HasFlames, "HasFlames", Numeric },
        { FUN_GetOpenState, "GetOpenState", Numeric },
        { FUN_GetSitting, "GetSitting", Numeric },
        { FUN_GetFurnitureMarkerID, "GetFurnitureMarkerID", Numeric },
        { FUN_GetIsCurrentPackage, "GetIsCurrentPackage", First },
        { FUN_IsCurrentFurnitureRef, "IsCurrentFurnitureRef", First },
        { FUN_IsCurrentFurnitureObj, "IsCurrentFurnitureObj", First },
        { FUN_GetDayofWeek, "GetDayofWeek", Numeric },
        { IsPlayerInJail, "IsPlayerInJail", Numeric },
        { FUN_GetTalkedToPCParam, "GetTalkedToPCParam", First },
        { FUN_IsPCSleeping, "IsPCSleeping", Numeric },
        { FUN_IsPCAMurderer, "IsPCAMurderer", Numeric },
        { FUN_GetDetectionLevel, "GetDetectionLevel", First },
        { FUN_GetEquipped, "GetEquipped", First },
        { FUN_IsSwimming, "IsSwimming", Numeric },
        { FUN_GetAmountSoldStolen, "GetAmountSoldStolen", Numeric },
        { FUN_GetIgnoreCrime, "GetIgnoreCrime", Numeric },
        { FUN_GetPCExpelled, "GetPCExpelled", First },
        { FUN_GetPCFactionMurder, "GetPCFactionMurder", First },
        { GetPCFactionSteal, "GetPCEnemyofFaction", First },
        { FUN_GetPCFactionAttack, "GetPCFactionAttack", First },
        { GetPCFactionSubmitAuthority, {}, First },
        { FUN_GetDestroyed, "GetDestroyed", Numeric },
        { FUN_HasMagicEffect, "HasMagicEffect", First },
        { FUN_GetDefaultOpen, "GetDefaultOpen", Numeric },
        { FUN_GetAnimAction, "GetAnimAction", Numeric },
        { FUN_IsSpellTarget, "IsSpellTarget", First },
        // Keep the legacy callback lookup spelling. This TES4 operand is a birthsign FormID.
        { GetIsPlayerBirthsign, "GetVATSMode", First },
        { FUN_GetPersuasionNumber, "GetPersuasionNumber", Numeric },
        { FUN_GetSandman, "GetSandman", Numeric },
        { FUN_GetCannibal, "GetCannibal", Numeric },
        { FUN_GetIsClassDefault, "GetIsClassDefault", First },
        { FUN_GetClassDefaultMatch, "GetClassDefaultMatch", Numeric },
        { FUN_GetInCellParam, "GetInCellParam", Both },
        { FUN_GetVatsTargetHeight, "GetVatsTargetHeight", Numeric },
        { FUN_GetIsGhost, "GetIsGhost", Numeric },
        { FUN_GetUnconscious, "GetUnconscious", Numeric },
        { FUN_GetRestrained, "GetRestrained", Numeric },
        { FUN_GetIsUsedItem, "GetIsUsedItem", First },
        { FUN_GetIsUsedItemType, "GetIsUsedItemType", Numeric },
        { GetPCFame, "GetPCFame", Numeric },
        { GetPCInfamy, "GetPCInfamy", Numeric },
        { FUN_GetIsPlayableRace, "GetIsPlayableRace", Numeric },
        { FUN_GetOffersServicesNow, "GetOffersServicesNow", Numeric },
        { FUN_GetUsedItemLevel, "GetUsedItemLevel", Numeric },
        { FUN_GetUsedItemActivate, "GetUsedItemActivate", Numeric },
        { FUN_GetBarterGold, "GetBarterGold", Numeric },
        { FUN_IsTimePassing, "IsTimePassing", Numeric },
        { FUN_IsPleasant, "IsPleasant", Numeric },
        { FUN_IsCloudy, "IsCloudy", Numeric },
        { FUN_GetArmorRatingUpperBody, "GetArmorRatingUpperBody", Numeric },
        { FUN_GetBaseActorValue, "GetBaseActorValue", Numeric },
        { FUN_IsOwner, "IsOwner", First },
        { FUN_IsCellOwner, "IsCellOwner", Both },
        { FUN_IsHorseStolen, "IsHorseStolen", Numeric },
        { FUN_IsLeftUp, "IsLeftUp", Numeric },
        { FUN_IsSneaking, "IsSneaking", Numeric },
        { FUN_IsRunning, "IsRunning", Numeric },
        { FUN_GetFriendHit, "GetFriendHit", First },
        { FUN_IsInCombat, "IsInCombat", Numeric },
        { FUN_IsInInterior, "IsInInterior", Numeric },
        { FUN_IsWaterObject, "IsWaterObject", Numeric },
        { GetInvestmentGold, "GetInvestmentGold", Numeric },
        { FUN_IsActorUsingATorch, "IsActorUsingATorch", Numeric },
        // SE04Shell and SE06 pass the Palace Grounds WRLD in the first
        // parameter. Resolve that reference even with a shifted master.
        { FUN_GetInWorldspace, "GetInWorldspace", First },
        { FUN_GetPCMiscStat, "GetPCMiscStat", Numeric },
        { FUN_GetNoRumors, "GetNoRumors", Numeric },
        { FUN_IsRidingHorse, "IsRidingHorse", Numeric },
        { IsTurnArrest, "IsTurnArrest", Numeric },
        { FUN_IsInDangerousWater, "IsInDangerousWater", Numeric },
        { FUN_GetIgnoreFriendlyHits, "GetIgnoreFriendlyHits", Numeric },
        { FUN_IsPlayersLastRiddenHorse, "IsPlayersLastRiddenHorse", Numeric },
        { FUN_IsActor, "IsActor", Numeric },
        { FUN_IsEssential, "IsEssential", Numeric },
        { FUN_IsPlayerMovingIntoNewSpace, "IsPlayerMovingIntoNewSpace", Numeric },
        { FUN_GetPlayerInSEWorld, "GetPlayerInSEWorld", Numeric },
    };
    static_assert([] {
        for (std::size_t i = 1; i < std::size(Functions); ++i)
            if (Functions[i - 1].mId >= Functions[i].mId)
                return false;
        return true;
    }());

    constexpr const Function* lookup(std::uint32_t id)
    {
        const auto* it = std::lower_bound(std::begin(Functions), std::end(Functions), id,
            [](const Function& entry, std::uint32_t value) { return entry.mId < value; });
        return it != std::end(Functions) && it->mId == id ? it : nullptr;
    }

    constexpr FormParameters formParameters(std::uint32_t id)
    {
        if (const auto* fn = lookup(id))
            return fn->mForms;
        // Extended xEdit signatures are used for relocation only.
        constexpr std::uint32_t firstExtendedRange = 2213, lastExtendedRange = 2233;
        if (id >= firstExtendedRange && id <= lastExtendedRange)
            return First;
        constexpr std::uint32_t extendedFirstA = 1107, extendedFirstB = 1122, extendedSecond = 1124;
        switch (id)
        {
            case extendedFirstA:
            case extendedFirstB: return First;
            case extendedSecond: return Second;
            default: return Numeric;
        }
    }
}

#include "oblivionactorstats.hpp"
#include "oblivionhealthability.hpp"
#include "oblivionvisualability.hpp"
#include "oblivionactorupdatesettings.hpp"

#include "../mwmechanics/oblivioncombat.hpp"

#include "esmstore.hpp"
#include "class.hpp"
#include "player.hpp"
#include "worldimp.hpp"
#include "../mwmechanics/npcstats.hpp"
#include "../mwbase/environment.hpp"
#include "../mwbase/world.hpp"
#include "../mwmechanics/creaturestats.hpp"

#include <components/esm/records.hpp>
#include <components/esm4/combatsettings.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadefsh.hpp>
#include <components/esm4/runtimereferences.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/obscript/parser.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <bit>
#include <set>
#include <stdexcept>
#include <utility>
#include <vector>

namespace MWWorld
{
    std::optional<OblivionHealthAbility> resolveOblivionHealthAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != 4 || spell.mEffects.empty())
            return std::nullopt;

        OblivionHealthAbility ability;
        bool hasHealthEffect = false;
        for (const auto& effect : spell.mEffects)
        {
            if (effect.mId == ESM::fourCC("RSPA") && effect.mActorValue == 66 && !effect.mRange
                && !effect.mArea && !effect.mDuration && !effect.mScriptEffect)
            {
                ability.mHasParalysisResistance = true;
                continue;
            }
            if (effect.mActorValue != 8 || effect.mRange || effect.mArea || effect.mScriptEffect)
                return std::nullopt;
            // Grummite regeneration is an ongoing Ability4 even though its Restore Health EFIT has duration 1.
            if (effect.mDuration && (effect.mId != ESM::fourCC("REHE") || effect.mDuration != 1))
                return std::nullopt;
            if (effect.mId == ESM::fourCC("REHE"))
                ability.mRestorePerSecond += effect.mMagnitude;
            else if (effect.mId == ESM::fourCC("FOHE"))
                ability.mFortify += effect.mMagnitude;
            else
                return std::nullopt;
            hasHealthEffect = true;
        }
        if (!hasHealthEffect || (ability.mHasParalysisResistance && (ability.mFortify != 0.f
                || ability.mRestorePerSecond == 0.f)))
            return std::nullopt;
        return ability;
    }

    std::span<const ESM::FormId> oblivionActorBaseSpells(const ESMStore& store, const ESM::FormKey& base)
    {
        if (const auto* npc = store.search<ESM4::Npc>(base))
            return npc->mSpell;
        if (const auto* creature = store.search<ESM4::Creature>(base))
            return creature->mSpell;
        return {};
    }

    static const ESM4::Script* waterHealingScript(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != 4 || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("SEFF") || effect.mRange || effect.mArea || effect.mDuration || effect.mMagnitude
            || !effect.mScriptEffect)
            return nullptr;
        return store.search<ESM4::Script>(effect.mScriptEffect->mScript);
    }

    std::optional<ESM::FormKey> resolveOblivionWaterHealingScript(const ESMStore& store, const ESM4::Spell& spell)
    {
        const auto* script = waterHealingScript(store, spell);
        if (script && (Misc::StringUtils::ciEqual(script->mEditorId, "SEAbGrummite1Script")
                          || Misc::StringUtils::ciEqual(script->mEditorId, "SEAbBaliwogScript")))
            return spell.mEffects.front().mScriptEffect->mScript;
        return std::nullopt;
    }

    bool hasOblivionBaliwogWaterHealing(const ESMStore& store, const ESM4::Creature& creature)
    {
        return std::ranges::any_of(creature.mSpell, [&](ESM::FormId id) {
            const auto* spell = store.get<ESM4::Spell>().search(id);
            const auto* script = spell ? waterHealingScript(store, *spell) : nullptr;
            return script && Misc::StringUtils::ciEqual(script->mEditorId, "SEAbBaliwogScript");
        });
    }

    std::optional<OblivionMagicWeaknessAbility> resolveOblivionMagicWeaknessAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != 4 || spell.mEffects.size() != 2)
            return std::nullopt;

        OblivionMagicWeaknessAbility ability;
        for (const auto& effect : spell.mEffects)
        {
            if (effect.mRange || effect.mArea || !effect.mMagnitude || effect.mScriptEffect)
                return std::nullopt;
            if (effect.mId == ESM::fourCC("DGHE") && effect.mActorValue == 8)
                ability.mDamagePerSecond = effect.mMagnitude;
            else if (effect.mId == ESM::fourCC("WKMA") && effect.mActorValue == 64 && !effect.mDuration)
                ability.mWeakness = effect.mMagnitude;
            else
                return std::nullopt;
        }
        if (ability.mDamagePerSecond == 0.f || ability.mWeakness == 0.f)
            return std::nullopt;
        return ability;
    }

    ESM4::ACBS_TES4 oblivionActorLevelConfig(ESM4::ACBS_TES4 config, const ESM4::RuntimeActorLevel* levelOverride)
    {
        if (levelOverride)
        {
            config.levelOrOffset = levelOverride->mLevelOrOffset;
            if (levelOverride->mScaled) config.flags |= ESM4::Npc::TES4_PCLevelOffset;
            else config.flags &= ~ESM4::Npc::TES4_PCLevelOffset;
            config.calcMin = levelOverride->mMinimum;
            config.calcMax = levelOverride->mMaximum;
        }
        return config;
    }

    std::string_view oblivionActorName(const ESM::FormKey& base, std::string_view authoredName)
    {
        const auto* world = dynamic_cast<const World*>(MWBase::Environment::get().getWorldOrNull());
        const auto* combat = world ? world->getOblivionCombatService() : nullptr;
        const auto* saved = combat ? combat->findActorBase(base) : nullptr;
        return saved && saved->mFullName ? std::string_view(*saved->mFullName) : authoredName;
    }

    const std::array<ESM::RefId, 21>& oblivionSkillIds()
    {
        // ESM::Skill IDs are dynamically initialized in loadskil.cpp.
        // Keep this table function-local so it cannot copy those IDs
        // during static initialization before their backing strings
        // exist.
        static const std::array<ESM::RefId, 21> ids = { ESM::Skill::Armorer, ESM::Skill::Athletics,
            ESM::Skill::LongBlade, ESM::Skill::Block, ESM::Skill::BluntWeapon, ESM::Skill::HandToHand,
            ESM::Skill::HeavyArmor, ESM::Skill::Alchemy, ESM::Skill::Alteration, ESM::Skill::Conjuration,
            ESM::Skill::Destruction, ESM::Skill::Illusion, ESM::Skill::Mysticism, ESM::Skill::Restoration,
            ESM::Skill::Acrobatics, ESM::Skill::LightArmor, ESM::Skill::Marksman, ESM::Skill::Mercantile,
            ESM::Skill::Security, ESM::Skill::Sneak, ESM::Skill::Speechcraft };
        return ids;
    }

    OblivionActorBaseStats resolveOblivionActorConstructionStats(const ESMStore& store,
        ESM::FormId actorBase, bool scaled)
    {
        auto key = store.get<ESM4::Npc>().findFormKey(ESM::RefId(actorBase));
        if (!key)
            key = store.get<ESM4::Creature>().findFormKey(ESM::RefId(actorBase));
        if (!key)
            throw std::runtime_error("Native actor construction lacks a stable base identity");
        const auto* world = dynamic_cast<const World*>(MWBase::Environment::get().getWorldOrNull());
        const auto* combat = world ? world->getOblivionCombatService() : nullptr;
        const auto* base = combat ? combat->findActorBase(*key) : nullptr;
        const auto* levelOverride = base && base->mLevel ? &*base->mLevel : nullptr;
        std::optional<std::uint16_t> playerLevel;
        if (levelOverride ? levelOverride->mScaled : scaled)
        {
            const auto player = MWBase::Environment::get().getWorld()->getPlayerPtr();
            if (player.isEmpty())
                throw std::runtime_error("Native scaled actor construction requires the player");
            const int level = player.getClass().getCreatureStats(player).getLevel();
            if (level < 1 || level > std::numeric_limits<std::uint16_t>::max())
                throw std::runtime_error("Native actor construction has invalid player base level");
            playerLevel = static_cast<std::uint16_t>(level);
        }
        return resolveOblivionActorBaseStats(
            store, *key, playerLevel, levelOverride, base && base->mClass ? &*base->mClass : nullptr);
    }

    namespace
    {
        template <typename T> std::vector<const T*> winningRecords(const ESMStore& store)
        {
            const auto& records = store.get<T>();
            std::vector<const T*> result;
            std::set<ESM::FormId> seen;
            for (const auto& record : records)
                if (seen.insert(record.mId).second)
                    result.push_back(records.search(record.mId));
            return result;
        }

        std::array<std::uint8_t, 8> attributes(const ESM4::AttributeValues& value)
        {
            return {value.strength, value.intelligence, value.willpower, value.agility,
                value.speed, value.endurance, value.personality, value.luck};
        }

        std::int16_t level(const ESM4::ACBS_TES4& base, std::optional<std::uint16_t> playerLevel)
        {
            const auto result = ESM4::resolveActorLevel(base, playerLevel);
            if (result < 1)
                throw std::invalid_argument("unsupported nonpositive resolved actor level");
            return result;
        }

        OblivionActorBaseStats npcStats(const ESMStore& store, const ESM4::Npc& npc,
            std::optional<std::uint16_t> playerLevel, const ESM4::RuntimeActorLevel* levelOverride,
            const ESM::FormKey* classOverride)
        {
            if (!npc.mIsTES4)
                throw std::invalid_argument("actor is not a TES4 NPC");
            OblivionActorBaseStats result{};
            result.mLevel = level(oblivionActorLevelConfig(npc.mBaseConfig.tes4, levelOverride), playerLevel);
            result.mAttributes = attributes(npc.mData.attribs);
            const auto& s = npc.mData.skills;
            result.mSkills = {s.armorer, s.athletics, s.blade, s.block, s.blunt, s.handToHand,
                s.heavyArmor, s.alchemy, s.alteration, s.conjuration, s.destruction, s.illusion,
                s.mysticism, s.restoration, s.acrobatics, s.lightArmor, s.marksman, s.mercantile,
                s.security, s.sneak, s.speechcraft};
            result.mHealth = npc.mData.health;
            result.mMagicka = npc.mBaseConfig.tes4.baseSpell;
            result.mFatigue = npc.mBaseConfig.tes4.fatigue;
            if (!(npc.mBaseConfig.tes4.flags & ESM4::Npc::TES4_AutoCalcStats))
                return result;
            const auto* race = store.get<ESM4::Race>().search(npc.mRace);
            const auto* characterClass = classOverride ? store.search<ESM4::Class>(*classOverride)
                                                       : store.get<ESM4::Class>().search(npc.mClass);
            if (!race || !race->mTES4SkillBonuses || !characterClass)
                throw std::invalid_argument("missing native race/class auto-calculation input");
            const auto skills = ESM4::resolveSkillDefinitions(winningRecords<ESM4::Skill>(store));
            const auto settings = winningRecords<ESM4::GameSetting>(store);
            ESM4::NpcAutoStatsInput input{};
            input.mLevel = result.mLevel;
            input.mRaceAttributes = attributes(npc.mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female
                    ? race->mAttribFemale : race->mAttribMale);
            input.mAuthoredPersonality = npc.mData.attribs.personality;
            input.mFavoredAttributes = characterClass->mData.mFavoredAttributes;
            input.mMajorSkills = characterClass->mData.mMajorSkills;
            input.mSpecialization = characterClass->mData.mSpecialization;
            for (std::size_t i = 0; i < skills.size(); ++i)
                input.mSkills[i] = {skills[i]->mData->mGoverningAttribute, skills[i]->mData->mSpecialization};
            for (std::size_t i = 0; i < input.mRaceBonuses.size(); ++i)
                input.mRaceBonuses[i] = {(*race->mTES4SkillBonuses)[i].mSkill, (*race->mTES4SkillBonuses)[i].mBonus};
            const auto calculated = ESM4::calculateNpcAutoStats(input, ESM4::buildNpcAutoStatsSettings(settings));
            result.mAttributes = calculated.mAttributes;
            result.mSkills = calculated.mSkills;
            const auto& a = result.mAttributes;
            const auto dynamic = ESM4::calculateNpcDynamicStats({a[0], a[1], a[2], a[3], a[5], result.mLevel,
                input.mFavoredAttributes[0] == 5 || input.mFavoredAttributes[1] == 5, input.mSpecialization},
                ESM4::buildNpcDynamicStatsSettings(settings));
            result.mHealth = dynamic.mHealth;
            result.mMagicka = dynamic.mMagicka;
            result.mFatigue = dynamic.mFatigue;
            return result;
        }
    }

    thread_local ScopedOblivionActorSettings* ScopedOblivionActorSettings::sActive = nullptr;

    ScopedOblivionActorSettings::ScopedOblivionActorSettings(const ESMStore& store)
        : mStore(store)
        , mPrevious(std::exchange(sActive, this))
    {
    }

    ScopedOblivionActorSettings::~ScopedOblivionActorSettings()
    {
        sActive = mPrevious;
    }

    template <class T, class Builder>
    T ScopedOblivionActorSettings::resolve(
        const ESMStore& store, std::optional<T> ScopedOblivionActorSettings::* member, Builder build)
    {
        if (!sActive || &sActive->mStore != &store)
            return build(winningRecords<ESM4::GameSetting>(store));
        auto& cached = sActive->*member;
        if (!cached)
            cached = build(winningRecords<ESM4::GameSetting>(store));
        return *cached;
    }

    MWMechanics::OblivionFrameSettings resolveOblivionFrameSettings(const ESMStore& store)
    {
        return ScopedOblivionActorSettings::resolve(store, &ScopedOblivionActorSettings::mFrame,
            [](const auto& settings) -> MWMechanics::OblivionFrameSettings {
                return {{ESM4::buildMovementFatigueSettings(settings), ESM4::buildFatigueRegenerationSettings(settings),
                            ESM4::buildCombatMasterySettings(settings), ESM4::buildPlayerDynamicBaseSettings(settings),
                            ESM4::buildBowFatigueSettings(settings)}, ESM4::buildMagickaRegenerationSettings(settings)};
            });
    }

    OblivionArmorWeightSettings resolveOblivionArmorWeightSettings(const ESMStore& store)
    {
        return ScopedOblivionActorSettings::resolve(store, &ScopedOblivionActorSettings::mArmorWeight,
            [](const auto& settings) -> OblivionArmorWeightSettings {
                return {ESM4::buildCombatMasterySettings(settings), ESM4::buildArmorMasterySettings(settings)};
            });
    }

    float resolveOblivionFriendHitTimer(const ESMStore& store)
    {
        return ESM4::buildFriendHitTimer(winningRecords<ESM4::GameSetting>(store));
    }

    MWMechanics::OblivionFatigueSettings resolveOblivionFatigueSettings(const ESMStore& store)
    {
        const auto settings = winningRecords<ESM4::GameSetting>(store);
        return {ESM4::buildMovementFatigueSettings(settings), ESM4::buildFatigueRegenerationSettings(settings),
            ESM4::buildCombatMasterySettings(settings), ESM4::buildPlayerDynamicBaseSettings(settings), ESM4::buildBowFatigueSettings(settings)};
    }

    ESM4::FatigueRegenerationSettings resolveOblivionFatigueRegenerationSettings(const ESMStore& store)
    {
        return ESM4::buildFatigueRegenerationSettings(winningRecords<ESM4::GameSetting>(store));
    }

    ESM4::SwimBreathSettings resolveOblivionSwimBreathSettings(const ESMStore& store)
    {
        return ESM4::buildSwimBreathSettings(winningRecords<ESM4::GameSetting>(store));
    }

    ESM4::EssentialRecoverySettings resolveOblivionEssentialRecoverySettings(const ESMStore& store)
    {
        return ScopedOblivionActorSettings::resolve(store, &ScopedOblivionActorSettings::mRecovery,
            ESM4::buildEssentialRecoverySettings);
    }

    ESM4::MeleeInputSettings resolveOblivionMeleeInputSettings(const ESMStore& store)
    {
        return ESM4::buildMeleeInputSettings(winningRecords<ESM4::GameSetting>(store));
    }

    ESM4::PlayerDynamicBaseSettings resolveOblivionPlayerDynamicBaseSettings(const ESMStore& store)
    {
        return ESM4::buildPlayerDynamicBaseSettings(winningRecords<ESM4::GameSetting>(store));
    }

    ESM4::RuntimeActorValues resolveOblivionInitialNonPlayerValues(const ESMStore& store,
        const ESM::FormKey& actor, const ESM::FormKey& actorBase,
        std::optional<std::uint16_t> playerLevel, ESM4::ActorValueProcess process,
        const ESM4::RuntimeActorLevel* levelOverride, const ESM::FormKey* classOverride)
    {
        if (actor.isNull() || ESM4::runtimeReferenceKey(actor) == ESM::FormKey::dynamic("player", 1))
            throw std::invalid_argument("native nonplayer construction requires a nonplayer actor identity");
        if (process != ESM4::ActorValueProcess::Low && process != ESM4::ActorValueProcess::Active)
            throw std::runtime_error("native actor construction has an invalid process");
        const auto* npc = store.search<ESM4::Npc>(actorBase);
        const auto* creature = store.search<ESM4::Creature>(actorBase);
        if ((!npc && !creature) || (npc && creature)
            || (npc && (!npc->mIsTES4 || npc->mFormKey != actorBase))
            || (creature && (!creature->mAttackReach || creature->mFormKey != actorBase)))
            throw std::invalid_argument("native actor construction has a missing or mismatched winning base");
        const auto stats = resolveOblivionActorBaseStats(store, actorBase, playerLevel, levelOverride, classOverride);
        const auto& ai = npc ? npc->mAIData : creature->mAIData;
        ESM4::RuntimeActorValues result;
        result.mActor = actor;
        result.mBase = actorBase;
        result.mProcess = process;
        result.mBounty.emplace(); // A fresh reference has no ExtraCrimeGold: owned zero.
        if (process == ESM4::ActorValueProcess::Active)
        {
            result.mProcessKnockedState = 0; // Original High/MiddleHigh constructor64B52D.
            result.mProcessAction = -1; // Original High constructor628FAC.
        }
        for (std::size_t i = 0; i < stats.mAttributes.size(); ++i)
            result.mValues[i].mBase = stats.mAttributes[i];
        result.mNonPlayerFormHealth = std::bit_cast<std::int32_t>(stats.mHealth);
        result.mValues[8].mBase = static_cast<float>(*result.mNonPlayerFormHealth);
        result.mValues[9].mBase = stats.mMagicka;
        result.mValues[10].mBase = stats.mFatigue;
        for (std::size_t i = 0; i < stats.mSkills.size(); ++i)
            result.mValues[12 + i].mBase = stats.mSkills[i];
        const std::array<std::uint8_t, 4> settings{ai.aggression, ai.confidence, ai.energyLevel, ai.responsibility};
        for (std::size_t i = 0; i < settings.size(); ++i)
            result.mValues[33 + i].mBase = settings[i];
        const auto modifiers = ESM4::initialActorValueModifierStorage(result.mOwner, process);
        for (std::size_t av = 0; av < result.mValues.size(); ++av)
            result.mValues[av].mModifiers = modifiers[av];
        result.validate();
        return result;
    }

    ESM4::ActorCharacterBaseStats resolveOblivionPlayerCharacterBaseStats(const ESMStore& store,
        const ESM::RefId& raceId, const ESM::RefId& classId, bool female, std::int16_t actorLevel)
    {
        return resolveOblivionPlayerCharacterBaseStats(store, raceId, classId, female, actorLevel, nullptr);
    }

    ESM4::ActorCharacterBaseStats resolveOblivionPlayerCharacterBaseStats(const ESMStore& store,
        const ESM::RefId& raceId, const ESM::RefId& classId, bool female, std::int16_t actorLevel,
        const ESM::Class* preparedCustomClass)
    {
        if (preparedCustomClass && preparedCustomClass->mId != classId)
            throw std::invalid_argument("prepared native Player custom class identity mismatch");
        const auto* race = store.get<ESM4::Race>().search(raceId);
        const auto* characterClass = store.get<ESM4::Class>().search(classId);
        ESM4::Class translated{};
        const bool nativeClass = characterClass != nullptr;
        if (!characterClass)
        {
            const auto* custom = preparedCustomClass ? preparedCustomClass : store.get<ESM::Class>().search(classId);
            if (!custom)
                throw std::invalid_argument("missing native Player class calculation input");
            for (std::size_t i = 0; i < translated.mData.mFavoredAttributes.size(); ++i)
            {
                const auto index = ESM::Attribute::refIdToIndex(custom->mData.mAttribute[i]);
                if (index < 0 || index >= 8)
                    throw std::invalid_argument("invalid native Player custom favored attribute");
                translated.mData.mFavoredAttributes[i] = index;
            }
            translated.mData.mSpecialization = custom->mData.mSpecialization;
            const auto nativeSkill = [&](const ESM::RefId& id) -> std::uint32_t {
                const auto& ids = oblivionSkillIds();
                const auto found = std::find(ids.begin(), ids.end(), id);
                if (found == ids.end())
                    throw std::invalid_argument("invalid native Player custom major skill");
                return 12 + std::distance(ids.begin(), found);
            };
            // The shared custom-class dialog projects seven majors into five
            // major slots and the first two minor slots. Read only that
            // established projection; the three spare minor slots are not
            // native majors and must not affect the result.
            for (std::size_t i = 0; i < 5; ++i)
                translated.mData.mMajorSkills[i] = nativeSkill(custom->mData.mSkills[i][1]);
            translated.mData.mMajorSkills[5] = nativeSkill(custom->mData.mSkills[0][0]);
            translated.mData.mMajorSkills[6] = nativeSkill(custom->mData.mSkills[1][0]);
            characterClass = &translated;
        }
        if (!race || !race->mTES4SkillBonuses || !characterClass)
            throw std::invalid_argument("missing native Player race/class calculation input");
        const auto skills = ESM4::resolveSkillDefinitions(winningRecords<ESM4::Skill>(store));
        const auto settings = winningRecords<ESM4::GameSetting>(store);
        ESM4::ActorCharacterBaseInput input{};
        input.mLevel = actorLevel;
        input.mRaceAttributes = attributes(female ? race->mAttribFemale : race->mAttribMale);
        input.mFavoredAttributes = characterClass->mData.mFavoredAttributes;
        input.mMajorSkills = characterClass->mData.mMajorSkills;
        input.mSpecialization = characterClass->mData.mSpecialization;
        for (std::size_t i = 0; i < skills.size(); ++i)
            input.mSkills[i] = {skills[i]->mData->mGoverningAttribute, skills[i]->mData->mSpecialization};
        for (std::size_t i = 0; i < input.mRaceBonuses.size(); ++i)
            input.mRaceBonuses[i] = {(*race->mTES4SkillBonuses)[i].mSkill, (*race->mTES4SkillBonuses)[i].mBonus};
        const auto temporaryClass = store.resolveEsm4RuntimeFormId(ESM4::buildCharacterGenerationClassId(settings));
        const bool temporary = nativeClass && temporaryClass && characterClass->mId == *temporaryClass;
        return ESM4::calculatePlayerCharacterBaseStats(input, ESM4::buildNpcAutoStatsSettings(settings), temporary);
    }

    OblivionPlayerSpellInputs resolveOblivionPlayerSpellInputs(
        const ESMStore& store, const ESM::RefId& raceId, const ESM::RefId& birthSignId)
    {
        const auto playerKey = ESM::FormKey::content("Oblivion.esm", 7);
        const auto* player = store.search<ESM4::Npc>(playerKey);
        const auto* race = store.get<ESM4::Race>().search(raceId);
        const auto* sign = birthSignId.empty() ? nullptr : store.get<ESM4::BirthSign>().search(birthSignId);
        if (!player || !player->mIsTES4 || player->mFormKey != playerKey || !race || (!birthSignId.empty() && !sign))
            throw std::invalid_argument("missing winning native Player/race/birthsign spell source");
        OblivionPlayerSpellInputs result;
        std::vector<ESM::FormKey> passives;
        std::set<ESM::FormKey> seen;
        const auto collect = [&](const auto& source) {
            for (const auto id : source)
            {
                if (id.isZeroOrUnset())
                    throw std::invalid_argument("null native character source spell");
                const auto key = store.get<ESM4::Spell>().findFormKey(ESM::RefId(id));
                const auto* spell = key ? store.get<ESM4::Spell>().searchStatic(*key) : nullptr;
                if (!spell || !spell->mData || spell->mData->mType > 4)
                    throw std::invalid_argument("missing or malformed winning native character source spell");
                if (!seen.insert(*key).second)
                    continue;
                result.mDeclaredSpells.push_back(*key);
                if (spell->mData->mType == 4)
                    passives.push_back(*key);
                else if (spell->mData->mType == 1)
                    throw std::invalid_argument("native character disease execution is not admitted");
            }
        };
        collect(player->mSpell);
        collect(race->mBonusSpells);
        if (sign)
            collect(sign->mSpells);
        result.mPassiveAbilities = resolveOblivionPassiveAbilityInputs(store, passives);
        return result;
    }

    ESM4::RuntimeActorValues resolveOblivionLegacyPlayerValues(Player& player, const ESMStore& store)
    {
        auto result = resolveOblivionInitialPlayerValues(store);
        // A legacy shared bounty is not evidence of zero native crime gold.
        // Keep its authority unresolved until deliberate legacy admission.
        result.mBounty.reset();
        result.mReputation.reset();
        const auto ptr = player.getPlayer();
        const auto& stats = ptr.getClass().getNpcStats(ptr);
        const auto copyStat = [&](std::uint8_t av, const MWMechanics::AttributeValue& value) {
            if (!std::isfinite(value.getBase()) || value.getBase() != std::floor(value.getBase())
                || value.getBase() < 0 || value.getBase() > 255)
                throw std::invalid_argument("legacy Player attribute/skill cannot use native byte storage");
            result.mValues[av] = {value.getBase(), {0.f, value.getModifier(), -value.getDamage()}};
        };
        for (std::uint8_t i = 0; i < 8; ++i)
            copyStat(i, stats.getAttribute(ESM::Attribute::indexToRefId(i)));
        const auto& skills = oblivionSkillIds();
        for (std::uint8_t i = 0; i < skills.size(); ++i)
            copyStat(12 + i, stats.getSkill(skills[i]));
        const std::array<const MWMechanics::DynamicStat<float>*, 3> resources{
            &stats.getHealth(), &stats.getMagicka(), &stats.getFatigue()};
        std::array<float, 4> cachedBases;
        for (std::size_t i = 0; i < resources.size(); ++i)
        {
            const auto& resource = *resources[i];
            cachedBases[i] = resource.getBase();
            const float damage = static_cast<float>(double(resource.getCurrent())
                - double(resource.getBase()) - double(resource.getModifier()));
            // Legacy DynamicStat's modifier contributes to both maximum and
            // current. It is not evidence of a native Script channel.
            result.mValues[8 + i] = {resource.getBase(), {resource.getModifier(), 0.f, damage}};
            const float current = ESM4::composeActorValue(result.mValues[8 + i], result.mOwner, result.mProcess);
            if ((current > 0) != (resource.getCurrent() > 0))
                throw std::invalid_argument("legacy Player resource conversion changes its zero boundary");
        }
        cachedBases[3] = ptr.getClass().getCapacity(ptr);
        std::array<std::int32_t, 8> attributes;
        for (std::uint8_t i = 0; i < attributes.size(); ++i)
            attributes[i] = ESM4::composeIntegerActorValue(static_cast<std::int32_t>(result.mValues[i].mBase),
                result.mValues[i].mModifiers, result.mOwner, result.mProcess);
        result.mPlayerFormValues = ESM4::legacyPlayerFormValues(cachedBases, attributes,
            resolveOblivionPlayerDynamicBaseSettings(store));
        for (std::size_t i = 0; i < cachedBases.size(); ++i)
            result.mValues[8 + i].mBase = cachedBases[i];
        const std::array ai{MWMechanics::AiSetting::Fight, MWMechanics::AiSetting::Flee,
            MWMechanics::AiSetting::Hello, MWMechanics::AiSetting::Alarm};
        for (std::size_t i = 0; i < ai.size(); ++i)
        {
            const auto& value = stats.getAiSetting(ai[i]);
            if (value.getBase() < 0 || value.getBase() > 255)
                throw std::invalid_argument("legacy Player AI base cannot use native byte storage");
            result.mValues[33 + i] = {static_cast<float>(value.getBase()),
                {0.f, static_cast<float>(value.getModifier()), 0.f}};
        }
        // Older saves did not record passive ownership. Never manufacture an
        // empty ledger, native application quantities or caster history.
        result.mPassiveAbilities.reset();
        result.validate();
        return result;
    }

    ESM4::RuntimeActorValues resolveOblivionInitialPlayerValues(const ESMStore& store)
    {
        const auto key = ESM::FormKey::content("Oblivion.esm", 7);
        const auto* npc = store.search<ESM4::Npc>(key);
        if (!npc || !npc->mIsTES4 || npc->mFormKey != key)
            throw std::invalid_argument("native Player construction requires the winning TES4 Player form");
        if (npc->mBaseConfig.tes4.flags & (ESM4::Npc::TES4_AutoCalcStats | ESM4::Npc::TES4_PCLevelOffset))
            throw std::invalid_argument("native Player construction does not support autocalculated Player forms");
        ESM4::RuntimeActorValues result;
        result.mActor = ESM::FormKey::dynamic("player", 1);
        result.mBase = ESM::FormKey::dynamic("player-base", 1);
        result.mOwner = ESM4::ActorValueOwner::Player;
        result.mProcess = ESM4::ActorValueProcess::Active;
        result.mBounty.emplace();
        result.mReputation.emplace();
        result.mProcessKnockedState = 0;
        result.mProcessAction = -1;
        const auto a = attributes(npc->mData.attribs);
        for (std::size_t i = 0; i < a.size(); ++i)
            result.mValues[i].mBase = a[i];
        // Keep signed form inputs separately from the first float store.
        // Character generation and abilities are later native operations;
        // shared facade resources already contain derived contributions.
        const std::uint32_t health = npc->mData.health;
        result.mPlayerFormValues = {{std::bit_cast<std::int32_t>(health),
            npc->mBaseConfig.tes4.baseSpell, npc->mBaseConfig.tes4.fatigue, 0}};
        for (std::size_t i = 0; i < result.mPlayerFormValues->size(); ++i)
            result.mValues[8 + i].mBase = static_cast<float>((*result.mPlayerFormValues)[i]);
        const auto& s = npc->mData.skills;
        const std::array<std::uint8_t, 21> skills{s.armorer, s.athletics, s.blade, s.block, s.blunt,
            s.handToHand, s.heavyArmor, s.alchemy, s.alteration, s.conjuration, s.destruction,
            s.illusion, s.mysticism, s.restoration, s.acrobatics, s.lightArmor, s.marksman,
            s.mercantile, s.security, s.sneak, s.speechcraft};
        for (std::size_t i = 0; i < skills.size(); ++i)
            result.mValues[12 + i].mBase = skills[i];
        const auto& ai = npc->mAIData;
        const std::array<std::uint8_t, 4> settings{ai.aggression, ai.confidence, ai.energyLevel, ai.responsibility};
        for (std::size_t i = 0; i < settings.size(); ++i)
            result.mValues[33 + i].mBase = settings[i];
        const auto modifiers = ESM4::initialActorValueModifierStorage(result.mOwner, result.mProcess);
        for (std::size_t av = 0; av < result.mValues.size(); ++av)
            result.mValues[av].mModifiers = modifiers[av];
        result.validate();
        return result;
    }

    std::vector<MWMechanics::OblivionPassiveEffectIdentity> resolveOblivionPlayerPassiveRemovalOrder(
        const ESMStore& store, std::span<const ESM4::RuntimePassiveAbility> abilities)
    {
        struct Entry
        {
            MWMechanics::OblivionPassiveEffectIdentity mIdentity;
            std::string mAppliedKey;
        };
        std::vector<Entry> entries;
        std::set<ESM::FormKey> seen;
        const auto definitions = winningRecords<ESM4::EffectSetting>(store);
        for (const auto& ability : abilities)
        {
            ability.validate();
            if (!seen.insert(ability.mSpell).second)
                throw std::invalid_argument("duplicate native passive removal spell identity");
            if (ability.mSpellType != 4)
                continue; // Character changes retain diseases and their applied modifiers.
            for (const auto& effect : ability.mEffects)
            {
                const ESM4::EffectSetting* definition = nullptr;
                for (const auto* candidate : definitions)
                    if (candidate->mEffectCode == effect.mCode)
                    {
                        if (definition)
                            throw std::invalid_argument("ambiguous winning native passive comparison code");
                        definition = candidate;
                    }
                if (!definition || !definition->mPassiveValueModifierDefinition || !definition->mData
                    || definition->mFullName.empty() || !ESM4::compiledPassiveValueModifierDefinition(effect.mCode))
                    throw std::invalid_argument("missing admitted native passive comparison metadata");
                const auto flags = definition->mPassiveValueModifierDefinition->mFlags;
                if (!effect.mInitialMagnitude && !(flags & 0x100))
                    throw std::invalid_argument("unknown native passive insertion magnitude");
                const auto incoming = ESM4::passiveEffectComparisonKey(flags, definition->mData->mSchool,
                    definition->mFullName, effect.mInitialMagnitude.value_or(0), 0);
                auto applied = ESM4::passiveEffectComparisonKey(flags, definition->mData->mSchool,
                    definition->mFullName, effect.mStoredMagnitude, 0);
                const auto at = std::find_if(entries.begin(), entries.end(),
                    [&](const Entry& entry) { return incoming <= entry.mAppliedKey; });
                entries.insert(at, {{ability.mSpell, effect.mEffectIndex}, std::move(applied)});
            }
        }
        std::vector<MWMechanics::OblivionPassiveEffectIdentity> result;
        result.reserve(entries.size());
        for (const auto& entry : entries)
            result.push_back(entry.mIdentity);
        return result;
    }

    enum class PassiveAbilitySource { ActorValues, NpcCarry, Creature };

    static bool isInnateWaterWalking(const ESM4::SpellEffect& effect)
    {
        return effect.mId == ESM::fourCC("WAWA") && effect.mRange == 0 && effect.mArea == 0
            && effect.mDuration == 0 && effect.mMagnitude == 0 && !effect.mScriptEffect;
    }

    static std::vector<ESM4::PassiveAbilityInput> resolveOblivionPassiveAbilityInputs(
        const ESMStore& store, std::span<const ESM::FormKey> spells, PassiveAbilitySource source)
    {
        std::vector<ESM4::PassiveAbilityInput> result;
        std::set<ESM::FormKey> seen;
        const auto definitions = winningRecords<ESM4::EffectSetting>(store);
        for (const auto& key : spells)
        {
            if (key.isNull())
                throw std::invalid_argument("null native passive spell identity");
            if (!seen.insert(key).second)
                continue; // Same spell granted by multiple selection sources.
            const auto* spell = store.get<ESM4::Spell>().searchStatic(key);
            if (!spell || !spell->mData || (spell->mData->mType != 4 && spell->mData->mType != 1)
                || spell->mEffects.empty())
                throw std::invalid_argument("native passive input requires a winning nonempty Ability4 or Disease1");
            ESM4::PassiveAbilityInput ability{key, {}};
            ability.mSpellType = spell->mData->mType;
            const auto health = resolveOblivionHealthAbility(*spell);
            for (std::size_t index = 0; index < spell->mEffects.size(); ++index)
            {
                const auto& effect = spell->mEffects[index];
                if (source == PassiveAbilitySource::Creature && isInnateWaterWalking(effect))
                    continue; // The physics movement query owns this innate effect.
                if (health && health->mHasParalysisResistance && effect.mId == ESM::fourCC("REHE"))
                    continue; // The resident Health update owns this lane.
                if (effect.mRange != 0 || effect.mArea != 0 || effect.mScriptEffect
                    || (source != PassiveAbilitySource::NpcCarry && effect.mId == ESM::fourCC("FTHR"))
                    || !ESM4::compiledPassiveValueModifierDefinition(effect.mId))
                    throw std::invalid_argument("unsupported native passive effect class, range or area");
                const ESM4::EffectSetting* definition = nullptr;
                for (const auto* candidate : definitions)
                    if (candidate->mEffectCode == effect.mId)
                    {
                        if (definition)
                            throw std::invalid_argument("ambiguous winning native passive effect code");
                        definition = candidate;
                    }
                if (!definition || !definition->mPassiveValueModifierDefinition)
                    throw std::invalid_argument("missing prepared native passive effect definition");
                const auto loaded = *definition->mPassiveValueModifierDefinition;
                const auto inputs = ESM4::resolveValueModifierEffectInputs(effect, loaded);
                const bool playerHealthAbility = source == PassiveAbilitySource::ActorValues && ability.mSpellType == 4
                    && (effect.mId == ESM::fourCC("DRHE") || effect.mId == ESM::fourCC("FOHE"));
                if (inputs.mActorValue >= 72 || (inputs.mActorValue == 8 && !playerHealthAbility)
                    || inputs.mDuration != 0 || !(loaded.mFlags & 2))
                    throw std::invalid_argument("unsupported native passive actor value or lifecycle");
                ability.mEffects.push_back({static_cast<std::uint32_t>(index), effect.mId, loaded.mFlags, inputs});
            }
            if (!ability.mEffects.empty())
                result.push_back(std::move(ability));
        }
        return result;
    }

    std::vector<ESM4::PassiveAbilityInput> resolveOblivionPassiveAbilityInputs(
        const ESMStore& store, std::span<const ESM::FormKey> spells)
    {
        return resolveOblivionPassiveAbilityInputs(store, spells, PassiveAbilitySource::ActorValues);
    }

    std::optional<std::vector<ESM4::PassiveAbilityInput>> resolveOblivionNpcCarryAbilityInputs(
        const ESMStore& store, const ESM::FormKey& base)
    {
        const auto* npc = store.search<ESM4::Npc>(base);
        if (!npc)
            return std::nullopt;
        const auto& spells = store.get<ESM4::Spell>();
        std::vector<ESM::FormKey> abilities;
        for (const auto id : npc->mSpell)
        {
            const auto* spell = spells.search(id);
            if (!spell || !spell->mData || spell->mData->mType != 4 || (spell->mFlags & ESM4::Rec_Deleted)
                || spell->mEffects.empty())
                continue;
            if (!std::all_of(spell->mEffects.begin(), spell->mEffects.end(), [](const ESM4::SpellEffect& effect) {
                    return effect.mId == ESM::fourCC("FTHR")
                        || effect.mId == ESM::fourCC("CHML")
                        || (effect.mId == ESM::fourCC("FOAT") && effect.mActorValue == 0);
                }))
                continue;
            const auto key = spells.findFormKey(ESM::RefId(id));
            if (!key)
                return std::nullopt;
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
                return std::nullopt;
            abilities.push_back(*key);
        }
        if (abilities.empty())
            return std::vector<ESM4::PassiveAbilityInput>{};
        try
        {
            return resolveOblivionPassiveAbilityInputs(store, abilities, PassiveAbilitySource::NpcCarry);
        }
        catch (const std::invalid_argument&)
        {
            return std::nullopt;
        }
    }

    namespace
    {
        std::optional<ObScript::Script> visualAbilityScript(
            const ESMStore& store, const ESM4::Spell& spell, unsigned allowedFlags = 0)
        {
            if (spell.mEffects.size() != 1)
                return std::nullopt;
            const auto& effect = spell.mEffects.front();
            if (effect.mId != ESM::fourCC("SEFF") || effect.mMagnitude || effect.mArea || effect.mDuration
                || effect.mRange || !effect.mScriptEffect || (effect.mScriptEffect->mFlags.value_or(0) & ~allowedFlags))
                return std::nullopt;
            const auto* definition = store.search<ESM4::Script>(effect.mScriptEffect->mScript);
            if (!definition)
                return std::nullopt;

            ObScript::Script script;
            try
            {
                script = ObScript::Parser{}.parse(definition->mScript.scriptSource);
            }
            catch (const ObScript::FrontendError&)
            {
                return std::nullopt;
            }
            if (!script.mVariables.empty() || !script.mStray.empty())
                return std::nullopt;
            return script;
        }

        bool isVisualOnlyCreatureAbility(const ESMStore& store, const ESM4::Spell& spell)
        {
            const auto script = visualAbilityScript(store, spell);
            if (!script || script->mBlocks.size() != 2)
                return false;

            std::optional<ESM::FormKey> start, finish;
            std::optional<double> startAlpha, finishAlpha;
            for (const auto& block : script->mBlocks)
            {
                const auto event = Misc::StringUtils::lowerCase(block.mEvent);
                const bool starting = event == "scripteffectstart";
                if ((!starting && event != "scripteffectfinish") || !block.mArguments.empty())
                    return false;
                auto& shader = starting ? start : finish;
                auto& alpha = starting ? startAlpha : finishAlpha;
                for (const auto& statement : block.mBody)
                {
                    if (statement.mKind != ObScript::StatementKind::Expression || !statement.mValue
                        || statement.mValue->mKind != ObScript::ExpressionKind::Call
                        || statement.mValue->mChildren.size() != 2)
                        return false;
                    const auto& callee = statement.mValue->mChildren[0];
                    const auto& argument = statement.mValue->mChildren[1];
                    if (callee.mKind != ObScript::ExpressionKind::Name)
                        return false;
                    const auto command = Misc::StringUtils::lowerCase(callee.mValue);
                    if (!alpha && (command == "saa" || command == "setactoralpha")
                        && (argument.mKind == ObScript::ExpressionKind::Float
                            || argument.mKind == ObScript::ExpressionKind::Integer))
                    {
                        alpha = argument.mKind == ObScript::ExpressionKind::Float
                            ? argument.mFloat : static_cast<double>(argument.mInteger);
                        if (!(*alpha >= 0 && *alpha <= 1))
                            return false;
                        continue;
                    }
                    const bool shaderCommand = starting ? command == "pms" || command == "playmagicshadervisuals"
                                                        : command == "sms" || command == "stopmagicshadervisuals";
                    if (shader || !shaderCommand || (argument.mKind != ObScript::ExpressionKind::Name
                            && argument.mKind != ObScript::ExpressionKind::String))
                        return false;
                    shader = store.findEsm4FormKey(argument.mValue);
                    if (!shader || !store.search<ESM4::EffectShader>(*shader))
                        return false;
                }
            }
            return start && start == finish
                && ((!startAlpha && !finishAlpha) || (startAlpha && finishAlpha == 1));
        }
    }

    std::optional<OblivionVisualAbility> resolveOblivionLoopingVisualAbility(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != 4)
            return std::nullopt;
        const auto script = visualAbilityScript(store, spell, 1);
        if (!script || script->mBlocks.size() != 2)
            return std::nullopt;
        const ObScript::Statement* visual = nullptr;
        bool emptyActivate = false;
        for (const auto& block : script->mBlocks)
        {
            if (!block.mArguments.empty())
                return std::nullopt;
            if (Misc::StringUtils::ciEqual(block.mEvent, "onactivate") && block.mBody.empty())
                emptyActivate = true;
            else if (Misc::StringUtils::ciEqual(block.mEvent, "gamemode") && block.mBody.size() == 1)
                visual = &block.mBody.front();
        }
        if (!emptyActivate || !visual || visual->mKind != ObScript::StatementKind::Expression || !visual->mValue
            || visual->mValue->mKind != ObScript::ExpressionKind::Call || visual->mValue->mChildren.size() != 2)
            return std::nullopt;
        const auto& command = visual->mValue->mChildren[0];
        const auto& argument = visual->mValue->mChildren[1];
        if (command.mKind != ObScript::ExpressionKind::Name
            || (!Misc::StringUtils::ciEqual(command.mValue, "pms")
                && !Misc::StringUtils::ciEqual(command.mValue, "playmagicshadervisuals"))
            || (argument.mKind != ObScript::ExpressionKind::Name && argument.mKind != ObScript::ExpressionKind::String))
            return std::nullopt;
        const auto key = store.findEsm4FormKey(argument.mValue);
        const auto* shader = key ? store.search<ESM4::EffectShader>(*key) : nullptr;
        if (!shader || (shader->mFlags & ESM4::Rec_Deleted) || !shader->mData
            || (shader->mData->mFlags & ESM4::EffectShaderData::NoMembrane))
            return std::nullopt;
        return OblivionVisualAbility{shader, 1.f};
    }

    std::optional<OblivionVisualAbility> resolveOblivionReferenceVisualAbility(
        const ESMStore& store, const ESM4::RuntimeReferenceState& reference)
    {
        const auto entry = reference.mCustomState.find(OblivionActorVisualAbilityKey);
        if (entry == reference.mCustomState.end())
            return std::nullopt;
        const auto* text = std::get_if<std::string>(&entry->second);
        if (!text)
            throw std::invalid_argument("Invalid saved TES4 actor visual ability identity");
        const auto key = ESM::FormKey::deserialize(*text);
        const auto* spell = key.isContent() && key.serialize() == *text ? store.search<ESM4::Spell>(key) : nullptr;
        const auto visual = spell ? resolveOblivionLoopingVisualAbility(store, *spell) : std::nullopt;
        if (!visual || !store.search<ESM4::Npc>(reference.mBase))
            throw std::invalid_argument("Invalid saved TES4 actor visual ability");
        return visual;
    }

    std::optional<OblivionVisualAbility> resolveOblivionVisualAbility(const ESMStore& store, const ESM4::Npc& npc)
    {
        for (const auto id : npc.mSpell)
        {
            const auto* spell = store.get<ESM4::Spell>().search(id);
            if (!spell || (spell->mFlags & ESM4::Rec_Deleted) || !spell->mData || spell->mData->mType != 4)
                continue;
            const auto script = visualAbilityScript(store, *spell);
            if (!script)
                continue;
            // Project innate self abilities whose entire script sets actor alpha and
            // starts a persistent visual. Other scripted effects require their VM lifecycle.
            const ESM4::EffectShader* shader = nullptr;
            std::optional<float> alpha;
            std::optional<float> repeatedAlpha;
            bool valid = true;
            for (const auto& block : script->mBlocks)
            {
                const auto event = Misc::StringUtils::lowerCase(block.mEvent);
                const bool starting = event == "scripteffectstart";
                if (!block.mArguments.empty())
                    valid = false;
                if (!starting && event != "scripteffectupdate")
                {
                    valid = valid && block.mBody.empty() && event == "scripteffectfinish";
                    continue;
                }
                auto& blockAlpha = starting ? alpha : repeatedAlpha;
                for (const auto& statement : block.mBody)
                {
                    if (statement.mKind != ObScript::StatementKind::Expression || !statement.mValue
                        || statement.mValue->mKind != ObScript::ExpressionKind::Call || statement.mValue->mChildren.size() != 2)
                    {
                        valid = false;
                        break;
                    }
                    const auto& callee = statement.mValue->mChildren[0];
                    const auto& arg = statement.mValue->mChildren[1];
                    const auto command = Misc::StringUtils::lowerCase(callee.mValue);
                    if (callee.mKind != ObScript::ExpressionKind::Name)
                        valid = false;
                    else if (!blockAlpha && (command == "saa" || command == "setactoralpha")
                        && (arg.mKind == ObScript::ExpressionKind::Float || arg.mKind == ObScript::ExpressionKind::Integer))
                        blockAlpha
                            = static_cast<float>(arg.mKind == ObScript::ExpressionKind::Float ? arg.mFloat : arg.mInteger);
                    else if (starting && !shader && (command == "pms" || command == "playmagicshadervisuals")
                        && (arg.mKind == ObScript::ExpressionKind::Name || arg.mKind == ObScript::ExpressionKind::String))
                    {
                        const auto key = store.findEsm4FormKey(arg.mValue);
                        shader = key ? store.search<ESM4::EffectShader>(*key) : nullptr;
                        valid = valid && shader && !(shader->mFlags & ESM4::Rec_Deleted);
                    }
                    else
                        valid = false;
                }
            }
            if (valid && shader && alpha && (!repeatedAlpha || repeatedAlpha == alpha) && *alpha >= 0.f && *alpha <= 1.f)
                return OblivionVisualAbility{shader, *alpha};
        }
        return std::nullopt;
    }

    std::optional<std::vector<ESM4::PassiveAbilityInput>> resolveOblivionCreaturePassiveAbilityInputs(
        const ESMStore& store, const ESM::FormKey& base)
    {
        const auto* creature = store.search<ESM4::Creature>(base);
        if (!creature) return std::nullopt;
        const auto& spells = store.get<ESM4::Spell>();
        std::vector<ESM::FormKey> abilities;
        for (const auto id : creature->mSpell)
        {
            if (id == ESM::FormId{}) continue;
            const auto* spell = spells.search(id);
            if (!spell)
            {
                if (!store.get<ESM4::LevelledSpell>().search(id)) return std::nullopt;
                continue;
            }
            if (!spell->mData || (spell->mFlags & ESM4::Rec_Deleted)) return std::nullopt;
            if (spell->mData->mType != 4) continue;
            const auto key = spells.findFormKey(ESM::RefId(id));
            if (!key || (spell->mFlags & ESM4::Rec_Deleted)) return std::nullopt;
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
                return std::nullopt;
            // Shader and alpha changes do not own any combat actor values.
            if (isVisualOnlyCreatureAbility(store, *spell))
                continue;
            if (resolveOblivionWaterHealingScript(store, *spell))
                continue; // The resident scripted-effect update owns Water Healing.
            if (const auto health = resolveOblivionHealthAbility(*spell);
                health && health->mFortify == 0.f && !health->mHasParalysisResistance)
                continue; // Continuous restoration is owned by the resident Health update.
            abilities.push_back(*key);
        }
        try
        {
            auto inputs = resolveOblivionPassiveAbilityInputs(store, abilities, PassiveAbilitySource::Creature);
            for (const auto& ability : inputs)
                for (const auto& effect : ability.mEffects)
                    // VMOD's negative Endurance path can also kill/unconscious
                    // its owner. Do not admit that unimplemented lifecycle.
                    if (effect.mValues.mActorValue == 5 && (effect.mFlags & 4)) return std::nullopt;
            return inputs;
        }
        catch (const std::invalid_argument&) { return std::nullopt; }
    }

    bool oblivionCreatureHasWaterWalking(const ESMStore& store, const ESM4::Creature& creature)
    {
        const auto& spells = store.get<ESM4::Spell>();
        return std::any_of(creature.mSpell.begin(), creature.mSpell.end(), [&](ESM::FormId id) {
            const auto* spell = spells.search(id);
            return spell && spell->mData && spell->mData->mType == 4 && !(spell->mFlags & ESM4::Rec_Deleted)
                && std::any_of(spell->mEffects.begin(), spell->mEffects.end(), isInnateWaterWalking);
        });
    }

    std::optional<std::vector<OblivionCreatureContactSpellSource>> resolveOblivionCreatureContactSpellSources(
        const ESMStore& store, const ESM::FormKey& base)
    {
        const auto* creature = store.search<ESM4::Creature>(base);
        if (!creature) return std::nullopt;
        if (!resolveOblivionCreaturePassiveAbilityInputs(store, base)) return std::nullopt;
        std::vector<OblivionCreatureContactSpellSource> result;
        const auto& spells = store.get<ESM4::Spell>();
        const auto& lists = store.get<ESM4::LevelledSpell>();
        const auto validList = [&](const ESM4::LevelledSpell& list) {
            if ((list.mFlags & ESM4::Rec_Deleted) || list.mFormKey.isNull() || !list.mChanceNone
                || *list.mChanceNone > 100 || !list.mListFlags || (*list.mListFlags & ~7u))
                return false;
            const auto* winner = store.getFormKeyIndex().winner(list.mFormKey);
            return !winner || (!winner->mDeleted && winner->mRecordType == ESM4::REC_LVSP);
        };
        std::set<ESM::FormKey> activeLists;
        std::set<ESM::FormKey> nonContactLists;
        // Castable spells belong to casting. Original 5E905B and 634313
        // skip Ability4 when transferring leveled selections. Follow nested
        // lists before deciding whether any selected spell can affect melee.
        const auto hasNoContactEffects = [&](const auto& inspect, const ESM4::LevelledSpell& list) -> bool {
            if (nonContactLists.contains(list.mFormKey))
                return true;
            if (!validList(list) || list.mEntries.empty() || !activeLists.insert(list.mFormKey).second)
                return false;
            const bool noContactEffects = std::ranges::all_of(list.mEntries, [&](const auto& entry) {
                if (entry.mSpellKey.isNull() || entry.mCount == 0)
                    return false;
                const auto* winner = store.getFormKeyIndex().winner(entry.mSpellKey);
                if (winner && winner->mDeleted)
                    return false;
                if (const auto* child = spells.searchStatic(entry.mSpellKey))
                {
                    if ((child->mFlags & ESM4::Rec_Deleted) || !child->mData
                        || (winner && winner->mRecordType != ESM4::REC_SPEL))
                        return false;
                    const auto type = child->mData->mType;
                    return type == 0 || type == 2 || type == 3 || type == 4;
                }
                const auto* child = lists.searchStatic(entry.mSpellKey);
                return child && inspect(inspect, *child);
            });
            activeLists.erase(list.mFormKey);
            if (noContactEffects)
                nonContactLists.insert(list.mFormKey);
            return noContactEffects;
        };
        std::set<ESM::FormKey> seen;
        for (const auto id : creature->mSpell)
        {
            if (id == ESM::FormId{}) continue;
            if (const auto* spell = spells.search(id))
            {
                if (!spell->mData || (spell->mFlags & ESM4::Rec_Deleted)) return std::nullopt;
                const auto type = spell->mData->mType;
                if (type != 0 && type != 2 && type != 3 && type != 4) return std::nullopt;
                if (const auto key = spells.findFormKey(ESM::RefId(id)))
                    if (const auto* winner = store.getFormKeyIndex().winner(*key);
                        winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
                        return std::nullopt;
                continue;
            }
            const auto* list = lists.search(id);
            if (!list || !validList(*list))
                return std::nullopt;
            if (hasNoContactEffects(hasNoContactEffects, *list)) continue;
            if ((*list->mListFlags & ~3u) || list->mEntries.empty())
                return std::nullopt;
            std::vector<ESM::FormKey> requested;
            for (const auto& entry : list->mEntries)
            {
                const auto& key = entry.mSpellKey;
                if (entry.mCount != 1 || key.isNull() || entry.mLevel != list->mEntries.front().mLevel)
                    return std::nullopt;
                const auto* disease = spells.searchStatic(key);
                if (!disease || (disease->mFlags & ESM4::Rec_Deleted) || !disease->mData
                    || disease->mData->mType != 1 || disease->mEffects.empty()
                    || !std::all_of(disease->mEffects.begin(), disease->mEffects.end(), [](const auto& effect) {
                        return effect.mId == ESM::fourCC("DRAT") && effect.mActorValue < 8;
                    }))
                    return std::nullopt;
                if (const auto* winner = store.getFormKeyIndex().winner(key);
                    winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
                    return std::nullopt;
                requested.push_back(key);
            }
            try
            {
                (void)resolveOblivionPassiveAbilityInputs(store, requested);
            }
            catch (const std::invalid_argument&) { return std::nullopt; }
            const ESM4::EffectSetting* definition = nullptr;
            for (const auto* candidate : winningRecords<ESM4::EffectSetting>(store))
                if (candidate->mEffectCode == ESM::fourCC("DRAT"))
                    definition = candidate; // Passive resolver already rejects ambiguous codes.
            if (!definition || !definition->mData || definition->mData->mSchool >= 6)
                return std::nullopt;
            if (seen.insert(list->mFormKey).second)
                result.push_back({list, definition->mData->mSchool});
        }
        return result;
    }

    OblivionActorBaseStats resolveOblivionActorBaseStats(const ESMStore& store,
        const ESM::FormKey& actorBase, std::optional<std::uint16_t> playerLevel,
        const ESM4::RuntimeActorLevel* levelOverride, const ESM::FormKey* classOverride)
    {
        try
        {
            if (actorBase.isNull())
                throw std::invalid_argument("null actor base");
            // A placed copy of the player uses the authored NPC base. Player
            // instance ownership is checked by resolveOblivionInitialNonPlayerValues.
            if (const auto* npc = store.search<ESM4::Npc>(actorBase))
                return npcStats(store, *npc, playerLevel, levelOverride, classOverride);
            const auto* creature = store.search<ESM4::Creature>(actorBase);
            if (!creature || !creature->mAttackReach)
                throw std::invalid_argument("missing or unsupported native actor base");
            OblivionActorBaseStats result{};
            const auto config = oblivionActorLevelConfig(creature->mBaseConfig.tes4, levelOverride);
            result.mLevel = level(config, playerLevel);
            result.mAttributes = attributes(creature->mData.attribs);
            const bool scaled = config.flags & ESM4::Creature::TES4_PCLevelOffset;
            const auto settings = scaled ? ESM4::buildCreatureBaseStatsSettings(winningRecords<ESM4::GameSetting>(store))
                                         : ESM4::buildCreatureBaseStatsSettings({});
            const auto values = ESM4::calculateCreatureBaseStats({scaled, result.mLevel,
                creature->mData.combat, creature->mData.magic, creature->mData.stealth,
                creature->mData.health, creature->mBaseConfig.tes4.baseSpell,
                creature->mBaseConfig.tes4.fatigue, creature->mData.damage}, settings);
            for (std::size_t i = 0; i < result.mSkills.size(); ++i)
                result.mSkills[i] = i < 7 ? values.mCombat : i < 14 ? values.mMagic : values.mStealth;
            result.mHealth = values.mHealth;
            result.mMagicka = values.mMagicka;
            result.mFatigue = values.mFatigue;
            result.mNaturalDamage = values.mDamage;
            return result;
        }
        catch (const std::exception& error)
        {
            throw std::runtime_error("Native actor stats for " + actorBase.serialize() + ": " + error.what());
        }
    }
}

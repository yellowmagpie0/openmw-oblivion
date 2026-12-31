#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/esm4/randomdraw.hpp>
#include <games/oblivion/rules/processcodes.hpp>
#include <games/oblivion/rules/vampirism.hpp>
#include "classprojection.hpp"
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "oblivionroles.hpp"
#include "oblivionactorstats.hpp"
#include "oblivionhealthability.hpp"
#include "oblivionvisualability.hpp"
#include "oblivionactorupdatesettings.hpp"

#include <games/oblivion/mechanics/oblivioncombat.hpp>

#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>

#include <components/esm/records.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadbsgn.hpp>
#include <components/esm4/loadefsh.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>
#include <components/esm4/loadlvsp.hpp>
#include <components/misc/strings/algorithm.hpp>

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
    static bool isInnateHealthRestore(const ESM4::SpellEffect& effect)
    {
        return effect.mId == ESM::fourCC("REHE") && effect.mActorValue == ESM4::AV::Health
            && effect.mRange == ESM4::SpellEffect::Self && !effect.mArea && effect.mDuration <= 1 && !effect.mScriptEffect;
    }

    float oblivionInnateHealthRestoreRate(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability)
            return 0.f;
        float rate = 0.f;
        for (const auto& effect : spell.mEffects)
            if (isInnateHealthRestore(effect))
                rate += effect.mMagnitude;
        return rate;
    }

    std::optional<OblivionHealthAbility> resolveOblivionHealthAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability || spell.mEffects.empty())
            return std::nullopt;

        OblivionHealthAbility ability;
        bool hasHealthEffect = false;
        for (const auto& effect : spell.mEffects)
        {
            if (effect.mId == ESM::fourCC("RSPA") && effect.mActorValue == ESM4::AV::ResistParalysis && !effect.mRange
                && !effect.mArea && !effect.mDuration && !effect.mScriptEffect)
            {
                ability.mHasParalysisResistance = true;
                continue;
            }
            if (effect.mActorValue != ESM4::AV::Health || effect.mRange || effect.mArea || effect.mScriptEffect)
                return std::nullopt;
            if (isInnateHealthRestore(effect))
                ability.mRestorePerSecond += effect.mMagnitude;
            else if (effect.mId == ESM::fourCC("FOHE") && !effect.mDuration)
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
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability || spell.mEffects.size() != 1)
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
        if (script && !(script->mFlags & ESM4::Rec_Deleted)
            && std::ranges::any_of(script->mScript.globalReferences, [&](const auto& key) {
                const auto* ability = store.search<ESM4::Spell>(key);
                return ability && resolveOblivionHealthAbility(*ability).has_value();
            }))
            return spell.mEffects.front().mScriptEffect->mScript;
        return std::nullopt;
    }

    std::optional<OblivionMagicWeaknessAbility> resolveOblivionMagicWeaknessAbility(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability || spell.mEffects.size() != 2)
            return std::nullopt;

        OblivionMagicWeaknessAbility ability;
        for (const auto& effect : spell.mEffects)
        {
            if (effect.mRange || effect.mArea || !effect.mMagnitude || effect.mScriptEffect)
                return std::nullopt;
            if (effect.mId == ESM::fourCC("DGHE") && effect.mActorValue == ESM4::AV::Health)
                ability.mDamagePerSecond = effect.mMagnitude;
            else if (effect.mId == ESM::fourCC("WKMA") && effect.mActorValue == ESM4::AV::ResistMagic
                && !effect.mDuration)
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
        const auto* combat = world ? MWMechanics::combatService(*world) : nullptr;
        const auto* saved = combat ? combat->findActorBase(base) : nullptr;
        return saved && saved->mFullName ? std::string_view(*saved->mFullName) : authoredName;
    }

    const std::array<ESM::RefId, ESM4::AV::SkillCount>& oblivionSkillIds()
    {
        // ESM::Skill IDs are dynamically initialized in loadskil.cpp.
        // Keep this table function-local so it cannot copy those IDs
        // during static initialization before their backing strings
        // exist.
        static const std::array<ESM::RefId, ESM4::AV::SkillCount> ids = { ESM::Skill::Armorer, ESM::Skill::Athletics,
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
        const auto* combat = world ? MWMechanics::combatService(*world) : nullptr;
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

    ESM4::DispositionSettings resolveOblivionDispositionSettings(const ESMStore& store)
    {
        return ScopedOblivionActorSettings::resolve(store, &ScopedOblivionActorSettings::mDisposition,
            ESM4::buildDispositionSettings);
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
            result.mProcessKnockedState = ESM4::Knocked::Upright;
            result.mProcessAction = ESM4::ProcessAction::Idle;
        }
        for (std::size_t i = 0; i < stats.mAttributes.size(); ++i)
            result.mValues[i].mBase = stats.mAttributes[i];
        result.mNonPlayerFormHealth = std::bit_cast<std::int32_t>(stats.mHealth);
        result.mValues[ESM4::AV::Health].mBase = static_cast<float>(*result.mNonPlayerFormHealth);
        result.mValues[ESM4::AV::Magicka].mBase = stats.mMagicka;
        result.mValues[ESM4::AV::Fatigue].mBase = stats.mFatigue;
        for (std::size_t i = 0; i < stats.mSkills.size(); ++i)
            result.mValues[ESM4::AV::skillId(i)].mBase = stats.mSkills[i];
        const std::array<std::uint8_t, 4> settings{ai.aggression, ai.confidence, ai.energyLevel, ai.responsibility};
        for (std::size_t i = 0; i < settings.size(); ++i)
            result.mValues[ESM4::AV::Aggression + i].mBase = settings[i];
        const auto modifiers = ESM4::initialActorValueModifierStorage(result.mOwner, process);
        for (std::size_t av = 0; av < result.mValues.size(); ++av)
            result.mValues[av].mModifiers = modifiers[av];
        result.validate();
        return result;
    }

    ESM4::Class::Data projectOblivionClassData(const ESM::Class& custom)
    {
        ESM4::Class::Data data;
        for (std::size_t i = 0; i < data.mFavoredAttributes.size(); ++i)
        {
            const auto index = ESM::Attribute::refIdToIndex(custom.mData.mAttribute[i]);
            if (index < 0 || index >= ESM4::AV::AttributeCount)
                throw std::invalid_argument("invalid native Player custom favored attribute");
            data.mFavoredAttributes[i] = index;
        }
        data.mSpecialization = custom.mData.mSpecialization;
        const auto nativeSkill = [&](const ESM::RefId& id) -> std::uint32_t {
            const auto& ids = oblivionSkillIds();
            const auto found = std::find(ids.begin(), ids.end(), id);
            if (found == ids.end())
                throw std::invalid_argument("invalid native Player custom major skill");
            return ESM4::AV::skillId(std::distance(ids.begin(), found));
        };
        MWWorld::visitOblivionMajors(custom.mData.mSkills, [&](std::size_t i, const ESM::RefId& id) {
            data.mMajorSkills[i] = nativeSkill(id);
        });
        return data;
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
            translated.mData = projectOblivionClassData(*custom);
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
        const auto playerKey = MWWorld::OblivionRole::PlayerBase;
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
                if (!spell || !spell->mData || spell->mData->mType > ESM4::SpellData::Ability)
                    throw std::invalid_argument("missing or malformed winning native character source spell");
                if (!seen.insert(*key).second)
                    continue;
                result.mDeclaredSpells.push_back(*key);
                if (spell->mData->mType == ESM4::SpellData::Ability)
                    passives.push_back(*key);
                else if (spell->mData->mType == ESM4::SpellData::Disease)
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

    ESM4::RuntimeActorValues resolveOblivionInitialPlayerValues(const ESMStore& store)
    {
        const auto key = MWWorld::OblivionRole::PlayerBase;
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
        result.mProcessKnockedState = ESM4::Knocked::Upright;
        result.mProcessAction = ESM4::ProcessAction::Idle;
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
            result.mValues[ESM4::AV::Health + i].mBase = static_cast<float>((*result.mPlayerFormValues)[i]);
        const auto& s = npc->mData.skills;
        const std::array<std::uint8_t, ESM4::AV::SkillCount> skills{s.armorer, s.athletics, s.blade, s.block, s.blunt,
            s.handToHand, s.heavyArmor, s.alchemy, s.alteration, s.conjuration, s.destruction,
            s.illusion, s.mysticism, s.restoration, s.acrobatics, s.lightArmor, s.marksman,
            s.mercantile, s.security, s.sneak, s.speechcraft};
        for (std::size_t i = 0; i < skills.size(); ++i)
            result.mValues[ESM4::AV::skillId(i)].mBase = skills[i];
        const auto& ai = npc->mAIData;
        const std::array<std::uint8_t, 4> settings{ai.aggression, ai.confidence, ai.energyLevel, ai.responsibility};
        for (std::size_t i = 0; i < settings.size(); ++i)
            result.mValues[ESM4::AV::Aggression + i].mBase = settings[i];
        const auto modifiers = ESM4::initialActorValueModifierStorage(result.mOwner, result.mProcess);
        for (std::size_t av = 0; av < result.mValues.size(); ++av)
            result.mValues[av].mModifiers = modifiers[av];
        result.validate();
        return result;
    }

    static std::vector<MWMechanics::OblivionPassiveEffectIdentity> passiveRemovalOrder(
        const ESMStore& store, std::span<const ESM4::RuntimePassiveAbility> abilities, ESM4::SpellData::Type type)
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
            if (ability.mSpellType != type)
                continue;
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

    std::vector<MWMechanics::OblivionPassiveEffectIdentity> resolveOblivionPlayerPassiveRemovalOrder(
        const ESMStore& store, std::span<const ESM4::RuntimePassiveAbility> abilities)
    {
        return passiveRemovalOrder(store, abilities, ESM4::SpellData::Ability);
    }

    std::vector<MWMechanics::OblivionPassiveEffectIdentity> resolveOblivionPlayerDiseaseRemovalOrder(
        const ESMStore& store, const ESM4::RuntimeActorValues& values)
    {
        if (!values.mPassiveAbilities)
            return {};
        return passiveRemovalOrder(store, *values.mPassiveAbilities, ESM4::SpellData::Disease);
    }

    enum class PassiveAbilitySource { ActorValues, Npc, Creature };

    static bool isInnateWaterWalking(const ESM4::SpellEffect& effect)
    {
        return effect.mId == ESM::fourCC("WAWA") && effect.mRange == ESM4::SpellEffect::Self && effect.mArea == 0
            && effect.mDuration == 0 && effect.mMagnitude == 0 && !effect.mScriptEffect;
    }

    static std::vector<ESM4::PassiveAbilityInput> resolveOblivionPassiveAbilityInputs(
        const ESMStore& store, std::span<const ESM::FormKey> spells, PassiveAbilitySource source,
        bool hasScriptController = false)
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
            if (!spell || !spell->mData || (spell->mData->mType != ESM4::SpellData::Ability && spell->mData->mType != ESM4::SpellData::Disease)
                || spell->mEffects.empty())
                throw std::invalid_argument("native passive input requires a winning nonempty Ability4 or Disease1");
            ESM4::PassiveAbilityInput ability{key, {}};
            ability.mSpellType = spell->mData->mType;
            const auto health = resolveOblivionHealthAbility(*spell);
            for (std::size_t index = 0; index < spell->mEffects.size(); ++index)
            {
                const auto& effect = spell->mEffects[index];
                if (hasScriptController && effect.mId == ESM::fourCC("SEFF") && effect.mScriptEffect)
                    continue; // The script manager has admitted and owns this controller.
                if (source == PassiveAbilitySource::Creature && isInnateWaterWalking(effect))
                    continue; // The physics movement query owns this innate effect.
                if (source == PassiveAbilitySource::Creature && ability.mSpellType == ESM4::SpellData::Ability
                    && isInnateHealthRestore(effect))
                    continue; // The resident Health update runs restoration alongside the other passive effects.
                if (effect.mId == ESM::fourCC("SUDG") && Oblivion::isVampirismAbility(*spell))
                    continue; // Sunlight exposure varies with time and location.
                if (health && health->mHasParalysisResistance && effect.mId == ESM::fourCC("REHE"))
                    continue; // The resident Health update owns this lane.
                if (effect.mRange != ESM4::SpellEffect::Self || effect.mArea != 0 || effect.mScriptEffect
                    || (source != PassiveAbilitySource::Npc && effect.mId == ESM::fourCC("FTHR"))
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
                const bool playerHealthAbility = source == PassiveAbilitySource::ActorValues
                    && ability.mSpellType == ESM4::SpellData::Ability
                    && (effect.mId == ESM::fourCC("DRHE") || effect.mId == ESM::fourCC("FOHE"));
                if (inputs.mActorValue >= ESM4::AV::Count
                    || (inputs.mActorValue == ESM4::AV::Health && !playerHealthAbility) || inputs.mDuration != 0
                    || !(loaded.mFlags & 2))
                    throw std::invalid_argument("unsupported native passive actor value or lifecycle");
                ability.mEffects.push_back({static_cast<std::uint32_t>(index), effect.mId, loaded.mFlags, inputs});
            }
            if (!ability.mEffects.empty())
                result.push_back(std::move(ability));
        }
        return result;
    }

    std::vector<ESM4::PassiveAbilityInput> resolveOblivionPassiveAbilityInputs(
        const ESMStore& store, std::span<const ESM::FormKey> spells, bool hasScriptController)
    {
        return resolveOblivionPassiveAbilityInputs(store, spells, PassiveAbilitySource::ActorValues, hasScriptController);
    }

    std::optional<std::vector<ESM4::PassiveAbilityInput>> resolveOblivionNpcPassiveAbilityInputs(
        const ESMStore& store, const ESM::FormKey& base)
    {
        const auto* npc = store.search<ESM4::Npc>(base);
        if (!npc)
            return std::nullopt;
        const auto& spells = store.get<ESM4::Spell>();
        std::vector<ESM::FormKey> abilities;
        const auto collect = [&](const std::vector<ESM::FormId>& ids, bool racial) {
            for (const auto id : ids)
            {
                const auto* spell = spells.search(id);
                if (!spell || !spell->mData || spell->mData->mType != ESM4::SpellData::Ability
                    || (spell->mFlags & ESM4::Rec_Deleted) || spell->mEffects.empty())
                    continue;
                // Keep each ability intact. A race can also grant unrelated
                // spells, powers and abilities with unsupported effect types.
                if (!std::all_of(spell->mEffects.begin(), spell->mEffects.end(), [racial](const auto& effect) {
                        if (effect.mId == ESM::fourCC("WABR"))
                            return effect.mRange == ESM4::SpellEffect::Self && !effect.mArea && !effect.mScriptEffect
                                && !effect.mDuration && !effect.mMagnitude;
                        return !racial && (effect.mId == ESM::fourCC("FTHR") || effect.mId == ESM::fourCC("CHML")
                            || (effect.mId == ESM::fourCC("FOAT") && effect.mActorValue == ESM4::AV::Strength));
                    }))
                    continue;
                const auto key = spells.findFormKey(ESM::RefId(id));
                if (!key)
                    return false;
                if (const auto* winner = store.getFormKeyIndex().winner(*key);
                    winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
                    return false;
                abilities.push_back(*key);
            }
            return true;
        };
        if (!collect(npc->mSpell, false))
            return std::nullopt;
        if (const auto* race = store.get<ESM4::Race>().search(npc->mRace);
            race && !(race->mFlags & ESM4::Rec_Deleted) && !collect(race->mBonusSpells, true))
            return std::nullopt;
        if (abilities.empty())
            return std::vector<ESM4::PassiveAbilityInput>{};
        try
        {
            return resolveOblivionPassiveAbilityInputs(store, abilities, PassiveAbilitySource::Npc);
        }
        catch (const std::invalid_argument&)
        {
            return std::nullopt;
        }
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
            if (spell->mData->mType != ESM4::SpellData::Ability) continue;
            const auto key = spells.findFormKey(ESM::RefId(id));
            if (!key || (spell->mFlags & ESM4::Rec_Deleted)) return std::nullopt;
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
                return std::nullopt;
            // Shader and alpha changes do not own any combat actor values.
            if (const auto* rules = store.visualAbilityRules(); rules && rules->mVisualOnly(store, *spell))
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
                    if (effect.mValues.mActorValue == ESM4::AV::Endurance && (effect.mFlags & 4)) return std::nullopt;
            return inputs;
        }
        catch (const std::invalid_argument&) { return std::nullopt; }
    }

    bool oblivionCreatureHasWaterWalking(const ESMStore& store, const ESM4::Creature& creature)
    {
        const auto& spells = store.get<ESM4::Spell>();
        return std::any_of(creature.mSpell.begin(), creature.mSpell.end(), [&](ESM::FormId id) {
            const auto* spell = spells.search(id);
            return spell && spell->mData && spell->mData->mType == ESM4::SpellData::Ability && !(spell->mFlags & ESM4::Rec_Deleted)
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
                || *list.mChanceNone > ESM4::FullPercent || !list.mListFlags || (*list.mListFlags & ~7u))
                return false;
            const auto* winner = store.getFormKeyIndex().winner(list.mFormKey);
            return !winner || (!winner->mDeleted && winner->mRecordType == ESM4::REC_LVSP);
        };
        std::set<ESM::FormKey> activeLists;
        std::set<ESM::FormKey> nonContactLists;
        // Handle castable spells separately from passive effects.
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
                    || disease->mData->mType != ESM4::SpellData::Disease || disease->mEffects.empty()
                    || !std::all_of(disease->mEffects.begin(), disease->mEffects.end(), [](const auto& effect) {
                        return effect.mId == ESM::fourCC("DRAT") && ESM4::AV::isAttribute(effect.mActorValue);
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
            if (!definition || !definition->mData || definition->mData->mSchool > ESM4::EffectProfile::Restoration)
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
                result.mSkills[i] = i < ESM4::AV::SkillsPerSpecialization ? values.mCombat
                : i < 2 * ESM4::AV::SkillsPerSpecialization ? values.mMagic : values.mStealth;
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

#include <components/esm4/oblivionmagiclayout.hpp>
#include <components/esm4/oblivionfields.hpp>
#include <components/esm4/effectprofiles.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/altarcasting.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <components/esm4/loadcont.hpp>
#include <games/oblivion/world/oblivionroles.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <components/esm4/loadstat.hpp>
#include "oblivioncombatmagic.hpp"
#include "spellrules.hpp"
#include <games/oblivion/rules/magicdesign.hpp>
#include <games/oblivion/world/oblivionhealthability.hpp>

#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwrender/animation.hpp>
#include <apps/openmw/mwbase/soundmanager.hpp>
#include <components/resource/resourcesystem.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/esm4/loadsoun.hpp>
#include <components/esm4/loadfact.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/timestamp.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/scene.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwworld/projectilemanager.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include "oblivioncombat.hpp"
#include <games/oblivion/mechanics/oblivionai.hpp>
#include "oblivionmelee.hpp"
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>
#include <apps/openmw/mwphysics/collisiontype.hpp>
#include <apps/openmw/mwrender/renderingmanager.hpp>
#include <components/debug/debuglog.hpp>
#include <components/settings/values.hpp>

#include <components/esm4/ability.hpp>
#include <components/esm4/common.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loadlvlc.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/loadacti.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <bit>
#include <set>
#include <cmath>
#include <sstream>
#include <limits>
#include <algorithm>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadscpt.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <games/oblivion/rules/ingredientuse.hpp>
#include <games/oblivion/rules/magicapplication.hpp>
#include <games/oblivion/mechanics/oblivionbounditems.hpp>

namespace MWWorld
{
    using namespace SpellRules;

    namespace SpellRules
    {
        const ESM4::EffectSetting* ingredientEffectDefinition(const ESMStore& store, std::uint32_t code)
        {
            const ESM4::EffectSetting* result = nullptr;
            std::set<ESM::FormId> seen;
            for (const auto& row : store.get<ESM4::EffectSetting>())
            {
                if (!seen.insert(row.mId).second) continue;
                const auto* definition = store.get<ESM4::EffectSetting>().search(row.mId);
                if (!definition || (definition->mFlags & ESM4::Rec_Deleted) || definition->mEffectCode != code) continue;
                if (const auto key = store.get<ESM4::EffectSetting>().findFormKey(ESM::RefId(definition->mId)))
                    if (const auto* winner = store.getFormKeyIndex().winner(*key);
                        winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_MGEF)) continue;
                if (result) return nullptr;
                result = definition;
            }
            return result;
        }
    }

    const ESM4::EffectSetting* resolveOblivionSelfFireWeakness(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mData->mCost != 0 || !(spell.mData->mFlags & 1) || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("WKFI") || effect.mActorValue != ESM4::AV::ResistFire || effect.mArea || effect.mRange
            || !effect.mMagnitude || !effect.mDuration || effect.mScriptEffect)
            return nullptr;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mAssociatedData != ESM4::AV::ResistFire
            || definition->mData->mResistanceActorValue != ESM4::AV::ResistMagic)
            return nullptr;
        return definition;
    }

    std::size_t knownOblivionIngredientEffects(MWBase::World& world)
    {
        const auto* native = dynamic_cast<const World*>(&world);
        const auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
        if (!combat) return 0;
        const auto skill = combat->getPlayerIntegerValue(ESM4::AV::Alchemy); // Native Alchemy.
        const auto mastery = resolveOblivionFatigueSettings(world.getStore()).mMastery;
        std::size_t known = 1;
        for (std::size_t i = 0; i < 3; ++i)
            if (skill >= mastery.mMinimumSkill[i]) ++known;
        return known;
    }

    std::string describeOblivionIngredient(MWBase::World& world, const ConstPtr& item)
    {
        const auto& store = world.getStore();
        const auto* ingredient = store.get<ESM4::Ingredient>().search(item.getCellRef().getRefId());
        if (!ingredient) return {};
        const auto known = knownOblivionIngredientEffects(world);
        std::string result;
        for (std::size_t i = 0; i < std::min(known, ingredient->mEffects.size()); ++i)
            if (const auto* effect = ingredientEffectDefinition(store, ingredient->mEffects[i].mId))
                result += "\n" + effect->mFullName;
        return result;
    }

    bool supportsOblivionStarOfWest(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0
            || spell.mData->mFlags != ESM4::EffectProfile::ManualSpellCost || spell.mEffects.size() != 1) return false;
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL)) return false;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("ABFA") || !effect.mMagnitude || effect.mArea
            || effect.mDuration || effect.mRange != ESM4::SpellEffect::Touch || effect.mActorValue != ESM4::AV::Fatigue || effect.mScriptEffect)
            return false;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return false;
        const auto& data = *definition->mData;
        return data.mFlags == ESM4::EffectProfile::AbsorbFatigue && !data.mAssociatedForm
            && data.mAssociatedData == ESM4::AV::Fatigue && data.mSchool == ESM4::EffectProfile::Restoration
            && data.mResistanceActorValue == ESM4::AV::ResistMagic;
    }

    namespace SpellRules
    {
        constexpr std::array sAttributeNames{ "Strength", "Intelligence", "Willpower", "Agility",
            "Speed", "Endurance", "Personality", "Luck" };

        const ESM4::EffectSetting* resolvePilgrimsGrace(const ESMStore& store, const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0 || spell.mEffects.empty() || spell.mEffects.size() > sAttributeNames.size())
                return nullptr;
            const auto* definition = ingredientEffectDefinition(store, ESM::fourCC("FOAT"));
            if (!definition || !definition->mData)
                return nullptr;
            const auto& data = *definition->mData;
            if (!ESM4::EffectProfile::matchesRestoration(data, ESM4::EffectProfile::FortifyAttribute, 0))
                return nullptr;

            std::array<bool, sAttributeNames.size()> seen{};
            for (const auto& effect : spell.mEffects)
            {
                if (effect.mId != ESM::fourCC("FOAT") || effect.mRange != ESM4::SpellEffect::Self || effect.mArea != 0 || effect.mScriptEffect
                    || !effect.mMagnitude || !effect.mDuration || effect.mActorValue >= seen.size()
                    || seen[effect.mActorValue])
                    return nullptr;
                seen[effect.mActorValue] = true;
            }
            return definition;
        }

        float talosAttributeMagnitude(const ESM4::SpellEffect& effect)
        {
            return static_cast<float>(effect.mMagnitude) * (effect.mId == ESM::fourCC("DRAT") ? -1.f : 1.f);
        }

        const ESM4::EffectSetting* resolveBlessingOfTalos(const ESMStore& store, const ESM4::Spell& spell)
        {
            if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
                || spell.mData->mType != ESM4::SpellData::LesserPower || spell.mData->mCost != 0 || spell.mEffects.size() < 2)
                return nullptr;
            const auto& scripted = spell.mEffects.front();
            if (scripted.mId != ESM::fourCC("SEFF") || scripted.mRange || scripted.mArea || scripted.mMagnitude
                || !scripted.mDuration || !scripted.mScriptEffect || !scripted.mScriptEffect->mScript.isContent())
                return nullptr;

            std::array<bool, sAttributeNames.size()> seen{};
            for (std::size_t i = 1; i < spell.mEffects.size(); ++i)
            {
                const auto& effect = spell.mEffects[i];
                if ((effect.mId != ESM::fourCC("DRAT") && effect.mId != ESM::fourCC("FOAT"))
                    || effect.mActorValue >= seen.size() || seen[effect.mActorValue] || effect.mRange
                    || effect.mArea || !effect.mDuration || effect.mScriptEffect || !effect.mMagnitude
                    || !ingredientEffectDefinition(store, effect.mId))
                    return nullptr;
                seen[effect.mActorValue] = true;
            }
            return ingredientEffectDefinition(store, ESM::fourCC("FOAT"));
        }
    }

    bool supportsOblivionPilgrimsGrace(const ESMStore& store, const ESM4::Spell& spell)
    {
        return resolvePilgrimsGrace(store, spell) != nullptr;
    }

    bool supportsOblivionBlessingOfTalos(const ESMStore& store, const ESM4::Spell& spell)
    {
        return resolveBlessingOfTalos(store, spell) != nullptr;
    }

    const ESM4::SpellEffect* resolveOblivionSummonHaskill(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::LesserPower || spell.mData->mCost || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("SEFF") || effect.mRange || effect.mArea || effect.mMagnitude
            || effect.mActorValue != ESM4::AV::Health || !effect.mDuration || !effect.mScriptEffect)
            return nullptr;
        const auto& script = *effect.mScriptEffect;
        if (!script.mScript.isContent() || script.mVisualEffect != ESM::fourCC("ZDRL")
            || script.mFlags != 0)
            return nullptr;
        return &effect;
    }

    const ESM4::EffectSetting* resolveOblivionAccessionSummon(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Power
            || spell.mData->mCost != 0 || spell.mData->mFlags != 1 || spell.mEffects.size() != 1)
            return nullptr;
        const auto& effect = spell.mEffects.front();
        // Only summon codes with supported spawn and expiry semantics.
        if ((effect.mId != ESM::fourCC("Z004") && effect.mId != ESM::fourCC("Z009")
                && effect.mId != ESM::fourCC("Z010"))
            || effect.mRange || effect.mArea || effect.mMagnitude || !effect.mDuration || effect.mScriptEffect)
            return nullptr;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mFlags != ESM4::EffectProfile::Summon
            || !definition->mData->mAssociatedForm || definition->mData->mSchool != ESM4::EffectProfile::Conjuration
            || definition->mData->mResistanceActorValue != ESM4::EffectProfile::NoResistance)
            return nullptr;
        const auto& base = *definition->mData->mAssociatedForm;
        if (effect.mId == ESM::fourCC("Z004"))
        {
            const auto* list = store.search<ESM4::LevelledCreature>(base);
            return list && !(list->mFlags & ESM4::Rec_Deleted) && list->chanceNone() == 0
                && !list->mLvlObject.empty() ? definition : nullptr;
        }
        const auto* npc = store.search<ESM4::Npc>(base);
        return npc && npc->mIsTES4 && !(npc->mFlags & ESM4::Rec_Deleted) ? definition : nullptr;
    }

    std::optional<SpellRules::PlayerSummon> SpellRules::resolvePlayerSummon(
        const ESMStore& store, const ESM::FormKey& source)
    {
        const ESM4::SpellEffect* effect = nullptr;
        if (const auto* spell = store.search<ESM4::Spell>(source);
            spell && spell->mData && (spell->mData->mType == ESM4::SpellData::Spell
                || (spell->mData->mType == ESM4::SpellData::Power && !spell->mData->mCost)
                || spell->mData->mType == ESM4::SpellData::LesserPower)
            && !(spell->mFlags & ESM4::Rec_Deleted) && spell->mEffects.size() == 1)
            effect = &spell->mEffects.front();
        else if (const auto* book = store.search<ESM4::Book>(source))
            if (const auto* enchantment = resolveSingleScrollEnchantment(store, *book))
                effect = &enchantment->mEffects.front();
        if (!effect || (effect->mId & 0xff) != 'Z' || effect->mScriptEffect || !effect->mDuration
            || effect->mRange != ESM4::SpellEffect::Self || effect->mArea || effect->mMagnitude)
            return {};
        const auto* definition = ingredientEffectDefinition(store, effect->mId);
        if (!definition || !definition->mData)
            return {};
        const auto& data = *definition->mData;
        if ((data.mFlags & ~ESM4::MagicDesign::Spellmaking) != ESM4::EffectProfile::Summon
            || !data.mAssociatedForm || data.mSchool != ESM4::EffectProfile::Conjuration
            || data.mResistanceActorValue != ESM4::EffectProfile::NoResistance)
            return {};
        const auto* creature = store.search<ESM4::Creature>(*data.mAssociatedForm);
        const auto* npc = store.search<ESM4::Npc>(*data.mAssociatedForm);
        if ((!creature || (creature->mFlags & ESM4::Rec_Deleted))
            && (!npc || !npc->mIsTES4 || (npc->mFlags & ESM4::Rec_Deleted)))
            return {};
        return PlayerSummon{ *definition, effect->mDuration };
    }

    const ESM4::SpellEffect* resolveOblivionXeddefenEmbraceScript(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Spell || spell.mEffects.size() != 2)
            return nullptr;
        const auto& fortify = spell.mEffects.front();
        const auto& script = spell.mEffects.back();
        if (fortify.mId != ESM::fourCC("FOHE") || fortify.mActorValue != ESM4::AV::Health || fortify.mRange != ESM4::SpellEffect::Target
            || !fortify.mMagnitude || !fortify.mDuration || !fortify.mArea || fortify.mScriptEffect
            || script.mId != ESM::fourCC("SEFF") || script.mRange != ESM4::SpellEffect::Target || script.mMagnitude
            || !script.mDuration || script.mArea != fortify.mArea || !script.mScriptEffect
            || !script.mScriptEffect->mScript.isContent())
            return nullptr;
        return &script;
    }

    OblivionSpellPresentation describeOblivionPlayerSpell(MWBase::World& world, const ESM4::Spell& spell)
    {
        const auto* native = dynamic_cast<const World*>(&world);
        const auto* combat = native ? MWMechanics::combatService(*native) : nullptr;
        if (!combat) throw std::logic_error("native spell display requires actor authority");
        std::array<std::int32_t, ESM4::AV::Restoration - ESM4::AV::Alteration + 1> skills;
        for (std::size_t i = 0; i < skills.size(); ++i)
            skills[i] = combat->getPlayerIntegerValue(static_cast<std::uint8_t>(ESM4::AV::Alteration + i));
        return describeOblivionSpell(world.getStore(), spell, skills, combat->getPlayerIntegerValue(ESM4::AV::Luck));
    }

    const ESM4::SpellEffect* resolveOblivionTouchRestoration(const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::LesserPower || spell.mEffects.empty())
            return nullptr;
        const auto& restore = spell.mEffects.back();
        if (restore.mRange != ESM4::SpellEffect::Touch || restore.mArea || restore.mDuration || !restore.mMagnitude || restore.mScriptEffect)
            return nullptr;
        if (spell.mEffects.size() == 1)
            return restore.mId == ESM::fourCC("REHE") && restore.mActorValue == ESM4::AV::Health ? &restore : nullptr;
        if (spell.mEffects.size() != 2)
            return nullptr;
        const auto& script = spell.mEffects.front();
        if (script.mId != ESM::fourCC("SEFF") || script.mRange != ESM4::SpellEffect::Touch || script.mActorValue != ESM4::AV::Health
            || script.mMagnitude || script.mArea || script.mDuration || !script.mScriptEffect
            || !script.mScriptEffect->mScript.isContent()
            || script.mScriptEffect->mVisualEffect != ESM::fourCC("REHE") || script.mScriptEffect->mFlags != 0)
            return nullptr;
        return restore.mId == ESM::fourCC("REFA") && restore.mActorValue == ESM4::AV::Fatigue ? &restore : nullptr;
    }

    OblivionSpellPresentation describeOblivionSpell(const ESMStore& store, const ESM4::Spell& spell,
        const std::array<std::int32_t, 6>& schoolSkills, std::int32_t luck)
    {
        OblivionSpellPresentation result;
        if (!spell.mData || (spell.mFlags & ESM4::Rec_Deleted)) return result;
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seenSettings;
        for (const auto& record : store.get<ESM4::GameSetting>())
            if (seenSettings.insert(record.mId).second)
                if (const auto* winner = store.get<ESM4::GameSetting>().search(record.mId);
                    winner && !(winner->mFlags & ESM4::Rec_Deleted)) settings.push_back(winner);
        const auto costs = ESM4::buildSpellCostSettings(settings);
        bool knownCost = spell.mData->mType == ESM4::SpellData::Spell && !spell.mEffects.empty();
        const bool manualCost = (spell.mData->mFlags & 1) != 0;
        std::optional<std::uint32_t> manualSchool;
        float total = 0;
        std::ostringstream description;
        for (const auto& effect : spell.mEffects)
        {
            const ESM4::EffectSetting* definition = nullptr;
            std::set<ESM::FormId> seen;
            for (const auto& record : store.get<ESM4::EffectSetting>())
            {
                if (!seen.insert(record.mId).second) continue;
                const auto* winner = store.get<ESM4::EffectSetting>().search(record.mId);
                if (!winner || winner->mEffectCode != effect.mId || (winner->mFlags & ESM4::Rec_Deleted)) continue;
                if (definition) throw std::invalid_argument("ambiguous native spell effect definition");
                definition = winner;
            }
            if (!definition || !definition->mData || effect.mRange > 2)
            {
                knownCost = false;
                continue;
            }
            if (result.mIcon.empty())
                for (const auto& sub : definition->mSubRecords)
                    if (sub.mType == ESM::fourCC("ICON") && !sub.mData.empty())
                    {
                        result.mIcon.assign(reinterpret_cast<const char*>(sub.mData.data()), sub.mData.size());
                        if (const auto end = result.mIcon.find('\0'); end != std::string::npos) result.mIcon.resize(end);
                    }
            if (effect.mScriptEffect)
            {
                if (description.tellp() > 0) description << '\n';
                description << effect.mScriptEffect->mName.value_or(definition->mFullName);
                knownCost = false;
                continue;
            }
            const auto& data = *definition->mData;
            if (description.tellp() > 0) description << '\n';
            if (effect.mId == ESM::fourCC("FOAT") && effect.mActorValue < sAttributeNames.size())
                description << "Fortify " << sAttributeNames[effect.mActorValue];
            else
                description << definition->mFullName;
            if (!(data.mFlags & ESM4::EffectProfile::NoMagnitude))
                description << " " << effect.mMagnitude << " pts";
            if (!(data.mFlags & ESM4::EffectProfile::NoDuration) && effect.mDuration)
                description << " for " << effect.mDuration << " sec";
            if (!(data.mFlags & ESM4::EffectProfile::NoArea) && effect.mRange && effect.mArea)
                description << " in " << effect.mArea << " ft";
            description << (effect.mRange == ESM4::SpellEffect::Self ? " on Self" : effect.mRange == ESM4::SpellEffect::Touch ? " on Touch" : " on Target");
            if (data.mSchool >= schoolSkills.size()) { knownCost = false; continue; }
            if (manualCost)
            {
                // A common school makes the effect-cost ordering immaterial.
                if (manualSchool && *manualSchool != data.mSchool) knownCost = false;
                manualSchool = data.mSchool;
            }
            else if (!(data.mFlags & ESM4::EffectProfile::SkipAutoCost))
                total += ESM4::spellEffectMagickaCost({data.mBaseCost,
                    data.mFlags & ESM4::EffectProfile::NoMagnitude ? 0u : effect.mMagnitude,
                    data.mFlags & ESM4::EffectProfile::NoDuration ? 0u : effect.mDuration,
                    (data.mFlags & ESM4::EffectProfile::NoArea) || !effect.mRange ? 0u : effect.mArea,
                    effect.mRange == ESM4::SpellEffect::Target}, schoolSkills[data.mSchool], luck, costs);
        }
        result.mDescription = description.str();
        if (knownCost && manualSchool)
            total = ESM4::manualSpellMagickaCost(spell.mData->mCost, schoolSkills[*manualSchool], luck, costs);
        if (knownCost && std::isfinite(total)) result.mCost = total;
        if (supportsPlayerPowerCast(store, spell))
            result.mCost = static_cast<float>(spell.mData->mCost);
        if (supportsOblivionStarOfWest(store, spell) || resolveOblivionVoiceOfEmperor(store, spell)
            || resolveOblivionDementiaBlessing(store, spell)
            || supportsOblivionPilgrimsGrace(store, spell) || supportsOblivionBlessingOfTalos(store, spell)
            || resolveOblivionSummonHaskill(spell) || resolveOblivionAccessionSummon(store, spell))
            result.mCost = 0.f;
        if (resolveOblivionTouchRestoration(spell))
            result.mCost = manualSpellMagickaCost(spell.mData->mCost, schoolSkills[5], luck, costs);
        return result;
    }

    std::optional<OblivionBuoyancy> resolveOblivionBuoyancy(const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mEffects.size() != 2)
            return {};
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
            return {};
        const auto& breath = spell.mEffects[0];
        const auto& feather = spell.mEffects[1];
        if (breath.mId != ESM::fourCC("WABR") || breath.mActorValue != ESM4::AV::WaterBreathing || breath.mMagnitude != 0
            || feather.mId != ESM::fourCC("FTHR") || feather.mActorValue != ESM4::AV::Encumbrance || feather.mMagnitude == 0
            || breath.mDuration != feather.mDuration || breath.mDuration == 0)
            return {};
        const auto admits = [&](const ESM4::SpellEffect& effect, std::uint32_t flags, int resistance) {
            if (effect.mRange || effect.mArea || effect.mScriptEffect) return false;
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            return definition && definition->mData && definition->mData->mFlags == flags
                && !definition->mData->mAssociatedForm && definition->mData->mAssociatedData == effect.mActorValue
                && definition->mData->mSchool == ESM4::EffectProfile::Alteration
                && definition->mData->mResistanceActorValue == resistance;
        };
        if (!admits(breath, ESM4::EffectProfile::WaterBreathing, -1)
            || !admits(feather, ESM4::EffectProfile::Feather, ESM4::AV::ResistMagic))
            return {};
        return OblivionBuoyancy{static_cast<float>(feather.mMagnitude), static_cast<float>(breath.mDuration)};
    }

    std::optional<std::array<float, 3>> SpellRules::resolveInstantRestoration(
        const ESMStore& store, const std::vector<ESM4::SpellEffect>& effects, std::uint32_t range,
        std::uint32_t area)
    {
        if (effects.empty()) return std::nullopt;
        std::array<float, 3> amounts{};
        for (const auto& effect : effects)
        {
            const int resource = effect.mId == ESM::fourCC("REHE") ? 0
                : effect.mId == ESM::fourCC("RESP") ? 1 : effect.mId == ESM::fourCC("REFA") ? 2 : -1;
            if (resource < 0 || effect.mDuration || effect.mArea != area || effect.mRange != range || effect.mScriptEffect)
                return std::nullopt;
            const auto& definitions = store.get<ESM4::EffectSetting>();
            const ESM4::EffectSetting* definition = nullptr;
            std::set<ESM::FormId> seen;
            for (const auto& record : definitions)
            {
                if (!seen.insert(record.mId).second) continue;
                const auto* candidate = definitions.search(record.mId);
                if (!candidate || candidate->mEffectCode != effect.mId) continue;
                if (const auto key = definitions.findFormKey(ESM::RefId(candidate->mId)))
                    if (const auto* winner = store.getFormKeyIndex().winner(*key);
                        winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_MGEF)) continue;
                if (definition) return std::nullopt;
                definition = candidate;
            }
            // Admit the original restoration definition. Altered effect classes
            // need their own execution semantics, not a guessed resource write.
            if (!definition || !definition->mData || (definition->mFlags & ESM4::Rec_Deleted))
                return std::nullopt;
            const auto& data = *definition->mData;
            if (!ESM4::EffectProfile::matchesRestoration(
                    data, ESM4::EffectProfile::RestoreResource, resource + ESM4::AV::Health))
                return std::nullopt;
            amounts[resource] += static_cast<float>(effect.mMagnitude);
        }
        return amounts;
    }

    std::optional<ESM4::PotionAttributeState> resolveOblivionPotionAttributes(
        const ESMStore& store, const ESM4::Potion& potion)
    {
        if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()) return {};
        const auto key = store.get<ESM4::Potion>().findFormKey(ESM::RefId(potion.mId));
        if (!key) return {};
        if (const auto* winner = store.getFormKeyIndex().winner(*key);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH)) return {};

        const auto flags = ESM4::EffectProfile::itemFlags(potion.mItem.flags);
        if (flags == 0 && potion.mEffects.size() == 1)
        {
            const auto& effect = potion.mEffects.front();
            if (effect.mId != ESM::fourCC("FOAT") || effect.mActorValue != ESM4::AV::Personality
                || !effect.mMagnitude || !effect.mDuration || effect.mArea || effect.mRange || effect.mScriptEffect)
                return {};
            const auto* fortify = ingredientEffectDefinition(store, effect.mId);
            if (!fortify || !fortify->mData) return {};
            const auto& data = *fortify->mData;
            if (!ESM4::EffectProfile::matchesRestoration(data, ESM4::EffectProfile::FortifyAttribute, 0)) return {};
            ESM4::PotionAttributeState result{.mPotion = *key, .mDuration = static_cast<float>(effect.mDuration),
                .mModifiers = {{static_cast<std::uint8_t>(effect.mActorValue), static_cast<float>(effect.mMagnitude)}}};
            result.validate();
            return result;
        }

        if (flags != ESM4::EffectProfile::ManualFood) return {};
        // Attribute changes share one timer per drink. Reject mixed lifetimes
        // and duplicate attributes before consuming anything.
        std::array<bool, ESM4::AV::AttributeCount> seen{};
        unsigned lifetime = 0;
        bool restores = false;
        for (const auto& effect : potion.mEffects)
        {
            if (effect.mRange || effect.mArea || effect.mScriptEffect || !effect.mMagnitude) return {};
            if (effect.mId == ESM::fourCC("REFA") && effect.mActorValue == ESM4::AV::Fatigue && !effect.mDuration && !restores)
                restores = true;
            else if (effect.mId == ESM::fourCC("DRAT") && effect.mActorValue < seen.size()
                && !seen[effect.mActorValue] && effect.mDuration && (!lifetime || lifetime == effect.mDuration))
            {
                seen[effect.mActorValue] = true;
                lifetime = effect.mDuration;
            }
            else return {};
        }
        if (!restores || !lifetime) return {};
        const auto restoration = std::find_if(potion.mEffects.begin(), potion.mEffects.end(),
            [](const auto& effect) { return effect.mId == ESM::fourCC("REFA"); });
        const auto* drain = ingredientEffectDefinition(store, ESM::fourCC("DRAT"));
        if (!drain || !drain->mData) return {};
        const auto& data = *drain->mData;
        if (data.mFlags != ESM4::EffectProfile::DrainAttribute || data.mAssociatedForm || data.mAssociatedData != 0
            || data.mSchool != ESM4::EffectProfile::Destruction || data.mResistanceActorValue != ESM4::AV::ResistMagic)
            return {};
        if (!resolveInstantRestoration(store, {*restoration})) return {};
        ESM4::PotionAttributeState result{*key, 0.f, 0.f, {}};
        for (const auto& effect : potion.mEffects)
            if (effect.mId == ESM::fourCC("DRAT"))
            {
                result.mDuration = effect.mDuration;
                result.mModifiers.push_back({static_cast<std::uint8_t>(effect.mActorValue),
                    -static_cast<float>(effect.mMagnitude)});
            }
        result.validate();
        return result;
    }

    namespace SpellRules
    {
        std::optional<SharedPotionEffect> resolveSharedPotionEffect(const ESMStore& store, const ESM4::Potion& potion)
        {
            if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()
                || potion.mEffects.size() != 1)
                return {};
            const auto& effect = potion.mEffects.front();
            if (effect.mMagnitude || !effect.mDuration || effect.mArea || effect.mRange || effect.mScriptEffect)
                return {};

            SharedPotionEffect profile;
            if (effect.mId == ESM::fourCC("INVI") && effect.mActorValue == ESM4::AV::Invisibility)
                profile = {ESM::MagicEffect::Invisibility, "Invisibility", effect.mDuration};
            else if (effect.mId == ESM::fourCC("WABR") && effect.mActorValue == ESM4::AV::WaterBreathing)
                profile = {ESM::MagicEffect::WaterBreathing, "Water Breathing", effect.mDuration};
            else
                return {};
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData || definition->mData->mAssociatedData != effect.mActorValue
                || !store.get<ESM::MagicEffect>().search(profile.mId))
                return {};
            if (effect.mId == ESM::fourCC("WABR")
                && (definition->mData->mFlags != ESM4::EffectProfile::WaterBreathing
                    || definition->mData->mAssociatedForm
                    || definition->mData->mResistanceActorValue != ESM4::EffectProfile::NoResistance))
                return {};
            return profile;
        }

        std::optional<ESM4::RuntimePotionLight> resolvePotionLight(const ESMStore& store, const ESM4::Potion& potion)
        {
            if ((potion.mFlags & ESM4::Rec_Deleted) || !potion.mScriptId.isZeroOrUnset()
                || potion.mEffects.size() != 1)
                return {};
            const auto& effect = potion.mEffects.front();
            if (effect.mId != ESM::fourCC("LGHT") || effect.mMagnitude <= 0 || effect.mDuration <= 0
                || effect.mArea || effect.mRange || effect.mActorValue != ESM4::AV::Health || effect.mScriptEffect)
                return {};
            const auto key = store.get<ESM4::Potion>().findFormKey(ESM::RefId(potion.mId));
            if (!key || !key->isContent()) return {};
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH))
                return {};
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData) return {};
            const auto& data = *definition->mData;
            if (data.mFlags != ESM4::EffectProfile::Light || data.mAssociatedForm || data.mAssociatedData != 0
                || data.mSchool != ESM4::EffectProfile::Illusion
                || data.mResistanceActorValue != ESM4::EffectProfile::NoResistance || !data.mLight
                || !data.mLight->isContent())
                return {};
            const auto* light = store.get<ESM4::Light>().search(*data.mLight);
            if (!light || (light->mFlags & ESM4::Rec_Deleted) || (light->mData.flags & ESM4::Light::Negative))
                return {};
            if (const auto* winner = store.getFormKeyIndex().winner(*data.mLight);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_LIGH))
                return {};
            return ESM4::RuntimePotionLight{
                *key, *data.mLight, static_cast<float>(effect.mMagnitude), static_cast<float>(effect.mDuration), 0.f};
        }
    }

    float oblivionPotionWaterBreathing(const Ptr& player)
    {
        if (player.isEmpty())
            return 0.f;
        return player.getClass().getCreatureStats(player).getMagicEffects()
            .getOrDefault(ESM::MagicEffect::WaterBreathing).getMagnitude();
    }

    std::string describeOblivionPotion(MWBase::World& world, const ConstPtr& item)
    {
        if (item.getCellRef().getRefId().is<ESM::GeneratedRefId>())
        {
            const auto* generated = world.getStore().get<ESM::Potion>().search(item.getCellRef().getRefId());
            if (generated && generated->mData.mFlags == ESM::Potion::OblivionPoison
                && generated->mEffects.mList.size() == 1)
            {
                const auto& effect = generated->mEffects.mList.front().mData;
                if (effect.mEffectID == ESM::MagicEffect::DamageHealth && effect.mMagnMin == effect.mMagnMax)
                    return "Poison: Damage Health " + std::to_string(effect.mMagnMin)
                        + " pt for " + std::to_string(effect.mDuration) + "s";
            }
        }
        const auto* potion = world.getStore().get<ESM4::Potion>().search(item.getCellRef().getRefId());
        if (!potion) return {};
        if (const auto effect = resolveSharedPotionEffect(world.getStore(), *potion))
            return std::string(effect->mName) + " for " + std::to_string(effect->mDuration) + "s on Self";
        if (resolvePotionLight(world.getStore(), *potion))
        {
            const auto& light = potion->mEffects.front();
            return "Light " + std::to_string(light.mMagnitude) + " ft for " + std::to_string(light.mDuration)
                + "s on Self";
        }
        if (!resolveOblivionPotionAttributes(world.getStore(), *potion)) return {};
        std::ostringstream result;
        for (const auto& effect : potion->mEffects)
        {
            if (result.tellp() > 0) result << "\n";
            if (effect.mId == ESM::fourCC("DRAT"))
                result << "Drain " << sAttributeNames[effect.mActorValue];
            else if (effect.mId == ESM::fourCC("FOAT"))
                result << "Fortify " << sAttributeNames[effect.mActorValue];
            else
                result << "Restore Fatigue";
            result << " " << effect.mMagnitude << (effect.mMagnitude == 1 ? " pt" : " pts");
            if (effect.mDuration) result << " for " << effect.mDuration << "s";
            result << " on Self";
        }
        return result.str();
    }

    std::optional<ESM4::AV::Id> SpellRules::elementalResistance(std::uint32_t effect)
    {
        switch (effect)
        {
            case ESM::fourCC("FIDG"): return ESM4::AV::ResistFire;
            case ESM::fourCC("FRDG"): return ESM4::AV::ResistFrost;
            case ESM::fourCC("SHDG"): return ESM4::AV::ResistShock;
            default: return std::nullopt;
        }
    }

    int SpellRules::projectileDamageResistance(std::uint32_t effect)
    {
        if (effect == ESM::fourCC("DGHE"))
            return ESM4::AV::ResistMagic;
        const auto resistance = elementalResistance(effect);
        return resistance ? static_cast<int>(*resistance) : -1;
    }

    std::optional<OblivionTargetDamage> SpellRules::resolveTargetDamage(
        const ESMStore& store, const std::vector<ESM4::SpellEffect>& effects, bool staff, bool areaImpact)
    {
        if (effects.size() != 1) return {};
        const auto& effect = effects.front();
        const bool fatigue = staff && effect.mId == ESM::fourCC("DGFA");
        if (effect.mId == ESM::fourCC("DGHE") && (staff || !areaImpact || !effect.mArea))
            return {};
        const unsigned actorValue = fatigue ? ESM4::AV::Fatigue : ESM4::AV::Health;
        const int resistance = fatigue ? ESM4::AV::ResistMagic : projectileDamageResistance(effect.mId);
        if (resistance < 0 || effect.mRange != ESM4::SpellEffect::Target || effect.mDuration || (!fatigue && !areaImpact && effect.mArea)
            || effect.mActorValue != actorValue || effect.mScriptEffect) return {};
        const ESM4::EffectSetting* definition = nullptr;
        std::set<ESM::FormId> seen;
        for (const auto& row : store.get<ESM4::EffectSetting>())
        {
            if (!seen.insert(row.mId).second) continue;
            const auto* winner = store.get<ESM4::EffectSetting>().search(row.mId);
            if (!winner || (winner->mFlags & ESM4::Rec_Deleted) || winner->mEffectCode != effect.mId) continue;
            if (definition) return {}; // Ambiguous codes cannot select an arbitrary asset or rule.
            definition = winner;
        }
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        if (data.mAssociatedData != actorValue || data.mSchool != ESM4::EffectProfile::Destruction
            || data.mResistanceActorValue != resistance
            || (data.mFlags & ESM4::EffectProfile::HostileProjectile) != ESM4::EffectProfile::HostileProjectile
            || (data.mFlags & ESM4::EffectProfile::NoMagnitude))
            return {};
        return resolveUtilityProjectile(*definition, effect, static_cast<std::uint8_t>(resistance));
    }

    std::optional<OblivionTargetDamage> SpellRules::resolveUtilityProjectile(
        const ESM4::EffectSetting& definition, const ESM4::SpellEffect& effect, std::uint8_t resistance)
    {
        std::optional<float> speed;
        std::optional<std::string> model;
        for (const auto& sub : definition.mSubRecords)
        {
            if (sub.mType == ESM::fourCC("DATA"))
            {
                constexpr auto offset = ESM4::MagicLayout::ProjectileSpeed;
                if (speed || sub.mData.size() < offset + sizeof(float)) return {};
                ESM4::OblivionFields fields(std::span{ sub.mData }.subspan(offset));
                speed = fields.read<float>();
            }
            else if (sub.mType == ESM::fourCC("MODL"))
            {
                if (model || sub.mData.size() < 2 || sub.mData.back() != 0) return {};
                model.emplace(reinterpret_cast<const char*>(sub.mData.data()), sub.mData.size() - 1);
                if (model->find('\0') != std::string::npos) return {};
            }
        }
        if (!speed || !std::isfinite(*speed) || *speed <= 0 || !model || model->empty()) return {};
        return OblivionTargetDamage{
            effect.mId, static_cast<float>(effect.mMagnitude), resistance, *speed, std::move(*model)};
    }

    namespace SpellRules
    {

        bool hasDemoralize(const ESM4::RuntimeReferenceState& reference)
        {
            const auto& values = reference.mCustomState;
            auto it = values.lower_bound(sDemoralizedPrefix);
            return it != values.end() && it->first.starts_with(sDemoralizedPrefix);
        }

        const ESM4::EffectSetting* charmDefinition(const ESMStore& store, const ESM4::SpellEffect& effect)
        {
            if (effect.mId != ESM::fourCC("CHRM") || effect.mActorValue != ESM4::AV::Personality
                || effect.mScriptEffect) return nullptr;
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData) return nullptr;
            const auto& data = *definition->mData;
            if (data.mFlags != ESM4::EffectProfile::Charm || data.mAssociatedData != ESM4::AV::Personality
                || data.mSchool != ESM4::EffectProfile::Illusion || data.mResistanceActorValue != ESM4::AV::ResistMagic)
                return nullptr;
            return definition;
        }

        std::optional<OblivionTargetDamage> resolveCharmProjectile(
            const ESMStore& store, const ESM4::SpellEffect& effect)
        {
            if (!effect.mMagnitude || !effect.mDuration || effect.mArea || effect.mRange != ESM4::SpellEffect::Target) return {};
            const auto* definition = charmDefinition(store, effect);
            return definition ? resolveUtilityProjectile(*definition, effect, ESM4::AV::ResistMagic) : std::nullopt;
        }
    }

    std::optional<OblivionTargetDamage> resolveOblivionVoiceOfEmperor(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0
            || spell.mData->mFlags != 1 || spell.mEffects.size() != 1) return {};
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL)) return {};
        return resolveCharmProjectile(store, spell.mEffects.front());
    }

    std::optional<OblivionTargetDamage> resolveOblivionDementiaBlessing(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData
            || spell.mData->mType != ESM4::SpellData::Power || spell.mData->mCost != 0 || spell.mData->mFlags != 1
            || spell.mEffects.size() != 1)
            return {};
        if (const auto* winner = store.getFormKeyIndex().winner(spell.mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_SPEL))
            return {};
        const auto& effect = spell.mEffects.front();
        if (effect.mId != ESM::fourCC("DEMO") || !effect.mMagnitude || !effect.mArea || !effect.mDuration
            || effect.mRange != ESM4::SpellEffect::Target || effect.mActorValue != ESM4::AV::Confidence || effect.mScriptEffect)
            return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData || definition->mData->mAssociatedData != ESM4::AV::Confidence
            || definition->mData->mSchool != ESM4::EffectProfile::Illusion
            || definition->mData->mResistanceActorValue != ESM4::AV::ResistMagic)
            return {};
        return resolveUtilityProjectile(*definition, effect, ESM4::AV::ResistMagic);
    }

    std::optional<OblivionTargetDamage> resolveOblivionScriptedUtilitySpell(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if (resolveOblivionXeddefenEmbraceScript(spell))
        {
            const auto& fortify = spell.mEffects.front();
            const auto* definition = ingredientEffectDefinition(store, fortify.mId);
            if (!definition || !definition->mData || definition->mData->mSchool != ESM4::EffectProfile::Restoration
                || definition->mData->mAssociatedData != ESM4::AV::Health
                || definition->mData->mResistanceActorValue != ESM4::EffectProfile::NoResistance)
                return {};
            return resolveUtilityProjectile(*definition, fortify, 0);
        }
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Spell
            || spell.mEffects.size() != 1)
            return {};
        const auto& effect = spell.mEffects.front();
        if (effect.mId == ESM::fourCC("SEFF"))
        {
            constexpr unsigned scriptedTargetFlags = 0x3a;
            if (spell.mData->mFlags != scriptedTargetFlags
                || effect.mRange != ESM4::SpellEffect::Target || effect.mArea || effect.mDuration || effect.mMagnitude || !effect.mScriptEffect)
                return {};
            const auto& script = *effect.mScriptEffect;
            if (!script.mScript.isContent() || script.mVisualEffect != ESM::fourCC("PARA") || script.mFlags != 1)
                return {};
            const auto* visual = ingredientEffectDefinition(store, *script.mVisualEffect);
            return visual ? resolveUtilityProjectile(*visual, effect, 0) : std::nullopt;
        }
        const bool chameleon = effect.mId == ESM::fourCC("CHML") && effect.mActorValue == ESM4::AV::Chameleon
            && !effect.mArea && effect.mDuration && effect.mMagnitude;
        const bool dispel = effect.mId == ESM::fourCC("DSPL") && effect.mMagnitude && !effect.mDuration;
        if ((!chameleon && !dispel) || effect.mRange != ESM4::SpellEffect::Target || effect.mScriptEffect)
            return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData
            || definition->mData->mSchool
                != (chameleon ? ESM4::EffectProfile::Illusion : ESM4::EffectProfile::Mysticism))
            return {};
        return resolveUtilityProjectile(*definition, effect, chameleon ? 0 : ESM4::AV::ResistMagic);
    }

    namespace SpellRules
    {

        void validateCharm(const OblivionCharm& effect)
        {
            if (effect.mCaster != ESM::FormKey::dynamic("player", 1)
                || !std::isfinite(effect.mMagnitude) || effect.mMagnitude <= 0
                || !std::isfinite(effect.mElapsed) || effect.mElapsed < 0
                || !effect.mSource.isContent())
                throw std::invalid_argument("invalid native Charm ownership or timer");
        }
    }

    std::vector<OblivionCharm> readOblivionCharms(const ESM4::RuntimeReferenceState& reference)
    {
        // Only player casts are supported. Spell and scroll sources each own
        // one pair of values. Recasting refreshes just that pair.
        const auto& values = reference.mCustomState;
        std::vector<OblivionCharm> effects;
        for (auto it = values.lower_bound(sCharmPrefix); it != values.end() && it->first.starts_with(sCharmPrefix);)
        {
            if (!it->first.ends_with(".elapsed"))
                throw std::invalid_argument("incomplete native Charm ownership");
            const auto prefix = it->first.substr(0, it->first.size() - std::string_view(".elapsed").size());
            const auto* elapsed = std::get_if<double>(&it->second);
            ++it;
            if (!elapsed || it == values.end() || it->first != prefix + ".magnitude")
                throw std::invalid_argument("incomplete native Charm pair");
            const auto* magnitude = std::get_if<double>(&it->second);
            const auto source = ESM::FormKey::deserialize(prefix.substr(sCharmPrefix.size()));
            if (!magnitude || source.serialize() != prefix.substr(sCharmPrefix.size()))
                throw std::invalid_argument("invalid native Charm source or strength");
            effects.push_back({source, ESM::FormKey::dynamic("player", 1),
                static_cast<float>(*magnitude), static_cast<float>(*elapsed)});
            validateCharm(effects.back());
            ++it;
        }
        return effects;
    }

    std::int32_t oblivionCharmModifier(
        const ESM4::RuntimeReferenceState* owner, const ESM::FormKey& viewer)
    {
        if (!owner)
            return 0;
        double total = 0;
        for (const auto& effect : readOblivionCharms(*owner))
            if (effect.mCaster == viewer)
                total += effect.mMagnitude;
        return static_cast<std::int32_t>(std::min(total, double(std::numeric_limits<std::int32_t>::max())));
    }

    bool World::Game::isPlayerSummon(const World& gameWorld, const ESM::FormKey& actor)
    {
        if (!actor.isDynamic() || actor.mNamespace != "native-reference")
            return false;
        const auto* reference = MWWorld::Game::findSavedReference(gameWorld, actor);
        return reference && reference->mCustomState.contains(sSummonSpell);
    }

    const ESM4::Enchantment* resolveOblivionScrollEnchantment(const ESMStore& store, const ESM4::Book& book)
    {
        if ((book.mFlags & ESM4::Rec_Deleted) || !(book.mData.flags & ESM4::Book::Flag_Scroll)
            || book.mEnchantment.isZeroOrUnset()) return nullptr;
        if (const auto key = store.get<ESM4::Book>().findFormKey(ESM::RefId(book.mId)))
            if (const auto* winner = store.getFormKeyIndex().winner(*key);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_BOOK)) return nullptr;
        const auto* enchantment = store.get<ESM4::Enchantment>().search(book.mEnchantment);
        if (!enchantment || (enchantment->mFlags & ESM4::Rec_Deleted) || !enchantment->mData
            || static_cast<MWWorld::OblivionEnchantmentType>(enchantment->mData->mType) != MWWorld::OblivionEnchantmentType::Scroll
            || enchantment->mEffects.empty()) return nullptr;
        if (const auto* winner = store.getFormKeyIndex().winner(enchantment->mFormKey);
            winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ENCH)) return nullptr;
        return enchantment;
    }

    const ESM4::Enchantment* SpellRules::resolveSingleScrollEnchantment(const ESMStore& store, const ESM4::Book& book)
    {
        if (!book.mScriptId.isZeroOrUnset())
            return nullptr;
        const auto* enchantment = resolveOblivionScrollEnchantment(store, book);
        return enchantment && enchantment->mEffects.size() == 1 ? enchantment : nullptr;
    }

    std::optional<OblivionTargetDamage> resolveOblivionScrollProjectile(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return {};
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId == ESM::fourCC("CHRM"))
            return resolveCharmProjectile(store, effect);
        if (effect.mId == ESM::fourCC("OPEN"))
            return resolveOpenProjectile(store, effect);
        if (effect.mMagnitude && (effect.mId == ESM::fourCC("FRDG") || effect.mId == ESM::fourCC("FIDG")))
            return resolveTargetDamage(store, enchantment->mEffects);
        if (effect.mId == ESM::fourCC("FOSP") && effect.mRange == ESM4::SpellEffect::Target && !effect.mArea && !effect.mScriptEffect
            && effect.mMagnitude && effect.mDuration)
        {
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            if (!definition || !definition->mData) return {};
            const auto& data = *definition->mData;
            // The effect definition owns the actor value. The shipped
            // scroll's EFIT value is Health rather than Magicka.
            if (data.mAssociatedData != ESM4::AV::Magicka || data.mSchool != ESM4::EffectProfile::Restoration
                || data.mResistanceActorValue != ESM4::EffectProfile::NoResistance
                || (data.mFlags & ESM4::EffectProfile::FortifyProjectile) != ESM4::EffectProfile::FortifyProjectile
                || (data.mFlags & (ESM4::EffectProfile::Hostile | ESM4::EffectProfile::NoMagnitude)))
                return {};
            return resolveUtilityProjectile(*definition, effect, 0);
        }
        return {};
    }

    const ESM4::SpellEffect* resolveOblivionTouchMagickaDamageScroll(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return nullptr;
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId != ESM::fourCC("DGSP") || effect.mRange != ESM4::SpellEffect::Touch || effect.mDuration || effect.mArea
            || effect.mActorValue != ESM4::AV::Magicka || effect.mScriptEffect) return nullptr;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return nullptr;
        const auto& data = *definition->mData;
        if (data.mAssociatedData != ESM4::AV::Magicka || data.mSchool != ESM4::EffectProfile::Destruction
            || data.mResistanceActorValue != ESM4::AV::ResistMagic
            || (data.mFlags & ESM4::EffectProfile::HostileTouch) != ESM4::EffectProfile::HostileTouch
            || (data.mFlags & ESM4::EffectProfile::NoMagnitude))
            return nullptr;
        return &effect;
    }

    std::optional<ESM::FormKey> resolveOblivionScrollChameleon(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return {};
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId != ESM::fourCC("CHML") || !effect.mMagnitude
            || !effect.mDuration || effect.mArea || effect.mRange
            || effect.mActorValue != ESM4::AV::Chameleon || effect.mScriptEffect) return {};
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        if (!definition || !definition->mData) return {};
        const auto& data = *definition->mData;
        // Fixed associated AV46, Recover, percentage magnitude and Self support.
        // Hostile/detrimental/NoDuration/NoMagnitude profiles are not substituted.
        if (data.mAssociatedData != ESM4::AV::Chameleon || data.mSchool != ESM4::EffectProfile::Illusion
            || data.mResistanceActorValue != ESM4::EffectProfile::NoResistance
            || (data.mFlags & ESM4::EffectProfile::ChameleonRequired) != ESM4::EffectProfile::ChameleonRequired
            || (data.mFlags & ESM4::EffectProfile::ChameleonExcluded))
            return {};
        return enchantment->mFormKey;
    }

    bool supportsOblivionFrostShell(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment) return false;
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId != ESM::fourCC("FRSH") || !effect.mMagnitude
            || !effect.mDuration || effect.mArea || effect.mRange
            || effect.mActorValue != ESM4::AV::ResistFrost || effect.mScriptEffect) return false;
        const auto* definition = ingredientEffectDefinition(store, effect.mId);
        return definition && definition->mData && definition->mData->mFlags == ESM4::EffectProfile::FrostShield
            && definition->mData->mAssociatedData == ESM4::AV::ResistFrost
            && definition->mData->mSchool == ESM4::EffectProfile::Alteration
            && definition->mData->mResistanceActorValue == ESM4::EffectProfile::NoResistance;
    }

    const ESM4::Enchantment* resolveOblivionTimedScroll(
        const ESMStore& store, const ESM4::Book& book, unsigned range)
    {
        using Effect = ESM4::SpellEffect;
        if (!book.mScriptId.isZeroOrUnset() || range > Effect::Target)
            return nullptr;
        const auto* enchantment = resolveOblivionScrollEnchantment(store, book);
        if (!enchantment || std::ranges::none_of(enchantment->mEffects,
                [range](const auto& effect) { return effect.mRange == range; }))
            return nullptr;
        // A scroll can affect the caster and either a contact or a projectile.
        // Resolve every entry before admission costs an inventory item.
        bool projectile = false;
        for (const auto& effect : enchantment->mEffects)
        {
            if ((effect.mRange != Effect::Self && effect.mRange != range)
                || (effect.mRange == Effect::Self && effect.mArea)
                || (!ESM4::supportsTimedMagic(effect) && !ESM4::isInstantEquipmentDamage(effect)))
                return nullptr;
            // Absorb needs a second actor. Never reward a self application.
            if (ESM4::isAbsorbMagic(effect.mId) && effect.mRange != Effect::Touch)
                return nullptr;
            if (effect.mId == ESM::fourCC("TELE")
                && (effect.mRange != Effect::Target || effect.mArea || !effect.mDuration))
                return nullptr;
            // These two use separate saved timers.
            switch (effect.mId)
            {
                case ESM::fourCC("CHML"):
                case ESM::fourCC("FRSH"): return nullptr;
            }
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            const auto required = effect.mRange == Effect::Target ? ESM4::EffectProfile::AllowTarget
                : effect.mRange == Effect::Touch ? ESM4::EffectProfile::AllowTouch : ESM4::EffectProfile::AllowSelf;
            if (!definition || !definition->mData || !(definition->mData->mFlags & required)
                || (!effect.mMagnitude && !(definition->mData->mFlags & ESM4::EffectProfile::NoMagnitude)))
                return nullptr;
            if (!projectile && requiresMagicProjectile(effect))
                projectile = resolveUtilityProjectile(*definition, effect, ESM4::AV::ResistMagic).has_value();
        }
        return projectile || std::ranges::none_of(enchantment->mEffects, requiresMagicProjectile) ? enchantment : nullptr;
    }

    const ESM4::SpellEffect* resolveOblivionScriptedScroll(const ESMStore& store, const ESM4::Book& book)
    {
        const auto* enchantment = resolveSingleScrollEnchantment(store, book);
        if (!enchantment)
            return nullptr;
        const auto& effect = enchantment->mEffects.front();
        if (effect.mId != ESM::fourCC("SEFF") || effect.mRange != ESM4::SpellEffect::Self || effect.mDuration
            || effect.mArea || !effect.mScriptEffect || effect.mScriptEffect->mScript.isNull())
            return nullptr;
        const auto* script = store.search<ESM4::Script>(effect.mScriptEffect->mScript);
        if (!script || (script->mFlags & ESM4::Rec_Deleted) || !script->mScript.hasHeader
            || script->mScript.scriptHeader.type != 0x100 || script->mScript.scriptSource.empty())
            return nullptr;
        return &effect;
    }

    bool supportsOblivionSelfScroll(const ESMStore& store, const ESM4::Book& book)
    {
        if (supportsOblivionFrostShell(store, book) || resolveOblivionScrollChameleon(store, book)
            || resolveOblivionTimedScroll(store, book) || resolveOblivionScriptedScroll(store, book))
            return true;
        const auto key = store.get<ESM4::Book>().findFormKey(ESM::RefId(book.mId));
        return key && (supportsPlayerBoundSpell(store, *key) || resolvePlayerSummon(store, *key));
    }

    bool supportsOblivionScrollCast(const ESMStore& store, const ESM4::Book& book)
    {
        return resolveOblivionScrollProjectile(store, book) || supportsOblivionSelfScroll(store, book)
            || resolveOblivionTouchMagickaDamageScroll(store, book)
            || resolveDeliveredScroll(store, book, ESM4::SpellEffect::Touch)
            || resolveDeliveredScroll(store, book, ESM4::SpellEffect::Target);
    }

    std::string describeOblivionScroll(MWBase::World& world, const ConstPtr& item)
    {
        const auto& store = world.getStore();
        const auto* book = store.get<ESM4::Book>().search(item.getCellRef().getRefId());
        const auto* enchantment = book ? resolveOblivionScrollEnchantment(store, *book) : nullptr;
        if (!enchantment)
            return {};

        // Filter on the installed effect names. The magic and inventory
        // popups format the complete effects with their own XML labels.
        std::string result;
        for (const auto& effect : enchantment->mEffects)
        {
            const auto* definition = ingredientEffectDefinition(store, effect.mId);
            const auto* name = effect.mScriptEffect && effect.mScriptEffect->mName
                ? &*effect.mScriptEffect->mName : definition ? &definition->mFullName : nullptr;
            if (!name || name->empty())
                continue;
            if (!result.empty())
                result += '\n';
            result += *name;
        }
        return result;
    }

    void restoreOblivionScrollSelection(
        const ESMStore& store, const InventoryStore& loaded, InventoryStore& replacement)
    {
        // PLAY stores the selected enchantment as an index. T4ST rebuilds
        // inventory from native stacks, which may be in a different order.
        // Bind a fresh iterator only if the same scroll survived that rebuild.
        const auto selected = loaded.getSelectedEnchantItem();
        if (selected == loaded.end())
            return;
        const auto& source = selected->getCellRef();
        const auto* book = store.get<ESM4::Book>().search(source.getRefId());
        if (!book || !resolveOblivionScrollEnchantment(store, *book) || source.getNativeBoundSource())
            return;
        const auto matches = [&](const CellRef& ref) {
            return ref.getRefId() == source.getRefId() && ref.getOwner() == source.getOwner()
                && ref.getFaction() == source.getFaction() && ref.getFactionRank() == source.getFactionRank()
                && ref.getCount() > 0 && !ref.getNativeBoundSource();
        };
        std::size_t preceding = 0;
        for (auto it = loaded.begin(); it != loaded.end() && it != selected; ++it)
            if (matches(it->getCellRef()))
                ++preceding;
        for (auto it = replacement.begin(); it != replacement.end(); ++it)
        {
            if (!matches(it->getCellRef()))
                continue;
            if (preceding == 0)
            {
                replacement.setSelectedEnchantItem(it);
                return;
            }
            --preceding;
        }
    }

    bool selectOblivionScroll(MWBase::World& world, const Ptr& item, const Ptr& actor)
    {
        if (actor.isEmpty() || actor != world.getPlayerPtr() || item.isEmpty()
            || item.getCellRef().getCount() < 1 || item.getCellRef().getNativeBoundSource()) return false;
        auto& inventory = actor.getClass().getInventoryStore(actor);
        if (item.getContainerStore() != &inventory) return false;
        const auto* book = world.getStore().get<ESM4::Book>().search(item.getCellRef().getRefId());
        const auto key = world.getStore().get<ESM4::Book>().findFormKey(item.getCellRef().getRefId());
        if (!book || !key || !resolveOblivionScrollEnchantment(world.getStore(), *book)) return false;
        for (auto it = inventory.begin(); it != inventory.end(); ++it)
            if (*it == item)
            {
                MWBase::Environment::get().getWindowManager()->setSelectedEnchantItem(item);
                inventory.setSelectedEnchantItem(it);
                Log(Debug::Info) << "M16 native scroll selected: book="
                    << key->serialize();
                return true;
            }
        return false;
    }
}

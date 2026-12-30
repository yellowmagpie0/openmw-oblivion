#include "visualabilities.hpp"

#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadscpt.hpp>
#include <games/oblivion/state/runtimestate.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <games/oblivion/obscript/parser.hpp>

#include <stdexcept>

namespace MWWorld
{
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
            if (!script || script->mBlocks.size() != 2
                || Misc::StringUtils::ciEqual(script->mBlocks.front().mEvent, script->mBlocks.back().mEvent))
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
            // Some shipped abilities comment out both shader calls. The parsed
            // start and finish events then have no effect on combat or rendering.
            if (script->mBlocks.front().mBody.empty() && script->mBlocks.back().mBody.empty())
                return true;
            return start && start == finish
                && ((!startAlpha && !finishAlpha) || (startAlpha && finishAlpha == 1));
        }
    }

    std::optional<OblivionVisualAbility> resolveOblivionLoopingVisualAbility(
        const ESMStore& store, const ESM4::Spell& spell)
    {
        if ((spell.mFlags & ESM4::Rec_Deleted) || !spell.mData || spell.mData->mType != ESM4::SpellData::Ability)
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
            if (!spell || (spell->mFlags & ESM4::Rec_Deleted) || !spell->mData || spell->mData->mType != ESM4::SpellData::Ability)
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

    const VisualAbilityRules& scriptedVisualAbilities()
    {
        static const VisualAbilityRules rules{isVisualOnlyCreatureAbility, resolveOblivionReferenceVisualAbility,
            resolveOblivionVisualAbility};
        return rules;
    }
}

#include <components/esm4/actorvalueids.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "brewing.hpp"
#include "spellrules.hpp"
#include <games/oblivion/ui/effecttext.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwmechanics/brewingrules.hpp>
#include "oblivioncombat.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm3/loadappa.hpp>
#include <components/esm3/loadmgef.hpp>
#include <components/esm4/alchemy.hpp>
#include <components/esm4/loadingr.hpp>

namespace Oblivion
{
    namespace
    {
        using MWMechanics::Alchemy;
        using MWMechanics::Recipe;

        const Recipe* match(const MWWorld::Ptr& actor, const Alchemy::TToolsContainer& tools,
            const Alchemy::TIngredientsContainer& ingredients, int count)
        {
            auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
            auto* combat = world ? MWMechanics::combatService(*world) : nullptr;
            if (!combat || actor != world->getPlayerPtr() || count != 2
                || tools.size() != 4 || tools[ESM::Apparatus::MortarPestle].isEmpty())
                return nullptr;
            for (size_t i = 0; i < tools.size(); ++i)
                if (i != ESM::Apparatus::MortarPestle && !tools[i].isEmpty())
                    return nullptr;
            const auto* mortar = tools[ESM::Apparatus::MortarPestle].get<ESM::Apparatus>()->mBase;
            if (!ESM4::NoviceAlchemyPoison::supports(combat->getPlayerValue(ESM4::AV::Alchemy),
                    combat->getPlayerValue(ESM4::AV::Intelligence), combat->getPlayerValue(ESM4::AV::Luck),
                    mortar->mData.mQuality))
                return nullptr;
            for (const auto& item : ingredients)
            {
                if (item.isEmpty()) continue;
                const auto* ingredient = world->getStore().get<ESM4::Ingredient>().search(item.getCellRef().getRefId());
                if (!ingredient || item.getCellRef().getCount() < 1 || ingredient->mEffects.empty()) return nullptr;
                const auto& effect = ingredient->mEffects.front();
                if (effect.mId != ESM::fourCC("DGHE") || effect.mActorValue != ESM4::AV::Health || effect.mScriptEffect)
                    return nullptr;
            }

            static const Recipe poison = [] {
                Recipe result{};
                auto& effect = result.mEffect;
                effect.mEffectID = ESM::MagicEffect::DamageHealth;
                effect.mDuration = ESM4::NoviceAlchemyPoison::Duration;
                effect.mMagnMin = effect.mMagnMax = ESM4::NoviceAlchemyPoison::Magnitude;
                result.mValue = ESM4::NoviceAlchemyPoison::Value;
                result.mDescribe = [](const ESM::ENAMstruct& recipe, bool detailed) {
                    // Recipes are static. Their text belongs to the currently loaded master and its overrides.
                    auto& game = *MWBase::Environment::get().getWorld();
                    const auto& store = game.getStore();
                    constexpr auto code = ESM::fourCC("DGHE");
                    const auto* definition = MWWorld::SpellRules::ingredientEffectDefinition(store, code);
                    if (!definition)
                        return std::string();
                    if (!detailed)
                        return definition->mFullName;
                    ESM4::SpellEffect damage;
                    damage.mId = code;
                    damage.mActorValue = ESM4::AV::Health;
                    damage.mMagnitude = recipe.mMagnMin;
                    damage.mDuration = recipe.mDuration;
                    return Ui::effectLabels(game)->describe(store, *definition, damage, false);
                };
                result.mConfigure = [](ESM::Potion& potion) {
                    potion.mData.mFlags = ESM::Potion::OblivionPoison;
                    potion.mModel = "Clutter/Potions/PotionPoison.nif";
                    potion.mIcon = "Clutter/Potions/IconPotionPoison01.dds";
                };
                return result;
            }();
            return &poison;
        }

        std::string message(Alchemy::Result result)
        {
            switch (result)
            {
                case MWMechanics::Alchemy::Result_Success:
                    return "#{Interface:PotionCreated}";
                case MWMechanics::Alchemy::Result_NoName:
                    return "#{Interface:NamePotion}";
                case MWMechanics::Alchemy::Result_NoMortarAndPestle:
                    return "#{sNoMortor}";
                case MWMechanics::Alchemy::Result_LessThanTwoIngredients:
                    return "#{Interface:AddIngredient}";
                case MWMechanics::Alchemy::Result_NoEffects:
                case MWMechanics::Alchemy::Result_RandomFailure:
                    return "#{Interface:AlchemyEffects}: #{Interface:None}";
            }
            return {};
        }
    }

    const MWMechanics::BrewingRules& brewingRules()
    {
        static constexpr MWMechanics::BrewingRules rules{
            match,
            [] {
                auto& world = dynamic_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                MWWorld::Game::usePlayerSkill(world, ESM4::AV::Alchemy, 0);
            },
            [](size_t index) { return index == 0; },
            message,
        };
        return rules;
    }
}

#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "windows.hpp"
#include "../mechanics/oblivioncombatmagic.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/presentationrules.hpp>
#include <apps/openmw/mwgui/spellmodel.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/misc/utf8stream.hpp>

#include <cmath>
#include <map>
#include <sstream>

namespace Oblivion
{
    namespace
    {
        using MWGui::Spell;

        void list(MWBase::World& world, const MWWorld::Ptr& actor, const std::string& query, std::vector<Spell>& out)
        {
            const auto* native = dynamic_cast<const MWWorld::World*>(&world);
            if (!native || actor != world.getPlayerPtr()) return;
            const auto& store = world.getStore();
            const auto filter = Utf8Stream::lowerCaseUtf8(query);
            for (const auto& key : MWWorld::Game::getPlayerKnownSpells(*native))
            {
                const auto* spell = store.get<ESM4::Spell>().search(key);
                if (!spell || !spell->mData || (spell->mData->mType != ESM4::SpellData::Spell
                        && spell->mData->mType != ESM4::SpellData::Power && spell->mData->mType != ESM4::SpellData::LesserPower)) continue;
                const auto presentation = MWWorld::describeOblivionPlayerSpell(world, *spell);
                if (Utf8Stream::lowerCaseUtf8(spell->mFullName + " " + presentation.mDescription).find(filter)
                    == std::string::npos) continue;
                Spell entry;
                entry.mNative = true;
                entry.mNativeDescription = presentation.mDescription;
                entry.mName = spell->mFullName;
                entry.mId = ESM::RefId(spell->mId);
                entry.mType = spell->mData->mType == ESM4::SpellData::Spell ? Spell::Type_Spell : Spell::Type_Power;
                if (presentation.mCost)
                {
                    std::ostringstream cost;
                    cost << std::floor(*presentation.mCost);
                    entry.mCostColumn = cost.str();
                }
                entry.mSelected = MWBase::Environment::get().getWindowManager()->getSelectedSpell() == entry.mId;
                entry.mActive = true;
                entry.mCount = 1;
                out.push_back(std::move(entry));
            }
            auto& inventory = actor.getClass().getInventoryStore(actor);
            for (auto it = inventory.begin(); it != inventory.end(); ++it)
            {
                const auto* book = store.get<ESM4::Book>().search(it->getCellRef().getRefId());
                if (!book) continue;
                const auto description = MWWorld::describeOblivionScroll(world, *it);
                if (description.empty()) continue;
                const auto projectile = MWWorld::resolveOblivionScrollProjectile(store, *book);
                const bool frostShell = MWWorld::supportsOblivionFrostShell(store, *book);
                const auto name = std::string(it->getClass().getName(*it));
                if (Utf8Stream::lowerCaseUtf8(name + " " + description).find(filter) == std::string::npos) continue;
                Spell entry;
                entry.mNative = true;
                entry.mNativeDescription = description;
                entry.mType = Spell::Type_EnchantedItem;
                entry.mItem = *it;
                entry.mId = it->getCellRef().getRefId();
                entry.mName = name;
                entry.mCount = it->getCellRef().getCount();
                entry.mSelected = inventory.getSelectedEnchantItem() == it;
                if (frostShell || (projectile && projectile->mEffectCode == ESM::fourCC("CHRM")))
                    entry.mCostColumn = "0";
                else if (const auto* enchantment = store.get<ESM4::Enchantment>().search(book->mEnchantment);
                    enchantment && enchantment->mData)
                    entry.mCostColumn = std::to_string(enchantment->mData->mCost);
                out.push_back(std::move(entry));
            }
        }

        MWGui::SpellDisplay display(MWBase::World& world, const ESM::RefId& id)
        {
            const auto* spell = world.getStore().get<ESM4::Spell>().find(id);
            auto result = MWWorld::describeOblivionPlayerSpell(world, *spell);
            return { spell->mFullName, std::move(result.mDescription), std::move(result.mIcon) };
        }

        std::vector<MWGui::ActiveIcon> active(MWBase::World& base)
        {
            std::vector<MWGui::ActiveIcon> result;
            auto* world = dynamic_cast<MWWorld::World*>(&base);
            const auto showNativeSpell = [&](const ESM::FormKey& key, std::optional<float> remaining) {
                if (const auto* spell = base.getStore().search<ESM4::Spell>(key))
                    result.push_back({ ESM::RefId(spell->mId), spell->mFullName, remaining });
            };
            if (const auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr)
                for (const auto& key : scripts->playerScriptedAbilities())
                    showNativeSpell(key, {});
            if (const auto* combat = world ? MWMechanics::combatService(*world) : nullptr)
                if (const auto* values = combat->findActorValues(ESM::FormKey::dynamic("player", 1)))
                {
                    std::map<ESM::FormKey, float> timers;
                    for (const auto& effect : values->mFortifyEffects)
                    {
                        float& remaining = timers[effect.mSpell];
                        remaining = std::max(remaining, effect.mRemaining);
                    }
                    for (const auto& [key, remaining] : timers)
                        showNativeSpell(key, remaining);
                }

            return result;
        }

        float healthBarTime(const MWBase::World& world)
        {
            for (const auto& setting : world.getStore().get<ESM4::GameSetting>())
                if (Misc::StringUtils::ciEqual(setting.mEditorId, "fEnemyHealthBarTimer"))
                {
                    if (const auto* value = std::get_if<float>(&setting.mData))
                        return *value;
                    break;
                }
            return 2.5f;
        }
    }

    const MWGui::PresentationRules& presentationRules()
    {
        static constexpr MWGui::PresentationRules rules{
            .mList = list,
            .mDisplay = display,
            .mActive = active,
            .mHealthBarTime = healthBarTime,
            .mFade = false,
            .mShowClassPortrait = false,
            .mAllowSpellRemoval = false, // The list contains inherent character grants.
            .mCastChance = 100,
        };
        return rules;
    }
}

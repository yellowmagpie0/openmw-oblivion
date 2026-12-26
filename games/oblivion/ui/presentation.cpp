#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "windows.hpp"
#include "itemdetails.hpp"
#include <games/oblivion/rules/sociallimits.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwgui/menuview.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <components/esm4/furnituremarkers.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadappa.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadfurn.hpp>
#include <components/esm4/loadweap.hpp>
#include <format>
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
    std::optional<Ui::ItemDetails> Ui::itemDetails(const MWBase::World& world, const MWWorld::Ptr& ptr)
    {
        using Services = MWWorld::OblivionProfileServices;
        const auto& store = world.getStore();
        const auto& ref = ptr.getCellRef();
        const auto id = Services::nativeItemId(store, ref.getRefId());
        const auto definition = Services::itemDefinition(store, id, dynamic_cast<const MWWorld::World*>(&world));
        if (!definition)
            return std::nullopt;
        ItemDetails result{};
        result.mType = definition->mType;
        result.mValue = definition->mValue;
        result.mWeight = definition->mQuestItem ? 0 : definition->mWeight;
        if (const float maximum = definition->mMaxCondition; maximum > 0)
            result.mCondition = std::lround(100 * ref.getItemCondition(maximum) / maximum);
        if (const auto* weapon = store.get<ESM4::Weapon>().search(id))
            result.mDamage = weapon->mData.damage;
        if (const auto* ammo = store.get<ESM4::Ammunition>().search(id))
            result.mDamage = std::lround(ammo->mData.mDamage);
        if (const auto* armor = store.get<ESM4::Armor>().search(id))
            result.mArmor = armor->mData.armor / 100;
        if (const auto* apparatus = store.get<ESM4::Apparatus>().search(id))
            result.mQuality = apparatus->mData.quality;
        return result;
    }

    namespace
    {
        using MWGui::Spell;

        // One-based columns of all_small_activate_icons.dds.
        enum ActivationIcon
        {
            Take = 1, Search = 2, Sit = 3, Activate = 4, Sleep = 5, Read = 6, Talk = 7, Open = 8, Ride = 9
        };

        int target(MWBase::World& world, MWGui::MenuView& view, const MWWorld::Ptr& ptr)
        {
            const auto& cls = ptr.getClass();
            if (!cls.hasToolTip(ptr))
                return 0;

            const auto& ref = ptr.getCellRef();
            std::string name(cls.getName(ptr));
            if (name.empty())
                return 0;
            if (const auto count = ref.getCount(); count > 1)
                name += std::format(" ({})", count);
            view.set("hudinfo_name", "string", std::move(name));

            std::string destination;
            if (cls.isDoor() && ref.getTeleport() && !ref.getDestCell().empty())
                if (auto* cell = MWBase::Environment::get().getWorldModel()->findCell(ref.getDestCell(), false))
                    destination = world.getCellName(cell);
            view.set("hudinfo_dest", "visible", destination.empty() ? 1 : 2);
            view.set("hudinfo_dest", "string", std::move(destination));

            const auto field = [&](std::string_view tile, std::string text) {
                view.set(tile, "user1", text.empty() ? -1 : 0);
                view.set(tile, "string", std::move(text));
            };
            std::string lock;
            if (ref.isLocked())
            {
                const int level = std::max(ref.getLockLevel(), 0);
                lock = std::to_string(level);
                if (level >= ESM4::KeyOnlyLockLevel)
                    lock = MWBase::Environment::get().getWindowManager()->getGameSettingString(
                        "sLockLevelNameImpossible", lock);
            }
            field("hudinfo_lock_text", std::move(lock));

            const auto item = cls.isItem(ptr) ? Ui::itemDetails(world, ptr) : std::nullopt;
            field("hudinfo_value_text", item ? std::to_string(item->mValue) : "");
            field("hudinfo_weight_text", item ? std::format("{:.3g}", item->mWeight) : "");
            field("hudinfo_health_text", item && item->mCondition ? std::to_string(*item->mCondition) : "");
            field("hudinfo_damage_text", item && item->mDamage ? std::to_string(*item->mDamage) : "");
            field("hudinfo_armor_text", item && item->mArmor ? std::to_string(*item->mArmor) : "");
            field("hudinfo_quality_text", item && item->mQuality ? std::format("{:.3g}", *item->mQuality) : "");

            if (cls.isActor())
                return cls.getCreatureStats(ptr).isDead() ? Search : Talk;
            if (cls.isDoor())
                return Open;
            if (ptr.getType() == ESM::REC_FURN4)
                return ptr.get<ESM4::Furniture>()->mBase->mActiveMarkerFlags & ESM4::FurnitureMarker::Bed ? Sleep : Sit;
            if (ptr.getType() == ESM::REC_CONT4 || ptr.getType() == ESM::REC_FLOR4)
                return Search;
            if (ptr.getType() == ESM::REC_BOOK4 || ptr.getType() == ESM::REC_BOOK)
                return Read;
            return cls.isItem(ptr) ? Take : Activate;
        }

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
            .mTarget = target,
        };
        return rules;
    }
}

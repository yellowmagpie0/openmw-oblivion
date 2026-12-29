#include <games/oblivion/world/magicaltar.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm3/loadench.hpp>
#include <components/esm3/loadmgef.hpp>
#include <apps/openmw/mwmechanics/activespells.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "windows.hpp"
#include "effectpopup.hpp"
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadingr.hpp>
#include "itemdetails.hpp"
#include "itemratings.hpp"
#include <games/oblivion/rules/combatsettings.hpp>
#include "characterdata.hpp"
#include "controllericon.hpp"
#include "playerstatistics.hpp"
#include "recordlabels.hpp"
#include "preferences.hpp"
#include "locktext.hpp"
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <apps/openmw/mwgui/menuview.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/worldmodel.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <components/esm4/furnituremarkers.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadappa.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadfurn.hpp>
#include <components/esm4/loadweap.hpp>
#include <format>
#include "../mechanics/oblivioncombatmagic.hpp"
#include "../mechanics/spellrules.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/inputmanager.hpp>
#include <apps/openmw/mwinput/actions.hpp>
#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwgui/presentationrules.hpp>
#include <apps/openmw/mwgui/spellmodel.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <games/oblivion/scene/oblivionnpcanimation.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/weapontype.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadspel.hpp>
#include <components/misc/utf8stream.hpp>

#include "activeeffects.hpp"
#include "liveeffects.hpp"

#include <cmath>
#include <limits>
#include <map>
#include <set>
#include <span>
#include <sstream>

namespace Oblivion
{
    std::optional<Ui::ItemRatings> Ui::playerItemRatings(const MWBase::World& world)
    {
        const auto* game = dynamic_cast<const MWWorld::World*>(&world);
        const auto* combat = game ? MWMechanics::combatService(*game) : nullptr;
        if (!combat)
            return std::nullopt;
        const auto& records = world.getStore().get<ESM4::GameSetting>();
        std::vector<const ESM4::GameSetting*> settings;
        std::set<ESM::FormId> seen;
        for (const auto& record : records)
            if (seen.insert(record.mId).second)
                settings.push_back(records.search(record.mId));
        const auto av = [combat](ESM4::AV::Id id) { return combat->getPlayerIntegerValue(id); };
        return ItemRatings{ ESM4::buildPhysicalCombatSettings(settings), ESM4::buildArmorRatingSettings(settings),
            av(ESM4::AV::Strength), av(ESM4::AV::Agility), av(ESM4::AV::Luck), av(ESM4::AV::Blade),
            av(ESM4::AV::Blunt), av(ESM4::AV::Marksman), av(ESM4::AV::HeavyArmor), av(ESM4::AV::LightArmor) };
    }

    std::optional<Ui::ItemDetails> Ui::itemDetails(
        const MWBase::World& world, const MWWorld::Ptr& ptr, const ItemRatings* ratings)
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
        result.mValue = MWWorld::oblivionItemValue(store, ref.getRefId(), definition->mValue);
        result.mWeight = definition->mQuestItem ? 0 : definition->mWeight;
        float condition = 1.f;
        if (const float maximum = definition->mMaxCondition; maximum > 0)
        {
            condition = ref.getItemCondition(maximum) / maximum;
            result.mCondition = std::lround(100 * condition);
        }
        const auto* weapon = store.get<ESM4::Weapon>().search(id);
        const auto* ammo = store.get<ESM4::Ammunition>().search(id);
        const auto* armor = store.get<ESM4::Armor>().search(id);
        const auto local = !ratings && (weapon || ammo || armor) ? playerItemRatings(world) : std::nullopt;
        if (local)
            ratings = &*local;
        if (ratings)
        {
            if (weapon)
                result.mDamage = ratings->damage(weapon->mData.type, weapon->mData.damage, condition);
            else if (ammo && ammo->mData.mDamage >= 0 && ammo->mData.mDamage <= std::numeric_limits<std::uint16_t>::max())
                result.mDamage = ratings->damage(ESM4::WeaponType::Bow, static_cast<std::uint16_t>(ammo->mData.mDamage), 1.f);
            else if (armor)
                result.mArmor = ratings->armor((armor->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor) != 0,
                    armor->mData.armor, condition);
        }
        if (const auto* apparatus = store.get<ESM4::Apparatus>().search(id))
            result.mQuality = apparatus->mData.quality;
        return result;
    }

    Ui::ItemStatus Ui::itemStatus(const MWBase::World& world, const MWWorld::ConstPtr& item, bool broken, bool carried)
    {
        const auto& store = world.getStore();
        const auto& ref = item.getCellRef();
        const auto& id = ref.getRefId();
        const auto native = MWWorld::OblivionProfileServices::nativeItemId(store, id);
        const auto enchanted = [](const auto* record) {
            return record && !record->mEnchantment.isZeroOrUnset();
        };
        // The number in icon_image_set_N.dds is the combination of all four states.
        int flags = broken ? 8 : 0;
        if (!ref.getNativeWeaponPoison().isNull())
            flags |= 4;
        if (!item.getClass().getEnchantment(item).empty() || enchanted(store.get<ESM4::Weapon>().search(native))
            || enchanted(store.get<ESM4::Armor>().search(native)) || enchanted(store.get<ESM4::Clothing>().search(native))
            || enchanted(store.get<ESM4::Ammunition>().search(native)))
            flags |= 2;
        if (carried)
            if (const auto* nativeWorld = dynamic_cast<const MWWorld::World*>(&world);
                nativeWorld && MWWorld::oblivionItemIsStolen(*nativeWorld, item))
                flags |= 1;
        switch (flags)
        {
            case 0: return {};
            case 1: return { flags, "menus/icons/icon_small_item_pickup.dds" };
            case 2: return { flags, "menus/icons/icon_enchanted_item.dds" };
            case 4: return { flags, "menus/icons/icon_poisoned_weapon.dds" };
            case 8: return { flags, "menus/icons/icon_broken_item.dds" };
            default: return { flags, std::format("menus/icons/icon_image_set_{}.dds", flags) };
        }
    }

    namespace
    {
        using MWGui::Spell;

        void status(MWBase::World& world, MWGui::MenuView& view)
        {
            const auto player = world.getPlayerPtr();
            const auto& store = world.getStore();
            const auto& stats = player.getClass().getNpcStats(player);
            const auto* threshold = store.get<ESM::GameSetting>().search("iLevelUpTotal");
            view.set("hudmain_levelup_icon", "visible",
                threshold && stats.getLevelProgress() >= threshold->mValue.getInteger() ? 2 : 1);
            const auto& inventory = player.getClass().getInventoryStore(player);
            const auto right = inventory.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
            Ui::ItemStatus badge;
            int count = 0;
            if (right != inventory.end())
            {
                const auto id = MWWorld::OblivionProfileServices::nativeItemId(store, right->getCellRef().getRefId());
                if (const auto* weapon = store.get<ESM4::Weapon>().search(id))
                {
                    badge = Ui::itemStatus(world, *right, right->getClass().getItemHealth(*right) <= 0, true);
                    if (weapon->mData.type == ESM4::WeaponType::Bow)
                    {
                        const auto ammo = inventory.getSlot(MWWorld::InventoryStore::Slot_Ammunition);
                        if (ammo != inventory.end())
                            count = ammo->getCellRef().getCount();
                    }
                }
            }
            view.set("hudmain_weapon_icon", "user0", badge.mFlags);
            view.set("hudmain_weapon_icon", "user1", std::move(badge.mIcon));
            view.set("hudmain_weapon_icon", "user3", count);
        }

        // One-based columns of all_small_activate_icons.dds.
        enum ActivationIcon
        {
            NoAction = 0,
            Take = 1, Search = 2, Sit = 3, Activate = 4, Sleep = 5, Read = 6, Talk = 7, Open = 8, Ride = 9
        };

        bool horse(MWBase::World& world, const MWWorld::Ptr& actor)
        {
            if (actor.getType() != ESM::REC_CREA4)
                return false;
            auto* native = dynamic_cast<MWWorld::World*>(&world);
            const auto* ai = native ? MWMechanics::packageService(*native) : nullptr;
            return ai && ai->isHorse(actor);
        }

        bool fightingPlayer(MWBase::World& base, const MWWorld::Ptr& actor)
        {
            auto* world = dynamic_cast<MWWorld::World*>(&base);
            return world && MWWorld::Game::isInCombatWith(*world, actor, world->getPlayerPtr()).value_or(false);
        }

        bool useIsCrime(MWBase::World& base, const MWWorld::Ptr& ptr)
        {
            auto* world = dynamic_cast<MWWorld::World*>(&base);
            if (!world || ptr.isEmpty())
                return false;
            const auto& cls = ptr.getClass();
            const auto player = world->getPlayerPtr();
            if (cls.isActor())
            {
                if (cls.getCreatureStats(ptr).isDead())
                    return false;
                if (horse(base, ptr))
                    return MWWorld::oblivionTakingIsTheft(*world, ptr);
                return ptr.getType() == ESM::REC_NPC_4 && !player.isEmpty()
                    && player.getClass().getCreatureStats(player).getStance(MWMechanics::CreatureStats::Stance_Sneak)
                    && !world->isSwimming(player) && !fightingPlayer(base, ptr);
            }
            if (cls.isDoor())
                return ptr.getCellRef().isLocked() && !ptr.getCellRef().getOwner().empty()
                    && !MWWorld::oblivionPlayerHasDoorOwnershipClaim(*world, ptr, player);
            if (ptr.getType() == ESM::REC_FURN4)
                return (ptr.get<ESM4::Furniture>()->mBase->mActiveMarkerFlags & ESM4::FurnitureMarker::Bed)
                    && MWWorld::oblivionTakingIsTheft(*world, ptr);
            return (cls.isItem(ptr) || ptr.getType() == ESM::REC_CONT4)
                && MWWorld::oblivionTakingIsTheft(*world, ptr);
        }

        std::string activationText(MWBase::World& world, const MWGui::MenuView& view, const MWWorld::Ptr& ptr,
            ActivationIcon icon)
        {
            const Ui::RecordLabels labels{world.getStore()};
            switch (icon)
            {
                case NoAction:
                    return {};
                case Activate:
                    return view.string("_activate");
                case Talk:
                    return labels.topic(0x2c57a, "Talk");
                case Take:
                    if (ptr.getClass().isActor())
                        return labels.topic(0xe3);
                    if (useIsCrime(world, ptr))
                        return labels.topic(0xdf);
                    return view.string("_take");
                case Search:
                    return labels.topic(0x2797d, "Search");
                case Open:
                    if (const auto* effect = labels.record<ESM4::EffectSetting>(0x1886))
                        return effect->mFullName;
                    return {};
                case Sit:
                    return labels.topic(0x98166, "Sit");
                case Sleep:
                    return labels.topic(0x79091, "Sleep");
                case Read:
                    return labels.book(0x81f8d, "Read");
                case Ride:
                    return labels.book(0x6b5ce, "Ride");
            }
            return {};
        }

        ActivationIcon activationIcon(MWBase::World& world, const MWWorld::Ptr& ptr)
        {
            const auto& cls = ptr.getClass();
            if (cls.isActor())
            {
                if (cls.getCreatureStats(ptr).isDead())
                    return Search;
                if (horse(world, ptr))
                    return Ride;
                if (ptr.getType() == ESM::REC_CREA4 || fightingPlayer(world, ptr)
                    || cls.getCreatureStats(ptr).getKnockedDown())
                    return NoAction;
                // Pickpocket shares the theft hand. Talk would tint the
                // speech icon instead, even when the action label changed.
                return useIsCrime(world, ptr) ? Take : Talk;
            }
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

        MWGui::HudTarget target(MWBase::World& world, MWGui::MenuView& view, const MWWorld::Ptr& ptr)
        {
            if (const auto* game = dynamic_cast<const MWWorld::World*>(&world);
                game && MWRender::OblivionNpcAnimation::vampireFeedProgress(*game))
                return {};
            const auto& cls = ptr.getClass();
            if (!cls.hasToolTip(ptr))
                return {};

            const auto& ref = ptr.getCellRef();
            std::string name(cls.getName(ptr));
            if (name.empty())
                return {};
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
            field("hudinfo_lock_text", ref.isLocked() ? Ui::lockLabel(world.getStore(), ref.getLockLevel()) : "");

            const auto item = cls.isItem(ptr) ? Ui::itemDetails(world, ptr) : std::nullopt;
            field("hudinfo_value_text", item ? std::to_string(item->mValue) : "");
            field("hudinfo_weight_text", item ? Ui::itemWeight(item->mWeight) : "");
            field("hudinfo_health_text", item && item->mCondition ? std::to_string(*item->mCondition) : "");
            field("hudinfo_damage_text", item && item->mDamage ? std::to_string(*item->mDamage) : "");
            field("hudinfo_armor_text", item && item->mArmor ? std::to_string(*item->mArmor) : "");
            field("hudinfo_quality_text", item && item->mQuality ? std::format("{:.3g}", *item->mQuality) : "");

            const auto icon = activationIcon(world, ptr);
            const auto input = MWBase::Environment::get().getInputManager();
            const int button = icon != NoAction && input->joystickLastUsed()
                ? Ui::controllerIcon(input->getActionControllerBindingName(MWInput::A_Activate)) : -1;
            view.set("hudinfomenu", "user2", button >= 0 ? 2 : 1);
            if (button >= 0)
            {
                auto label = activationText(world, view, ptr, icon);
                if (label.empty())
                    label = view.string("_activate");
                view.set("hudinfomenu", "user0", std::move(label));
                view.set("hudinfomenu", "user5", button);
                constexpr auto tile = "hudinfo_action_icon";
                view.set(tile, "cropx", view.number(tile, "_crop_" + std::to_string(button)));
            }
            // A wounded actor can show a health arc even after combat ends.
            // While fighting, keep the name and crosshair without a talk prompt.
            const bool health = cls.isActor() && !cls.getCreatureStats(ptr).isDead()
                && cls.getCreatureStats(ptr).getHealth().getRatio() < 1.f;
            return { icon, true, health };
        }

        void list(MWBase::World& world, const MWWorld::Ptr& actor, const std::string& query, std::vector<Spell>& out)
        {
            auto* native = dynamic_cast<MWWorld::World*>(&world);
            if (!native || actor != world.getPlayerPtr()) return;
            const auto& store = world.getStore();
            const auto filter = Utf8Stream::lowerCaseUtf8(query);
            std::optional<ESM4::AltarSettings> settings;
            std::vector<ESM4::MagicDesign> definitions;
            for (const auto& key : MWWorld::Game::getPlayerKnownSpells(*native))
            {
                if (const auto* custom = MWWorld::customSpell(store, key))
                {
                    if (Utf8Stream::lowerCaseUtf8(custom->mName).find(filter) == std::string::npos)
                        continue;
                    if (!settings)
                    {
                        settings = MWWorld::altarSettings(*native);
                        definitions = MWWorld::magicDefinitions(store);
                    }
                    const auto quote = ESM4::designQuote(ESM4::AltarKind::Spell, 0, definitions,
                        Ui::effectsForRecord(store, custom->mId), *settings);
                    if (!quote)
                        continue;
                    Spell entry;
                    entry.mNative = true;
                    entry.mName = custom->mName;
                    entry.mId = custom->mId;
                    entry.mType = Spell::Type_Spell;
                    entry.mCostColumn = std::to_string(quote->mCost);
                    entry.mSelected = MWBase::Environment::get().getWindowManager()->getSelectedSpell() == entry.mId;
                    entry.mActive = true;
                    entry.mCount = 1;
                    out.push_back(std::move(entry));
                    continue;
                }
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
                const auto* enchantment = book ? MWWorld::resolveOblivionScrollEnchantment(store, *book) : nullptr;
                if (!enchantment)
                    continue;
                const auto description = MWWorld::describeOblivionScroll(world, *it);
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
                // The original menu displays ENIT cost (e.g. Flash Bolt
                // shows 52). Releasing the scroll still costs zero magicka.
                entry.mCostColumn = std::to_string(enchantment->mData->mCost);
                out.push_back(std::move(entry));
            }
        }

        MWGui::SpellDisplay display(MWBase::World& world, const ESM::RefId& id)
        {
            const auto& store = world.getStore();
            if (const auto* code = id.getIf<ESM::IndexRefId>(); code && code->getRecordType() == ESM::REC_MGEF4)
                return { {}, {}, Ui::effectIcon(store, code->getValue()) };
            if (const auto* spell = store.get<ESM4::Spell>().search(id))
            {
                auto result = MWWorld::describeOblivionPlayerSpell(world, *spell);
                return { spell->mFullName, std::move(result.mDescription), std::move(result.mIcon) };
            }
            MWGui::SpellDisplay result;
            if (id.is<ESM::GeneratedRefId>())
                if (const auto* spell = store.get<ESM::Spell>().search(id))
                    result.mName = spell->mName;
            if (const auto effects = Ui::effectsForRecord(store, id); !effects.empty())
                result.mIcon = Ui::spellIcon(store, effects);
            return result;
        }

        std::vector<MWGui::ActiveIcon> active(MWBase::World& world)
        {
            const auto sources = Ui::playerEffects(world);
            std::vector<MWGui::ActiveIcon> result;
            for (const auto& source : sources)
                if (source.permanent())
                    result.push_back({ source.mId, source.mName, {} });
            const auto& definitions = world.getStore().get<ESM4::EffectSetting>();
            const auto order = [&](const Ui::LiveEffect& effect) {
                for (const auto& candidate : definitions)
                    if (candidate.mEffectCode == effect.mCode && definitions.search(candidate.mId) == &candidate
                        && !(candidate.mFlags & ESM4::Rec_Deleted))
                        return Ui::activeEffectKey(Ui::effectDisplayFlags(candidate), &candidate,
                            std::abs(effect.mMagnitude), effect.mDuration);
                return std::string{};
            };
            // The archive lays out the oldest clock on the right.
            for (const auto& clock : Ui::effectClocks(sources, order))
            {
                const auto& source = sources[clock.mSource];
                // A granted ability enters the HUD on its first gameplay
                // update. The ingredient's own clock can appear immediately.
                if (clock.mAge == 0)
                {
                    const auto* spell = world.getStore().get<ESM4::Spell>().search(source.mId);
                    if (spell && spell->mData && spell->mData->mType == ESM4::SpellData::Ability)
                        continue;
                }
                result.push_back({ source.mId, source.mName, clock.mTimer.mRemaining, clock.mTimer.mDuration,
                    ESM::RefId::index(ESM::REC_MGEF4, clock.mCode) });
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

    std::vector<Ui::LiveSource> Ui::playerEffects(MWBase::World& base)
    {
        auto* world = dynamic_cast<MWWorld::World*>(&base);
        const auto& store = base.getStore();
        std::vector<LiveSource> result;

        // Resolve each winning record once. Multiple applications retain
        // their own magnitudes and lifetimes, even after using the last item.
        std::map<ESM::FormKey, std::size_t> indices;
        const auto source = [&](const ESM::FormKey& key) -> LiveSource* {
            const auto [it, inserted] = indices.try_emplace(key, result.size());
            if (!inserted)
                return it->second < result.size() ? &result[it->second] : nullptr;
            const auto add = [&](const auto* record) {
                result.push_back({ { ESM::RefId(record->mId), {} }, record->mFullName });
            };
            if (const auto id = MWWorld::OblivionInventory::sharedId(key))
            {
                if (const auto* potion = store.get<ESM::Potion>().search(*id))
                    result.push_back({ { *id, {} }, potion->mName });
                else if (const auto* spell = store.get<ESM::Spell>().search(*id))
                    result.push_back({ { *id, {} }, spell->mName });
                else if (store.get<ESM::Enchantment>().search(*id))
                    result.push_back({ { *id, {} }, {} });
            }
            else if (const auto* spell = store.search<ESM4::Spell>(key))
                add(spell);
            else if (const auto* book = store.search<ESM4::Book>(key))
                add(book);
            else if (const auto* potion = store.search<ESM4::Potion>(key))
                add(potion);
            else if (const auto* ingredient = store.search<ESM4::Ingredient>(key))
                add(ingredient);
            else if (const auto* enchantment = store.search<ESM4::Enchantment>(key))
                add(enchantment);
            if (result.size() != it->second)
                return &result.back();
            it->second = std::numeric_limits<std::size_t>::max();
            return nullptr;
        };

        const auto player = base.getPlayerPtr();
        if (!player.isEmpty())
        {
            auto& inventory = player.getClass().getInventoryStore(player);
            for (int slot = 0; slot < MWWorld::InventoryStore::Slots; ++slot)
            {
                const auto it = inventory.getSlot(slot);
                if (it == inventory.end() || (it->getType() != ESM::REC_ARMO && it->getType() != ESM::REC_CLOT))
                    continue;
                const auto& id = it->getCellRef().getRefId();
                if (!effectsForRecord(store, id).empty())
                    result.push_back({ { id, {} }, it->getClass().getName(*it) });
            }
            // Water Breathing and Invisibility potions can use the
            // shared spell timer. Only project instances that came from
            // an Oblivion bottle and have actually been applied.
            const auto& stats = player.getClass().getCreatureStats(player);
            for (const auto& spell : stats.getActiveSpells())
            {
                const auto& id = spell.getSourceSpellId();
                const auto* potion = store.get<ESM4::Potion>().search(id);
                if (!potion || potion->mEffects.size() != 1)
                    continue;
                const auto& line = potion->mEffects.front();
                for (const auto& effect : spell.getEffects())
                {
                    if (!(effect.mFlags & ESM::ActiveEffect::Flag_Applied) || effect.mTimeLeft <= 0)
                        continue;
                    if ((line.mId == ESM::fourCC("INVI") && effect.mEffectId == ESM::MagicEffect::Invisibility)
                        || (line.mId == ESM::fourCC("WABR") && effect.mEffectId == ESM::MagicEffect::WaterBreathing))
                    {
                        const auto key = store.get<ESM4::Potion>().findFormKey(id);
                        if (auto* entry = key ? source(*key) : nullptr)
                            entry->mEffects.push_back({ line.mId, line.mActorValue, 1, effect.mTimeLeft,
                                effect.mDuration });
                    }
                }
            }
        }

        if (const auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr)
            for (const auto& key : scripts->playerScriptedAbilities())
                source(key);

        // Bound items and summons own their remaining time separately.
        if (const auto* state = world ? MWWorld::activeSnapshot(*world) : nullptr)
        {
            const auto timed = [&](const ESM::FormKey& key, float remaining) {
                if (remaining <= 0)
                    return;
                if (auto* entry = source(key); entry && entry->mEffects.empty())
                    for (const auto& effect : effectsForRecord(store, entry->mId))
                        if (effect.mDuration)
                            entry->mEffects.push_back({ effect.mId, effect.mActorValue,
                                static_cast<float>(effect.mMagnitude), remaining, static_cast<float>(effect.mDuration) });
            };
            if (const auto it = state->mNativeBoundAbilities.find(state->mPlayer.mReference);
                it != state->mNativeBoundAbilities.end())
                for (const auto& ability : it->second)
                    timed(ability.mSpell, static_cast<float>(ability.mRemainingSeconds));
            auto& index = world->runtimeStorage()->mReferenceEffects;
            if (!index)
                index = std::make_unique<MWWorld::OblivionReferenceEffectIndex>();
            for (const auto& key : index->summons(*state))
                if (const auto* ref = MWWorld::Game::findSavedReference(*world, key))
                    if (const auto summon = MWWorld::SpellRules::readAccessionSummon(*ref))
                        timed(summon->mSpell, static_cast<float>(summon->mRemaining));
        }

        const auto* combat = world ? MWMechanics::combatService(*world) : nullptr;
        if (const auto* values = combat ? combat->findActorValues(ESM::FormKey::dynamic("player", 1)) : nullptr)
            visitActorEffects(*values, [&](const ESM::FormKey& key, LiveEffect effect, bool poison = false) {
                auto* entry = source(key);
                if (!entry)
                    return;
                // Older state stores just the time left. Match the live
                // modifier to its own duration, not the longest in the spell.
                if (effect.mRemaining && effect.mDuration <= 0)
                {
                    const auto effects = effectsForRecord(store, entry->mId);
                    const auto found = std::ranges::find_if(effects, [&](const ESM4::SpellEffect& line) {
                        if (!effect.mCode)
                            return line.mId == ESM::fourCC("DGHE") || line.mId == ESM::fourCC("FIDG")
                                || line.mId == ESM::fourCC("FRDG") || line.mId == ESM::fourCC("SHDG");
                        return line.mId == effect.mCode && (!ESM4::AV::isAttribute(effect.mActorValue)
                            || line.mActorValue == effect.mActorValue);
                    });
                    if (found != effects.end())
                    {
                        effect.mCode = found->mId;
                        effect.mDuration = static_cast<float>(found->mDuration);
                    }
                    else if (!effect.mCode)
                        return;
                }
                entry->mPoison = poison;
                entry->mEffects.push_back(effect);
            });
        if (const auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr)
            for (const auto& timer : scripts->playerTimedEffects())
            {
                const auto append = [&](const auto& effects, float duration = 0) {
                    for (const auto& line : effects)
                        if (line.mScriptEffect && line.mScriptEffect->mScript == timer.mScript)
                            if (auto* entry = source(timer.mSource))
                                entry->mEffects.push_back({ line.mId, line.mActorValue, 0,
                                    static_cast<float>(timer.mRemainingSeconds),
                                    duration > 0 ? duration : static_cast<float>(line.mDuration),
                                    &*line.mScriptEffect });
                };
                if (const auto* ingredient = store.search<ESM4::Ingredient>(timer.mSource))
                    append(ingredient->mEffects, MWWorld::OblivionScriptManager::sIngredientSeconds);
                else if (const auto* potion = store.search<ESM4::Potion>(timer.mSource))
                    append(potion->mEffects);
                else if (const auto* spell = store.search<ESM4::Spell>(timer.mSource))
                    append(spell->mEffects);
                else if (const auto* enchantment = store.search<ESM4::Enchantment>(timer.mSource))
                    append(enchantment->mEffects);
            }
        return result;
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
            .mAutosave = Ui::autosaveEnabled,
            .mNearbyPin = "textures/menus/map/world/world_map_marker_green_flag.dds",
            .mDestinationPin = "textures/menus/map/world/world_map_marker_red_flag.dds",
            .mTravelPrompt = [](const MWBase::World& world, std::string_view name) {
                const auto question = Ui::textSetting(world.getStore(), "sTravelQuestion");
                return std::format("{} {}?", question, name);
            },
            .mStatus = status,
            .mUseIsCrime = useIsCrime,
            .mCrimeMessage = [](const MWBase::World& world, int bounty) {
                return Ui::crimeMessage(world.getStore(), bounty);
            },
            .mMapDoors = [](const MWBase::World& world, const MWWorld::CellStore& cell,
                             std::vector<MWBase::World::DoorMarker>& doors) {
                auto& model = *MWBase::Environment::get().getWorldModel();
                for (const auto& door : cell.getReadOnlyEsm4Doors().mList)
                {
                    if (!door.mData.isEnabled() || door.isDeleted() || !door.mRef.getTeleport())
                        continue;
                    const auto id = door.mRef.getDestCell();
                    // Reading a label must not activate or populate the next room.
                    const auto* destination = id.empty() ? nullptr : model.findCell(id, false);
                    if (!destination)
                        continue;
                    const auto name = world.getCellName(destination);
                    const auto& pos = door.mData.getPosition();
                    doors.push_back({ name.empty() ? door.mBase->mFullName : std::string(name),
                        pos.pos[0], pos.pos[1], id });
                }
            },
            .mDoorPin = "textures/menus/map/local/local_map_icon_door_inactive.dds",
        };
        return rules;
    }
}

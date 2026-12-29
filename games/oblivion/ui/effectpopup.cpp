#include "../world/enchanting.hpp"
#include <components/esm4/loadsgst.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm3/loadench.hpp>
#include "effectpopup.hpp"
#include "effectterms.hpp"
#include "tilemenu.hpp"
#include <games/oblivion/world/game.hpp>
#include <components/resource/resourcesystem.hpp>
#include "locktext.hpp"

#include "characterdata.hpp"
#include "recordlabels.hpp"
#include <games/oblivion/rules/crafting.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm4/actorvalueids.hpp>
#include <components/esm4/effectprofiles.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/quickkeyresources.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/ptr.hpp>

#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/maintenance.hpp>
#include <games/oblivion/world/merchantterms.hpp>
#include <games/oblivion/world/oblivioncombatdata.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>

#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/weapontype.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/misc/strings/algorithm.hpp>
#include <components/vfs/manager.hpp>

#include <MyGUI_RenderManager.h>
#include <algorithm>
#include <cmath>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        std::string effectRow(std::size_t index)
        {
            return "magicpop_effect_" + std::to_string(index + 1);
        }

        std::string weaponLabel(const MWWorld::ESMStore& store, std::uint32_t type)
        {
            const RecordLabels records{ store };
            if (type == ESM4::WeaponType::Bow)
                return records.book(0x8dcc8, "bow");
            if (type == ESM4::WeaponType::Staff)
                return records.book(0x44407, "staff");
            if (!ESM4::WeaponType::melee(type))
                return {};
            const auto skill = skillLabel(store, ESM4::WeaponType::meleeSkill(type));
            const auto count = ESM4::WeaponType::oneHanded(type)
                ? records.book(0x26b1d, "one") : records.book(0x93f36, "two");
            const auto hand = records.hint(0x6ab09, "hand");
            if (skill.empty() || hand.empty() || count.empty())
                return skill;
            return std::format("{} - {} {}", skill, count, hand);
        }

        std::string soulLabel(const MWWorld::ESMStore& store, const MWGui::MenuView& source, unsigned level)
        {
            const RecordLabels records{ store };
            std::string name;
            if (level == 0)
                name = source.string("_none");
            else
            {
                // The rating is the captured soul, independent of the vessel. Use
                // the corresponding ordinary gem to name it even in Azura's Star.
                constexpr std::array gems{ 0x23d67u, 0x23d69u, 0x15b8bu, 0x15b8cu, 0x15b8eu };
                constexpr std::array ratings{ "petty", "lesser", "common", "greater", "grand" };
                if (level <= gems.size())
                    if (const auto* gem = records.record<ESM4::SoulGem>(gems[level - 1]))
                        name = recordWord(gem->mFullName, ratings[level - 1]);
            }
            const auto current = records.book(0x8dcb9, "current");
            const auto soul = recordWord(source.string("_soul"), "soul");
            const auto rank = source.string("_level");
            if (current.empty() || soul.empty() || rank.empty() || name.empty())
                return {};
            return std::format("{} {} {}: {}", current, soul, rank, name);
        }
    }

    std::vector<ESM4::SpellEffect> effectsForItem(const MWWorld::Ptr& item)
    {
        if (item.isEmpty())
            return {};
        const auto& store = MWBase::Environment::get().getWorld()->getStore();
        const auto id = MWWorld::OblivionProfileServices::inventoryItemId(store, item.getCellRef().getRefId());
        return effectsForRecord(store, id);
    }

    std::vector<ESM4::SpellEffect> effectsForRecord(const MWWorld::ESMStore& store, const ESM::RefId& id)
    {
        if (id.is<ESM::GeneratedRefId>())
        {
            if (const auto* potion = store.get<ESM::Potion>().search(id))
                return ESM4::readCraftedEffects(potion->mEffects);
            if (const auto* spell = store.get<ESM::Spell>().search(id))
                return ESM4::readCraftedEffects(spell->mEffects);
            if (const auto* equipment = MWWorld::itemEnchantment(store, id))
                return ESM4::readCraftedEffects(equipment->mEffects);
            if (const auto* enchantment = store.get<ESM::Enchantment>().search(id))
                return ESM4::readCraftedEffects(enchantment->mEffects);
        }
        if (const auto* spell = store.get<ESM4::Spell>().search(id))
            return spell->mEffects;
        if (const auto* enchantment = store.get<ESM4::Enchantment>().search(id))
            return enchantment->mEffects;
        if (const auto* stone = store.get<ESM4::SigilStone>().search(id))
            return stone->mEffects;
        if (const auto* potion = store.get<ESM4::Potion>().search(id))
            return potion->mEffects;
        if (const auto* ingredient = store.get<ESM4::Ingredient>().search(id))
            return ingredient->mEffects;
        ESM::FormId enchantment{};
        if (const auto* book = store.get<ESM4::Book>().search(id))
            enchantment = book->mEnchantment;
        else if (const auto* armor = store.get<ESM4::Armor>().search(id))
            enchantment = armor->mEnchantment;
        else if (const auto* clothing = store.get<ESM4::Clothing>().search(id))
            enchantment = clothing->mEnchantment;
        else if (const auto* weapon = store.get<ESM4::Weapon>().search(id))
            enchantment = weapon->mEnchantment;
        else if (const auto* ammo = store.get<ESM4::Ammunition>().search(id))
            enchantment = ammo->mEnchantment;
        if (!enchantment.isZeroOrUnset())
            if (const auto* record = store.get<ESM4::Enchantment>().search(enchantment))
                return record->mEffects;
        return {};
    }

    std::string spellIcon(const MWWorld::ESMStore& store, std::span<const ESM4::SpellEffect> effects)
    {
        // The icon follows the most expensive effect before applying
        // player skill. The popup keeps the record's original order.
        std::string icon;
        float highest = -1;
        for (const auto& effect : effects)
        {
            const float cost = effects.size() == 1 ? 0 : MWWorld::oblivionMagicItemBaseCost(store, { &effect, 1 }, -1);
            if (!icon.empty() && cost <= highest)
                continue;
            if (auto path = effectIcon(store, effect.mId); !path.empty())
            {
                highest = cost;
                icon = std::move(path);
            }
        }
        return icon;
    }

    std::string effectIcon(const MWWorld::ESMStore& store, std::uint32_t code)
    {
        const auto& definitions = store.get<ESM4::EffectSetting>();
        for (const auto& candidate : definitions)
        {
            if (candidate.mEffectCode != code || definitions.search(candidate.mId) != &candidate
                || (candidate.mFlags & ESM4::Rec_Deleted))
                continue;
            for (const auto& sub : candidate.mSubRecords)
            {
                if (sub.mType != ESM::fourCC("ICON") || sub.mData.empty())
                    continue;
                std::string path(reinterpret_cast<const char*>(sub.mData.data()), sub.mData.size());
                if (const auto terminator = path.find('\0'); terminator != std::string::npos)
                    path.resize(terminator);
                return path;
            }
            break;
        }
        return {};
    }

    EffectLabels effectSettings(const MWWorld::ESMStore& store)
    {
        EffectLabels result;
        const auto label = [&](std::string_view key) { return textSetting(store, key); };
        result.mRanges = { label("sMagicRangeSelf"), label("sMagicRangeTouch"), label("sMagicRangeTarget") };
        result.mPoints = { label("sMagicEffectItemPointsSingular"), label("sMagicEffectItemPointsPlural") };
        result.mSeconds = { label("sMagicEffectItemSecondsSingular"), label("sMagicEffectItemSecondsPlural") };
        result.mFor = label("sMagicEffectItemFor");
        result.mIn = label("sMagicEffectItemIn");
        result.mOn = label("sMagicEffectItemOn");
        result.mFeet = label("sMagicEffectItemFeet");
        result.mPercent = label("sMagicEffectItemPercent");
        result.mLevel = label("sMagicEffectItemUpToLevel");
        if (const auto key = store.findEsm4FormKey("fMagicLevelMagnitudeMult"))
            if (const auto* setting = store.search<ESM4::GameSetting>(*key))
                if (const auto* mult = std::get_if<float>(&setting->mData); mult && std::isfinite(*mult))
                    result.mLevelMultiplier = *mult;
        return result;
    }

    // The stock desktop archive lists these labels in tab order in the
    // magic menu's type trait. Locale overrides can supply them directly.
    template <class Menu>
    static std::array<std::string, 3> loadRanges(const VFS::Manager& vfs, const Menu& view,
        std::array<std::string, 3> result)
    {
        constexpr std::array tags{ "_self", "_touch", "_target" };
        for (std::size_t i = 0; i < tags.size(); ++i)
            if (result[i].empty())
                result[i] = view.string(tags[i]);
        if (std::ranges::none_of(result, &std::string::empty))
            return result;
        const VFS::Path::Normalized path("menus/main/magic_menu.xml");
        if (!vfs.exists(path))
            return result;
        auto stream = vfs.get(path);
        std::string line;
        while (std::getline(*stream, line))
        {
            const auto marker = line.find("type (");
            if (marker == std::string::npos || line.find("user9") == std::string::npos)
                continue;
            std::size_t from = marker + 6;
            for (int i = 2; i >= 0; --i)
            {
                const auto to = line.find(',', from);
                if (to == std::string::npos)
                    break;
                if (result[i].empty())
                {
                    result[i] = line.substr(from, to - from);
                    Misc::StringUtils::trim(result[i]);
                    if (!result[i].empty() && result[i][0] >= 'a' && result[i][0] <= 'z')
                        result[i][0] -= 'a' - 'A';
                }
                from = to + 1;
            }
            break;
        }
        return result;
    }

    std::array<std::string, 3> rangeLabels(const MWGui::MenuFactory& menus, const MWGui::MenuView& view)
    {
        auto* world = MWBase::Environment::get().getWorldOrNull();
        return world ? effectLabels(*world)->mRanges : loadRanges(*menus.mVfs, view, {});
    }

    std::shared_ptr<const EffectLabels> effectLabels(MWBase::World& world)
    {
        // A spell list can contain hundreds of entries. Resolve the XML
        // vocabulary once for this content set, independent of open menus.
        auto* game = dynamic_cast<MWWorld::World*>(&world);
        auto* storage = game ? game->runtimeStorage() : nullptr;
        if (storage && storage->mEffectLabels)
            return storage->mEffectLabels;
        auto labels = std::make_shared<EffectLabels>(effectSettings(world.getStore()));
        const auto* resources = game ? MWWorld::Game::resources(*game) : nullptr;
        const auto* vfs = resources ? resources->getVFS() : nullptr;
        constexpr VFS::Path::NormalizedView path("menus/main/magic_popup_menu.xml");
        if (vfs && vfs->exists(path) && vfs->exists(VFS::Path::NormalizedView("menus/strings.xml")))
        {
            const TileMenu menu(*vfs, path.value());
            labels->mRanges = loadRanges(*vfs, menu, std::move(labels->mRanges));
            labels->mArea = menu.string("_area");
            labels->mDuration = menu.string("_duration");
            if (labels->mLevel.empty())
                labels->mLevel = menu.string("_level");
            labels->mSkill = menu.string("_skill");
            labels->mAttribute = menu.string("_attribute");
            for (std::size_t i = 0; i < sAttributeNames.size(); ++i)
                labels->mAttributes[i] = menu.string("_" + std::string(sAttributeNames[i]));
            supplyEffectTerms(*labels, *vfs, menu);
        }
        if (storage)
            storage->mEffectLabels = labels;
        return labels;
    }

    std::string EffectLabels::name(const MWWorld::ESMStore& store, const ESM4::EffectSetting& definition,
        const ESM4::SpellEffect& effect) const
    {
        if (effect.mScriptEffect && effect.mScriptEffect->mName)
            return *effect.mScriptEffect->mName;
        auto result = definition.mFullName;
        const auto code = effect.mId;
        std::string subject;
        if (ESM4::AV::isAttribute(effect.mActorValue)
            && (code == ESM::fourCC("FOAT") || code == ESM::fourCC("DGAT") || code == ESM::fourCC("DRAT")
                || code == ESM::fourCC("ABAT") || code == ESM::fourCC("REAT")))
            subject = mAttributes[effect.mActorValue];
        else if (ESM4::AV::isSkill(effect.mActorValue)
            && (code == ESM::fourCC("FOSK") || code == ESM::fourCC("DGSK") || code == ESM::fourCC("DRSK")
                || code == ESM::fourCC("ABSK") || code == ESM::fourCC("RESK")))
            subject = skillLabel(store, effect.mActorValue);
        if (!subject.empty())
        {
            std::string_view generic = ESM4::AV::isSkill(effect.mActorValue) ? mSkill : mAttribute;
            if (generic.ends_with(':'))
                generic.remove_suffix(1);
            if (const auto pos = result.find(generic); !generic.empty() && pos != std::string::npos)
                result.replace(pos, generic.size(), subject);
            else
                result += (result.empty() ? "" : " ") + subject;
        }
        return result;
    }

    std::string EffectLabels::describe(const MWWorld::ESMStore& store, const ESM4::EffectSetting& definition,
        const ESM4::SpellEffect& effect, bool range) const
    {
        auto title = name(store, definition, effect);
        if (title.empty())
            return title;
        const auto lock = effect.mId == ESM::fourCC("OPEN") || effect.mId == ESM::fourCC("LOCK")
            ? lockLabel(store, effect.mMagnitude, true) : std::string();
        return describe(std::move(title), effect, effectDisplayFlags(definition), range, lock);
    }

    EffectPopup::EffectPopup(MyGUI::Widget& parent, MWGui::MenuFactory menus)
        : mView(menus(parent, "menus/main/magic_popup_menu.xml"))
        , mVfs(*menus.mVfs)
    {
        if (!mView)
            return;
        if (auto* world = MWBase::Environment::get().getWorldOrNull())
            mLabels = *effectLabels(*world);
        hide();
    }

    std::string EffectPopup::icon(std::string_view path) const
    {
        if (path.empty())
            return {};
        return std::string(Misc::ResourceHelpers::correctIconPath(VFS::Path::Normalized(path), mVfs).value());
    }

    std::vector<EffectLine> EffectPopup::describe(
        std::span<const ESM4::SpellEffect> effects, Details details) const
    {
        std::vector<EffectLine> lines;
        const auto& records = MWBase::Environment::get().getWorld()->getStore();
        const auto& store = records.get<ESM4::EffectSetting>();
        for (std::size_t i = 0; i < effects.size(); ++i)
        {
            const auto& effect = effects[i];
            EffectLine line{ {}, {}, {}, i };
            for (const auto& candidate : store)
            {
                if (candidate.mEffectCode != effect.mId || store.search(candidate.mId) != &candidate
                    || (candidate.mFlags & ESM4::Rec_Deleted))
                    continue;
                line.mName = mLabels.name(records, candidate, effect);
                const bool strike = details == Details::Strike
                    || (details == Details::Sigil && effect.mRange == ESM4::SpellEffect::Touch);
                const bool range = details == Details::Spell || (details == Details::Sigil && !strike);
                line.mText = details == Details::Name ? line.mName : mLabels.describe(records, candidate, effect, range);
                if (strike && !effect.mScriptEffect && !mLabels.mOn.empty())
                    if (auto label = RecordLabels{ records }.book(0x8dcca, "strike"); !label.empty())
                        line.mText += " " + mLabels.mOn + " " + label;
                line.mIcon = icon(effectIcon(records, effect.mId));
                break;
            }
            if (!line.mText.empty())
                lines.push_back(std::move(line));
        }
        return lines;
    }

    static bool appliesToDrinker(const MWWorld::ESMStore& store, std::span<const ESM4::SpellEffect> effects)
    {
        // Purely hostile mixtures coat the weapon. A mixed potion
        // applies every effect to the drinker, including side effects.
        const auto hostile = [&](const ESM4::SpellEffect& effect) {
            if (effect.mScriptEffect)
                return (effect.mScriptEffect->mFlags.value_or(0) & 1) != 0;
            const auto* setting = MWWorld::oblivionWeaponEffect(store, effect.mId);
            return setting && setting->mData && (setting->mData->mFlags & ESM4::EffectProfile::Hostile);
        };
        return !std::ranges::all_of(effects, hostile);
    }

    std::string EffectLabels::describePotion(const MWWorld::ESMStore& store, std::span<const ESM4::SpellEffect> effects) const
    {
        std::string result;
        const bool range = appliesToDrinker(store, effects);
        for (const auto& effect : effects)
        {
            const auto* definition = MWWorld::oblivionWeaponEffect(store, effect.mId);
            if (!definition || (definition->mFlags & ESM4::Rec_Deleted))
                continue;
            const auto text = describe(store, *definition, effect, range);
            if (text.empty())
                continue;
            if (!result.empty())
                result += '\n';
            result += text;
        }
        return result;
    }

    std::vector<EffectLine> EffectPopup::describe(const MWWorld::Ptr& item) const
    {
        auto& world = *MWBase::Environment::get().getWorld();
        const auto effects = effectsForItem(item);
        const auto& id = item.getCellRef().getRefId();
        if (world.getStore().get<ESM4::Ingredient>().search(id))
        {
            const auto known = std::min(MWWorld::knownOblivionIngredientEffects(world), effects.size());
            auto lines = describe(std::span(effects).first(known), Details::Name);
            if (known == effects.size())
                return lines;

            // Only resolve revealed effects. Even an icon or a tooltip
            // for an unrevealed effect would give away its identity.
            auto label = textSetting(world.getStore(), "sUnknownEffect");
            if (label.empty() && mView)
            {
                const auto unknown = RecordLabels{ world.getStore() }.hint(0x552bb, "Unknown");
                const auto effect = recordWord(mView->string("_effectname"), "Effect");
                if (!unknown.empty() && !effect.empty())
                    label = "(" + unknown + " " + effect + ")";
            }
            const VFS::Path::Normalized path("textures/menus/icons/small/magic/unknown_icon00.dds");
            const std::string icon = mVfs.exists(path) ? path.value() : std::string{};
            if (!label.empty() || !icon.empty())
                for (std::size_t i = known; i < effects.size(); ++i)
                    lines.push_back({ label, icon, {}, i });
            return lines;
        }
        if (effects.empty())
            return {};
        const auto& store = world.getStore();
        const auto native = MWWorld::OblivionProfileServices::nativeItemId(store, id);
        const auto* weapon = store.get<ESM4::Weapon>().search(native);
        if (weapon || store.get<ESM4::Ammunition>().search(native))
        {
            if (weapon && weapon->mData.type == ESM4::WeaponType::Staff)
                return describe(effects, Details::Spell);
            return describe(effects, Details::Strike);
        }
        if (store.get<ESM4::SigilStone>().search(native))
            return describe(effects, Details::Sigil);
        if (store.get<ESM4::Book>().search(native) || store.get<ESM4::Armor>().search(native)
            || store.get<ESM4::Clothing>().search(native))
            return describe(effects, Details::Spell);
        if ((store.get<ESM4::Potion>().search(id) || store.get<ESM::Potion>().search(id))
            && appliesToDrinker(store, effects))
            return describe(effects, Details::Spell);
        return describe(effects);
    }

    void EffectPopup::showItem(const MWGui::MenuView& source, std::string_view background, std::string_view row,
        const MWWorld::Ptr& item)
    {
        if (item.isEmpty())
            return hide();
        const auto& store = *MWBase::Environment::get().getESMStore();
        const auto& ref = item.getCellRef();
        const auto definition = MWWorld::OblivionProfileServices::itemDefinition(store, ref.getRefId());
        const auto base = MWWorld::OblivionProfileServices::nativeItemId(store, ref.getRefId());
        const auto* weapon = store.get<ESM4::Weapon>().search(base);
        std::string footer;
        if (definition && weapon && definition->mMaxCharge > 0)
        {
            const auto maximum = std::lround(definition->mMaxCharge);
            const auto current = ref.getEnchantmentCharge();
            const float charge = current < 0 ? definition->mMaxCharge : current;
            footer = std::format("{} {}/{}", source.string("_charge"), std::lround(charge), maximum);
            const auto label = RecordLabels{ store }.book(0x69877, "uses");
            if (const auto cost = MWWorld::oblivionChargePerUse(store, ref.getRefId(), *weapon); cost > 0 && !label.empty())
                footer += std::format(" {}: {:.0f}", label, std::floor(charge / cost));
        }
        else if (definition && definition->mType == ESM4::InventoryItemType::SoulGem)
        {
            if (const auto* gem = store.get<ESM4::SoulGem>().search(ref.getRefId()))
            {
                const auto level = gem->mSoul ? gem->mSoul : ref.getNativeSoulLevel();
                if (auto label = soulLabel(store, source, level); !label.empty())
                {
                    EffectLine line{ std::move(label), {}, {}, 0 };
                    if (const auto icon = item.getClass().getInventoryIcon(item); !icon.empty())
                        line.mIcon = MWGui::QuickKeyResources::inventoryIcon(icon, mVfs).value();
                    return show(source, background, row, std::span(&line, 1));
                }
            }
            if (const int capacity = MWWorld::soulCapacity(store, item); capacity > 0)
                footer = std::format("{} {}/{}", source.string("_soul"), MWWorld::soulPoints(store, item), capacity);
        }
        auto effects = describe(item);
        if (!effects.empty() && (store.get<ESM4::Armor>().search(base) || store.get<ESM4::Clothing>().search(base)))
            footer = source.string("_constant_effect");
        const auto addType = [&](std::string label, VFS::Path::Normalized icon) {
            if (!label.empty())
                effects.insert(effects.begin(), EffectLine{ std::move(label), mVfs.exists(icon) ? icon.value() : "", {}, 0 });
        };
        if (weapon)
            addType(weaponLabel(store, weapon->mData.type), VFS::Path::Normalized("textures/menus/icons/icon_small_damage.dds"));
        else if (const auto* armor = store.get<ESM4::Armor>().search(base))
        {
            const auto skill = armor->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor
                ? ESM4::AV::HeavyArmor : ESM4::AV::LightArmor;
            addType(skillLabel(store, skill), VFS::Path::Normalized("textures/menus/icons/icon_small_armor.dds"));
        }
        if (const auto& poison = ref.getNativeWeaponPoison(); !poison.isNull())
        {
            std::vector<EffectLine> coating;
            if (const auto id = MWWorld::OblivionInventory::sharedId(poison))
                coating = describe(effectsForRecord(store, *id));
            else if (const auto* potion = store.get<ESM4::Potion>().search(poison))
                coating = describe(potion->mEffects);
            for (auto& line : coating)
            {
                line.mIndex = effects.size();
                effects.push_back(std::move(line));
            }
        }
        show(source, background, row, effects, footer);
    }

    void EffectPopup::hide()
    {
        if (mView)
            mView->setVisible(false);
    }

    void EffectPopup::showSources(const MWGui::MenuView& source, std::string_view background, std::string_view row,
        std::span<const EffectLine> lines, SourcePage& page)
    {
        if (!mView || lines.empty())
            return hide();
        if (page.mFirst >= lines.size())
            page.mFirst = 0;

        // Every application has its own source line. Limit the number of
        // XML rows allocated even when a large stack was eaten at once.
        const auto size = MyGUI::RenderManager::getInstance().getViewSize();
        const float available = size.height / source.scale() - 2 * sMargin;
        auto count = lines.size() - page.mFirst;
        if (count > sFixedRows)
        {
            const float pitch = mView->number("magicpopupmenu", "_item_height")
                + mView->number("magicpopupmenu", "_buffer");
            const auto capacity = pitch > 0 ? static_cast<std::size_t>(std::max(1.f, available / pitch)) : sFixedRows;
            count = std::min(count, capacity);
        }

        // Wrapped labels and the page counter can occupy additional
        // lines. Fit complete rows and continue at the first omitted one.
        for (; count > 0; --count)
        {
            const auto end = page.mFirst + count;
            const auto counter = count == lines.size() ? std::string()
                : std::to_string(end) + " / " + std::to_string(lines.size());
            show(source, background, row, lines.subspan(page.mFirst, count), counter);
            if (count == 1 || mView->number("magicpop_background", "height") <= available)
            {
                page.mNext = end == lines.size() ? 0 : end;
                break;
            }
        }
    }

    void EffectPopup::show(const MWGui::MenuView& source, std::string_view background, std::string_view row,
        std::span<const EffectLine> lines, std::string_view footer)
    {
        if (!mView || (lines.empty() && footer.empty()))
            return hide();
        const auto size = MyGUI::RenderManager::getInstance().getViewSize();
        const auto scale = source.scale();
        const auto anchor = source.bounds(row);
        // The XML lists eight rows explicitly, but winning records include
        // scrolls with nine effects and spells with twelve.
        const auto last = effectRow(sFixedRows - 1);
        while (mRows < lines.size() && mView->instantiate(last, "magicpop_contents", effectRow(mRows)))
            ++mRows;
        mView->reset("magicpop_background", "height");
        mView->reset(last + "_text", "width");
        for (std::size_t i = 0; i < mRows; ++i)
        {
            const auto tile = effectRow(i);
            mView->reset(tile, "height");
            mView->reset(tile, "y");
            mView->set(tile, "visible", i < lines.size() ? 2 : 1);
            if (i < lines.size())
            {
                mView->set(tile, "user0", lines[i].mText);
                mView->set(tile, "user1", lines[i].mIcon);
            }
            else if (i == 0)
                mView->set(tile, "user0", std::string{});
        }
        mView->set("magicpop_background_bottom", "visible", footer.empty() ? 1 : 2);
        mView->set("magicpop_background_bottom", "string", std::string(footer));
        const float start = source.bounds(background).right() / scale - 20;
        mView->set("magicpop_background", "x", start);
        mView->set("magicpopupmenu", "user0", std::max(1.f, anchor.top / scale));
        mView->set("magicpopupmenu", "user1", sMargin);
        mView->setVisible(true);
        mView->render(size.width, size.height);
        // Preserve the original row pitch wherever the text fits. Account
        // for extra lines in a translated label before placing the next row.
        const float height = mView->number("magicpopupmenu", "_item_height");
        const float gap = mView->number("magicpopupmenu", "_buffer");
        float y = mView->number(effectRow(0), "y");
        float extra = 0;
        float widest = mView->number(last + "_text", "width");
        const auto count = std::min(mRows, lines.size());
        for (std::size_t i = 0; i < count; ++i)
        {
            const auto tile = effectRow(i);
            const auto label = i < sFixedRows ? tile + "_text" : tile + "/" + last + "_text";
            const float h = std::max(height, mView->number(label, "height"));
            if (i >= sFixedRows)
            {
                widest = std::max(widest, mView->number(label, "width"));
                extra += height + gap;
            }
            if (h > height)
            {
                mView->set(tile, "height", h);
                extra += h - height;
            }
            if (extra > 0)
                mView->set(tile, "y", y);
            y += h + gap;
        }
        if (extra > 0)
        {
            // Feed the maximum back into the XML width expression so the
            // same padding and width limits apply to additional effects.
            if (count > sFixedRows)
                mView->set(last + "_text", "width", widest);
            mView->set("magicpop_background", "height", mView->number("magicpop_background", "height") + extra);
            mView->render(size.width, size.height);
        }
        // Centered workbenches leave less space on the right than the
        // inventory page. Measure the full parchment before clipping.
        const float limit = size.width / scale - mView->number("magicpop_background", "width") - 12;
        if (start > limit)
        {
            mView->set("magicpop_background", "x", std::max(0.f, limit));
            // On narrow displays, clamping to the right edge can put
            // the popup directly over the highlighted price or charge.
            // Keep the XML's bottom margin when moving past that row.
            if (limit < anchor.right() / scale)
            {
                const float panelHeight = mView->number("magicpop_background", "height");
                const float below = anchor.bottom() / scale + gap;
                const float above = anchor.top / scale - gap - panelHeight;
                if (below + panelHeight <= size.height / scale - sMargin)
                    mView->set("magicpopupmenu", "user0", below);
                else if (above >= sMargin)
                    mView->set("magicpopupmenu", "user0", above);
            }
            mView->render(size.width, size.height);
        }
    }
}

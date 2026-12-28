#include "../world/enchanting.hpp"
#include <components/esm4/loadsgst.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm3/loadench.hpp>
#include "effectpopup.hpp"
#include "effectterms.hpp"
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

        float chargePerUse(const MWWorld::ESMStore& store, const ESM::RefId& id, const ESM4::Weapon& weapon)
        {
            if (const auto* crafted = MWWorld::itemEnchantment(store, id))
                return crafted->mData.mCost;
            const auto* enchantment = store.get<ESM4::Enchantment>().search(weapon.mEnchantment);
            if (!enchantment || !enchantment->mData)
                return 0;
            // Staff projectiles and manual enchantments use the stored cost.
            // Other weapons debit the amount calculated for each strike.
            const float cost = enchantment->mData->mCost;
            if (weapon.mData.type == ESM4::WeaponType::Staff || (enchantment->mData->mFlags & 1))
                return cost;
            constexpr std::array names{ "fMagicAreaBaseCostMult", "fMagicDurMagBaseCostMult",
                "fMagicCostScale", "fMagicRangeTargetCostMult" };
            std::vector<const ESM4::GameSetting*> settings;
            for (const auto* name : names)
                if (const auto key = store.findEsm4FormKey(name))
                    if (const auto* setting = store.search<ESM4::GameSetting>(*key))
                        settings.push_back(setting);
            try
            {
                return MWWorld::oblivionWeaponEnchantmentCost(store, *enchantment, settings).value_or(cost);
            }
            catch (const std::invalid_argument&)
            {
                return cost;
            }
            catch (const std::overflow_error&)
            {
                return cost;
            }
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

    // The stock desktop archive lists these labels in tab order in the
    // magic menu's type trait. A localized strings.xml can supply them directly.
    std::array<std::string, 3> rangeLabels(const MWGui::MenuFactory& menus, const MWGui::MenuView& view)
    {
        std::array<std::string, 3> result{ view.string("_self"), view.string("_touch"), view.string("_target") };
        if (const auto* world = MWBase::Environment::get().getWorldOrNull())
        {
            constexpr std::array keys{ "sMagicRangeSelf", "sMagicRangeTouch", "sMagicRangeTarget" };
            for (std::size_t i = 0; i < keys.size(); ++i)
                if (auto label = textSetting(world->getStore(), keys[i]); !label.empty())
                    result[i] = std::move(label);
        }
        if (std::ranges::none_of(result, &std::string::empty))
            return result;
        const VFS::Path::Normalized path("menus/main/magic_menu.xml");
        if (!menus.mVfs->exists(path))
            return result;
        auto stream = menus.mVfs->get(path);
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

    EffectPopup::EffectPopup(MyGUI::Widget& parent, MWGui::MenuFactory menus)
        : mView(menus(parent, "menus/main/magic_popup_menu.xml"))
        , mVfs(*menus.mVfs)
    {
        if (!mView)
            return;
        mLabels.mRanges = rangeLabels(menus, *mView);
        mLabels.mArea = mView->string("_area");
        mLabels.mDuration = mView->string("_duration");
        if (const auto* world = MWBase::Environment::get().getWorldOrNull())
        {
            const auto label = [&](std::string_view key) { return textSetting(world->getStore(), key); };
            mLabels.mPoints = { label("sMagicEffectItemPointsSingular"), label("sMagicEffectItemPointsPlural") };
            mLabels.mSeconds = { label("sMagicEffectItemSecondsSingular"), label("sMagicEffectItemSecondsPlural") };
            mLabels.mFor = label("sMagicEffectItemFor");
            mLabels.mIn = label("sMagicEffectItemIn");
            mLabels.mOn = label("sMagicEffectItemOn");
            mLabels.mFeet = label("sMagicEffectItemFeet");
            mLabels.mPercent = label("sMagicEffectItemPercent");
            mLabels.mLevel = label("sMagicEffectItemUpToLevel");
            if (mLabels.mLevel.empty())
                mLabels.mLevel = mView->string("_level");
            const auto& store = world->getStore();
            if (const auto key = store.findEsm4FormKey("fMagicLevelMagnitudeMult"))
                if (const auto* setting = store.search<ESM4::GameSetting>(*key))
                    if (const auto* mult = std::get_if<float>(&setting->mData); mult && std::isfinite(*mult))
                        mLabels.mLevelMultiplier = *mult;
        }
        supplyEffectTerms(mLabels, mVfs, *mView);
        hide();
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
                line.mName = effect.mScriptEffect && effect.mScriptEffect->mName
                    ? *effect.mScriptEffect->mName : candidate.mFullName;
                // Generic effects name their target through EFIT. Resolve
                // it before formatting magnitude or time in separate columns.
                std::string subject;
                const auto code = effect.mId;
                if (mView && effect.mActorValue <= ESM4::AV::Luck
                    && (code == ESM::fourCC("FOAT") || code == ESM::fourCC("DGAT")
                        || code == ESM::fourCC("DRAT") || code == ESM::fourCC("ABAT") || code == ESM::fourCC("REAT")))
                {
                    constexpr std::array attributes{ "_strength", "_intelligence", "_willpower", "_agility",
                        "_speed", "_endurance", "_personality", "_luck" };
                    subject = mView->string(attributes[effect.mActorValue]);
                }
                if (ESM4::AV::isSkill(effect.mActorValue)
                    && (code == ESM::fourCC("FOSK") || code == ESM::fourCC("DGSK")
                        || code == ESM::fourCC("DRSK") || code == ESM::fourCC("ABSK") || code == ESM::fourCC("RESK")))
                    subject = skillLabel(MWBase::Environment::get().getWorld()->getStore(), effect.mActorValue);
                if (!subject.empty() && mView)
                {
                    auto generic = mView->string(ESM4::AV::isSkill(effect.mActorValue) ? "_skill" : "_attribute");
                    if (generic.ends_with(':'))
                        generic.pop_back();
                    if (const auto pos = line.mName.find(generic); !generic.empty() && pos != std::string::npos)
                        line.mName.replace(pos, generic.size(), subject);
                    else
                        line.mName += " " + subject;
                }
                const auto lock = code == ESM::fourCC("OPEN") || code == ESM::fourCC("LOCK")
                    ? lockLabel(records, effect.mMagnitude, true) : std::string();
                line.mText = details == Details::Name || effect.mScriptEffect ? line.mName
                    : mLabels.describe(line.mName, effect, candidate.mData ? candidate.mData->mFlags : 0,
                          details == Details::Spell, lock);
                if (const auto icon = effectIcon(records, effect.mId); !icon.empty())
                    line.mIcon = Misc::ResourceHelpers::correctIconPath(VFS::Path::Normalized(icon), mVfs).value();
                break;
            }
            if (!line.mText.empty())
                lines.push_back(std::move(line));
        }
        return lines;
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
            auto lines = describe(effects);
            const auto strike = RecordLabels{ store }.book(0x8dcca, "strike");
            if (!strike.empty() && !mLabels.mOn.empty())
                for (auto& line : lines)
                    if (!effects[line.mIndex].mScriptEffect)
                        line.mText += " " + mLabels.mOn + " " + strike;
            return lines;
        }
        if (store.get<ESM4::Book>().search(native) || store.get<ESM4::Armor>().search(native)
            || store.get<ESM4::Clothing>().search(native))
            return describe(effects, Details::Spell);
        if (store.get<ESM4::Potion>().search(id) || store.get<ESM::Potion>().search(id))
        {
            // Purely hostile mixtures coat the weapon. A mixed potion
            // applies every effect to the drinker, including side effects.
            const auto hostile = [&](const ESM4::SpellEffect& effect) {
                if (effect.mScriptEffect)
                    return (effect.mScriptEffect->mFlags.value_or(0) & 1) != 0;
                const auto* setting = MWWorld::oblivionWeaponEffect(store, effect.mId);
                return setting && setting->mData && (setting->mData->mFlags & ESM4::EffectProfile::Hostile);
            };
            if (!std::ranges::all_of(effects, hostile))
                return describe(effects, Details::Spell);
        }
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
            if (const auto cost = chargePerUse(store, ref.getRefId(), *weapon); cost > 0 && !label.empty())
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
        mView->set("magicpopupmenu", "user1", 24);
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
            mView->render(size.width, size.height);
        }
    }
}

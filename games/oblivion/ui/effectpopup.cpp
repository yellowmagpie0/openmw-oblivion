#include "../world/enchanting.hpp"
#include <components/esm4/loadsgst.hpp>
#include <components/esm3/loadspel.hpp>
#include <components/esm3/loadench.hpp>
#include "effectpopup.hpp"

#include <games/oblivion/rules/playermechanics.hpp>
#include <games/oblivion/rules/crafting.hpp>
#include <components/esm3/loadalch.hpp>
#include <components/esm4/actorvalueids.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/ptr.hpp>

#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivioninventoryidentity.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>

#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadench.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadmgef.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/misc/resourcehelpers.hpp>
#include <components/vfs/manager.hpp>

#include <MyGUI_RenderManager.h>
#include <algorithm>
#include <cmath>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        constexpr std::size_t sEffectRows = 8; // magic_popup_menu.xml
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

    EffectPopup::EffectPopup(MyGUI::Widget& parent, MWGui::MenuFactory menus)
        : mView(menus(parent, "menus/main/magic_popup_menu.xml"))
        , mVfs(*menus.mVfs)
    {
        hide();
    }

    std::vector<EffectLine> EffectPopup::describe(
        std::span<const ESM4::SpellEffect> effects, std::string_view description, bool onlyKnown) const
    {
        std::vector<EffectLine> lines;
        const auto& store = MWBase::Environment::get().getWorld()->getStore().get<ESM4::EffectSetting>();
        for (std::size_t i = 0; i < effects.size(); ++i)
        {
            const auto& effect = effects[i];
            while (description.starts_with('\n'))
                description.remove_prefix(1);
            if (onlyKnown && description.empty())
                break;
            const auto end = description.find('\n');
            EffectLine line{ std::string(description.substr(0, end)), {}, {}, i };
            description.remove_prefix(end == std::string_view::npos ? description.size() : end + 1);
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
                    subject = ESM4::playerSkillName(ESM4::AV::skillIndex(effect.mActorValue));
                if (!subject.empty() && mView)
                {
                    auto generic = mView->string(ESM4::AV::isSkill(effect.mActorValue) ? "_skill" : "_attribute");
                    if (generic.ends_with(':'))
                        generic.pop_back();
                    if (const auto pos = line.mName.find(generic); !generic.empty() && pos != std::string::npos)
                        line.mName.replace(pos, generic.size(), subject);
                    else
                        line.mName += " " + subject;
                    if (line.mText.starts_with(candidate.mFullName))
                        line.mText.replace(0, candidate.mFullName.size(), line.mName);
                }
                if (line.mText.empty())
                {
                    line.mText = line.mName;
                    if (effect.mMagnitude)
                        line.mText += " " + std::to_string(effect.mMagnitude);
                    if (effect.mDuration && mView)
                        line.mText += "  " + mView->string("_duration") + " " + std::to_string(effect.mDuration);
                }
                if (const auto icon = effectIcon(MWBase::Environment::get().getWorld()->getStore(), effect.mId);
                    !icon.empty())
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
            return describe(effects, MWWorld::describeOblivionIngredient(world, item), true);
        if (world.getStore().get<ESM4::Potion>().search(id))
            return describe(effects, MWWorld::describeOblivionPotion(world, item));
        if (world.getStore().get<ESM4::Book>().search(id))
            return describe(effects, MWWorld::describeOblivionScroll(world, item));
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
        std::string footer;
        if (definition && definition->mType == ESM4::InventoryItemType::Weapon && definition->mMaxCharge > 0)
        {
            const auto maximum = std::lround(definition->mMaxCharge);
            const auto current = ref.getEnchantmentCharge();
            footer = std::format("{} {}/{}", source.string("_charge"),
                current < 0 ? maximum : std::lround(current), maximum);
        }
        auto effects = describe(item);
        if (const auto& poison = ref.getNativeWeaponPoison(); !poison.isNull())
        {
            std::string name;
            if (const auto id = MWWorld::OblivionInventory::sharedId(poison))
            {
                if (const auto* potion = store.get<ESM::Potion>().search(*id))
                    name = potion->mName;
            }
            else if (const auto* potion = store.get<ESM4::Potion>().search(poison))
                name = potion->mFullName;
            if (!name.empty() && effects.size() >= sEffectRows)
                footer = footer.empty() ? name : name + "\n" + footer;
            else if (!name.empty())
                effects.push_back({ name, "menus/icons/icon_poisoned_weapon.dds", name, effects.size() });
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
        for (std::size_t i = 0; i < sEffectRows; ++i)
        {
            const std::string tile = "magicpop_effect_" + std::to_string(i + 1);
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

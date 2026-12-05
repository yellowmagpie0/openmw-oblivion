#include "armor.hpp"

#include <MyGUI_TextIterator.h>
#include <MyGUI_UString.h>

#include <components/esm3/loadarmo.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/combatsettings.hpp>
#include <components/esm4/physicalcombat.hpp>
#include <cmath>
#include <limits>
#include <set>
#include <components/esm3/loadgmst.hpp>
#include <components/esm3/loadnpc.hpp>
#include <components/esm3/loadrace.hpp>
#include <components/esm3/loadskil.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/windowmanager.hpp"

#include "../mwlua/localscripts.hpp"

#include "../mwworld/actionequip.hpp"
#include "../mwworld/cellstore.hpp"
#include "../mwworld/containerstore.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/inventorystore.hpp"
#include "../mwworld/oblivioninteraction.hpp"
#include "../mwworld/ptr.hpp"
#include "../mwworld/worldimp.hpp"

#include "../mwmechanics/actorutil.hpp"
#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/weapontype.hpp"
#include "../mwrender/objects.hpp"
#include "../mwrender/renderinginterface.hpp"

#include "../mwgui/tooltips.hpp"

#include "classmodel.hpp"
#include "nameorid.hpp"

namespace MWClass
{
    Armor::Armor()
        : MWWorld::RegisteredClass<Armor>(ESM::Armor::sRecordId)
    {
    }

    void Armor::insertObjectRendering(
        const MWWorld::Ptr& ptr, const std::string& model, MWRender::RenderingInterface& renderingInterface) const
    {
        if (!model.empty())
        {
            renderingInterface.getObjects().insertModel(ptr, model);
        }
    }

    VFS::Path::NormalizedView Armor::getModel(const MWWorld::ConstPtr& ptr) const
    {
        return getClassModel<ESM::Armor>(ptr);
    }

    std::string_view Armor::getName(const MWWorld::ConstPtr& ptr) const
    {
        return getNameOrId<ESM::Armor>(ptr);
    }

    bool Armor::showsInInventory(const MWWorld::ConstPtr& ptr) const
    {
        if (!ptr.getCellRef().getRefId().is<ESM::FormId>())
            return MWWorld::Class::showsInInventory(ptr);
        const auto& store = *MWBase::Environment::get().getESMStore();
        const auto* native = store.get<ESM4::Armor>().search(ptr.getCellRef().getRefId());
        if (native && (native->mGeneralFlags & 0xf000) == ESM4::Armor::TYPE_TES4
            && (native->mGeneralFlags & ESM4::Armor::TES4_NonPlayable))
            return false;
        return MWWorld::Class::showsInInventory(ptr);
    }

    std::unique_ptr<MWWorld::Action> Armor::activate(const MWWorld::Ptr& ptr, const MWWorld::Ptr& actor) const
    {
        return defaultItemActivate(ptr, actor);
    }

    bool Armor::hasItemHealth(const MWWorld::ConstPtr& ptr) const
    {
        return true;
    }

    int Armor::getItemMaxHealth(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        return ref->mBase->mData.mHealth;
    }

    ESM::RefId Armor::getScript(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        return ref->mBase->mScript;
    }

    std::pair<MWWorld::Class::EquipmentSlots, bool> Armor::getEquipmentSlots(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        MWWorld::Class::EquipmentSlots slots;

        const int size = 11;

        static const int sMapping[size][2] = { { ESM::Armor::Helmet, MWWorld::InventoryStore::Slot_Helmet },
            { ESM::Armor::Cuirass, MWWorld::InventoryStore::Slot_Cuirass },
            { ESM::Armor::LPauldron, MWWorld::InventoryStore::Slot_LeftPauldron },
            { ESM::Armor::RPauldron, MWWorld::InventoryStore::Slot_RightPauldron },
            { ESM::Armor::Greaves, MWWorld::InventoryStore::Slot_Greaves },
            { ESM::Armor::Boots, MWWorld::InventoryStore::Slot_Boots },
            { ESM::Armor::LGauntlet, MWWorld::InventoryStore::Slot_LeftGauntlet },
            { ESM::Armor::RGauntlet, MWWorld::InventoryStore::Slot_RightGauntlet },
            { ESM::Armor::Shield, MWWorld::InventoryStore::Slot_CarriedLeft },
            { ESM::Armor::LBracer, MWWorld::InventoryStore::Slot_LeftGauntlet },
            { ESM::Armor::RBracer, MWWorld::InventoryStore::Slot_RightGauntlet } };

        for (int i = 0; i < size; ++i)
            if (sMapping[i][0] == ref->mBase->mData.mType)
            {
                slots.push_back(int(sMapping[i][1]));
                break;
            }

        return std::make_pair(slots, false);
    }

    ESM::RefId Armor::getEquipmentSkill(const MWWorld::ConstPtr& ptr, bool useLuaInterfaceIfAvailable) const
    {
        const auto& store = *MWBase::Environment::get().getESMStore();
        if (const auto* native = store.get<ESM4::Armor>().search(ptr.get<ESM::Armor>()->mBase->mId);
            native && (native->mGeneralFlags & 0xf000) == ESM4::Armor::TYPE_TES4)
            return getEquipmentSkill(ptr, &store);
        // We don't actually need an actor as such. We just need an object that has
        // lua scripts and the Combat interface.
        if (useLuaInterfaceIfAvailable)
        {
            // In this interface call, both objects are effectively const, so stripping Const from the ConstPtr is fine.
            MWWorld::Ptr mutablePtr(
                const_cast<MWWorld::LiveCellRefBase*>(ptr.mRef), const_cast<MWWorld::CellStore*>(ptr.mCell));
            auto res = MWLua::LocalScripts::callPlayerInterface<std::string>(
                "Combat", "getArmorSkill", MWLua::LObject(mutablePtr));
            if (res)
                return ESM::RefId::deserializeText(res.value());
        }

        // Fallback to the old engine implementation when actors don't have their scripts attached yet.

        return getEquipmentSkill(ptr, nullptr);
    }

    ESM::RefId Armor::getEquipmentSkill(
        const MWWorld::ConstPtr& ptr, const MWWorld::ESMStore* dependencies) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        const auto& store = dependencies ? *dependencies : *MWBase::Environment::get().getESMStore();
        if (const auto* native = store.get<ESM4::Armor>().search(ref->mBase->mId);
            native && (native->mGeneralFlags & 0xf000) == ESM4::Armor::TYPE_TES4)
            return (native->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor)
                ? ESM::Skill::HeavyArmor : ESM::Skill::LightArmor;

        std::string_view typeGmst;

        switch (ref->mBase->mData.mType)
        {
            case ESM::Armor::Helmet:
                typeGmst = "iHelmWeight";
                break;
            case ESM::Armor::Cuirass:
                typeGmst = "iCuirassWeight";
                break;
            case ESM::Armor::LPauldron:
            case ESM::Armor::RPauldron:
                typeGmst = "iPauldronWeight";
                break;
            case ESM::Armor::Greaves:
                typeGmst = "iGreavesWeight";
                break;
            case ESM::Armor::Boots:
                typeGmst = "iBootsWeight";
                break;
            case ESM::Armor::LGauntlet:
            case ESM::Armor::RGauntlet:
                typeGmst = "iGauntletWeight";
                break;
            case ESM::Armor::Shield:
                typeGmst = "iShieldWeight";
                break;
            case ESM::Armor::LBracer:
            case ESM::Armor::RBracer:
                typeGmst = "iGauntletWeight";
                break;
        }

        if (typeGmst.empty())
            return {};

        const auto& gmst = store.get<ESM::GameSetting>();

        float iWeight = floor(gmst.find(typeGmst)->mValue.getFloat());

        float epsilon = 0.0005f;

        if (ref->mBase->mData.mWeight <= iWeight * gmst.find("fLightMaxMod")->mValue.getFloat() + epsilon)
            return ESM::Skill::LightArmor;

        if (ref->mBase->mData.mWeight <= iWeight * gmst.find("fMedMaxMod")->mValue.getFloat() + epsilon)
            return ESM::Skill::MediumArmor;

        else
            return ESM::Skill::HeavyArmor;
    }

    int Armor::getValue(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        return ref->mBase->mData.mValue;
    }

    const ESM::RefId& Armor::getUpSoundId(const MWWorld::ConstPtr& ptr) const
    {
        const ESM::RefId es = getEquipmentSkill(ptr, false);
        static const ESM::RefId lightUp = ESM::RefId::stringRefId("Item Armor Light Up");
        static const ESM::RefId mediumUp = ESM::RefId::stringRefId("Item Armor Medium Up");
        static const ESM::RefId heavyUp = ESM::RefId::stringRefId("Item Armor Heavy Up");

        if (es == ESM::Skill::LightArmor)
            return lightUp;
        else if (es == ESM::Skill::MediumArmor)
            return mediumUp;
        else
            return heavyUp;
    }

    const ESM::RefId& Armor::getDownSoundId(const MWWorld::ConstPtr& ptr) const
    {
        const ESM::RefId es = getEquipmentSkill(ptr, false);
        static const ESM::RefId lightDown = ESM::RefId::stringRefId("Item Armor Light Down");
        static const ESM::RefId mediumDown = ESM::RefId::stringRefId("Item Armor Medium Down");
        static const ESM::RefId heavyDown = ESM::RefId::stringRefId("Item Armor Heavy Down");
        if (es == ESM::Skill::LightArmor)
            return lightDown;
        else if (es == ESM::Skill::MediumArmor)
            return mediumDown;
        else
            return heavyDown;
    }

    VFS::Path::NormalizedView Armor::getInventoryIcon(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        return ref->mBase->mIcon.getNormalized();
    }

    MWGui::ToolTipInfo Armor::getToolTipInfo(const MWWorld::ConstPtr& ptr, int count) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        MWGui::ToolTipInfo info;
        std::string_view name = getName(ptr);
        info.caption = MyGUI::TextIterator::toTagsString(MyGUI::UString(name)) + MWGui::ToolTips::getCountString(count);
        info.icon = ref->mBase->mIcon.getOriginal();

        std::string text;

        // get armor type string (light/medium/heavy)
        std::string typeText;
        const float weight = getWeight(ptr);
        if (weight == 0)
        {
            // no type
        }
        else
        {
            const ESM::RefId armorType = getEquipmentSkill(ptr, true);
            if (armorType == ESM::Skill::LightArmor)
                typeText = "#{sLight}";
            else if (armorType == ESM::Skill::MediumArmor)
                typeText = "#{sMedium}";
            else if (armorType == ESM::Skill::HeavyArmor)
                typeText = "#{sHeavy}";
            // For other skills, just subtitute the skill name
            // Normally you would never see this case, but modding allows getEquipmentSkill() to return any skill.
            else
                typeText = "#{sSkill" + armorType.toString() + "}";
        }

        text += "\n#{sArmorRating}: "
            + MWGui::ToolTips::toString(
                static_cast<int>(getSkillAdjustedArmorRating(ptr, MWMechanics::getPlayer(), true)));

        int remainingHealth = getItemHealth(ptr);
        text += "\n#{sCondition}: " + MWGui::ToolTips::toString(remainingHealth) + "/"
            + MWGui::ToolTips::toString(ref->mBase->mData.mHealth);

        if (!typeText.empty())
        {
            text += "\n#{sWeight}: " + MWGui::ToolTips::toString(weight) + " (";
            text += typeText;
            text += ')';
        }

        text += MWGui::ToolTips::getValueString(ref->mBase->mData.mValue, "#{sValue}");

        if (MWBase::Environment::get().getWindowManager()->getFullHelp())
        {
            info.extra += MWGui::ToolTips::getCellRefString(ptr.getCellRef());
            info.extra += MWGui::ToolTips::getMiscString(ref->mBase->mScript.getRefIdString(), "Script");
        }

        info.enchant = ref->mBase->mEnchant;
        if (!info.enchant.empty())
            info.remainingEnchantCharge = static_cast<int>(ptr.getCellRef().getEnchantmentCharge());

        info.text = std::move(text);

        return info;
    }

    ESM::RefId Armor::getEnchantment(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        return ref->mBase->mEnchant;
    }

    const ESM::RefId& Armor::applyEnchantment(
        const MWWorld::ConstPtr& ptr, const ESM::RefId& enchId, int enchCharge, const std::string& newName) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        ESM::Armor newItem = *ref->mBase;
        newItem.mId = ESM::RefId();
        newItem.mName = newName;
        newItem.mData.mEnchant = enchCharge;
        newItem.mEnchant = enchId;
        const ESM::Armor* record = MWBase::Environment::get().getESMStore()->insert(newItem);
        return record->mId;
    }

    namespace
    {
        float armorRating(const MWWorld::ConstPtr& ptr, const MWWorld::Ptr& actor,
            const ESM::RefId& armorSkillType, const MWWorld::ESMStore* dependencies)
        {
            const auto* ref = ptr.get<ESM::Armor>();
            const float armorSkill = actor.getClass().getSkill(actor, armorSkillType);
            const auto& store = dependencies ? *dependencies : *MWBase::Environment::get().getESMStore();
            if (const auto* native = store.get<ESM4::Armor>().search(ref->mBase->mId);
                native && (native->mGeneralFlags & 0xf000) == ESM4::Armor::TYPE_TES4)
            {
                const auto integer = [](float value) {
                    const double result = std::trunc(double(value));
                    if (!std::isfinite(result) || result < std::numeric_limits<std::int32_t>::min()
                        || result > std::numeric_limits<std::int32_t>::max())
                        throw std::invalid_argument("native armor item skill exceeds int32 domain");
                    return static_cast<std::int32_t>(result);
                };
                std::vector<const ESM4::GameSetting*> settings;
                std::set<ESM::FormId> seen;
                for (const auto& setting : store.get<ESM4::GameSetting>())
                    if (seen.insert(setting.mId).second)
                        settings.push_back(store.get<ESM4::GameSetting>().search(setting.mId));
                const float full = static_cast<float>(native->mData.health);
                const float condition = ptr.getCellRef().getItemCondition(full);
                const float ratio = full == 0.f ? 0.f : static_cast<float>(double(condition) / full);
                const float luck = actor.getClass().getCreatureStats(actor).getAttribute(ESM::Attribute::Luck).getModified();
                return ESM4::armorRating({native->mData.armor, integer(armorSkill), integer(luck), ratio},
                    ESM4::buildArmorRatingSettings(settings), ESM4::buildPhysicalCombatSettings(settings));
            }
            const int baseSkill = store.get<ESM::GameSetting>().find("iBaseArmorSkill")->mValue.getInteger();
            if (ref->mBase->mData.mWeight == 0)
                return static_cast<float>(ref->mBase->mData.mArmor);
            return ref->mBase->mData.mArmor * armorSkill / static_cast<float>(baseSkill);
        }
    }

    float Armor::getSkillAdjustedArmorRating(
        const MWWorld::ConstPtr& ptr, const MWWorld::Ptr& actor, bool useLuaInterfaceIfAvailable) const
    {
        const auto& store = *MWBase::Environment::get().getESMStore();
        if (const auto* native = store.get<ESM4::Armor>().search(ptr.get<ESM::Armor>()->mBase->mId);
            native && (native->mGeneralFlags & 0xf000) == ESM4::Armor::TYPE_TES4)
            return getSkillAdjustedArmorRating(ptr, actor, &store);
        if (useLuaInterfaceIfAvailable && actor == MWMechanics::getPlayer())
        {
            // In this interface call, both objects are effectively const, so stripping Const from the ConstPtr is fine.
            MWWorld::Ptr mutablePtr(
                const_cast<MWWorld::LiveCellRefBase*>(ptr.mRef), const_cast<MWWorld::CellStore*>(ptr.mCell));
            auto res = MWLua::LocalScripts::callPlayerInterface<float>(
                "Combat", "getSkillAdjustedArmorRating", MWLua::LObject(mutablePtr), MWLua::LObject(actor));
            if (res)
                return res.value();
        }

        // Fallback to the old engine implementation when actors don't have their scripts attached yet.

        return armorRating(ptr, actor, getEquipmentSkill(ptr, useLuaInterfaceIfAvailable), nullptr);
    }

    float Armor::getSkillAdjustedArmorRating(const MWWorld::ConstPtr& ptr,
        const MWWorld::Ptr& actor, const MWWorld::ESMStore* dependencies) const
    {
        return armorRating(ptr, actor, getEquipmentSkill(ptr, dependencies), dependencies);
    }

    std::pair<int, std::string_view> Armor::canBeEquipped(const MWWorld::ConstPtr& ptr, const MWWorld::Ptr& npc) const
    {
        return canBeEquipped(ptr, npc, nullptr);
    }

    std::pair<int, std::string_view> Armor::canBeEquipped(const MWWorld::ConstPtr& ptr,
        const MWWorld::Ptr& npc, const MWWorld::ESMStore* dependencies) const
    {
        const MWWorld::InventoryStore& invStore = npc.getClass().getInventoryStore(npc);

        if (getItemHealth(ptr) == 0)
            return { 0, "#{sInventoryMessage1}" };

        // slots that this item can be equipped in
        std::pair<MWWorld::Class::EquipmentSlots, bool> slots = getEquipmentSlots(ptr);

        if (slots.first.empty())
            return { 0, {} };

        // Oblivion actors use the shared TES3 inventory item facades, but
        // their live reference is an ESM4 NPC. Only the TES3 branch may read
        // the TES3 NPC race record here; the common slot/health checks above
        // are valid for both profiles.
        if (npc.getClass().isNpc() && npc.getType() == ESM::REC_NPC_)
        {
            const ESM::RefId& npcRace = npc.get<ESM::NPC>()->mBase->mRace;

            // Beast races cannot equip shoes / boots, or full helms (head part vs hair part)
            const ESM::Race* race = (dependencies ? *dependencies : *MWBase::Environment::get().getESMStore()).get<ESM::Race>().find(npcRace);
            if (race->mData.mFlags & ESM::Race::Beast)
            {
                const auto& parts = ptr.get<ESM::Armor>()->mBase->mParts.mParts;

                for (auto itr = parts.begin(); itr != parts.end(); ++itr)
                {
                    if ((*itr).mPart == ESM::PRT_Head)
                        return { 0, "#{sNotifyMessage13}" };
                    if ((*itr).mPart == ESM::PRT_LFoot || (*itr).mPart == ESM::PRT_RFoot)
                        return { 0, "#{sNotifyMessage14}" };
                }
            }
        }

        for (auto slot = slots.first.begin(); slot != slots.first.end(); ++slot)
        {
            // If equipping a shield, check if there's a twohanded weapon conflicting with it
            if (*slot == MWWorld::InventoryStore::Slot_CarriedLeft)
            {
                MWWorld::ConstContainerStoreIterator weapon
                    = invStore.getSlot(MWWorld::InventoryStore::Slot_CarriedRight);
                if (weapon != invStore.end() && weapon->getType() == ESM::Weapon::sRecordId)
                {
                    const MWWorld::LiveCellRef<ESM::Weapon>* ref = weapon->get<ESM::Weapon>();
                    if (MWMechanics::getWeaponType(ref->mBase->mData.mType)->mFlags & ESM::WeaponType::TwoHanded)
                        return { 3, {} };
                }

                return { 1, {} };
            }
        }
        return { 1, {} };
    }

    std::unique_ptr<MWWorld::Action> Armor::use(const MWWorld::Ptr& ptr, bool force) const
    {
        std::unique_ptr<MWWorld::Action> action = std::make_unique<MWWorld::ActionEquip>(ptr, force);

        action->setSound(getUpSoundId(ptr));

        return action;
    }

    MWWorld::Ptr Armor::copyToCellImpl(const MWWorld::ConstPtr& ptr, MWWorld::CellStore& cell) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        return MWWorld::Ptr(cell.insert(ref), &cell);
    }

    int Armor::getEnchantmentPoints(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();

        return ref->mBase->mData.mEnchant;
    }

    bool Armor::canSell(const MWWorld::ConstPtr& item, int npcServices) const
    {
        return (npcServices & ESM::NPC::Armor)
            || ((npcServices & ESM::NPC::MagicItems) && !getEnchantment(item).empty());
    }

    float Armor::getWeight(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Armor>* ref = ptr.get<ESM::Armor>();
        if (ref->mBase->mId.getIf<ESM::FormId>())
            if (const auto* world = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull()))
                return MWWorld::oblivionQuestItemWeight(*world, ref->mBase->mId, ref->mBase->mData.mWeight);
        return ref->mBase->mData.mWeight;
    }
}

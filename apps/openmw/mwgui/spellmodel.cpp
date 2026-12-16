#include "spellmodel.hpp"
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadench.hpp>

#include <components/debug/debuglog.hpp>
#include <components/misc/utf8stream.hpp>

#include <components/esm3/loadench.hpp>
#include <components/esm3/loadmgef.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"
#include "../mwworld/player.hpp"
#include "../mwworld/oblivioncombatmagic.hpp"
#include "../mwworld/worldimp.hpp"
#include <components/esm4/loadspel.hpp>
#include <cmath>
#include <sstream>

#include "../mwmechanics/creaturestats.hpp"
#include "../mwmechanics/spellutil.hpp"

#include "../mwworld/class.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/inventorystore.hpp"

namespace
{

    bool sortSpells(const MWGui::Spell& left, const MWGui::Spell& right)
    {
        if (left.mType != right.mType)
            return left.mType < right.mType;
        return Misc::StringUtils::ciLess(left.mName, right.mName);
    }

}

namespace MWGui
{

    SpellModel::SpellModel(const MWWorld::Ptr& actor, const std::string& filter)
        : mActor(actor)
        , mFilter(filter)
    {
    }

    SpellModel::SpellModel(const MWWorld::Ptr& actor)
        : mActor(actor)
    {
    }

    bool SpellModel::matchingEffectExists(std::string filter, const ESM::EffectList& effects)
    {
        const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();

        for (const auto& effect : effects.mList)
        {
            ESM::RefId effectId = effect.mData.mEffectID;

            if (!effectId.empty())
            {
                const ESM::MagicEffect* magicEffect = store.get<ESM::MagicEffect>().find(effectId);
                const ESM::Attribute* attribute = store.get<ESM::Attribute>().search(effect.mData.mAttribute);
                const ESM::Skill* skill = store.get<ESM::Skill>().search(effect.mData.mSkill);

                std::string fullEffectName = MWMechanics::getMagicEffectString(*magicEffect, attribute, skill);
                std::string convert = Utf8Stream::lowerCaseUtf8(fullEffectName);
                if (convert.find(filter) != std::string::npos)
                {
                    return true;
                }
            }
        }

        return false;
    }

    void SpellModel::update()
    {
        mSpells.clear();

        auto& world = *MWBase::Environment::get().getWorld();
        if (world.getGameProfile() == ESM::GameProfile::Oblivion)
        {
            const auto* native = dynamic_cast<const MWWorld::World*>(&world);
            if (!native || mActor != world.getPlayerPtr()) return;
            const auto& store = world.getStore();
            const auto filter = Utf8Stream::lowerCaseUtf8(mFilter);
            for (const auto& key : native->getOblivionPlayerKnownSpells())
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
                mSpells.push_back(std::move(entry));
            }
            auto& inventory = mActor.getClass().getInventoryStore(mActor);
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
                mSpells.push_back(std::move(entry));
            }
            std::sort(mSpells.begin(), mSpells.end(), sortSpells);
            return;
        }

        MWMechanics::CreatureStats& stats = mActor.getClass().getCreatureStats(mActor);
        const MWMechanics::Spells& spells = stats.getSpells();

        const MWWorld::ESMStore& esmStore = *MWBase::Environment::get().getESMStore();

        std::string filter = Utf8Stream::lowerCaseUtf8(mFilter);

        for (const ESM::Spell* spell : spells)
        {
            if (spell->mData.mType != ESM::Spell::ST_Power && spell->mData.mType != ESM::Spell::ST_Spell)
                continue;

            std::string name = Utf8Stream::lowerCaseUtf8(spell->mName);

            if (name.find(filter) == std::string::npos && !matchingEffectExists(filter, spell->mEffects))
                continue;

            Spell newSpell;
            newSpell.mName = spell->mName;
            if (spell->mData.mType == ESM::Spell::ST_Spell)
            {
                newSpell.mType = Spell::Type_Spell;
                std::string cost = std::to_string(MWMechanics::calcSpellCost(*spell));
                std::string chance = std::to_string(int(MWMechanics::getSpellSuccessChance(spell, mActor)));
                newSpell.mCostColumn = cost + "/" + chance;
            }
            else
                newSpell.mType = Spell::Type_Power;
            newSpell.mId = spell->mId;

            newSpell.mSelected = (MWBase::Environment::get().getWindowManager()->getSelectedSpell() == spell->mId);
            newSpell.mActive = true;
            newSpell.mCount = 1;
            mSpells.push_back(std::move(newSpell));
        }

        MWWorld::InventoryStore& invStore = mActor.getClass().getInventoryStore(mActor);
        for (MWWorld::ContainerStoreIterator it = invStore.begin(); it != invStore.end(); ++it)
        {
            MWWorld::Ptr item = *it;
            const ESM::RefId& enchantId = item.getClass().getEnchantment(item);
            if (enchantId.empty())
                continue;
            const ESM::Enchantment* enchant = esmStore.get<ESM::Enchantment>().search(enchantId);
            if (!enchant)
            {
                Log(Debug::Warning) << "Warning: Can't find enchantment '" << enchantId << "' on item "
                                    << item.getCellRef().getRefId();
                continue;
            }

            if (enchant->mData.mType != ESM::Enchantment::WhenUsed
                && enchant->mData.mType != ESM::Enchantment::CastOnce)
                continue;

            std::string name = Utf8Stream::lowerCaseUtf8(item.getClass().getName(item));

            if (name.find(filter) == std::string::npos && !matchingEffectExists(filter, enchant->mEffects))
                continue;

            Spell newSpell;
            newSpell.mItem = item;
            newSpell.mId = item.getCellRef().getRefId();
            newSpell.mName = item.getClass().getName(item);
            newSpell.mCount = item.getCellRef().getCount();
            newSpell.mType = Spell::Type_EnchantedItem;
            newSpell.mSelected = invStore.getSelectedEnchantItem() == it;

            // FIXME: move to mwmechanics
            if (enchant->mData.mType == ESM::Enchantment::CastOnce)
            {
                newSpell.mCostColumn = "100/100";
                newSpell.mActive = false;
            }
            else
            {
                if (!item.getClass().getEquipmentSlots(item).first.empty()
                    && item.getClass().canBeEquipped(item, mActor).first == 0)
                    continue;

                int castCost = MWMechanics::getEffectiveEnchantmentCastCost(*enchant, mActor);

                std::string cost = std::to_string(castCost);
                int currentCharge = int(item.getCellRef().getEnchantmentCharge());
                if (currentCharge == -1)
                    currentCharge = MWMechanics::getEnchantmentCharge(*enchant);
                std::string charge = std::to_string(currentCharge);
                newSpell.mCostColumn = cost + "/" + charge;

                newSpell.mActive = invStore.isEquipped(item);
            }
            mSpells.push_back(std::move(newSpell));
        }

        std::stable_sort(mSpells.begin(), mSpells.end(), sortSpells);
    }

    size_t SpellModel::getItemCount() const
    {
        return mSpells.size();
    }

    SpellModel::ModelIndex SpellModel::getSelectedIndex() const
    {
        ModelIndex selected = -1;
        for (SpellModel::ModelIndex i = 0; i < int(getItemCount()); ++i)
        {
            if (getItem(i).mSelected)
            {
                selected = i;
                break;
            }
        }
        return selected;
    }

    Spell SpellModel::getItem(ModelIndex index) const
    {
        if (index < 0 || index >= int(mSpells.size()))
            throw std::runtime_error("invalid spell index supplied");
        return mSpells[index];
    }

}

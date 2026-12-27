#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include "inventory.hpp"
#include "oblivionownership.hpp"

#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <apps/openmw/mwworld/inventoryrules.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include "oblivionprofileservices.hpp"
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadench.hpp>

namespace Oblivion
{
    namespace
    {
        using namespace MWWorld;

        // Scripted quest flags can change after the base sum has been cached.
        float weightForFlags(const auto& lists, float weight)
        {
            if ((!lists.mArmors.mList.empty() || !lists.mBooks.mList.empty() || !lists.mClothes.mList.empty()
                    || !lists.mMiscItems.mList.empty() || !lists.mWeapons.mList.empty()))
                if (const auto* world = dynamic_cast<const World*>(MWBase::Environment::get().getWorldOrNull());
                    world && !MWWorld::Game::questItemFlags(*world).empty())
                {
                    for (const auto& armor : lists.mArmors.mList)
                    {
                        const float projected = armor.mBase->mData.mWeight;
                        weight += armor.mRef.getCount() * (oblivionQuestItemWeight(*world, armor.mBase->mId, projected) - projected);
                    }
                    for (const auto& book : lists.mBooks.mList)
                        weight += book.mRef.getCount() * (MWWorld::Game::bookWeight(*world, *book.mBase) - book.mBase->mData.mWeight);
                    for (const auto& clothing : lists.mClothes.mList)
                    {
                        const float projected = clothing.mBase->mData.mWeight;
                        weight += clothing.mRef.getCount()
                            * (oblivionQuestItemWeight(*world, clothing.mBase->mId, projected) - projected);
                    }
                    for (const auto& item : lists.mMiscItems.mList)
                    {
                        const float projected = item.mBase->mData.mWeight;
                        const float current = item.mBase->mData.mFlags & ESM::Miscellaneous::Key
                            ? MWWorld::Game::keyWeight(*world, *item.mBase) : oblivionQuestItemWeight(*world, item.mBase->mId, projected);
                        weight += item.mRef.getCount() * (current - projected);
                    }
                    for (const auto& weapon : lists.mWeapons.mList)
                    {
                        const float projected = weapon.mBase->mData.mWeight;
                        weight += weapon.mRef.getCount() * (oblivionQuestItemWeight(*world, weapon.mBase->mId, projected) - projected);
                    }
                }
            return weight;
        }

        bool stacks(const ConstPtr& ptr1, const ConstPtr& ptr2)
        {
            return ptr1.getCellRef().getOwner() == ptr2.getCellRef().getOwner()
                && ptr1.getCellRef().getNativeOwnershipRank() == ptr2.getCellRef().getNativeOwnershipRank()
                && !ptr1.getCellRef().getNativeBoundSource() && !ptr2.getCellRef().getNativeBoundSource()
                && ptr1.getCellRef().getNativeScriptOwner().isNull()
                && ptr2.getCellRef().getNativeScriptOwner().isNull()
                && ptr1.getCellRef().getNativeWeaponPoison().isNull()
                && ptr2.getCellRef().getNativeWeaponPoison().isNull()
                && ptr1.getCellRef().getNativeSoulLevel() == ptr2.getCellRef().getNativeSoulLevel()
                && ptr1.getCellRef().getNativeOwnershipGlobal() == ptr2.getCellRef().getNativeOwnershipGlobal()
                && ptr1.getCellRef().getNativeItemScale() == ptr2.getCellRef().getNativeItemScale();
        }

        std::unique_ptr<EquipmentNotification> prepareUnequip(const Ptr& actor, const Ptr& item)
        {
            if (item.getCellRef().getNativeScriptOwner().isNull()) return {};
            auto* world = dynamic_cast<MWWorld::World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
            auto* scripts = world ? MWWorld::scriptHost(*world) : nullptr;
            if (!scripts) return {};
            auto event = scripts->prepareInventoryUnequip(actor, item);
            if (!event) return {};
            return MWWorld::Game::prepareEquipmentNotification(*world, std::move(event));
        }

        void releaseRightHand(const Ptr& owner)
        {
            // Cancel the staff release before replacing its physical stack.
            auto* world = dynamic_cast<MWWorld::World*>(static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
            if (world && world->getGameProfile() == ESM::GameProfile::Oblivion)
                if (auto* combat = MWMechanics::combatService(*world))
                {
                    const auto actor = owner == world->getPlayerPtr() ? ESM::FormKey::dynamic("player", 1)
                        : owner.getCellRef().getFormKey();
                    if (const auto* cast = combat->findSpellCast(actor);
                        cast && world->getStore().get<ESM4::Enchantment>().search(cast->mSpell))
                        combat->cancelSpellCast(actor);
                }
        }

        std::pair<ESM::RefId, int> project(const ESMStore& store, const ESMStore* incoming, const ESM::RefId& id)
        {
            const ESM::RefId sharedId = OblivionProfileServices::sharedItemId(store, id);
            // Match live projected-facade precedence, excluding outgoing
            // overrides during preparation (including lockpick/repair facades).
            const auto has = [&]<class T>() {
                return incoming ? store.searchForRestore<T>(sharedId, *incoming) != nullptr
                                : store.get<T>().search(sharedId) != nullptr;
            };
            const int sharedType = has.template operator()<ESM::Potion>() ? ESM::REC_ALCH
                : has.template operator()<ESM::Apparatus>() ? ESM::REC_APPA
                : has.template operator()<ESM::Armor>() ? ESM::REC_ARMO
                : has.template operator()<ESM::Book>() ? ESM::REC_BOOK
                : has.template operator()<ESM::Clothing>() ? ESM::REC_CLOT
                : has.template operator()<ESM::Ingredient>() ? ESM::REC_INGR
                : has.template operator()<ESM::Lockpick>() ? ESM::REC_LOCK
                : has.template operator()<ESM::Repair>() ? ESM::REC_REPA
                : has.template operator()<ESM::Light>() ? ESM::REC_LIGH
                : has.template operator()<ESM::Weapon>() ? ESM::REC_WEAP
                : has.template operator()<ESM::Miscellaneous>() ? int(ESM::REC_MISC) : 0;
            return { sharedId, sharedType };
        }
    }

    const MWWorld::InventoryRules& inventoryRules()
    {
        static constexpr MWWorld::InventoryRules rules{
            .mWeight = weightForFlags,
            .mStacks = stacks,
            .mChanged = MWWorld::notifyOblivionInventoryChange,
            .mEquipped = [](const MWWorld::Ptr& actor, const MWWorld::Ptr& item) {
                if (auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull()))
                    MWWorld::Game::notifyItemEquipped(*world, actor, item);
            },
            .mPrepareUnequip = prepareUnequip,
            .mReleaseRightHand = releaseRightHand,
            .mSlots = [](const MWWorld::Ptr& item, int slot) {
                auto& world = static_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
                return MWWorld::Game::equipmentSlots(world, item, slot);
            },
            .mProject = project,
            .mKeepOwnership = true,
            .mReceive = MWWorld::receiveOblivionItem,
        };
        return rules;
    }
}

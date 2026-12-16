#include <games/oblivion/world/playerstate.hpp>
#include <apps/openmw/mwworld/legacydeathmarker.hpp>
#include "classrules.hpp"
#include "../scripts/oblivionscriptmanager.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/luamanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwclass/actorrules.hpp>
#include <apps/openmw/mwmechanics/oblivioncombat.hpp>
#include <apps/openmw/mwmechanics/oblivionmelee.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <apps/openmw/mwworld/oblivionactorstats.hpp>
#include <apps/openmw/mwworld/oblivioncombatmagic.hpp>
#include <apps/openmw/mwworld/oblivioninventoryidentity.hpp>
#include <apps/openmw/mwworld/oblivionprofileservices.hpp>
#include <apps/openmw/mwworld/player.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadweap.hpp>
#include <components/esm4/playermechanics.hpp>
#include <components/esm4/weaponpoison.hpp>

#include <cmath>

namespace Oblivion
{
    const MWClass::ActorRules& classRules()
    {
        static const MWClass::ActorRules rules{
            .mRebuild = [](MWBase::World& world, const ESM::NPC& npc, const ESM::RefId& sign,
                            const ESM::Class* custom, MWClass::CharacterChange change) {
                std::uint8_t flags = 0;
                switch (change)
                {
                    case MWClass::CharacterChange::Rebuild: break;
                    case MWClass::CharacterChange::Race: flags = 0x02; break;
                    case MWClass::CharacterChange::Class: flags = 0x04; break;
                    case MWClass::CharacterChange::BirthSign: flags = 0x08; break;
                }
                static_cast<MWWorld::World&>(world).replaceOblivionPlayerCharacter(npc, sign, custom, flags);
            },
            .mWalkSpeed = &ESM4::playerWalkSpeed,
            .mRunSpeed = &ESM4::playerRunSpeed,
            .mJumpVelocity = [](float skill, float encumbrance, float capacity, float fatigue) {
                return ESM4::playerJumpVelocity(skill, encumbrance, capacity) * std::sqrt(fatigue);
            },
            .mSwimAtLandSpeed = true,
            .mInventoryWeight = [](MWBase::World& world, const MWWorld::Ptr& ptr, float weight) {
                if (ptr.getType() != ESM::REC_NPC_4)
                    return weight;
                return ptr == world.getPlayerPtr() ? MWMechanics::oblivionInventoryWeight(world, ptr)
                                                   : MWMechanics::oblivionNpcEncumbrance(world, ptr);
            },
            .mPlayerEncumbrance = [](MWBase::World& world) {
                return static_cast<MWWorld::World&>(world).getOblivionPlayerEncumbrance();
            },
            .mPlayerArmor = &MWMechanics::oblivionArmorRating,
            .mConsume = [](MWBase::World& world, const MWWorld::Ptr& item, const MWWorld::Ptr& actor) {
                if (!item.isEmpty() && item.getClass().getType() == ESM::REC_INGR)
                    return MWWorld::consumeOblivionIngredient(world, item, actor);
                return static_cast<MWWorld::World&>(world).consumeOblivionPotion(item, actor);
            },
        };
        return rules;
    }
}

namespace MWWorld
{
    bool World::replaceOblivionPlayerCharacter(const ESM::NPC& candidate, const ESM::RefId& birthSign,
        const ESM::Class* customClass, std::uint8_t characterGenerationFlags)
    {
        if (!getOblivionCombatService() || !mPlayer)
            return false;
        if (characterGenerationFlags & ~0x0f)
            throw std::invalid_argument("invalid native Player character-generation flags");
        static_assert(std::is_nothrow_copy_assignable_v<ESM::RefId>);
        auto metadata = mStore.preparePlayerRecord(candidate, customClass);
        const auto& proposed = metadata.player();
        const auto stats = resolveOblivionPlayerCharacterBaseStats(mStore, proposed.mRace, proposed.mClass,
            !proposed.isMale(), proposed.mNpdt.mLevel, metadata.customClass());
        const auto spells = resolveOblivionPlayerSpellInputs(mStore, proposed.mRace, birthSign);
        std::vector<MWMechanics::OblivionPassiveEffectIdentity> removalOrder;
        const auto actor = ESM::FormKey::dynamic("player", 1);
        if (const auto* previous = getOblivionCombatService()->findActorValues(actor))
        {
            if (!previous->mPassiveAbilities)
                throw std::invalid_argument("unknown native Player passive ownership during character choice");
            removalOrder = resolveOblivionPlayerPassiveRemovalOrder(mStore, *previous->mPassiveAbilities);
        }
        const auto settings = resolveOblivionPlayerDynamicBaseSettings(mStore);
        const bool essential = (proposed.mFlags & ESM::NPC::Essential) != 0;
        const auto recovery = essential
            ? resolveOblivionEssentialRecoverySettings(mStore) : ESM4::EssentialRecoverySettings{};
        ESM4::RuntimeReferenceState* reference = nullptr;
        if (activeSnapshot())
            for (auto& saved : activeSnapshot()->mReferences)
                if (saved.mKey == actor)
                {
                    reference = &saved;
                    break;
                }
        const auto marker = findLegacyDeathMarker(reference);
        std::optional<bool> legacyDead;
        if (marker)
        {
            const auto* dead = std::get_if<bool>(&(*marker)->second);
            if (!dead)
                throw std::invalid_argument("invalid legacy native Player death marker");
            legacyDead = *dead;
        }
        getOblivionCombatService()->initializePlayerCharacter(*mPlayer, mStore, stats, spells.mPassiveAbilities,
            removalOrder, settings, essential, recovery, getGodModeState(), legacyDead);
        // All allocating/validating work is finished. Publish metadata before
        // returning to any rendering, scripts, UI or actor-update callbacks.
        mPlayer->set(metadata.commit());
        mPlayer->setBirthSign(birthSign);
        Oblivion::playerState(*mPlayer).markCharacterGeneration(characterGenerationFlags);
        if (marker)
            reference->mCustomState.erase(*marker);
        return true;
    }

    bool World::consumeOblivionPotion(const Ptr& item, const Ptr& actor)
    {
        if (!getOblivionCombatService() || actor.isEmpty() || item.isEmpty() || item.getCellRef().getCount() < 1
            || item.getCellRef().getNativeBoundSource()
            || item.getContainerStore() != &actor.getClass().getContainerStore(actor))
            return false;
        const auto* potion = mStore.get<ESM4::Potion>().search(item.getCellRef().getRefId());
        const auto generated = OblivionInventory::sharedKey(item.getCellRef().getRefId());
        const bool crafted = generated && OblivionProfileServices::isCraftedWeaponPoison(mStore, *generated);
        if (!potion && !crafted) return false;
        if (const auto identity = mStore.get<ESM4::Potion>().findFormKey(item.getCellRef().getRefId()))
            if (const auto* winner = mStore.getFormKeyIndex().winner(*identity);
                winner && (winner->mDeleted || winner->mRecordType != ESM4::REC_ALCH))
                return false;
        const bool scriptedPoison = potion && scriptHost(*this)
            && scriptHost(*this)->supportsScriptedWeaponPoison(*potion);
        if (crafted || ESM4::instantWeaponPoisonDamage(*potion) || scriptedPoison)
        {
            if (actor != getPlayerPtr() || (potion && !potion->mScriptId.isZeroOrUnset())
                || !item.getCellRef().getNativeScriptOwner().isNull()) return false;
            const auto poison = crafted ? generated : mStore.get<ESM4::Potion>().findFormKey(item.getCellRef().getRefId());
            if (!poison || !ESM4::weaponPoisonIdentity(*poison)) return false;
            auto& inventory = actor.getClass().getInventoryStore(actor);
            const auto equipped = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            if (equipped == inventory.end()) return false;
            const Ptr weapon = *equipped;
            const auto nativeId = OblivionProfileServices::nativeItemId(mStore, weapon.getCellRef().getRefId());
            const auto* form = nativeId.getIf<ESM::FormId>();
            const auto* definition = form ? mStore.get<ESM4::Weapon>().search(*form) : nullptr;
            if (!definition || (definition->mData.type > 3 && !(scriptedPoison && definition->mData.type == 5))
                || weapon.getCellRef().getCount() != 1
                || weapon.getCellRef().getNativeBoundSource()
                || !weapon.getCellRef().getNativeWeaponPoison().isNull()) return false;
            auto debit = inventory.prepareItemRemoval(item, 1);
            auto weaponLease = inventory.prepareItemRemoval(weapon, 1);
            if (debit->getCount() != 1 || !debit->isValid() || !weaponLease->isValid()) return false;
            auto coating = *poison;
            // Validate and allocate before the modal callback boundary and final publication.
            auto staged = weapon.getCellRef();
            staged.setNativeWeaponPoison(coating);
            if (!mOblivionDynamicReferenceIdentity)
                mOblivionDynamicReferenceIdentity = std::make_shared<const char>(0);
            const std::weak_ptr<const char> identity = mOblivionDynamicReferenceIdentity;
            const auto* stateOwner = activeSnapshot();
            auto windows = MWBase::Environment::get().getWindowManager();
            const auto prompt = definition->mData.type == 5 ? "Poison your next shot with " : "Apply poison to ";
            windows->interactiveMessageBox(prompt + std::string(weapon.getClass().getName(weapon)) + "?",
                {"Yes", "No"}, true, 1);
            const int choice = windows->readPressedButton();
            if (identity.expired() || getPlayerPtr() != actor || activeSnapshot() != stateOwner)
                return true;
            if (choice != 0) return true;
            const auto current = inventory.getSlot(InventoryStore::Slot_CarriedRight);
            if (current == inventory.end() || *current != weapon
                || !weaponLease->isValid() || !debit->isValid()) return true;
            mWorldModel.registerPtr(item);
            // Both changes precede observers, without allocation or callbacks.
            weapon.getCellRef().swapNativeWeaponPoison(coating);
            if (!debit->commit()) std::terminate();
            Log(Debug::Info) << "TES4 weapon poison applied: poison=" << poison->serialize()
                << " weapon=" << weapon.getCellRef().getRefId().toDebugString() << " count=1";
            MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
            debit->notify();
            return true;
        }
        if (consumeOblivionPotionAttributes(*this, item, actor)) return true;
        if (consumeOblivionPotionLight(*this, item, actor, *potion)) return true;
        if (consumeOblivionSharedPotionEffect(*this, item, actor, *potion)) return true;
        if (scriptHost(*this) && scriptHost(*this)->consumeInstantScriptedPotion(item, actor, *potion))
            return true;
        const auto amounts = resolveOblivionPotionRestoration(mStore, *potion);
        if (!amounts) return false;
        const bool player = actor == getPlayerPtr();
        const auto key = player ? ESM::FormKey::dynamic("player", 1) : actor.getCellRef().getFormKey();
        if (!getOblivionCombatService()->findActorValues(key)) return false;
        auto adoption = getOblivionCombatService()->guardLifeAdoption(actor, player ? mPlayer.get() : nullptr);
        adoptOblivionActorLife(actor);
        if (!getOblivionCombatService()->restorePotionResources(actor, player ? mPlayer.get() : nullptr, *amounts,
                resolveOblivionPlayerDynamicBaseSettings(mStore)))
            return false;
        adoption.commit();
        mWorldModel.registerPtr(item);
        MWBase::Environment::get().getLuaManager()->itemConsumed(item, actor);
        actor.getClass().getContainerStore(actor).remove(item, 1);
        return true;
    }
}

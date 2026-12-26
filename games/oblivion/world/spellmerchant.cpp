#include "spellmerchant.hpp"

#include "game.hpp"
#include "merchantterms.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/inventorystore.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadspel.hpp>
#include <games/oblivion/state/runtimestate.hpp>

#include <algorithm>
#include <limits>
#include <set>

namespace MWWorld
{
    std::vector<SpellOffer> spellOffers(World& world, const Ptr& actor, int haggle)
    {
        std::vector<SpellOffer> result;
        if (actor.isEmpty() || actor.getType() != ESM::REC_NPC_4 || actor.getClass().getCreatureStats(actor).isDead())
            return result;
        const auto* npc = actor.get<ESM4::Npc>()->mBase;
        if (!(npc->mAIData.aiFlags & ESM::NPC::Spells))
            return result;
        const auto terms = merchantTerms(world, actor);
        if (!terms)
            return result;

        const auto& spells = world.getStore().get<ESM4::Spell>();
        const auto known = Game::getPlayerKnownSpells(world);
        std::set<ESM::FormKey> seen(known.begin(), known.end());
        for (const auto id : npc->mSpell)
        {
            const auto* spell = spells.search(id);
            if (!spell || !spell->mData || spell->mData->mType != ESM4::SpellData::Spell
                || (spell->mFlags & ESM4::Rec_Deleted) || spell->mEffects.empty() || spell->mFullName.empty())
                continue;
            const auto key = spells.findFormKey(ESM::RefId(id));
            if (!key || !key->isContent() || !seen.insert(*key).second)
                continue;
            // Price the recorded base cost independently of the buyer's
            // current casting cost. Bargain with the same slider as goods.
            constexpr unsigned goldPerPoint = 3;
            if (spell->mData->mCost > std::numeric_limits<int>::max() / goldPerPoint)
                continue;
            const int value = static_cast<int>(std::max(1u, spell->mData->mCost) * goldPerPoint);
            const int price = terms->unitPrice(value, true, haggle);
            if (price > 0)
                result.push_back({ *key, price, haggle });
        }
        return result;
    }

    bool purchaseSpell(World& world, const Ptr& actor, const SpellOffer& offer)
    {
        const auto choices = spellOffers(world, actor, offer.mHaggle);
        if (std::ranges::find(choices, offer) == choices.end())
            return false;
        const auto terms = merchantTerms(world, actor);
        if (!terms || !terms->accepts(offer.mHaggle))
            return false;
        const auto player = world.getPlayerPtr();
        auto& inventory = player.getClass().getInventoryStore(player);
        auto payment = inventory.prepareItemRemoval(ContainerStore::sGoldId, offer.mPrice);
        if (payment->getCount() != offer.mPrice || !payment->isValid())
            return false;

        // Match scripted AddSpell's ownership, including explicit removals.
        // Allocate before the debit and notify only after both changes.
        auto& state = world.runtimeStorage()->mSnapshots.mActive;
        if (!state)
            state = std::make_unique<ESM4::RuntimeState>(Game::captureRuntimeState(world));
        auto prepared = state->mPlayerSpellOverrides;
        prepared[offer.mSpell] = true;
        if (!payment->commit())
            return false;
        state->mPlayerSpellOverrides.swap(prepared);
        state->mVersion = ESM4::CurrentRuntimeStateVersion;
        Log(Debug::Info) << "TES4 spell purchase: spell=" << offer.mSpell.serialize() << " price=" << offer.mPrice;
        payment->notify();
        if (auto* windows = MWBase::Environment::get().getWindowManagerOrNull())
            windows->updateSpellWindow();
        return true;
    }
}

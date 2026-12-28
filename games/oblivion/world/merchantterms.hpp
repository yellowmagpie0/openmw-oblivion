#pragma once

#include <games/oblivion/rules/inventorymechanics.hpp>

#include <optional>

namespace ESM
{
    class RefId;
}

namespace ESM4
{
    struct Weapon;
}

namespace MWWorld
{
    class Ptr;
    class World;
    class ESMStore;

    float oblivionChargePerUse(const ESMStore& store, const ESM::RefId& id, const ESM4::Weapon& weapon);
    int oblivionItemValue(const ESMStore& store, const ESM::RefId& id, int base);
    int oblivionTradeValue(const ESMStore& store, const Ptr& item);

    // Both the menu and the atomic stock transaction resolve a fresh quote.
    // Never take the displayed price, available funds or disposition on trust.
    bool canOfferMerchantItem(World& world, const Ptr& merchant, const Ptr& item, bool buying);
    std::optional<ESM4::BarterTerms> merchantTerms(World& world, const Ptr& merchant);
}

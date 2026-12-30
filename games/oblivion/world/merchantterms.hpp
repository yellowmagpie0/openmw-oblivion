#pragma once

#include <games/oblivion/rules/inventorymechanics.hpp>

#include <optional>

namespace ESM
{
    class RefId;
    struct FormKey;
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

    inline constexpr char InvestmentGoldKey[] = "native.merchant.investment";
    int merchantInvestment(const World& world, const ESM::FormKey& merchant);
    int merchantBudget(const World& world, const ESM::FormKey& merchant);
    int merchantBudget(const World& world, const Ptr& merchant);
    bool playerTradesAllGoods(const World& world);

    float oblivionChargePerUse(const ESMStore& store, const ESM::RefId& id, const ESM4::Weapon& weapon);
    int oblivionItemValue(const ESMStore& store, const ESM::RefId& id, int base);
    int oblivionTradeValue(const World& world, const Ptr& item, bool playerBuys);

    // Both the menu and the atomic stock transaction resolve a fresh quote.
    // Never take the displayed price, available funds or disposition on trust.
    // A newly sold scripted item needs its own locals before it can run OnAdd.
    bool startsPurchaseScript(World& world, const Ptr& item);
    bool canOfferMerchantItem(World& world, const Ptr& merchant, const Ptr& item, bool buying);
    std::optional<ESM4::BarterTerms> merchantTerms(World& world, const Ptr& merchant);
}

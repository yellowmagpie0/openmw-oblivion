#pragma once

#include "magicaltar.hpp"

#include <apps/openmw/mwworld/ptr.hpp>

namespace ESM
{
    struct Enchantment;
}

namespace MWWorld
{
    // Preserve the generated item's own identity for inventories and hotkeys.
    // Use the original item only for native properties absent from the projection.
    const ESM::Enchantment* itemEnchantment(
        const ESMStore& store, const ESM::RefId& item, const ESMStore* incoming = nullptr);
    ESM::RefId equipmentBase(const ESMStore& store, const ESM::RefId& item, const ESMStore* incoming = nullptr);

    void validateEquipment(const ESMStore& store, const Ptr& item, float charge, const ESMStore* incoming);

    struct Enchantable
    {
        Ptr mItem;
        ESM4::AltarKind mKind;
        bool mEquipped;
    };

    struct EnchantingMaterials
    {
        std::vector<Enchantable> mItems;
        std::vector<std::pair<Ptr, int>> mGems;
    };

    struct Sigil
    {
        std::vector<ESM4::SpellEffect> mEffects;
        int mUses = 0;

        std::vector<ESM4::SpellEffect> forItem(ESM4::AltarKind type) const;
    };

    EnchantingMaterials enchantingMaterials(World& world);
    Sigil sigilStone(World& world, const Ptr& stone);
    void damageEnchantedTargetEquipment(World& world, const Ptr& target, const ESM4::SpellEffect& effect);
    std::optional<ESM4::DesignQuote> sigilQuote(const MagicAltar& altar, const Sigil& stone, ESM4::AltarKind type);
    bool enchantItem(World& world, const Ptr& item, const Ptr& material, std::string name,
        std::span<const ESM4::SpellEffect> effects, const ESM4::DesignQuote& expected);
}

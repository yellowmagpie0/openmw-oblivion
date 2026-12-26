#pragma once

#include <games/oblivion/rules/magicdesign.hpp>

#include <string>

namespace ESM
{
    struct Spell;
}

namespace MWWorld
{
    class ESMStore;
    class World;

    struct MagicAltar
    {
        ESM4::AltarSettings mSettings;
        std::vector<ESM4::MagicDesign> mDefinitions;
        std::vector<ESM4::MagicDesign> mKnown;
        int mGold = 0;
    };

    MagicAltar magicAltar(World& world);
    std::vector<ESM4::MagicDesign> magicDefinitions(const ESMStore& store);
    ESM4::AltarSettings altarSettings(World& world);
    const ESM::Spell* customSpell(
        const ESMStore& store, const ESM::FormKey& key, const ESMStore* incoming = nullptr);
    bool makeSpell(World& world, std::string name, std::span<const ESM4::SpellEffect> effects,
        const ESM4::DesignQuote& expected);
}

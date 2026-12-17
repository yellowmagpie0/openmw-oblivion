#pragma once

#include <cstdint>

namespace ESM4::PackageFilter
{
    // TES4 PACK object-type values. Zero leaves the target unrestricted.
    enum ObjectType : std::uint32_t
    {
        Unfiltered = 0,
        Activator = 1,
        Apparatus = 2,
        Armor = 3,
        Book = 4,
        Clothing = 5,
        Container = 6,
        Door = 7,
        Ingredient = 8,
        Light = 9,
        Miscellaneous = 10,
        Flora = 11,
        Furniture = 12,
        Weapon = 13,
        Ammunition = 14,
        Npc = 15,
        Creature = 16,
        SoulGem = 17,
        Key = 18,
        Alchemy = 19,
        Food = 20,
        CombatWearable = 21,
        Wearable = 22,
        WeaponWithoutSubtype = 23,
        MeleeWeapon = 24,
        RangedWeapon = 25,
        Spell = 26,
        TargetSpell = 27,
        TouchSpell = 28,
        SelfSpell = 29,
        AlterationSpell = 30,
        ConjurationSpell = 31,
        DestructionSpell = 32,
        IllusionSpell = 33,
        MysticismSpell = 34,
        RestorationSpell = 35,
        Count
    };
}

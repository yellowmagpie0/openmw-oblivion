#include "classes.hpp"

#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadalch.hpp>
#include <components/esm4/loadammo.hpp>
#include <components/esm4/loadappa.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadbook.hpp>
#include <components/esm4/loadclot.hpp>
#include <components/esm4/loadcont.hpp>
#include <components/esm4/loadcrea.hpp>
#include <components/esm4/loaddoor.hpp>
#include <components/esm4/loadflor.hpp>
#include <components/esm4/loadfurn.hpp>
#include <components/esm4/loadimod.hpp>
#include <components/esm4/loadingr.hpp>
#include <components/esm4/loadkeym.hpp>
#include <components/esm4/loadligh.hpp>
#include <components/esm4/loadmisc.hpp>
#include <components/esm4/loadmstt.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadscol.hpp>
#include <components/esm4/loadsgst.hpp>
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadstat.hpp>
#include <components/esm4/loadterm.hpp>
#include <components/esm4/loadtree.hpp>
#include <components/esm4/loadweap.hpp>

#include <apps/openmw/mwclass/classes.hpp>
#include <apps/openmw/mwclass/esm4base.hpp>
#include <games/oblivion/classes/oblivionnpc.hpp>
#include <games/oblivion/classes/oblivionlight.hpp>

#include "esm4furniture.hpp"
#include "esm4interactive.hpp"

namespace Oblivion
{
    void registerClasses()
    {
        MWClass::registerTES3Classes();

        using namespace MWClass;
        ESM4Activator::registerSelf();
        ESM4Takeable<ESM4::Ammunition>::registerSelf();
        ESM4Takeable<ESM4::Apparatus>::registerSelf();
        ESM4Takeable<ESM4::Armor>::registerSelf();
        ESM4Book::registerSelf();
        ESM4Takeable<ESM4::Clothing>::registerSelf();
        ESM4Creature::registerSelf();
        ESM4Container::registerSelf();
        ESM4Door::registerSelf();
        ESM4Flora::registerSelf();
        ESM4Furniture::registerSelf();
        ESM4Takeable<ESM4::Ingredient>::registerSelf();
        ESM4Named<ESM4::ItemMod>::registerSelf();
        ESM4Takeable<ESM4::Key>::registerSelf();
        OblivionLight::registerSelf();
        ESM4Takeable<ESM4::MiscItem>::registerSelf();
        ESM4Named<ESM4::MovableStatic>::registerSelf();
        OblivionNpc::registerSelf();
        ESM4Takeable<ESM4::Potion>::registerSelf();
        ESM4Takeable<ESM4::SigilStone>::registerSelf();
        ESM4Takeable<ESM4::SoulGem>::registerSelf();
        ESM4Static::registerSelf();
        ESM4Named<ESM4::StaticCollection>::registerSelf();
        ESM4Named<ESM4::Terminal>::registerSelf();
        ESM4Tree::registerSelf();
        ESM4Takeable<ESM4::Weapon>::registerSelf();
    }
}

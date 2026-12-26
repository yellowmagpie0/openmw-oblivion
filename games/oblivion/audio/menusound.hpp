#pragma once

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/loadsoun.hpp>

namespace Oblivion
{
    inline void playMenuSound(const MWWorld::ESMStore& store, std::string_view editorId)
    {
        if (const auto key = store.findEsm4FormKey(editorId))
            if (const auto* sound = store.search<ESM4::Sound>(*key))
                MWBase::Environment::get().getWindowManager()->playSound(ESM::RefId(sound->mId));
    }
}

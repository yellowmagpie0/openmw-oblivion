#include "loading.hpp"

#include <apps/openmw/mwworld/cell.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/esm4/common.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadlscr.hpp>
#include <components/misc/rng.hpp>
#include <components/vfs/manager.hpp>

#include <vector>

namespace Oblivion::Ui
{
    MWGui::LoadingImage loadingImage(
        const MWWorld::ESMStore& store, const VFS::Manager& vfs, const MWWorld::Cell* cell)
    {
        const auto& screens = store.get<ESM4::LoadScreen>();
        const auto* destination = cell && cell->isEsm4() ? &cell->getEsm4() : nullptr;
        std::vector<const ESM4::LoadScreen*> general;
        std::vector<const ESM4::LoadScreen*> local;
        for (const auto& entry : screens)
        {
            if (entry.mIcon.empty() || (entry.mFlags & ESM4::Rec_Deleted) || screens.search(entry.mId) != &entry)
                continue;
            if (entry.mLocations.empty())
                general.push_back(&entry);
            else if (destination && entry.matches(
                         destination->mFormKey, destination->mParentKey, destination->mX, destination->mY))
                local.push_back(&entry);
        }
        // Keep illustration and text together. Fall back to an unrestricted
        // record if a plugin points to a missing location-specific texture.
        for (auto* pool : { &local, &general })
        {
            while (!pool->empty())
            {
                auto& choice = (*pool)[Misc::Rng::rollDice(pool->size())];
                const VFS::Path::Normalized texture("textures/" + choice->mIcon);
                if (vfs.exists(texture))
                    return { texture.value(), choice->mDescription };
                choice = pool->back();
                pool->pop_back();
            }
        }
        return {};
    }
}

#include <games/oblivion/world/game.hpp>
#include <games/oblivion/mechanics/oblivionquestguidance.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>

#include <algorithm>
#include <deque>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <tuple>

#include <components/esm4/aiconditions.hpp>
#include <games/oblivion/rules/cellcondition.hpp>
#include <games/oblivion/rules/crimerules.hpp>
#include <components/esm4/loadacti.hpp>
#include <components/esm4/loadglob.hpp>
#include <components/esm4/loadnpc.hpp>
#include <components/esm4/loadqust.hpp>
#include <components/esm/util.hpp>
#include <components/esm4/loadscpt.hpp>
#include <components/esm4/loadwrld.hpp>
#include <games/oblivion/rules/runtimereferences.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include "oblivioncombat.hpp"

#include <apps/openmw/mwworld/class.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <apps/openmw/mwworld/worldspaceutils.hpp>

namespace MWMechanics
{
    bool OblivionAiService::referenceInCell(const ESM::FormKey& reference, const ESM::FormKey& cell) const
    {
        const auto key = ESM4::runtimeReferenceKey(reference);
        ESM::FormKey actual;
        // An offscreen trip can finish before the resident pointer changes cells.
        if (const auto it = mActors.find(key); it != mActors.end() && it->second.mAbstractPositionDirty)
            actual = it->second.mState.mLastValidCell;
        if (actual.isNull())
        {
            const auto ptr = loadedPtrFor(key);
            if (!ptr.isEmpty())
            {
                if (!ptr.isInCell() || ptr.getBase()->isDeleted())
                    return false;
                actual = cellKey(ptr);
            }
            else if (const auto* actor = state(key); actor && !actor->mLastValidCell.isNull())
                actual = actor->mLastValidCell;
            else if (const auto* saved = savedReferenceState(key))
            {
                if (saved->mDeleted)
                    return false;
                actual = saved->mCell;
            }
            else if (const auto it = mUnloadedLocationByReference.find(key); it != mUnloadedLocationByReference.end())
                actual = mUnloadedLocations[it->second].mCell;
        }
        const auto& cells = mWorld.getStore().get<ESM4::Cell>();
        return ESM4::cellConditionMatches(cells.search(actual), cells.search(cell));
    }

    std::vector<ESM::FormKey> OblivionAiService::nearbyMapMarkers(const MWWorld::Ptr& player, float radius) const
    {
        std::vector<ESM::FormKey> result;
        if (player.isEmpty() || !player.isInCell() || !player.getCell()->isExterior() || radius <= 0)
            return result;
        const auto& space = player.getCell()->getCell()->getWorldSpace();
        const auto position = player.getRefData().getPosition().asVec3();
        for (const auto index : mNamedMapMarkers)
        {
            const auto& marker = mUnloadedLocations[index];
            if ((marker.mPosition - position).length2() >= radius * radius)
                continue;
            const auto* cell = mWorld.getStore().search<ESM4::Cell>(marker.mCell);
            if (cell && cell->isExterior() && cell->mParent == space)
                result.push_back(marker.mReference);
        }
        return result;
    }

}

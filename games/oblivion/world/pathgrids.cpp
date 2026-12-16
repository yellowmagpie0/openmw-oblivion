#include "pathgrids.hpp"

#include <apps/openmw/mwworld/esmstore.hpp>
#include <components/debug/debuglog.hpp>
#include <components/esm4/loadachr.hpp>
#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadrefr.hpp>

namespace MWWorld
{
    struct ESMStore::ContentData
    {
        ESM4::PathgridService mPathgrids;

        static ESM4::PathgridService& paths(ESMStore& store)
        {
            if (!store.mContentData)
                store.mContentData = std::make_shared<ContentData>();
            return store.mContentData->mPathgrids;
        }

        static const ESM4::PathgridService& paths(const ESMStore& store)
        {
            static const ESM4::PathgridService empty;
            return store.mContentData ? store.mContentData->mPathgrids : empty;
        }
    };

    ESM4::PathgridService& gamePathgrids(ESMStore& store)
    {
        return ESMStore::ContentData::paths(store);
    }

    const ESM4::PathgridService& gamePathgrids(const ESMStore& store)
    {
        return ESMStore::ContentData::paths(store);
    }

    void indexGamePathgrids(ESMStore& store)
    {
        // Build the native pathgrid view only after the complete load order is
        // indexed.  The generic loader has already copied the first stable
        // group parent into mOwningCell, so no file-order or numeric FormID
        // inference is needed here.
        std::vector<ESM4::PathgridRegistration> pathgrids;
        pathgrids.reserve(store.get<ESM4::Pathgrid>().getSize());
        for (const ESM4::Pathgrid& pathgrid : store.get<ESM4::Pathgrid>())
        {
            if (pathgrid.mOwningCell.isNull())
            {
                Log(Debug::Error) << "TES4 PGRD " << pathgrid.mFormKey
                                  << " has no stable owning CELL parent";
                continue;
            }

            const ESM4::Cell* cell = store.get<ESM4::Cell>().search(pathgrid.mOwningCell);
            if (cell == nullptr)
            {
                Log(Debug::Error) << "TES4 PGRD " << pathgrid.mFormKey << " references missing CELL "
                                  << pathgrid.mOwningCell;
                continue;
            }

            ESM4::PathgridTransform transform;
            // Oblivion stores interior PGRP/PGRI coordinates relative to the
            // cell, but exterior pathgrids in the released data are already
            // in Tamriel world coordinates.  Applying the exterior cell
            // origin a second time would move every native node by one cell.
            transform.mCoordinatesAreLocal = !cell->isExterior();

            pathgrids.push_back({ pathgrid, pathgrid.mOwningCell, transform });
        }
        ESM4::PathgridService service(pathgrids);
        // PGRI destinations are resolved only after every winning graph is
        // present.  A missing/ambiguous endpoint remains typed as such and is
        // never converted into a wall-crossing fallback.
        service.resolveForeignLinks(128.0f);
        // FormKey metadata retains on-disk TES4 signatures, not the internal
        // ESM::esm4Recname IDs used to dispatch typed stores/classes.
        service.classifyObjectLinks([&store](const ESM::FormKey& object) {
            const auto classifyBase = [&store](const ESM::FormKey& base) {
                if (base.isNull())
                    return ESM4::PathgridObjectKind::Missing;
                const ESM::FormRecordMetadata* winner = store.getFormKeyIndex().winner(base);
                if (winner == nullptr)
                    return ESM4::PathgridObjectKind::Missing;
                if (winner->mDeleted)
                    return ESM4::PathgridObjectKind::Deleted;
                if (winner->mRecordType == ESM4::REC_DOOR)
                    return ESM4::PathgridObjectKind::Door;
                if (winner->mRecordType == ESM4::REC_FURN)
                    return ESM4::PathgridObjectKind::Furniture;
                return ESM4::PathgridObjectKind::Other;
            };

            const ESM::FormRecordMetadata* winner = store.getFormKeyIndex().winner(object);
            if (winner == nullptr)
                return ESM4::PathgridObjectKind::Missing;
            if (winner->mDeleted)
                return ESM4::PathgridObjectKind::Deleted;
            // Accept the direct-base representation used by some TES4
            // writers, while treating the native PGRL representation as a
            // placed reference whose NAME selects the base object.
            if (winner->mRecordType == ESM4::REC_DOOR)
                return ESM4::PathgridObjectKind::Door;
            if (winner->mRecordType == ESM4::REC_FURN)
                return ESM4::PathgridObjectKind::Furniture;
            if (winner->mRecordType == ESM4::REC_REFR)
            {
                const ESM4::Reference* reference = store.get<ESM4::Reference>().search(object);
                return reference == nullptr ? ESM4::PathgridObjectKind::Missing
                                             : classifyBase(reference->mBaseKey);
            }
            if (winner->mRecordType == ESM4::REC_ACHR)
            {
                const ESM4::ActorCharacter* reference = store.get<ESM4::ActorCharacter>().search(object);
                return reference == nullptr ? ESM4::PathgridObjectKind::Missing
                                             : classifyBase(reference->mBaseKey);
            }
            if (winner->mRecordType == ESM4::REC_ACRE)
            {
                const ESM4::ActorCreature* reference = store.get<ESM4::ActorCreature>().search(object);
                return reference == nullptr ? ESM4::PathgridObjectKind::Missing
                                             : classifyBase(reference->mBaseKey);
            }
            return ESM4::PathgridObjectKind::Other;
        });
        gamePathgrids(store) = std::move(service);
    }
}

#ifndef OPENMW_MWGUI_GAMEJOURNAL_H
#define OPENMW_MWGUI_GAMEJOURNAL_H

#include <cstddef>
#include <cstdint>

#include "../mwworld/questobjective.hpp"

namespace ESM
{
    class ESMReader;
    class ESMWriter;
}

namespace MWGui
{
    // The player menu owns its journal state so tracked objectives and
    // note dates follow the retained GUI runtime on save rollback.
    class GameJournal
    {
    public:
        virtual ~GameJournal() = default;
        virtual std::optional<MWWorld::QuestObjective> refreshObjective() = 0;
        virtual std::size_t countSavedGameRecords() const = 0;
        virtual void write(ESM::ESMWriter& writer) const = 0;
        virtual void readRecord(ESM::ESMReader& reader, std::uint32_t type) = 0;
    };
}

#endif

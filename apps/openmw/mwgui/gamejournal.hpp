#ifndef OPENMW_MWGUI_GAMEJOURNAL_H
#define OPENMW_MWGUI_GAMEJOURNAL_H

#include "windowbase.hpp"
#include "../mwworld/questobjective.hpp"

namespace ESM
{
    class ESMReader;
    class ESMWriter;
}

namespace MWGui
{
    // Optional replacement for the book journal. Each retained GUI runtime
    // owns its own window so tracked objectives follow save rollback.
    class GameJournal : public WindowBase
    {
    public:
        using WindowBase::WindowBase;
        virtual std::optional<MWWorld::QuestObjective> refreshObjective() = 0;
        virtual std::size_t countSavedGameRecords() const = 0;
        virtual void write(ESM::ESMWriter& writer) const = 0;
        virtual void readRecord(ESM::ESMReader& reader, std::uint32_t type) = 0;
    };
}

#endif

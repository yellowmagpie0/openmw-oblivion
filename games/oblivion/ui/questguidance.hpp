#ifndef OPENMW_OBLIVION_UI_QUESTGUIDANCE_H
#define OPENMW_OBLIVION_UI_QUESTGUIDANCE_H

#include <games/oblivion/mechanics/oblivionquestguidance.hpp>

namespace MWWorld
{
    std::vector<OblivionJournalQuest> getOblivionJournal(const MWBase::World& world);
    std::string getOblivionJournalDebug(const MWBase::World& world, const ESM::FormKey& quest);
    std::optional<QuestObjective> getOblivionQuestObjective(MWBase::World& world, const ESM::FormKey& tracked = {});
}

#endif

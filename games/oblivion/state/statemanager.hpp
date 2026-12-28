#ifndef OBLIVION_STATE_STATEMANAGER_H
#define OBLIVION_STATE_STATEMANAGER_H

#include <apps/openmw/mwstate/statemanagerimp.hpp>

namespace Oblivion
{
    class StateManager final : public MWState::StateManager
    {
        struct Plan;
        void openSave(ESM::ESMReader& reader, const std::filesystem::path& path) override;
        ESM::SavedGame preflight(ESM::ESMReader& reader, MWBase::World& world) override;
        std::unique_ptr<LoadPlan> prepareLoad(ESM::ESMReader& reader, MWBase::World& world) override;
        void prepareSave(MWBase::World& world) override;
        std::size_t extraRecordCount() const override { return 1; }
        void writeExtraRecords(MWBase::World& world, ESM::ESMWriter& writer) const override;
        void writeProfile(ESM::SavedGame& profile) const override;
        bool canQuickSave(const MWBase::World&) const override { return true; }
        void saveEvent(MWBase::World& world, std::string_view event, const std::filesystem::path& path) override;

    public:
        using MWState::StateManager::StateManager;
        void quickSave(std::string name = "Quicksave") override;
        void quickLoad() override;
    };
}

#endif

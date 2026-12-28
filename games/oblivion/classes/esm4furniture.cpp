#include <components/esm4/furnituremarkers.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include "esm4furniture.hpp"

#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>
#include <apps/openmw/mwgui/mode.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwworld/action.hpp>
#include <apps/openmw/mwworld/nullaction.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/ui/characterdata.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/debug/debuglog.hpp>

namespace MWClass
{
    namespace
    {
        constexpr std::uint32_t SleepFurniture = ESM4::FurnitureMarker::Bed;

        class Sit final : public MWWorld::Action
        {
        public:
            explicit Sit(const MWWorld::Ptr& furniture) : Action(false, furniture) {}
        private:
            void executeImp(const MWWorld::Ptr& actor) override
            {
                auto* world = dynamic_cast<MWWorld::World*>(
                    static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
                if (world) MWWorld::Game::activateFurniture(*world, getTarget(), actor);
            }
        };

        class BedRest final : public MWWorld::Action
        {
        public:
            explicit BedRest(const MWWorld::Ptr& bed) : Action(false, bed) {}

        private:
            void executeImp(const MWWorld::Ptr& actor) override
            {
                const auto& bed = getTarget();
                auto& world = *MWBase::Environment::get().getWorld();
                if (world.getGameProfile() != ESM::GameProfile::Oblivion
                    || actor.isEmpty() || actor != world.getPlayerPtr()
                    || bed.isEmpty() || !bed.isInCell() || !bed.getRefData().isEnabled()
                    || bed.mRef->isDeleted() || actor.getClass().getCreatureStats(actor).isDead()
                    || !(bed.get<ESM4::Furniture>()->mBase->mActiveMarkerFlags & SleepFurniture))
                    return;

                if (world.isPlayerInJail())
                {
                    if (auto* scripts = MWWorld::scriptHost(static_cast<MWWorld::World&>(world)))
                        scripts->usePrisonBed(bed);
                    return;
                }

                const auto windows = MWBase::Environment::get().getWindowManager();
                // Match the red sleep icon. A private bed refuses the action
                // even without witnesses and never charges a theft bounty.
                if (MWWorld::oblivionTakingIsTheft(static_cast<MWWorld::World&>(world), bed))
                {
                    windows->interactiveMessageBox(
                        Oblivion::Ui::textSetting(world.getStore(), "sNoSleepInOwnedBed"), { "#{sOK}" });
                    return;
                }
                // The rest window checks nearby enemies and water before opening.
                windows->pushGuiMode(MWGui::GM_Rest, bed);
                Log(Debug::Info) << "M13 native bed rest: ref=" << bed.getCellRef().getFormKey().serialize()
                                 << " opened=" << (windows->containsMode(MWGui::GM_Rest) ? "true" : "false");
            }
        };
    }

    ESM4Furniture::ESM4Furniture()
        : MWWorld::RegisteredClass<ESM4Furniture, ESM4Base<ESM4::Furniture>>(ESM4::Furniture::sRecordId)
    {
    }

    std::string_view ESM4Furniture::getName(const MWWorld::ConstPtr& ptr) const
    {
        return ptr.get<ESM4::Furniture>()->mBase->mFullName;
    }

    bool ESM4Furniture::hasToolTip(const MWWorld::ConstPtr& ptr) const
    {
        return !getName(ptr).empty();
    }

    MWGui::ToolTipInfo ESM4Furniture::getToolTipInfo(const MWWorld::ConstPtr& ptr, int count) const
    {
        return ESM4Impl::getToolTipInfo(getName(ptr), count);
    }

    std::unique_ptr<MWWorld::Action> ESM4Furniture::activate(
        const MWWorld::Ptr& ptr, const MWWorld::Ptr&) const
    {
        const auto* world = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        if (world && world->getGameProfile() == ESM::GameProfile::Oblivion && !MWWorld::Game::isDefaultActivation(*world))
            return std::make_unique<MWWorld::OblivionInteractionAction>(ptr, MWWorld::OblivionInteractionKind::Furniture);
        if (ptr.get<ESM4::Furniture>()->mBase->mActiveMarkerFlags & SleepFurniture)
            return std::make_unique<BedRest>(ptr);
        if (ptr.get<ESM4::Furniture>()->mBase->mActiveMarkerFlags & ESM4::FurnitureMarker::Chair)
            return std::make_unique<Sit>(ptr);
        return std::make_unique<MWWorld::NullAction>();
    }
}

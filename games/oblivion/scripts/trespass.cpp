#include "trespass.hpp"

#include "oblivionscriptmanager.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <apps/openmw/mwworld/datetimemanager.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <components/esm4/loadcell.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadinfo.hpp>
#include <components/esm4/loadnpc.hpp>

#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/state/trespass.hpp>
#include <games/oblivion/world/combatservice.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>
#include <games/oblivion/world/runtimestorage.hpp>

#include <algorithm>
#include <array>

namespace MWWorld
{
    void updateTrespassWarnings(World& world, float elapsed)
    {
        const auto& env = MWBase::Environment::get();
        const auto* windows = env.getWindowManagerOrNull();
        auto* mechanics = env.getMechanicsManagerOrNull();
        auto* snapshot = activeSnapshot(world);
        auto* scripts = scriptHost(world);
        const auto* ai = MWMechanics::packageService(world);
        const auto* combat = MWMechanics::combatService(world);
        if (!snapshot || !ai || !combat || !scripts || !mechanics || !windows || windows->isGuiMode()
            || world.getTimeManager()->isPaused() || !world.getScriptsEnabled() || elapsed <= 0)
            return;
        const auto player = world.getPlayerPtr();
        if (player.isEmpty() || !player.isInCell() || player.getClass().getCreatureStats(player).isDead())
            return;
        ESM4::TrespassVisit visit(snapshot->mPlayer);
        const auto* cell = player.getCell()->getCell();
        if (!cell->isEsm4() || cell->isExterior() || world.isPlayerInJail()
            || Game::getCellOwner(world, cell->getEsm4()).isZeroOrUnset()
            || !oblivionActorTrespassing(world, player, {}, cell->getEsm4().mFormKey).value_or(false))
        {
            visit.leave();
            return;
        }
        const auto& room = cell->getEsm4();
        visit.enter(room.mFormKey);
        if (visit.count() == ESM4::TrespassVisit::sEscalated || combat->isInCombat(ESM::FormKey::dynamic("player", 1)))
            return;

        const auto& store = world.getStore();
        const auto id = store.findEsm4FormKey("fAITrespassWarningTimer");
        const auto* setting = id ? store.search<ESM4::GameSetting>(*id) : nullptr;
        const auto settings = setting ? ESM4::buildTrespassWarningSettings(std::array{ setting })
                                      : ESM4::buildTrespassWarningSettings({});
        const auto result = ESM4::advanceTrespassWarning(
            { true, (room.mFlags & 0x20000) != 0, visit.count(), visit.timer(), elapsed }, settings);
        visit.setTimer(result.mTimer);
        if (result.mAction == ESM4::TrespassWarningAction::Wait)
            return;

        const auto topic = store.findEsm4FormKey("Trespass");
        if (!topic)
            return;
        const auto origin = player.getRefData().getPosition().asVec3();
        std::vector<Ptr> residents;
        mechanics->getActorsInRange(origin, oblivionCrimeAlarmRadius(world), residents);
        std::ranges::sort(residents, {}, [&](const Ptr& actor) {
            return (actor.getRefData().getPosition().asVec3() - origin).length2();
        });
        for (const auto& actor : residents)
        {
            if (actor.getType() != ESM::REC_NPC_4 || !actor.isInCell() || actor.getCell() != player.getCell()
                || !actor.getRefData().isEnabled() || actor.getCellRef().getCount() <= 0)
                continue;
            const auto key = actor.getCellRef().getFormKey();
            const auto& stats = actor.getClass().getCreatureStats(actor);
            if (stats.isDead() || stats.isParalyzed() || stats.getKnockedDown()
                || scripts->isActorAiDisabled(key) || scripts->isUnconscious(key) || combat->isInCombat(key)
                || (!ai->isGuard(actor) && oblivionActorTrespassing(world, actor,
                    actor.get<ESM4::Npc>()->mBase->mFormKey, room.mFormKey).value_or(true))
                || !world.getLOS(actor, player) || !mechanics->awarenessCheck(player, actor))
                continue;

            // Publish the level before evaluating the installed INFO conditions.
            // Only a selected warning advances the dialogue. An Off Limits
            // cell skips directly to the reporting response.
            const bool escalate = result.mAction == ESM4::TrespassWarningAction::Escalate;
            const int level = escalate ? 2 : visit.count();
            visit.setSpeaker(key, level);
            const auto selected = scripts->selectNativeDialogueInfo(*topic, actor, player);
            const auto* info = selected ? store.search<ESM4::DialogInfo>(*selected) : nullptr;
            const bool hasLine = info && !info->mResponses.empty();
            if (!hasLine && !escalate)
                continue;
            visit.setSpeaker(key, level + 1);
            visit.setTimer(elapsed);
            if (escalate)
                reportOblivionTrespass(world);
            if (hasLine)
                scripts->playPackageDialogue(*selected, actor, player);
            return;
        }
    }
}

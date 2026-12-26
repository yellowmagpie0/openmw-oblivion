#include "merchantterms.hpp"
#include "game.hpp"

#include <apps/openmw/mwmechanics/npcstats.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <components/esm4/loadnpc.hpp>

namespace MWWorld
{
    std::optional<ESM4::BarterTerms> merchantTerms(World& world, const Ptr& merchant)
    {
        if (merchant.isEmpty() || merchant.getType() != ESM::REC_NPC_4)
            return std::nullopt;
        const auto disposition = Game::getDisposition(world, merchant.getCellRef().getFormKey(),
            ESM::FormKey::dynamic("player", 1));
        if (!disposition)
            return std::nullopt;
        const auto stats = [](const Ptr& ptr) {
            const auto& cls = ptr.getClass();
            return ESM4::BarterActor{ cls.getSkill(ptr, ESM::Skill::Mercantile),
                cls.getNpcStats(ptr).getAttribute(ESM::Attribute::Luck).getModified() };
        };
        return ESM4::BarterTerms{ stats(world.getPlayerPtr()), stats(merchant), float(*disposition),
            merchant.get<ESM4::Npc>()->mBase->mBaseConfig.tes4.barterGold };
    }
}

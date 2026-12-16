#include "../ui/windows.hpp"
#include "../world/inventory.hpp"
#include "../mechanics/services.hpp"
#include "../mechanics/brewing.hpp"
#include "items.hpp"
#include <apps/openmw/mwgui/bookrules.hpp>
#include <apps/openmw/mwworld/class.hpp>
#include <components/debug/debuglog.hpp>

#include <apps/openmw/mwclass/itemrules.hpp>
#include <apps/openmw/mwgui/tooltips.hpp>
#include <apps/openmw/mwworld/actionread.hpp>
#include <apps/openmw/mwworld/failedaction.hpp>
#include <games/oblivion/mechanics/oblivioncombatmagic.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include "oblivionmiscconsumables.hpp"
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm3/loadbook.hpp>
#include <components/esm3/loadmisc.hpp>
#include <components/esm4/loadbook.hpp>

namespace Oblivion
{
    namespace
    {
        class SelectNativeScroll final : public MWWorld::Action
        {
            void executeImp(const MWWorld::Ptr& actor) override
            {
                MWWorld::selectOblivionScroll(*MWBase::Environment::get().getWorld(), getTarget(), actor);
            }
        public:
            explicit SelectNativeScroll(const MWWorld::Ptr& item) : Action(false, item) {}
        };

        MWWorld::World& currentWorld()
        {
            return static_cast<MWWorld::World&>(*MWBase::Environment::get().getWorld());
        }

        float weight(const MWWorld::ConstPtr& ptr, const ESM::RefId& id, float base)
        {
            auto& world = currentWorld();
            if (ptr.getType() == ESM::REC_BOOK)
                return world.oblivionBookWeight(*ptr.get<ESM::Book>()->mBase);
            if (ptr.getType() == ESM::REC_MISC)
            {
                const auto& item = *ptr.get<ESM::Miscellaneous>()->mBase;
                if (item.mData.mFlags & ESM::Miscellaneous::Key)
                    return world.oblivionKeyWeight(item);
            }
            return MWWorld::oblivionQuestItemWeight(world, id, base);
        }

        std::unique_ptr<MWWorld::Action> useItem(const MWWorld::Ptr& ptr)
        {
            auto& world = currentWorld();
            if (ptr.getType() == ESM::REC_MISC)
                return MWWorld::createOblivionMiscConsumableUse(world, ptr);
            if (ptr.getType() != ESM::REC_BOOK || !ptr.get<ESM::Book>()->mBase->mData.mIsScroll)
                return {};
            const auto* native = world.getStore().get<ESM4::Book>().search(ptr.getCellRef().getRefId());
            if (native && native->mEnchantment.isZeroOrUnset())
                return std::make_unique<MWWorld::ActionRead>(ptr);
            if (native && MWWorld::supportsOblivionScrollCast(world.getStore(), *native))
                return std::make_unique<SelectNativeScroll>(ptr);
            return std::make_unique<MWWorld::FailedAction>("You cannot use this scroll.");
        }

        std::optional<std::string> describe(const MWWorld::ConstPtr& ptr, float mass, int value)
        {
            auto& world = currentWorld();
            auto text = MWGui::ToolTips::getWeightString(mass, "#{Interface:Weight}")
                + MWGui::ToolTips::getValueString(value, "#{Interface:Value}");
            if (ptr.getType() == ESM::REC_INGR)
                return text + MWWorld::describeOblivionIngredient(world, ptr);
            const bool book = ptr.getType() == ESM::REC_BOOK;
            auto effects = book ? MWWorld::describeOblivionScroll(world, ptr)
                                : MWWorld::describeOblivionPotion(world, ptr);
            if (!effects.empty()) text += "\n" + effects;
            else if (!book) return {};
            return text;
        }
    }

    const MWClass::ItemRules& itemRules()
    {
        static constexpr MWGui::BookRules books{
            .mImageRoot = VFS::Path::NormalizedView("textures/menus"),
            .mFitImages = true,
            .mTrimImageWhitespace = true,
            .mHorizontalPageBreak = true,
            .mRead = [](const MWWorld::Ptr& player, const MWWorld::Ptr& book) {
                auto& world = currentWorld();
                world.readOblivionSkillBook(book);
                if (book.getContainerStore() == &player.getClass().getContainerStore(player))
                    world.notifyOblivionItemEquipped(player, book);
            },
            .mTake = [](const MWWorld::Ptr& player, const MWWorld::Ptr& book) {
                MWWorld::OblivionInteractionAction take(book, MWWorld::OblivionInteractionKind::TakeBook);
                take.execute(player);
            },
            .mPage = [](const MWWorld::Ptr& book, size_t first, size_t count) {
                Log(Debug::Info) << "M13 native book page: base=" << book.getCellRef().getRefId()
                                 << " first=" << first << " pages=" << count;
            },
        };
        static const MWClass::ItemRules rules{
            .mWeight = weight,
            .mUse = useItem,
            .mText = describe,
            .mUseInterfaceLabels = [](const MWWorld::ConstPtr& item) {
                return MWWorld::isOblivionWelkyndItem(currentWorld(), item);
            },
            .mIngredient = MWWorld::describeOblivionIngredient,
            .mBrewing = &brewingRules(),
            .mServices = &services(),
            .mBooks = &books,
            .mInventory = &inventoryRules(),
            .mTrade = &tradeRules(),
            .mRequireIngredientEffect = false,
            .mFallbackLabels = true,
        };
        return rules;
    }
}

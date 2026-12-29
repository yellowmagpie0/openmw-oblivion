#include "../world/enchanting.hpp"
#include <games/oblivion/world/game.hpp>
#include "../ui/windows.hpp"
#include "../ui/characterdata.hpp"
#include "../world/maintenance.hpp"
#include "../world/alchemybench.hpp"
#include <components/esm4/loadslgm.hpp>
#include <components/esm4/loadsgst.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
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
#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <components/esm3/loadarmo.hpp>
#include <components/esm4/loadarmo.hpp>
#include <components/esm4/loadgmst.hpp>
#include <games/oblivion/rules/books.hpp>
#include <games/oblivion/rules/combatsettings.hpp>
#include <games/oblivion/rules/physicalcombat.hpp>
#include <cmath>
#include <limits>
#include <set>
#include <components/esm3/loadbook.hpp>
#include <components/esm3/loadmisc.hpp>
#include <components/esm4/loadbook.hpp>

namespace Oblivion
{
    namespace
    {
        const ESM4::Armor* findArmor(const MWWorld::ESMStore& store, const ESM::RefId& id)
        {
            const auto* armor = store.get<ESM4::Armor>().search(MWWorld::equipmentBase(store, id));
            return armor && (armor->mGeneralFlags & 0xf000) == ESM4::Armor::TYPE_TES4 ? armor : nullptr;
        }

        std::optional<float> armorRating(const MWWorld::ConstPtr& ptr, const MWWorld::Ptr& actor,
            const MWWorld::ESMStore& store, float armorSkill)
        {
            const auto* native = findArmor(store, ptr.get<ESM::Armor>()->mBase->mId);
            if (!native)
                return {};
            const auto integer = [](float value) {
                const double result = std::trunc(double(value));
                if (!std::isfinite(result) || result < std::numeric_limits<std::int32_t>::min()
                    || result > std::numeric_limits<std::int32_t>::max())
                    throw std::invalid_argument("native armor item skill exceeds int32 domain");
                return static_cast<std::int32_t>(result);
            };
            std::vector<const ESM4::GameSetting*> settings;
            std::set<ESM::FormId> seen;
            for (const auto& setting : store.get<ESM4::GameSetting>())
                if (seen.insert(setting.mId).second)
                    settings.push_back(store.get<ESM4::GameSetting>().search(setting.mId));
            const float full = static_cast<float>(native->mData.health);
            const float condition = ptr.getCellRef().getItemCondition(full);
            const float ratio = full == 0.f ? 0.f : condition / full;
            const float luck = actor.getClass().getCreatureStats(actor).getAttribute(ESM::Attribute::Luck).getModified();
            return ESM4::armorRating({native->mData.armor, integer(armorSkill), integer(luck), ratio},
                ESM4::buildArmorRatingSettings(settings), ESM4::buildPhysicalCombatSettings(settings));
        }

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
                return MWWorld::Game::bookWeight(world, *ptr.get<ESM::Book>()->mBase);
            if (ptr.getType() == ESM::REC_MISC)
            {
                const auto& item = *ptr.get<ESM::Miscellaneous>()->mBase;
                if (item.mData.mFlags & ESM::Miscellaneous::Key)
                    return MWWorld::Game::keyWeight(world, item);
            }
            return MWWorld::oblivionQuestItemWeight(world, id, base);
        }

        class UseMaintenanceTool final : public MWWorld::Action
        {
            void executeImp(const MWWorld::Ptr& actor) override
            {
                auto& world = currentWorld();
                if (actor != world.getPlayerPtr())
                    return;
                auto& windows = *MWBase::Environment::get().getWindowManager();
                if (getTarget().getType() == ESM::REC_APPA)
                {
                    // Any piece of the apparatus opens the same bench, but
                    // only if there is also a usable mortar in the inventory.
                    const auto& store = world.getStore();
                    if (MWWorld::Game::isInCombat(world, actor).value_or(false))
                        windows.messageBox(Ui::textSetting(store, "sCanNotEquipAlchemy"));
                    else if (MWWorld::availableAlchemy(world).mApparatus.front().isEmpty())
                        windows.interactiveMessageBox(Ui::textSetting(store, "sNoMortor"), { "#{sOK}" });
                    else
                        windows.pushGuiMode(MWGui::GM_Alchemy);
                    return;
                }
                const bool repair = getTarget().getType() == ESM::REC_REPA;
                if (!repair && MWWorld::ayleidStone(world, getTarget()) == MWWorld::AyleidStone::Varla)
                {
                    constexpr auto mode = MWWorld::Maintenance::Varla;
                    const auto list = MWWorld::serviceItems(world, mode, getTarget());
                    if (!list)
                        return;
                    if (list->mItems.empty())
                    {
                        const auto text = windows.getGameSettingString("Interface:NoItemsToRecharge", {});
                        if (!text.empty())
                            windows.messageBox(std::string(text));
                    }
                    else if (MWWorld::serviceInventory(world, mode, getTarget(), list->mItems))
                    {
                        const auto text = Ui::textSetting(world.getStore(), "sVarlaStoneMessage");
                        if (!text.empty())
                            windows.messageBox(text);
                    }
                    return;
                }
                // Enemies prevent repairs, but stones and filled gems can
                // still be used from the inventory while fighting.
                if (repair && MWWorld::Game::isInCombat(world, actor).value_or(false))
                {
                    windows.messageBox(Ui::textSetting(world.getStore(), "sCanNotEquipRepairHammer"));
                    return;
                }
                if (!repair && world.getStore().get<ESM4::SigilStone>().search(getTarget().getCellRef().getRefId()))
                {
                    windows.pushGuiMode(MWGui::GM_Enchanting, getTarget());
                    return;
                }
                if (!repair && !MWWorld::soulPoints(world.getStore(), getTarget()))
                {
                    windows.messageBox(Ui::textSetting(world.getStore(), "sNoSoulInGem"));
                    return;
                }
                windows.pushGuiMode(repair ? MWGui::GM_Repair : MWGui::GM_Recharge, getTarget());
            }

        public:
            explicit UseMaintenanceTool(const MWWorld::Ptr& item) : Action(false, item) {}
        };

        std::unique_ptr<MWWorld::Action> useItem(const MWWorld::Ptr& ptr)
        {
            auto& world = currentWorld();
            if (ptr.getType() == ESM::REC_APPA || ptr.getType() == ESM::REC_REPA || (ptr.getType() == ESM::REC_MISC
                    && (world.getStore().get<ESM4::SoulGem>().search(ptr.getCellRef().getRefId())
                        || world.getStore().get<ESM4::SigilStone>().search(ptr.getCellRef().getRefId())
                        || MWWorld::ayleidStone(world, ptr) == MWWorld::AyleidStone::Varla)))
                return std::make_unique<UseMaintenanceTool>(ptr);
            if (ptr.getType() == ESM::REC_MISC)
                return MWWorld::createOblivionMiscConsumableUse(world, ptr);
            if (ptr.getType() != ESM::REC_BOOK || !ptr.get<ESM::Book>()->mBase->mData.mIsScroll)
                return {};
            const auto* native = world.getStore().get<ESM4::Book>().search(ptr.getCellRef().getRefId());
            if (native && native->mEnchantment.isZeroOrUnset())
                return std::make_unique<MWWorld::ActionRead>(ptr);
            if (native && MWWorld::resolveOblivionScrollEnchantment(world.getStore(), *native))
                return std::make_unique<SelectNativeScroll>(ptr);
            return std::make_unique<MWWorld::FailedAction>(Oblivion::unavailableItem(ptr.getClass().getName(ptr)));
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
                MWWorld::Game::readSkillBook(world, book);
                if (book.getContainerStore() == &player.getClass().getContainerStore(player))
                    MWWorld::Game::notifyItemEquipped(world, player, book);
            },
            .mTake = [](const MWWorld::Ptr& player, const MWWorld::Ptr& book) {
                MWWorld::OblivionInteractionAction take(book, MWWorld::OblivionInteractionKind::TakeBook);
                take.execute(player);
            },
            .mPage = [](const MWWorld::Ptr& book, size_t first, size_t count) {
                Log(Debug::Info) << "M13 native book page: base=" << book.getCellRef().getRefId()
                                 << " first=" << first << " pages=" << count;
            },
            .mTakeOnActivate = [](const MWWorld::Ptr& book) {
                const auto* record = currentWorld().getStore().get<ESM4::Book>().search(book.getCellRef().getRefId());
                return record && takeSpellScrollDirectly(*record)
                    && MWBase::Environment::get().getWindowManager()->isAllowed(MWGui::GW_Inventory);
            },
        };
        static const MWClass::ItemRules rules{
            .mHideArmor = [](const MWWorld::ConstPtr& item) {
                const auto id = item.getCellRef().getRefId();
                if (!id.is<ESM::FormId>())
                    return false;
                const auto* native = findArmor(*MWBase::Environment::get().getESMStore(), id);
                return native && (native->mGeneralFlags & ESM4::Armor::TES4_NonPlayable);
            },
            .mArmorSkill = [](const MWWorld::ConstPtr& item, const MWWorld::ESMStore& store)
                -> std::optional<ESM::RefId> {
                const auto* native = findArmor(store, item.get<ESM::Armor>()->mBase->mId);
                if (!native)
                    return {};
                return (native->mGeneralFlags & ESM4::Armor::TES4_HeavyArmor)
                    ? ESM::Skill::HeavyArmor : ESM::Skill::LightArmor;
            },
            .mArmorRating = armorRating,
            .mWeight = weight,
            .mUse = useItem,
            .mText = describe,
            .mUseInterfaceLabels = [](const MWWorld::ConstPtr& item) {
                return MWWorld::ayleidStone(currentWorld(), item) != MWWorld::AyleidStone::Other;
            },
            .mIngredient = MWWorld::describeOblivionIngredient,
            .mBrewing = &brewingRules(),
            .mServices = &services(),
            .mBooks = &books,
            .mInventory = &inventoryRules(),
            .mTrade = &tradeRules(),
            .mRequireIngredientEffect = false,
            .mFallbackLabels = true,
            .mAmmoEquipWarning = [](const MWWorld::ConstPtr& item, const MWWorld::Ptr& actor) -> std::string_view {
                auto& world = currentWorld();
                if (actor != world.getPlayerPtr())
                    return {};
                return MWWorld::oblivionAmmoEquipWarning(world, item.getCellRef().getRefId());
            },
        };
        return rules;
    }
}

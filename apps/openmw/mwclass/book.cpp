#include "book.hpp"

#include <MyGUI_TextIterator.h>
#include <MyGUI_UString.h>

#include <components/esm3/loadbook.hpp>
#include <components/esm3/loadsoun.hpp>

#include "../mwbase/environment.hpp"
#include "../mwbase/windowmanager.hpp"
#include "../mwbase/world.hpp"

#include "../mwworld/actionread.hpp"
#include "../mwworld/worldimp.hpp"
#include "../mwworld/oblivioncombatmagic.hpp"
#include <components/esm4/loadbook.hpp>
#include "../mwworld/cellstore.hpp"
#include "../mwworld/esmstore.hpp"
#include "../mwworld/failedaction.hpp"
#include "../mwworld/ptr.hpp"

#include "../mwrender/objects.hpp"
#include "../mwrender/renderinginterface.hpp"

#include "../mwgui/tooltips.hpp"

#include "../mwmechanics/npcstats.hpp"

#include "classmodel.hpp"
#include "nameorid.hpp"

namespace MWClass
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
    }

    Book::Book()
        : MWWorld::RegisteredClass<Book>(ESM::Book::sRecordId)
    {
    }

    void Book::insertObjectRendering(
        const MWWorld::Ptr& ptr, const std::string& model, MWRender::RenderingInterface& renderingInterface) const
    {
        if (!model.empty())
        {
            renderingInterface.getObjects().insertModel(ptr, model);
        }
    }

    VFS::Path::NormalizedView Book::getModel(const MWWorld::ConstPtr& ptr) const
    {
        return getClassModel<ESM::Book>(ptr);
    }

    std::string_view Book::getName(const MWWorld::ConstPtr& ptr) const
    {
        return getNameOrId<ESM::Book>(ptr);
    }

    std::unique_ptr<MWWorld::Action> Book::activate(const MWWorld::Ptr& ptr, const MWWorld::Ptr& actor) const
    {
        if (actor.getClass().isNpc() && actor.getClass().getNpcStats(actor).isWerewolf())
        {
            const MWWorld::ESMStore& store = *MWBase::Environment::get().getESMStore();
            auto& prng = MWBase::Environment::get().getWorld()->getPrng();
            const ESM::Sound* sound = store.get<ESM::Sound>().searchRandom("WolfItem", prng);

            std::unique_ptr<MWWorld::Action> action = std::make_unique<MWWorld::FailedAction>("#{sWerewolfRefusal}");
            if (sound)
                action->setSound(sound->mId);

            return action;
        }

        return std::make_unique<MWWorld::ActionRead>(ptr);
    }

    ESM::RefId Book::getScript(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        return ref->mBase->mScript;
    }

    int Book::getValue(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        return ref->mBase->mData.mValue;
    }

    const ESM::RefId& Book::getUpSoundId(const MWWorld::ConstPtr& ptr) const
    {
        static auto var = ESM::RefId::stringRefId("Item Book Up");
        return var;
    }

    const ESM::RefId& Book::getDownSoundId(const MWWorld::ConstPtr& ptr) const
    {
        static auto var = ESM::RefId::stringRefId("Item Book Down");
        return var;
    }

    VFS::Path::NormalizedView Book::getInventoryIcon(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        return ref->mBase->mIcon.getNormalized();
    }

    MWGui::ToolTipInfo Book::getToolTipInfo(const MWWorld::ConstPtr& ptr, int count) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        MWGui::ToolTipInfo info;
        std::string_view name = getName(ptr);
        info.caption = MyGUI::TextIterator::toTagsString(MyGUI::UString(name)) + MWGui::ToolTips::getCountString(count);
        info.icon = ref->mBase->mIcon.getOriginal();

        std::string text;

        text += MWGui::ToolTips::getWeightString(ref->mBase->mData.mWeight, "#{sWeight}");
        text += MWGui::ToolTips::getValueString(ref->mBase->mData.mValue, "#{sValue}");

        if (MWBase::Environment::get().getWindowManager()->getFullHelp())
        {
            info.extra += MWGui::ToolTips::getCellRefString(ptr.getCellRef());
            info.extra += MWGui::ToolTips::getMiscString(ref->mBase->mScript.getRefIdString(), "Script");
        }

        auto world = MWBase::Environment::get().getWorld();
        if (world->getGameProfile() == ESM::GameProfile::Oblivion)
        {
            const auto description = MWWorld::describeOblivionScroll(*world, ptr);
            info.text = MWGui::ToolTips::getWeightString(getWeight(ptr), "#{Interface:Weight}")
                + MWGui::ToolTips::getValueString(ref->mBase->mData.mValue, "#{Interface:Value}");
            if (!description.empty()) info.text += "\n" + description;
            return info;
        }
        info.enchant = ref->mBase->mEnchant;

        info.text = std::move(text);

        return info;
    }

    ESM::RefId Book::getEnchantment(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        return ref->mBase->mEnchant;
    }

    const ESM::RefId& Book::applyEnchantment(
        const MWWorld::ConstPtr& ptr, const ESM::RefId& enchId, int enchCharge, const std::string& newName) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        ESM::Book newItem = *ref->mBase;
        newItem.mId = ESM::RefId();
        newItem.mName = newName;
        newItem.mData.mIsScroll = 1;
        newItem.mData.mEnchant = enchCharge;
        newItem.mEnchant = enchId;
        const ESM::Book* record = MWBase::Environment::get().getESMStore()->insert(newItem);
        return record->mId;
    }

    std::unique_ptr<MWWorld::Action> Book::use(const MWWorld::Ptr& ptr, bool force) const
    {
        if (auto* world = MWBase::Environment::get().getWorldOrNull();
            world && world->getGameProfile() == ESM::GameProfile::Oblivion
            && ptr.get<ESM::Book>()->mBase->mData.mIsScroll)
        {
            const auto* native = world->getStore().get<ESM4::Book>().search(ptr.getCellRef().getRefId());
            if (native && native->mEnchantment.isZeroOrUnset())
                return std::make_unique<MWWorld::ActionRead>(ptr);
            if (native && (MWWorld::resolveOblivionScrollProjectile(world->getStore(), *native)
                || MWWorld::resolveOblivionScrollChameleon(world->getStore(), *native)))
                return std::make_unique<SelectNativeScroll>(ptr);
            return std::make_unique<MWWorld::FailedAction>("You cannot use this scroll.");
        }
        return std::make_unique<MWWorld::ActionRead>(ptr);
    }

    MWWorld::Ptr Book::copyToCellImpl(const MWWorld::ConstPtr& ptr, MWWorld::CellStore& cell) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        return MWWorld::Ptr(cell.insert(ref), &cell);
    }

    int Book::getEnchantmentPoints(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();

        return ref->mBase->mData.mEnchant;
    }

    bool Book::canSell(const MWWorld::ConstPtr& item, int npcServices) const
    {
        return (npcServices & ESM::NPC::Books)
            || ((npcServices & ESM::NPC::MagicItems) && !getEnchantment(item).empty());
    }

    float Book::getWeight(const MWWorld::ConstPtr& ptr) const
    {
        const MWWorld::LiveCellRef<ESM::Book>* ref = ptr.get<ESM::Book>();
        if (ref->mBase->mId.getIf<ESM::FormId>())
            if (const auto* world = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull()))
                return world->oblivionBookWeight(*ref->mBase);
        return ref->mBase->mData.mWeight;
    }
}

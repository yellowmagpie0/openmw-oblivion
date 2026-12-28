#include <games/oblivion/rules/movementdefaults.hpp>
#include <games/oblivion/rules/sociallimits.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/ui/locktext.hpp>
#include <games/oblivion/ui/windows.hpp>
#include "esm4interactive.hpp"

#include <apps/openmw/mwclass/actorrules.hpp>
#include <apps/openmw/mwclass/container.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>

#include <MyGUI_TextIterator.h>
#include <MyGUI_UString.h>

#include <components/debug/debuglog.hpp>
#include <components/esm3/loadclas.hpp>
#include <components/esm3/doorstate.hpp>
#include <components/esm3/loadskil.hpp>
#include <components/esm4/loadlvli.hpp>
#include <games/oblivion/rules/npcplacement.hpp>
#include <games/oblivion/rules/playermechanics.hpp>

#include <apps/openmw/mwbase/environment.hpp>
#include <games/oblivion/mechanics/oblivioncombat.hpp>
#include <games/oblivion/mechanics/oblivionmelee.hpp>
#include <apps/openmw/mwbase/mechanicsmanager.hpp>
#include <apps/openmw/mwbase/windowmanager.hpp>
#include <apps/openmw/mwbase/world.hpp>

#include <apps/openmw/mwmechanics/creaturestats.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <apps/openmw/mwworld/actionopen.hpp>
#include <games/oblivion/classes/actionhorse.hpp>
#include <apps/openmw/mwworld/actiontalk.hpp>
#include <apps/openmw/mwphysics/physicssystem.hpp>

#include <apps/openmw/mwrender/objects.hpp>
#include <apps/openmw/mwrender/renderinginterface.hpp>

#include <apps/openmw/mwworld/actiondoor.hpp>
#include <apps/openmw/mwworld/actionteleport.hpp>
#include <apps/openmw/mwworld/failedaction.hpp>
#include <apps/openmw/mwworld/manualref.hpp>
#include <games/oblivion/world/oblivionactorstats.hpp>
#include <games/oblivion/world/oblivioninteraction.hpp>
#include <games/oblivion/world/obliviongate.hpp>
#include <games/oblivion/world/oblivionlevelled.hpp>
#include <games/oblivion/world/oblivionprofileservices.hpp>
#include <games/oblivion/scripts/oblivionscriptmanager.hpp>
#include <games/oblivion/world/oblivionownership.hpp>
#include <games/oblivion/world/obliviontrespass.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>

#include <games/oblivion/rules/bipedmodel.hpp>
#include <components/esm4/loadnpc.hpp>

namespace MWClass
{
    std::optional<VFS::Path::NormalizedView> ESM4Impl::nativeBipedWorldModel(
        const MWWorld::ConstPtr& ptr, const ESM::Path& male, const ESM::Path& female)
    {
        auto* baseWorld = MWBase::Environment::get().getWorldOrNull();
        if (!baseWorld || baseWorld->getGameProfile() != ESM::GameProfile::Oblivion) return std::nullopt;
        auto* nativeWorld = dynamic_cast<MWWorld::World*>(baseWorld);
        if (!nativeWorld) throw std::logic_error("native biped model requires its concrete World owner");
        auto& world = *nativeWorld;
        // Native no-reference previews choose the male world role.
        const auto owner = ptr.getCellRef().getNativeReference()
            ? MWWorld::oblivionBipedReferenceOwner(world, ptr) : ESM::FormId{};
        const auto* npc = world.getStore().get<ESM4::Npc>().search(ESM::RefId(owner));
        const bool isFemale = npc && (npc->mBaseConfig.tes4.flags & ESM4::Npc::TES4_Female);
        return ESM4::bipedModelForSex(male, female, isFemale).getNormalized();
    }

    namespace
    {
        bool canUseScriptedPortal(MWWorld::World& world, const MWWorld::Ptr& door, const MWWorld::Ptr& actor)
        {
            const auto& ref = door.getCellRef();
            const auto* scripts = MWWorld::scriptHost(world);
            if (!ref.getTeleport() || !scripts || !scripts->isScriptActivating(ref.getFormKey())
                || actor.isEmpty() || actor == world.getPlayerPtr() || ref.getOwner().empty())
                return false;
            if (ref.getOwner() == actor.getCellRef().getRefId())
                return true;

            const auto faction = world.getStore().get<ESM4::Faction>().findFormKey(ref.getOwner());
            return faction && MWWorld::Game::getFactionRank(world, actor.getCellRef().getFormKey(), *faction)
                >= std::max(0, ref.getFactionRank());
        }

        void fillCreatureInventory(ESM4CreatureCustomData& data, const std::vector<ESM4::InventoryItem>& items,
            const MWWorld::ESMStore& store)
        {
            auto* world = MWBase::Environment::get().getWorldOrNull();
            const bool native = world && world->getGameProfile() == ESM::GameProfile::Oblivion;
            const bool hasLevelledItems = native && std::any_of(items.begin(), items.end(), [&](const auto& item) {
                return item.count != 0 && store.get<ESM4::LevelledItem>().search(
                    ESM::FormId::fromUint32(item.item));
            });
            const auto expanded = hasLevelledItems ? MWWorld::expandOblivionLevelledItems(store, items,
                world->getPlayerPtr().getClass().getCreatureStats(world->getPlayerPtr()).getLevel(), world->getPrng()) : items;
            for (const ESM4::InventoryItem& item : expanded)
            {
                if (item.count == 0)
                    continue;
                const ESM::RefId nativeId(ESM::FormId::fromUint32(item.item));
                const ESM::RefId sharedId = MWWorld::OblivionProfileServices::sharedItemId(store, nativeId);
                try
                {
                    static_cast<void>(ESM4::inventoryItemCount(item));
                    const int count = item.count;
                    MWWorld::ManualRef ref(store, sharedId, count);
                    data.mInventoryStore.add(ref.getPtr(), count, false);
                }
                catch (const std::exception& error)
                {
                    Log(Debug::Warning) << "Oblivion creature inventory item " << nativeId.toDebugString()
                                        << " was not projected: " << error.what();
                }
            }
        }

        bool isRunning(const MWWorld::Ptr& ptr)
        {
            return MWBase::Environment::get().getMechanicsManager()->isRunning(ptr);
        }

        bool isSneaking(const MWWorld::Ptr& ptr)
        {
            return MWBase::Environment::get().getMechanicsManager()->isSneaking(ptr);
        }

        void setActionSound(MWWorld::Action& action, const ESM::FormId& sound)
        {
            if (!sound.isZeroOrUnset())
            {
                action.setSound(ESM::RefId(sound));
                Log(Debug::Info) << "M5 sound selection: form=" << ESM::RefId(sound).toDebugString();
            }
        }

        void appendReferenceState(MWGui::ToolTipInfo& info, const MWWorld::ConstPtr& ptr, bool showLock = true)
        {
            if (showLock && ptr.getCellRef().isLocked())
            {
                const int level = ptr.getCellRef().getLockLevel();
                if (const auto* world = MWBase::Environment::get().getWorldOrNull())
                    info.text += "\n" + Oblivion::Ui::lockLabel(world->getStore(), level);
                else
                    info.text += "\n" + std::to_string(std::max(0, level));
            }
            if (!ptr.getCellRef().getOwner().empty())
                info.text += "\nOwned";
        }
    }

    ESM4Activator::ESM4Activator()
        : ESM4InteractiveBase(ESM4::Activator::sRecordId)
    {
    }

    std::string_view ESM4Activator::getName(const MWWorld::ConstPtr& ptr) const
    {
        const ESM4::Activator* activator = ptr.get<ESM4::Activator>()->mBase;
        if (!activator->mFullName.empty())
            return activator->mFullName;
        if (!activator->mActivationPrompt.empty())
            return activator->mActivationPrompt;
        return {};
    }

    void ESM4Activator::insertObjectPhysics(const MWWorld::Ptr& ptr, const std::string& model,
        const osg::Quat& rotation, MWPhysics::PhysicsSystem& physics) const
    {
        // Scripted activators can transition collision nodes at runtime. Keep their
        // collision representation available even when the visual NIF marks the
        // corresponding geometry as camera-only or non-colliding.
        const bool scripted = !ptr.get<ESM4::Activator>()->mBase->mScriptId.isZeroOrUnset();
        physics.addObject(ptr, VFS::Path::toNormalized(model), rotation, MWPhysics::CollisionType_World,
            !scripted);
    }

    std::unique_ptr<MWWorld::Action> ESM4Activator::activate(
        const MWWorld::Ptr& ptr, const MWWorld::Ptr&) const
    {
        auto action = std::make_unique<MWWorld::OblivionInteractionAction>(
            ptr, MWWorld::OblivionInteractionKind::Activator);
        setActionSound(*action, ptr.get<ESM4::Activator>()->mBase->mActivationSound);
        return action;
    }

    ESM4Book::ESM4Book()
        : ESM4InteractiveBase(ESM4::Book::sRecordId)
    {
    }

    std::unique_ptr<MWWorld::Action> ESM4Book::activate(const MWWorld::Ptr& ptr, const MWWorld::Ptr&) const
    {
        return std::make_unique<MWWorld::OblivionInteractionAction>(ptr, MWWorld::OblivionInteractionKind::Book);
    }

    ESM4Container::ESM4Container()
        : ESM4InteractiveBase(ESM4::Container::sRecordId)
    {
    }

    std::unique_ptr<MWWorld::Action> ESM4Container::activate(
        const MWWorld::Ptr& ptr, const MWWorld::Ptr&) const
    {
        auto action = std::make_unique<MWWorld::OblivionInteractionAction>(
            ptr, MWWorld::OblivionInteractionKind::Container);
        if (!ptr.getCellRef().isLocked() && ptr.getCellRef().getOwner().empty())
            setActionSound(*action, ptr.get<ESM4::Container>()->mBase->mOpenSound);
        return action;
    }

    MWGui::ToolTipInfo ESM4Container::getToolTipInfo(const MWWorld::ConstPtr& ptr, int count) const
    {
        MWGui::ToolTipInfo info = ESM4InteractiveBase::getToolTipInfo(ptr, count);
        appendReferenceState(info, ptr);
        return info;
    }

    void ESM4Container::ensureCustomData(const MWWorld::Ptr& ptr) const
    {
        if (ptr.getRefData().getCustomData())
            return;

        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
        if (!world)
            throw std::logic_error("Native container inventory requires a world");
        auto data = std::make_unique<ContainerCustomData>();
        world->getWorldModel().registerPtr(ptr);
        auto staged = MWWorld::Game::prepareContainerInventory(*world, ptr);
        data->mStore = std::move(static_cast<MWWorld::ContainerStore&>(*staged));
        data->mStore.setPtr(ptr);
        ptr.getRefData().setCustomData(std::move(data));
    }

    MWWorld::ContainerStore& ESM4Container::getContainerStore(const MWWorld::Ptr& ptr) const
    {
        ensureCustomData(ptr);
        return ptr.getRefData().getCustomData()->asContainerCustomData().mStore;
    }

    ESM4Creature::ESM4Creature()
        : MWWorld::RegisteredClass<ESM4Creature, Actor>(ESM4::Creature::sRecordId)
    {
    }

    void ESM4Creature::ensureCustomData(const MWWorld::Ptr& ptr) const
    {
        if (ptr.getRefData().getCustomData())
            return;

        auto data = std::make_unique<ESM4CreatureCustomData>();
        const ESM4::Creature* base = ptr.get<ESM4::Creature>()->mBase;
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
        const auto* rules = world ? world->classRules() : nullptr;
        auto savedInventory = rules ? rules->mSavedInventory(*world, ptr) : nullptr;
        const MWWorld::ESMStore* store = MWBase::Environment::get().getESMStore();
        if (base->mAttackReach)
        {
            const auto calculated = MWWorld::resolveOblivionActorConstructionStats(*store, base->mId,
                base->mBaseConfig.tes4.flags & ESM4::Creature::TES4_PCLevelOffset);
            data->mCreatureStats.initializeBaseStats(calculated.mAttributes,
                {float(calculated.mHealth), float(calculated.mMagicka), float(calculated.mFatigue)},
                calculated.mLevel);
            data->mNativeSkills.emplace();
            std::copy(calculated.mSkills.begin(), calculated.mSkills.end(), data->mNativeSkills->begin());
            data->mNativeDamage = calculated.mNaturalDamage;
        }
        else
        {
            const auto attributes = std::array<std::uint8_t, 8>{ base->mData.attribs.strength,
                base->mData.attribs.intelligence, base->mData.attribs.willpower, base->mData.attribs.agility,
                base->mData.attribs.speed, base->mData.attribs.endurance, base->mData.attribs.personality,
                base->mData.attribs.luck };
            for (std::size_t i = 0; i < attributes.size(); ++i)
                data->mCreatureStats.setAttribute(ESM::Attribute::indexToRefId(static_cast<int>(i)), attributes[i]);
            data->mCreatureStats.setHealth(MWMechanics::DynamicStat<float>(static_cast<float>(base->mData.health)));
            data->mCreatureStats.setMagicka(
                MWMechanics::DynamicStat<float>(static_cast<float>(base->mBaseConfig.tes4.baseSpell)));
            data->mCreatureStats.setFatigue(
                MWMechanics::DynamicStat<float>(static_cast<float>(base->mBaseConfig.tes4.fatigue)));
            data->mCreatureStats.setLevel(std::max(1, static_cast<int>(base->mBaseConfig.tes4.levelOrOffset)));
        }
        data->mCreatureStats.setAiSetting(MWMechanics::AiSetting::Hello, base->mAIData.energyLevel);
        data->mCreatureStats.setAiSetting(MWMechanics::AiSetting::Fight, base->mAIData.aggression);
        data->mCreatureStats.setAiSetting(MWMechanics::AiSetting::Flee, base->mAIData.confidence);
        data->mCreatureStats.setAiSetting(MWMechanics::AiSetting::Alarm, base->mAIData.responsibility);
        data->mInventoryStore.setPtr(ptr);
        if (savedInventory)
            data->mInventoryStore.swapPreparedContents(*savedInventory);
        else
            fillCreatureInventory(*data, base->mInventory, *store);
        // Adding projected inventory stacks can advance the WorldModel pointer
        // registry. Refresh the owner SafePtr before native equipment
        // initialization accesses the owning actor.
        data->mInventoryStore.setPtr(ptr);
        ptr.getRefData().setCustomData(std::move(data));
        ESM4CreatureCustomData& initialized = ptr.getRefData().getCustomData()->asESM4CreatureCustomData();
        initialized.mInventoryStore.setPtr(ptr);
        if (!savedInventory)
            MWWorld::OblivionProfileServices::equipNativeApparel(initialized.mInventoryStore, *store);
        initialized.mInventoryStore.setPtr(ptr);
        if (rules)
            rules->mAfterActorCreated(*world, ptr);
    }

    MWWorld::Ptr ESM4Creature::copyToCellImpl(const MWWorld::ConstPtr& ptr, MWWorld::CellStore& cell) const
    {
        const MWWorld::LiveCellRef<ESM4::Creature>* ref = ptr.get<ESM4::Creature>();
        MWWorld::Ptr result(cell.insert(ref), &cell);
        if (result.getRefData().getCustomData())
            result.getClass().getInventoryStore(result).setPtr(result);
        return result;
    }

    std::string_view ESM4Creature::getName(const MWWorld::ConstPtr& ptr) const
    {
        const auto* base = ptr.get<ESM4::Creature>()->mBase;
        return MWWorld::oblivionActorName(base->mFormKey, base->mFullName);
    }

    MWGui::ToolTipInfo ESM4Creature::getToolTipInfo(const MWWorld::ConstPtr& ptr, int count) const
    {
        return ESM4Impl::getToolTipInfo(getName(ptr), count);
    }

    MWMechanics::CreatureStats& ESM4Creature::getCreatureStats(const MWWorld::Ptr& ptr) const
    {
        ensureCustomData(ptr);
        return ptr.getRefData().getCustomData()->asESM4CreatureCustomData().mCreatureStats;
    }

    MWWorld::ContainerStore& ESM4Creature::getContainerStore(const MWWorld::Ptr& ptr) const
    {
        ensureCustomData(ptr);
        return ptr.getRefData().getCustomData()->asESM4CreatureCustomData().mInventoryStore;
    }

    MWWorld::InventoryStore& ESM4Creature::getInventoryStore(const MWWorld::Ptr& ptr) const
    {
        ensureCustomData(ptr);
        return ptr.getRefData().getCustomData()->asESM4CreatureCustomData().mInventoryStore;
    }

    ESM::RefId ESM4Creature::getScript(const MWWorld::ConstPtr& ptr) const
    {
        return ESM::RefId(ptr.get<ESM4::Creature>()->mBase->mScriptId);
    }

    float ESM4Creature::getCapacity(const MWWorld::Ptr& ptr) const
    {
        return ESM4::Movement::carryingCapacity(
            getCreatureStats(ptr).getAttribute(ESM::Attribute::Strength).getModified());
    }

    float ESM4Creature::getArmorRating(const MWWorld::Ptr& ptr, bool) const
    {
        return MWMechanics::oblivionArmorRating(*MWBase::Environment::get().getWorld(), ptr);
    }

    bool ESM4Creature::isEssential(const MWWorld::ConstPtr& ptr) const
    {
        if (const auto* world = dynamic_cast<const MWWorld::World*>(MWBase::Environment::get().getWorldOrNull()))
            if (const auto essential = MWWorld::Game::getEssentialOverride(*world, ptr.get<ESM4::Creature>()->mBase->mFormKey))
                return *essential;
        return (ptr.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags & ESM4::Creature::TES4_Essential) != 0;
    }

    bool ESM4Creature::isPersistent(const MWWorld::ConstPtr& ptr) const
    {
        return (ptr.get<ESM4::Creature>()->mBase->mFlags & ESM4::Rec_Persistent) != 0;
    }

    int ESM4Creature::getServices(const MWWorld::ConstPtr&) const
    {
        return 0;
    }

    MWMechanics::Movement& ESM4Creature::getMovementSettings(const MWWorld::Ptr& ptr) const
    {
        ensureCustomData(ptr);
        return ptr.getRefData().getCustomData()->asESM4CreatureCustomData().mMovement;
    }

    float ESM4Creature::getMaxSpeed(const MWWorld::Ptr& ptr) const
    {
        const MWMechanics::CreatureStats& stats = getCreatureStats(ptr);
        if (stats.isParalyzed() || stats.getKnockedDown() || stats.isDead())
            return 0.f;
        if (MWBase::Environment::get().getWorld()->isSwimming(ptr))
            return getSwimSpeed(ptr);
        return isRunning(ptr) ? getRunSpeed(ptr) : getWalkSpeed(ptr);
    }

    float ESM4Creature::getJump(const MWWorld::Ptr& ptr) const
    {
        const MWMechanics::CreatureStats& stats = getCreatureStats(ptr);
        if (stats.isParalyzed() || stats.getKnockedDown() || stats.isDead())
            return 0.f;
        return ESM4::playerJumpVelocity(ESM4::Movement::CreatureJumpAcrobatics, getEncumbrance(ptr), getCapacity(ptr));
    }

    float ESM4Creature::getWalkSpeed(const MWWorld::Ptr& ptr) const
    {
        return ESM4::playerWalkSpeed(getCreatureStats(ptr).getAttribute(ESM::Attribute::Speed).getModified(),
            getEncumbrance(ptr), getCapacity(ptr), isSneaking(ptr));
    }

    float ESM4Creature::getRunSpeed(const MWWorld::Ptr& ptr) const
    {
        return ESM4::playerRunSpeed(getCreatureStats(ptr).getAttribute(ESM::Attribute::Speed).getModified(),
            getEncumbrance(ptr), getCapacity(ptr));
    }

    float ESM4Creature::getSwimSpeed(const MWWorld::Ptr& ptr) const
    {
        return isRunning(ptr) ? getRunSpeed(ptr) : getWalkSpeed(ptr);
    }

    bool ESM4Creature::isBipedal(const MWWorld::ConstPtr& ptr) const
    {
        return (ptr.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags & ESM4::Creature::TES4_Biped) != 0;
    }

    bool ESM4Creature::canFly(const MWWorld::ConstPtr& ptr) const
    {
        return (ptr.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags & ESM4::Creature::TES4_Flies) != 0;
    }

    bool ESM4Creature::canSwim(const MWWorld::ConstPtr& ptr) const
    {
        return (ptr.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags
            & (ESM4::Creature::TES4_Swims | ESM4::Creature::TES4_Biped)) != 0;
    }

    bool ESM4Creature::canWalk(const MWWorld::ConstPtr& ptr) const
    {
        return (ptr.get<ESM4::Creature>()->mBase->mBaseConfig.tes4.flags
            & (ESM4::Creature::TES4_Walks | ESM4::Creature::TES4_Biped)) != 0;
    }

    int ESM4Creature::getBaseFightRating(const MWWorld::ConstPtr& ptr) const
    {
        return ptr.get<ESM4::Creature>()->mBase->mAIData.aggression;
    }

    ESM::RefId ESM4Creature::getPrimaryFaction(const MWWorld::ConstPtr& ptr) const
    {
        return ESM::RefId(ESM::FormId::fromUint32(ptr.get<ESM4::Creature>()->mBase->mFaction.faction));
    }

    int ESM4Creature::getPrimaryFactionRank(const MWWorld::ConstPtr& ptr) const
    {
        return ptr.get<ESM4::Creature>()->mBase->mFaction.faction == 0
            ? -1
            : ptr.get<ESM4::Creature>()->mBase->mFaction.rank;
    }

    float ESM4Creature::getSkill(const MWWorld::Ptr& ptr, ESM::RefId id) const
    {
        ensureCustomData(ptr);
        const auto& data = ptr.getRefData().getCustomData()->asESM4CreatureCustomData();
        if (data.mNativeSkills)
        {
            const auto& ids = MWWorld::oblivionSkillIds();
            const auto found = std::find(ids.begin(), ids.end(), id);
            if (found == ids.end())
                throw std::invalid_argument("unsupported skill on a native creature");
            // The live Creature AV wrappers remap Marksman (AV28) to
            // combat (AV12), unlike the base-form getter's seven-skill groups.
            const auto index = id == ESM::Skill::Marksman ? 0 : std::distance(ids.begin(), found);
            return (*data.mNativeSkills)[index];
        }
        const ESM::Skill* skill = MWBase::Environment::get().getESMStore()->get<ESM::Skill>().search(id);
        if (skill == nullptr)
            return 0.f;
        switch (skill->mData.mSpecialization)
        {
            case ESM::Class::Combat:
                return ptr.get<ESM4::Creature>()->mBase->mData.combat;
            case ESM::Class::Magic:
                return ptr.get<ESM4::Creature>()->mBase->mData.magic;
            case ESM::Class::Stealth:
                return ptr.get<ESM4::Creature>()->mBase->mData.stealth;
            default:
                return 0.f;
        }
    }

    VFS::Path::NormalizedView ESM4Creature::getModel(const MWWorld::ConstPtr& ptr) const
    {
        return ptr.get<ESM4::Creature>()->mBase->mModel.getNormalized();
    }

    void ESM4Creature::adjustScale(const MWWorld::ConstPtr& ptr, osg::Vec3f& scale, bool rendering) const
    {
        const auto* base = ptr.get<ESM4::Creature>()->mBase;
        if (!base->mAttackReach)
        {
            if (rendering) scale *= base->mBaseScale;
            return;
        }
        // Native Creature BNAM scales the actor, including its collision and
        // navigation body. Rendering-only scaling leaves small creatures too
        // large to approach within their equally scaled natural attack reach.
        osg::Vec3f prepared;
        for (unsigned axis = 0; axis < 3; ++axis)
        {
            const auto value = ESM4::creaturePlacementScale(scale[axis], base->mBaseScale);
            if (!value) throw std::invalid_argument("unrepresentable native Creature scene scale");
            prepared[axis] = *value;
        }
        scale = prepared;
    }

    void ESM4Creature::insertObjectRendering(const MWWorld::Ptr& ptr, const std::string& model,
        MWRender::RenderingInterface& renderingInterface) const
    {
        if (!model.empty())
            renderingInterface.getObjects().insertCreature4(ptr, model);
    }

    std::unique_ptr<MWWorld::Action> ESM4Creature::activate(
        const MWWorld::Ptr& ptr, const MWWorld::Ptr& actor) const
    {
        auto* nativeWorld = dynamic_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        if (nativeWorld && nativeWorld->getGameProfile() == ESM::GameProfile::Oblivion
            && !MWWorld::Game::isDefaultActivation(*nativeWorld))
            return std::make_unique<MWWorld::OblivionInteractionAction>(ptr, MWWorld::OblivionInteractionKind::Actor);
        const MWMechanics::CreatureStats& stats = getCreatureStats(ptr);
        if (stats.isDead())
            return std::make_unique<MWWorld::ActionOpen>(ptr);
        if (nativeWorld && MWMechanics::packageService(*nativeWorld)
            && MWMechanics::packageService(*nativeWorld)->isHorse(ptr))
            return std::make_unique<MWWorld::ActionHorse>(ptr);
        // The activation script has already had its opportunity. A living
        // animal has no default player greeting, even outside combat.
        if (nativeWorld && nativeWorld->getGameProfile() == ESM::GameProfile::Oblivion
            && actor == nativeWorld->getPlayerPtr())
            return std::make_unique<MWWorld::FailedAction>();
        if (!stats.getKnockedDown())
            return std::make_unique<MWWorld::ActionTalk>(ptr);
        return std::make_unique<MWWorld::FailedAction>();
    }

    ESM4Door::ESM4Door()
        : ESM4InteractiveBase(ESM4::Door::sRecordId)
    {
    }

    void ESM4Door::insertObject(const MWWorld::Ptr& ptr, const std::string& model, const osg::Quat& rotation,
        MWPhysics::PhysicsSystem& physics) const
    {
        insertObjectPhysics(ptr, model, rotation, physics);

        // A door can be paged out while an open/close transition is in
        // progress. Resume that transition when the native reference becomes
        // resident, exactly as the TES3 door class does.
        if (ptr.getRefData().getCustomData())
        {
            const ESM4DoorCustomData& customData
                = ptr.getRefData().getCustomData()->asESM4DoorCustomData();
            if (customData.mDoorState != MWWorld::DoorState::Idle)
                MWBase::Environment::get().getWorld()->activateDoor(ptr, customData.mDoorState);
        }
    }

    void ESM4Door::insertObjectPhysics(const MWWorld::Ptr& ptr, const std::string& model, const osg::Quat& rotation,
        MWPhysics::PhysicsSystem& physics) const
    {
        physics.addObject(ptr, VFS::Path::toNormalized(model), rotation, MWPhysics::CollisionType_Door);
    }

    void ESM4Door::ensureCustomData(const MWWorld::Ptr& ptr) const
    {
        if (!ptr.getRefData().getCustomData())
            ptr.getRefData().setCustomData(std::make_unique<ESM4DoorCustomData>());
    }

    MWWorld::DoorState ESM4Door::getDoorState(const MWWorld::ConstPtr& ptr) const
    {
        if (!ptr.getRefData().getCustomData())
            return MWWorld::DoorState::Idle;
        const ESM4DoorCustomData& customData = ptr.getRefData().getCustomData()->asESM4DoorCustomData();
        return customData.mDoorState;
    }

    void ESM4Door::setDoorState(const MWWorld::Ptr& ptr, MWWorld::DoorState state) const
    {
        if (ptr.getCellRef().getTeleport())
            throw std::runtime_error("load doors can't be moved");
        ensureCustomData(ptr);
        ESM4DoorCustomData& customData = ptr.getRefData().getCustomData()->asESM4DoorCustomData();
        customData.mDoorState = state;
    }

    void ESM4Door::readAdditionalState(const MWWorld::Ptr& ptr, const ESM::ObjectState& state) const
    {
        if (!state.mHasCustomState)
            return;
        ensureCustomData(ptr);
        ESM4DoorCustomData& customData = ptr.getRefData().getCustomData()->asESM4DoorCustomData();
        const ESM::DoorState& doorState = state.asDoorState();
        const int value = doorState.mDoorState;
        customData.mDoorState = value >= static_cast<int>(MWWorld::DoorState::Idle)
                && value <= static_cast<int>(MWWorld::DoorState::Closing)
            ? static_cast<MWWorld::DoorState>(value)
            : MWWorld::DoorState::Idle;
    }

    void ESM4Door::writeAdditionalState(const MWWorld::ConstPtr& ptr, ESM::ObjectState& state) const
    {
        if (!ptr.getRefData().getCustomData())
        {
            state.mHasCustomState = false;
            return;
        }

        const ESM4DoorCustomData& customData = ptr.getRefData().getCustomData()->asESM4DoorCustomData();
        ESM::DoorState& doorState = state.asDoorState();
        doorState.mDoorState = static_cast<int>(customData.mDoorState);
    }

    std::unique_ptr<MWWorld::Action> ESM4Door::activate(
        const MWWorld::Ptr& ptr, const MWWorld::Ptr& actor) const
    {
        const ESM4::Door* door = ptr.get<ESM4::Door>()->mBase;
        auto* world = static_cast<MWWorld::World*>(
            static_cast<MWBase::World*>(MWBase::Environment::get().getWorld()));
        if (!MWWorld::Game::isDefaultActivation(*world))
            return std::make_unique<MWWorld::OblivionInteractionAction>(
                ptr, MWWorld::OblivionInteractionKind::Door);
        bool shareTrespassExit = false;
        if (ptr.getCellRef().isLocked())
        {
            const auto* placed = ptr.getCellRef().getNativeReference();
            const ESM::RefId key = placed ? MWWorld::oblivionDoorLockKey(world->getStore(), *placed) : ESM::RefId{};
            bool hasKey = false;
            if (!actor.isEmpty())
                hasKey = !actor.getClass().getContainerStore(actor).search(key).isEmpty();
            // Keep the player fallback for projected/native inventory
            // identities. NPCs must pass through their own container above;
            // the default activation path must never unlock for them.
            if (!hasKey && actor == world->getPlayerPtr())
                hasKey = !key.empty() && MWWorld::Game::playerHasItem(*world, key);
            if (!key.empty() && hasKey)
            {
                ptr.getCellRef().unlock();
                if (actor == world->getPlayerPtr())
                    Oblivion::notifyUsedKey(world->getStore(), key, true);
            }
            // An authorized scripted passage leaves the lock intact for subsequent activators.
            else if (!canUseScriptedPortal(*world, ptr, actor)
                && !MWWorld::oblivionPlayerHasDoorOwnershipClaim(*world, ptr, actor)
                && !(shareTrespassExit = MWWorld::oblivionPlayerHasDoorExitPermission(*world, ptr, actor)))
            {
                Log(Debug::Info) << "M5 door activation: result=locked ref="
                                 << ptr.getCellRef().getFormKey().serialize() << " level="
                                 << ptr.getCellRef().getLockLevel();
                const int level = ptr.getCellRef().getLockLevel();
                return std::make_unique<MWWorld::FailedAction>(level == ESM4::KeyOnlyLockLevel
                        ? "#{sImpossibleLock}"
                        : std::format("{} ({})", getName(ptr), Oblivion::Ui::lockLabel(world->getStore(), level)),
                    ptr);
            }
        }

        if (actor == world->getPlayerPtr() && world->isPlayerInJail())
            if (auto* scripts = MWWorld::scriptHost(*world))
                scripts->usePrisonDoor(ptr);
        if (ptr.getCellRef().getTeleport())
        {
            Log(Debug::Info) << "M5 door activation: result=teleport ref="
                             << ptr.getCellRef().getFormKey().serialize() << " destination="
                             << ptr.getCellRef().getDestCell();
            const auto* source = world->getStore().search<ESM4::Reference>(ptr.getCellRef().getFormKey());
            // Nearby native followers leave with the player on an authorized
            // exit. The same lock still governs later independent crossings.
            auto action = std::make_unique<MWWorld::ActionTeleport>(ptr.getCellRef().getDestCell(),
                ptr.getCellRef().getDoorDest(), actor == world->getPlayerPtr(),
                source ? source->mDoor.destDoor : ESM::FormId{}, shareTrespassExit);
            setActionSound(*action, door->mOpenSound);
            return action;
        }

        if (!door->mRandomTeleportDestinations.empty())
        {
            const auto* source = world->getStore().search<ESM4::Reference>(ptr.getCellRef().getFormKey());
            auto* scripts = MWWorld::scriptHost(*world);
            if (const auto* marker = source && scripts ? scripts->resolveRandomOblivionGate(*source) : nullptr)
            {
                auto cell = MWWorld::oblivionGateLandingCell(*world, *marker);
                Log(Debug::Info) << "Oblivion gate travel: ref=" << source->mFormKey.serialize()
                                 << " marker=" << marker->mFormKey.serialize();
                auto action = std::make_unique<MWWorld::ActionTeleport>(cell, marker->mPos, actor == world->getPlayerPtr());
                setActionSound(*action, door->mOpenSound);
                return action;
            }
            return std::make_unique<MWWorld::FailedAction>();
        }

        auto action = std::make_unique<MWWorld::ActionDoor>(ptr);
        Log(Debug::Info) << "M5 door activation: result=animated ref="
                         << ptr.getCellRef().getFormKey().serialize();
        const float current = ptr.getRefData().getPosition().rot[2];
        const float closed = ptr.getCellRef().getPosition().rot[2];
        setActionSound(*action, current == closed ? door->mOpenSound : door->mCloseSound);
        return action;
    }

    MWGui::ToolTipInfo ESM4Door::getToolTipInfo(const MWWorld::ConstPtr& ptr, int count) const
    {
        MWGui::ToolTipInfo info = ESM4InteractiveBase::getToolTipInfo(ptr, count);
        auto* world = dynamic_cast<MWWorld::World*>(MWBase::Environment::get().getWorldOrNull());
        appendReferenceState(info, ptr,
            !world || !MWWorld::oblivionPlayerHasDoorOwnershipClaim(*world, ptr, world->getPlayerPtr()));
        if (ptr.getCellRef().getTeleport())
        {
            if (world && ptr.getCellRef().isLocked() && ptr.getCell() == world->getPlayerPtr().getCell()
                && MWWorld::oblivionPlayerHasDoorExitPermission(*world, ptr, world->getPlayerPtr()))
                info.text += "\nExit permitted";
            const ESM::RefId cell = ptr.getCellRef().getDestCell();
            if (!cell.empty())
                info.text += "\nDoor to " + std::string(MWBase::Environment::get().getWorld()->getCellName(
                                               &MWBase::Environment::get().getWorldModel()->getCell(cell)));
        }
        return info;
    }

    ESM4Flora::ESM4Flora()
        : ESM4InteractiveBase(ESM4::Flora::sRecordId)
    {
    }

    std::unique_ptr<MWWorld::Action> ESM4Flora::activate(const MWWorld::Ptr& ptr, const MWWorld::Ptr&) const
    {
        auto action
            = std::make_unique<MWWorld::OblivionInteractionAction>(ptr, MWWorld::OblivionInteractionKind::Flora);
        if (ptr.getCellRef().getOwner().empty())
            setActionSound(*action, ptr.get<ESM4::Flora>()->mBase->mSound);
        return action;
    }
}

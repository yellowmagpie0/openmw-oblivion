#ifndef GAME_MWWORLD_OBLIVIONINTERACTION_H
#define GAME_MWWORLD_OBLIVIONINTERACTION_H

#include <apps/openmw/mwworld/action.hpp>

#include <cstdint>
#include <string_view>

namespace ESM
{
    struct FormKey;
}

namespace ESM4 { struct Reference; }

namespace MWWorld
{
    class World;
    class ESMStore;
    bool hasOblivionQuestItemBase(const ESMStore& store, const ESM::FormKey& base);
    bool hasOblivionItemValueBase(const ESMStore& store, const ESM::FormKey& base);
    int oblivionBaseItemValue(const World& world, const ESM::RefId& id, int projected);
    template <class Record>
    bool isOblivionQuestInventoryItem(const World& world, const Record& record);
    float oblivionQuestItemWeight(const World& world, const ESM::RefId& id, float projectedWeight);
    std::string_view oblivionAmmoEquipWarning(const World& world, const ESM::RefId& id);
    void equipUnclothedOblivionNpc(World& world, const Ptr& actor);
    bool oblivionActorInDangerousWater(const World& world, const Ptr& actor);
    ESM::RefId oblivionDoorLockKey(const ESMStore& store, const ESM4::Reference& door);

    class ContainerStore;
    void notifyOblivionInventoryChange(const ContainerStore& store, const ConstPtr& item, int delta);

    // Native script count over physical stacks, including signed int32 wrap.
    std::int32_t oblivionInventoryItemCount(const ContainerStore& inventory, const ESM::RefId& item);

    struct LockpickRequest
    {
        std::string_view mName;
        int mLevel;
        int mTumblers;
        int mSecurity;
        int mPicks;
        unsigned mSetTumblers;
        bool mSkeletonKey = false;
    };

    enum class LockpickAction { Cancel, AutoAttempt, Picked, Broken };
    struct LockpickResult
    {
        LockpickAction mAction = LockpickAction::Cancel;
        unsigned mSetTumblers = 0;
    };

    enum class OblivionInteractionKind
    {
        Activator,
        Actor,
        Book,
        Container,
        Door,
        Flora,
        Furniture,
        Take,
        TakeBook,
    };

    // Executes the deliberately small, native-TES4 interaction vocabulary used
    // by the first prison slice. Later inventory and script milestones can
    // replace individual verbs without coupling them to TES3 ContainerStore.
    class OblivionInteractionAction final : public Action
    {
    public:
        OblivionInteractionAction(const Ptr& target, OblivionInteractionKind kind);

    private:
        void executeImp(const Ptr& actor) override;

        OblivionInteractionKind mKind;
    };
}

#endif

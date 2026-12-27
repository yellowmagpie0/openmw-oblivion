#ifndef OPENMW_MWWORLD_CELLREF_H
#define OPENMW_MWWORLD_CELLREF_H

#include <string_view>
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <stdexcept>
#include <utility>

#include <components/esm/esmbridge.hpp>
#include <components/esm3/cellref.hpp>
#include <components/esm4/loadrefr.hpp>
#include <components/esm4/droprelations.hpp>
#include <components/esm4/bounditemsource.hpp>
#include <components/esm4/loadachr.hpp>

namespace ESM
{
    struct Enchantment;
    struct ObjectState;
}

namespace MWWorld
{

    /// \brief Encapsulated variant of ESM::CellRef with change tracking
    class CellRef
    {
    protected:
    public:
        explicit CellRef(const ESM::CellRef& ref);

        explicit CellRef(const ESM4::Reference& ref);
        explicit CellRef(const ESM4::ActorCharacter& ref);

        // Note: Currently unused for items in containers
        ESM::RefNum getRefNum() const noexcept;

        // Stable TES4 identity. TES3 references return a null key because their
        // persistent identity remains ESM::RefNum/RefId.
        ESM::FormKey getFormKey() const;
        const ESM4::Reference* getNativeReference() const noexcept
        { return std::get_if<ESM4::Reference>(&mCellRef.mVariant); }
        // ACRE shares the ACHR base representation in this wrapper. Borrowed
        // access avoids allocating a FormKey during transaction validation.
        const ESM4::ActorCharacter* getNativeActor() const noexcept
        { return std::get_if<ESM4::ActorCharacter>(&mCellRef.mVariant); }



        // Returns RefNum.
        // If RefNum is not set, assigns a generated one and changes the "lastAssignedRefNum" counter.
        ESM::RefNum getOrAssignRefNum(ESM::RefNum& lastAssignedRefNum);

        void setRefNum(ESM::RefNum refNum);

        // Set RefNum to its default state.
        void unsetRefNum() { setRefNum({}); }

        /// Does the RefNum have a content file?
        bool hasContentFile() const { return getRefNum().hasContentFile(); }

        // Id of object being referenced
        ESM::RefId getRefId() const
        {
            struct Visitor
            {
                ESM::RefId operator()(const ESM::CellRef& ref) { return ref.mRefID; }
                ESM::RefId operator()(const ESM4::Reference& ref) { return ref.mBaseObj; }
                ESM::RefId operator()(const ESM4::ActorCharacter& ref) { return ref.mBaseObj; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }

        const ESM4::DropRelations& getNativeDropRelations() const noexcept { return mNativeDropRelations; }
        // Fallible ownership/identity validation before publication. Private
        // instance extras are copied independently of authored records.
        void setNativeDropRelations(ESM4::DropRelations relations);
        // Prepared native publication only; no allocation or observers.
        bool swapNativeDropRelations(CellRef& prepared) noexcept;

        // Construction Set identifier carried by native TES4 placed references.
        // TES3 references do not have a separate placed-reference editor ID.
        std::string_view getEditorId() const
        {
            struct Visitor
            {
                std::string_view operator()(const ESM::CellRef&) { return {}; }
                std::string_view operator()(const ESM4::Reference& ref) { return ref.mEditorId; }
                std::string_view operator()(const ESM4::ActorCharacter& ref) { return ref.mEditorId; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }

        const ESM4::RagdollPose* getRagdollPose() const
        {
            if (const auto* actor = std::get_if<ESM4::ActorCharacter>(&mCellRef.mVariant);
                actor != nullptr && !actor->mRagdoll.mBones.empty())
                return &actor->mRagdoll;
            return nullptr;
        }

        // For doors - true if this door teleports to somewhere else, false
        // if it should open through animation.
        bool getTeleport() const
        {
            struct Visitor
            {
                bool operator()(const ESM::CellRef& ref) { return ref.mTeleport; }
                bool operator()(const ESM4::Reference& ref) { return !ref.mDoor.destDoor.isZeroOrUnset(); }
                // Actor references are never doors.  Returning the neutral
                // value keeps generic world/UI paths total when they inspect
                // a heterogeneous reference collection.
                bool operator()(const ESM4::ActorCharacter&) { return false; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }

        // Teleport location for the door, if this is a teleporting door.
        ESM::Position getDoorDest() const;

        // Destination cell for doors (optional)
        ESM::RefId getDestCell() const;

        // Scale applied to mesh
        float getScale() const
        {
            return std::visit([&](auto&& ref) { return ref.mScale; }, mCellRef.mVariant);
        }
        void setScale(float scale);

        std::uint8_t getNativeSoulLevel() const;
        void setNativeSoulLevel(std::uint8_t level);
        const ESM::FormKey& getNativeWeaponPoison() const noexcept { return mNativeWeaponPoison; }
        void setNativeWeaponPoison(ESM::FormKey poison)
        {
            if (!poison.isNull() && (!(poison.isContent() || (poison.isDynamic() && poison.mNamespace == "shared-item" && poison.mValue > 0))
                || ESM::FormKey::deserialize(poison.serialize()) != poison))
                throw std::invalid_argument("Invalid native weapon coating");
            mNativeWeaponPoison = std::move(poison);
            mChanged = true;
        }
        void swapNativeWeaponPoison(ESM::FormKey& poison) noexcept
        {
            std::swap(mNativeWeaponPoison, poison);
            mChanged = true;
        }

        const ESM::FormKey& getNativeScriptOwner() const noexcept { return mNativeScriptOwner; }
        void setNativeScriptOwner(ESM::FormKey owner)
        {
            if (!owner.isNull() && (!owner.isDynamic() || owner.mNamespace != "inventory-script"
                || !owner.mValue || ESM::FormKey::deserialize(owner.serialize()) != owner))
                throw std::invalid_argument("Invalid native inventory script identity");
            mNativeScriptOwner = std::move(owner);
            mChanged = true;
        }

        const std::optional<ESM4::BoundItemSource>& getNativeBoundSource() const noexcept
        { return mNativeBoundSource; }
        void setNativeBoundSource(std::optional<ESM4::BoundItemSource> source)
        {
            if (source && (!source->mSpell.isContent()
                || ESM::FormKey::deserialize(source->mSpell.serialize()) != source->mSpell))
                throw std::invalid_argument("Invalid native bound item source");
            mNativeBoundSource = std::move(source);
        }

        // Exact inventory ExtraScale presence/value. This does not change the
        // placed reference's mesh scale or normalize explicit 1 to absence.
        std::optional<float> getNativeItemScale() const noexcept;
        void setNativeItemScale(std::optional<float> scale);
        // Snapshot validation compares bits, including signed zero, without allocation.
        bool hasNativeItemScale(std::optional<float> expected) const noexcept;

        // The *original* position and rotation as it was given in the Construction Set.
        // Current position and rotation of the object is stored in RefData.
        const ESM::Position& getPosition() const
        {
            return std::visit([](auto&& ref) -> const ESM::Position& { return ref.mPos; }, mCellRef.mVariant);
        }
        void setPosition(const ESM::Position& position);

        // Remaining enchantment charge. This could be -1 if the charge was not touched yet (i.e. full).
        float getEnchantmentCharge() const;

        // Remaining enchantment charge rescaled to the supplied maximum charge (such as one of the enchantment).
        float getNormalizedEnchantmentCharge(const ESM::Enchantment& enchantment) const;

        void setEnchantmentCharge(float charge);

        // For weapon or armor, this is the remaining item health.
        // For tools (lockpicks, probes, repair hammer) it is the remaining uses.
        // If this returns int(-1) it means full health.
        int getCharge() const
        {
            if (std::holds_alternative<ESM4::Reference>(mCellRef.mVariant) && mNativePlacedItemCondition)
                return static_cast<int>(std::min(double(std::numeric_limits<int>::max()),
                    std::ceil(double(*mNativePlacedItemCondition))));
            struct Visitor
            {
                int operator()(const ESM::CellRef& ref)
                {
                    return ref.mNativeItemCondition
                        ? static_cast<int>(std::min(double(std::numeric_limits<int>::max()),
                            std::ceil(double(*ref.mNativeItemCondition)))) : ref.mChargeInt;
                }
                int operator()(const ESM4::Reference&) { return -1; }
                int operator()(const ESM4::ActorCharacter&) { return 0; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }
        float getChargeFloat() const
        {
            struct Visitor
            {
                float operator()(const ESM::CellRef& ref) { return ref.mChargeFloat; }
                float operator()(const ESM4::Reference& /*ref*/) { return 0; }
                float operator()(const ESM4::ActorCharacter&) { return 0.f; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        } // Implemented as union with int charge
        float getChargeIntRemainder() const
        {
            struct Visitor
            {
                float operator()(const ESM::CellRef& ref) { return ref.mChargeIntRemainder; }
                float operator()(const ESM4::Reference& /*ref*/) { return 0; }
                float operator()(const ESM4::ActorCharacter&) { return 0.f; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }
        // Exact native health for projected inventory and native placed items. Missing
        // native storage reads the legacy integer/remainder or supplied maximum.
        std::optional<float> getNativeItemCondition() const;
        float getItemCondition(float maximum) const;
        void setNativeItemCondition(float condition);
        bool supportsNativeItemCondition() const noexcept;
        // Swap only the condition extra. Both supported item variants retain
        // their identity, ownership, charge, placement and all other extras.
        bool swapNativeItemCondition(CellRef& other) noexcept;
        // Prepared item charge publication; preserve durability and other extras.
        bool swapNativeEnchantmentCharge(CellRef& other) noexcept;
        // Restore an absent native extra without inventing a zero condition.
        void resetNativeItemCondition() noexcept;
        void setCharge(int charge);
        void setChargeFloat(float charge);
        void applyChargeRemainderToBeSubtracted(float chargeRemainder); // Stores remainders and applies if <= -1

        // Stores fractional part of mChargeInt
        void setChargeIntRemainder(float chargeRemainder);

        // The NPC that owns this object (and will get angry if you steal it)
        ESM::RefId getOwner() const
        {
            return std::visit([](auto&& ref) -> ESM::RefId { return ref.mOwner; }, mCellRef.mVariant);
        }
        void setOwner(const ESM::RefId& owner);

        // Name of a global variable. If the global variable is set to '1', using the object is temporarily allowed
        // even if it has an Owner field.
        // Used by bed rent scripts to allow the player to use the bed for the duration of the rent.
        const std::string& getGlobalVariable() const;

        void resetGlobalVariable();

        // ID of creature trapped in this soul gem
        ESM::RefId getSoul() const
        {
            struct Visitor
            {
                ESM::RefId operator()(const ESM::CellRef& ref) { return ref.mSoul; }
                ESM::RefId operator()(const ESM4::Reference& /*ref*/) { return ESM::RefId(); }
                ESM::RefId operator()(const ESM4::ActorCharacter&) { return ESM::RefId(); }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }
        void setSoul(const ESM::RefId& soul);

        // The faction that owns this object (and will get angry if
        // you take it and are not a faction member)
        ESM::RefId getFaction() const
        {
            struct Visitor
            {
                ESM::RefId operator()(const ESM::CellRef& ref) { return ref.mFaction; }
                ESM::RefId operator()(const ESM4::Reference& /*ref*/) { return ESM::RefId(); }
                ESM::RefId operator()(const ESM4::ActorCharacter& /*ref*/) { return ESM::RefId(); }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }
        void setFaction(const ESM::RefId& faction);

        // PC faction rank required to use the item. Sometimes is -1, which means "any rank".
        void setFactionRank(int factionRank);
        int getFactionRank() const
        {
            struct Visitor
            {
                int operator()(const ESM::CellRef& ref) { return ref.mFactionRank; }
                int operator()(const ESM4::Reference& ref) { return ref.mFactionRank.value_or(-1); }
                int operator()(const ESM4::ActorCharacter&) { return 0; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }

        // Native REFR extra presence; compatibility getFactionRank maps absence to -1.
        std::optional<std::int32_t> getNativeOwnershipRank() const
        {
            return std::visit(ESM::VisitOverload{
                [](const ESM4::Reference& ref) { return ref.mFactionRank; },
                [](const ESM::CellRef& ref) { return ref.mNativeOwnershipRank; },
                [](const auto&) { return std::optional<std::int32_t>{}; }
            }, mCellRef.mVariant);
        }

        void setNativeOwnershipRank(std::optional<std::int32_t> rank);
        ESM::RefId getNativeOwnershipGlobal() const;
        void setNativeOwnershipGlobal(const ESM::RefId& global);

        // Lock level for doors and containers
        // Positive for a locked door. 0 for a door that was never locked.
        // For an unlocked door, it is set to -(previous locklevel)
        int getLockLevel() const
        {
            struct Visitor
            {
                int operator()(const ESM::CellRef& ref) { return ref.mLockLevel; }
                int operator()(const ESM4::Reference& ref) { return ref.mLockLevel; }
                int operator()(const ESM4::ActorCharacter&) { return 0; }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }
        void setLockLevel(int lockLevel);
        void lock(int lockLevel);
        void unlock();
        bool isLocked() const;
        void setLocked(bool locked);
        // Key and trap ID names, if any
        ESM::RefId getKey() const
        {
            struct Visitor
            {
                ESM::RefId operator()(const ESM::CellRef& ref) { return ref.mKey; }
                ESM::RefId operator()(const ESM4::Reference& ref) { return ref.mKey; }
                ESM::RefId operator()(const ESM4::ActorCharacter&) { return ESM::RefId(); }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }
        void setKey(const ESM::RefId& key);
        ESM::RefId getTrap() const
        {
            struct Visitor
            {
                ESM::RefId operator()(const ESM::CellRef& ref) { return ref.mTrap; }
                ESM::RefId operator()(const ESM4::Reference& /*ref*/) { return ESM::RefId(); }
                ESM::RefId operator()(const ESM4::ActorCharacter&) { return ESM::RefId(); }
            };
            return std::visit(Visitor(), mCellRef.mVariant);
        }
        void setTrap(const ESM::RefId& trap);

        int getCount(bool absolute = true) const
        {
            struct Visitor
            {
                int operator()(const ESM::CellRef& ref) { return ref.mCount; }
                int operator()(const ESM4::Reference& ref) { return ref.mCount; }
                int operator()(const ESM4::ActorCharacter& ref) { return ref.mCount; }
            };
            int count = std::visit(Visitor(), mCellRef.mVariant);
            if (absolute)
                return std::abs(count);
            return count;
        }

        unsigned getAbsCount() const
        {
            struct Visitor
            {
                int operator()(const ESM::CellRef& ref) { return ref.mCount; }
                int operator()(const ESM4::Reference& ref) { return ref.mCount; }
                int operator()(const ESM4::ActorCharacter& ref) { return ref.mCount; }
            };
            return static_cast<unsigned>(std::abs(std::visit(Visitor(), mCellRef.mVariant)));
        }

        void setCount(int value);

        // Write the content of this CellRef into the given ObjectState
        void writeState(ESM::ObjectState& state) const;

        // Has this CellRef changed since it was originally loaded?
        bool hasChanged() const { return mChanged; }

    private:
        // Prepared inventory publication may defer zero-count script removal
        // until the complete native release has committed.
        friend class InventoryStore;
        bool mChanged = false;
        std::uint8_t mNativePlacedSoulLevel = 0;
        ESM::ReferenceVariant mCellRef;
        // Runtime extras belong to this live REFR instance, never its winning
        // authored record. Native save capture/restore must carry them.
        std::optional<float> mNativePlacedItemCondition;
        float mNativePlacedEnchantmentCharge = -1.f;
        ESM4::DropRelations mNativeDropRelations;
        std::optional<ESM4::BoundItemSource> mNativeBoundSource;
        ESM::FormKey mNativeScriptOwner;
        ESM::FormKey mNativeWeaponPoison;
    };

}

#endif

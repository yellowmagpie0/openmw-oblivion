#pragma once

#include <apps/openmw/mwworld/player.hpp>
#include <games/oblivion/mechanics/grab.hpp>
#include <games/oblivion/rules/charactergenstate.hpp>
#include <games/oblivion/rules/appearance.hpp>

#include <cassert>
#include <optional>
#include <type_traits>
#include <vector>

namespace Oblivion
{
    class PlayerState final : public MWWorld::PlayerSession
    {
        bool mJumpRequested = false;
        bool mCastRequested = false;
        std::uint8_t mCharacterGenerationFlags = 0;
        std::optional<ESM4::CharacterGenerationState> mCharacterGeneration;
        std::optional<ESM4::PlayerAppearance> mAppearance;
        const ESM4::PlayerAppearance* mPreview = nullptr;
        bool mGrabRequested = false;
        std::optional<HeldObject> mHeldObject;
        std::vector<ESM::FormKey> mPendingPotions;

    public:
        void clear() noexcept override
        {
            discardRequests();
            mCharacterGenerationFlags = 0;
            mCharacterGeneration.reset();
            mAppearance.reset();
            mPendingPotions.clear();
        }

        // A visit can cross several paused pages. Only the persistent
        // effects belong in a save or count after the next gameplay tick.
        const auto& pendingPotions() const { return mPendingPotions; }
        void recordPotion(const ESM::FormKey& source) { mPendingPotions.push_back(source); }
        void resumePotions() { mPendingPotions.clear(); }

        // Bound only for the synchronous head preview rebuild. Gameplay
        // rendering and saves continue to read the accepted appearance.
        class Preview
        {
            PlayerState& mOwner;
            const ESM4::PlayerAppearance* mPrevious;

        public:
            Preview(PlayerState& owner, const ESM4::PlayerAppearance& appearance)
                : mOwner(owner)
                , mPrevious(owner.mPreview)
            {
                owner.mPreview = &appearance;
            }
            ~Preview() { mOwner.mPreview = mPrevious; }
            Preview(const Preview&) = delete;
            Preview& operator=(const Preview&) = delete;
        };

        const ESM4::PlayerAppearance* preview() const { return mPreview; }

        void discardRequests() noexcept override
        {
            mJumpRequested = false;
            mCastRequested = false;
            mGrabRequested = false;
            mHeldObject.reset();
        }

        void nameChanged() noexcept override { markCharacterGeneration(0x01); }
        void reviewCompleted() noexcept override { markCharacterGeneration(0x10); }

        const std::optional<ESM4::PlayerAppearance>& appearance() const { return mAppearance; }
        void swapAppearance(std::optional<ESM4::PlayerAppearance>& value) noexcept
        {
            static_assert(std::is_nothrow_swappable_v<std::optional<ESM4::PlayerAppearance>>);
            mAppearance.swap(value);
        }

        void markCharacterGeneration(std::uint8_t flag) { mCharacterGenerationFlags |= flag; }
        void setCharacterGenerationFlags(std::uint8_t flags) { mCharacterGenerationFlags = flags; }
        std::uint8_t getCharacterGenerationFlags() const { return mCharacterGenerationFlags; }

        const std::optional<ESM4::CharacterGenerationState>& getCharacterGenerationState() const
        { return mCharacterGeneration; }
        void setCharacterGenerationState(std::optional<ESM4::CharacterGenerationState> state)
        {
            if (state) state->validate();
            mCharacterGeneration.swap(state);
        }
        void swapCharacterGenerationState(std::optional<ESM4::CharacterGenerationState>& state) noexcept
        {
            static_assert(std::is_nothrow_swappable_v<std::optional<ESM4::CharacterGenerationState>>);
            mCharacterGeneration.swap(state);
        }

        void requestGrab() { mGrabRequested = true; }
        bool consumeGrabRequest()
        {
            const bool requested = mGrabRequested;
            mGrabRequested = false;
            return requested;
        }
        std::optional<HeldObject>& heldObject() { return mHeldObject; }

        void requestCast() { mCastRequested = true; }
        bool consumeCastRequest()
        {
            const bool requested = mCastRequested;
            mCastRequested = false;
            return requested;
        }

        void requestJump() { mJumpRequested = true; }
        bool consumeJumpRequest()
        {
            const bool requested = mJumpRequested;
            mJumpRequested = false;
            return requested;
        }
    };

    inline PlayerState& playerState(MWWorld::Player& player) noexcept
    {
        assert(dynamic_cast<PlayerState*>(player.session()));
        return *static_cast<PlayerState*>(player.session());
    }

    inline const PlayerState& playerState(const MWWorld::Player& player) noexcept
    {
        assert(dynamic_cast<const PlayerState*>(player.session()));
        return *static_cast<const PlayerState*>(player.session());
    }
}

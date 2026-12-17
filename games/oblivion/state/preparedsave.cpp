#include <games/oblivion/state/saveversion.hpp>
#include <games/oblivion/world/game.hpp>
#include "playermetadata.hpp"
#include <games/oblivion/world/runtimestorage.hpp>
#include "preparedworldservices.hpp"
#include <apps/openmw/mwworld/player.hpp>
#include <components/esm/formkey.hpp>
#include <components/esm3/loadbsgn.hpp>
#include <components/esm3/loadnpc.hpp>
#include <games/oblivion/state/runtimestate.hpp>

#include <limits>
#include <stdexcept>

namespace MWWorld
{
    World::Game::PreparedOblivionSaveState::PreparedOblivionSaveState(World& world, const ESM4::RuntimeState* sourceState,
        std::unique_ptr<ESMStore> definitions)
        : mWorld(&world)
        , mIdentity(world.mWorldLifetime)
        , mClearGeneration(world.mClearGeneration + 1)
        , mState(sourceState ? std::make_unique<ESM4::RuntimeState>(*sourceState) : nullptr)
        , mServices(new PreparedOblivionServices(), [](PreparedOblivionServices* services) { delete services; })
    {
        if (!definitions)
            definitions = std::make_unique<ESMStore>();
        if (mState)
        {
            MWWorld::Game::discardReplacedReferences(world, *mState);
            MWWorld::Game::normalizeEnableParents(world, *mState);
            discardDisabledNativeCombatTargets(*mState);
        }
        if (mState && mState->mVersion >= ESM4::SaveVersion::PlayerMetadata)
        {
            const auto& state = *mState;
            // Canonical metadata belongs to the detached incoming store.
            // Resolve dynamic classes through its Player facade, never
            // through an outgoing record that the next clear will remove.
            const ESM::FormKeyResolver resolver(world.mContentFiles);
            auto player = MWWorld::prepareRestoredPlayerMetadata(world.mStore,
                state, *definitions, world.mContentFiles);
            if (!state.mPlayer.mBirthSign.isNull())
            {
                const auto sign = resolver.toFormId(state.mPlayer.mBirthSign);
                if (!sign || !world.mStore.get<ESM::BirthSign>().searchStatic(ESM::RefId(*sign)))
                    throw std::runtime_error("TES4 runtime-state player birthsign cannot be resolved");
                mServices->mPlayerBirthSign = ESM::RefId(*sign);
            }
            definitions->getWritable<ESM::NPC>().insert(player);
            mServices->mPlayerMetadataPrepared = true;
        }
        mServices->mDefinitions.emplace(world.mStore.prepareDynamicRecords(std::move(definitions)));
        // Even a caller without shared records must not borrow outgoing overrides.
        const ESMStore emptyDefinitions;
        const auto& incoming = mServices->mDefinitions
            ? mServices->mDefinitions->definitions() : emptyDefinitions;
        if (mState)
            MWWorld::Game::validateSaveStateImpl(world, *mState, mServices.get(), &incoming);
    }

    World::Game::PreparedOblivionSaveState::~PreparedOblivionSaveState() = default;

    bool World::Game::PreparedOblivionSaveState::install() noexcept
    {
        if (!mServices || mIdentity.expired())
            return false;
        auto& world = *mWorld;
        if (world.mClearGeneration != mClearGeneration
            || world.runtimeStorage()->mSnapshots.mPending || world.runtimeStorage()->mSnapshots.mActive
            || world.mGameProfile != ESM::GameProfile::Oblivion)
            return false;
        if (mServices->mDefinitions)
        {
            const auto* player = mServices->mDefinitions->commit();
            if (!player)
                return false;
            if (world.mPlayer)
                world.mPlayer->set(player);
            world.mSharedDefinitionsPrepared = true;
            mServices->mDefinitions.reset();
        }
        if (mState)
        {
            world.runtimeStorage()->mSnapshots.mPending = std::move(mState);
            world.mRuntime->mStorage->mSnapshots.mPrepared = std::move(mServices);
        }
        else
            mServices.reset(); // Shared-only saves publish no native DTO/services.
        return true;
    }

    std::unique_ptr<World::Game::PreparedOblivionSaveState> World::Game::prepareSaveState(World& gameWorld,
        const ESM4::RuntimeState& state, std::unique_ptr<ESMStore> definitions)
    {
        if (gameWorld.mClearGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("TES4 restore clear generation exhausted");
        return std::make_unique<PreparedOblivionSaveState>(gameWorld, &state, std::move(definitions));
    }

    std::unique_ptr<World::Game::PreparedOblivionSaveState> World::Game::prepareSharedDefinitions(World& gameWorld,
        std::unique_ptr<ESMStore> definitions)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
            throw std::runtime_error("Shared definition staging requires the Oblivion profile");
        if (gameWorld.mClearGeneration == std::numeric_limits<std::uint64_t>::max())
            throw std::overflow_error("TES4 restore clear generation exhausted");
        return std::make_unique<PreparedOblivionSaveState>(gameWorld, nullptr, std::move(definitions));
    }

    void World::Game::validateSaveState(const World& gameWorld, const ESM4::RuntimeState& state)
    {
        auto candidate = state;
        MWWorld::Game::discardReplacedReferences(gameWorld, candidate);
        MWWorld::Game::validateSaveStateImpl(gameWorld, candidate, nullptr);
    }
}

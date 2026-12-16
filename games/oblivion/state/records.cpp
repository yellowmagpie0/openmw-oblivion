#include <games/oblivion/state/weatherrestore.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/runtimestorage.hpp>
#include "statemanager.hpp"

#include "preparedworldservices.hpp"
#include <apps/openmw/mwworld/projectilemanager.hpp>
#include <apps/openmw/mwworld/weather.hpp>
#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>
#include <components/esm3/projectilestate.hpp>
#include <games/oblivion/state/runtimestate.hpp>

namespace Oblivion
{
    void StateManager::writeExtraRecords(MWBase::World& world, ESM::ESMWriter& writer) const
    {
        const auto state = MWWorld::Game::captureRuntimeState(dynamic_cast<MWWorld::World&>(world));
        writer.startRecord(ESM4::RuntimeState::sRecordId);
        state.save(writer);
        writer.endRecord(ESM4::RuntimeState::sRecordId);
    }
}

namespace MWWorld
{
    void World::Game::readState(World& gameWorld, ESM::ESMReader& reader)
    {
        if (gameWorld.mGameProfile != ESM::GameProfile::Oblivion)
            throw std::runtime_error("TES4 runtime state encountered while the Morrowind profile is active");
        auto state = std::make_unique<ESM4::RuntimeState>();
        state->load(reader);
        // Shared records are still being restored here. Admission already
        // checked immutable bindings; direct readers retain schema/content validation.
        MWWorld::Game::validateSnapshotContent(*state, gameWorld.runtimeStorage()->mOblivionContentIdentities);
        MWWorld::Game::discardReplacedReferences(gameWorld, *state);
        gameWorld.mRuntime->mStorage->mSnapshots.mPrepared.reset();
        gameWorld.mSharedDefinitionsPrepared = false;
        gameWorld.runtimeStorage()->mSnapshots.mPending = std::move(state);
    }

    std::function<bool()> World::prepareProjectiles(const std::vector<ESM::ProjectileState>& projectiles,
        const std::vector<ESM::MagicBoltState>& bolts, const ESMStore& incoming)
    {
        if (projectiles.empty() && bolts.empty())
            return {};
        if (mGameProfile != ESM::GameProfile::Oblivion || !mProjectileManager)
            throw std::runtime_error("Native projectile preparation requires an initialized Oblivion World");
        return mProjectileManager->prepareRead(projectiles, bolts, mStore, incoming);
    }

    std::function<bool()> World::Game::prepareWeather(World& world, const ESM4::WeatherState& state)
    {
        if (world.mGameProfile != ESM::GameProfile::Oblivion || !world.mWeatherManager)
            throw std::runtime_error("Native weather preparation requires an initialized Oblivion World");
        return WeatherManager::Persistence::prepare(*world.mWeatherManager, state);
    }
}

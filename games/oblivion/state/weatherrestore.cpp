#include <components/esm4/randomdraw.hpp>
#include "weatherrestore.hpp"

#include <components/esm3/esmreader.hpp>
#include <components/esm3/esmwriter.hpp>

#include <algorithm>
#include <cmath>
#include <set>
#include <stdexcept>

namespace MWWorld
{
    namespace
    {
        constexpr int invalidWeatherID = -1;

        // Run only after catalog validation and remapping. Preserve even unreachable
        // weights for the next save, but never index them when choosing weather.
        RegionWeather restoreRegion(const ESM4::RegionWeatherState& saved)
        {
            if (saved.mSelectionOrder.empty() && saved.mFallbackWeather == 0)
            {
                RegionWeather region(saved.mChances);
                region.setWeather(saved.mWeather);
                return region;
            }

            auto table = std::make_shared<RegionWeather::RollTable>();
            table->mWeights = saved.mChances;
            table->mOrder = saved.mSelectionOrder;
            table->mFallback = saved.mFallbackWeather;
            table->mResults.fill(saved.mFallbackWeather);
            std::vector<uint8_t> projected;
            std::size_t offset = 0;
            for (std::size_t i = 0; i < table->mOrder.size(); ++i)
            {
                const int index = table->mOrder[i];
                if (index < 0)
                    continue;
                if (projected.size() <= static_cast<std::size_t>(index))
                    projected.resize(static_cast<std::size_t>(index) + 1);
                projected[index] = table->mWeights[i];
                const auto count = std::min<std::size_t>(table->mWeights[i], table->mResults.size() - offset);
                std::fill_n(table->mResults.begin() + offset, count, index);
                offset += count;
            }
            RegionWeather region(std::move(projected), std::move(table));
            region.setWeather(saved.mWeather);
            return region;
        }
    }

    void WeatherManager::Persistence::write(const WeatherManager& manager, ESM::ESMWriter& writer)
    {
        ESM4::WeatherState state;
        state.mCurrentRegion = manager.mCurrentRegion;
        state.mTimePassed = manager.mTimePassed;
        state.mFastForward = manager.mFastForward;
        state.mWeatherUpdateTime = manager.mWeatherUpdateTime;
        state.mTransitionFactor = manager.mTransitionFactor;
        state.mCurrentWeather = manager.mCurrentWeather;
        state.mNextWeather = manager.mNextWeather;
        state.mQueuedWeather = manager.mQueuedWeather;
        state.mWeatherOverride = manager.mWeatherOverride;
        state.mWeatherIdentities = manager.mWeatherIdentities;

        for (const auto& [id, region] : manager.mRegions)
        {
            auto& saved = state.mRegions[id];
            saved.mWeather = region.savedWeather();
            if (const auto* table = region.rollTable())
            {
                saved.mChances = table->mWeights;
                saved.mSelectionOrder = table->mOrder;
                saved.mFallbackWeather = table->mFallback;
            }
            else
            {
                const auto chances = region.getChances();
                saved.mChances.assign(chances.begin(), chances.end());
            }
        }
        writer.startRecord(ESM::REC_WTHR);
        state.save(writer);
        writer.endRecord(ESM::REC_WTHR);
    }

    void WeatherManager::Persistence::read(WeatherManager& manager, ESM::ESMReader& reader)
    {
        ESM4::WeatherState state{};
        state.load(reader);
        auto prepared = prepareWeatherRestore(
            state, manager.mWeatherSettings.size(), manager.makeRegions(), manager.mWeatherIdentities);
        apply(manager, prepared);
        manager.mRestoreGeneration += 2;
    }

    PreparedWeatherRestore prepareWeatherRestore(const ESM4::WeatherState& state,
        std::size_t weatherCount, std::map<ESM::RefId, RegionWeather> regions,
        std::span<const ESM::FormKey> identities)
    {
        const auto valid = [weatherCount](int id, bool optional) {
            if ((optional && id == invalidWeatherID) || (id >= 0 && std::size_t(id) < weatherCount))
                return;
            throw std::runtime_error("Saved game weather index is outside loaded weather settings");
        };
        if (!std::isfinite(state.mTimePassed) || !std::isfinite(state.mWeatherUpdateTime)
            || !std::isfinite(state.mTransitionFactor))
            throw std::runtime_error("Saved game weather contains a nonfinite timer or transition");
        ESM4::WeatherState prepared = state;
        std::map<ESM::FormKey, int32_t> indices;
        if (state.mWeatherIdentities)
        {
            ESM4::validateWeatherIdentityCatalog(*state.mWeatherIdentities);
            ESM4::validateWeatherIdentityCatalog(identities);
            if (identities.size() != weatherCount)
                throw std::runtime_error("Loaded weather identity catalog has an invalid size");
            for (std::size_t i = 0; i < identities.size(); ++i)
                indices.emplace(identities[i], static_cast<int32_t>(i));
            prepared.mWeatherIdentities = std::vector<ESM::FormKey>(identities.begin(), identities.end());
        }
        const auto remap = [&](int32_t index, bool optional) -> int32_t {
            if (!state.mWeatherIdentities)
            {
                valid(index, optional);
                return index;
            }
            if (optional && index == invalidWeatherID)
                return index;
            if (index < 0 || std::size_t(index) >= state.mWeatherIdentities->size())
                throw std::runtime_error("Saved game weather index is outside saved identity catalog");
            const auto found = indices.find((*state.mWeatherIdentities)[index]);
            if (found == indices.end())
                throw std::runtime_error("Saved game uses a weather identity missing from loaded content");
            return found->second;
        };
        prepared.mCurrentWeather = remap(state.mCurrentWeather, false);
        prepared.mNextWeather = remap(state.mNextWeather, true);
        prepared.mQueuedWeather = remap(state.mQueuedWeather, true);
        if (state.mWeatherIdentities)
            std::erase_if(prepared.mRegions, [&](const auto& entry) { return !regions.contains(entry.first); });
        for (auto& [id, saved] : prepared.mRegions)
        {
            auto found = regions.find(id);
            if (found == regions.end())
                continue; // Removed regions have always been skipped by the consumer.
            saved.mWeather = remap(saved.mWeather, true);
            if (!saved.mSelectionOrder.empty() && saved.mSelectionOrder.size() != saved.mChances.size())
                throw std::runtime_error("Saved weather selection order is incomplete");
            if (!state.mWeatherIdentities && (!saved.mSelectionOrder.empty() || saved.mFallbackWeather != 0))
                throw std::runtime_error("Saved weather selection identities require a catalog");
            if (state.mWeatherIdentities && (saved.mFallbackWeather < 0
                    || std::size_t(saved.mFallbackWeather) >= state.mWeatherIdentities->size()))
                throw std::runtime_error("Saved weather fallback is outside saved identity catalog");
            // Only a bucket reachable by the 1..100 roll can select an index.
            // Preserve zero tails and unreachable probabilities from older saves.
            unsigned int sum = 0;
            std::vector<int32_t> order;
            if (state.mWeatherIdentities)
                order.assign(saved.mChances.size(), invalidWeatherID);
            std::set<int64_t> selections;
            for (std::size_t i = 0; i < saved.mChances.size(); ++i)
            {
                if (!state.mWeatherIdentities && sum >= ESM4::FullPercent)
                    break;
                const bool reachable = saved.mChances[i] != 0 && sum < ESM4::FullPercent;
                if (state.mWeatherIdentities)
                {
                    const auto old = saved.mSelectionOrder.empty() ? static_cast<int64_t>(i) : saved.mSelectionOrder[i];
                    if (!saved.mSelectionOrder.empty()
                        && (old < -1 || (old >= 0 && std::size_t(old) >= state.mWeatherIdentities->size())))
                        throw std::runtime_error("Saved weather selection index is outside saved identity catalog");
                    if (!saved.mSelectionOrder.empty() && old >= 0 && !selections.insert(old).second)
                        throw std::runtime_error("Saved weather selection order contains duplicate identities");
                    if (reachable)
                    {
                        if (old < 0 || std::size_t(old) >= state.mWeatherIdentities->size())
                            throw std::runtime_error("Saved weather selection index is outside saved identity catalog");
                        order[i] = remap(static_cast<int32_t>(old), false);
                    }
                    else if (old >= 0 && std::size_t(old) < state.mWeatherIdentities->size())
                        if (auto entry = indices.find((*state.mWeatherIdentities)[old]); entry != indices.end())
                            order[i] = entry->second;
                }
                else if (reachable && i >= weatherCount)
                    throw std::runtime_error("Saved game regional weather can select an unavailable weather");
                if (sum < ESM4::FullPercent)
                    sum += saved.mChances[i];
            }
            if (state.mWeatherIdentities)
            {
                if (sum < ESM4::FullPercent)
                    saved.mFallbackWeather = remap(saved.mFallbackWeather, false);
                else
                    saved.mFallbackWeather = 0;
                saved.mSelectionOrder = std::move(order);
            }
            found->second = restoreRegion(saved);
        }
        return { std::move(prepared), std::move(regions) };
    }

    void WeatherManager::Persistence::apply(WeatherManager& manager, PreparedWeatherRestore& prepared)
    {
        auto& state = prepared.mState;
        std::swap(manager.mCurrentRegion, state.mCurrentRegion);
        manager.mTimePassed = state.mTimePassed;
        manager.mFastForward = state.mFastForward;
        manager.mWeatherUpdateTime = state.mWeatherUpdateTime;
        manager.mTransitionFactor = state.mTransitionFactor;
        manager.mCurrentWeather = state.mCurrentWeather;
        manager.mNextWeather = state.mNextWeather;
        manager.mQueuedWeather = state.mQueuedWeather;
        manager.mWeatherOverride = state.mWeatherOverride;
        manager.mRegions.swap(prepared.mRegions);
    }

    std::function<bool()> WeatherManager::Persistence::prepare(
        WeatherManager& manager, const ESM4::WeatherState& state)
    {
        auto prepared = std::make_shared<PreparedWeatherRestore>(
            prepareWeatherRestore(state, manager.mWeatherSettings.size(), manager.makeRegions(), manager.mWeatherIdentities));
        const std::weak_ptr<const char> identity = manager.mRestoreIdentity;
        const auto generation = manager.mRestoreGeneration + 1;
        return [&manager, identity, generation, prepared = std::move(prepared)]() mutable {
            if (!prepared || identity.expired() || manager.mRestoreGeneration != generation)
                return false;
            apply(manager, *prepared);
            // Consume this and competing plans without enabling a plan that was
            // prepared after the last clear and still awaits the next one.
            manager.mRestoreGeneration += 2;
            prepared.reset();
            return true;
        };
    }
}

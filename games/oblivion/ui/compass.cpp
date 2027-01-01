#include "compass.hpp"

#include <apps/openmw/mwbase/environment.hpp>
#include <apps/openmw/mwbase/statemanager.hpp>
#include <apps/openmw/mwgui/menuview.hpp>
#include <apps/openmw/mwgui/questbearing.hpp>
#include <apps/openmw/mwworld/cellmarkers.hpp>
#include <apps/openmw/mwworld/cellstore.hpp>
#include <apps/openmw/mwworld/esmstore.hpp>
#include <apps/openmw/mwworld/refdata.hpp>
#include <apps/openmw/mwworld/worldimp.hpp>
#include <components/esm4/loadgmst.hpp>
#include <components/esm4/loadrefr.hpp>
#include <games/oblivion/mechanics/oblivionai.hpp>
#include <games/oblivion/world/game.hpp>
#include <games/oblivion/world/oblivionmaptravel.hpp>
#include <games/oblivion/world/runtimestorage.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace Oblivion::Ui
{
    namespace
    {
        float distanceSetting(const MWWorld::ESMStore& store, std::string_view name, float fallback)
        {
            const auto key = store.findEsm4FormKey(name);
            if (const auto* setting = key ? store.search<ESM4::GameSetting>(*key) : nullptr)
                if (const auto* value = std::get_if<std::int32_t>(&setting->mData))
                    return static_cast<float>(*value);
            return fallback;
        }
    }

    void Compass::setQuestObjective(const MWWorld::QuestObjective* objective)
    {
        MWGui::collectQuestMarkers(mGoals, objective, MWGui::QuestMap::Local);
    }

    void Compass::update(MWGui::MenuView& view)
    {
        auto& env = MWBase::Environment::get();
        auto* world = dynamic_cast<MWWorld::World*>(env.getWorldOrNull());
        if (!world || env.getStateManager()->getState() != MWBase::StateManager::State_Running)
            return;
        const auto player = world->getPlayerPtr();
        if (player.isEmpty() || !player.isInCell())
            return;

        const auto pos = player.getRefData().getPosition().asVec3();
        const auto& space = player.getCell()->getCell()->getWorldSpace();
        const auto now = std::chrono::steady_clock::now();
        // Rebuild the candidate list after movement, a cell transition or a
        // reveal. Only the bearings and distance attenuation change each frame.
        if (now >= mRefresh || space != mSpace || (pos - mOrigin).length2() > 256 * 256)
        {
            mSpace = space;
            mNorth = osg::RadiansToDegrees(MWWorld::esm4NorthAngle(*player.getCell()));
            mOrigin = pos;
            mRefresh = now + std::chrono::milliseconds(350);
            mNearby.clear();
            const auto* ai = MWMechanics::packageService(*world);
            if (ai && player.getCell()->isExterior())
            {
                const auto& store = world->getStore();
                mReveal = std::max(0.f, distanceSetting(store, "iMapMarkerRevealDistance", 1000.f));
                const auto maximum = distanceSetting(store, "iMapMarkerVisibleDistance", 12000.f);
                mRange = std::max(1.f, maximum - mReveal);
                view.set("hudmain_compass_heading", "user2", mReveal);
                view.set("hudmain_compass_heading", "user3", mRange);
                const auto* references = world->runtimeStorage()->mSnapshots.referenceIndex();
                for (const auto& key : ai->nearbyMapMarkers(player, maximum))
                {
                    const auto* ref = store.search<ESM4::Reference>(key);
                    if (!ref || (ref->mFlags & ESM4::Rec_Deleted) || ref->mMapMarker == ESM4::Map_None
                        || ref->mMapMarker > ESM4::Map_Unknown
                        || !MWWorld::Game::getReferenceEnabled(*world, key, references).value_or(false))
                        continue;
                    auto flags = ref->mMapMarkerFlags;
                    if (const auto* saved = references ? references->find(key) : nullptr)
                        if (const auto reveal = saved->mCustomState.find(MWWorld::mapMarkerRevealKey);
                            reveal != saved->mCustomState.end())
                            flags |= static_cast<std::uint8_t>(std::get<std::int64_t>(reveal->second));
                    mNearby.push_back({ ref->mPos.asVec3(), ref->mMapMarker,
                        (flags & MWWorld::MapMarker::TravelEnabled) != 0 });
                }
                std::ranges::sort(mNearby, [&](const Pin& a, const Pin& b) {
                    return (a.mPosition - pos).length2() > (b.mPosition - pos).length2();
                });
            }
        }
        constexpr std::string_view heading = "hudmain_compass_heading";
        // Apply the same cell rotation to the compass strip and every
        // marker. Keep the raw HUD angles separate across redraws.
        const auto headingFromNorth = [this](float degrees) {
            return std::fmod(degrees - mNorth + 720.f, 360.f);
        };
        for (const auto tile : { "hudmain_compass_window", "player_marker" })
            view.set(tile, "user0", headingFromNorth(view.number(tile, "_bearing")));
        const auto bearing = [&](const osg::Vec3f& offset) {
            return headingFromNorth(osg::RadiansToDegrees(std::atan2(offset.x(), offset.y())));
        };
        while (mGoalTiles.size() < mGoals.size())
        {
            auto tile = std::format("quest_marker_{}", mGoalTiles.size());
            if (!view.instantiate("hudmain_compass_icon", heading, tile))
                break;
            view.set(tile, "user5", 99);
            view.set(tile, "user6", 1);
            view.set(tile, "user9", 1);
            view.set(tile, "user11", 2);
            mGoalTiles.push_back(std::move(tile));
        }
        for (std::size_t i = 0; i < mGoalTiles.size(); ++i)
        {
            const auto& tile = mGoalTiles[i];
            const bool show = i < mGoals.size() && mGoals[i].mSpace == space;
            view.set(tile, "visible", show ? 2 : 1);
            if (show)
            {
                view.set(tile, "user0", bearing(mGoals[i].mPosition - pos));
                view.set(tile, "user10", mGoals[i].mThroughDoor ? 2 : 1);
            }
        }
        while (mTiles.size() < mNearby.size())
        {
            auto tile = std::format("location_{}", mTiles.size());
            if (!view.instantiate("hudmain_compass_icon", heading, tile))
                break;
            mTiles.push_back(std::move(tile));
        }
        for (std::size_t i = 0; i < mTiles.size(); ++i)
        {
            const auto& tile = mTiles[i];
            view.set(tile, "visible", i < mNearby.size() ? 2 : 1);
            if (i >= mNearby.size())
                continue;
            const auto& pin = mNearby[i];
            const auto delta = pin.mPosition - pos;
            view.set(tile, "user0", bearing(delta));
            view.set(tile, "user1", std::max(mReveal, delta.length()));
            view.set(tile, "user5", pin.mType);
            view.set(tile, "user6", pin.mDiscovered ? 2 : 1);
            view.set(tile, "user9", 2);
            view.set(tile, "user11", 1);
        }
    }
}

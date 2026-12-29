#ifndef OPENMW_MWWORLD_OBLIVIONMAPTRAVEL_HPP
#define OPENMW_MWWORLD_OBLIVIONMAPTRAVEL_HPP

#include <components/esm/defs.hpp>
#include <components/esm/formkey.hpp>
#include <cstdint>
#include <map>
#include <string_view>

namespace ESM
{
    class RefId;
    struct Position;
}

namespace ESM4
{
    struct Reference;
}

namespace MWWorld
{
    class World;
    struct TravelRules;
    const TravelRules& partyTravelRules();
    namespace MapMarker
    {
        inline constexpr std::uint8_t Visible = 1;
        inline constexpr std::uint8_t TravelEnabled = 2;
        inline constexpr std::uint8_t Discovered = Visible | TravelEnabled;
    }

    constexpr char mapMarkerRevealKey[] = "native.map_marker.reveal";
    using MapMarkerReveals = std::map<ESM::FormKey, std::uint8_t>;
    std::uint8_t oblivionMapMarkerFlags(const ESM4::Reference& marker, const MapMarkerReveals& reveals);
    const ESM4::Reference* findOblivionHorseMarker(
        const World& world, const ESM4::Reference& marker, const ESM::RefId& province);
    void teleportOblivionParty(
        World& world, const ESM::RefId& cellId, const ESM::Position& position, ESM::FormId destinationDoor = {});
    // Returns a player-facing reason when travel is unavailable.
    std::string_view travelToOblivionMapMarker(World& world, const ESM4::Reference& marker);
}

#endif

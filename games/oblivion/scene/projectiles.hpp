#pragma once

#include <cstdint>
#include <map>

namespace MWWorld { class ProjectileManager; }
namespace ESM4 { struct MagicProjectileState; struct ArrowProjectileState; }

namespace Oblivion
{
    void syncMagic(MWWorld::ProjectileManager& manager, const std::map<std::uint64_t, ESM4::MagicProjectileState>& flights);
    void syncArrows(MWWorld::ProjectileManager& manager, const std::map<std::uint64_t, ESM4::ArrowProjectileState>& flights);
}

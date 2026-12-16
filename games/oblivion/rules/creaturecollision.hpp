#pragma once

namespace Nif { struct NiAVObject; }

namespace Oblivion
{
    // Only the root and up to three first children determine the model flag.
    bool creatureHasFatigueCollision(const Nif::NiAVObject* root);
}

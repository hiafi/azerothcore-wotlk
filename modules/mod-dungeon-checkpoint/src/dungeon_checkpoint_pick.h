#ifndef DUNGEON_CHECKPOINT_PICK_H
#define DUNGEON_CHECKPOINT_PICK_H

#include <cmath>
#include <cstddef>
#include <vector>

// The respawn pick of GetRespawnLocation, pure (no core types) so it can be checked on its own.
namespace DungeonCheckpointPick
{
    struct Spot
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
    };

    // The index of the candidate nearest (3D) to `death`; -1 with none. With `sameFloorYd` > 0 (the map is in
    // DungeonCheckpoint.SameFloorMaps), the candidates within that height of the death point win first and plain
    // nearest is the fallback when none is: a death never respawns on another floor or section while a reached spot
    // on its own floor exists (Sunken Temple R-1 FW Major 2: the ring at z -54 above the main level at -88 to -91).
    inline int Nearest(std::vector<Spot> const& candidates, Spot const& death, float sameFloorYd)
    {
        int best = -1;
        float bestDistSq = 0.f;
        bool bestOnFloor = false;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            Spot const& c = candidates[i];
            float const dx = c.x - death.x;
            float const dy = c.y - death.y;
            float const dz = c.z - death.z;
            float const distSq = dx * dx + dy * dy + dz * dz;
            bool const onFloor = sameFloorYd > 0.f && std::fabs(dz) <= sameFloorYd;
            if (best < 0 || (onFloor && !bestOnFloor) || (onFloor == bestOnFloor && distSq < bestDistSq))
            {
                best = int(i);
                bestDistSq = distSq;
                bestOnFloor = onFloor;
            }
        }
        return best;
    }
}

#endif

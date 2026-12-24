/*
 * mod-dungeon-bosses, Molten Core: what a spawned add of a boss (Garr's Firesworn, Gehennas's Flamewakers) needs to
 * stand again after a lost pull. No engine header: tests/mcore_garr_test.cpp includes it as it is. The engine half is
 * SpawnedAdds.h.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_SPAWNED_ADDS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_SPAWNED_ADDS_LOGIC_H

#include <cstdint>

namespace MoltenCoreRework
{
    enum class AddNeed : std::uint8_t
    {
        None,
        Raise,      // its corpse lies there
        Force       // the corpse is gone (5 minutes, sooner once looted, or a restart): only its respawn time is left
    };

    // `respawnAt`: the map's saved respawn time of the spawn, 0 for none. A spawn that is not there and has none never
    // died (its grid is not loaded yet). A forced one waits with a time that is past, up to 5 s until the map's next
    // look: it is not asked for again.
    constexpr AddNeed NeedOf(bool found, bool alive, std::int64_t respawnAt, std::int64_t now)
    {
        if (found)
            return alive ? AddNeed::None : AddNeed::Raise;
        return respawnAt > now ? AddNeed::Force : AddNeed::None;
    }
}

#endif

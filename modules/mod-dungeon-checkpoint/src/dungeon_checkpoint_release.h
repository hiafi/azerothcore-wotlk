#ifndef DUNGEON_CHECKPOINT_RELEASE_H
#define DUNGEON_CHECKPOINT_RELEASE_H

#include <charconv>
#include <cstdint>
#include <string_view>
#include <vector>

// What a release does and which boss a reached spot waits for, pure (no core types) so it can be checked on its own.
namespace DungeonCheckpointRelease
{
    // One map or instance as the rules below read it.
    struct Scene
    {
        bool listed = false;            // the map is in DungeonCheckpoint.GhostDuringFightMaps
        bool raid = false;
        bool fight = false;             // a boss encounter of the instance is in progress
    };

    // A release now leaves the player a ghost at the checkpoint. False everywhere but in a listed raid with a fight on:
    // every other map raises the player at the checkpoint at once.
    [[nodiscard]] constexpr bool HoldsGhost(Scene const& s) { return s.listed && s.raid && s.fight; }

    // The ghosts of this map are raised now: the fight they waited for is over, however it ended.
    [[nodiscard]] constexpr bool RaisesGhosts(Scene const& s) { return s.listed && s.raid && !s.fight; }

    // The reached spots of `order` on `mapId` count only once the instance's boss slot `bossSlot` is DONE.
    struct ReachGate
    {
        std::uint32_t mapId = 0;
        std::uint32_t order = 0;
        std::uint32_t bossSlot = 0;
    };

    // One "map:order:slot" token (blanks around it are fine); false when it is anything else.
    inline bool ParseGate(std::string_view token, ReachGate& gate)
    {
        while (!token.empty() && token.front() == ' ')
            token.remove_prefix(1);
        while (!token.empty() && token.back() == ' ')
            token.remove_suffix(1);

        std::uint32_t* const fields[] = { &gate.mapId, &gate.order, &gate.bossSlot };
        char const* at = token.data();
        char const* const end = at + token.size();
        for (int i = 0; i < 3; ++i)
        {
            if (i > 0 && (at == end || *at++ != ':'))
                return false;
            auto const [next, error] = std::from_chars(at, end, *fields[i]);
            if (error != std::errc())
                return false;
            at = next;
        }
        return at == end;
    }

    // The boss slot a reached spot waits for; -1 when it waits for none.
    [[nodiscard]] inline int GateSlot(std::vector<ReachGate> const& gates, std::uint32_t mapId, std::uint32_t order)
    {
        for (ReachGate const& gate : gates)
            if (gate.mapId == mapId && gate.order == order)
                return int(gate.bossSlot);
        return -1;
    }
}

#endif

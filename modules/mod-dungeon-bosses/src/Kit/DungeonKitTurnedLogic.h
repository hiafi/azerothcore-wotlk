/*
 * mod-dungeon-bosses, the shared dungeon kit (Dire Maul WP-KT-DM, handoff section 3.11, F36; section 3.5 rule 59):
 * pure rules of a "Turned" player, a mind control a boss holds until the group beats the player down to a health line.
 * No engine headers; host-tested by tests/dire_maul_kit_test.cpp. The engine half is DungeonKitTurned.h (TurnedSet).
 *
 * It generalizes this repository's two charms of players: Shadowfang Keep's Arugal (Turned 206069, AR6: held until the
 * fight's end; every living player turned = they die) and Zul'Gurub's Jin'do (Brain Wash, JD8: one caster holds many,
 * same end). What is new for Alzzin's Nightmare Grove (AZ14): a release at a health line, a top-up at the turn, and a
 * floor that keeps the last hit from going past the line (no overkill on a teammate).
 *
 *   ReleaseLine     the health a turned player is released at (a percent of max, at least 1; 0 pct: no line)
 *   FloorDamage     a hit on a turned player cut so the player stays at or above the line (the unit hook's rule)
 *   ShouldRelease   the health is at or below the line
 *   FillTarget      the health a player is raised to at the turn (never lowered)
 *   AllTurned       every living player of the fight is turned (the attempt's end)
 *   TurnResult, TurnedRelease and their log names
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TURNED_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TURNED_LOGIC_H

#include <array>
#include <cstdint>

namespace DungeonKit
{
    // What Turn did.
    enum class TurnResult : std::uint8_t
    {
        Turned,         // the charm aura is on the player now
        AlreadyTurned,  // the player had it already (nothing changed)
        NotAlive,       // dead, gone or a GM (nothing changed)
        NoSpell,        // the aura has no spell row (the data is not generated yet): logged, nothing changed
        Failed          // cast, but the aura did not land (an immunity, a refused charm): logged
    };
    inline std::array<char const*, 5> constexpr kTurnResultNames{ { "turned", "already-turned", "not-alive",
        "no-spell", "failed" } };

    inline char const* TurnResultName(TurnResult r)
    {
        return kTurnResultNames[static_cast<std::uint8_t>(r)];
    }

    // Why a turned player stopped being turned.
    enum class TurnedRelease : std::uint8_t
    {
        Health,         // beaten down to the release line (rule 59)
        FightEnd,       // the boss died, evaded or reset (ReleaseAll)
        AllTurned,      // every living player was turned: released to die (the attempt's end, KillTurned)
        Died,           // the player died while turned
        Left,           // the player left the map or is no longer found
        Lost,           // the aura went by other means (a GM, a script): the kit only noticed it
        Script          // the boss script released them (Release)
    };
    inline std::array<char const*, 7> constexpr kTurnedReleaseNames{ { "health", "fight-end", "all-turned", "died",
        "left", "lost", "script" } };

    inline char const* TurnedReleaseName(TurnedRelease r)
    {
        return kTurnedReleaseNames[static_cast<std::uint8_t>(r)];
    }

    // The health a turned player is released at: `pct` percent of `maxHealth`, rounded down, at least 1. 0 with
    // `pct` 0 (no release by health) or no max health.
    constexpr std::uint32_t ReleaseLine(std::uint32_t maxHealth, std::uint8_t pct)
    {
        if (!pct || !maxHealth)
            return 0;
        std::uint64_t const line = std::uint64_t(maxHealth) * std::uint64_t(pct > 100 ? 100 : pct) / 100u;
        return line ? std::uint32_t(line) : 1u;
    }

    // At or below the line (never with no line).
    constexpr bool ShouldRelease(std::uint32_t health, std::uint32_t maxHealth, std::uint8_t pct)
    {
        std::uint32_t const line = ReleaseLine(maxHealth, pct);
        return line && health <= line;
    }

    // A hit of `damage` on a turned player at `health`: cut so the player keeps at least the line (already at or
    // below it: 0). No line: the hit as it is.
    constexpr std::uint32_t FloorDamage(std::uint32_t health, std::uint32_t maxHealth, std::uint8_t pct,
        std::uint32_t damage)
    {
        std::uint32_t const line = ReleaseLine(maxHealth, pct);
        if (!line)
            return damage;
        if (health <= line)
            return 0;
        std::uint32_t const room = health - line;
        return damage < room ? damage : room;
    }

    // The health to set at the turn: raised to `fillPct` percent of max (rounded down, at least 1), never lowered.
    // `fillPct` 0: as it is.
    constexpr std::uint32_t FillTarget(std::uint32_t health, std::uint32_t maxHealth, std::uint8_t fillPct)
    {
        std::uint32_t const fill = ReleaseLine(maxHealth, fillPct);
        return fill > health ? fill : health;
    }

    // Every living player of the fight is turned (at least one living player).
    constexpr bool AllTurned(std::uint32_t livingPlayers, std::uint32_t turned)
    {
        return livingPlayers > 0 && turned >= livingPlayers;
    }
}

#endif

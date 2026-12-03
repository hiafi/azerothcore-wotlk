/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef MODULE_DPSSIM_SIMWORLDBOSS_H
#define MODULE_DPSSIM_SIMWORLDBOSS_H

#include "Define.h"
#include "Position.h"
#include <string>

// The sim's side of the mod-dungeon-bosses world boss seam (that module's WorldBosses/WorldBossKit.h, T1 world bosses
// WP-WS0 section 0): the mechanics sim's kill mode (SIM-K, HANDOFF section 3.12) summons the REAL boss entry with its
// rework AI and drives the fight through the kit's test API. The same optional-module rule as SimBossMechanics.h: only
// SimWorldBoss.cpp includes the module header, behind `__has_include("WorldBossKit.h")`, so mod-dpssim still builds
// without mod-dungeon-bosses; every call is then a no-op that returns false / nullptr / 0 and Available() tells the
// config to refuse a kill run.
#if defined(__has_include)
#if __has_include("WorldBossKit.h")
#define DPSSIM_WITH_WORLD_BOSSES 1
#endif
#endif
#ifndef DPSSIM_WITH_WORLD_BOSSES
#define DPSSIM_WITH_WORLD_BOSSES 0
#endif

class Creature;
class Map;
class Player;

namespace SimWorldBoss
{
    // True when the sim was built with the world boss kit
    [[nodiscard]] bool Available();

    // The world boss of `entry` (6109 Azuregos, 12397 Lord Kazzak): its map and log key ("azuregos" / "kazzak").
    // False for any other entry or without the kit.
    bool BossOf(uint32 entry, uint32& mapId, std::string& key);

    // A boss key or test spot name ("azuregos", "kazzak", "A2", "K2", case-insensitive): the boss entry, its map and
    // its open test spot (WorldBossKit::TestSpot; the floor z under it when `map` is that map, else the contract's
    // z). False for an unknown name or without the kit.
    bool SpotOf(std::string const& name, Map const* map, uint32& entry, uint32& mapId, Position& spot);

    // WorldBossKit::SummonBoss with the test knobs armed (health 1..100 %, count floor 0 = none): the real entry with
    // its rework AI, no summoner, a 600 s lootable corpse, no respawn row. nullptr with `error` when the entry is not a
    // world boss, `map` is not its map, or the summon / AI check failed. Summon with no player within the boss's
    // aggro range: the knobs are armed after Map::SummonCreature, so an instant aggro would pull at full health.
    Creature* Summon(Map* map, uint32 entry, Position const& at, uint32 healthPct, uint32 countFloor,
        std::string& error);

    // OpenWorldBossAI::PullNow(who): Azuregos turns hostile and attacks (the gossip path), Kazzak attacks. False when
    // `boss` has no world boss AI, or it is dead, evading or already fighting.
    bool Pull(Creature* boss, Player* who);

    // Re-arms the knobs for the next pull (they are cleared when the fight that used them ends: a wipe or a leash
    // evade). Health false for a value out of 1..100 or a creature without the world boss AI.
    bool ArmHealth(Creature* boss, uint32 pct);
    bool ArmCountFloor(Creature* boss, uint32 floor);

    // The frame's state for the sim's end detection and the report
    struct State
    {
        bool Valid = false;                 // `boss` has the world boss AI
        bool InFight = false;
        bool Evading = false;
        bool Alive = false;
        uint32 Pulls = 0;                   // fights started on this AI
        bool HasEnd = false;                // LastEnd() is set
        std::string LastEnd;                // "kill", "wipe", "leash", "other", "reset", "gm", "despawn"
        uint32 FightMs = 0;                 // ms since the pull (0 out of a fight)
        uint32 FightDeaths = 0;             // the frame's counted player deaths this fight
        uint32 HeldCount = 0;               // the raid count held this fight (unclamped)
        uint32 ClampedCount = 0;
        uint32 HealthPct = 100;             // the test health knob in force (or armed)
        uint32 CountFloor = 0;
    };
    bool ReadState(Creature const* boss, State& out);

    // Ends an open fight as a GM end (MarkGmEnd + EndFightNow: the frame strips its marks, markers and knobs) and
    // unsummons the creature, alive or dead. Safe on nullptr.
    void EndAndDespawn(Creature* boss);
}

#endif

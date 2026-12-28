/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef AZEROTHCORE_ENCHANT_STORMBORN_H
#define AZEROTHCORE_ENCHANT_STORMBORN_H

// Custom: classless enchants W6, Stormborn (epic) (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 5, Stormborn (epic), and decision 8 A: the Elemental Mastery parts key on Shamanistic Rage). The spells are
// apps/dbc-tools/source/world/mystic_enchants_stormborn.py, the scripts
// src/server/scripts/Custom/custom_enchant_stormborn.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantStormbornTest.cpp).
//
// Clause 1 (Stormstrike's cooldown 3 sec shorter) is data only: its clause aura 227491. The others are scripts.

#include "Define.h"

class Aura;
class Player;

namespace MysticEnchants::Stormstrike
{
    struct Landed;
}

namespace MysticEnchants::Stormborn
{
    // apps/dbc-tools/lib/mystic_enchants_w6/stormborn.py
    enum Spells : uint32
    {
        SPELL_STORMBORN_AURA        = 227490,
        SPELL_STORMBORN_COOLDOWN    = 227491,   // clause 1's aura: Stormstrike's cooldown -3 sec
        SPELL_STORMBORN_HASTE       = 227492,   // 15% melee haste while Shamanistic Rage lasts
        SPELL_RAGING_GALE           = 227493,   // the Nature cone
        SPELL_SHAMANISTIC_RAGE      = 30823,
        SPELL_MAELSTROM_WEAPON_BUFF = 53817,
    };

    // Clauses (1-based, the order of ENCHANTS in stormborn.py).
    constexpr uint8 CLAUSE_COOLDOWN = 1;            // data: the clause aura
    constexpr uint8 CLAUSE_HASTE = 2;               // Shamanistic Rage also gives 15% melee haste
    constexpr uint8 CLAUSE_CONE = 3;                // during it, Stormstrike sends the cone
    constexpr uint8 CLAUSE_SHIELD_CUT = 4;          // Lightning Shield damage: Shamanistic Rage -5 sec
    constexpr uint8 CLAUSE_MAELSTROM_CUT = 5;       // Lightning Bolt / Chain Lightning at 3+ Maelstrom: -3 sec
    constexpr uint8 CLAUSE_MAELSTROM_DAMAGE = 6;    // 10% more per Maelstrom stack spent

    constexpr uint32 CONE_FULL_TARGETS = 5;
    constexpr int32 SHIELD_CUT_MS = 5000;
    constexpr uint32 SHIELD_CUT_LIMIT_MS = 5000;    // default: at most one Lightning Shield cut every 5 sec
    constexpr int32 MAELSTROM_CUT_MS = 3000;        // [start]
    constexpr uint8 MAELSTROM_CUT_STACKS = 3;
    constexpr int32 MAELSTROM_PCT_PER_STACK = 10;

    // The percent of its hit each cone target takes: all of it up to 5 targets, 5/N of it past that (rounded down), so
    // the cone's total stays at five targets' worth.
    constexpr int32 ConeTargetPct(uint32 targets)
    {
        return targets <= CONE_FULL_TARGETS ? 100 : int32(100u * CONE_FULL_TARGETS / targets);
    }

    // A hit times a percent (0 or less: nothing).
    constexpr int32 ScalePct(int32 hit, int32 pct)
    {
        return hit <= 0 || pct <= 0 ? 0 : int32(int64(hit) * pct / 100);
    }

    // Lightning Bolt / Chain Lightning: 10% more per Maelstrom Weapon stack the cast spent.
    constexpr int32 MaelstromBonusPct(uint8 stacks)
    {
        return MAELSTROM_PCT_PER_STACK * int32(stacks);
    }

    constexpr int32 MaelstromBoosted(int32 hit, uint8 stacks)
    {
        return ScalePct(hit, 100 + MaelstromBonusPct(stacks));
    }

    // Whether a Lightning Bolt / Chain Lightning cast with `stacks` Maelstrom Weapon cuts Shamanistic Rage.
    constexpr bool MaelstromCastCuts(uint8 stacks)
    {
        return stacks >= MAELSTROM_CUT_STACKS;
    }

    // Whether a Lightning Shield hit may cut Shamanistic Rage now: the first one, or 5 sec after the last cut.
    constexpr bool ShieldCutReady(bool cutBefore, uint32 lastCutMs, uint32 nowMs)
    {
        return !cutBefore || nowMs - lastCutMs >= SHIELD_CUT_LIMIT_MS;
    }

    // The world side (EnchantStormborn.cpp). Each checks its own clause.

    // The shared Stormstrike hook's listener (registered by AddSC_custom_enchant_stormborn). Clause 3: with
    // Shamanistic Rage up, the cone 227493 from the shaman.
    void OnStormstrikeLanded(Stormstrike::Landed const& landed);

    // Shamanistic Rage applied / removed (spell_custom_stormborn_rage). Clause 2: the haste buff for the rage's time
    // left; it goes with the rage.
    void OnRageApplied(Player* player, Aura const* rage);
    void OnRageRemoved(Player* player);

    // A Lightning Shield orb 26364 hit by the player (spell_custom_stormborn_orb). Clause 4: Shamanistic Rage's
    // cooldown -5 sec, at most once every 5 sec.
    void OnLightningShieldHit(Player* player);

    // A Lightning Bolt / Chain Lightning / Energy Bolt cast that started with `stacks` Maelstrom Weapon
    // (spell_custom_stormborn_bolt, after the cast). Clause 5: Shamanistic Rage's cooldown -3 sec at 3 or more.
    void OnMaelstromCast(Player* player, uint8 stacks);

    // The Maelstrom Weapon stacks a non-triggered cast spends, read in BeforeCast; 0 when clause 6 is not active.
    uint8 MaelstromStacksForDamage(Player const* player);

    // The player's own Maelstrom Weapon stacks now.
    uint8 MaelstromStacks(Player const* player);
}

#endif

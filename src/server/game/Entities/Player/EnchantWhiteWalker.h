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

#ifndef AZEROTHCORE_ENCHANT_WHITE_WALKER_H
#define AZEROTHCORE_ENCHANT_WHITE_WALKER_H

// Custom: classless enchants W6, White Walker (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 6, White Walker). The spells are apps/dbc-tools/source/world/mystic_enchants_white_walker.py, the
// scripts src/server/scripts/Custom/custom_enchant_white_walker.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantWhiteWalkerTest.cpp).
//
// Slice and Ice (counts as Slice and Dice, shares its place through spell_group 1322) is the buff the other two clauses
// need. While it is on the player, landed Sinister Strike and Eviscerate crits (or a twin's: Eclipse Strike) launch the
// real Ice Lance at the target inside a "launched" scope: Fingers of Frost's second check script refuses to spend a
// charge in it, and Mage::IsFrozenTarget does not count a Fingers of Frost charge in it (orchestrator default 9: a
// copied hit reads no charged modifier it does not spend), at the launch and at the delayed hit. Eviscerate rolls 20% per combo point for Fingers of Frost.
// Envenom refreshes Slice and Ice instead of adding Slice and Dice (spell_rogue_assassination.cpp, SliceAndDiceIdFor).

#include "Define.h"

class Player;
class Unit;
enum SpellCastResult : uint8;

namespace MysticEnchants::WhiteWalker
{
    // apps/dbc-tools/lib/mystic_enchants_w6/white_walker.py
    enum Spells : uint32
    {
        SPELL_WHITE_WALKER_AURA = 227410,
        SPELL_SLICE_AND_ICE     = 227411,   // taught: counts as Slice and Dice
        SPELL_SLICE_AND_DICE    = 5171,
        SPELL_ICE_LANCE         = 30455,
        SPELL_SINISTER_STRIKE   = 1752,
        SPELL_EVISCERATE        = 2098,
        SPELL_FINGERS_OF_FROST  = 74396,    // the charges (2, 15 s), as Ice Lash and Glacial Fury grant them
    };

    // Clauses (1-based, the order of ENCHANTS in white_walker.py).
    constexpr uint8 CLAUSE_SLICE = 1;       // Slice and Ice (needs Slice and Dice)
    constexpr uint8 CLAUSE_LANCE = 2;       // crits launch an Ice Lance (needs Ice Lance)
    constexpr uint8 CLAUSE_FINGERS = 3;     // Eviscerate gives Fingers of Frost (needs Eviscerate)

    constexpr float FINGERS_PCT_PER_POINT = 20.0f;
    // Slice and Ice: the percent of Intellect given as melee crit rating. Its aura script sets EFFECT_1 to it, so no
    // Slice and Dice haste mod raises it.
    constexpr int32 INTELLECT_TO_CRIT_PCT = 20;

    // ---- pure rules ----

    // What a landed hit of a cast whose original is `originalId` does, by its crit and points.
    struct StrikeResult
    {
        bool launchesLance = false;
        float fingersChancePct = 0.0f;
    };

    // `sliceUp`: Slice and Ice on the player. `lanceClause` / `fingersClause`: clauses 2 and 3 active. A triggered cast
    // does nothing. Sinister Strike or Eviscerate crits launch a lance; Eviscerate rolls 20% per point spent.
    constexpr StrikeResult OnStrike(uint32 originalId, bool crit, bool triggered, uint8 points, bool sliceUp,
                                    bool lanceClause, bool fingersClause)
    {
        StrikeResult result;
        if (triggered || !sliceUp)
            return result;

        bool const strike = originalId == SPELL_SINISTER_STRIKE || originalId == SPELL_EVISCERATE;
        result.launchesLance = strike && crit && lanceClause;
        if (originalId == SPELL_EVISCERATE && fingersClause)
            result.fingersChancePct = FINGERS_PCT_PER_POINT * float(points);
        return result;
    }

    // Slice and Ice wants exactly one two-handed weapon: one in the main hand and nothing in the off hand (a Titan's
    // Grip Hero with two two-handers is refused).
    constexpr bool HoldsOneTwoHander(bool mainHandIsTwoHanded, bool offHandHoldsAnything)
    {
        return mainHandIsTwoHanded && !offHandHoldsAnything;
    }

    // The aura Envenom adds or refreshes: Slice and Ice when the rogue has its own Slice and Ice up, else Slice and
    // Dice (the stock line). They share one place, so adding Slice and Dice would replace Slice and Ice.
    constexpr uint32 SliceAndDiceIdFor(bool sliceAndIceUp)
    {
        return sliceAndIceUp ? uint32(SPELL_SLICE_AND_ICE) : uint32(SPELL_SLICE_AND_DICE);
    }

    // ---- the world side (EnchantWhiteWalker.cpp) ----

    // Slice and Ice's cast check: clause 1 and one two-handed weapon.
    SpellCastResult CheckSliceAndIce(Unit const* caster);

    // A landed hit of Sinister Strike, Eviscerate or a twin on `target`: the lance and the Fingers of Frost roll.
    // `points`: the combo points the cast spent (read before its hit).
    void OnStrikeHit(Player* player, Unit* target, uint32 spellId, bool crit, bool triggered, uint8 points);

    // True while `unit` is launching White Walker's Ice Lance (the cast is synchronous: its CAST-phase procs and its
    // launch-time damage run inside it). Fingers of Frost's check script and Mage::IsFrozenTarget read it.
    bool IsLaunchingIceLance(Unit const* unit);

    // The launched lance's delayed hit (spell_custom_white_walker_ice_lance): Ice Lance travels, so its hit runs after
    // the launch scope ended. BeforeHit enters the scope again for that cast and AfterHit leaves it (Spell::
    // DoAllEffectOnTarget has no return between them), so a hit-time reader (Frozen Core's capstone, a Fingers of
    // Frost consume) sees no charge either. EnterLaunchedHit returns the previous scope for LeaveLaunchedHit.
    Unit const* EnterLaunchedHit(Unit const* unit);
    void LeaveLaunchedHit(Unit const* previous);

    // spell_rogue_assassination.cpp, Envenom: SliceAndDiceIdFor with the rogue's own Slice and Ice.
    uint32 SliceAndDiceIdFor(Unit const* rogue);

    // The enchant aura's removal: the player's Slice and Ice goes.
    void Clear(Unit* unit);
}

#endif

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

#ifndef AZEROTHCORE_ENCHANT_MASTER_OF_SHADOWS_H
#define AZEROTHCORE_ENCHANT_MASTER_OF_SHADOWS_H

// Custom: classless enchants W4, Master of Shadows (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 4, Master of Shadows). The spells are
// apps/dbc-tools/source/world/mystic_enchants_master_of_shadows.py, the scripts
// src/server/scripts/Custom/custom_enchant_master_of_shadows.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantMasterOfShadowsTest.cpp).

#include "Define.h"
#include <cmath>

class Player;
class Unit;

namespace MysticEnchants::MasterOfShadows
{
    // apps/dbc-tools/lib/mystic_enchants_w4/master_of_shadows.py
    enum Spells : uint32
    {
        SPELL_MASTER_OF_SHADOWS_AURA = 227030,  // the slotted enchant
        SPELL_SHADOW_STRIKE          = 227031,  // EFFECT_1's value = the Sinister Strike modifier percent,
                                                // EFFECT_2's = 1 when the trigger crit
        SPELL_APPRENTICE_OF_SHADOWS  = 227032,  // the stacks, one per Sinister Strike crit
        SPELL_MASTER_OF_SHADOWS_BUFF = 227033,  // +10% Shadow damage, +5% Shadow spell crit
        SPELL_SINISTER_STRIKE        = 1752,
        SPELL_EVISCERATE             = 2098,
        SPELL_GARROTE                = 703,
        SPELL_RUPTURE                = 1943,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_SHADOW_STRIKE = 1,   // Sinister Strike and Eviscerate hits, new Garrotes and Ruptures add Shadow Strike
        CLAUSE_MASTER        = 2,   // Sinister Strike crits build Apprentice; Eviscerate or Rupture at 5 spends them
    };

    // What a hit of a spell does for the enchant, by OriginalOf of its id (twins count as their original).
    enum class Role : uint8
    {
        NONE,
        SINISTER_STRIKE,    // Shadow Strike; a crit adds an Apprentice stack
        EVISCERATE,         // Shadow Strike; at 5 stacks spends them
    };

    constexpr uint8 APPRENTICE_MAX_STACKS = 5;  // in the data too: 227032 CumulativeAura
    constexpr int32 NO_MODIFIER_PCT = 100;

    // ---- pure rules ----

    constexpr Role RoleOf(uint32 original)
    {
        switch (original)
        {
            case SPELL_SINISTER_STRIKE:
                return Role::SINISTER_STRIKE;
            case SPELL_EVISCERATE:
                return Role::EVISCERATE;
            default:
                return Role::NONE;
        }
    }

    // Whether a new aura of `original` (OriginalOf of its id) adds a Shadow Strike: Garrote and Rupture.
    constexpr bool IsStrikingBleed(uint32 original)
    {
        return original == SPELL_GARROTE || original == SPELL_RUPTURE;
    }

    // Whether a landed hit adds an Apprentice of Shadows stack: a Sinister Strike crit.
    constexpr bool GainsApprentice(Role role, bool crit)
    {
        return role == Role::SINISTER_STRIKE && crit;
    }

    // Whether a finisher at `stacks` Apprentice stacks spends them for Master of Shadows: a non-triggered cast at the
    // full 5.
    constexpr bool Spends(uint8 stacks, bool triggered)
    {
        return !triggered && stacks >= APPRENTICE_MAX_STACKS;
    }

    // The Sinister Strike damage modifiers (Player::ApplySpellMod's result on 100) as a whole percent; a result of 0
    // or less counts as no modifier, so the strike is never negative.
    inline int32 ModifierPct(float modified)
    {
        return modified > 0.0f ? int32(std::lround(modified)) : NO_MODIFIER_PCT;
    }

    // Shadow Strike's hit times the passed percent. 0 or less (not passed) counts as 100.
    constexpr int32 StrikeDamage(int32 hit, int32 pct)
    {
        int32 const factor = pct > 0 ? pct : NO_MODIFIER_PCT;
        return hit <= 0 ? 0 : int32(int64(hit) * factor / 100);
    }

    // ---- the world side (EnchantMasterOfShadows.cpp) ----

    // The player's permanent Sinister Strike damage modifiers as a percent (100: none): Player::ApplySpellMod(1752,
    // SPELLMOD_DAMAGE) without the charged ones (Cold Blood), never Sinister Strike's class bit on Shadow Strike. The
    // same for every trigger (Sinister Strike, Eviscerate, Garrote, Rupture); a charge is never read or spent.
    int32 SinisterStrikePct(Player* player);

    // Casts Shadow Strike from `player` at `target` (alive, not the player), a crit when `crit`, scaled by `pct`.
    void CastShadowStrike(Player* player, Unit* target, bool crit, int32 pct);

    // A landed hit of a Sinister Strike or an Eviscerate (`role`) on an enemy: Shadow Strike (clause 1), an Apprentice
    // stack on a Sinister Strike crit or the spend on an Eviscerate (clause 2).
    void OnStrikeHit(Player* player, Unit* target, Role role, bool crit, bool triggered);

    // A landed Rupture on an enemy: the spend (clause 2).
    void OnRuptureHit(Player* player, bool triggered);

    // A new Garrote or Rupture of `player` on `target`: Shadow Strike (clause 1), cast at the player's next update (the
    // aura is still being applied).
    void OnBleedApplied(Player* player, Unit* target);

    // The enchant came off: the stacks and the buff go.
    void Clear(Unit* unit);
}

#endif

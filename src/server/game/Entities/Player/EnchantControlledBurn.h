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

#ifndef AZEROTHCORE_ENCHANT_CONTROLLED_BURN_H
#define AZEROTHCORE_ENCHANT_CONTROLLED_BURN_H

// Custom: classless enchants W1, Controlled Burn (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md
// section 5). The spells are apps/dbc-tools/source/world/mystic_enchants_controlled_burn.py, the scripts
// src/server/scripts/Custom/custom_enchant_controlled_burn.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantControlledBurnTest.cpp).

#include "Define.h"
#include <algorithm>

class SpellInfo;
class Unit;

namespace MysticEnchants::ControlledBurn
{
    // apps/dbc-tools/lib/mystic_enchants_w1/controlled_burn.py
    enum Spells : uint32
    {
        SPELL_CONTROLLED_BURN_AURA              = 226520,   // the slotted enchant
        SPELL_CONTROLLED_BURN_DURATION_AURA     = 226521,   // clause 1: +3 s on Immolate (a spell modifier, data)
        SPELL_CONTROLLED_BURN_STACK_AURA        = 226522,   // clause 2: the builders' proc
        SPELL_CONTROLLED_BURN_STACK             = 226523,   // clause 2: the stacks on the target, per caster
        SPELL_CONTROLLED_BURN_SAVE              = 226524,   // clause 3: a saved Immolate's marker, per caster
        SPELL_CONTROLLED_BURN_HOT_STREAK_AURA   = 226525,   // clause 4: Conflagrate's hits toward Hot Streak
        SPELL_IMMOLATE                          = 348,
        SPELL_CHAOS_BOLT                        = 50796,
        SPELL_INCINERATE                        = 29722,
        SPELL_SEARING_PAIN                      = 5676,
        SPELL_SCORCH                            = 2948,
        SPELL_CONFLAGRATE                       = 17962,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_IMMOLATE_DURATION    = 1,    // Immolate lasts 3 s longer (data only)
        CLAUSE_FIRE_TAKEN           = 2,    // the builders stack Fire damage taken from you
        CLAUSE_SAVE                 = 3,    // Chaos Bolt refreshes Immolate and saves it from the next Conflagrate
        CLAUSE_HOT_STREAK           = 4,    // Conflagrate hits count toward Hot Streak
    };

    constexpr uint8 MAX_STACKS = 5;
    constexpr uint32 FIRE_TAKEN_PCT_PER_STACK = 2;
    constexpr uint32 SCHOOL_MASK_FIRE = 0x4;    // SPELL_SCHOOL_MASK_FIRE

    // ---- pure rules ----

    // Whether a hit of `spellId` (already mapped through OriginalOf) adds a stack.
    constexpr bool BuildsStack(uint32 spellId)
    {
        return spellId == SPELL_CHAOS_BOLT || spellId == SPELL_INCINERATE || spellId == SPELL_SEARING_PAIN ||
               spellId == SPELL_SCORCH;
    }

    // Whether damage of `schoolMask` is Fire damage (a two-school spell with Fire counts, as Chaos Bolt).
    constexpr bool IsFire(uint32 schoolMask)
    {
        return (schoolMask & SCHOOL_MASK_FIRE) != 0;
    }

    // The percent more Fire damage taken from the caster at `stacks` (capped at MAX_STACKS).
    constexpr uint32 FireTakenPct(uint8 stacks)
    {
        return FIRE_TAKEN_PCT_PER_STACK * std::min<uint32>(stacks, MAX_STACKS);
    }

    // Whether a save marker placed at `saveApplied` still covers the Immolate first applied at `immolateApplied`
    // (Aura::GetApplyTime, which a refresh keeps). An Immolate applied after the marker (the saved one was dispelled
    // or ran out, then a new one went up) was not saved. Seconds resolution: a new Immolate in the very second of the
    // save still counts as saved.
    constexpr bool SaveCovers(int64 immolateApplied, int64 saveApplied)
    {
        return immolateApplied <= saveApplied;
    }

    // ---- the world side (EnchantControlledBurn.cpp) ----

    // A Chaos Bolt, Incinerate, Searing Pain or Scorch hit of `caster` landed on `target`: one more stack.
    void AddStack(Unit* caster, Unit* target);

    // Unit::SpellDamageBonusTaken: `victim` takes damage of `spellInfo` from `caster`. Raises `takenMod` by the
    // caster's stacks when the damage is Fire and the clause is active.
    void ApplyFireTaken(Unit const* victim, Unit const* caster, SpellInfo const* spellInfo, float& takenMod);

    // `caster`'s own Chaos Bolt hit `target`: refreshes the caster's Immolate there and saves it.
    void OnChaosBoltHit(Unit* caster, Unit* target);

    // spell_warl_conflagrate: `caster`'s Conflagrate is about to consume its Immolate on `target` (Glyph of
    // Conflagrate, which keeps every DoT, is checked before). True when a save keeps it; the save is then used up.
    bool UseSave(Unit* caster, Unit* target);
}

#endif

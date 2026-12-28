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

#ifndef AZEROTHCORE_ENCHANT_MOLTEN_EARTH_H
#define AZEROTHCORE_ENCHANT_MOLTEN_EARTH_H

// Custom: classless enchants W6, Molten Earth (epic)
// (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section 5, Molten Earth (epic)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_molten_earth.py, the scripts
// src/server/scripts/Custom/custom_enchant_molten_earth.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantMoltenEarthTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class Unit;

namespace MysticEnchants::MoltenEarth
{
    // apps/dbc-tools/lib/mystic_enchants_w6/molten_earth.py
    enum Spells : uint32
    {
        SPELL_MOLTEN_EARTH_AURA     = 227510,   // spell_proc: Fire spell crits (Super Hot)
        SPELL_MOLTEN_EARTH_PATCH    = 227511,   // the burning patch a Lava Lash leaves
        SPELL_SUPER_HOT             = 227512,   // EFFECT_0: the percent the next Lava Lash gains
        SPELL_SUPER_HEATED          = 227513,   // visible: the mage Fire spells, one charge
        SPELL_SUPER_HEATED_SHAMAN   = 227514,   // hidden companion: the shaman Fire spells, one charge
        SPELL_LAVA_LASH             = 60103,    // Ice Lash 226361 and Lava Sweep 227471 count as it (OriginalOf)
        SPELL_FLAMETONGUE_ATTACK    = 202202,   // the imbue's hit: never grants Super Hot
        SPELL_FLAMETONGUE_ATTACK_STOCK = 10444, // the stock row of the same hit
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_PATCH        = 1,    // Lava Lash leaves the burning patch
        CLAUSE_SUPER_HOT    = 2,    // Fire spell crits: Super Hot, spent into Super Heated
    };

    constexpr uint32 SPELL_SCHOOL_MASK_FIRE_BIT = 0x4;

    // ---- pure rules ----

    // A Fire hit that crit grants Super Hot, unless it is Flametongue Attack, Lava Lash or a spell that counts as it
    // (`original` is OriginalOf of `spellId`), or the patch itself.
    constexpr bool GrantsSuperHot(uint32 spellId, uint32 original, uint32 schoolMask, bool crit)
    {
        return crit && (schoolMask & SPELL_SCHOOL_MASK_FIRE_BIT) && original != SPELL_LAVA_LASH &&
            spellId != SPELL_FLAMETONGUE_ATTACK && spellId != SPELL_FLAMETONGUE_ATTACK_STOCK &&
            spellId != SPELL_MOLTEN_EARTH_PATCH;
    }

    // A lash's hit under Super Hot: `pct` percent more (a negative percent counts as 0).
    constexpr int32 SuperHotDamage(int32 damage, int32 pct)
    {
        return damage <= 0 ? damage : int32(int64(damage) * (100 + std::max(pct, 0)) / 100);
    }

    // The other half of Super Heated (one aura cannot name two families): each is the other's partner.
    constexpr uint32 SuperHeatedPartner(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_SUPER_HEATED:
                return SPELL_SUPER_HEATED_SHAMAN;
            case SPELL_SUPER_HEATED_SHAMAN:
                return SPELL_SUPER_HEATED;
            default:
                return 0;
        }
    }

    // A lash leaves the patch on its main target, once per cast, only where it landed (Lava Sweep's cone: the main
    // target only, as Fire Watch's charge).
    constexpr bool LeavesPatch(bool landed, bool mainTarget, bool alreadyLeft)
    {
        return landed && mainTarget && !alreadyLeft;
    }

    // ---- the player side (EnchantMoltenEarth.cpp) ----

    // The percent Super Hot gives `caster`'s next lash now: clause 2 is active and Super Hot is up; 0 otherwise.
    int32 SuperHotPct(Unit const* caster);

    // A lash spends Super Hot at its cast (OnCast, before its hits): the Super Hot it read goes, so one a Fire crit
    // grants during the lash's hits stays (W6 review finding 4).
    void SpendSuperHot(Player* player);

    // After the lash (AfterCast): Super Heated (both halves) is granted fresh, after the lash's own hits so they never
    // take its charge. The old Super Heated is removed first, so the new one is never taken by its own recast.
    void GrantSuperHeated(Player* player);

    // Clause 1: the patch under `target` (triggered).
    void LeavePatch(Player* player, Unit* target);

    // The enchant came off: no Super Hot or Super Heated outlives it.
    void OnEnchantRemoved(Unit* unit);

    // One half of Super Heated went (spent, expired, removed): the other goes with it.
    void OnSuperHeatedRemoved(Unit* unit, uint32 removedSpellId);
}

#endif

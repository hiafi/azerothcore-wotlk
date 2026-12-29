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

#ifndef AZEROTHCORE_ENCHANT_LAVA_SWEEP_H
#define AZEROTHCORE_ENCHANT_LAVA_SWEEP_H

// Custom: classless enchants W6, Lava Sweep (epic) (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 5, Lava Sweep (epic)). The spells are apps/dbc-tools/source/world/mystic_enchants_lava_sweep.py, the scripts
// src/server/scripts/Custom/custom_enchant_lava_sweep.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantLavaSweepTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::LavaSweep
{
    // apps/dbc-tools/lib/mystic_enchants_w6/lava_sweep.py
    enum Spells : uint32
    {
        SPELL_LAVA_SWEEP_AURA   = 227470,   // EFFECT_0 the others' percent, EFFECT_1 Flametongue, EFFECT_2 one-hander
        SPELL_LAVA_SWEEP        = 227471,   // taught: counts as Lava Lash, shares its cooldown
        SPELL_LAVA_LASH         = 60103,    // Ice Lash 226361 counts as it too, but keeps its own cooldown
    };

    // 1-based, the order of the definitions.
    constexpr uint8 CLAUSE = 1;

    // ---- pure rules ----

    // `damage` raised by `pct` percent; a negative percent counts as 0.
    constexpr int32 Raise(int32 damage, int32 pct)
    {
        return int32(int64(damage) * (100 + std::max(pct, 0)) / 100);
    }

    // One cone target's hit. The spell's weapon effect is the target's `weaponPct`; any other enemy takes `othersPct`
    // of weapon damage instead, so its hit is scaled by othersPct / weaponPct. Then `flametonguePct` more while
    // Flametongue is active and `oneHanderPct` more with a one-handed main hand (each its own multiplier).
    constexpr int32 HitDamage(int32 damage, bool mainTarget, int32 weaponPct, int32 othersPct, bool flametongue,
        int32 flametonguePct, bool oneHander, int32 oneHanderPct)
    {
        if (damage <= 0)
            return damage;

        if (!mainTarget)
            damage = weaponPct > 0 ? int32(int64(damage) * std::max(othersPct, 0) / weaponPct) : 0;

        if (flametongue)
            damage = Raise(damage, flametonguePct);

        if (oneHander)
            damage = Raise(damage, oneHanderPct);

        return damage;
    }

    // The lash that shares `spellId`'s cooldown: Lava Lash and Lava Sweep are each other's; 0 for any other spell (Ice
    // Lash keeps its own cooldown).
    constexpr uint32 SiblingOf(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_LAVA_LASH:
                return SPELL_LAVA_SWEEP;
            case SPELL_LAVA_SWEEP:
                return SPELL_LAVA_LASH;
            default:
                return 0;
        }
    }

    // The sibling takes a cooldown of `cooldownMs` only if its own would end sooner: never shortens a longer one.
    constexpr bool MirrorsCooldown(uint32 siblingRemainingMs, int32 cooldownMs)
    {
        return cooldownMs > 0 && siblingRemainingMs < uint32(cooldownMs);
    }

    // ---- the player side (EnchantLavaSweep.cpp) ----

    // The clause is active for `caster` (a player with the enchant on and Lava Lash known).
    bool IsActive(Unit const* caster);

    // The sibling of `spellId` that shares its cooldown for `player` now: the clause is active and the player knows the
    // sibling. 0 when none.
    uint32 SharedSibling(Player const* player, uint32 spellId);

    // The main hand holds a one-handed weapon.
    bool HasOneHander(Player const* player);

    // `sibling` (0: nothing) gets a cooldown of `cooldownMs` unless its own ends later, and the client is told. The
    // caller has checked that the two share it. Also used by Stormhammer (EnchantStormhammer.h).
    void MirrorCooldown(Player* player, uint32 sibling, int32 cooldownMs);

    // Player::ApplyCustomCooldownRules: Lava Lash or Lava Sweep just started its cooldown (`cooldownMs`, Cooldown Haste
    // included): the other one gets the same end and the client is told. Never from an item.
    void OnCooldownStarted(Player* player, SpellInfo const* spellInfo, uint32 itemId, int32 cooldownMs);

    // Volcanic Eruption reset Lava Lash's cooldown: Lava Sweep shares it, so its cooldown goes too.
    void OnLavaLashReset(Player* player);

    // Molten Lash cut `castSpell`'s own cooldown by `cutMs` after a crit: the shared cooldown is one, so the sibling is
    // cut too (the same wait past the GCD, gated on Molten Lash's clause).
    void OnLashCooldownCut(Player* player, SpellInfo const* castSpell, uint32 cutMs);
}

#endif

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

#ifndef AZEROTHCORE_ENCHANT_SELF_HEAL_H
#define AZEROTHCORE_ENCHANT_SELF_HEAL_H

// Custom: classless enchants W7, the shared self-heal (census-w7/WP1-REPORT.md "Shared pieces"), Atonement's heal path
// for the player itself. The amount is a share of damage dealt or of maximum health, never of spell power or attack
// power (tank and healer wave, decision 3). Not a cast: Unit::HealBySpell logs it under a hidden spell that names the
// enchant (mystic_enchants_kit.self_heal), never crits and raises no proc event, so nothing can answer it and it cannot
// loop. The caller checks its own clause (MysticEnchants::IsClauseActive) first.

#include "Define.h"

class Player;

namespace MysticEnchants::SelfHeal
{
    // Half the effective heal is threat, as for every heal.
    constexpr float THREAT_PER_HEAL = 0.5f;

    // Pure: `pct` percent of `base` (damage or maximum health), rounded down. Zero or a negative percent: none.
    constexpr uint32 ShareOf(uint32 base, int32 pct)
    {
        return pct > 0 ? uint32(uint64(base) * uint32(pct) / 100) : 0;
    }

    // Heals `player` for `amount` under the hidden heal row `healSpellId`, after healing-taken modifiers and heal
    // absorbs. Returns the health gained; 0 for a dead player, a missing row or no amount.
    int32 Heal(Player* player, uint32 healSpellId, uint32 amount);

    // Heal() for `pct` percent of `damage`, or of the player's maximum health.
    int32 HealFromDamage(Player* player, uint32 healSpellId, uint32 damage, int32 pct);
    int32 HealFromMaxHealth(Player* player, uint32 healSpellId, int32 pct);
}

#endif

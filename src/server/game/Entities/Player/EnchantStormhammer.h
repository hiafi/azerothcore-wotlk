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

#ifndef AZEROTHCORE_ENCHANT_STORMHAMMER_H
#define AZEROTHCORE_ENCHANT_STORMHAMMER_H

// Custom: classless enchants W7, Stormhammer (Protection Warrior x shaman lightning)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_stormhammer.py, the scripts
// src/server/scripts/Custom/custom_enchant_stormhammer.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantStormhammerTest.cpp).

#include "Define.h"

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::Stormhammer
{
    // apps/dbc-tools/lib/mystic_enchants_w7/stormhammer.py
    enum Spells : uint32
    {
        SPELL_STORMHAMMER_AURA = 227700,
        SPELL_CHARGED_AIR      = 227701,    // the window: +100% threat on the lightning spells, 8 s
        SPELL_STORMHAMMER      = 227702,    // taught: counts as Concussion Blow, shares its cooldown
        SPELL_CONCUSSION_BLOW  = 12809,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_WINDOW = 1,
        CLAUSE_HAMMER = 2,
    };

    // ---- pure rules ----

    // One Thunder Clap opens the window once, on its first landed hit that dealt damage.
    constexpr bool OpensWindow(int32 hitDamage, bool alreadyOpened)
    {
        return hitDamage > 0 && !alreadyOpened;
    }

    // The spell that shares `spellId`'s cooldown: Concussion Blow and Stormhammer are each other's; 0 for any other.
    constexpr uint32 SiblingOf(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_CONCUSSION_BLOW:
                return SPELL_STORMHAMMER;
            case SPELL_STORMHAMMER:
                return SPELL_CONCUSSION_BLOW;
            default:
                return 0;
        }
    }

    // ---- the player side (EnchantStormhammer.cpp) ----

    // Thunder Clap damaged an enemy: Charged Air for 8 s, if clause 1 is active.
    void OpenWindow(Unit* caster);

    // Clause 2 is active for `caster` (the enchant on and Concussion Blow known).
    bool IsHammerActive(Unit const* caster);

    // Player::ApplyCustomCooldownRules: Concussion Blow or Stormhammer just started its cooldown (`cooldownMs`, Cooldown
    // Haste included): the other one, if known, gets the same end. Never from an item.
    void OnCooldownStarted(Player* player, SpellInfo const* spellInfo, uint32 itemId, int32 cooldownMs);
}

#endif

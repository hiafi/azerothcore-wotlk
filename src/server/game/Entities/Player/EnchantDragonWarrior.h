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

#ifndef AZEROTHCORE_ENCHANT_DRAGON_WARRIOR_H
#define AZEROTHCORE_ENCHANT_DRAGON_WARRIOR_H

// Custom: classless enchants W4, Dragon Warrior (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 4, Dragon Warrior). The spells are apps/dbc-tools/source/world/mystic_enchants_dragon_warrior.py, the
// scripts src/server/scripts/Custom/custom_enchant_dragon_warrior.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantDragonWarriorTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::DragonWarrior
{
    // apps/dbc-tools/lib/mystic_enchants_w4/dragon_warrior.py
    enum Spells : uint32
    {
        SPELL_DRAGON_WARRIOR_AURA = 227110,     // the slotted enchant (hidden)
        SPELL_DRAGON_WARRIOR_BUFF = 227111,     // the next Slam deals more and roars
        SPELL_DRAGON_FURY         = 227112,     // the roar, cast on the warrior
        SPELL_SLAM                = 1464,
        SPELL_BLOODTHIRST         = 23881,
        SPELL_EXECUTE_DAMAGE      = 20647,      // Execute 5308's script casts it (triggered) with a custom base
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_DRAGON_WARRIOR = 1,  // Bloodthirst and Execute hits empower the next Slam
    };

    constexpr int32 SLAM_BONUS_PCT = 50;    // in the data too: 227111 EFFECT_0

    // ---- pure rules ----

    // Whether a landed hit of `original` (OriginalOf of its id) grants Dragon Warrior: Bloodthirst, or Execute's
    // damage spell (5308 itself deals none).
    constexpr bool Grants(uint32 original)
    {
        return original == SPELL_BLOODTHIRST || original == SPELL_EXECUTE_DAMAGE;
    }

    // Whether a cast of `original` (OriginalOf of its id) is the Slam the buff empowers.
    constexpr bool IsSlam(uint32 original)
    {
        return original == SPELL_SLAM;
    }

    // The empowered Slam's hit: `damage` raised by SLAM_BONUS_PCT percent.
    constexpr int32 Empowered(int32 damage)
    {
        return damage <= 0 ? 0 : int32(int64(damage) * (100 + SLAM_BONUS_PCT) / 100);
    }

    // ---- the world side (EnchantDragonWarrior.cpp) ----

    // A landed Bloodthirst or Execute of `warrior` while the clause is active: a fresh Dragon Warrior (the old one is
    // removed first, so its spend can never take the new one) and Slam's cooldown reset (after Slam's own GCD sweep,
    // as Sudden Death resets Mortal Strike).
    void Grant(Player* warrior);

    // Whether `warrior`'s next Slam is empowered: the buff is up and the clause is active.
    bool IsEmpowered(Unit const* warrior);

    // The empowered Slam was cast: the buff goes and Dragon Fury roars around `warrior`.
    void Spend(Player* warrior);

    // The enchant came off: the buff goes.
    void Clear(Unit* unit);
}

#endif

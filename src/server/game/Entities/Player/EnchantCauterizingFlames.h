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

#ifndef AZEROTHCORE_ENCHANT_CAUTERIZING_FLAMES_H
#define AZEROTHCORE_ENCHANT_CAUTERIZING_FLAMES_H

// Custom: classless enchants W8, Cauterizing Flames (Holy Priest x Fire Mage)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_cauterizing_flames.py, the scripts
// src/server/scripts/Custom/custom_enchant_cauterizing_flames.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantCauterizingFlamesTest.cpp).

#include "Define.h"
#include "EnchantAllyHeal.h"

class Unit;

namespace MysticEnchants::CauterizingFlames
{
    // The clauses (1-based, the order of the definitions).
    enum Clauses : uint8
    {
        CLAUSE_HOLY_FIRE        = 1,    // Holy Fire damage heals allies near the player
        CLAUSE_CAUTERIZING_FIRE = 2,    // teaches Cauterizing Fire; its damage heals allies near the enemy
    };

    // apps/dbc-tools/lib/mystic_enchants_w8/cauterizing_flames.py and the spell the enchant reads
    enum Spells : uint32
    {
        SPELL_CAUTERIZING_FLAMES_AURA   = 227780,   // EFFECT_0 / EFFECT_1 = the heal percent of clause 1 / 2
        SPELL_CAUTERIZING_FIRE          = 227781,   // taught: the button, split by target
        SPELL_CAUTERIZING_FIRE_DAMAGE   = 227782,   // the hit and its damage over time
        SPELL_CAUTERIZING_FIRE_HEAL     = 227783,   // the heal and its heal over time
        SPELL_CAUTERIZING_FLAMES_HEAL   = 227784,   // names the heals from damage in the combat log, never cast
        SPELL_HOLY_FIRE                 = 14914,    // the hit and its damage over time
    };

    constexpr uint32 HEAL_ALLIES = 3;

    // What Cauterizing Fire casts on a target, 0 for one it cannot be cast on. A friendly unit is healed only if a
    // normal heal could land on it, so the cast is refused instead of wasted.
    constexpr uint32 HalfFor(bool friendly, bool attackable, bool assistable)
    {
        if (friendly)
            return assistable ? uint32(SPELL_CAUTERIZING_FIRE_HEAL) : 0;

        return attackable ? uint32(SPELL_CAUTERIZING_FIRE_DAMAGE) : 0;
    }

    // The clause that heals from the damage of a spell (its MysticEnchants::OriginalOf), 0 for none.
    constexpr uint8 ClauseOfDamage(uint32 originalId)
    {
        switch (originalId)
        {
            case SPELL_HOLY_FIRE:
                return CLAUSE_HOLY_FIRE;
            case SPELL_CAUTERIZING_FIRE_DAMAGE:
                return CLAUSE_CAUTERIZING_FIRE;
            default:
                return 0;
        }
    }

    // The heal of `clause`: `pct` percent of the damage to each ally, near the player or near the enemy.
    constexpr AllyHeal::Share ShareOf(uint8 clause, int32 pct)
    {
        AllyHeal::Share share;
        share.heal = SPELL_CAUTERIZING_FLAMES_HEAL;
        share.pct = pct;
        share.allies = HEAL_ALLIES;
        share.range = clause == CLAUSE_HOLY_FIRE ? AllyHeal::RANGE_NEAR_CASTER : AllyHeal::RANGE_NEAR_TARGET;
        return share;
    }

    // ---- the world side (EnchantCauterizingFlames.cpp) ----

    // HalfFor on two units.
    uint32 HalfOn(Unit const* caster, Unit const* target);

    // `damage` of the spell of `clause` to `enemy` heals the allies for `pct` percent each.
    void HealFromDamage(Unit* caster, Unit* enemy, uint8 clause, uint32 damage, int32 pct);
}

#endif

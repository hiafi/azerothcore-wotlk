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

#ifndef AZEROTHCORE_ENCHANT_THERMAL_VOID_H
#define AZEROTHCORE_ENCHANT_THERMAL_VOID_H

// Custom: classless enchants W11, Thermal Void (Frost mage tank)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_thermal_void.py, the scripts
// src/server/scripts/Custom/custom_enchant_thermal_void.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantThermalVoidTest.cpp).

#include "Define.h"
#include "EnchantWornItems.h"
#include "SharedDefines.h"
#include <algorithm>

class AuraEffect;
class Player;
class Spell;
class Unit;

namespace MysticEnchants::ThermalVoid
{
    // apps/dbc-tools/lib/mystic_enchants_w11/thermal_void.py
    enum Spells : uint32
    {
        SPELL_THERMAL_VOID_AURA = 228320,
        SPELL_CLOTH_ARMOR       = 228321,   // hidden: the armor the worn cloth adds
        SPELL_SNOWSTORM         = 228322,
        SPELL_SNOWSTORM_HIT     = 228323,
        SPELL_CLAD_IN_FROST     = 228324,
        SPELL_FROST_BLAST       = 228325,   // taught

        // The player's own spells.
        SPELL_ICE_ARMOR         = 7302,
        SPELL_ROCKBITER_WEAPON  = 8017,
        SPELL_FROST_SHOCK       = 8056,
        SPELL_ICE_BARRIER       = 11426,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_CLOTH       = 1,    // the cloth armor, under Ice Armor, not in a form that raises armor itself
        CLAUSE_STORM       = 2,    // Snowstorm, Clad in Frost and Ice Barrier's recast
        CLAUSE_FROST_BLAST = 3,    // Frost Blast
    };

    // The numbers of thermal_void.py the scripts use.
    enum Numbers : int32
    {
        CLOTH_ARMOR_PCT  = 300,    // 300% more: four times the cloth's armor
        CLAD_CUT_MS      = 1000,
        BLAST_CUT_MS     = 5000,
        BLAST_STONESKIN  = 10,
    };

    // ---- pure rules ----

    // The armor of an item that Rockbiter Weapon's percent reads (Player::_ApplyItemBonuses): without the green bonus
    // armor, which is part of the template's number.
    constexpr uint32 ItemBaseArmor(uint32 armor, float bonusArmor)
    {
        if (bonusArmor <= 0.0f)
            return armor;

        uint32 const bonus = uint32(bonusArmor);
        return armor > bonus ? armor - bonus : 0;
    }

    // What one worn item adds to the cloth's armor. A broken item gives no armor, so nothing is added for it.
    constexpr uint32 ClothArmorOf(uint32 itemClass, uint32 subClass, bool broken, uint32 baseArmor)
    {
        return WornItems::IsCloth(itemClass, subClass) && !broken ? baseArmor : 0;
    }

    // The item armor to add for the worn cloth's own.
    constexpr int32 ClothArmorBonus(uint32 clothArmor)
    {
        return int32(clothArmor * uint32(CLOTH_ARMOR_PCT) / 100);
    }

    // Whether a cast takes a second off Ice Barrier under Clad in Frost: any Frost spell the player casts itself. Not
    // Ice Barrier (its cast starts the cooldown), a triggered spell (a tick, a helper) or an item's.
    constexpr bool CutsBarrier(uint32 spellId, uint32 schoolMask, bool triggered, bool fromItem)
    {
        return (schoolMask & SPELL_SCHOOL_MASK_FROST) && spellId != SPELL_ICE_BARRIER && !triggered && !fromItem;
    }

    // A recast over the player's own barrier keeps the larger of the two shields.
    constexpr int32 BarrierAfterRecast(int32 left, int32 fresh)
    {
        return std::max(left, fresh);
    }

    // ---- the world side (EnchantThermalVoid.cpp) ----

    // Rockbiter Weapon is up and the clause is usable (a cloth chest among its needs).
    bool IsReady(Unit const* unit, uint8 clause);

    // The amount of 228321 now, 0 when it must not be on.
    int32 WantedClothArmor(Player const* player);

    // On every update of a player with the enchant: the cloth armor follows the items, Ice Armor, Rockbiter
    // Weapon and the form, and the storm and Clad in Frost end with what they need.
    void Sync(Player* player);

    // The enchant went off.
    void Clear(Unit* unit);

    // spell_mage_ice_barrier::CheckCast: `barrier` is what the player has on. False for everyone without the clause.
    bool MayRecastBarrier(Unit const* caster, AuraEffect const* barrier);

    // Ice Barrier was cast.
    void OnBarrierCast(Player* player);

    // Any spell was cast (custom_enchant_thermal_void_cast).
    void OnSpellCast(Player* player, Spell const* spell);

    // Frost Blast landed.
    void OnFrostBlastHit(Player* player);
}

#endif

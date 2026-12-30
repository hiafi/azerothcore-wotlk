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

#ifndef AZEROTHCORE_ENCHANT_CHAMPION_OF_JUSTICE_H
#define AZEROTHCORE_ENCHANT_CHAMPION_OF_JUSTICE_H

// Custom: classless enchants W10, Champion of Justice (Retribution healer)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_champion_of_justice.py, the scripts
// src/server/scripts/Custom/custom_enchant_champion_of_justice.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantChampionOfJusticeTest.cpp).

#include "Define.h"

class Player;
class Unit;

namespace MysticEnchants::ChampionOfJustice
{
    // apps/dbc-tools/lib/mystic_enchants_w10/champion_of_justice.py
    enum Spells : uint32
    {
        SPELL_CHAMPION_OF_JUSTICE_AURA  = 228220,   // the slotted enchant
        SPELL_JUSTICE_CONVERSION        = 228221,   // clause 1's hidden aura: on while the Hero has Spirit Focus
        SPELL_CRUSADERS_JUSTICE         = 228222,   // taught: strikes an enemy or heals an ally
        SPELL_CRUSADERS_JUSTICE_STRIKE  = 228223,   // its strike: counts as Crusader Strike
        SPELL_CRUSADERS_JUSTICE_HEAL    = 228224,   // its heal
        SPELL_JUSTICE                   = 228225,   // the charges it needs
        SPELL_CRUSADERS_BOND            = 228226,   // a dummy aura on the bonded ally
        SPELL_CRUSADERS_BOND_HEAL       = 228227,   // names the bond's heal in the combat log, never cast
        SPELL_DIVINE_JUSTICE            = 228228,   // Divine Storm's heal over time
        SPELL_DIVINE_JUSTICE_AMOUNT     = 228229,   // holds one tick's potency, never cast
        SPELL_CRUSADER_STRIKE           = 35395,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_CONVERSION        = 1,    // healing power from attack power, under Spirit Focus
        CLAUSE_DIVINE_JUSTICE    = 2,    // Divine Storm's heal over time
        CLAUSE_CRUSADERS_JUSTICE = 3,    // the strike, the bond and its charges
    };

    constexpr uint32 DIVINE_JUSTICE_ALLIES = 2;
    constexpr float DIVINE_JUSTICE_RANGE = 30.0f;
    constexpr uint32 DIVINE_JUSTICE_TICKS = 3;      // in the data too: 6 sec, every 2 sec
    constexpr int32 BOND_HEAL_PCT = 200;
    constexpr float BOND_HEAL_RANGE = 60.0f;        // Beacon of Light's

    // ---- pure rules ----

    // Whether a landed hit grants a charge: a Crusader Strike the player pressed. Never the button's own strike, though
    // it counts as Crusader Strike: that one would pay for itself.
    constexpr bool GrantsJustice(uint32 spellId, bool triggered)
    {
        return spellId == SPELL_CRUSADER_STRIKE && !triggered;
    }

    // Why a strike at an enemy is refused, the first that holds.
    enum class StrikeRefusal : uint8
    {
        None,
        BadTarget,
        OutOfRange,
        NotInFront,
        NoWeapon,
    };

    constexpr StrikeRefusal CheckStrike(bool validTarget, bool inMeleeRange, bool inFront, bool hasWeapon)
    {
        if (!validTarget)
            return StrikeRefusal::BadTarget;

        if (!inMeleeRange)
            return StrikeRefusal::OutOfRange;

        if (!inFront)
            return StrikeRefusal::NotInFront;

        return hasWeapon ? StrikeRefusal::None : StrikeRefusal::NoWeapon;
    }

    // What the bond heals for `damage` of the strike.
    constexpr uint32 BondHeal(uint32 damage)
    {
        uint64 const heal = uint64(damage) * BOND_HEAL_PCT / 100;
        return heal < 0x7FFFFFFF ? uint32(heal) : 0x7FFFFFFF;
    }

    // What Divine Justice heals in all, from the amount of one tick.
    constexpr uint32 DivineJusticeTotal(int32 perTick)
    {
        return perTick > 0 ? uint32(perTick) * DIVINE_JUSTICE_TICKS : 0;
    }

    // ---- the world side (EnchantChampionOfJustice.cpp). Each asks for its clause itself. ----

    // A Crusader Strike of the player's landed.
    void OnCrusaderStrikeHit(Player* player, uint32 spellId, bool triggered);

    // Takes one charge of Justice.
    void SpendJustice(Player* player);

    // Why the player cannot strike `target` now.
    StrikeRefusal CheckStrike(Player* player, Unit* target);

    // The button's two halves. `manaCost` is what the button cost, given back if the strike lands.
    void Strike(Player* player, Unit* target, int32 manaCost);
    void HealAndBond(Player* player, Unit* ally);

    // The strike landed for `damage`.
    void OnStrikeLanded(Player* player, uint32 damage, int32 manaCost);

    // Divine Storm hit an enemy: Divine Justice on the most injured allies.
    void OnDivineStormHit(Player* player);

    // Takes Justice and the bond away, wherever its ally is.
    void Clear(Unit* unit);
}

#endif

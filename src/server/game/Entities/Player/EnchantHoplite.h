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

#ifndef AZEROTHCORE_ENCHANT_HOPLITE_H
#define AZEROTHCORE_ENCHANT_HOPLITE_H

// Custom: classless enchants W11, Hoplite (warrior with spear and shield)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_hoplite.py, the scripts
// src/server/scripts/Custom/custom_enchant_hoplite.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantHopliteTest.cpp).

#include "EnchantWornItems.h"

class Player;
class Unit;
struct ItemTemplate;

namespace MysticEnchants::Hoplite
{
    // apps/dbc-tools/lib/mystic_enchants_w11/hoplite.py
    enum Spells : uint32
    {
        SPELL_HOPLITE_AURA   = 228300,
        SPELL_THRUST         = 228301,  // taught; knowing it is what allows a shield beside a polearm (KeepsShield)
        SPELL_SHIELD_STRIKE  = 228302,  // taught
        SPELL_PHALANX_STANCE = 228303,  // the visible state (Sync)

        // The player's own spells.
        SPELL_SINISTER_STRIKE = 1752,
        SPELL_BATTLE_STANCE   = 2457,
        SPELL_BLOODRAGE       = 2687,   // the button, not its buff 29131
        SPELL_SHIELD_SLAM     = 23922,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_PHALANX = 1,    // Phalanx Stance, Thrust and Shield Strike
    };

    constexpr uint32 BLOODRAGE_CUT_MS_PER_POINT = 2000;

    // Pure: whether a polearm in the main hand and a shield in the off hand may be worn together. Only this pair: no
    // staff, fishing pole or other two-hander, and no weapon or held item beside the polearm. Titan's Grip and dual
    // wield change nothing.
    constexpr bool KeepsShield(bool knowsThrust, uint32 mainClass, uint32 mainSubClass, uint32 offClass,
        uint32 offSubClass)
    {
        return knowsThrust && WornItems::IsPolearm(mainClass, mainSubClass) &&
            WornItems::IsShield(offClass, offSubClass);
    }

    // Pure: whether a saved pair may be put on while the items load, although Thrust is not known then: enchants turned
    // off, a slot above the level, an enchants column that cannot be read, or the character logged in as a bot.
    // Refused, the shield would be mailed at each such login. Put on, AutoUnequipOffhandIfNeed moves it to the bags at
    // the first zone update of the same login. Only the classless realm can have saved the pair.
    constexpr bool KeepsSavedPair(bool loading, bool classlessRealm, uint32 mainClass, uint32 mainSubClass,
        uint32 offClass, uint32 offSubClass)
    {
        return loading && classlessRealm && KeepsShield(true, mainClass, mainSubClass, offClass, offSubClass);
    }

    // Pure: Phalanx Stance is on. `clauseActive` holds polearm and shield, but only asks that Battle Stance is known.
    constexpr bool InPhalanx(bool clauseActive, bool battleStance)
    {
        return clauseActive && battleStance;
    }

    // Pure: why Thrust or Shield Strike cannot be cast. The stance is each row's own mask. A row names one item class,
    // and the client's EQUIPPED_ITEM_CLASS message names that one: `ownItem` is it, `otherItem` needs a text.
    enum class Refusal : uint8
    {
        None,
        Unavailable,    // the enchant is off
        OwnItem,        // Thrust without the polearm, Shield Strike without the shield
        OtherItem,
    };

    constexpr Refusal CheckAbility(bool clauseActive, bool ownItem, bool otherItem)
    {
        if (clauseActive)
            return Refusal::None;
        if (!ownItem)
            return Refusal::OwnItem;
        return otherItem ? Refusal::Unavailable : Refusal::OtherItem;
    }

    // Pure: what a landed Shield Strike takes off Bloodrage's cooldown.
    constexpr uint32 BloodrageCutMs(uint8 points)
    {
        return points * BLOODRAGE_CUT_MS_PER_POINT;
    }

    // The pair for the core's equip checks (FindEquipSlot, CanEquipItem twice, AutoUnequipOffhandIfNeed). They ask for
    // the taught spell, not for the enchant's aura: at login the items are loaded after the spells and before the
    // auras of the enchants. Player::IsTwoHandUsed stays as it is.
    //
    // The off hand item beside the worn main hand weapon. `loading`: the items come from the database (KeepsSavedPair).
    bool PairsOffhand(Player const* player, ItemTemplate const* offhand, bool loading = false);

    // The main hand weapon beside the worn off hand item. False without one.
    bool PairsMainhand(Player const* player, ItemTemplate const* mainhand);

    // Hoplite is on: its abilities cost energy, so it is an energy user (Rogue::IsEnergyUser). Null is not.
    bool IsHoplite(Player const* player);

    // CheckAbility for `spellId` (Thrust or Shield Strike) with what the player wears now.
    Refusal CheckCast(Player const* player, uint32 spellId);

    // Phalanx Stance on or off, as the stance and the items are now. Runs on every player update: one aura lookup for
    // a player without the enchant.
    void Sync(Player* player);

    // The enchant's aura goes off.
    void Clear(Unit* unit);

    // A Shield Strike landed that spent `points`.
    void OnShieldStrikeHit(Player* player, uint8 points);
}

#endif

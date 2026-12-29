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

#ifndef AZEROTHCORE_ENCHANT_CARNAGE_INCARNATE_H
#define AZEROTHCORE_ENCHANT_CARNAGE_INCARNATE_H

// Custom: classless enchants W7, Carnage Incarnate (Bear x Arms)
// (.agents/plans/classless-fusions/classless-fusions.TANK-HEALER-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_carnage_incarnate.py, the scripts
// src/server/scripts/Custom/custom_enchant_carnage_incarnate.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantCarnageIncarnateTest.cpp).

//
// In form 8 (BearGate) a Taste for Blood proc, the apply of the Overpower charge 204403, puts up Empowered Swipe. The
// next Swipe (Bear) reads it in BeforeCast, gives 1 Blood per enemy hit and takes it off in AfterCast. The twelfth
// Blood spends them all for Carnage Incarnate. Blood drawn while Carnage Incarnate is up counts toward the next one,
// which restarts its 10 sec.
// Leaving form 8 ends Empowered Swipe and Carnage Incarnate; Blood stays for its own duration, since it does nothing
// outside the form. A switch between Bear Form and Dire Bear Form ends nothing.

#include "Define.h"
#include <algorithm>

class Player;
class Unit;

namespace MysticEnchants::CarnageIncarnate
{
    // apps/dbc-tools/lib/mystic_enchants_w7/carnage_incarnate.py
    enum Spells : uint32
    {
        SPELL_CARNAGE_INCARNATE_AURA = 227760,
        SPELL_REND_CARNAGE           = 227761,
        SPELL_EMPOWERED_SWIPE        = 227762,
        SPELL_BLOOD                  = 227763,
        SPELL_CARNAGE_INCARNATE      = 227764,
        SPELL_CARNAGE_PULSE          = 227765,
        SPELL_CARNAGE_HEAL           = 227766,
    };

    constexpr uint8 CLAUSE_REND = 1;
    constexpr uint8 CLAUSE_SWIPE = 2;
    constexpr uint8 CLAUSE_STATE = 3;

    constexpr uint8 MAX_BLOOD = 12;

    struct BloodGain
    {
        uint8 stacks = 0;           // the Blood held after the Swipe
        bool becomes = false;       // the cap was reached: the Blood is spent for Carnage Incarnate

        constexpr bool operator==(BloodGain const&) const = default;
    };

    // Pure: `hits` enemies hit by one empowered Swipe at `current` Blood. Blood past the cap is lost.
    constexpr BloodGain GainBlood(uint8 current, uint32 hits)
    {
        uint32 const total = std::min<uint32>(uint32(current) + std::min<uint32>(hits, MAX_BLOOD), MAX_BLOOD);
        return total >= MAX_BLOOD ? BloodGain{ 0, true } : BloodGain{ uint8(total), false };
    }

    // Whether the clause works for `unit` now: usable, and `unit` is in Bear Form or Dire Bear Form.
    bool IsActiveInForm(Unit const* unit, uint8 clause);

    // Puts up a fresh Empowered Swipe.
    void Empower(Player* player);

    // An empowered Swipe hit `hits` enemies.
    void OnEmpoweredSwipe(Player* player, uint32 hits);

    // One second of Carnage Incarnate: the heal, then the damage around the player.
    void OnTick(Player* player, int32 healPct);

    // The bear gate closed: the form or the enchant ended (BearGate::Listener::onClose).
    void OnGateClosed(Player* player);
}

#endif

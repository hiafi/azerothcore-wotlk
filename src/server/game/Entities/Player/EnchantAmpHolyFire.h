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
#ifndef AZEROTHCORE_ENCHANT_AMP_HOLY_FIRE_H
#define AZEROTHCORE_ENCHANT_AMP_HOLY_FIRE_H

// Custom: classless enchants W2, Sacred Embers (the Holy Fire amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3b (Holy Fire)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_holy_fire.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_holy_fire.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpHolyFireTest.cpp).

#include "Define.h"

class Player;

namespace MysticEnchants::AmpHolyFire
{
    // apps/dbc-tools/lib/mystic_enchants_w2/amp_holy_fire.py
    enum Spells : uint32
    {
        SPELL_AMP_HOLY_FIRE_AURA = 227000,  // its spell_proc row holds the 5% chance
        SPELL_HOLY_FIRE          = 14914,   // single rank, alone in category 451; a twin (OriginalOf) resets itself
    };

    constexpr uint8 CLAUSE = 1;

    // ---- pure rules ----

    // A damage-over-time tick may reset when its spell is, or counts as, Holy Fire (`original` is OriginalOf of its
    // id). A tick's proc event carries no Spell, so this goes by id: a copy has its own id and never resets.
    constexpr bool Resets(uint32 original)
    {
        return original == SPELL_HOLY_FIRE;
    }

    // ---- the player side (EnchantAmpHolyFire.cpp) ----

    // Resets `spellId`'s running cooldown through Kindled Faith's helper (CooldownMechanics::ResetSpellCooldown), after
    // the GCD when one is still running (the reset re-sends the cooldown and would wipe the client's GCD sweep; Stoked
    // Fire's cut waits the same way, AmpLavaLash::CutDelayMs). A reset that waits is dropped if the clause is no longer
    // active, or the cooldown ended or was started again meanwhile. Nothing happens when `spellId` has no cooldown.
    void ResetPastGcd(Player* player, uint32 spellId);
}

#endif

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

#ifndef AZEROTHCORE_ENCHANT_AMP_LAVA_LASH_H
#define AZEROTHCORE_ENCHANT_AMP_LAVA_LASH_H

// Custom: classless enchants W1, Molten Lash (the Lava Lash amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3 (Lava Lash)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_lava_lash.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_lava_lash.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantAmpLavaLashTest.cpp).

#include "Define.h"
#include <chrono>

class Player;
class SpellInfo;

namespace MysticEnchants::AmpLavaLash
{
    // apps/dbc-tools/lib/mystic_enchants_w1/amp_lava_lash.py
    enum Spells : uint32
    {
        SPELL_AMP_LAVA_LASH_AURA = 226960,  // EFFECT_0: the seconds a crit takes off the cooldown
        SPELL_LAVA_LASH          = 60103,   // Ice Lash 226361 counts as it and has its own cooldown
    };

    constexpr uint8 CLAUSE = 1;

    // Margin past a running GCD before a cooldown is re-sent (Player.cpp GetCooldownHasteCorrectionDelay, bug log
    // CDH-GCD-FIX): SpellHistory::ModifyCooldown clears and re-sends the cooldown, which wipes the client's GCD sweep.
    constexpr uint32 GCD_SAFE_MARGIN_MS = 100;

    // ---- pure rules ----

    // A cast cuts its own cooldown when it crit and is, or counts as, Lava Lash (`original` is OriginalOf of its id).
    constexpr bool CutsCooldown(uint32 original, bool crit)
    {
        return crit && original == SPELL_LAVA_LASH;
    }

    // How long a cooldown cut waits: past the GCD that is still running, now (0) when none is.
    constexpr uint32 CutDelayMs(uint32 gcdRemainingMs)
    {
        return gcdRemainingMs ? gcdRemainingMs + GCD_SAFE_MARGIN_MS : 0;
    }

    // A waiting cut still belongs to the cooldown it was earned on: a cooldown only ever ends earlier (resets,
    // Cooldown Haste), so an end later than the one seen is a new cast's cooldown, which the cut must not reach.
    constexpr bool IsSameCooldown(std::chrono::system_clock::time_point seenEnd,
        std::chrono::system_clock::time_point currentEnd)
    {
        return currentEnd <= seenEnd;
    }

    // ---- the player side (EnchantAmpLavaLash.cpp) ----

    // Takes `cutMs` off `spellId`'s running cooldown, after the GCD of `castSpell` when one is still running. A cut
    // that waits is dropped if the clause `clause` of `enchantId` is no longer active, or the cooldown ended or was
    // started again meanwhile. Nothing happens when `spellId` has no cooldown now. Also Stoked Fire's (Smite) cut.
    void CutCooldownPastGcd(Player* player, SpellInfo const* castSpell, uint32 spellId, uint32 cutMs, uint32 enchantId,
        uint8 clause);
}

#endif

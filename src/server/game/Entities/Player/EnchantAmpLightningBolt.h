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

#ifndef AZEROTHCORE_ENCHANT_AMP_LIGHTNING_BOLT_H
#define AZEROTHCORE_ENCHANT_AMP_LIGHTNING_BOLT_H

// Custom: classless enchants W3, Forked Bolt (the Lightning Bolt amplifier; working name)
// (.agents/plans/classless-fusions/classless-fusions.AMPLIFIERS.md section 3c (Lightning Bolt)). The spells are
// apps/dbc-tools/source/world/mystic_enchants_amp_lightning_bolt.py, the scripts
// src/server/scripts/Custom/custom_enchant_amp_lightning_bolt.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantAmpLightningBoltTest.cpp).

#include "Define.h"

namespace MysticEnchants::AmpLightningBolt
{
    // apps/dbc-tools/lib/mystic_enchants_w3/amp_lightning_bolt.py
    enum Spells : uint32
    {
        SPELL_AMP_LIGHTNING_BOLT_AURA = 227010,
        SPELL_FORK                    = 227011,     // the copy: family 0, not a helper of Lightning Bolt
        SPELL_LIGHTNING_BOLT          = 403,        // single rank; a spell that counts as it (OriginalOf) forks too
    };

    constexpr uint8 CLAUSE = 1;
    constexpr float FORK_RADIUS = 8.0f;
    constexpr int32 COPY_PCT = 30;      // the fork deals this much of the bolt's hit

    // ---- pure rules ----

    // A landed hit forks when it is, or counts as, Lightning Bolt (`original` is OriginalOf of its id). The proc row
    // never sees a triggered cast, so the fork itself and the Lightning Overload copies (their own ids, triggered)
    // never fork.
    constexpr bool Forks(uint32 original)
    {
        return original == SPELL_LIGHTNING_BOLT;
    }

    // The fork's damage before its own crit and its own target's taken modifiers: COPY_PCT of the bolt's hit before
    // crit (`boltHit`, done and taken bonuses in) with the bolt target's taken factor divided out (`takenFactor`, the
    // bolt target's SpellDamageBonusTaken of 10000 over 10000; 0 or less counts as 1). At least 1 for a hit that dealt
    // anything.
    constexpr int32 ForkDamage(int32 boltHit, float takenFactor = 1.0f)
    {
        if (boltHit <= 0)
            return 0;
        double const factor = takenFactor > 0.0f ? double(takenFactor) : 1.0;
        int32 const copy = int32(double(boltHit) / factor * COPY_PCT / 100.0);
        return copy > 0 ? copy : 1;
    }
}

#endif

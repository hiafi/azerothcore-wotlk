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

#ifndef AZEROTHCORE_ENCHANT_ARCANE_THUNDER_SEER_H
#define AZEROTHCORE_ENCHANT_ARCANE_THUNDER_SEER_H

// Custom: classless enchants W3, Arcane Thunder Seer
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 4, Arcane Thunder Seer). The spells are
// apps/dbc-tools/source/world/mystic_enchants_arcane_thunder_seer.py, the scripts
// src/server/scripts/Custom/custom_enchant_arcane_thunder_seer.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantArcaneThunderSeerTest.cpp).

#include "Define.h"

class SpellInfo;
class Unit;
enum DamageEffectType : uint8;

namespace MysticEnchants::ArcaneThunderSeer
{
    // apps/dbc-tools/lib/mystic_enchants_w3/arcane_thunder_seer.py
    enum Spells : uint32
    {
        SPELL_ARCANE_THUNDER_SEER_AURA = 226740,    // the slotted enchant; its removal takes both buffs away
        SPELL_ARCANE_THUNDER           = 226741,    // EFFECT_0: the percent per stack; up to 5
        SPELL_THUNDER_SEER             = 226742,    // EFFECT_0: the cut percent per stack; up to 3
        SPELL_ARCANE_MISSILES          = 5143,      // the channel; Shadow Missiles 226321 counts (OriginalOf)
        SPELL_ARCANE_MISSILE           = 7268,      // its missile; Shadow Missile 226322 counts (OriginalOf)
        SPELL_LIGHTNING_BOLT           = 403,
        SPELL_CHAIN_LIGHTNING          = 421,
    };

    constexpr uint8 CLAUSE_THUNDER = 1;     // missile hits build Arcane Thunder; Lightning Bolt / Chain Lightning
    constexpr uint8 CLAUSE_SEER = 2;        // a Lightning Bolt that spends it grants Thunder Seer

    // The channel never goes below a tenth of its length, whatever the data says.
    constexpr int32 MIN_CHANNEL_KEPT_PCT = 10;
    constexpr int32 FULL_CHANNEL_PCT = 100;

    // ---- pure rules ----

    // A hit that builds Arcane Thunder: the Arcane Missile, or a missile that counts as one (`original` is OriginalOf
    // of its id).
    constexpr bool BuildsThunder(uint32 original)
    {
        return original == SPELL_ARCANE_MISSILE;
    }

    // A cast that gets and spends Arcane Thunder: Lightning Bolt or Chain Lightning, or a spell that counts as one.
    constexpr bool SpendsThunder(uint32 original)
    {
        return original == SPELL_LIGHTNING_BOLT || original == SPELL_CHAIN_LIGHTNING;
    }

    // A cast that spends Arcane Thunder and grants Thunder Seer: Lightning Bolt only.
    constexpr bool GrantsSeer(uint32 original)
    {
        return original == SPELL_LIGHTNING_BOLT;
    }

    // A channel that Thunder Seer cuts and that spends it: Arcane Missiles, or a channel that counts as it.
    constexpr bool IsSeerChannel(uint32 original)
    {
        return original == SPELL_ARCANE_MISSILES;
    }

    // The damage multiplier of `stacks` of Arcane Thunder at `pctPerStack` each (+10% per stack: 5 stacks = x1.5).
    constexpr float DamageMultiplier(uint32 stacks, int32 pctPerStack)
    {
        return pctPerStack <= 0 ? 1.0f : 1.0f + float(stacks) * float(pctPerStack) / 100.0f;
    }

    // The percent of the channel's length and missile interval that `stacks` of Thunder Seer at `pctPerStack` each
    // leave (100 - 15 x stacks: 3 stacks keep 55%). It multiplies with haste and Missile Barrage, which act before it.
    constexpr int32 ChannelKeptPct(uint32 stacks, int32 pctPerStack)
    {
        if (pctPerStack <= 0 || stacks == 0)
            return FULL_CHANNEL_PCT;

        int32 const kept = FULL_CHANNEL_PCT - int32(stacks) * pctPerStack;
        return kept < MIN_CHANNEL_KEPT_PCT ? MIN_CHANNEL_KEPT_PCT : kept;
    }

    // `value` (a channel length or interval in ms) cut to `keptPct` percent, rounded down. Cutting the length and the
    // interval alike keeps the missile count: floor(n x a x k) >= n x floor(a x k).
    constexpr int32 CutMs(int32 value, int32 keptPct)
    {
        return value <= 0 || keptPct >= FULL_CHANNEL_PCT ? value : int32(int64(value) * keptPct / FULL_CHANNEL_PCT);
    }

    // ---- the player side (EnchantArcaneThunderSeer.cpp) ----

    // Unit::SpellPctDamageModsDone hook: a direct hit of a spell that is or counts as Lightning Bolt or Chain
    // Lightning, with Arcane Thunder up and clause 1 active, deals more. The overload copies and Forked Bolt's copy are
    // their own spells and never match.
    void ApplyDamageDone(Unit const* caster, SpellInfo const* spellInfo, DamageEffectType damageType,
        float& doneTotalMod);

    // The Thunder Seer percent kept of `caster`'s cast of `spellInfo`: below 100 only for a channel that is or counts
    // as Arcane Missiles, with Thunder Seer up and clause 2 active. The three channel sites (Spell::handle_immediate,
    // the channel aura's duration, AuraEffect::CalculatePeriodic) all read it inside the cast, before its AfterCast
    // spends it.
    int32 ChannelKeptPctOf(Unit const* caster, SpellInfo const* spellInfo);

    // `value` cut by ChannelKeptPctOf (one line at each site).
    int32 CutChannel(Unit const* caster, SpellInfo const* spellInfo, int32 value);
}

#endif

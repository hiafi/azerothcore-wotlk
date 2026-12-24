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

#ifndef AZEROTHCORE_ENCHANT_HARBINGER_H
#define AZEROTHCORE_ENCHANT_HARBINGER_H

// Custom: classless enchants P1, Harbinger of Pestilence
// (.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md). The spells are
// apps/dbc-tools/source/world/mystic_enchants_harbinger.py, the scripts
// src/server/scripts/Custom/custom_enchant_harbinger.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantHarbingerTest.cpp).

#include "Define.h"
#include "ObjectGuid.h"
#include <algorithm>
#include <cstddef>
#include <optional>

class SpellInfo;
class Unit;
enum DamageEffectType : uint8;

namespace MysticEnchants::Harbinger
{
    // apps/dbc-tools/lib/mystic_enchants_p1/harbinger.py
    enum Spells : uint32
    {
        SPELL_HARBINGER_AURA        = 226340,
        SPELL_PLAGUE                = 226341,   // taught: Insect Swarm as Shadow and Nature damage
        SPELL_PLAGUE_COPY           = 226342,   // Swarming Rot's spread copy of Plague
        SPELL_HARBINGER_STACK       = 226343,   // the visible buff: 15 s, 5 stacks
        SPELL_BILE_BURST            = 226344,   // EFFECT_0 one stack's damage, EFFECT_1 the stacks (a cast value)
        SPELL_BILE_SWARM            = 226345,   // the damage over time effect on Haunt's target
        // Never cast: one school's reading of the percent damage modifiers (BetterDonePct). Plague's Nature reading is
        // Insect Swarm.
        SPELL_PLAGUE_SHADOW_PROBE   = 226346,
        SPELL_BILE_SHADOW_PROBE     = 226347,
        SPELL_BILE_NATURE_PROBE     = 226348,
        SPELL_INSECT_SWARM          = 5570,
        SPELL_INSECT_SWARM_COPY     = 200352,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_PLAGUE   = 1,    // teaches Plague
        CLAUSE_HAUNT    = 2,    // Haunt grants a stack, and bursts while any is held
        CLAUSE_WRATH    = 3,    // Wrath grants a stack
    };

    constexpr uint8 MAX_STACKS = 5;
    constexpr std::size_t BURST_NEARBY = 5; // enemies the burst hits besides Haunt's target

    // How many enemies the burst hits: 5 near Haunt's target, and the target itself while it lives.
    constexpr std::size_t BurstTargets(bool targetAlive)
    {
        return std::size_t(BURST_NEARBY) + (targetAlive ? 1 : 0);
    }

    // ---- pure rules ----

    // The spells that take the better of the Shadow and the Nature modifiers.
    constexpr bool IsPlagueDamage(uint32 spellId)
    {
        return spellId == SPELL_PLAGUE || spellId == SPELL_PLAGUE_COPY || spellId == SPELL_BILE_BURST ||
            spellId == SPELL_BILE_SWARM;
    }

    struct Probes
    {
        uint32 nature = 0;
        uint32 shadow = 0;
    };

    // The two single-school spells `spellId`'s percent modifiers are read through; zeros for any other spell. A probe
    // is never a Plague damage spell itself, so the reading does not recurse.
    constexpr Probes ProbesOf(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_PLAGUE:
            case SPELL_PLAGUE_COPY:
                return { SPELL_INSECT_SWARM, SPELL_PLAGUE_SHADOW_PROBE };
            case SPELL_BILE_BURST:
            case SPELL_BILE_SWARM:
                return { SPELL_BILE_NATURE_PROBE, SPELL_BILE_SHADOW_PROBE };
            default:
                return {};
        }
    }

    // What Swarming Rot spreads from a tick of `spellId`: a Plague spreads as a Plague. 0 for the copies (a copy never
    // spreads) and every other spell.
    constexpr uint32 SwarmCopyOf(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_INSECT_SWARM:
                return SPELL_INSECT_SWARM_COPY;
            case SPELL_PLAGUE:
                return SPELL_PLAGUE_COPY;
            default:
                return 0;
        }
    }

    // The burst's damage from one stack's: `stacks` were held when Haunt was cast.
    constexpr int32 BurstDamage(int32 perStack, int32 stacks)
    {
        return perStack * std::clamp<int32>(stacks, 1, MAX_STACKS);
    }

    // Haunt's bonus on the caster's Plague and swarm: its own and Soulburn: Haunt's multiply, as on the Warlock's
    // Shadow damage over time effects.
    constexpr float HauntMultiplier(int32 hauntPct, int32 soulburnPct)
    {
        return (1.0f + float(hauntPct) / 100.0f) * (1.0f + float(soulburnPct) / 100.0f);
    }

    // ---- the world side (EnchantHarbinger.cpp) ----

    // Whether `target` holds `caster`'s Plague or its copy.
    bool HasPlague(Unit const* target, ObjectGuid caster);

    // Whether a tick of `spellId` spreads through `caster`'s Swarming Rot: a Plague, while the enchant is on.
    bool PlagueSpreads(Unit const* caster, uint32 spellId);

    // Unit::SpellPctDamageModsDone of a Plague damage spell: the higher of its Nature and its Shadow reading, never
    // both. Empty for every other spell.
    std::optional<float> BetterDonePct(Unit* caster, Unit* victim, SpellInfo const* spellInfo,
                                       DamageEffectType damagetype);

    // The same for the percent damage taken auras on `victim`.
    float BetterTakenPct(Unit const* victim);
}

#endif

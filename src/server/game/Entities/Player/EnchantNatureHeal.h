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

#ifndef AZEROTHCORE_ENCHANT_NATURE_HEAL_H
#define AZEROTHCORE_ENCHANT_NATURE_HEAL_H

// Custom: classless enchants W9, what the Nature healer enchants share (census-w9/WP1-REPORT.md): heals over time that
// keep their tick clock, extensions with a limit per application, and the small grants (Light's Grace, Nature's Grace,
// Living Seed). The caller checks its own clause (MysticEnchants::IsClauseActive) first. "Is this tick a Nature heal of
// mine" is Heal::IsNaturePeriodicHeal (HealMechanics.h).

#include "Define.h"
#include <algorithm>

class Aura;
class Player;
class Unit;

namespace MysticEnchants::NatureHeal
{
    enum Spells : uint32
    {
        SPELL_NATURES_GRACE_R1 = 16880,
        SPELL_NATURES_GRACE_R2 = 61345,
        SPELL_NATURES_GRACE_R3 = 61346,

        SPELL_LIVING_SEED_BUFF = 48504,     // the seed on the ally; 48503 is its heal
    };

    // What ApplyHot does about the caster's running one.
    enum class RunningHot : uint8
    {
        Refresh,        // add a stack or start its time again, whatever it had left
        NeverShorten,   // the same, but leave it alone if it has more time left than a new one would get
    };

    // ---- pure rules ----

    // Whether starting again would leave less time than `left`. A permanent one (-1) always loses time.
    constexpr bool WouldShorten(int32 left, int32 fresh)
    {
        return left < 0 || left > fresh;
    }

    // The time to the next tick after a refresh: what it was, but never more than one interval (haste may have cut it).
    constexpr int32 KeptTimer(int32 timer, int32 interval)
    {
        return std::min(timer, interval);
    }

    // How much of an extension of `ms` still fits when `added` of `limit` are used up.
    constexpr int32 FittingExtension(int32 ms, int32 added, int32 limit)
    {
        return std::max(std::min(ms, limit - added), 0);
    }

    // The heal a Living Seed holds: the talent's percent of the heal that planted it, rounded as the talent does.
    constexpr int32 LivingSeedAmount(uint32 heal, int32 talentPct)
    {
        return talentPct > 0 ? int32(std::min<uint64>(uint64(heal) * uint64(talentPct) / 100, 0x7FFFFFFF)) : 0;
    }

    // ---- the world side (EnchantNatureHeal.cpp) ----

    // Puts `caster`'s heal over time `hotSpellId` on `ally`, or adds a stack to the running one and starts its time
    // again. Unlike the engine's refresh it keeps the time of the next tick, so one that is refreshed faster than it
    // ticks still heals. No cast and no hit event (Unit::AddAura); a spell that also heals directly gives its heal over
    // time only. Null when nothing was applied: a dead or immune ally, or NeverShorten left the running one alone.
    Aura* ApplyHot(Unit* caster, Unit* ally, uint32 hotSpellId, RunningHot running = RunningHot::Refresh);

    // Adds up to `ms` to `aura`, at most `limitMs` in all since it was applied or last refreshed. Counts only what this
    // function added: other extensions (Swiftmend, Flourish) neither use up the limit nor reset it. Returns what was
    // added, 0 for a removed or permanent aura. One limit per aura: two effects that extend the same one share the count.
    int32 ExtendUpTo(Aura* aura, int32 ms, int32 limitMs);

    // The same for `shaman`'s Healing Rain: its aura (the pulses) and its zone on the ground stay together. 0 without an
    // active rain. A new cast starts a new count.
    int32 ExtendHealingRain(Unit* shaman, int32 ms, int32 limitMs);

    // Both of Light's Grace's buffs at rank 3 values, without the talent: the next Flash of Light +30%, the next Holy
    // Light +15%, 15 sec, one charge each. Lower ranks from the talent are taken off first, or both would count.
    void GrantLightsGrace(Player* player);

    // Nature's Grace's haste at the rank `player` knows, without its chance roll. False without the talent.
    bool GrantNaturesGrace(Player* player);

    // A Living Seed of `player`'s on `ally` for a heal of `heal`, at the rank `player` knows, without its chance roll. A
    // running seed of `player`'s that holds more stays and gets its time back. False without the talent.
    bool PlantLivingSeed(Player* player, Unit* ally, uint32 heal);
}

#endif

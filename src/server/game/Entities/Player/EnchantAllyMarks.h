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

#ifndef AZEROTHCORE_ENCHANT_ALLY_MARKS_H
#define AZEROTHCORE_ENCHANT_ALLY_MARKS_H

// Custom: classless enchants W10, marks on allies (census-w10/WP1-REPORT.md): "heals each ally with your X on it" and
// "X does not run down while you channel". A mark is any aura of the caster's on an ally whose row binds
// spell_custom_enchant_ally_mark (mystic_enchants_kit.ally_mark); that script keeps the list of the marked allies on
// the caster. Generic: every function takes the mark spells. The caller checks its own clause first.

#include "Define.h"
#include <algorithm>
#include <initializer_list>
#include <vector>

class Unit;

namespace MysticEnchants::AllyMarks
{
    // ---- pure rules: a freeze gives back the time that passed ----
    //
    // An aura cannot be paused, so each tick of the channel gives every mark the time that passed since the last one. A
    // mark with less time left than one tick would run out before it: each mark gets a lead when it joins, one interval
    // and a margin, which the end of the channel takes back. So a channel stopped at any moment leaves every mark
    // what it had.

    // Against ticks that come late, since the marks and the channel are updated at different moments.
    constexpr int32 LEAD_MARGIN_MS = 250;

    constexpr int32 LeadFor(int32 intervalMs)
    {
        return std::max(intervalMs, 0) + LEAD_MARGIN_MS;
    }

    // What a mark lost since the last tick, or since it was put on when that was later. Times in ms.
    constexpr int32 LostSince(int64 now, int64 lastTick, int64 appliedAt)
    {
        return int32(std::max<int64>(now - std::max(lastTick, appliedAt), 0));
    }

    // The time a mark has left after the freeze: its lead goes. At least 1 ms: it runs out by itself, as an expired
    // aura and not a removed one.
    constexpr int32 AfterFreeze(int32 duration, int32 lost, int32 lead)
    {
        return std::max(duration + lost - lead, 1);
    }

    // ---- the world side (EnchantAllyMarks.cpp) ----

    // The list, kept by custom_enchant_ally_marks.cpp.
    void Track(Unit* caster, Unit* ally, uint32 markSpellId);
    void Untrack(Unit* caster, Unit* ally, uint32 markSpellId);

    // The living allies within `range` yards of `caster` with at least one of its `marks`, each once, the caster
    // included when marked. Only those AllyHeal::CanHeal accepts for `healSpellId`; at full health or not. It is a
    // copy: the caller may heal, cast on and remove marks from them.
    std::vector<Unit*> Marked(Unit* caster, std::initializer_list<uint32> marks, float range, uint32 healSpellId);

    // `markSpellId` stops running down on all the caster's allies, whatever their distance, from BeginFreeze (the
    // channel aura's apply, with the time between two of its ticks) until EndFreeze (its removal, whatever the reason).
    // HoldFreeze goes in every tick in between; marks put on or refreshed meanwhile join there. One freeze per caster:
    // a new one ends the last.
    void BeginFreeze(Unit* caster, uint32 markSpellId, int32 intervalMs);
    void HoldFreeze(Unit* caster);
    void EndFreeze(Unit* caster);
}

#endif

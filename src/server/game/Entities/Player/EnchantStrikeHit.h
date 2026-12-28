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

#ifndef AZEROTHCORE_ENCHANT_STRIKE_HIT_H
#define AZEROTHCORE_ENCHANT_STRIKE_HIT_H

// Custom: classless enchants W6, the shared magic hit off a melee strike (census-w6/WP1-REPORT.md "Shared pieces";
// CENSUS-W6-D section 2), lifted from Master of Shadows' Shadow Strike 227031. A helper spell (declared with
// mystic_enchants_kit.strike_hit: family 0, no class bit, MAGIC, ALWAYS_HIT, SUPPRESS_CASTER_PROCS, attack power
// potency plus a quarter of it on spell power) is cast at a target the strike landed on, with the strike's crit
// copied onto it (the strike already rolled it) and an optional percent multiplier. The script
// spell_custom_enchant_strike_hit (src/server/scripts/Custom/custom_enchant_strike_hit.cpp), bound to every helper by
// the kit, applies both. It has no strike bit, so it takes no strike talents and re-enters no strike proc rows, and it
// suppresses the caster's procs. The caller checks its own clause (MysticEnchants::IsClauseActive) first.

#include "Define.h"

class Player;
class Spell;
class Unit;

namespace MysticEnchants::StrikeHit
{
    // The helper's effect layout (mystic_enchants_kit.strike_hit): EFFECT_0 the SCHOOL_DAMAGE, EFFECT_1 a DUMMY whose
    // value is the multiplier in percent, EFFECT_2 a DUMMY whose value is 1 when the hit crits.
    constexpr int32 NO_MODIFIER_PCT = 100;

    // Pure: the hit after the multiplier (0 or less: none, 100%).
    constexpr int32 Scale(int32 hit, int32 pct)
    {
        int32 const factor = pct > 0 ? pct : NO_MODIFIER_PCT;
        return hit <= 0 ? 0 : int32(int64(hit) * factor / 100);
    }

    // Whether `strike` crit on `target` (its own target entry), false when the target is not one of its targets.
    // Valid in the strike's hit hooks (BeforeHit, OnHit, AfterHit) for the unit being hit.
    bool StrikeCrit(Spell* strike, Unit const* target);

    // Casts the helper `helperSpellId` from `caster` at `target` (triggered), with that crit and multiplier. Does
    // nothing for a null, dead or self target.
    void Cast(Player* caster, Unit* target, uint32 helperSpellId, bool crit, int32 pct = NO_MODIFIER_PCT);

    // The usual call from a strike's AfterHit: one helper per landed target, each with its own crit, so a strike that
    // hits several targets (Divine Storm) gives each its own hit. `landed` is the strike's BeforeHit result for this
    // target (missInfo == SPELL_MISS_NONE); a dodged, parried or missed target gets none.
    void CastFromStrike(Player* caster, Spell* strike, Unit* target, bool landed, uint32 helperSpellId,
        int32 pct = NO_MODIFIER_PCT);
}

#endif

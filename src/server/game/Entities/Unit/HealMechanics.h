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

#ifndef __HEALMECHANICS_H
#define __HEALMECHANICS_H

#include "Define.h"
#include "SharedDefines.h"
#include <vector>

class SpellInfo;
class Unit;
class WorldObject;

/*
 * Class-neutral healing-spell classification helpers. Created by the druid Restoration pass
 * (.agents/plans/druid-rework/druid-rework.RESTO.md §0.13 Q4, WP-0 item 5) specifically so this
 * rule does not live inside `namespace Druid` (DruidMechanics.h) - a later Shaman rework (or any
 * other healer) can call straight into this file instead of re-deriving the same classification.
 * Mirrors DruidMechanics.h/.cpp's "one small fork file, one function per mechanic" shape, just
 * namespaced by concept (`Heal::`) rather than by class, since nothing here is class-specific.
 */
namespace Heal
{
    // "Direct Nature healing spell" (RESTO §0.13 Q4): a rule, not an id list, so it stays correct
    // as new spells are added. True for a class-family spell (SpellFamilyName != SPELLFAMILY_GENERIC
    // - excludes generic/item spells) with a Nature school and a direct SPELL_EFFECT_HEAL effect,
    // minus a per-class never-list of nature-school heals that mechanically match but must never
    // count: periodic-only triggered heals, bloom/seed payloads, and anything whose "direct heal"
    // shape is an implementation detail rather than a real cast the class's talents should see.
    // Druid's never-list (RESTO §9): 44203 (Tranquility's per-tick triggered heal), 33778
    // (Lifebloom's bloom), 48503 (Living Seed's bloom), 200569 (Ysera's Gift), 200574 (Tree of
    // Life's instant Rejuvenation heal), 50464 (Nourish - removed; kept so it can never
    // accidentally re-qualify if the spell row is ever touched again).
    // Callers must independently reject periodic/triggered *events* themselves (a proc's
    // `PROC_FLAG_DONE_PERIODIC`, or `damagetype == DOT` in a calculation hook) - this function only
    // classifies the spell definition, not the event that invoked it.
    bool IsDirectNatureHeal(SpellInfo const* spellInfo);

    // "Your Nature healing over time" (classless enchants W9): a class-family spell of the Nature school with a
    // SPELL_AURA_PERIODIC_HEAL effect. Shaman: Riptide's and Earthliving. Druid: Rejuvenation, Germination, Regrowth's,
    // Lifebloom, Wild Growth, Cenarion Ward's, Cultivation and the enchant Seed of Life. Family 0 (heals over time from
    // items) is left out, as above. Healing Rain is not one: its pulses are direct heals.
    // Classifies the spell only. Riptide and Regrowth also heal directly, so the caller must know it looks at a tick
    // (PROC_FLAG_DONE_PERIODIC, or UnitScript::ModifyPeriodicDamageAurasTick, which runs for damage ticks too), and
    // that the tick is the player's own (the hook's attacker, null when the caster is gone).
    constexpr bool IsNaturePeriodicHeal(uint32 spellFamily, uint32 schoolMask, bool hasPeriodicHeal)
    {
        return hasPeriodicHeal && spellFamily != SPELLFAMILY_GENERIC && (schoolMask & SPELL_SCHOOL_MASK_NATURE);
    }

    bool IsNaturePeriodicHeal(SpellInfo const* spellInfo);

    // Most injured friendly units (lowest health %), party/raid members of `caster` within `range`
    // of `center`, alive, excluding `exclude`; at most `count`; sorted lowest health % first.
    // **Includes the caster** (precedent spell_priest_holy.cpp:265-267; solo Divine Toll / Merciful
    // Strikes / Divine Storm heal rely on it - paladin-rework REVIEW H-m5, 2026-10-03).
    // Players only (plus the caster itself): pets, guardians and other creatures are never returned
    // (A4 "members"; the spell_priest_holy.cpp precedent would also pick a member's pet).
    // Created by the paladin Retribution pass (SHARED.md A4). `out` is cleared first.
    void SelectMostInjured(Unit* caster, WorldObject const* center, float range, uint8 count,
                           std::vector<Unit*>& out, Unit const* exclude = nullptr);
}

#endif

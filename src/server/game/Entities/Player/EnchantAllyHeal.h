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

#ifndef AZEROTHCORE_ENCHANT_ALLY_HEAL_H
#define AZEROTHCORE_ENCHANT_ALLY_HEAL_H

// Custom: classless enchants W8, the shared heal-from-damage helper (census-w8/WP1-REPORT.md "Heal from damage"; tank
// and healer wave, decision 2): a share of damage dealt heals the most injured allies near the enemy or the player, at
// once or over a few seconds. Every heal lands through Unit::HealBySpell under a hidden row that names the enchant: no
// critical strike, no proc event, none of the caster's healing modifiers (the damage already counts them), so nothing
// can answer it and it cannot loop. Healing-taken modifiers, heal absorbs and threat apply. The caller checks its own
// clause (MysticEnchants::IsClauseActive) first.

#include "Define.h"
#include <algorithm>
#include <vector>

class Unit;
class WorldObject;

namespace MysticEnchants::AllyHeal
{
    // "Allies near your target" and "you and nearby allies" [start].
    constexpr float RANGE_NEAR_TARGET = 15.0f;
    constexpr float RANGE_NEAR_CASTER = 30.0f;
    // Half the effective heal is threat, as for every heal.
    constexpr float THREAT_PER_HEAL = 0.5f;

    // What a new heal over time does to the caster's running one on the same ally.
    enum class HotMode : uint8
    {
        RollOver,   // its unpaid rest goes into the new one, as an Ignite
        Replace,    // the new one overwrites it, nothing is carried over
    };

    // ---- pure rules ----

    // Alive and hurt.
    constexpr bool NeedsHealing(uint32 health, uint32 maxHealth)
    {
        return health && health < maxHealth;
    }

    // Sorts `allies` by `healthPctOf`, the lowest first (equals keep their order), and drops all past `count`.
    template<typename Ally, typename HealthPctOf>
    void KeepMostInjured(std::vector<Ally>& allies, std::size_t count, HealthPctOf healthPctOf)
    {
        std::stable_sort(allies.begin(), allies.end(),
            [&healthPctOf](Ally const& a, Ally const& b) { return healthPctOf(a) < healthPctOf(b); });
        if (allies.size() > count)
            allies.resize(count);
    }

    // `amount` raised by `bonusPct` percent (an ally buff; a negative one lowers it), then held to `maxHealthPct`
    // percent of the ally's maximum health (0: no cap). Rounded down.
    constexpr uint32 AmountFor(uint32 amount, int32 bonusPct, uint32 maxHealth, int32 maxHealthPct)
    {
        uint64 heal = uint64(amount) * uint64(std::max(100 + bonusPct, 0)) / 100;
        if (maxHealthPct > 0)
            heal = std::min(heal, uint64(maxHealth) * uint64(maxHealthPct) / 100);

        return uint32(std::min<uint64>(heal, 0x7FFFFFFF));  // an aura amount is signed
    }

    // What a running heal over time still owes: its amount for every tick not done yet.
    constexpr uint32 Unpaid(int32 perTick, int32 totalTicks, uint32 ticksDone)
    {
        int32 const left = totalTicks - int32(ticksDone);
        return perTick > 0 && left > 0 ? uint32(std::min<uint64>(uint64(perTick) * uint64(left), 0x7FFFFFFF)) : 0;
    }

    // The amount of each of the `ticks` ticks of a new heal over time that heals for `total`, over a running one that
    // still owes `unpaid` (0: none runs). Rounded down.
    constexpr int32 PerTick(uint32 total, uint32 unpaid, HotMode mode, int32 ticks)
    {
        uint64 const pays = uint64(total) + (mode == HotMode::RollOver ? unpaid : 0);
        return ticks > 0 ? int32(std::min<uint64>(pays / uint64(ticks), 0x7FFFFFFF)) : 0;
    }

    // Whom Pick leaves out besides those it never heals (stage W9). The default leaves out nobody.
    struct Without
    {
        Unit const* unit = nullptr;     // "another ally": this one is not picked
        uint32 aura = 0;                // not one that has this aura of the caster's (another caster's does not count)
    };

    // Whether a unit stays in: it is not the one left out, and lacks the aura if one is asked for.
    constexpr bool StaysIn(bool isLeftOut, bool asksForAura, bool hasAura)
    {
        return !isLeftOut && !(asksForAura && hasAura);
    }

    // ---- the world side (EnchantAllyHeal.cpp) ----

    // The extra percent of the heal `ally` takes, for a buff the enchant put on it. Read once per heal and ally.
    using AllyBonus = int32 (*)(Unit const* caster, Unit const* ally);

    // One "heals up to N allies for X% of the damage" text.
    struct Share
    {
        uint32 heal = 0;                    // the row: mystic_enchants_kit.ally_heal, or ally_hot if `overTime`
        int32 pct = 0;                      // percent of the damage each ally gets
        uint32 allies = 1;                  // how many are healed at most
        float range = RANGE_NEAR_TARGET;    // yards around the center
        bool withCaster = true;             // the player may be one of them
        bool overTime = false;              // HealOverTime instead of Heal
        HotMode hotMode = HotMode::RollOver;
        uint32 fullAllies = 0;              // past this many they share what it would get (0: all get the full share)
        int32 maxHealthPct = 0;             // cap per heal, percent of the ally's maximum health (0: none)
        AllyBonus bonus = nullptr;
    };

    // Whether `caster` may heal `ally` this way: `caster` itself, or a unit it is friendly to and could heal with a
    // normal heal (a player in the group or not, a pet, a guardian, an NPC a player can assist). Not a totem, a
    // critter, a companion pet or a trigger, and not one immune to `healSpellId`. Alive or hurt is not asked.
    bool CanHeal(Unit* caster, Unit* ally, uint32 healSpellId);

    // The at most `count` most injured units CanHeal accepts within `range` of `center` (the enemy or the caster),
    // lowest health percent first. Hurt and alive only, the whole raid, no line of sight. Empty for a dead caster.
    // `without` leaves out one unit, or those with an aura of the caster's.
    std::vector<Unit*> Pick(Unit* caster, WorldObject const* center, float range, uint32 count, uint32 healSpellId,
        bool withCaster = true, Without const& without = {});

    // Heals `ally` for `amount` at once under the hidden row `healSpellId`, after healing-taken modifiers and heal
    // absorbs. Returns the health gained; 0 for a dead unit, a missing row or no amount.
    int32 Heal(Unit* caster, Unit* ally, uint32 healSpellId, uint32 amount);

    // Heals `ally` for `total` over the duration of the row `hotSpellId` (mystic_enchants_kit.ally_hot). `mode` says
    // what becomes of the caster's running one; its next tick keeps its time either way. True if it is on.
    bool HealOverTime(Unit* caster, Unit* ally, uint32 hotSpellId, uint32 total, HotMode mode = HotMode::RollOver);

    // One tick of a running HealOverTime (custom_enchant_ally_heal.cpp).
    void Tick(Unit* caster, Unit* ally, uint32 hotSpellId, int32 amount);

    // Picks around `center` and heals by `share` of `damage`. Returns the allies picked, lowest health first, for an
    // enchant that also gives them something. No search when the share is nothing.
    std::vector<Unit*> HealFromDamage(Unit* caster, WorldObject const* center, uint32 damage, Share const& share);
}

#endif

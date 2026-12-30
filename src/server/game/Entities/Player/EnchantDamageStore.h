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

#ifndef AZEROTHCORE_ENCHANT_DAMAGE_STORE_H
#define AZEROTHCORE_ENCHANT_DAMAGE_STORE_H

// Custom: classless enchants W10, "after N sec it heals back X% of the damage they took" (census-w10/WP1-REPORT.md):
// Haunt's store (EnchantAmpHaunt.h) for damage taken. An aura on an ally adds up the damage its bearer takes in the
// amount of one of its DUMMY effects (base value 0). An enchant registers the aura from its AddSC_ function; the
// UnitScript in custom_enchant_ally_marks.cpp feeds it. The aura's own script pays out when it ends:
//
//     void HandleRemove(AuraEffect const* store, AuraEffectHandleModes mode)      // AfterEffectRemove,
//     {                                                                           // REAL_OR_REAPPLY_MASK
//         Unit* caster = GetCaster();
//         bool const expired = GetTargetApplication()->GetRemoveMode() == AURA_REMOVE_BY_EXPIRE;
//         if (caster && DamageStore::Pays((mode & AURA_EFFECT_HANDLE_REAPPLY) != 0, expired))
//             AllyHeal::HealOverTime(caster, GetTarget(), SPELL_HOT, DamageStore::Share(store->GetAmount(), PCT));
//     }

#include "Define.h"

class Unit;

namespace MysticEnchants::DamageStore
{
    // ---- pure rules ----

    // What counts: damage that got through, from someone else (falling, lava and an own cost do not).
    constexpr bool Counts(bool selfInflicted, uint32 damage)
    {
        return !selfInflicted && damage > 0;
    }

    // Whether the end of the aura pays: when it ran out, and when the caster put it on the same ally again, which
    // starts an empty store. Not on the ally's death, a dispel, or a cast that moved it to another ally.
    constexpr bool Pays(bool reapplied, bool expired)
    {
        return reapplied || expired;
    }

    // `pct` percent of what was stored, rounded down.
    constexpr uint32 Share(int32 stored, int32 pct)
    {
        return stored > 0 && pct > 0 ? uint32(uint64(stored) * uint64(pct) / 100) : 0;
    }

    // ---- the world side (EnchantDamageStore.cpp) ----

    // The aura `spellId` stores in its effect `effIndex`. Call from an AddSC_ function (startup, single thread).
    void Register(uint32 spellId, uint8 effIndex);

    // Every damage dealt, after absorbs (Unit::DealDamage). Returns at once while nothing is registered.
    void OnDamage(Unit const* attacker, Unit* victim, uint32 damage);
}

#endif

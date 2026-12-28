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

#ifndef AZEROTHCORE_ENCHANT_TRAP_DAMAGE_H
#define AZEROTHCORE_ENCHANT_TRAP_DAMAGE_H

// Custom: classless enchants W5, the shared trap damage hook (.agents/plans/classless-fusions/census-w5/
// WP1-REPORT.md "Shared hooks"; CENSUS-W5-D section 3). An enchant registers a Listener from its AddSC_ function; the
// UnitScript in src/server/scripts/Custom/custom_enchant_trap_damage.cpp calls it for the three trap damage paths with
// the hunter (the trap's original caster) as the player, and only for a player who carries the listener's enchant
// aura. The listener checks its own clause (MysticEnchants::IsClauseActive). No spell script, proc row or hunter file
// changes, so a character without a listening enchant sees no change.

#include "Define.h"

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::TrapDamage
{
    // The damage spells (twins count through MysticEnchants::OriginalOf).
    constexpr uint32 SPELL_EXPLOSIVE_TRAP_BLAST = 13812;    // eff0 SCHOOL_DAMAGE, cast by the trap with the hunter as
                                                            // original caster
    constexpr uint32 SPELL_EXPLOSIVE_TRAP_FIRE = 202057;    // the ground fire's per-target tick, cast by the hunter
    constexpr uint32 SPELL_IMMOLATION_TRAP_DOT = 13797;     // eff0 PERIODIC_DAMAGE, the aura's caster is the hunter

    enum class Path : uint8
    {
        None,
        ExplosiveBlast,   // a direct hit
        ExplosiveFire,    // a direct hit per tick (IGNORE_CASTER_MODIFIERS + SUPPRESS_CASTER_PROCS on the spell)
        ImmolationTick,   // a periodic tick (the done bonus is snapshotted when the aura starts)
    };

    // Pure: the trap path of a spell, by its original id.
    constexpr Path Classify(uint32 originalId)
    {
        switch (originalId)
        {
            case SPELL_EXPLOSIVE_TRAP_BLAST: return Path::ExplosiveBlast;
            case SPELL_EXPLOSIVE_TRAP_FIRE: return Path::ExplosiveFire;
            case SPELL_IMMOLATION_TRAP_DOT: return Path::ImmolationTick;
            default: return Path::None;
        }
    }

    constexpr bool IsPeriodic(Path path) { return path == Path::ImmolationTick; }

    struct Listener
    {
        // The enchant's aura (SPELL_<STEM>_AURA). No callback runs for a hunter without it.
        uint32 enchantAura = 0;
        // "Your trap hit this target": once per landed damaging hit or tick, after mitigation
        // (UnitScript::OnSpellDamageTakenFinal for the blast and the ground fire, OnPeriodicDamageFinal for the
        // Immolation Trap tick; damage is the pre-absorb amount).
        void (*onHit)(Player* hunter, Unit* target, SpellInfo const* spellInfo, Path path, uint32 damage, bool crit)
            = nullptr;
        // Per hit or tick, before crit and the target's taken modifiers (UnitScript::ModifySpellDamageTaken for the
        // two direct paths, ModifyPeriodicDamageAurasTick for the Immolation Trap tick), for a live per-hit multiplier:
        // a spell mod would never reach the two DoTs, which snapshot the done bonus when they start.
        void (*modifyDamage)(Player* hunter, Unit* target, SpellInfo const* spellInfo, Path path, uint32& damage)
            = nullptr;
    };

    // Call from an AddSC_ function (startup, single thread). Listeners are never removed.
    void Register(Listener const& listener);

    // The world side, called by the UnitScript. Each returns at once while no listener is registered, for an attacker
    // that is not a player, or for a spell that is no trap damage.
    void OnHit(Unit* target, Unit* attacker, uint32 damage, SpellInfo const* spellInfo, bool crit);
    void ModifyDirectDamage(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo);
    void ModifyTickDamage(Unit* target, Unit* attacker, uint32& damage, SpellInfo const* spellInfo);
}

#endif

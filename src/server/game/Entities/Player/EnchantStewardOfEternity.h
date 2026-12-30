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

#ifndef AZEROTHCORE_ENCHANT_STEWARD_OF_ETERNITY_H
#define AZEROTHCORE_ENCHANT_STEWARD_OF_ETERNITY_H

// Custom: classless enchants W10, Steward of Eternity (Discipline x Arcane Missiles)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_steward_of_eternity.py, the scripts
// src/server/scripts/Custom/custom_enchant_steward_of_eternity.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantStewardOfEternityTest.cpp).
//
// The three heals cost mana by their rows; AfterCast grants Borrowed Time, adds Temporal Distortion and then takes the
// energy. Reaching 0 energy has one notice point, whatever emptied the bar: the player update just before the energy
// regeneration (ReleaseAtZeroEnergy).

#include "Define.h"
#include <algorithm>

class Player;
class Unit;

namespace MysticEnchants::StewardOfEternity
{
    // apps/dbc-tools/lib/mystic_enchants_w10/steward_of_eternity.py
    enum Spells : uint32
    {
        SPELL_STEWARD_OF_ETERNITY_AURA = 228240,    // the slotted enchant; its proc row is Align's Missile Barrage roll
        SPELL_ALIGN                    = 228241,    // taught: counts as Flash Heal
        SPELL_ALIGNED                  = 228242,    // the mark Align leaves
        SPELL_TIME_BIND                = 228243,    // taught: counts as Renew
        SPELL_TIME_BOUND               = 228244,    // the bond: one ally, stores the damage it takes
        SPELL_TIME_BIND_HOT            = 228245,    // what the bond pays
        SPELL_SYNCHRONIZE              = 228246,    // taught: counts as Arcane Missiles
        SPELL_SYNCHRONIZE_HEAL         = 228247,    // one ally's heal of one tick
        SPELL_SYNCHRONIZE_CHARGES      = 228248,
        SPELL_SYNCHRONIZE_RECHARGE     = 228249,
        SPELL_TEMPORAL_DISTORTION      = 228250,
        SPELL_ETERNITY                 = 228251,
        SPELL_ETERNITY_WAVE            = 228252,    // one ally's heal of one wave
        SPELL_BORROWED_TIME_TALENT     = 52795,     // first rank; EFFECT_0 of each rank triggers its buff
        SPELL_MISSILE_BARRAGE_BUFF     = 44401,
        SPELL_ARCANE_POTENCY_R1        = 57529,
        SPELL_ARCANE_POTENCY_R2        = 57531,
        SPELL_ARCANE_MASTERY           = 200085,    // Clearcasting's marker on an Arcane Missiles channel, damage only
        SPELL_EMPOWERED_RENEW_HEAL     = 63544,     // Empowered Renew's instant heal
        SPELL_MAGE_T8_4P               = 64869,     // a chance to keep Missile Barrage
        SPELL_MAGE_T10_2P              = 70752,     // haste after a channel with Missile Barrage
        SPELL_MAGE_T10_2P_HASTE        = 70753,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_HEALS    = 1,    // the three heals: energy, Borrowed Time, Missile Barrage
        CLAUSE_ETERNITY = 2,    // Temporal Distortion and Eternity
    };

    // The numbers, pinned to the tooltips' by test_mystic_enchants_steward_of_eternity.py.
    constexpr int32 ENERGY_ALIGN           = 10;
    constexpr int32 ENERGY_TIME_BIND       = 30;
    constexpr int32 ENERGY_SYNCHRONIZE     = 70;
    constexpr int32 TIME_BIND_STORE_PCT    = 30;
    constexpr float SYNCHRONIZE_RANGE      = 40.0f;
    constexpr uint32 SYNCHRONIZE_FULL      = 5;     // above this many allies the total is shared
    constexpr int32 DISTORTION_REGEN_PCT   = 20;
    constexpr int32 ETERNITY_BASE_MS       = 2000;
    constexpr int32 ETERNITY_MS_PER_STACK  = 600;
    constexpr int32 ETERNITY_PCT_PER_STACK = 25;
    constexpr float ETERNITY_RANGE         = 30.0f;
    constexpr int32 ETERNITY_MANA_PCT      = 5;     // of the missing mana, per wave

    // ---- pure rules ----

    // The energy regeneration left at `stacks` of Temporal Distortion, in percent. The stacks add, so it is 0 at 5 and
    // negative above (ruling 15 B). The engine computes it from the aura; this is the rule the tooltip states.
    constexpr int32 RegenerationPct(uint32 stacks)
    {
        return 100 - int32(stacks) * DISTORTION_REGEN_PCT;
    }

    // What Player::UpdateEnergyRegen writes under Temporal Distortion for a rate of `perSecond`: Player::Regenerate and
    // the client add 10 to it. It may be below -10, which drains the bar.
    constexpr float EnergyRegenModifier(float perSecond)
    {
        return perSecond - 10.0f;
    }

    // The stacks one cast adds: 2 for Align on the Time-bound ally, none while Eternity runs.
    constexpr uint32 StacksFor(bool isAlign, bool onTimeBoundAlly, bool eternityUp)
    {
        if (eternityUp)
            return 0;

        return isAlign && onTimeBoundAlly ? 2 : 1;
    }

    // Whether Eternity is released: the bar is at 0, whatever emptied it, with at least one stack, and none runs.
    constexpr bool Releases(uint32 energy, uint32 stacks, bool alive, bool eternityUp)
    {
        return !energy && stacks && alive && !eternityUp;
    }

    constexpr int32 EternityMs(uint32 stacks)
    {
        return ETERNITY_BASE_MS + int32(stacks) * ETERNITY_MS_PER_STACK;
    }

    // How much more Eternity's waves heal, in percent.
    constexpr int32 EternityBonusPct(uint32 stacks)
    {
        return int32(stacks) * ETERNITY_PCT_PER_STACK;
    }

    constexpr uint32 ManaPerWave(uint32 mana, uint32 maxMana)
    {
        return mana < maxMana ? uint32(uint64(maxMana - mana) * uint32(ETERNITY_MANA_PCT) / 100) : 0;
    }

    // The percent of its full heal each of `allies` gets from one tick of Synchronize or one wave of Eternity.
    constexpr int32 SharePct(uint32 allies)
    {
        return allies > SYNCHRONIZE_FULL ? int32(100 * SYNCHRONIZE_FULL / allies) : 100;
    }

    // The percent of its potency one wave of Eternity heals each of the `allies` it heals.
    constexpr int32 WavePct(int32 bonusPct, uint32 allies)
    {
        return (100 + bonusPct) * SharePct(allies) / 100;
    }

    // `heal` times `pct` percent; 0 is a carrier that was not passed.
    constexpr int32 ScaleHeal(int32 heal, int32 pct)
    {
        return pct ? int32(int64(heal) * pct / 100) : heal;
    }

    // The healing power part of the payout with Renew's healing-taken modifiers (Grace among them) and without those of
    // the heal over time's own row, which its ticks add. Only this part gets them, never the share of the damage.
    constexpr uint32 AsRenew(uint32 part, uint32 takenAsRenew, uint32 takenAsHot)
    {
        return takenAsHot ? uint32(std::min<uint64>(uint64(part) * takenAsRenew / takenAsHot, 0x3FFFFFFF)) : 0;
    }

    // Empowered Renew: `pct` percent of the payout's whole healing power part at once, none of the share of the damage.
    constexpr int32 InstantHeal(uint32 healingPart, int32 pct)
    {
        return pct > 0 ? int32(std::min<uint64>(uint64(healingPart) * uint32(pct) / 100, 0x3FFFFFFF)) : 0;
    }

    // ---- the world side (EnchantStewardOfEternity.cpp) ----

    // The enchant is on: its player regenerates energy with haste (Rogue::IsEnergyUser).
    bool IsSteward(Unit const* unit);

    // What each of the three heals does after its cast: Borrowed Time, the stacks, then the energy.
    void AfterHeal(Player* player, uint32 spellId, Unit const* target, int32 energyCost);

    // Called just before the energy regeneration of each player update.
    void ReleaseAtZeroEnergy(Player* player);

    // One tick of Synchronize.
    void Synchronize(Player* player);

    // One wave of Eternity, healing `bonusPct` percent more. More than 5 injured allies share the total.
    void EternityWave(Player* player, int32 bonusPct);

    // Time-bind on `ally`: the running bond ends and pays, then the new one begins.
    void Bind(Player* player, Unit* ally);
    // The bond ended with `store` in it (EnchantDamageStore.h): heals `ally` over time.
    void PayBond(Unit* caster, Unit* ally, int32 store);

    // Aligned and Time-bound go from all allies, and the bond pays nothing: the player died or logs out.
    void ClearMarks(Unit* unit);
    // The enchant is gone: everything of it goes, on allies too.
    void Clear(Unit* unit);
}

#endif

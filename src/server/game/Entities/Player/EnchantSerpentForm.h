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

#ifndef AZEROTHCORE_ENCHANT_SERPENT_FORM_H
#define AZEROTHCORE_ENCHANT_SERPENT_FORM_H

// Custom: classless enchants W11, Serpent Form (Cat x Assassination)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_serpent_form.py, the scripts
// src/server/scripts/Custom/custom_enchant_serpent_form.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantSerpentFormTest.cpp).

#include "Define.h"
#include <algorithm>

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::SerpentForm
{
    // apps/dbc-tools/lib/mystic_enchants_w11/serpent_form.py
    enum Spells : uint32
    {
        SPELL_SERPENT_FORM_AURA = 228260,
        SPELL_SERPENT_FORM      = 228261,   // the form: Cat Form with another look (EnchantFormGate.h)
        SPELL_POISONOUS_STRIKE      = 228262,   // the hit a landed auto attack adds; counts as Instant Poison
        SPELL_SERPENT_STRIKE        = 228263,   // counts as Shred
        SPELL_PUNCTURE              = 228264,   // counts as Rake
        SPELL_SERPENT_VENOM         = 228265,   // counts as Rip
        SPELL_VENOMOUS_FURY         = 228266,   // counts as Ferocious Bite
        SPELL_VENOMOUS_FURY_SPLASH  = 228267,   // its hit on each of the others in front
        SPELL_VENOMOUS_FURY_BURST   = 228268,   // what the target's Deadly Poison had left
    };

    // The druid kit's Physical-only bonuses that a twin takes as its original does. The auras themselves name the
    // Physical school, so the stock readers skip the four.
    enum DruidBonusSpells : uint32
    {
        SPELL_SAVAGE_ROAR_BONUS = 62071,    // EFFECT_0: +% damage, on the druid while Savage Roar 52610 is up
        SPELL_NATURALIST_R1     = 17072,    // EFFECT_1: +% damage (no talent teaches the two ranks any more)
        SPELL_NATURALIST_R2     = 17073,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_FORM = 1,    // the form, its poisons and its four abilities
    };

    // Venomous Fury. The percentages are [start] values, the radius a default.
    constexpr float SPLASH_PCT = 50.0f;
    constexpr float BURST_PCT = 100.0f;
    constexpr uint32 SPLASH_TARGETS = 5;
    constexpr float SPLASH_RADIUS = 8.0f;

    // ---- pure rules ----

    // One of the four abilities of the form (what raises the originals' Physical damage counts for them).
    constexpr bool IsSerpentAbility(uint32 spellId)
    {
        return spellId >= SPELL_SERPENT_STRIKE && spellId <= SPELL_VENOMOUS_FURY;
    }

    // The hits whose crits take the druid's Physical crit damage: the four, and the splash, which rolls its own crit.
    // Not the burst (it cannot crit) and not Poisonous Strikes (a poison).
    constexpr bool TakesCritDamageBonus(uint32 spellId)
    {
        return IsSerpentAbility(spellId) || spellId == SPELL_VENOMOUS_FURY_SPLASH;
    }

    // The two done bonuses, each its own factor, as the stock aura type multiplies them.
    constexpr float PhysicalDone(int32 savageRoarPct, int32 naturalistPct)
    {
        return (1.0f + savageRoarPct / 100.0f) * (1.0f + naturalistPct / 100.0f);
    }

    // The others in front that Venomous Fury hits, of `found`.
    constexpr uint32 SplashCount(uint32 found)
    {
        return std::min(found, SPLASH_TARGETS);
    }

    // The part of a Venomous Fury hit that is the same for every target: the hit after the caster's and the main
    // target's modifiers, without the main target's own two factors. 0 when either is not positive (no damage taken).
    constexpr float NeutralHit(int32 hit, float mainTaken, float mainDone)
    {
        return hit > 0 && mainTaken > 0.0f && mainDone > 0.0f ? float(hit) / mainTaken / mainDone : 0.0f;
    }

    // The hit on another target before its taken modifiers: SPLASH_PCT of the neutral hit, times the caster's bonuses
    // against this target.
    constexpr int32 SplashValue(float neutralHit, float targetDone)
    {
        return neutralHit > 0.0f && targetDone > 0.0f ? int32(neutralHit * SPLASH_PCT / 100.0f * targetDone) : 0;
    }

    // The burst from what the poison still had to deal, before the target's taken modifiers.
    constexpr int32 BurstValue(int32 leftover)
    {
        return leftover > 0 ? int32(double(leftover) * BURST_PCT / 100.0) : 0;
    }

    // ---- the world side (EnchantSerpentForm.cpp) ----

    // The clause is usable: the form can be entered and its gate is open.
    bool IsFormActive(Player const* player);

    // The clause is usable and the player is in Serpent Form now.
    bool StrikesNow(Unit const* unit);

    // Savage Roar and Naturalist for the four abilities, hits and ticks; 1 for every other spell. A factor of
    // Druid::GetFeralDamageDoneMultiplier, so TargetDoneMultiplier holds it too: divided out of a Venomous Fury hit and
    // put back once on each splash target.
    float PhysicalDoneMultiplier(Player const* player, SpellInfo const* spellInfo);

    // Predatory Instincts for the crits of TakesCritDamageBonus; 0 for every other spell. Its amount is 0 outside Cat
    // Form (spell_dru_predatory_instincts). Called at both places a crit is sized: Unit::CalculateSpellDamageTaken
    // (direct hits) and Unit::SpellCriticalDamageBonus (ticks).
    float CritDamageBonusPct(Unit const* caster, SpellInfo const* spellInfo);

    // NeutralHit of a Venomous Fury hit on `target` (after done and taken bonuses, before the crit).
    float NeutralHitOn(Player* player, Unit* target, SpellInfo const* spellInfo, int32 hit);

    // The splash (228267) on `victim`: the passed value times the victim's taken modifiers, once, read as the bite.
    int32 SplashHit(Unit* caster, Unit* victim, SpellInfo const* furyInfo, int32 passed);

    // The burst (228268) on `victim`: the passed value times the victim's taken modifiers and the rogue's health clause
    // (Executioner), each once, both read as Deadly Poison.
    int32 BurstHit(Unit* caster, Unit* victim, SpellInfo const* poisonInfo, int32 passed);

    // The caster's damage bonuses that a target's share of a hit needs (Feral Aggression, Shredded Defense, Savage
    // Roar). 1 for a player the druid talents do not reach, as in Druid::ApplyDoneDamagePctMods.
    float TargetDoneMultiplier(Player const* player, Unit const* target, SpellInfo const* spellInfo);

    // A landed Venomous Fury on `target`: ends the player's own Deadly Poison there and deals what it had left.
    void BurstDeadlyPoison(Player* player, Unit* target);

    // A landed Venomous Fury on `target`: the share of `neutralHit` on up to SPLASH_TARGETS other enemies in front of
    // the player, the nearest first.
    void Splash(Player* player, Unit* target, SpellInfo const* spellInfo, float neutralHit);
}

#endif

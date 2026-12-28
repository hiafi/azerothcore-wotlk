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

#ifndef AZEROTHCORE_ENCHANT_TEMPLAR_OF_FLAME_H
#define AZEROTHCORE_ENCHANT_TEMPLAR_OF_FLAME_H

// Custom: classless enchants W6, Templar of Flame (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 6, Templar of Flame). The spells are apps/dbc-tools/source/world/mystic_enchants_templar_of_flame.py,
// the scripts src/server/scripts/Custom/custom_enchant_templar_of_flame.cpp. The pure rules take plain values, so they
// are unit tested without the world (src/test/server/game/Entities/EnchantTemplarOfFlameTest.cpp).

#include "Define.h"
#include <vector>

class Player;
class Unit;
enum SpellCastResult : uint8;

namespace MysticEnchants::TemplarOfFlame
{
    // apps/dbc-tools/lib/mystic_enchants_w6/templar_of_flame.py
    enum Spells : uint32
    {
        SPELL_TEMPLAR_OF_FLAME_AURA = 227350,
        // The seventh seal type, Paladin::SealType::Fervor (W6 WP1; census-w6/WP1-REPORT.md "Shared pieces"). The
        // paladin seal tables in PaladinMechanics.cpp and Blade of Justice's echo table name these ids, so each must
        // stay a real spell row (spell_pal_seal_aura::Validate checks both passives of every type).
        SPELL_SEAL_OF_FERVOR                = 227351,   // the taught seal (counts as Seal of Righteousness 21084)
        SPELL_SEAL_OF_FERVOR_HIT            = 227352,   // its passive, auto-attack form (P bit)
        SPELL_SEAL_OF_FERVOR_HIT_NORMALIZED = 227353,   // its passive, ability form (P bit)
        SPELL_PRIMED_FERVOR                 = 227354,   // "Primed: Fervor" (spell_group 1211, one Primed at a time)
        SPELL_UNLEASH_FERVOR                = 227355,   // Judgement of Fervor, the direct Fire unleash (U bit)
        SPELL_UNLEASH_FERVOR_AOE            = 227356,   // Deliverance of Fervor, per target (U bit)
        SPELL_FERVOR_BURN                   = 227357,   // the burn over 3 s, cast with each unleash (U bit)
        SPELL_FERVOR_ECHO                   = 227358,   // Blade of Justice's echo while Seal of Fervor is up (P bit)

        SPELL_FLAMESTRIKE                   = 2120,     // Mage; its persistent area aura marks who stands in it
    };

    // The clauses, in the order of apps/dbc-tools/lib/mystic_enchants_w6/templar_of_flame.py ENCHANTS.
    enum Clauses : uint8
    {
        CLAUSE_SEAL   = 1,  // Seal of Fervor (needs Seal of Righteousness; Judgement or Deliverance)
        CLAUSE_SPREAD = 2,  // the burn spreads through Flamestrikes (also needs Flamestrike)
    };

    // The spread: enemies within 8 yd of a burned target that stands in your Flamestrike (MELEE-MAPPING batch 6).
    constexpr float SPREAD_RADIUS = 8.0f;

    // Deliverance's share of a Judgement unleash, per target: the stock ratio Deliverance of Righteousness 201075 to
    // Judgement of Righteousness 201069 (30 / 81.2175; default 3). The direct unleashes have one id each, so their own
    // potency carries it; the burn has one id for both and applies it in its script.
    constexpr float STOCK_UNLEASH_POTENCY = 81.2175f;
    constexpr float STOCK_UNLEASH_AOE_POTENCY = 30.0f;
    constexpr float DELIVERANCE_BURN_RATIO = STOCK_UNLEASH_AOE_POTENCY / STOCK_UNLEASH_POTENCY;

    // The burn's multiplier: the unleash's own (stacks x 10%, Sanctified Seals: Paladin::GetUnleashMultiplier), and
    // Deliverance's share when Deliverance unleashed it.
    constexpr float BurnMultiplier(float unleashMultiplier, bool deliverance)
    {
        return deliverance ? unleashMultiplier * DELIVERANCE_BURN_RATIO : unleashMultiplier;
    }

    // Whether the burn spreads from a burned target: it stands in the caster's own Flamestrike.
    constexpr bool SpreadsFrom(bool alive, bool inOwnFlamestrike)
    {
        return alive && inOwnFlamestrike;
    }

    // Whether a unit near a spreading target takes the burn: a living enemy within 8 yd standing in any Flamestrike
    // (any caster's) that this unleash has not burned yet.
    constexpr bool TakesSpread(bool alive, bool enemy, bool inAnyFlamestrike, bool alreadyBurned, float distance)
    {
        return alive && enemy && inAnyFlamestrike && !alreadyBurned && distance <= SPREAD_RADIUS;
    }

    // Seal of Fervor is cast only while clause 1 is usable (spell_custom_templar_of_flame_seal).
    SpellCastResult CheckSealCast(Unit const* caster);

    // The enchant's removal: Seal of Fervor and Primed: Fervor do not outlive it.
    void Clear(Unit* target);

    // Called by spell_pal_judgement_dispatch (spell_paladin_seals.cpp) once per Judgement or Deliverance that
    // consumed a Primed: Fervor, after the unleash and the burn were cast on every living target hit (`targets`;
    // `mainTarget` is the explicit target if it is among them, else the first, or null). Templar of Flame's spread
    // goes here (W6 WP2); it checks its own clause (MysticEnchants::IsClauseActive).
    void OnFervorUnleashed(Player* player, std::vector<Unit*> const& targets, Unit* mainTarget, uint8 stacks,
        bool aoe);
}

#endif

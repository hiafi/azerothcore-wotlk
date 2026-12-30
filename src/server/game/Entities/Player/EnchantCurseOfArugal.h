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

#ifndef AZEROTHCORE_ENCHANT_CURSE_OF_ARUGAL_H
#define AZEROTHCORE_ENCHANT_CURSE_OF_ARUGAL_H

// Custom: classless enchants W11, Curse of Arugal (Cat x Shadow priest)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_curse_of_arugal.py, the scripts
// src/server/scripts/Custom/custom_enchant_curse_of_arugal.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantCurseOfArugalTest.cpp).

#include "Define.h"
#include "ObjectGuid.h"
#include <algorithm>
#include <optional>

class Player;
class Unit;

namespace MysticEnchants::CurseOfArugal
{
    // apps/dbc-tools/lib/mystic_enchants_w11/curse_of_arugal.py
    enum Spells : uint32
    {
        SPELL_CURSE_OF_ARUGAL_AURA = 228280,
        SPELL_WORGEN_FORM          = 228281,   // the form: Cat Form with another look (EnchantFormGate.h)
        SPELL_WORGEN_SPELLS        = 228282,   // on only in the form: the priest spells can be cast in it (aura 275)
        SPELL_WORGEN_SHADOW        = 228283,   // on only in the form, with Shadowform known: +5% Shadow damage
        SPELL_GOLDRINNS_GUILE      = 228284,   // the next Mind Blast or Vampiric Touch: instant and free

        SPELL_SHADOWFORM           = 15473,
        SPELL_MIND_BLAST           = 8092,
        SPELL_VAMPIRIC_TOUCH       = 34914,
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_FORM       = 1,  // Worgen Form and the priest spells in it
        CLAUSE_SHADOWFORM = 2,  // Shadowform's Shadow damage in the form
        CLAUSE_GUILE      = 3,  // Goldrinn's Guile
    };

    constexpr uint32 GUILE_CHANCE_PER_POINT = 20;
    constexpr int32 GUILE_DAMAGE_PCT = 50;                  // [start]
    constexpr uint8 GUILE_COMBO_POINTS = 2;
    constexpr uint8 MAX_COMBO_POINTS = 5;

    // ---- pure rules ----

    // Whether this hit is a finisher landing: an enemy it hit, or the caster for a finisher that is a buff (Savage
    // Roar). The side effect of an attack on its own caster is not, and neither is a finisher reflected onto it.
    constexpr bool IsFinisherHit(bool hitsCaster, bool positiveSpell)
    {
        return !hitsCaster || positiveSpell;
    }

    // Goldrinn's Guile's chance for the points a finisher spends, before Proc Chance. 0 without points.
    constexpr float GuileChancePct(uint8 points)
    {
        return float(GUILE_CHANCE_PER_POINT * std::min(points, MAX_COMBO_POINTS));
    }

    // Whether a cast that starts now is Guile's: pressed by a player who has the buff. Asked once, at the cast's start.
    constexpr bool IsGuileCast(bool player, bool triggered, bool hasGuile)
    {
        return player && !triggered && hasGuile;
    }

    // The direct hit, or one tick, of a Guile cast.
    constexpr int32 GuileDamage(int32 amount, bool empowered)
    {
        return empowered && amount > 0 ? int32(int64(amount) * (100 + GUILE_DAMAGE_PCT) / 100) : amount;
    }

    // Whether a Vampiric Touch keeps the bonus when its ticks are calculated: the cast landing now decides, and any
    // later calculation without a cast keeps what that one decided.
    constexpr bool IsApplicationEmpowered(std::optional<bool> landing, bool before)
    {
        return landing.value_or(before);
    }

    // A Vampiric Touch whose hit is being applied: whose it is, and whether it is a Guile cast.
    struct Landing
    {
        ObjectGuid caster;
        bool empowered = false;

        // Empty when none of `unit`'s is landing.
        [[nodiscard]] std::optional<bool> Of(ObjectGuid unit) const
        {
            return unit && unit == caster ? std::optional<bool>(empowered) : std::nullopt;
        }
    };

    // ---- the world side (EnchantCurseOfArugal.cpp) ----

    // In Worgen Form itself, not in any cat form.
    bool InWorgenForm(Unit const* unit);

    // The gate of SPELL_WORGEN_SHADOW: both clauses usable, and Shadowform itself, which gives the same, not up.
    bool GivesShadowDamage(Player const* player);

    // Spell::_handle_finish_phase: a finisher landed and its combo points are about to be spent, once per cast.
    void OnFinisherLanded(Unit* caster);

    // A Guile cast hit `target`.
    void AwardGuilePoints(Player* player, Unit* target);

    // Around the hit of every Vampiric Touch, so the damage over time it applies or refreshes knows its own cast.
    void EnterLanding(ObjectGuid caster, bool empowered);
    void LeaveLanding();
    Landing const& CurrentLanding();

    // The enchant went off: the buff goes with it.
    void Clear(Unit* unit);
}

#endif

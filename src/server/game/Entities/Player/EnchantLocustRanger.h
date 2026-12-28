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

#ifndef AZEROTHCORE_ENCHANT_LOCUST_RANGER_H
#define AZEROTHCORE_ENCHANT_LOCUST_RANGER_H

// Custom: classless enchants W5, Locust Ranger (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 5, Locust Ranger; decision 7 A: Locust Shot alone, no Toxic Surge). The spells are
// apps/dbc-tools/source/world/mystic_enchants_locust_ranger.py, the scripts
// src/server/scripts/Custom/custom_enchant_locust_ranger.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantLocustRangerTest.cpp).
//
// Clause 1 teaches Locust Shot, a hunter shot on its own class bit d1 b2 (never Steady Shot's d2 b29, which fires
// Cobra Strikes, Wild Quiver, Master Marksman, Piercing Shots and takes Cobra Shot's cast cut). The Steady Shot talents
// that fit are copied by clause 1's hidden aura 227272: three spell modifiers on d1 b2 whose amounts are the player's
// own ranks of the COPY_* tables below. Clause 2: a Locust Shot hit on a target with the caster's Serpent Sting cuts
// Chimera Shot's cooldown by 2 sec (a spell cooldown: Chimera Shot has no category).

#include "Define.h"
#include <array>
#include <cstddef>

class Player;
class Unit;

namespace MysticEnchants::LocustRanger
{
    // apps/dbc-tools/lib/mystic_enchants_w5/locust_ranger.py
    enum Spells : uint32
    {
        SPELL_LOCUST_RANGER_AURA    = 227270,
        SPELL_LOCUST_SHOT           = 227271,   // taught: the Nature shot
        SPELL_LOCUST_SHOT_TALENTS   = 227272,   // clause 1's hidden aura: the copied Steady Shot talents
        SPELL_CHIMERA_SHOT          = 53209,
        SPELL_SERPENT_STING         = 1978,     // found on the target by id (spell_hunter_marksmanship.cpp Chimera)
    };

    // Clause 1 Locust Shot (needs Chimera Shot), clause 2 the Chimera Shot cut (Chimera Shot and Serpent Sting).
    constexpr uint8 CLAUSE_LOCUST_SHOT = 1;
    constexpr uint8 CLAUSE_CHIMERA_CUT = 2;

    // The spec's numbers [start], as the tooltips show them.
    constexpr int32 WEAPON_PCT = 120;
    constexpr uint32 COOLDOWN_MS = 8000;
    constexpr uint32 CHIMERA_CUT_MS = 2000;

    // Locust Shot's class bit, family 9 d1 b2 (source/classes/hunter/_masks.py LOCUST_SHOT).
    constexpr uint32 SPELLFAMILY_HUNTER_ID = 9;
    constexpr uint32 LOCUST_SHOT_FLAG_1 = 0x4;

    // One copied Steady Shot talent: its rank spells (one held at a time) and the effect whose amount is copied.
    struct CopiedTalent
    {
        std::array<uint32, 3> ranks;
        uint8 effect;
    };

    // 227272 EFFECT_0, SPELLMOD_DAMAGE (percent): Precise Shots (MM) effect 1, Ferocious Inspiration (BM) effect 3
    // (its Arcane Shot and Steady Shot damage).
    constexpr std::array<CopiedTalent, 2> COPY_DAMAGE = {{
        { { 19454, 19455, 19456 }, 0 },
        { { 34455, 34459, 34460 }, 2 },
    }};
    // 227272 EFFECT_1, SPELLMOD_CRITICAL_CHANCE (flat): Survival Instincts (SV) effect 2, the shot crit.
    constexpr std::array<CopiedTalent, 1> COPY_CRIT = {{
        { { 34494, 34496, 202091 }, 1 },
    }};
    // 227272 EFFECT_2, SPELLMOD_NOT_LOSE_CASTING_TIME (percent): Focused Aim (MM) effect 1, the pushback.
    constexpr std::array<CopiedTalent, 1> COPY_PUSHBACK = {{
        { { 53620, 53621, 53622 }, 0 },
    }};

    // Not copied (each reads Steady Shot's d2 b29, by spell_proc row, by spell id or by its own charges):
    // Cobra Strikes, Wild Quiver, Master Marksman, Piercing Shots, Cobra Shot (its damage and its cast cut: it
    // transforms Steady Shot), Precise Shots' capstone buff 201946 and Efficiency's buff 201945 (charges Steady Shot
    // spends), Serpent's Swiftness (Steady Shot's Nature add-on and Kill Command cut, by id), Focused Aim's capstone
    // (Steady Shot crits cut Aimed Shot, by id), Thrill of the Hunt and Hunting Party. Mortal Shots, Ranged Weapon
    // Specialization and Sniper Training reach Locust Shot through HUNTER_SHOTS (W5 WP1), not through a copy.

    // ---- pure rules ----

    constexpr bool IsLocustShot(uint32 spellId)
    {
        return spellId == SPELL_LOCUST_SHOT;
    }

    // Which COPY_* table feeds an effect of 227272 (0 damage, 1 crit, 2 pushback); the count of entries, 0 for none.
    constexpr std::size_t CopiedTalentCount(uint8 effect)
    {
        return effect == 0 ? COPY_DAMAGE.size() : effect == 1 ? COPY_CRIT.size() : effect == 2 ? COPY_PUSHBACK.size()
            : 0;
    }

    // Whether a rank spell is one of the copied talents (any table).
    constexpr bool IsCopiedRank(uint32 spellId)
    {
        auto const in = [spellId](auto const& table)
        {
            for (CopiedTalent const& talent : table)
                for (uint32 rank : talent.ranks)
                    if (rank == spellId)
                        return true;
            return false;
        };
        return in(COPY_DAMAGE) || in(COPY_CRIT) || in(COPY_PUSHBACK);
    }

    // The cooldown a Locust Shot hit takes off Chimera Shot: 2 sec while clause 2 is active and the target carries the
    // caster's Serpent Sting, else nothing.
    constexpr uint32 ChimeraCutMs(bool clauseActive, bool targetHasOwnSting)
    {
        return clauseActive && targetHasOwnSting ? CHIMERA_CUT_MS : 0;
    }

    // ---- the world side (EnchantLocustRanger.cpp) ----

    // Clause 1 is active for the unit (the Locust Shot cast gate).
    bool LocustShotActive(Unit const* unit);

    // The amount of 227272's effect `effect` for this unit: the sum of the copied talents' live rank amounts it holds.
    int32 CopiedAmount(Unit const* unit, uint8 effect);

    // Recomputes 227272's three amounts (a respec since the aura went on). Called at each Locust Shot cast.
    void RefreshCopies(Unit* unit);

    // A Locust Shot hit landed on `target` (before its damage): the Chimera Shot cut, clause 2.
    void OnLocustShotHit(Player* player, Unit* target);
}

#endif

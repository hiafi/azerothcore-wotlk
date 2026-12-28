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

#ifndef AZEROTHCORE_ENCHANT_DARK_RANGER_H
#define AZEROTHCORE_ENCHANT_DARK_RANGER_H

// Custom: classless enchants W5, Dark Ranger (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 5, Dark Ranger). The spells are apps/dbc-tools/source/world/mystic_enchants_dark_ranger.py, the
// scripts src/server/scripts/Custom/custom_enchant_dark_ranger.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantDarkRangerTest.cpp).

#include "Define.h"
#include "Generated/HunterData.h"

class Player;
class Spell;
class SpellInfo;
class Unit;
enum SpellCastResult : uint8;

namespace MysticEnchants::DarkRanger
{
    // apps/dbc-tools/lib/mystic_enchants_w5/dark_ranger.py
    enum Spells : uint32
    {
        SPELL_DARK_RANGER_AURA  = 227250,   // the slotted enchant
        SPELL_SHADOW_ARROW      = 227251,   // taught: counts as Corruption
        SPELL_BLOOD_ARROW       = 227252,   // taught: counts as Drain Life
        SPELL_SHADOW_ARTILLERY  = 227253,   // taught: spends 3 Shadow Shells
        SPELL_SHADOW_SHELLS     = 227254,   // the stacks, up to 3

        SPELL_CORRUPTION        = 172,
        SPELL_DRAIN_LIFE        = 689,
        SPELL_EXPLOSIVE_SHOT    = 53301,    // first rank; outside HUNTER_SHOTS, but grants a Shell (ruling B)
        SPELL_SERPENT_STING     = 1978,     // first rank; as Explosive Shot
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_SHADOW_ARROW = 1,    // Shadow Arrow (needs Corruption)
        CLAUSE_BLOOD_ARROW  = 2,    // Blood Arrow (needs Drain Life)
        CLAUSE_ARTILLERY    = 3,    // Shadow Shells and Shadow Artillery (needs Corruption or Drain Life)
    };

    constexpr uint8 SHELLS_NEEDED = 3;              // in the data too: 227254 CumulativeAura
    constexpr int32 FALLOFF_PCT_PER_ENEMY = 25;     // each enemy past the first adds 25% to the divisor
    constexpr int32 MANA_RESTORE_PCT = 35;          // of base mana
    constexpr uint32 SPELLFAMILY_HUNTER_ID = 9;     // SPELLFAMILY_HUNTER (SharedDefines.h), for the pure test below

    // ---- pure rules ----

    // The clause a taught spell needs to be cast (0: not one of this enchant's taught spells).
    constexpr uint8 ClauseOfTaught(uint32 spellId)
    {
        switch (spellId)
        {
            case SPELL_SHADOW_ARROW:
                return CLAUSE_SHADOW_ARROW;
            case SPELL_BLOOD_ARROW:
                return CLAUSE_BLOOD_ARROW;
            case SPELL_SHADOW_ARTILLERY:
                return CLAUSE_ARTILLERY;
            default:
                return 0;
        }
    }

    // A hunter shot: the hunter family with a HUNTER_SHOTS bit (the masks dbc-tools writes from _masks.HUNTER_SHOTS,
    // as HunterMechanics' own IsHunterShot reads them), so every shot WP1 adds counts once it is in that mask. Auto
    // Shot is not one (it is outside HUNTER_SHOTS).
    constexpr bool IsHunterShot(uint32 family, uint32 flags0, uint32 flags1, uint32 flags2)
    {
        return family == SPELLFAMILY_HUNTER_ID && ((flags0 & HunterData::HUNTER_SHOTS_MASK_0) ||
            (flags1 & HunterData::HUNTER_SHOTS_MASK_1) || (flags2 & HunterData::HUNTER_SHOTS_MASK_2));
    }

    // Whether a cast grants a Shadow Shell: a hunter shot, Explosive Shot or Serpent Sting (`originalId`: the first
    // rank through OriginalOf, so every rank and twin counts) or either arrow (`spellId`), never a triggered cast (a
    // Wild Quiver shot, a ricochet, a spread Serpent Sting). Volley and Glaive Toss do not.
    constexpr bool GrantsShell(bool hunterShot, uint32 spellId, uint32 originalId, bool triggered)
    {
        return !triggered && (hunterShot || originalId == SPELL_EXPLOSIVE_SHOT || originalId == SPELL_SERPENT_STING ||
            spellId == SPELL_SHADOW_ARROW || spellId == SPELL_BLOOD_ARROW);
    }

    // Whether Shadow Artillery may be launched at `shells` stacks.
    constexpr bool CanLaunch(uint8 shells)
    {
        return shells >= SHELLS_NEEDED;
    }

    // Each enemy's share of Shadow Artillery, percent times 100 (10000 = all of it): 1 / (1 + 25% per enemy past the
    // first). 1 enemy 100%, 2 80%, 3 66.67%, 5 50%, 10 30.77%; the sum over all enemies still grows with each one.
    // 0 enemies count as 1.
    constexpr int32 FalloffBasisPoints(uint32 enemies)
    {
        uint32 const extra = enemies > 1 ? enemies - 1 : 0;
        return int32(1000000 / (100 + FALLOFF_PCT_PER_ENEMY * int64(extra)));
    }

    // A hit or a DoT tick of Shadow Artillery on one of `enemies` targets.
    constexpr int32 FalloffAmount(int32 amount, uint32 enemies)
    {
        return amount <= 0 ? 0 : int32(int64(amount) * FalloffBasisPoints(enemies) / 10000);
    }

    // The mana Shadow Artillery restores: 35% of base mana.
    constexpr uint32 ManaRestore(uint32 baseMana)
    {
        return uint32(uint64(baseMana) * MANA_RESTORE_PCT / 100);
    }

    // ---- the world side (EnchantDarkRanger.cpp) ----

    // A taught spell may be cast: its clause is usable and a bow, gun, crossbow or wand that fits it is in the ranged
    // slot (EquippedItemClass alone lets an aura spell through without one). Artillery also needs 3 Shells.
    SpellCastResult CheckTaughtCast(Unit* caster, SpellInfo const* spellInfo);

    // A spell the player cast (PlayerScript OnPlayerSpellCast): a hunter shot, Explosive Shot, Serpent Sting or an
    // arrow grants a Shadow Shell (clause 3).
    void OnSpellCast(Player* player, Spell const* spell);

    // Shadow Artillery was cast: the Shells are spent and 35% of base mana comes back.
    void OnArtilleryCast(Unit* caster);

    // The enchant came off: the Shells go.
    void Clear(Unit* unit);
}

#endif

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

#ifndef AZEROTHCORE_ENCHANT_SPELL_SHREDDER_H
#define AZEROTHCORE_ENCHANT_SPELL_SHREDDER_H

// Custom: classless enchants W6, Spell Shredder (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md
// section 4 batch 6, Spell Shredder). The spells are apps/dbc-tools/source/world/mystic_enchants_spell_shredder.py, the
// scripts src/server/scripts/Custom/custom_enchant_spell_shredder.cpp. The pure rules take plain values, so they are
// unit tested without the world (src/test/server/game/Entities/EnchantSpellShredderTest.cpp).
//
// A Fireball, Frostbolt or Lightning Bolt cast (OriginalOf: Water Bolt and Energy Bolt count) gives the Shredder of
// its element for 20 sec; all three can be up. A landed Mortal Strike adds one magic hit per Shredder up
// (MysticEnchants::StrikeHit, the crit copied from Mortal Strike). Triggered casts give none.

#include "Define.h"

#include <array>

class Player;
class Unit;

namespace MysticEnchants::SpellShredder
{
    // apps/dbc-tools/lib/mystic_enchants_w6/spell_shredder.py
    enum Spells : uint32
    {
        SPELL_SPELL_SHREDDER_AURA   = 227430,   // the slotted enchant; its CAST-phase proc row grants the Shredders
        SPELL_FIRE_SHREDDER         = 227431,   // the buffs, 20 sec
        SPELL_FROST_SHREDDER        = 227432,
        SPELL_NATURE_SHREDDER       = 227433,
        SPELL_FIRE_SHRED            = 227434,   // Mortal Strike's hits (StrikeHit helpers)
        SPELL_FROST_SHRED           = 227435,
        SPELL_NATURE_SHRED          = 227436,

        SPELL_FIREBALL              = 133,
        SPELL_FROSTBOLT             = 116,
        SPELL_LIGHTNING_BOLT        = 403,
        SPELL_MORTAL_STRIKE         = 12294,
    };

    // 1-based, the order of the definitions.
    enum Clauses : uint8
    {
        CLAUSE_SHREDDER = 1,        // the Shredders and the Mortal Strike hits (needs Mortal Strike and a bolt)
    };

    enum class Element : uint8
    {
        None,
        Fire,
        Frost,
        Nature,
    };

    constexpr std::array<Element, 3> ELEMENTS = { Element::Fire, Element::Frost, Element::Nature };

    // ---- pure rules ----

    // The element a cast grants: `originalId` is the cast's first rank through OriginalOf (a twin counts as its bolt).
    // A triggered cast (a Lightning Overload copy) grants none.
    constexpr Element ElementOf(uint32 originalId, bool triggered)
    {
        if (triggered)
            return Element::None;

        switch (originalId)
        {
            case SPELL_FIREBALL:
                return Element::Fire;
            case SPELL_FROSTBOLT:
                return Element::Frost;
            case SPELL_LIGHTNING_BOLT:
                return Element::Nature;
            default:
                return Element::None;
        }
    }

    // The buff of an element (0: none).
    constexpr uint32 BuffOf(Element element)
    {
        switch (element)
        {
            case Element::Fire:
                return SPELL_FIRE_SHREDDER;
            case Element::Frost:
                return SPELL_FROST_SHREDDER;
            case Element::Nature:
                return SPELL_NATURE_SHREDDER;
            default:
                return 0;
        }
    }

    // The Mortal Strike hit of an element (0: none).
    constexpr uint32 HitOf(Element element)
    {
        switch (element)
        {
            case Element::Fire:
                return SPELL_FIRE_SHRED;
            case Element::Frost:
                return SPELL_FROST_SHRED;
            case Element::Nature:
                return SPELL_NATURE_SHRED;
            default:
                return 0;
        }
    }

    // ---- the world side (EnchantSpellShredder.cpp) ----

    // The element a cast the enchant aura's CAST-phase row saw grants now: its element (OriginalOf of its first
    // rank) and the clause. None: the proc stops.
    Element GrantedBy(Unit const* caster, uint32 spellId, bool triggered);

    // Grants the Shredder of `element`, fresh (20 sec from now).
    void GrantShredder(Unit* caster, Element element);

    // A Mortal Strike landed on its main target (`crit`: it crit there): one hit per Shredder up, behind the clause.
    void OnMortalStrikeHit(Player* player, Unit* target, bool crit);

    // The enchant came off: the Shredders go.
    void Clear(Unit* unit);
}

#endif

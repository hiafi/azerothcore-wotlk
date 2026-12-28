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

// Custom: classless enchants W6, Spell Shredder - pins the pure rules (EnchantSpellShredder.h). No Player or world is
// needed.

#include "EnchantSpellShredder.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

#include <set>

namespace
{
using namespace MysticEnchants;
using SpellShredder::Element;

TEST(EnchantSpellShredderTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(SpellShredder::SPELL_SPELL_SHREDDER_AURA,
              227350u + 20u * (ENCHANT_SPELL_SHREDDER - ENCHANT_TEMPLAR_OF_FLAME));
}

TEST(EnchantSpellShredderTest, EachBoltGivesItsOwnElement)
{
    EXPECT_EQ(SpellShredder::ElementOf(133, false), Element::Fire);       // Fireball
    EXPECT_EQ(SpellShredder::ElementOf(116, false), Element::Frost);      // Frostbolt (Water Bolt through OriginalOf)
    EXPECT_EQ(SpellShredder::ElementOf(403, false), Element::Nature);     // Lightning Bolt (Energy Bolt too)
}

TEST(EnchantSpellShredderTest, OtherSpellsAndTriggeredCopiesGiveNone)
{
    EXPECT_EQ(SpellShredder::ElementOf(421, false), Element::None);       // Chain Lightning
    EXPECT_EQ(SpellShredder::ElementOf(202591, false), Element::None);    // Lightning Overload's Lightning Bolt
    EXPECT_EQ(SpellShredder::ElementOf(59638, false), Element::None);     // Mirror Image's Frostbolt
    EXPECT_EQ(SpellShredder::ElementOf(12294, false), Element::None);     // Mortal Strike
    EXPECT_EQ(SpellShredder::ElementOf(133, true), Element::None);
    EXPECT_EQ(SpellShredder::ElementOf(116, true), Element::None);
    EXPECT_EQ(SpellShredder::ElementOf(403, true), Element::None);
}

TEST(EnchantSpellShredderTest, EachElementHasItsOwnBuffAndHit)
{
    std::set<uint32> ids;
    for (Element const element : SpellShredder::ELEMENTS)
    {
        uint32 const buff = SpellShredder::BuffOf(element);
        uint32 const hit = SpellShredder::HitOf(element);
        EXPECT_GT(buff, SpellShredder::SPELL_SPELL_SHREDDER_AURA);
        EXPECT_LE(hit, SpellShredder::SPELL_SPELL_SHREDDER_AURA + 19u);
        ids.insert(buff);
        ids.insert(hit);
    }
    EXPECT_EQ(ids.size(), 6u);      // all three can be up at once: three ids
    EXPECT_EQ(SpellShredder::BuffOf(Element::None), 0u);
    EXPECT_EQ(SpellShredder::HitOf(Element::None), 0u);
    EXPECT_EQ(SpellShredder::BuffOf(Element::Fire), uint32(SpellShredder::SPELL_FIRE_SHREDDER));
    EXPECT_EQ(SpellShredder::HitOf(Element::Nature), uint32(SpellShredder::SPELL_NATURE_SHRED));
}
}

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

// Custom: classless enchants W1, Harbinger of Flame - pins the pure rules (EnchantHarbingerOfFlame.h). No Player or
// world is needed.

#include "EnchantHarbingerOfFlame.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using namespace MysticEnchants::HarbingerOfFlame;

TEST(EnchantHarbingerOfFlameTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(HarbingerOfFlame::SPELL_HARBINGER_OF_FLAME_AURA,
              226400u + 20u * (ENCHANT_HARBINGER_OF_FLAME - ENCHANT_MIDNIGHT_FLAMES));
}

TEST(EnchantHarbingerOfFlameTest, ItsOwnSpellsNeverIgnite)
{
    for (uint32 spell : { SPELL_HARBINGER_OF_FLAME_AURA, SPELL_HARBINGER_IGNITE, SPELL_HARBINGER_KINDLE,
                          SPELL_HARBINGER_MARK })
    {
        EXPECT_TRUE(IsOwnSpell(spell)) << spell;
        EXPECT_FALSE(CanIgnite(spell, false)) << spell;
    }
}

TEST(EnchantHarbingerOfFlameTest, OtherHitsIgniteUnlessMarked)
{
    // An auto attack (no spell), Fireball, Mortal Strike, Harbinger of Pestilence's burst, the ids around the block.
    for (uint32 spell : { 0u, 133u, 12294u, 226344u, 226579u, 226584u })
    {
        EXPECT_FALSE(IsOwnSpell(spell)) << spell;
        EXPECT_TRUE(CanIgnite(spell, false)) << spell;
        EXPECT_FALSE(CanIgnite(spell, true)) << spell;
    }
}

TEST(EnchantHarbingerOfFlameTest, TheClauseIsTheFirst)
{
    EXPECT_EQ(CLAUSE_IGNITE, 1);
}
}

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

// Custom: classless enchants W7, Stormhammer - pins the pure rules (EnchantStormhammer.h). No Player or world is
// needed.

#include "EnchantStormhammer.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantStormhammerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Stormhammer::SPELL_STORMHAMMER_AURA,
              227700u + 20u * (ENCHANT_STORMHAMMER - ENCHANT_STORMHAMMER));
}

TEST(EnchantStormhammerTest, OneThunderClapOpensTheWindowOnceAndOnlyWithDamage)
{
    static_assert(Stormhammer::OpensWindow(1, false));
    EXPECT_FALSE(Stormhammer::OpensWindow(500, true));  // the second enemy of the same cast
    EXPECT_FALSE(Stormhammer::OpensWindow(0, false));   // fully absorbed or no damage
}

TEST(EnchantStormhammerTest, ConcussionBlowAndTheHammerAreEachOthersSibling)
{
    EXPECT_EQ(Stormhammer::SiblingOf(Stormhammer::SPELL_CONCUSSION_BLOW), uint32(Stormhammer::SPELL_STORMHAMMER));
    EXPECT_EQ(Stormhammer::SiblingOf(Stormhammer::SPELL_STORMHAMMER), uint32(Stormhammer::SPELL_CONCUSSION_BLOW));
    EXPECT_EQ(Stormhammer::SiblingOf(Stormhammer::SPELL_CHARGED_AIR), 0u);
    EXPECT_EQ(Stormhammer::SiblingOf(6343), 0u);
}

TEST(EnchantStormhammerTest, TheClausesFollowTheDefinitions)
{
    EXPECT_EQ(Stormhammer::CLAUSE_WINDOW, 1);
    EXPECT_EQ(Stormhammer::CLAUSE_HAMMER, 2);
}
}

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

// Custom: classless enchants W1, Midnight Flames - pins the pure rules (EnchantMidnightFlames.h). No Player or world is
// needed.

#include "EnchantMidnightFlames.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantMidnightFlamesTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(MidnightFlames::SPELL_MIDNIGHT_FLAMES_AURA,
              226400u + 20u * (ENCHANT_MIDNIGHT_FLAMES - ENCHANT_MIDNIGHT_FLAMES));
    EXPECT_EQ(MidnightFlames::SPELL_SHADOW_KINDLING, 226401u);
}

TEST(EnchantMidnightFlamesTest, TheFourDotsAddAStack)
{
    EXPECT_TRUE(MidnightFlames::AddsKindling(172));     // Corruption
    EXPECT_TRUE(MidnightFlames::AddsKindling(348));     // Immolate
    EXPECT_TRUE(MidnightFlames::AddsKindling(17962));   // Conflagrate's DoT
    EXPECT_TRUE(MidnightFlames::AddsKindling(47960));   // Shadowflame's DoT
}

TEST(EnchantMidnightFlamesTest, OtherSpellsAddNone)
{
    EXPECT_FALSE(MidnightFlames::AddsKindling(47897));  // the Shadowflame cast
    EXPECT_FALSE(MidnightFlames::AddsKindling(47206));  // Atrocity (Corruption's mask)
    EXPECT_FALSE(MidnightFlames::AddsKindling(707));    // an old Immolate rank
    EXPECT_FALSE(MidnightFlames::AddsKindling(11366));  // Pyroblast's own DoT
    EXPECT_FALSE(MidnightFlames::AddsKindling(30108));  // Unstable Affliction
}

TEST(EnchantMidnightFlamesTest, EachStackIsTenPercentUpToFive)
{
    EXPECT_EQ(MidnightFlames::BonusPct(0), 0u);
    EXPECT_EQ(MidnightFlames::BonusPct(1), 10u);
    EXPECT_EQ(MidnightFlames::BonusPct(5), 50u);
    EXPECT_EQ(MidnightFlames::BonusPct(9), 50u);
}
}

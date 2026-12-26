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

// Custom: classless enchants W3, Demonic Persistence - pins the pure rules (EnchantDemonicPersistence.h). No Player or
// world is needed.

#include "EnchantDemonicPersistence.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"
#include <array>

namespace
{
using namespace MysticEnchants;

TEST(EnchantDemonicPersistenceTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(DemonicPersistence::SPELL_DEMONIC_PERSISTENCE_AURA,
              226740u + 20u * (ENCHANT_DEMONIC_PERSISTENCE - ENCHANT_ARCANE_THUNDER_SEER));
    EXPECT_EQ(DemonicPersistence::SPELL_DEMONIC_SACRIFICE, DemonicPersistence::SPELL_DEMONIC_PERSISTENCE_AURA + 1);
    EXPECT_EQ(DemonicPersistence::SPELL_DEMONIC_PERSISTENCE_BUFF,
              DemonicPersistence::SPELL_DEMONIC_PERSISTENCE_AURA + 2);
}

TEST(EnchantDemonicPersistenceTest, IncinerateAndMindBlastSacrifice)
{
    EXPECT_TRUE(DemonicPersistence::IsSacrificeTrigger(29722));
    EXPECT_TRUE(DemonicPersistence::IsSacrificeTrigger(8092));
    EXPECT_FALSE(DemonicPersistence::IsSacrificeTrigger(686));       // Shadow Bolt
    EXPECT_FALSE(DemonicPersistence::IsSacrificeTrigger(226861));    // the sacrifice's own hit
}

TEST(EnchantDemonicPersistenceTest, ImpCritsCutAtMostOncePerSecond)
{
    EXPECT_TRUE(DemonicPersistence::CanCut(false, 0, 0));            // the first cut
    EXPECT_TRUE(DemonicPersistence::CanCut(false, 5000, 5001));
    EXPECT_FALSE(DemonicPersistence::CanCut(true, 5000, 5000));
    EXPECT_FALSE(DemonicPersistence::CanCut(true, 5000, 5999));
    EXPECT_TRUE(DemonicPersistence::CanCut(true, 5000, 6000));
    EXPECT_TRUE(DemonicPersistence::CanCut(true, 0xFFFFFF00u, 0x00000400u));   // across a wrap: 1280 ms later
    EXPECT_FALSE(DemonicPersistence::CanCut(true, 0xFFFFFF00u, 0x00000100u));  // 512 ms later
    EXPECT_EQ(DemonicPersistence::CUT_MS, 1000u);
}

TEST(EnchantDemonicPersistenceTest, TheWeakestImpHasTheLeastEnergyAndTheOldestWinsATie)
{
    std::array<uint32, 1> const one = { 100 };
    EXPECT_EQ(DemonicPersistence::WeakestIndex(one), 0u);
    std::array<uint32, 4> const imps = { 80, 40, 100, 40 };
    EXPECT_EQ(DemonicPersistence::WeakestIndex(imps), 1u);
    std::array<uint32, 3> const full = { 100, 150, 100 };           // a Gang Boss has 150
    EXPECT_EQ(DemonicPersistence::WeakestIndex(full), 0u);
}
}

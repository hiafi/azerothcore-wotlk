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

// Custom: classless enchants W3, Hydromancer - pins the pure rules (EnchantHydromancer.h). No Player or world is
// needed.

#include "EnchantHydromancer.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantHydromancerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Hydromancer::SPELL_HYDROMANCER_AURA,
              226740u + 20u * (ENCHANT_HYDROMANCER - ENCHANT_ARCANE_THUNDER_SEER));
}

TEST(EnchantHydromancerTest, TheSpellsAreInTheBlock)
{
    for (uint32 spell : { uint32(Hydromancer::SPELL_WATER_BOLT), uint32(Hydromancer::SPELL_WATER_NOVA),
                          uint32(Hydromancer::SPELL_DOUSE), uint32(Hydromancer::SPELL_ELECTROCUTE) })
    {
        EXPECT_GT(spell, uint32(Hydromancer::SPELL_HYDROMANCER_AURA));
        EXPECT_LT(spell, uint32(Hydromancer::SPELL_HYDROMANCER_AURA) + 20u);
    }
}

TEST(EnchantHydromancerTest, EachTaughtSpellHasItsClause)
{
    EXPECT_EQ(Hydromancer::ClauseOfTaught(Hydromancer::SPELL_WATER_BOLT), Hydromancer::CLAUSE_WATER_BOLT);
    EXPECT_EQ(Hydromancer::ClauseOfTaught(Hydromancer::SPELL_WATER_NOVA), Hydromancer::CLAUSE_WATER_NOVA);
    EXPECT_EQ(Hydromancer::ClauseOfTaught(Hydromancer::SPELL_DOUSE), 0);
    EXPECT_EQ(Hydromancer::ClauseOfTaught(Hydromancer::SPELL_ELECTROCUTE), 0);
    EXPECT_EQ(Hydromancer::ClauseOfTaught(116), 0);
}

TEST(EnchantHydromancerTest, LightningBoltAndChainLightningSpendADouse)
{
    EXPECT_TRUE(Hydromancer::SpendsDouse(403, false));
    EXPECT_TRUE(Hydromancer::SpendsDouse(421, false));
}

TEST(EnchantHydromancerTest, TriggeredCopiesSpendNoDouse)
{
    // Lightning Overload's copies count as nothing and are triggered; a triggered Lightning Bolt spends none either.
    EXPECT_FALSE(Hydromancer::SpendsDouse(403, true));
    EXPECT_FALSE(Hydromancer::SpendsDouse(421, true));
    EXPECT_FALSE(Hydromancer::SpendsDouse(202591, false));
    EXPECT_FALSE(Hydromancer::SpendsDouse(202592, true));
}

TEST(EnchantHydromancerTest, OtherNatureSpellsSpendNoDouse)
{
    EXPECT_FALSE(Hydromancer::SpendsDouse(51505, false));   // Lava Burst
    EXPECT_FALSE(Hydromancer::SpendsDouse(8042, false));    // Earth Shock
    EXPECT_FALSE(Hydromancer::SpendsDouse(5176, false));    // Wrath
    EXPECT_FALSE(Hydromancer::SpendsDouse(Hydromancer::SPELL_ELECTROCUTE, false));
}
}

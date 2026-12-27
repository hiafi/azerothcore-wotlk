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

// Custom: classless enchants W4, Wind Rager - pins the pure rules (EnchantWindRager.h). No Player or world is needed.

#include "EnchantWindRager.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantWindRagerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(WindRager::SPELL_WIND_RAGER_AURA,
              227030u + 20u * (ENCHANT_WIND_RAGER - ENCHANT_MASTER_OF_SHADOWS));
}

TEST(EnchantWindRagerTest, TheSpellsAreInTheBlock)
{
    for (uint32 id = WindRager::SPELL_WIND_STRIKE; id <= WindRager::SPELL_RAMPANT_TORNADO_DAMAGE; ++id)
        EXPECT_LT(id, uint32(WindRager::SPELL_WIND_RAGER_AURA) + 20u);
}

TEST(EnchantWindRagerTest, EachTaughtButtonHasItsClauseAndItsOffHand)
{
    EXPECT_EQ(WindRager::ClauseOfTaught(WindRager::SPELL_WIND_STRIKE), WindRager::CLAUSE_WIND_STRIKE);
    EXPECT_EQ(WindRager::ClauseOfTaught(WindRager::SPELL_HURRICANE_STRIKE), WindRager::CLAUSE_HURRICANE_STRIKE);
    EXPECT_EQ(WindRager::ClauseOfTaught(WindRager::SPELL_WIND_STRIKE_OFF_HAND), 0);
    EXPECT_EQ(WindRager::ClauseOfTaught(1680), 0);

    EXPECT_EQ(WindRager::OffHandOf(WindRager::SPELL_WIND_STRIKE), uint32(WindRager::SPELL_WIND_STRIKE_OFF_HAND));
    EXPECT_EQ(WindRager::OffHandOf(WindRager::SPELL_HURRICANE_STRIKE),
              uint32(WindRager::SPELL_HURRICANE_STRIKE_OFF_HAND));
    EXPECT_EQ(WindRager::OffHandOf(WindRager::SPELL_WIND_STRIKE_OFF_HAND), 0u);
    EXPECT_EQ(WindRager::OffHandOf(1680), 0u);
}

TEST(EnchantWindRagerTest, BothHandsOfBothStrikesCountAndNothingElse)
{
    EXPECT_TRUE(WindRager::IsStrikeHand(WindRager::SPELL_WIND_STRIKE));
    EXPECT_TRUE(WindRager::IsStrikeHand(WindRager::SPELL_WIND_STRIKE_OFF_HAND));
    EXPECT_TRUE(WindRager::IsStrikeHand(WindRager::SPELL_HURRICANE_STRIKE));
    EXPECT_TRUE(WindRager::IsStrikeHand(WindRager::SPELL_HURRICANE_STRIKE_OFF_HAND));
    EXPECT_FALSE(WindRager::IsStrikeHand(1680));    // Whirlwind counts by cast, not by hit
    EXPECT_FALSE(WindRager::IsStrikeHand(44949));   // Whirlwind's off hand
    EXPECT_FALSE(WindRager::IsStrikeHand(WindRager::SPELL_RAMPANT_TORNADO_DAMAGE));
}

TEST(EnchantWindRagerTest, CalmHoldsTwoCharges)
{
    EXPECT_TRUE(WindRager::CanGainCalm(0));
    EXPECT_TRUE(WindRager::CanGainCalm(1));
    EXPECT_FALSE(WindRager::CanGainCalm(2));
    EXPECT_FALSE(WindRager::CanGainCalm(3));
}

TEST(EnchantWindRagerTest, RisingWindsBuildToTen)
{
    WindRager::RisingWindsGain gain = WindRager::AfterGain(0, WindRager::RISING_WINDS_PER_WHIRLWIND);
    EXPECT_EQ(gain.stacks, 2);
    EXPECT_FALSE(gain.tornado);

    gain = WindRager::AfterGain(8, WindRager::RISING_WINDS_PER_STRIKE_HIT);
    EXPECT_EQ(gain.stacks, 9);
    EXPECT_FALSE(gain.tornado);
}

TEST(EnchantWindRagerTest, TenUnleashesATornadoAndTheRestCarriesOver)
{
    WindRager::RisingWindsGain gain = WindRager::AfterGain(9, WindRager::RISING_WINDS_PER_STRIKE_HIT);
    EXPECT_EQ(gain.stacks, 0);
    EXPECT_TRUE(gain.tornado);

    gain = WindRager::AfterGain(8, WindRager::RISING_WINDS_PER_WHIRLWIND);
    EXPECT_EQ(gain.stacks, 0);
    EXPECT_TRUE(gain.tornado);

    gain = WindRager::AfterGain(9, WindRager::RISING_WINDS_PER_WHIRLWIND);
    EXPECT_EQ(gain.stacks, 1);
    EXPECT_TRUE(gain.tornado);

    // Never a second tornado from one gain: the rest stays below the threshold.
    gain = WindRager::AfterGain(255, 255);
    EXPECT_LT(gain.stacks, WindRager::RISING_WINDS_AT);
    EXPECT_TRUE(gain.tornado);
}

TEST(EnchantWindRagerTest, ThePerSourceGains)
{
    EXPECT_EQ(WindRager::RISING_WINDS_PER_WHIRLWIND, 2);
    EXPECT_EQ(WindRager::RISING_WINDS_PER_STRIKE_HIT, 1);
    EXPECT_EQ(WindRager::RISING_WINDS_AT, 10);
    EXPECT_EQ(WindRager::CALM_MAX, 2);
}
}

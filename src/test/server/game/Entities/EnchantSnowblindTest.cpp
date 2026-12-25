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

// Custom: classless enchants W1, Snowblind - pins the pure rules (EnchantSnowblind.h). No Player or world is needed.

#include "EnchantSnowblind.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantSnowblindTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(Snowblind::SPELL_SNOWBLIND_AURA,
              226400u + 20u * (ENCHANT_SNOWBLIND - ENCHANT_MIDNIGHT_FLAMES));
}

TEST(EnchantSnowblindTest, FrostboltAndConeOfColdPlaceThePrism)
{
    EXPECT_TRUE(Snowblind::PlacesPrism(116));
    EXPECT_TRUE(Snowblind::PlacesPrism(120));
    EXPECT_FALSE(Snowblind::PlacesPrism(30455));     // Ice Lance
    EXPECT_FALSE(Snowblind::PlacesPrism(42208));     // a Blizzard tick
    EXPECT_FALSE(Snowblind::PlacesPrism(Snowblind::SPELL_ICE_PRISM_SHATTER));
}

TEST(EnchantSnowblindTest, TheSixHolySpellsShatter)
{
    for (uint32 spellId : { 585u, 14914u, 47666u, 879u, 25912u, 200223u })
        EXPECT_TRUE(Snowblind::Shatters(spellId, spellId, false)) << spellId;
}

TEST(EnchantSnowblindTest, TheCastsThatFireABoltDoNotShatterThemselves)
{
    // Penance's channel and Holy Shock's cast deal no damage; their bolts do.
    EXPECT_FALSE(Snowblind::Shatters(47758, 47758, false));
    EXPECT_FALSE(Snowblind::Shatters(47540, 47540, false));
    EXPECT_FALSE(Snowblind::Shatters(20473, 20473, false));
}

TEST(EnchantSnowblindTest, OtherSpellsDoNotShatter)
{
    EXPECT_FALSE(Snowblind::Shatters(116, 116, false));      // Frostbolt
    EXPECT_FALSE(Snowblind::Shatters(48300, 48300, false));  // Devouring Plague, not Holy
    EXPECT_FALSE(Snowblind::Shatters(Snowblind::SPELL_ICE_PRISM_SHATTER, Snowblind::SPELL_ICE_PRISM_SHATTER, false));
}

TEST(EnchantSnowblindTest, ATaughtTwinShattersAndAHelperCopyDoesNot)
{
    EXPECT_TRUE(Snowblind::Shatters(226999, 585, true));     // a spell some enchant teaches, counting as Smite
    EXPECT_FALSE(Snowblind::Shatters(226998, 585, false));   // a helper: another enchant's copy of a Smite hit
}

TEST(EnchantSnowblindTest, AKillingHitFindsThePrismItsDeathRemoved)
{
    Snowblind::LostPrism const lost{ 42, 1000 };
    EXPECT_TRUE(Snowblind::IsSameKill(lost, 42, 1000));
    EXPECT_FALSE(Snowblind::IsSameKill(lost, 43, 1000));      // another enemy
    EXPECT_FALSE(Snowblind::IsSameKill(lost, 42, 1050));      // a later world tick: not this hit's kill
    EXPECT_FALSE(Snowblind::IsSameKill(Snowblind::LostPrism{}, 0, 0));
}

TEST(EnchantSnowblindTest, EveryPrismLostInOneTickIsKept)
{
    // An AoE kill: two of the caster's prism targets die in the same tick, and each killing crit finds its own.
    Snowblind::RememberLostPrism(7, 42, 2000);
    Snowblind::RememberLostPrism(7, 43, 2000);
    EXPECT_TRUE(Snowblind::FindLostPrism(7, 42, 2000, true));
    EXPECT_FALSE(Snowblind::FindLostPrism(7, 42, 2000, true));  // used up: shatters once
    EXPECT_TRUE(Snowblind::FindLostPrism(7, 43, 2000, true));
    // A loss from an earlier tick does not match a later one.
    Snowblind::RememberLostPrism(7, 44, 2000);
    Snowblind::RememberLostPrism(7, 45, 2050);
    EXPECT_FALSE(Snowblind::FindLostPrism(7, 44, 2050, false));
    Snowblind::ForgetLostPrisms(7);
    EXPECT_FALSE(Snowblind::FindLostPrism(7, 45, 2050, false));
}
}

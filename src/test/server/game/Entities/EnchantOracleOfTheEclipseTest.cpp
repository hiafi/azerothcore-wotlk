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

// Custom: classless enchants W9, Oracle of the Eclipse - pins the pure rules (EnchantOracleOfTheEclipse.h). No Player
// or world is needed.

#include "EnchantOracleOfTheEclipse.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using Eclipse::Side;

TEST(EnchantOracleOfTheEclipseTest, TheIdsAreTheDefinitions)
{
    EXPECT_EQ(ENCHANT_ORACLE_OF_THE_ECLIPSE, 86u);
    EXPECT_EQ(OracleOfTheEclipse::SPELL_ORACLE_OF_THE_ECLIPSE_AURA, 227920u);
    EXPECT_EQ(OracleOfTheEclipse::SPELL_LUNAR_ORACLE, 227921u);
    EXPECT_EQ(OracleOfTheEclipse::SPELL_SOLAR_ORACLE, 227922u);
    EXPECT_EQ(OracleOfTheEclipse::CLAUSE_ORACLE, 1);
    EXPECT_EQ(OracleOfTheEclipse::TIDAL_WAVES_CHARGES, 3);
}

TEST(EnchantOracleOfTheEclipseTest, HolyLightOpensLunarAndHealingWaveSolar)
{
    EXPECT_EQ(OracleOfTheEclipse::SideOf(635), Side::Lunar);
    EXPECT_EQ(OracleOfTheEclipse::SideOf(331), Side::Solar);
    EXPECT_EQ(OracleOfTheEclipse::SideSpell(Side::Lunar), 227921u);
    EXPECT_EQ(OracleOfTheEclipse::SideSpell(Side::Solar), 227922u);
}

TEST(EnchantOracleOfTheEclipseTest, OtherHealsOpenNothing)
{
    // Flash of Light, Lesser Healing Wave, Chain Heal, Riptide, Tidal Force's echo, Starfire, Wrath
    for (uint32 spell : { 19750u, 8004u, 1064u, 61295u, 202674u, 2912u, 5176u, 0u })
        EXPECT_FALSE(OracleOfTheEclipse::SideOf(spell).has_value()) << spell;
}

TEST(EnchantOracleOfTheEclipseTest, TheSidesAreNotTheDruidsEclipse)
{
    for (Side side : { Side::Lunar, Side::Solar })
        EXPECT_NE(OracleOfTheEclipse::SideSpell(side), Eclipse::SpellOf(side));
}

TEST(EnchantOracleOfTheEclipseTest, CastingBothSpellsInTurnAlternatesTheSides)
{
    // Healing Wave at 100 s: Solar until 115 s. A Holy Light meanwhile opens nothing.
    uint32 const start = 100000;
    Eclipse::Limits limits;
    ASSERT_TRUE(Eclipse::CanEnter(limits, *OracleOfTheEclipse::SideOf(331), false, false, start));
    limits = Eclipse::AfterEntering(limits, Side::Solar, start);
    EXPECT_FALSE(Eclipse::CanEnter(limits, *OracleOfTheEclipse::SideOf(635), true, false, start + 5000));

    // Solar over: Holy Light opens Lunar, Healing Wave still waits for its 30 s and for the end of Lunar.
    ASSERT_TRUE(Eclipse::CanEnter(limits, *OracleOfTheEclipse::SideOf(635), false, false, start + 15000));
    EXPECT_FALSE(Eclipse::CanEnter(limits, *OracleOfTheEclipse::SideOf(331), false, false, start + 15000));
    limits = Eclipse::AfterEntering(limits, Side::Lunar, start + 15000);
    EXPECT_FALSE(Eclipse::CanEnter(limits, *OracleOfTheEclipse::SideOf(331), false, true, start + 29999));
    EXPECT_TRUE(Eclipse::CanEnter(limits, *OracleOfTheEclipse::SideOf(331), false, false, start + 30000));
    EXPECT_FALSE(Eclipse::CanEnter(limits, *OracleOfTheEclipse::SideOf(635), false, false, start + 44999));
}
}

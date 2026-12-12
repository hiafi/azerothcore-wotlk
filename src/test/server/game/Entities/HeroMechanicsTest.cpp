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

// Custom: Classless Hero HC2 - pins the character creation gate (decision 2A).

#include "HeroMechanics.h"
#include "SharedDefines.h"
#include "gtest/gtest.h"

namespace
{

TEST(HeroMechanicsTest, TheHeroIsClassTen)
{
    EXPECT_EQ(Hero::CLASS_HERO, 10);
    EXPECT_TRUE(Hero::IsHeroClass(10));
    EXPECT_FALSE(Hero::IsHeroClass(CLASS_WARRIOR));
    EXPECT_FALSE(Hero::IsHeroClass(CLASS_DRUID));
}

TEST(HeroMechanicsTest, ClassicRefusesTheHeroToPlayers)
{
    EXPECT_FALSE(Hero::MayCreateCharacter(Hero::CLASS_HERO, false, false));
    for (uint8 classId : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_DEATH_KNIGHT, CLASS_MAGE, CLASS_DRUID })
        EXPECT_TRUE(Hero::MayCreateCharacter(classId, false, false)) << int(classId);
}

TEST(HeroMechanicsTest, ClassicLetsAGameMasterCreateAHero)
{
    EXPECT_TRUE(Hero::MayCreateCharacter(Hero::CLASS_HERO, false, true));
    EXPECT_TRUE(Hero::MayCreateCharacter(CLASS_WARRIOR, false, true));
}

TEST(HeroMechanicsTest, ClasslessOnlyCreatesHeroes)
{
    for (bool gameMaster : { false, true })
    {
        EXPECT_TRUE(Hero::MayCreateCharacter(Hero::CLASS_HERO, true, gameMaster));
        for (uint8 classId : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_DEATH_KNIGHT, CLASS_MAGE, CLASS_DRUID })
            EXPECT_FALSE(Hero::MayCreateCharacter(classId, true, gameMaster)) << int(classId);
    }
}

}

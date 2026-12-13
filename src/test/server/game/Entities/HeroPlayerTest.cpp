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

// Custom: Classless Hero HC3 review (LOW 2): the parts of the class check table that need a real Player. No scripts
// are registered here, so Player::IsClass is the stock class compare and the Hero:: calls are asked directly.

#include "HeroMechanics.h"
#include "IntegrationTestFixture.h"
#include "gtest/gtest.h"

namespace
{

class HeroPlayerTest : public IntegrationTestFixture
{
protected:
    TestPlayer* CreatePlayerOfClass(ObjectGuid::LowType guidLow, uint8 playerClass)
    {
        TestPlayer* player = CreateTestPlayer(guidLow, "HeroTest", SEC_PLAYER);
        player->SetByteValue(UNIT_FIELD_BYTES_0, 1, playerClass);
        return player;
    }
};

// The Classic guarantee: the script gives no answer for any stock class, so Player::IsClass stays the class compare.
TEST_F(HeroPlayerTest, StockClassesGetNoAnswer)
{
    for (uint8 playerClass : { CLASS_WARRIOR, CLASS_PALADIN, CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST,
                               CLASS_DEATH_KNIGHT, CLASS_SHAMAN, CLASS_MAGE, CLASS_WARLOCK, CLASS_DRUID })
    {
        TestPlayer* player = CreatePlayerOfClass(playerClass, playerClass);
        for (Classes asked : { CLASS_WARRIOR, CLASS_ROGUE, CLASS_DEATH_KNIGHT, CLASS_DRUID, CLASS_HUNTER })
            for (ClassContext context : { CLASS_CONTEXT_ABILITY, CLASS_CONTEXT_ABILITY_REACTIVE, CLASS_CONTEXT_STATS,
                                          CLASS_CONTEXT_TAXI, CLASS_CONTEXT_QUEST })
                EXPECT_FALSE(Hero::OnPlayerIsClass(player, asked, context).has_value())
                    << int(playerClass) << " " << int(asked) << " " << int(context);

        for (Powers power : { POWER_MANA, POWER_RAGE, POWER_ENERGY, POWER_RUNIC_POWER })
            EXPECT_FALSE(Hero::OnPlayerHasActivePowerType(player, power)) << int(playerClass) << " " << int(power);

        EXPECT_FALSE(Hero::KeepsPoolsOnShift(player)) << int(playerClass);
    }
}

TEST_F(HeroPlayerTest, HeroGetsTheTableAnswers)
{
    TestPlayer* hero = CreatePlayerOfClass(1, Hero::CLASS_HERO);

    auto const runes = Hero::OnPlayerIsClass(hero, CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY);
    ASSERT_TRUE(runes.has_value());
    EXPECT_TRUE(*runes);

    // No rogue spell learned: the kit is unknown.
    auto const rogue = Hero::OnPlayerIsClass(hero, CLASS_ROGUE, CLASS_CONTEXT_ABILITY);
    ASSERT_TRUE(rogue.has_value());
    EXPECT_FALSE(*rogue);

    EXPECT_FALSE(Hero::OnPlayerIsClass(hero, CLASS_MAGE, CLASS_CONTEXT_ABILITY).has_value());

    for (Powers power : { POWER_MANA, POWER_RAGE, POWER_ENERGY, POWER_RUNIC_POWER })
        EXPECT_TRUE(Hero::OnPlayerHasActivePowerType(hero, power)) << int(power);

    EXPECT_TRUE(Hero::KeepsPoolsOnShift(hero));
}

TEST_F(HeroPlayerTest, RunelessPlayers)
{
    EXPECT_FALSE(Hero::IsRunelessPlayer(nullptr));
    EXPECT_TRUE(Hero::IsRunelessPlayer(CreatePlayerOfClass(1, CLASS_MAGE)));
    EXPECT_TRUE(Hero::IsRunelessPlayer(CreatePlayerOfClass(2, CLASS_WARRIOR)));
    EXPECT_FALSE(Hero::IsRunelessPlayer(CreatePlayerOfClass(3, CLASS_DEATH_KNIGHT)));
    EXPECT_FALSE(Hero::IsRunelessPlayer(CreateTestCreature(4, 1, TEST_FACTION_HOSTILE_TO_ALL)));
}

// A player without runes (m_runes null) must not read rune state on a rune regen update.
TEST_F(HeroPlayerTest, RuneRegenWithoutRunesIsANoOp)
{
    TestPlayer* mage = CreatePlayerOfClass(1, CLASS_MAGE);
    mage->UpdateRuneRegen(RUNE_BLOOD);
    mage->UpdateRuneRegen(RUNE_DEATH);
    SUCCEED();
}

}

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

// Custom: classless enchants W11, Serpent Form - pins the pure rules (EnchantSerpentForm.h). No Player or world is
// needed.

#include "EnchantAmpChaosBolt.h"
#include "EnchantSerpentForm.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantSerpentFormTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(SerpentForm::SPELL_SERPENT_FORM_AURA,
              228200u + 20u * (ENCHANT_SERPENT_FORM - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantSerpentFormTest, TheFormIsTheFirstTaughtSpell)
{
    EXPECT_EQ(SerpentForm::SPELL_SERPENT_FORM, SerpentForm::SPELL_SERPENT_FORM_AURA + 1u);
}

TEST(EnchantSerpentFormTest, OnlyTheFourAbilitiesAreSerpentAbilities)
{
    for (uint32 id = SerpentForm::SPELL_SERPENT_FORM_AURA; id < SerpentForm::SPELL_SERPENT_FORM_AURA + 20u; ++id)
        EXPECT_EQ(SerpentForm::IsSerpentAbility(id),
                  id == SerpentForm::SPELL_SERPENT_STRIKE || id == SerpentForm::SPELL_PUNCTURE ||
                      id == SerpentForm::SPELL_SERPENT_VENOM || id == SerpentForm::SPELL_VENOMOUS_FURY) << id;

    // The cat abilities themselves keep the stock rule (Physical damage only).
    for (uint32 id : { 5221u, 1822u, 1079u, 22568u, 0u })
        EXPECT_FALSE(SerpentForm::IsSerpentAbility(id)) << id;
}

TEST(EnchantSerpentFormTest, TheSplashTakesTheCritDamageBonusAndTheBurstAndThePoisonDoNot)
{
    for (uint32 id = SerpentForm::SPELL_SERPENT_FORM_AURA; id < SerpentForm::SPELL_SERPENT_FORM_AURA + 20u; ++id)
        EXPECT_EQ(SerpentForm::TakesCritDamageBonus(id),
                  SerpentForm::IsSerpentAbility(id) || id == SerpentForm::SPELL_VENOMOUS_FURY_SPLASH) << id;

    for (uint32 id : { 5221u, 1822u, 1079u, 22568u, 0u })
        EXPECT_FALSE(SerpentForm::TakesCritDamageBonus(id)) << id;
}

TEST(EnchantSerpentFormTest, TheDruidsDoneBonusesMultiply)
{
    EXPECT_FLOAT_EQ(SerpentForm::PhysicalDone(0, 0), 1.0f);
    EXPECT_FLOAT_EQ(SerpentForm::PhysicalDone(30, 0), 1.3f);
    EXPECT_FLOAT_EQ(SerpentForm::PhysicalDone(0, 10), 1.1f);
    EXPECT_FLOAT_EQ(SerpentForm::PhysicalDone(30, 10), 1.43f);
}

TEST(EnchantSerpentFormTest, FiveOthersAtMostAreHit)
{
    EXPECT_EQ(SerpentForm::SplashCount(0), 0u);
    EXPECT_EQ(SerpentForm::SplashCount(4), 4u);
    EXPECT_EQ(SerpentForm::SplashCount(5), 5u);
    EXPECT_EQ(SerpentForm::SplashCount(12), 5u);
}

TEST(EnchantSerpentFormTest, TheSplashIsHalfOfTheHit)
{
    float const neutral = SerpentForm::NeutralHit(1000, 1.0f, 1.0f);
    EXPECT_EQ(SerpentForm::SplashValue(neutral, 1.0f), 500);
}

TEST(EnchantSerpentFormTest, TheMainTargetsModifiersStayOnTheMainTarget)
{
    // 1000 before the target: +30% taken there, +25% done against it (Shredded Defense at five stacks).
    float const neutral = SerpentForm::NeutralHit(1625, 1.3f, 1.25f);
    EXPECT_NEAR(neutral, 1000.0f, 0.1f);
    EXPECT_NEAR(SerpentForm::SplashValue(neutral, 1.0f), 500, 1);
    // Another target with its own +10% done.
    EXPECT_NEAR(SerpentForm::SplashValue(neutral, 1.1f), 550, 1);
}

TEST(EnchantSerpentFormTest, NothingToSplash)
{
    EXPECT_EQ(SerpentForm::NeutralHit(0, 1.0f, 1.0f), 0.0f);
    EXPECT_EQ(SerpentForm::NeutralHit(1000, 0.0f, 1.0f), 0.0f);     // a target that takes no damage
    EXPECT_EQ(SerpentForm::NeutralHit(1000, 1.0f, 0.0f), 0.0f);
    EXPECT_EQ(SerpentForm::SplashValue(0.0f, 1.0f), 0);
}

TEST(EnchantSerpentFormTest, TheBurstIsWhatThePoisonHadLeft)
{
    // Deadly Poison: 12 sec, a tick each 3 sec. Two ticks done, two left.
    auto left = [](uint32 ticksDone)
    {
        return SerpentForm::BurstValue(AmpChaosBolt::Leftover(100, AmpChaosBolt::TicksLeft(12000, 3000, ticksDone)));
    };
    EXPECT_EQ(left(0), 400);
    EXPECT_EQ(left(2), 200);
    EXPECT_EQ(left(4), 0);
    EXPECT_EQ(SerpentForm::BurstValue(-5), 0);
}

TEST(EnchantSerpentFormTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(SerpentForm::CLAUSE_FORM, 1);
}
}

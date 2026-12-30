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

// Custom: classless enchants W11, Curse of Arugal - pins the pure rules (EnchantCurseOfArugal.h). No Player or world is
// needed.

#include "EnchantCurseOfArugal.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"
#include <optional>

namespace
{
using namespace MysticEnchants;

TEST(EnchantCurseOfArugalTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(CurseOfArugal::SPELL_CURSE_OF_ARUGAL_AURA,
              228200u + 20u * (ENCHANT_CURSE_OF_ARUGAL - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantCurseOfArugalTest, TheFormIsTheFirstTaughtSpell)
{
    EXPECT_EQ(CurseOfArugal::SPELL_WORGEN_FORM, CurseOfArugal::SPELL_CURSE_OF_ARUGAL_AURA + 1u);
}

TEST(EnchantCurseOfArugalTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(CurseOfArugal::CLAUSE_FORM, 1);
    EXPECT_EQ(CurseOfArugal::CLAUSE_SHADOWFORM, 2);
    EXPECT_EQ(CurseOfArugal::CLAUSE_GUILE, 3);
}

TEST(EnchantCurseOfArugalTest, AFinisherLandsOnAnEnemyOrIsABuff)
{
    EXPECT_TRUE(CurseOfArugal::IsFinisherHit(false, false));    // Ferocious Bite on its target
    EXPECT_FALSE(CurseOfArugal::IsFinisherHit(true, false));    // the energy half of an attack, or a reflected one
    EXPECT_TRUE(CurseOfArugal::IsFinisherHit(true, true));      // Savage Roar
}

TEST(EnchantCurseOfArugalTest, GuileIsTwentyPercentPerPoint)
{
    EXPECT_FLOAT_EQ(CurseOfArugal::GuileChancePct(0), 0.0f);
    EXPECT_FLOAT_EQ(CurseOfArugal::GuileChancePct(1), 20.0f);
    EXPECT_FLOAT_EQ(CurseOfArugal::GuileChancePct(3), 60.0f);
    EXPECT_FLOAT_EQ(CurseOfArugal::GuileChancePct(5), 100.0f);
    EXPECT_FLOAT_EQ(CurseOfArugal::GuileChancePct(9), 100.0f);
}

TEST(EnchantCurseOfArugalTest, OnlyAPressedCastThatStartsWithTheBuffIsAGuileCast)
{
    EXPECT_TRUE(CurseOfArugal::IsGuileCast(true, false, true));
    EXPECT_FALSE(CurseOfArugal::IsGuileCast(true, false, false));
    EXPECT_FALSE(CurseOfArugal::IsGuileCast(true, true, true));
    EXPECT_FALSE(CurseOfArugal::IsGuileCast(false, false, true));
}

TEST(EnchantCurseOfArugalTest, AGuileHitOrTickDealsHalfMore)
{
    EXPECT_EQ(CurseOfArugal::GuileDamage(1000, true), 1500);
    EXPECT_EQ(CurseOfArugal::GuileDamage(1000, false), 1000);
    EXPECT_EQ(CurseOfArugal::GuileDamage(3, true), 4);
    EXPECT_EQ(CurseOfArugal::GuileDamage(0, true), 0);
    EXPECT_EQ(CurseOfArugal::GuileDamage(-10, true), -10);
    EXPECT_EQ(CurseOfArugal::GuileDamage(1400000000, true), 2100000000);    // no overflow on the way
}

TEST(EnchantCurseOfArugalTest, EachVampiricTouchDecidesForItsOwnTicks)
{
    EXPECT_TRUE(CurseOfArugal::IsApplicationEmpowered(true, false));    // a Guile cast, new or over a plain one
    EXPECT_FALSE(CurseOfArugal::IsApplicationEmpowered(false, true));   // a plain recast ends the bonus
    EXPECT_TRUE(CurseOfArugal::IsApplicationEmpowered(std::nullopt, true));     // calculated again without a cast
    EXPECT_FALSE(CurseOfArugal::IsApplicationEmpowered(std::nullopt, false));
}

TEST(EnchantCurseOfArugalTest, OnlyTheCastersOwnLandingIsSeen)
{
    ObjectGuid const caster = ObjectGuid(uint64(1));
    ObjectGuid const other = ObjectGuid(uint64(2));

    EXPECT_FALSE(CurseOfArugal::Landing().Of(caster).has_value());
    EXPECT_FALSE(CurseOfArugal::Landing().Of(ObjectGuid()).has_value());   // an aura whose caster is unknown
    CurseOfArugal::Landing const guile{ caster, true };
    EXPECT_EQ(guile.Of(caster), std::optional<bool>(true));
    EXPECT_FALSE(guile.Of(other).has_value());
    CurseOfArugal::Landing const plain{ caster, false };
    EXPECT_EQ(plain.Of(caster), std::optional<bool>(false));
}
}

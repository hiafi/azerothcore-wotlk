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

// Custom: classless enchants W8, Cauterizing Flames - pins the pure rules (EnchantCauterizingFlames.h). No Player or
// world is needed.

#include "EnchantAtonement.h"
#include "EnchantCauterizingFlames.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantCauterizingFlamesTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(CauterizingFlames::SPELL_CAUTERIZING_FLAMES_AURA,
              227780u + 20u * (ENCHANT_CAUTERIZING_FLAMES - ENCHANT_CAUTERIZING_FLAMES));
}

TEST(EnchantCauterizingFlamesTest, TheClausesCountFromOne)
{
    EXPECT_EQ(CauterizingFlames::CLAUSE_HOLY_FIRE, 1);
    EXPECT_EQ(CauterizingFlames::CLAUSE_CAUTERIZING_FIRE, 2);
}

TEST(EnchantCauterizingFlamesTest, TheTargetPicksTheHalf)
{
    using namespace CauterizingFlames;
    EXPECT_EQ(HalfFor(true, false, true), SPELL_CAUTERIZING_FIRE_HEAL);         // an ally, or the player itself
    EXPECT_EQ(HalfFor(true, true, true), SPELL_CAUTERIZING_FIRE_HEAL);
    EXPECT_EQ(HalfFor(true, false, false), 0u);                                 // friendly, but cannot be helped
    EXPECT_EQ(HalfFor(false, true, false), SPELL_CAUTERIZING_FIRE_DAMAGE);
    EXPECT_EQ(HalfFor(false, false, false), 0u);                                // an enemy that cannot be attacked
}

TEST(EnchantCauterizingFlamesTest, OnlyTheTwoDamageSpellsHeal)
{
    using namespace CauterizingFlames;
    EXPECT_EQ(ClauseOfDamage(SPELL_HOLY_FIRE), CLAUSE_HOLY_FIRE);
    EXPECT_EQ(ClauseOfDamage(SPELL_CAUTERIZING_FIRE_DAMAGE), CLAUSE_CAUTERIZING_FIRE);
    for (uint32 other : { 0u, 585u, 133u, 47666u, uint32(SPELL_CAUTERIZING_FIRE), uint32(SPELL_CAUTERIZING_FIRE_HEAL),
        uint32(SPELL_CAUTERIZING_FLAMES_HEAL) })
        EXPECT_EQ(ClauseOfDamage(other), 0) << other;
}

TEST(EnchantCauterizingFlamesTest, AtonementDoesNotAnswerCauterizingFire)
{
    EXPECT_FALSE(Atonement::IsAtoningSpell(CauterizingFlames::SPELL_CAUTERIZING_FIRE));
    EXPECT_FALSE(Atonement::IsAtoningSpell(CauterizingFlames::SPELL_CAUTERIZING_FIRE_DAMAGE));
}

TEST(EnchantCauterizingFlamesTest, TheShares)
{
    using namespace CauterizingFlames;
    AllyHeal::Share const nearCaster = ShareOf(CLAUSE_HOLY_FIRE, 25);
    EXPECT_EQ(nearCaster.heal, SPELL_CAUTERIZING_FLAMES_HEAL);
    EXPECT_EQ(nearCaster.pct, 25);
    EXPECT_EQ(nearCaster.allies, 3u);
    EXPECT_FLOAT_EQ(nearCaster.range, 30.0f);
    EXPECT_TRUE(nearCaster.withCaster);
    EXPECT_FALSE(nearCaster.overTime);

    AllyHeal::Share const nearTarget = ShareOf(CLAUSE_CAUTERIZING_FIRE, 30);
    EXPECT_EQ(nearTarget.pct, 30);
    EXPECT_EQ(nearTarget.allies, 3u);
    EXPECT_FLOAT_EQ(nearTarget.range, 15.0f);
}
}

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

// Custom: classless enchants W5, Locust Ranger - pins the pure rules (EnchantLocustRanger.h). No Player or world is
// needed.

#include "EnchantLocustRanger.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantLocustRangerTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(LocustRanger::SPELL_LOCUST_RANGER_AURA,
              227210u + 20u * (ENCHANT_LOCUST_RANGER - ENCHANT_ARCANE_GUNSLINGER));
    EXPECT_EQ(LocustRanger::SPELL_LOCUST_SHOT, LocustRanger::SPELL_LOCUST_RANGER_AURA + 1);
    EXPECT_EQ(LocustRanger::SPELL_LOCUST_SHOT_TALENTS, LocustRanger::SPELL_LOCUST_RANGER_AURA + 2);
}

TEST(EnchantLocustRangerTest, TheSpecNumbers)
{
    EXPECT_EQ(LocustRanger::WEAPON_PCT, 120);
    EXPECT_EQ(LocustRanger::COOLDOWN_MS, 8000u);
    EXPECT_EQ(LocustRanger::CHIMERA_CUT_MS, 2000u);
    EXPECT_EQ(LocustRanger::LOCUST_SHOT_FLAG_1, 0x4u);
}

TEST(EnchantLocustRangerTest, TheChimeraCutNeedsTheClauseAndTheSting)
{
    EXPECT_EQ(LocustRanger::ChimeraCutMs(true, true), 2000u);
    EXPECT_EQ(LocustRanger::ChimeraCutMs(true, false), 0u);
    EXPECT_EQ(LocustRanger::ChimeraCutMs(false, true), 0u);
    EXPECT_EQ(LocustRanger::ChimeraCutMs(false, false), 0u);
}

TEST(EnchantLocustRangerTest, TheCopiedTalentsAreTheSteadyShotTalentsThatFit)
{
    // Precise Shots, Ferocious Inspiration, Survival Instincts, Focused Aim: every rank.
    for (uint32 rank : { 19454u, 19455u, 19456u, 34455u, 34459u, 34460u, 34494u, 34496u, 202091u, 53620u, 53621u,
             53622u })
        EXPECT_TRUE(LocustRanger::IsCopiedRank(rank)) << rank;

    // Never the Steady Shot d2 b29 procs or charges: Cobra Strikes, Wild Quiver, Master Marksman, Piercing Shots,
    // Cobra Shot, Precise Shots' and Efficiency's buffs, Serpent's Swiftness, Thrill of the Hunt, Hunting Party.
    for (uint32 other : { 53256u, 53215u, 34485u, 53234u, 53237u, 53238u, 201849u, 201850u, 201851u, 201811u,
             201946u, 201945u, 34466u, 34467u, 34468u, 34497u, 53290u, 56641u })
        EXPECT_FALSE(LocustRanger::IsCopiedRank(other)) << other;

    EXPECT_EQ(LocustRanger::CopiedTalentCount(0), 2u);
    EXPECT_EQ(LocustRanger::CopiedTalentCount(1), 1u);
    EXPECT_EQ(LocustRanger::CopiedTalentCount(2), 1u);
    EXPECT_EQ(LocustRanger::CopiedTalentCount(3), 0u);
}

TEST(EnchantLocustRangerTest, TheCopiedEffectIndices)
{
    EXPECT_EQ(LocustRanger::COPY_DAMAGE[0].effect, 0);    // Precise Shots effect 1
    EXPECT_EQ(LocustRanger::COPY_DAMAGE[1].effect, 2);    // Ferocious Inspiration effect 3
    EXPECT_EQ(LocustRanger::COPY_CRIT[0].effect, 1);      // Survival Instincts effect 2
    EXPECT_EQ(LocustRanger::COPY_PUSHBACK[0].effect, 0);  // Focused Aim effect 1
    EXPECT_TRUE(LocustRanger::IsLocustShot(227271));
    EXPECT_FALSE(LocustRanger::IsLocustShot(56641));
}
}

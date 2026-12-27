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

// Custom: classless enchants W4, Master of Shadows - pins the pure rules (EnchantMasterOfShadows.h). No Player or world
// is needed.

#include "EnchantMasterOfShadows.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;
using MasterOfShadows::Role;

TEST(EnchantMasterOfShadowsTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(MasterOfShadows::SPELL_MASTER_OF_SHADOWS_AURA,
              227030u + 20u * (ENCHANT_MASTER_OF_SHADOWS - ENCHANT_MASTER_OF_SHADOWS));
    EXPECT_EQ(MasterOfShadows::SPELL_SHADOW_STRIKE, 227031u);
    EXPECT_EQ(MasterOfShadows::SPELL_APPRENTICE_OF_SHADOWS, 227032u);
    EXPECT_EQ(MasterOfShadows::SPELL_MASTER_OF_SHADOWS_BUFF, 227033u);
}

TEST(EnchantMasterOfShadowsTest, OnlySinisterStrikeAndEviscerateHitsHaveARole)
{
    EXPECT_EQ(MasterOfShadows::RoleOf(1752), Role::SINISTER_STRIKE);
    EXPECT_EQ(MasterOfShadows::RoleOf(2098), Role::EVISCERATE);
    // Garrote and Rupture strike through their aura, not their hit; Envenom, Backstab, Hemorrhage and Mutilate not at
    // all.
    for (uint32 other : { 703u, 1943u, 32645u, 53u, 16511u, 1329u, 0u })
        EXPECT_EQ(MasterOfShadows::RoleOf(other), Role::NONE) << other;
}

TEST(EnchantMasterOfShadowsTest, OnlyGarroteAndRuptureStrikeOnANewAura)
{
    EXPECT_TRUE(MasterOfShadows::IsStrikingBleed(703));
    EXPECT_TRUE(MasterOfShadows::IsStrikingBleed(1943));
    // Rend, Deep Wounds, Disembowel and Hemorrhage are bleeds too, but not this enchant's.
    for (uint32 other : { 772u, 12721u, 227051u, 16511u, 1752u })
        EXPECT_FALSE(MasterOfShadows::IsStrikingBleed(other)) << other;
}

TEST(EnchantMasterOfShadowsTest, OnlyASinisterStrikeCritGainsAStack)
{
    EXPECT_TRUE(MasterOfShadows::GainsApprentice(Role::SINISTER_STRIKE, true));
    EXPECT_FALSE(MasterOfShadows::GainsApprentice(Role::SINISTER_STRIKE, false));
    EXPECT_FALSE(MasterOfShadows::GainsApprentice(Role::EVISCERATE, true));
    EXPECT_FALSE(MasterOfShadows::GainsApprentice(Role::NONE, true));
}

TEST(EnchantMasterOfShadowsTest, AFinisherSpendsOnlyAtFiveStacksAndNotTriggered)
{
    EXPECT_EQ(MasterOfShadows::APPRENTICE_MAX_STACKS, 5);
    for (uint8 stacks = 0; stacks < 5; ++stacks)
        EXPECT_FALSE(MasterOfShadows::Spends(stacks, false)) << int(stacks);
    EXPECT_TRUE(MasterOfShadows::Spends(5, false));
    EXPECT_FALSE(MasterOfShadows::Spends(5, true));
}

TEST(EnchantMasterOfShadowsTest, TheSinisterStrikeModifiersScaleTheStrike)
{
    // Improved Sinister Strike 2/2 (+90%) times Surprise Attacks 3/3 (+3%): 100 x 1.9 x 1.03 = 195.7.
    EXPECT_EQ(MasterOfShadows::ModifierPct(195.7f), 196);
    EXPECT_EQ(MasterOfShadows::ModifierPct(100.0f), 100);
    EXPECT_EQ(MasterOfShadows::ModifierPct(0.0f), 100);
    EXPECT_EQ(MasterOfShadows::ModifierPct(-5.0f), 100);

    EXPECT_EQ(MasterOfShadows::StrikeDamage(1000, 100), 1000);
    EXPECT_EQ(MasterOfShadows::StrikeDamage(1000, 196), 1960);
    // Not passed (0) counts as no modifier; no hit gives nothing.
    EXPECT_EQ(MasterOfShadows::StrikeDamage(1000, 0), 1000);
    EXPECT_EQ(MasterOfShadows::StrikeDamage(0, 196), 0);
    EXPECT_EQ(MasterOfShadows::StrikeDamage(-3, 196), 0);
}
}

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

// Custom: classless enchants W2, Prophet of Wrath - pins the pure rules (EnchantProphetOfWrath.h). No Player or world
// is needed.

#include "EnchantProphetOfWrath.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantProphetOfWrathTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ProphetOfWrath::SPELL_PROPHET_OF_WRATH_AURA,
              226600u + 20u * (ENCHANT_PROPHET_OF_WRATH - ENCHANT_ASTRAL_BOMBER));
    EXPECT_EQ(ProphetOfWrath::SPELL_PROPHET_OF_WRATH_WINDOW_AURA, ProphetOfWrath::SPELL_PROPHET_OF_WRATH_AURA + 1u);
    EXPECT_EQ(ProphetOfWrath::SPELL_PROPHET_OF_WRATH_WINDOW, ProphetOfWrath::SPELL_PROPHET_OF_WRATH_AURA + 2u);
}

TEST(EnchantProphetOfWrathTest, SmiteAndHolyFireCutTheCooldown)
{
    EXPECT_TRUE(ProphetOfWrath::CutsIllumination(585));
    EXPECT_TRUE(ProphetOfWrath::CutsIllumination(14914));
    EXPECT_FALSE(ProphetOfWrath::CutsIllumination(30451));     // Arcane Blast
    EXPECT_FALSE(ProphetOfWrath::CutsIllumination(879));       // Exorcism
    EXPECT_FALSE(ProphetOfWrath::CutsIllumination(47666));     // Penance's bolt
}

TEST(EnchantProphetOfWrathTest, ArcaneBlastAndTheMissileGetTheWindow)
{
    EXPECT_TRUE(ProphetOfWrath::IsWindowSpell(30451));
    EXPECT_TRUE(ProphetOfWrath::IsWindowSpell(7268));          // also Shadow Missile 226322, through OriginalOf
    EXPECT_FALSE(ProphetOfWrath::IsWindowSpell(5143));         // the channel deals no damage
    EXPECT_FALSE(ProphetOfWrath::IsWindowSpell(226322));       // only through OriginalOf
    EXPECT_FALSE(ProphetOfWrath::IsWindowSpell(585));
}

TEST(EnchantProphetOfWrathTest, TheWindowAddsHoly)
{
    EXPECT_EQ(ProphetOfWrath::WindowSchool(0x40), 0x42u);      // Arcane + Holy
    EXPECT_EQ(ProphetOfWrath::WindowSchool(0x20), 0x22u);      // Shadow + Holy (Shadow Missile)
    EXPECT_EQ(ProphetOfWrath::WindowSchool(0x02), 0x02u);
}

TEST(EnchantProphetOfWrathTest, OnlyHolyOnlyBonusesAreAddedByHand)
{
    uint32 const arcane = 0x40;
    uint32 const shadow = 0x20;
    EXPECT_TRUE(ProphetOfWrath::IsAddedSchoolBonus(0x02, arcane));     // a Holy bonus: added
    EXPECT_FALSE(ProphetOfWrath::IsAddedSchoolBonus(0x7E, arcane));    // every school: already counted once
    EXPECT_FALSE(ProphetOfWrath::IsAddedSchoolBonus(0x42, arcane));    // Arcane + Holy: already counted
    EXPECT_FALSE(ProphetOfWrath::IsAddedSchoolBonus(0x40, arcane));    // Arcane only: already counted
    EXPECT_FALSE(ProphetOfWrath::IsAddedSchoolBonus(0x20, arcane));    // Shadow: no part of the hit
    EXPECT_TRUE(ProphetOfWrath::IsAddedSchoolBonus(0x02, shadow));
    EXPECT_FALSE(ProphetOfWrath::IsAddedSchoolBonus(0x22, shadow));
}

TEST(EnchantProphetOfWrathTest, OnlyAWindowSpellOfAnotherSchoolNeedsTheCritHook)
{
    EXPECT_TRUE(ProphetOfWrath::NeedsCritDamageHook(7268, 0x20));      // Shadow Missile
    EXPECT_FALSE(ProphetOfWrath::NeedsCritDamageHook(7268, 0x40));     // Arcane Missile: the aura sees it
    EXPECT_FALSE(ProphetOfWrath::NeedsCritDamageHook(30451, 0x40));
    EXPECT_FALSE(ProphetOfWrath::NeedsCritDamageHook(686, 0x20));      // Shadow Bolt: not a window spell
}

TEST(EnchantProphetOfWrathTest, EachHitAddsHalfASecondUpToFifteen)
{
    int32 const base = 15000;
    int32 max = base;
    int32 hits = 0;
    while (int32 const extend = ProphetOfWrath::ExtensionMs(max, base))
    {
        EXPECT_EQ(extend, ProphetOfWrath::EXTEND_MS);
        max += extend;
        ++hits;
    }
    EXPECT_EQ(hits, 30);
    EXPECT_EQ(max, base + ProphetOfWrath::CAP_MS);
    EXPECT_EQ(ProphetOfWrath::ExtensionMs(max, base), 0);
}

TEST(EnchantProphetOfWrathTest, TheLastHitFillsOnlyTheRoomLeft)
{
    EXPECT_EQ(ProphetOfWrath::ExtensionMs(15000 + 14800, 15000), 200);
    EXPECT_EQ(ProphetOfWrath::ExtensionMs(15000 + 16000, 15000), 0);
}

TEST(EnchantProphetOfWrathTest, ANewApplicationStartsAFreshCap)
{
    EXPECT_EQ(ProphetOfWrath::ExtensionMs(15000, 15000), ProphetOfWrath::EXTEND_MS);
    EXPECT_EQ(ProphetOfWrath::ExtensionMs(0, 15000), 0);
    EXPECT_EQ(ProphetOfWrath::ExtensionMs(15000, 0), 0);
}
}

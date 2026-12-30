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

// Custom: classless enchants W10, Steward of Eternity - pins the pure rules (EnchantStewardOfEternity.h). No Player or
// world is needed.

#include "EnchantDamageStore.h"
#include "EnchantStewardOfEternity.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantStewardOfEternityTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(StewardOfEternity::SPELL_STEWARD_OF_ETERNITY_AURA,
              228200u + 20u * (ENCHANT_STEWARD_OF_ETERNITY - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantStewardOfEternityTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(StewardOfEternity::CLAUSE_HEALS, 1);
    EXPECT_EQ(StewardOfEternity::CLAUSE_ETERNITY, 2);
}

TEST(EnchantStewardOfEternityTest, TheRegenerationGoesBelowZero)
{
    EXPECT_EQ(StewardOfEternity::RegenerationPct(0), 100);
    EXPECT_EQ(StewardOfEternity::RegenerationPct(1), 80);
    EXPECT_EQ(StewardOfEternity::RegenerationPct(4), 20);
    EXPECT_EQ(StewardOfEternity::RegenerationPct(5), 0);
    EXPECT_EQ(StewardOfEternity::RegenerationPct(6), -20);
    EXPECT_EQ(StewardOfEternity::RegenerationPct(20), -300);

    // The written field: no floor at 10 per second, or the bar never drains (review B, H1)
    auto const written = [](uint32 stacks)
    {
        return StewardOfEternity::EnergyRegenModifier(10.0f * StewardOfEternity::RegenerationPct(stacks) / 100.0f);
    };
    EXPECT_FLOAT_EQ(written(1) + 10.0f, 8.0f);
    EXPECT_FLOAT_EQ(written(5) + 10.0f, 0.0f);
    EXPECT_FLOAT_EQ(written(6) + 10.0f, -2.0f);
    EXPECT_FLOAT_EQ(written(20) + 10.0f, -30.0f);
}

TEST(EnchantStewardOfEternityTest, AlignOnTheTimeBoundAllyAddsTwoStacks)
{
    EXPECT_EQ(StewardOfEternity::StacksFor(true, true, false), 2u);
    EXPECT_EQ(StewardOfEternity::StacksFor(true, false, false), 1u);
    EXPECT_EQ(StewardOfEternity::StacksFor(false, true, false), 1u);    // Time-bind and Synchronize
    EXPECT_EQ(StewardOfEternity::StacksFor(false, false, false), 1u);
}

TEST(EnchantStewardOfEternityTest, NoStackIsAddedDuringEternity)
{
    EXPECT_EQ(StewardOfEternity::StacksFor(true, true, true), 0u);
    EXPECT_EQ(StewardOfEternity::StacksFor(false, false, true), 0u);
}

TEST(EnchantStewardOfEternityTest, OnlyAnEmptyBarWithStacksReleases)
{
    EXPECT_TRUE(StewardOfEternity::Releases(0, 1, true, false));
    EXPECT_TRUE(StewardOfEternity::Releases(0, 20, true, false));
    EXPECT_FALSE(StewardOfEternity::Releases(1, 20, true, false));
    EXPECT_FALSE(StewardOfEternity::Releases(0, 0, true, false));
    EXPECT_FALSE(StewardOfEternity::Releases(0, 5, false, false));      // dead
    EXPECT_FALSE(StewardOfEternity::Releases(0, 5, true, true));        // one runs
}

TEST(EnchantStewardOfEternityTest, MoreStacksMakeEternityLongerAndStronger)
{
    EXPECT_EQ(StewardOfEternity::EternityMs(1), 2600);
    EXPECT_EQ(StewardOfEternity::EternityMs(5), 5000);
    EXPECT_EQ(StewardOfEternity::EternityMs(20), 14000);
    EXPECT_EQ(StewardOfEternity::EternityBonusPct(1), 25);
    EXPECT_EQ(StewardOfEternity::EternityBonusPct(5), 125);
    EXPECT_EQ(StewardOfEternity::EternityBonusPct(20), 500);
}

TEST(EnchantStewardOfEternityTest, AWaveRestoresAPartOfTheMissingMana)
{
    EXPECT_EQ(StewardOfEternity::ManaPerWave(0, 10000), 500u);
    EXPECT_EQ(StewardOfEternity::ManaPerWave(6000, 10000), 200u);
    EXPECT_EQ(StewardOfEternity::ManaPerWave(10000, 10000), 0u);
    EXPECT_EQ(StewardOfEternity::ManaPerWave(10001, 10000), 0u);
}

TEST(EnchantStewardOfEternityTest, MoreThanFiveAlliesShareTheTotal)
{
    for (uint32 allies = 1; allies <= 5; ++allies)
        EXPECT_EQ(StewardOfEternity::SharePct(allies), 100);

    EXPECT_EQ(StewardOfEternity::SharePct(6), 83);
    EXPECT_EQ(StewardOfEternity::SharePct(10), 50);
    EXPECT_EQ(StewardOfEternity::SharePct(20), 25);
    EXPECT_EQ(StewardOfEternity::SharePct(0), 100);
}

TEST(EnchantStewardOfEternityTest, AWaveSharesLikeSynchronize)
{
    EXPECT_EQ(StewardOfEternity::WavePct(25, 1), 125);
    EXPECT_EQ(StewardOfEternity::WavePct(500, 5), 600);
    EXPECT_EQ(StewardOfEternity::WavePct(500, 6), 498);
    EXPECT_EQ(StewardOfEternity::WavePct(500, 10), 300);
    EXPECT_EQ(StewardOfEternity::WavePct(500, 20), 150);
}

TEST(EnchantStewardOfEternityTest, AHealWithoutAPercentIsWhole)
{
    EXPECT_EQ(StewardOfEternity::ScaleHeal(1000, 0), 1000);
    EXPECT_EQ(StewardOfEternity::ScaleHeal(1000, 50), 500);
    EXPECT_EQ(StewardOfEternity::ScaleHeal(1000, 600), 6000);
    EXPECT_EQ(StewardOfEternity::ScaleHeal(1000000, 600), 6000000);
}

TEST(EnchantStewardOfEternityTest, ThePayoutTakesTheTakenModifiersOnce)
{
    EXPECT_EQ(StewardOfEternity::AsRenew(1000, 1000, 1000), 1000u);
    EXPECT_EQ(StewardOfEternity::AsRenew(1000, 1100, 1000), 1100u);     // Grace on the button's part only
    EXPECT_EQ(StewardOfEternity::AsRenew(1000, 600, 500), 1200u);       // a healing debuff comes back with the ticks
    EXPECT_EQ(StewardOfEternity::AsRenew(1000, 0, 0), 0u);
}

TEST(EnchantStewardOfEternityTest, EmpoweredRenewHealsAPartAtOnce)
{
    EXPECT_EQ(StewardOfEternity::InstantHeal(4000, 25), 1000);
    EXPECT_EQ(StewardOfEternity::InstantHeal(4000, 0), 0);      // the first two ranks
    EXPECT_EQ(StewardOfEternity::InstantHeal(4000, -1), 0);
    EXPECT_EQ(StewardOfEternity::InstantHeal(0, 25), 0);
}

TEST(EnchantStewardOfEternityTest, TheBondPaysAtItsTimeOnly)
{
    EXPECT_TRUE(DamageStore::Pays(false, true));
    EXPECT_FALSE(DamageStore::Pays(false, false));      // death, a cancel, the enchant's end
    EXPECT_EQ(DamageStore::Share(10000, StewardOfEternity::TIME_BIND_STORE_PCT), 3000u);
}
}

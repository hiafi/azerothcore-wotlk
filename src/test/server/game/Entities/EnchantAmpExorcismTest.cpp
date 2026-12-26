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

// Custom: classless enchants W3, Purging Fire - pins the pure rules (EnchantAmpExorcism.h). No Player or world is
// needed.

#include "EnchantAmpExorcism.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpExorcismTest, TheSpellsStartTheirIdBlock)
{
    EXPECT_EQ(AmpExorcism::SPELL_AMP_EXORCISM_AURA,
              227010u + 10u * (ENCHANT_AMP_EXORCISM - ENCHANT_AMP_LIGHTNING_BOLT));
    EXPECT_EQ(AmpExorcism::SPELL_AMP_EXORCISM_BUFF, AmpExorcism::SPELL_AMP_EXORCISM_AURA + 1u);
}

TEST(EnchantAmpExorcismTest, HolyFireGrantsAndExorcismSpends)
{
    EXPECT_EQ(AmpExorcism::OnCast(14914), AmpExorcism::CastEffect::Grant);
    EXPECT_EQ(AmpExorcism::OnCast(879), AmpExorcism::CastEffect::Spend);
}

TEST(EnchantAmpExorcismTest, OtherCastsDoNothing)
{
    EXPECT_EQ(AmpExorcism::OnCast(585), AmpExorcism::CastEffect::None);      // Smite
    EXPECT_EQ(AmpExorcism::OnCast(20473), AmpExorcism::CastEffect::None);    // Holy Shock
    EXPECT_EQ(AmpExorcism::OnCast(48801), AmpExorcism::CastEffect::None);    // an old Exorcism rank nobody learns
    EXPECT_EQ(AmpExorcism::OnCast(AmpExorcism::SPELL_AMP_EXORCISM_BUFF), AmpExorcism::CastEffect::None);
    EXPECT_EQ(AmpExorcism::OnCast(0), AmpExorcism::CastEffect::None);
}
}

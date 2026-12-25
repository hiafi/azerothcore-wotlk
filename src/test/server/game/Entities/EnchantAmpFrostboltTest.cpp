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

// Custom: classless enchants W1, Quickening Frost - pins the pure rules (EnchantAmpFrostbolt.h). No Player or world is
// needed.

#include "EnchantAmpFrostbolt.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantAmpFrostboltTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(AmpFrostbolt::SPELL_AMP_FROSTBOLT_AURA,
              226900u + 10u * (ENCHANT_AMP_FROSTBOLT - ENCHANT_AMP_SHADOW_BOLT));
    EXPECT_EQ(AmpFrostbolt::SPELL_AMP_FROSTBOLT_BUFF, AmpFrostbolt::SPELL_AMP_FROSTBOLT_AURA + 1);
}

// Only a Frostbolt crit grants the buff; the script passes OriginalOf, so a spell that counts as Frostbolt grants too.
TEST(EnchantAmpFrostboltTest, OnlyAFrostboltCritGrants)
{
    EXPECT_TRUE(AmpFrostbolt::GrantsBuff(116, true));
    EXPECT_FALSE(AmpFrostbolt::GrantsBuff(116, false));
    EXPECT_FALSE(AmpFrostbolt::GrantsBuff(30455, true));   // Ice Lance
    EXPECT_FALSE(AmpFrostbolt::GrantsBuff(59638, true));   // Mirror Image's Frostbolt
}
}

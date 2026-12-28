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

// Custom: classless enchants W6, Storm Crusader - pins the pure rules (EnchantRetEnh.h). No Player or world is needed.

#include "EnchantRetEnh.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantRetEnhTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(RetEnh::SPELL_RET_ENH_AURA,
              227350u + 20u * (ENCHANT_RET_ENH - ENCHANT_TEMPLAR_OF_FLAME));
}

TEST(EnchantRetEnhTest, IdsAndClauses)
{
    EXPECT_EQ(RetEnh::SPELL_STORMSTRIKE, 17364u);
    EXPECT_EQ(RetEnh::SPELL_MAELSTROM_WEAPON_BUFF, 53817u);
    EXPECT_EQ(RetEnh::CLAUSE_SEAL, 1);
    EXPECT_EQ(RetEnh::CLAUSE_ART_OF_WAR, 2);
}

TEST(EnchantRetEnhTest, StormstrikeAddsOneSealStackOnlyWithAnActiveSeal)
{
    EXPECT_EQ(RetEnh::SealStacksFromStormstrike(true), 1);
    EXPECT_EQ(RetEnh::SealStacksFromStormstrike(false), 0);
}

TEST(EnchantRetEnhTest, ArtOfWarGivesTwoMaelstromOnlyWithTheTalent)
{
    EXPECT_EQ(RetEnh::MaelstromFromArtOfWar(true), 2);
    EXPECT_EQ(RetEnh::MaelstromFromArtOfWar(false), 0);
}
}

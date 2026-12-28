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

// Custom: classless enchants W6, Molten Earth - pins the pure rules (EnchantMoltenEarth.h). No Player or world is
// needed.

#include "EnchantMoltenEarth.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantMoltenEarthTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(MoltenEarth::SPELL_MOLTEN_EARTH_AURA,
              227350u + 20u * (ENCHANT_MOLTEN_EARTH - ENCHANT_TEMPLAR_OF_FLAME));
    EXPECT_EQ(MoltenEarth::SPELL_MOLTEN_EARTH_PATCH, MoltenEarth::SPELL_MOLTEN_EARTH_AURA + 1);
    EXPECT_EQ(MoltenEarth::SPELL_SUPER_HEATED_SHAMAN, MoltenEarth::SPELL_MOLTEN_EARTH_AURA + 4);
}

constexpr uint32 FIRE = 0x4, FROST = 0x10, FROSTFIRE = 0x14, NATURE = 0x8;

TEST(EnchantMoltenEarthTest, FireSpellCritsGrantSuperHot)
{
    EXPECT_TRUE(MoltenEarth::GrantsSuperHot(51505, 51505, FIRE, true));     // Lava Burst
    EXPECT_TRUE(MoltenEarth::GrantsSuperHot(133, 133, FIRE, true));         // Fireball
    EXPECT_TRUE(MoltenEarth::GrantsSuperHot(44614, 44614, FROSTFIRE, true)); // Frostfire Bolt
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(133, 133, FIRE, false));       // no crit
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(116, 116, FROST, true));       // Frostbolt
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(403, 403, NATURE, true));      // Lightning Bolt
}

TEST(EnchantMoltenEarthTest, FlametongueLavaLashAndThePatchNeverGrantSuperHot)
{
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(MoltenEarth::SPELL_FLAMETONGUE_ATTACK,
        MoltenEarth::SPELL_FLAMETONGUE_ATTACK, FIRE, true));
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(MoltenEarth::SPELL_FLAMETONGUE_ATTACK_STOCK,
        MoltenEarth::SPELL_FLAMETONGUE_ATTACK_STOCK, FIRE, true));
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(MoltenEarth::SPELL_LAVA_LASH, MoltenEarth::SPELL_LAVA_LASH, FIRE,
        true));
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(227471, MoltenEarth::SPELL_LAVA_LASH, FIRE, true)); // Lava Sweep
    EXPECT_FALSE(MoltenEarth::GrantsSuperHot(MoltenEarth::SPELL_MOLTEN_EARTH_PATCH,
        MoltenEarth::SPELL_MOLTEN_EARTH_PATCH, FIRE, true));
}

TEST(EnchantMoltenEarthTest, SuperHotRaisesTheLashByItsPercent)
{
    EXPECT_EQ(MoltenEarth::SuperHotDamage(1000, 30), 1300);
    EXPECT_EQ(MoltenEarth::SuperHotDamage(1000, 0), 1000);
    EXPECT_EQ(MoltenEarth::SuperHotDamage(1000, -30), 1000);
    EXPECT_EQ(MoltenEarth::SuperHotDamage(0, 30), 0);
}

TEST(EnchantMoltenEarthTest, TheTwoHalvesOfSuperHeatedArePartners)
{
    EXPECT_EQ(MoltenEarth::SuperHeatedPartner(MoltenEarth::SPELL_SUPER_HEATED),
              uint32(MoltenEarth::SPELL_SUPER_HEATED_SHAMAN));
    EXPECT_EQ(MoltenEarth::SuperHeatedPartner(MoltenEarth::SPELL_SUPER_HEATED_SHAMAN),
              uint32(MoltenEarth::SPELL_SUPER_HEATED));
    EXPECT_EQ(MoltenEarth::SuperHeatedPartner(MoltenEarth::SPELL_SUPER_HOT), 0u);
}

TEST(EnchantMoltenEarthTest, OnePatchPerCastOnTheMainTargetWhereTheLashLanded)
{
    EXPECT_TRUE(MoltenEarth::LeavesPatch(true, true, false));
    EXPECT_FALSE(MoltenEarth::LeavesPatch(false, true, false));    // dodged, parried, missed
    EXPECT_FALSE(MoltenEarth::LeavesPatch(true, false, false));    // Lava Sweep's other targets
    EXPECT_FALSE(MoltenEarth::LeavesPatch(true, true, true));      // already left this cast
}
}

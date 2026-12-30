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

// Custom: classless enchants W10, Forbidden Technique - pins the pure rules (EnchantForbiddenTechnique.h). No Player
// or world is needed.

#include "EnchantForbiddenTechnique.h"
#include "MysticEnchants.h"
#include "gtest/gtest.h"

namespace
{
using namespace MysticEnchants;

TEST(EnchantForbiddenTechniqueTest, TheAuraStartsItsIdBlock)
{
    EXPECT_EQ(ForbiddenTechnique::SPELL_FORBIDDEN_TECHNIQUE_AURA,
              228200u + 20u * (ENCHANT_FORBIDDEN_TECHNIQUE - ENCHANT_FORBIDDEN_TECHNIQUE));
}

TEST(EnchantForbiddenTechniqueTest, TheClausesKeepTheirNumbers)
{
    EXPECT_EQ(ForbiddenTechnique::CLAUSE_TECHNIQUE, 1);
}
TEST(EnchantForbiddenTechniqueTest, TheSpells)
{
    EXPECT_EQ(ForbiddenTechnique::SPELL_FORBIDDEN_TECHNIQUE, 228201u);
    EXPECT_EQ(ForbiddenTechnique::SPELL_FORBIDDEN_DANCE, 228202u);
    EXPECT_EQ(ForbiddenTechnique::SPELL_DUSK_DAGGER, 228203u);
}

TEST(EnchantForbiddenTechniqueTest, TheShotIsRefused)
{
    using ForbiddenTechnique::CheckShot;
    ForbiddenTechnique::Situation const fine;
    EXPECT_EQ(CheckShot(fine), SPELL_CAST_OK);

    ForbiddenTechnique::Situation off;
    off.clauseActive = false;
    EXPECT_EQ(CheckShot(off), SPELL_FAILED_SPELL_UNAVAILABLE);

    ForbiddenTechnique::Situation dancing;
    dancing.dancing = true;
    EXPECT_EQ(CheckShot(dancing), SPELL_FAILED_NOT_READY);

    ForbiddenTechnique::Situation vehicle;
    vehicle.inVehicle = true;
    EXPECT_EQ(CheckShot(vehicle), SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW);

    ForbiddenTechnique::Situation boat;
    boat.onTransport = true;
    EXPECT_EQ(CheckShot(boat), SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW);
}

TEST(EnchantForbiddenTechniqueTest, OnlyALivingTargetTakesThePlayerThere)
{
    using ForbiddenTechnique::StepsIn;
    ForbiddenTechnique::Situation const fine;
    EXPECT_TRUE(StepsIn(fine, true, true, false));
    EXPECT_FALSE(StepsIn(fine, false, true, false));    // the player died while the shot flew
    EXPECT_FALSE(StepsIn(fine, true, false, false));    // the shot killed the target
    EXPECT_FALSE(StepsIn(fine, true, true, true));      // another teleport is under way

    // What changed while the shot flew counts
    ForbiddenTechnique::Situation now;
    now.clauseActive = false;
    EXPECT_FALSE(StepsIn(now, true, true, false));
    now = {};
    now.inVehicle = true;
    EXPECT_FALSE(StepsIn(now, true, true, false));
    now = {};
    now.onTransport = true;
    EXPECT_FALSE(StepsIn(now, true, true, false));
    now = {};
    now.dancing = true;
    EXPECT_FALSE(StepsIn(now, true, true, false));
}

TEST(EnchantForbiddenTechniqueTest, OnlyAnOwnAmbushInTheDanceThrowsADagger)
{
    using ForbiddenTechnique::ThrowsDagger;
    constexpr uint32 AMBUSH = ForbiddenTechnique::SPELL_AMBUSH;
    EXPECT_TRUE(ThrowsDagger(AMBUSH, false, true, true, true));
    EXPECT_FALSE(ThrowsDagger(53, false, true, true, true));            // Backstab
    EXPECT_FALSE(ThrowsDagger(ForbiddenTechnique::SPELL_DUSK_DAGGER, true, true, true, true));
    EXPECT_FALSE(ThrowsDagger(AMBUSH, true, true, true, true));         // cast by a script
    EXPECT_FALSE(ThrowsDagger(AMBUSH, false, false, true, true));       // a plain Shadow Dance
    EXPECT_FALSE(ThrowsDagger(AMBUSH, false, true, false, true));
    EXPECT_FALSE(ThrowsDagger(AMBUSH, false, true, true, false));
}

}

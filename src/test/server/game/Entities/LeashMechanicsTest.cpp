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

// Custom: world-bosses-t1-build CORE-L (handoff section 3.2.4) - pins LeashMechanics::Resolve.

#include "IntegrationTestFixture.h"
#include "LeashMechanics.h"
#include "Position.h"
#include "gtest/gtest.h"

namespace
{

constexpr uint32 BOSS_ENTRY = 6109;  // Azuregos; any entry works, the override is keyed on the object
constexpr uint32 OTHER_ENTRY = 12397; // Lord Kazzak
constexpr float SENTINEL = -1.0f;

class LeashMechanicsTest : public IntegrationTestFixture
{
protected:
    // Resolve's outputs start at a sentinel so a false return can be checked to leave them untouched.
    struct Out
    {
        float x = SENTINEL;
        float y = SENTINEL;
        float z = SENTINEL;
        float radius = SENTINEL;
    };

    static bool Resolve(TestCreature const* creature, Out& out)
    {
        return LeashMechanics::Resolve(creature, out.x, out.y, out.z, out.radius);
    }

    static void ExpectUntouched(Out const& out)
    {
        EXPECT_FLOAT_EQ(out.x, SENTINEL);
        EXPECT_FLOAT_EQ(out.y, SENTINEL);
        EXPECT_FLOAT_EQ(out.z, SENTINEL);
        EXPECT_FLOAT_EQ(out.radius, SENTINEL);
    }
};

// No override: stock leash (Resolve false, outputs untouched)
// cppcheck-suppress syntaxError
TEST_F(LeashMechanicsTest, NoOverrideIsStock)
{
    TestCreature* boss = CreateTestCreature(1, BOSS_ENTRY, TEST_FACTION_HOSTILE_TO_ALL);

    Out out;
    EXPECT_FALSE(Resolve(boss, out));
    ExpectUntouched(out);
}

// Override: anchor (the pull point) and radius come back exactly
// cppcheck-suppress syntaxError
TEST_F(LeashMechanicsTest, OverrideReturnsAnchorAndRadius)
{
    TestCreature* boss = CreateTestCreature(1, BOSS_ENTRY, TEST_FACTION_HOSTILE_TO_ALL);

    LeashMechanics::Set(boss, Position(2617.5f, -5870.25f, 104.75f, 1.5f), 50.0f);

    Out out;
    ASSERT_TRUE(Resolve(boss, out));
    EXPECT_FLOAT_EQ(out.x, 2617.5f);
    EXPECT_FLOAT_EQ(out.y, -5870.25f);
    EXPECT_FLOAT_EQ(out.z, 104.75f);
    EXPECT_FLOAT_EQ(out.radius, 50.0f);
}

// A second Set replaces the first (a re-pull after a reset latches a new point)
// cppcheck-suppress syntaxError
TEST_F(LeashMechanicsTest, SetReplacesEarlierOverride)
{
    TestCreature* boss = CreateTestCreature(1, BOSS_ENTRY, TEST_FACTION_HOSTILE_TO_ALL);

    LeashMechanics::Set(boss, Position(10.0f, 20.0f, 30.0f), 50.0f);
    LeashMechanics::Set(boss, Position(-1.0f, -2.0f, -3.0f), 40.0f);

    Out out;
    ASSERT_TRUE(Resolve(boss, out));
    EXPECT_FLOAT_EQ(out.x, -1.0f);
    EXPECT_FLOAT_EQ(out.y, -2.0f);
    EXPECT_FLOAT_EQ(out.z, -3.0f);
    EXPECT_FLOAT_EQ(out.radius, 40.0f);
}

// Clear (evade, death, reset) restores the stock leash; a second Clear is harmless
// cppcheck-suppress syntaxError
TEST_F(LeashMechanicsTest, ClearRestoresStock)
{
    TestCreature* boss = CreateTestCreature(1, BOSS_ENTRY, TEST_FACTION_HOSTILE_TO_ALL);

    LeashMechanics::Set(boss, Position(10.0f, 20.0f, 30.0f), 50.0f);
    LeashMechanics::Clear(boss);

    Out out;
    EXPECT_FALSE(Resolve(boss, out));
    ExpectUntouched(out);

    LeashMechanics::Clear(boss);
    EXPECT_FALSE(Resolve(boss, out));
}

// A radius <= 0 never installs an override and clears an existing one
// cppcheck-suppress syntaxError
TEST_F(LeashMechanicsTest, NonPositiveRadiusClears)
{
    TestCreature* boss = CreateTestCreature(1, BOSS_ENTRY, TEST_FACTION_HOSTILE_TO_ALL);

    Out out;
    LeashMechanics::Set(boss, Position(10.0f, 20.0f, 30.0f), 0.0f);
    EXPECT_FALSE(Resolve(boss, out));

    LeashMechanics::Set(boss, Position(10.0f, 20.0f, 30.0f), 50.0f);
    LeashMechanics::Set(boss, Position(10.0f, 20.0f, 30.0f), -5.0f);
    EXPECT_FALSE(Resolve(boss, out));
    ExpectUntouched(out);
}

// The override is per creature: a neighbor keeps the stock leash
// cppcheck-suppress syntaxError
TEST_F(LeashMechanicsTest, OverrideIsPerCreature)
{
    TestCreature* boss = CreateTestCreature(1, BOSS_ENTRY, TEST_FACTION_HOSTILE_TO_ALL);
    TestCreature* neighbor = CreateTestCreature(2, OTHER_ENTRY, TEST_FACTION_HOSTILE_TO_ALL);

    LeashMechanics::Set(boss, Position(10.0f, 20.0f, 30.0f), 50.0f);

    Out bossOut;
    Out neighborOut;
    EXPECT_TRUE(Resolve(boss, bossOut));
    EXPECT_FALSE(Resolve(neighbor, neighborOut));
    ExpectUntouched(neighborOut);
}

// Null input is a no-op everywhere
// cppcheck-suppress syntaxError
TEST_F(LeashMechanicsTest, NullCreatureIsNoOp)
{
    LeashMechanics::Set(nullptr, Position(10.0f, 20.0f, 30.0f), 50.0f);
    LeashMechanics::Clear(nullptr);

    Out out;
    EXPECT_FALSE(LeashMechanics::Resolve(nullptr, out.x, out.y, out.z, out.radius));
    ExpectUntouched(out);
}

} // namespace

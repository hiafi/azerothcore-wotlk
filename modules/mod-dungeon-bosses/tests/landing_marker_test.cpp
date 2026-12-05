// Host tests for core's "land in front" marker (src/server/game/Entities/Unit/LandingMechanics.h, dungeon-test-pass
// HEROIC-8 fix B): the pure angle rules every rear dest uses on a marked target (back, back-left and back-right
// mirrored to the front; front and side directions unchanged), and Crowd Pummeler's case: the stock Shadowstep /
// Ambush landing behind him is the open air of gn2-r9 (stranded), the marked landing in front is pocket floor.
#include "CrowdPummelerLogic.h"
#include "LandingMechanics.h"
#include "check.h"
#include <cmath>

using namespace GnomereganRework;
using namespace GnomerPummeler;

namespace
{
    float constexpr kPiF = LandingMechanics::PI_F;

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // The same direction (mod 2 pi).
    bool SameAngle(float a, float b)
    {
        return Near(std::cos(a), std::cos(b), 1e-4f) && Near(std::sin(a), std::sin(b), 1e-4f);
    }

    void TestAngles()
    {
        using namespace LandingMechanics;
        // SpellImplicitTargetInfo::CalcDirectionAngle's rear directions.
        float const back = kPiF;
        float const backLeft = 3.f * kPiF / 4.f;
        float const backRight = -3.f * kPiF / 4.f;
        CHECK(IsRearAngle(back) && IsRearAngle(backLeft) && IsRearAngle(backRight));
        CHECK(!IsRearAngle(0.f) && !IsRearAngle(kPiF / 4.f) && !IsRearAngle(-kPiF / 4.f));
        CHECK(!IsRearAngle(kPiF / 2.f) && !IsRearAngle(-kPiF / 2.f));     // the sides stay sides

        CHECK(SameAngle(FrontAngle(back), 0.f));
        CHECK(SameAngle(FrontAngle(backLeft), kPiF / 4.f));             // back-left -> front-left
        CHECK(SameAngle(FrontAngle(backRight), -kPiF / 4.f));           // back-right -> front-right
        CHECK(SameAngle(FrontAngle(kPiF / 4.f), kPiF / 4.f));
        CHECK(SameAngle(FrontAngle(kPiF / 2.f), kPiF / 2.f));

        // Unmarked: every direction as stock.
        for (float a : { back, backLeft, backRight, 0.f, kPiF / 2.f })
            CHECK(SameAngle(LandingAngle(a, false), a));
        // Marked: never behind.
        for (float a = -kPiF; a <= kPiF; a += 0.05f)
            CHECK(std::cos(LandingAngle(a, true)) >= -1e-3f);

        // A target at the origin facing east (0): behind is west, in front east.
        float x = 0.f;
        float y = 0.f;
        LandingPoint(0.f, 0.f, 0.f, 5.f, back, false, x, y);
        CHECK(Near(x, -5.f) && Near(y, 0.f));
        LandingPoint(0.f, 0.f, 0.f, 5.f, back, true, x, y);
        CHECK(Near(x, 5.f) && Near(y, 0.f));
    }

    // gn2-r9: Ambush teleport 203726 (radius index 7: 2 yd, plus his bounding radius 10 = 12 yd) behind his facing
    // 2.975 put the rogue at (-871.7, 361.3) in the air over the lower room. In front, the same 12 yd is pocket floor
    // (the core walks the collision to it from the caster, so it stays on the floor whatever the raycast clips).
    void TestPummeler()
    {
        Point3 const& spot = kPummelerSpot;
        float const dist = 2.f + Tune::kCombatReachYd;
        float x = 0.f;
        float y = 0.f;
        LandingMechanics::LandingPoint(spot.x, spot.y, spot.o, dist, kPiF, false, x, y);
        CHECK(Near(x, -871.7f, 0.2f) && Near(y, 361.3f, 0.2f));
        CHECK(StrandedOffThePocket(x, y, spot.z));
        CHECK(PastGlassFace(x, y));

        LandingMechanics::LandingPoint(spot.x, spot.y, spot.o, dist, kPiF, true, x, y);
        CHECK(!PastGlassFace(x, y));
        CHECK(PocketArena().Contains({ x, y }, kPocketFloorZ));
        CHECK(FromThePocket(x, y, kPocketFloorZ));
        CHECK(!StrandedOffThePocket(x, y, kPocketFloorZ));

        // Kill Command's fallback (both reaches: 10 + a pet's 1.5) and Feral Charge - Cat land in front too.
        for (float d : { 11.5f, 4.f + Tune::kCombatReachYd })
        {
            LandingMechanics::LandingPoint(spot.x, spot.y, spot.o, d, kPiF, true, x, y);
            CHECK(PocketArena().Contains({ x, y }, kPocketFloorZ));
        }
    }
}

int main()
{
    TestAngles();
    TestPummeler();
    return Report("landing_marker_test");
}

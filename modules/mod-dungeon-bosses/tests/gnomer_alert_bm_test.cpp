// STAGE-HEROIC-11 fixes A and B (diag 10 sections 4, 10): the Mobile Alert System heroic's bots on mod-boss-mechanics'
// own solver. tr-20261204-214107-1's tank stood at (-772.0, 210.2), 21 yd out on the approach arm, when the 8 s late
// look-ahead step covered him 29 degrees deep: with the light's 30 yd sector the tip was his nearest edge, the
// start-hazard rule refused every way in, and the exposure-first Fallback took the tip past the 28 yd strict floor.
// The scene as the bot view builds it: the two lit cones (30 degrees, 30 yd, posed at the facing and +-15 degrees,
// BossMechanics.Bots.FacingSlackDeg) and the two look-ahead sectors (SweptSector of the 5.5 s window), hot now and
// for good, every one Within the heroic strict floor (StrictFloorPolygon, 28 yd). The ground is the hall polygon.
//   A (60 yd sectors): the clean pass finds the side exit on the floor.
//   B (InsideFirst on the strict bounds): with the old 30 yd sectors, the target lies on the floor.
// Needs BM_SRC (tests/run.sh builds it beside gnomer_plate_plan_bm_test).
#include "DungeonKitLightLogic.h"
#include "MechanicSolver.h"
#include "MobileAlertSystemLogic.h"
#include "check.h"
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

using namespace BossMechanics;
using Geo::Pose;
using Geo::Vec3;
using Solver::Hazard;
using Solver::Input;
using Solver::Outcome;
using Solver::Plan;
using Ms = std::chrono::milliseconds;
namespace GA = GnomerAlert;
namespace GR = GnomereganRework;

namespace
{
    constexpr float kMargin = 0.75f;            // BossMechanics.Bots.SafetyMarginYd
    constexpr float kFacingSlackDeg = 15.f;     // BossMechanics.Bots.FacingSlackDeg
    Ms const kNow{ 100000 };
    float const kZ = GR::kAlertSystemSpawn.z;
    float const kRad = DungeonKit::kPi / 180.f;

    DungeonKit::Vec2 Flat(Vec3 const& p)
    {
        return { p.x, p.y };
    }

    float FromSpot(Vec3 const& p)
    {
        return std::hypot(p.x - GR::kAlertSystemSpawn.x, p.y - GR::kAlertSystemSpawn.y);
    }

    // The hall's floor: straight walks that stay on it (a path that leaves it, past a wall, is none).
    struct HallOracle : Solver::PathOracle
    {
        DungeonKit::Arena hall = GR::HallArena();

        bool OnFloor(Vec3 const& p) const { return hall.Contains(Flat(p), kZ); }

        bool LineOnFloor(Vec3 const& a, Vec3 const& b) const
        {
            float const len = std::hypot(b.x - a.x, b.y - a.y);
            int const steps = std::max(1, static_cast<int>(std::ceil(len / 0.25f)));
            for (int k = 0; k <= steps; ++k)
            {
                float const u = static_cast<float>(k) / static_cast<float>(steps);
                if (!OnFloor({ a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z }))
                    return false;
            }
            return true;
        }

        bool Find(Vec3 const& from, Vec3 const& to, std::vector<Vec3>& out) override
        {
            if (!LineOnFloor(from, to))
                return false;
            out = { from, to };
            return true;
        }

        bool Walkable(Vec3& p) override { return OnFloor(p); }

        bool Straight(Vec3 const& from, Vec3& to) override { return LineOnFloor(from, to); }
    };

    Hazard Cone(std::uint32_t id, float bearing, float angleDeg, float lengthYd, bool turning)
    {
        Hazard h;
        h.id = id;
        h.shape = Shape::Cone(angleDeg, lengthYd);
        float const x = GR::kAlertSystemSpawn.x;
        float const y = GR::kAlertSystemSpawn.y;
        if (turning)
            h.poses = { Pose{ x, y, kZ, bearing - kFacingSlackDeg * kRad }, Pose{ x, y, kZ, bearing },
                Pose{ x, y, kZ, bearing + kFacingSlackDeg * kRad } };
        else
            h.poses = { Pose{ x, y, kZ, bearing } };
        h.marginYd = kMargin;
        h.timing = Solver::MakeInterval(kNow, Solver::kForever);
        return h;
    }

    // The lights at the run's 8 s late step (dark 3 s, then 12 degrees a second clockwise from the heroic start).
    Input Scene(float aheadYd, bool insideFirst)
    {
        DungeonKit::LightClock clock(GA::AlertLightsStartBearing(true, 0.f), GA::Tune::kLightsDegPerSec,
            GA::Tune::kLightsCount, GA::kLightsStartDirection);
        clock.Hold(GA::Tune::kLightsDarkMs);
        clock.Advance(8000);
        Input in;
        in.bot = { -772.0f, 210.2f, kZ };
        in.now = kNow;
        in.speed = 7.f;
        for (std::uint8_t i = 0; i < GA::Tune::kLightsCount; ++i)
        {
            in.hazards.push_back(Cone(1 + i, clock.BearingOf(i), GA::Tune::kLightsConeDeg, GA::Tune::kLightReachYd,
                true));
            DungeonKit::LightSector const s = DungeonKit::SweptSector(clock.Ahead(i, GA::Tune::kLightsLateLookAheadMs),
                GA::Tune::kLightsConeDeg);
            in.hazards.push_back(Cone(11 + i, s.bearing, s.angleDeg, aheadYd, false));
        }
        DungeonKit::Vec2 const spot = GR::kAlertSystemSpawn.XY();
        Solver::Bounds b;
        Solver::BoundsArea a;
        for (DungeonKit::Vec2 const& p : GA::StrictFloorPolygon(spot, GA::Tune::kBotFloorYd))
            a.polygon.push_back({ p.x, p.y, kZ });
        a.zMin = GR::kHallZMin;
        a.zMax = GR::kHallZMax;
        b.areas.push_back(a);
        b.strict = true;
        b.insideFirst = insideFirst;
        in.bounds.push_back(b);
        return in;
    }

    bool OnStrictFloor(Vec3 const& p)
    {
        return GA::StrictFloorArena(GR::kAlertSystemSpawn.XY(), GA::Tune::kBotFloorYd).Contains(Flat(p), kZ);
    }

    char const* OutcomeName(Outcome o)
    {
        switch (o)
        {
            case Outcome::Safe:
                return "safe";
            case Outcome::Move:
                return "move";
            case Outcome::GraceMove:
                return "grace";
            case Outcome::Fallback:
                return "fallback";
            case Outcome::NoPath:
                return "nopath";
        }
        return "?";
    }

    Plan Run(char const* name, float aheadYd, bool insideFirst)
    {
        HallOracle oracle;
        Input const in = Scene(aheadYd, insideFirst);
        Plan const plan = Solver::Solve(in, oracle);
        std::printf("%s: outcome=%s target=(%.1f, %.1f) %.1fyd floor=%d crossStart=%u crossOther=%u pass=%u\n", name,
            OutcomeName(plan.outcome), plan.target.x, plan.target.y, FromSpot(plan.target),
            OnStrictFloor(plan.target) ? 1 : 0, plan.stats.crossStart, plan.stats.crossOther, plan.stats.pass);
        return plan;
    }

    void TestScene()
    {
        Input const in = Scene(GA::Tune::kLightReachYd, false);
        HallOracle oracle;
        // The tank: 21 yd out at about 223 degrees, on the floor, inside light 0's fresh sector and no lit cone.
        CHECK(std::fabs(FromSpot(in.bot) - 21.f) < 0.2f);
        CHECK(OnStrictFloor(in.bot) && oracle.OnFloor(in.bot));
        DungeonKit::Vec2 const spot = GR::kAlertSystemSpawn.XY();
        float const bearing = DungeonKit::BearingTo(spot, Flat(in.bot)) / kRad;
        CHECK(bearing > 222.f && bearing < 225.f);
    }

    void TestFixes()
    {
        // The live state (30 yd sectors, no InsideFirst), the run's outcome: off the strict floor. Informational
        // when the solver changes: the fixes' checks below are what binds.
        Plan const old = Run("old (30 yd, strict)", GA::Tune::kLightReachYd, false);
        // B: InsideFirst on the old 30 yd sectors: the target is on the floor.
        Plan const b = Run("B (30 yd, inside first)", GA::Tune::kLightReachYd, true);
        CHECK(b.outcome != Outcome::Safe);
        CHECK(OnStrictFloor(b.target));
        // A: 60 yd sectors: a clean way out by the side, on the floor.
        Plan const a = Run("A (60 yd, strict)", GA::Tune::kLightsLookAheadReachYd, false);
        CHECK(a.outcome == Outcome::Move);
        CHECK(OnStrictFloor(a.target));
        // A + B (what ships): the same clean move.
        Plan const ab = Run("A+B (60 yd, inside first)", GA::Tune::kLightsLookAheadReachYd, true);
        CHECK(ab.outcome == Outcome::Move);
        CHECK(OnStrictFloor(ab.target));
        if (OnStrictFloor(old.target))
            std::printf("note: the old scene no longer reproduces the run's off-floor Fallback in this model\n");
    }
}

int main()
{
    TestScene();
    TestFixes();
    return Report("gnomer_alert_bm_test");
}

// Host tests for IllyannaLogic.h (Dire Maul D6, Illyanna Ravenoak with Ferra): the spell ids in her slice, the tags,
// the timers and the 1.5 s floor, the trap rules (kinds, cadence, the cap, the throw at her feet, a valid spot), the
// gallery (the floor, the holes, the edges), the lanes (the end past the mark clipped at the wall, Ferra's leap back,
// the traps her path springs), the Explosive Trap's push, Grief's rising Multi-Shot, the bond (Grief, Unleashed, the
// heroic window and the raise, the end), the heroic balance switch and the rule 18 numbers.
#include "../src/DireMaul/IllyannaLogic.h"
#include "check.h"
#include <cmath>
#include <string>

using namespace DireMaulIllyanna;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(kSpellsIllyanna.first == 217660 && kSpellsIllyanna.last == 217719);
        CHECK(SPELL_THROW_TRAP == 217660 && SPELL_UNLEASHED_HIT == 217681);
        CHECK(SPELL_UNLEASHED_HIT == kSpellsIllyanna.first + kSpellsUsed - 1);
        for (std::uint32_t i = 0; i < kSpellsUsed; ++i)
            CHECK(kSpellsIllyanna.Contains(kSpellsIllyanna.first + i));
        CHECK(NPC_GALLERY_STALKER == 301665);
        CHECK(GO_TRAP_IMMOLATION == 301503 && GO_TRAP_FREEZING == 301504 && GO_TRAP_EXPLOSIVE == 301505);
        CHECK(kTagTrap == 520 && kTagSicEm == 521 && kTagVolley == 522 && kTagCharge == 523 && kTagTrapBurst == 524
            && kTagHit == 525);
        CHECK(kIllyannaTextGroups == 5 && YELL_DEATH == 4 && kFerraTextGroups == 2);
        CHECK(Tune::kHealth.normal == 100000 && Tune::kHealth.heroic == 180000);
        CHECK(Tune::kFerraHealth.normal == 110000 && Tune::kFerraHealth.heroic == 190000);
    }

    void TestTraps()
    {
        for (std::uint32_t r = 0; r < 60; ++r)
            CHECK(TrapKindOf(r, false) != TrapKind::Explosive);
        bool sawExplosive = false;
        for (std::uint32_t r = 0; r < 60; ++r)
            sawExplosive = sawExplosive || TrapKindOf(r, true) == TrapKind::Explosive;
        CHECK(sawExplosive);
        CHECK(TrapObjectOf(TrapKind::Freezing) == GO_TRAP_FREEZING);
        CHECK(Near(BlastYdOf(TrapKind::Explosive), 8.f) && Near(BlastYdOf(TrapKind::Immolation), 5.f));
        CHECK(Near(BlastPctOf(TrapKind::Immolation, false), 50.f)
            && Near(BlastPctOf(TrapKind::Immolation, true), 70.f));
        CHECK(Near(BlastPctOf(TrapKind::Freezing, false), 30.f) && Near(BlastPctOf(TrapKind::Freezing, true), 50.f));
        CHECK(Near(BlastPctOf(TrapKind::Explosive, true), 70.f));
        CHECK(HitSpellOf(TrapKind::Explosive) == SPELL_EXPLOSIVE_HIT);

        CHECK(ThrowEveryMs(false, false) == 8000 && ThrowEveryMs(true, false) == 6000);
        CHECK(ThrowEveryMs(false, true) == 4000 && ThrowEveryMs(true, true) == 3000);
        CHECK(TrapCap(false) == 8 && TrapCap(true) == 48);

        CHECK(!ThrowAtFeet(1, true) && !ThrowAtFeet(2, true) && ThrowAtFeet(3, true) && ThrowAtFeet(6, true));
        CHECK(!ThrowAtFeet(3, false) && !ThrowAtFeet(0, true));

        // a spot in the west end hall is fine; one at a wall, in a hole or on a live trap is not
        std::vector<TrapPoint> live;
        CHECK(TrapSpotOk({ -85.f, 520.f }, live));
        CHECK(!TrapSpotOk({ -116.f, 520.f }, live));          // 1.2 yd off the west wall
        CHECK(!TrapSpotOk({ -113.f, 455.f }, live));          // the statue hole
        CHECK(!TrapSpotOk({ 0.f, 500.f }, live));             // off the gallery (south of the corridor)
        live.push_back({ { -85.f, 520.f }, true });
        CHECK(!TrapSpotOk({ -85.f, 522.f }, live));
        CHECK(TrapSpotOk({ -85.f, 525.f }, live));

        // Ferra's path springs armed traps near it, nearest first
        live.push_back({ { -85.f, 530.f }, false });          // not armed
        live.push_back({ { -85.f, 540.f }, true });
        live.push_back({ { -75.f, 520.f }, true });            // 10 yd off the path
        std::vector<std::size_t> const sprung = TrapsOnPath(live, { -85.f, 545.f }, { -85.f, 515.f });
        CHECK(sprung.size() == 2 && sprung[0] == 2 && sprung[1] == 0);
    }

    void TestGallery()
    {
        CHECK(OnGallery({ -84.3f, 544.f }) && OnGallery({ 50.f, 550.f }));
        CHECK(!OnGallery({ 0.f, 500.f }) && !OnGallery({ -120.f, 500.f }) && !OnGallery({ 85.f, 550.f }));
        CHECK(SpotClear(kSpawn.XY(), 3.f) && SpotClear(kFerraSpawn.XY(), 3.f));
        CHECK(Near(EdgeClearance({ -84.3f, 544.f }), 32.0f, 0.2f));
        CHECK(!SpotClear({ 13.2f, 572.f }, 0.f));             // a hole
        CHECK(GalleryArena().Contains(kSpawn.XY(), kFloorZ));
        CHECK(GalleryBotArena().Contains(kSpawn.XY(), kFloorZ));
        CHECK(!GalleryArena().Contains(kSpawn.XY(), 40.f));
    }

    void TestLanes()
    {
        // open floor: 5 yd past the mark
        Vec2 const end = LaneEnd({ -100.f, 540.f }, { -90.f, 540.f });
        CHECK(Near(end.x, -85.f) && Near(end.y, 540.f));
        // toward the west wall: stopped a yard short of it
        Vec2 const wall = LaneEnd({ -100.f, 540.f }, { -100.f, 575.f });
        CHECK(Near(wall.y, 577.8f, 0.05f) && Near(wall.x, -100.f));
        CHECK(OnGallery(wall));
        // nothing to aim along
        Vec2 const same = LaneEnd({ -90.f, 520.f }, { -90.f, 520.f });
        CHECK(Near(same.x, -90.f) && Near(same.y, 520.f));
        // R-1-W m5 (rule 44): a lane across the statue hole at (-61.4, 572.5) stops a yard short of its 4 yd rim
        Vec2 const hole = LaneEnd({ -90.f, 572.5f }, { -50.f, 572.5f });
        CHECK(Near(hole.y, 572.5f) && Near(hole.x, -61.4f - kHoleYd - Tune::kLaneWallInsetYd, 0.05f));
        CHECK(SpotClear(hole, 0.f));
        // a mark short of the hole keeps its 5 yd overrun when the hole is farther
        Vec2 const shortOfHole = LaneEnd({ -100.f, 572.5f }, { -80.f, 572.5f });
        CHECK(Near(shortOfHole.x, -75.f));
        // a lane passing beside the hole is not clipped; a ray starting inside a hole ignores that hole
        Vec2 const beside = LaneEnd({ -90.f, 562.f }, { -50.f, 562.f });
        CHECK(Near(beside.x, -45.f) && Near(beside.y, 562.f));
        CHECK(!RayToHole({ -61.4f, 572.5f }, DungeonKit::kPi / 2.f));    // inside a hole, nothing north of it
        std::optional<float> const next = RayToHole({ -61.4f, 572.5f }, 0.f);     // east: the hole at x 13.2
        CHECK(next && Near(*next, 13.2f + 61.4f - kHoleYd, 0.05f));
        CHECK(RayToHole({ -90.f, 572.5f }, 0.f) && Near(*RayToHole({ -90.f, 572.5f }, 0.f), 90.f - 61.4f - kHoleYd));

        // the leap back: 15 yd away from the tank on open floor
        std::optional<Vec2> const leap = LeapSpot({ -85.f, 520.f }, { -80.f, 520.f });
        CHECK(leap && Near(DungeonKit::Distance(*leap, { -85.f, 520.f }), 15.f, 0.05f));
        CHECK(leap && leap->x < -85.f);
        // backed against the west wall: turned until it lands on the floor
        std::optional<Vec2> const turned = LeapSpot({ -110.f, 520.f }, { -100.f, 520.f });
        CHECK(turned && SpotClear(*turned, Tune::kLandClearYd));

        // the Explosive Trap's push: 12 yd on open floor, shortened at a wall, nothing in a corner
        std::optional<Vec2> const push = PushSpot({ -90.f, 520.f }, { -88.f, 520.f });
        CHECK(push && Near(push->x, -76.f, 0.05f));
        std::optional<Vec2> const shortPush = PushSpot({ -100.f, 570.f }, { -100.f, 574.f });
        CHECK(shortPush && shortPush->y < 578.8f - Tune::kLandClearYd + 0.01f && shortPush->y > 574.f);
    }

    void TestGrief()
    {
        CHECK(Near(GriefMultiPct(false, 0), 15.f) && Near(GriefMultiPct(false, 1), 16.5f)
            && Near(GriefMultiPct(false, 10), 30.f));
        CHECK(Near(GriefMultiPct(true, 0), 20.f) && Near(GriefMultiPct(true, 4), 32.f));
        CHECK(!GriefCeilingHit(false, 100) && GriefCeilingHit(false, 1000));
        CHECK(Near(GriefMultiPct(false, 100000), Tune::kGriefCeilingPct));
    }

    void TestBond()
    {
        // normal: Ferra down -> Grief; Illyanna down -> Over
        Bond b;
        CHECK(b.Phase() == BondPhase::Idle);
        b.Start(false);
        CHECK(b.Phase() == BondPhase::Together && !b.Split());
        CHECK(b.WentDown(Half::Ferra, 1000) == BondPhase::Grief);
        CHECK(b.Down() == Half::Ferra && b.Split());
        CHECK(!b.RaiseDue(1000000));                           // no raise on normal
        CHECK(!b.WentDown(Half::Ferra, 2000));                 // the same half again: no change
        CHECK(b.WentDown(Half::Illyanna, 3000) == BondPhase::Over);

        // normal the other way: Unleashed
        b.Start(false);
        CHECK(b.WentDown(Half::Illyanna, 500) == BondPhase::Unleashed && b.Down() == Half::Illyanna);
        CHECK(b.WentDown(Half::Ferra, 900) == BondPhase::Over);

        // heroic: the survivor stands the window -> the raise; again; then both inside one window -> Over
        b.Start(true);
        CHECK(b.WentDown(Half::Ferra, 10000) == BondPhase::Grief);
        CHECK(!b.RaiseDue(10000 + Tune::kWindowMs - 1));
        CHECK(b.RaiseDue(10000 + Tune::kWindowMs) == Half::Ferra);
        CHECK(b.Raised() && b.Phase() == BondPhase::Together && b.Raises() == 1);
        CHECK(!b.Raised());
        CHECK(b.WentDown(Half::Illyanna, 40000) == BondPhase::Unleashed);
        CHECK(b.RaiseDue(40000 + Tune::kWindowMs) == Half::Illyanna);
        CHECK(b.Raised() && b.Raises() == 2);
        CHECK(b.WentDown(Half::Ferra, 70000) == BondPhase::Grief);
        CHECK(b.WentDown(Half::Illyanna, 70000 + Tune::kWindowMs - 1) == BondPhase::Over);
        CHECK(!b.RaiseDue(200000));
        CHECK(b.Falls() == 4);
        b.Stop();
        CHECK(b.Phase() == BondPhase::Idle);
        CHECK(std::string(BondPhaseName(BondPhase::Unleashed)) == "unleashed");
    }

    void TestBalance()
    {
        CHECK(!BalanceDue(false, true, 10.f, 10.f));
        CHECK(!BalanceDue(true, true, 50.f, 36.f));
        CHECK(BalanceDue(true, true, 50.f, 34.f) && BalanceDue(true, true, 20.f, 90.f));
        CHECK(!BalanceDue(true, false, 20.f, 0.f));
    }

    void TestClock()
    {
        CHECK(NextDue(8000, 8000, 8000) == 16000);
        CHECK(NextDue(8000, 8000, 30000) == 34000);    // a late beat never stacks
    }

    // Rule 18: the spec's group kills the pair in about 85 s normal and 100 s heroic; bots bring about half. The
    // heroic window holds 18 s of the group's damage (R1 B, was 15 s): the second half must be at or under it when
    // the first goes down, which the bots' leveling (10%, evened 5%, held at 15%) keeps with about 15% to spare.
    void TestNumbers()
    {
        float const normalPool = float(Tune::kHealth.normal + Tune::kFerraHealth.normal);
        float const heroicPool = float(Tune::kHealth.heroic + Tune::kFerraHealth.heroic);
        float const normalKill = KillSeconds(normalPool, kNormalGroupDps, kNormalUptime);
        float const heroicKill = KillSeconds(heroicPool, kHeroicGroupDps, kHeroicUptime);
        CHECK(normalKill > 80.f && normalKill < 90.f);
        CHECK(heroicKill > 95.f && heroicKill < 105.f);
        float const botNormal = KillSeconds(normalPool, kNormalGroupDps * kBotShare, kNormalUptime);
        CHECK(botNormal > 160.f && botNormal < 180.f);

        float const humanWindow = WindowHealth(kHeroicGroupDps, kHeroicUptime);
        float const botWindow = WindowHealth(kHeroicGroupDps * kBotShare, kHeroicUptime);
        CHECK(humanWindow > 66000.f && humanWindow < 67000.f);
        CHECK(botWindow > 33000.f && botWindow < 33500.f);
        // the bots' leveling leaves the second half at most 15% (Ferra 28.5k) when the first falls
        float const ferraAtSwitch = float(Tune::kFerraHealth.heroic) * Tune::kBalanceLevelHoldPct / 100.f;
        float const illyannaAtSwitch = float(Tune::kHealth.heroic) * Tune::kBalanceLevelHoldPct / 100.f;
        CHECK(ferraAtSwitch * 1.15f <= botWindow && illyannaAtSwitch * 1.15f <= botWindow);
    }
}

int main()
{
    TestIds();
    TestTraps();
    TestGallery();
    TestLanes();
    TestGrief();
    TestBond();
    TestBalance();
    TestClock();
    TestNumbers();
    return Report("dire_maul_illyanna_test");
}

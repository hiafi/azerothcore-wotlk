// Host tests for AncientStoneKeeperLogic.h (Uldaman D5, the Ancient Stone Keeper (7206)): the slice and tags, the hall
// (pillars, gale sources, the park off the step), the gale's sides (never the last side again, the heroic veer one more
// each gale with no design cap and a safety ceiling, ruling 36), the text lines, the landings and walls, the gale
// clock and the sands' hold on a simulated pull, the storms' drift, the Dust Devil expiry judge, the Scouring Sands
// cone and the 2D lees behind every pillar for every side.
#include "../src/Uldaman/AncientStoneKeeperLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>
#include <vector>

using namespace UldamanStoneKeeper;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool InHall(Vec2 p, float z)
    {
        return UldamanRework::kStoneKeeperRoom.Contains(p.x, p.y, z);
    }

    void TestSlice()
    {
        CHECK(kSpellSlice.first == 214910 && kSpellSlice.last == 214949);
        CHECK(SPELL_DUST_GALE_CAST == 214910);
        CHECK(SPELL_DUST_DEVIL_TICK == 214910 + kSpellCount - 1);
        CHECK(kSpellCount <= kSpellSlice.Size());
        for (std::uint32_t tag : { std::uint32_t(TAG_GALE), std::uint32_t(TAG_VEER), std::uint32_t(TAG_STORM),
            std::uint32_t(TAG_SCOURING), std::uint32_t(TAG_DUST_DEVIL), std::uint32_t(TAG_SCOURING_TANK),
            std::uint32_t(TAG_PARK) })
            CHECK(tag >= 70 && tag <= 79);
        for (DrillTag const& d : kDrillTags)
            CHECK(d.tag >= 70 && d.tag <= 79 && d.drillName != nullptr);
        CHECK(UldamanRework::NPC_WIND_STALKER == 301230 && UldamanRework::NPC_SAND_STORM == 7226);
    }

    void TestHall()
    {
        // NAVMESH 5: the six pillars and the four sources lie in his hall; each source is the middle of its side.
        for (Vec2 const& p : kPillars)
            CHECK(InHall(p, FloorZAt(p)));
        for (std::uint8_t side = 0; side < kSideCount; ++side)
        {
            CHECK(InHall(kGaleSources[side], kGaleSourceZ[side]));
            // the source lies on its side of the hall's middle, in the side's bearing
            float const bearing = DungeonKit::BearingTo(kHallMiddle, kGaleSources[side]);
            float diff = std::fabs(bearing - SideBearing(side));
            diff = std::min(diff, DungeonKit::kTwoPi - diff);
            CHECK(diff < DungeonKit::kPi / 6.f);
            // downwind points back across the hall
            Vec2 const ahead = DungeonKit::Advance(kGaleSources[side], Downwind(side), 10.f);
            CHECK(DungeonKit::Distance(ahead, kHallMiddle) < DungeonKit::Distance(kGaleSources[side], kHallMiddle));
        }
        CHECK(Near(SideBearing(SIDE_NORTH), 0.f) && Near(SideBearing(SIDE_WEST), DungeonKit::kPi / 2.f));
        // s7 #23 A: the park is near the hall's middle, on the upper floor and clear of the step's face
        CHECK(InHall(kParkSpot, kParkZ));
        CHECK(kParkSpot.x - kParkYd > kStepX + 1.f);
        CHECK(DungeonKit::Distance(kParkSpot, kHallMiddle) <= 7.f);
        for (Vec2 const& p : kPillars)
            CHECK(DungeonKit::Distance(kParkSpot, p) > kPillarHalfYd + kParkYd);
        // every pillar of the middle pairs is within 16 yd of the park (the run to a lee)
        std::uint32_t near = 0;
        for (Vec2 const& p : kPillars)
            if (DungeonKit::Distance(kParkSpot, p) <= 16.f)
                ++near;
        CHECK(near == 4);
        CHECK(FloorZAt({ -49.2f, 210.f }) == kUpperFloorZ && FloorZAt({ -66.8f, 210.f }) == kLowerFloorZ);
    }

    void TestSides()
    {
        // normal: one side always; heroic: 1, 2, 3, 4, ... (ruling 36), the safety ceiling past any real fight
        for (std::uint32_t i = 0; i < 40; ++i)
        {
            CHECK(GaleSides(false, i) == 1);
            CHECK(!CeilingReached(false, i));
            std::uint32_t const want = i == 0 ? 1 : std::min(i + 1, Tune::kSideCeiling);
            CHECK(GaleSides(true, i) == want);
            CHECK(CeilingReached(true, i) == (i + 1 > Tune::kSideCeiling));
        }
        CHECK(GaleSides(true, 1) == 2 && GaleSides(true, 2) == 3 && GaleSides(true, 3) == 4 && GaleSides(true, 5) == 6);
        CHECK(Tune::kSideCeiling >= 8);     // a ceiling, not a cap: twice the four gales the health allows

        // each veer is 90 degrees on the same way; four in a row is the full circle
        for (std::uint8_t first = 0; first < kSideCount; ++first)
            for (std::int32_t dir : { 1, -1 })
            {
                std::set<std::uint8_t> seen;
                for (std::uint32_t k = 0; k < 8; ++k)
                {
                    std::uint8_t const a = SideAt(first, dir, k);
                    std::uint8_t const b = SideAt(first, dir, k + 1);
                    CHECK(a < kSideCount && b < kSideCount);
                    CHECK(b == (dir > 0 ? (a + 1) % kSideCount : (a + 3) % kSideCount));
                    if (k < 4)
                        seen.insert(a);
                }
                CHECK(seen.size() == kSideCount);
                CHECK(SideAt(first, dir, 0) == first);
            }
        // SP's example: "from the north, then the west" is the +90 veer
        CHECK(SideAt(SIDE_NORTH, 1, 1) == SIDE_WEST && SideAt(SIDE_NORTH, -1, 1) == SIDE_EAST);

        // never the side the last gale ended on; every other side comes up
        for (std::uint8_t last = 0; last < kSideCount; ++last)
        {
            std::set<std::uint8_t> got;
            for (std::uint32_t roll = 0; roll < 64; ++roll)
            {
                std::uint8_t const s = PickFirstSide(last, roll);
                CHECK(s < kSideCount && s != last);
                got.insert(s);
            }
            CHECK(got.size() == kSideCount - 1u);
        }
        std::set<std::uint8_t> any;
        for (std::uint32_t roll = 0; roll < 16; ++roll)
            any.insert(PickFirstSide(kNoSide, roll));
        CHECK(any.size() == kSideCount);
        CHECK(VeerDirection(0) == -1 && VeerDirection(1) == 1);
    }

    void TestTexts()
    {
        std::set<std::uint8_t> one;
        std::set<std::uint8_t> two;
        for (std::uint8_t side = 0; side < kSideCount; ++side)
        {
            one.insert(GaleText(side));
            for (std::int32_t dir : { 1, -1 })
            {
                std::uint8_t const line = VeerText(side, dir);
                CHECK(line >= EMOTE_VEER_FIRST && line <= EMOTE_VEER_LAST);
                two.insert(line);
            }
        }
        CHECK(one.size() == 4 && *one.begin() == EMOTE_GALE_NORTH && *one.rbegin() == EMOTE_GALE_WEST);
        CHECK(two.size() == 8);
        // SP's order: lines 1-4 north, south, east, west
        CHECK(GaleText(SIDE_NORTH) == 1 && GaleText(SIDE_SOUTH) == 2 && GaleText(SIDE_EAST) == 3
            && GaleText(SIDE_WEST) == 4);
        CHECK(VeerText(SIDE_NORTH, 1) == 5 && VeerText(SIDE_NORTH, -1) == 6 && VeerText(SIDE_WEST, -1) == 12);
        CHECK(SAY_DEATH == 13 && SAY_AGGRO == 0);
    }

    void TestTimes()
    {
        CHECK(LandMs(0) == Tune::kGaleCastMs && WallRiseMs(0) == 0);
        for (std::uint32_t k = 0; k < Tune::kSideCeiling; ++k)
        {
            CHECK(LandMs(k + 1) - LandMs(k) == Tune::kVeerGapMs);
            // every side's wall stands its whole lead (the warning) before it lands
            CHECK(LandMs(k) - WallRiseMs(k) == Tune::kWallLeadMs);
            CHECK(LandMs(k) - WallRiseMs(k) >= UldamanRework::kWarningFloorMs);
        }
        CHECK(GaleWindowMs(1) == 5000 && GaleWindowMs(2) == 8000 && GaleWindowMs(4) == 14000);
        CHECK(Tune::kWallBackstopMs > Tune::kWallLeadMs + Tune::kSweepMs);
        CHECK(Near(DriftYd(Tune::kGaleCastMs), 10.f) && Near(DriftYd(Tune::kVeerGapMs), 6.f));
        // BM-U: InTurn windows bind together under about 500 ms; the veers are 3 s apart
        CHECK(Tune::kVeerGapMs > 500 + 2000);
        CHECK(Tune::kStormWarnMs < Tune::kStormLifeMs);
    }

    // A simulated pull at a 50 ms tick: gales by the boss's clock, the sands held during a gale and never inside one.
    void TestClock(bool heroic, std::uint32_t fightMs, std::uint32_t wantGales)
    {
        std::uint32_t now = 0;
        std::uint32_t galeAt = Tune::kGaleFirstMs;
        std::uint32_t sandsAt = Tune::kSandsFirstMs;
        std::uint32_t galeEnd = 0;
        std::uint32_t galeStart = 0;
        bool active = false;
        std::uint32_t gales = 0;
        std::uint32_t sandsLandAt = 0;
        std::uint32_t sands = 0;
        std::vector<std::uint32_t> starts;
        for (; now <= fightMs; now += 50)
        {
            if (active && now >= galeEnd)
            {
                active = false;
                galeAt = NextGaleAt(galeAt, Tune::kGaleEveryMs(heroic), now, galeEnd);
            }
            bool const casting = (active && now < galeStart + Tune::kGaleCastMs) || (sandsLandAt && now < sandsLandAt);
            if (casting)
                continue;
            if (!active && now >= galeAt)
            {
                CHECK(starts.empty() || now >= starts.back() + Tune::kGaleMinGapMs);
                std::uint32_t const sides = GaleSides(heroic, gales);
                active = true;
                galeStart = now;
                galeEnd = now + GaleWindowMs(sides);
                // no sands bar is running when a gale starts
                CHECK(!sandsLandAt || now >= sandsLandAt);
                starts.push_back(now);
                ++gales;
            }
            else if (now >= sandsAt && !active)
            {
                if (SandsHeld(now, galeEnd) && gales)
                    sandsAt = galeEnd + Tune::kHoldGapMs;
                else
                {
                    // never inside a gale's window
                    CHECK(!active);
                    sandsLandAt = now + Tune::kSandsCastMs;
                    sandsAt = NextDue(sandsAt, Tune::kSandsEveryMs, now);
                    ++sands;
                }
            }
        }
        CHECK(gales == wantGales);
        CHECK(sands >= 4);
        CHECK(!starts.empty() && starts.front() == Tune::kGaleFirstMs);
    }

    void TestDevil()
    {
        CHECK(DevilExpired(0) && DevilExpired(Tune::kDevilExpireSlackMs));
        CHECK(!DevilExpired(Tune::kDevilExpireSlackMs + 1) && !DevilExpired(Tune::kDevilMs));
        CHECK(Tune::kDevilMs / Tune::kDevilTickMs == 5);
        CHECK(Tune::kDevilCount(false) == 1 && Tune::kDevilCount(true) == 2);
        CHECK(Tune::kStormCount(false) == 1 && Tune::kStormCount(true) == 2);
    }

    void TestSands()
    {
        Vec2 const o{ -55.f, 220.f };
        float const f = 0.f;
        CHECK(InSands(o, f, DungeonKit::Advance(o, f, 5.f)));
        CHECK(InSands(o, f, DungeonKit::Advance(o, f + 0.5f, 9.5f)));     // 28.6 degrees off: inside 30
        CHECK(!InSands(o, f, DungeonKit::Advance(o, f + 0.55f, 9.5f)));   // 31.5 degrees off
        CHECK(!InSands(o, f, DungeonKit::Advance(o, f, 10.5f)));
        CHECK(!InSands(o, f, DungeonKit::Advance(o, f + DungeonKit::kPi, 3.f)));
        CHECK(Near(Tune::kSandsDeg, 60.f) && Near(Tune::kSandsYd, 10.f));
        CHECK(Tune::kSandsPct(false) == 40.f && Tune::kSandsPct(true) == 60.f && Tune::kSandsTankPct == 20.f);
    }

    // Each side's source has a lee behind every pillar (3 yd past its far edge on the source-through-center line,
    // where BM's Hide places a bot), and the near side of each pillar is in the open.
    void TestLees()
    {
        for (std::uint8_t side = 0; side < kSideCount; ++side)
        {
            Vec2 const src = kGaleSources[side];
            std::uint32_t lees = 0;
            for (Vec2 const& pillar : kPillars)
            {
                float const b = DungeonKit::BearingTo(src, pillar);
                Vec2 const behind = DungeonKit::Advance(pillar, b, kPillarHalfYd + 3.f);
                Vec2 const front = DungeonKit::Advance(pillar, b + DungeonKit::kPi, kPillarHalfYd + 1.f);
                CHECK(InLee(src, behind));
                CHECK(!InLee(src, front) || DungeonKit::Distance(src, pillar) > 25.f);
                if (InHall(behind, FloorZAt(behind)))
                    ++lees;
            }
            CHECK(lees >= 4);   // the hall's floor holds most of the six lees on every side
            CHECK(!InLee(src, src));
        }
    }
}

int main()
{
    TestSlice();
    TestHall();
    TestSides();
    TestTexts();
    TestTimes();
    TestClock(false, 90000, 3);     // normal: gales at 20, 50 and 80 s (SP: about 79 s, three gales)
    TestClock(true, 100000, 4);     // heroic: 20, 45, 70, 95 s (SP: about 88 s, four gales)
    TestDevil();
    TestSands();
    TestLees();
    return Report("uldaman_keeper_test");
}

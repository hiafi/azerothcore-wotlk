// Host tests for GahzrankaLogic.h (Zul'Gurub D7, Gahz'ranka): the ids against ZulGurubRework.h, the counts at
// 10 / 20 / 30 / 40, the arena and its bands (section 7 #15 A), the tide by cycle time, the kept line (heroic, rule
// 26),
// where the water stands (puddles over floes, the Deep), the floe polygon clipped to the arena, the bots' dry ground,
// the geyser's throw (always on the shore, rule 19), and rule 30's beat table: the cycle's beats in order, no bar
// overlapping another, every beat inside the 60 s cycle.
#include "../src/ZulGurub/GahzrankaLogic.h"
#include "check.h"
#include <cmath>
#include <cstring>
#include <vector>

using namespace ZulGurubRework;
using namespace ZgGahzranka;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::vector<std::uint32_t> TimesOf(std::vector<CycleBeat> const& beats, Beat kind)
    {
        std::vector<std::uint32_t> out;
        for (CycleBeat const& b : beats)
            if (b.beat == kind)
                out.push_back(b.atMs);
        return out;
    }

    bool PolygonInsideArena(std::vector<Vec> const& poly, float inset)
    {
        for (Vec const& v : poly)
            if (v.x < kBackX + inset - 0.01f || v.x > kWaterLineX - inset + 0.01f || v.y < kEastY + inset - 0.01f
                || v.y > kWestY - inset + 0.01f)
                return false;
        return true;
    }
}

int main()
{
    // ---- ids ----
    CHECK(kSlot == DATA_GAHZRANKA);
    CHECK(kEntry == 15114u);
    CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
    CHECK(kWave == kSlotWave[kSlot]);
    CHECK(kSpellSlice.first == 215970u && kSpellSlice.last == 216039u);
    CHECK(kCreatureRange.first == 301467u && kCreatureRange.last == 301472u);
    CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
    CHECK(SPELL_DRENCHED == kSpellSlice.first);
    CHECK(SPELL_HARD_ENRAGE == kSpellSlice.first + kSpellCount - 1);
    CHECK(kSpellSlice.first + kSpellCount - 1 <= kSpellSlice.last);
    CHECK(NPC_ICE_BLOCK == 301467u && NPC_WATER == 301468u);
    CHECK(kCreatureRange.first + kCreatureCount - 1 <= kCreatureRange.last);
    CHECK(kLastText == TEXT_HARD_ENRAGE && TEXT_PULL == 0);
    CHECK(kFirstTag == 330 && TAG_TIDE >= kFirstTag && TAG_BREATH_SPOT <= kLastTag && kLastTag == 349);

    // ---- health (Build spec) ----
    CHECK(Tune::kHealthPerPlayer == 335000u);
    CHECK(Tune::kHeroicHealthPerPlayer == 385000u);
    CHECK(Tune::kHeroicHealthPerPlayer >= Tune::kHealthPerPlayer);     // ruling 51

    // ---- counts at 10 / 20 / 30 / 40 (rule 11) ----
    CHECK(GeyserCount(10, false) == 2 && GeyserCount(20, false) == 4 && GeyserCount(30, false) == 6
        && GeyserCount(40, false) == 8);
    CHECK(GeyserCount(10, true) == 3 && GeyserCount(20, true) == 5 && GeyserCount(30, true) == 8
        && GeyserCount(40, true) == 10);
    CHECK(GeyserCount(1, false) == 1);
    CHECK(IceBlockHealth(false) == 10000u && IceBlockHealth(true) == 15000u);
    CHECK(GeyserPct(false) == 30.f && GeyserPct(true) == 50.f);
    CHECK(BreathPct(false) == 40.f && BreathPct(true) == 60.f);
    CHECK(SlamPct(false) == 20.f && SlamPct(true) == 30.f);
    CHECK(ColdSnapPct(false) == 15.f && ColdSnapPct(true) == 25.f);

    // ---- the arena (section 7 #15 A: 82 by 89, three bands of 27.3 yd) ----
    CHECK(Near(kShoreDepthYd, 82.f));
    CHECK(Near(kWestY - kEastY, 89.f));
    CHECK(Near(kBandYd, 27.333f));
    CHECK(InArena(-11747.f, -1689.f));
    CHECK(!InArena(-11700.f, -1689.f));        // the lake
    CHECK(!InArena(-11790.f, -1689.f));        // south of the back
    CHECK(!InArena(-11747.f, -1740.f) && !InArena(-11747.f, -1640.f));
    CHECK(BandAt(-11707.f) == 0 && BandAt(-11740.f) == 1 && BandAt(-11787.f) == 2);
    CHECK(BandAt(kWaterLineX) == 0 && BandAt(kBackX) == 2);
    CHECK(kBankHome.x <= kWaterLineX && InArena(kBankHome.x, kBankHome.y));
    CHECK(kSurfaceSpot.x > kWaterLineX && kSurfaceSpot.y >= -1734.f && kSurfaceSpot.y <= -1680.f);   // wet edge
    CHECK(kSurfaceSpot.x > kInLakeAboveX && kBankHome.x < kInLakeAboveX);
    CHECK(Near(kSurfaceSpot.z, 10.46f));
    CHECK(kBankHome.z >= kArenaZMin && kBankHome.z <= kArenaZMax);

    // ---- the tide by cycle time ----
    CHECK(FloodedBandsAt(0, false) == 0 && FloodedBandsAt(19999, false) == 0);
    CHECK(FloodedBandsAt(20000, false) == 1 && FloodedBandsAt(24999, false) == 1);
    CHECK(FloodedBandsAt(25000, false) == 2 && FloodedBandsAt(44999, false) == 2);
    CHECK(FloodedBandsAt(35000, false) == 2);
    CHECK(FloodedBandsAt(35000, true) == 3 && FloodedBandsAt(44999, true) == 3);
    CHECK(FloodedBandsAt(45000, true) == 0 && FloodedBandsAt(59999, true) == 0);
    CHECK(Near(FloodDepth(0, 0.f), 0.f) && Near(FloodDepth(2, 0.f), 2.f * kBandYd));
    CHECK(Near(FloodDepth(3, 0.f), kShoreDepthYd) && Near(FloodDepth(9, 200.f), kShoreDepthYd));
    // GZ11: 9 yd a cycle, no cap but the shore (rule 26: all kept after 10 ebbs, 45 + 9 x 60 = 585 s > 390 s enrage).
    CHECK(Near(KeptYd(0), 0.f) && Near(KeptYd(1), 9.f) && Near(KeptYd(3), 27.f) && Near(KeptYd(6), 54.f));
    CHECK(KeptYd(3) < kBandYd && KeptYd(4) > kBandYd);       // the first band is gone for good after its 4th ebb
    CHECK(KeptYd(6) < 2.f * kBandYd && KeptYd(7) > 2.f * kBandYd);
    CHECK(Near(KeptYd(10), kShoreDepthYd) && Near(KeptYd(50), kShoreDepthYd));
    std::uint32_t ebbsByEnrage = 0;
    for (std::uint32_t at = Tune::kEbbMs; at < Tune::kEnrageMs; at += Tune::kCycleMs)
        ++ebbsByEnrage;
    CHECK(ebbsByEnrage == 6);
    CHECK(KeptYd(ebbsByEnrage) < kShoreDepthYd);
    CHECK(Near(FloodDepth(0, KeptYd(2)), 18.f));

    // ---- the water at a point ----
    std::vector<Puddle> puddles{ { { -11770.f, -1700.f }, 5.f } };
    std::vector<Cone> floes{ Cone{ { -11766.f, -1690.f }, 0.f } };     // facing north, over band 2
    CHECK(WetAt(-11700.f, -1700.f, 0.f, puddles, floes) == Wet::Deep);
    CHECK(WetAt(-11770.f, -1702.f, 0.f, puddles, floes) == Wet::Puddle);
    CHECK(WetAt(-11780.f, -1660.f, 0.f, puddles, floes) == Wet::Dry);
    CHECK(WetAt(-11720.f, -1660.f, FloodDepth(1, 0.f), {}, {}) == Wet::Flood);
    CHECK(WetAt(-11740.f, -1660.f, FloodDepth(1, 0.f), {}, {}) == Wet::Dry);
    CHECK(WetAt(-11745.f, -1690.f, FloodDepth(3, 0.f), {}, floes) == Wet::Dry);      // on the floe
    CHECK(WetAt(-11745.f, -1660.f, FloodDepth(3, 0.f), {}, floes) == Wet::Flood);    // beside it
    std::vector<Puddle> onFloe{ { { -11750.f, -1690.f }, 5.f } };
    CHECK(WetAt(-11750.f, -1691.f, FloodDepth(3, 0.f), onFloe, floes) == Wet::Puddle);   // a geyser through the ice
    // GZ5 at the ebb: the back band's puddles stay on normal, none on heroic.
    CHECK(PuddleStaysAtEbb({ -11780.f, -1690.f }, false) && !PuddleStaysAtEbb({ -11780.f, -1690.f }, true));
    CHECK(!PuddleStaysAtEbb({ -11720.f, -1690.f }, false) && !PuddleStaysAtEbb({ -11750.f, -1690.f }, false));

    // ---- cones and floes ----
    Cone const north{ { -11766.f, -1690.f }, 0.f };
    CHECK(InCone(north, -11740.f, -1690.f));
    CHECK(!InCone(north, -11770.f, -1690.f));          // behind him
    CHECK(!InCone(north, -11734.f, -1690.f));          // 32 yd: past the cone
    CHECK(!InCone(north, -11756.f, -1670.f));          // 63 degrees off the axis
    CHECK(InCone(north, -11756.f, -1685.f));
    // About 470 sq yd (the spec's floe): pi * r^2 * angle / 360.
    float const area = kPi * Tune::kBreathLengthYd * Tune::kBreathLengthYd * Tune::kBreathAngleDeg / 360.f;
    CHECK(area > 460.f && area < 480.f);
    std::vector<Vec> const cone = ConePolygon(north, 6);
    CHECK(cone.size() == 8);
    CHECK(Near(cone.front().x, -11766.f) && Near(cone.front().y, -1690.f));
    // A cone over the water line is cut at the arena (the bots never plan in the lake).
    Cone const lake{ { -11715.f, -1690.f }, 0.f };
    std::vector<Vec> const clipped = ClipToArena(ConePolygon(lake), 2.f);
    CHECK(!clipped.empty() && PolygonInsideArena(clipped, 2.f));
    Cone const outside{ { -11690.f, -1690.f }, 0.f };
    CHECK(ClipToArena(ConePolygon(outside), 2.f).empty());
    std::vector<Vec> const floeBounds = FloeBoundsPolygon(north);
    CHECK(!floeBounds.empty() && PolygonInsideArena(floeBounds, Tune::kDryInsetYd));
    for (Vec const& v : floeBounds)
        CHECK(std::hypot(v.x - north.apex.x, v.y - north.apex.y) <= Tune::kFloeBoundsYd + 0.01f);
    // The Slam's push from his feet keeps a player inside the floe's bounds on the floe (radial: 18 + 10 < 30).
    CHECK(Tune::kFloeBoundsYd + Tune::kSlamPushYd < Tune::kBreathLengthYd);
    CHECK(Tune::kFloeBoundsHalfDeg < Tune::kBreathAngleDeg / 2.f);

    // ---- the bots' dry ground ----
    Box const low = DryBox(0.f);
    CHECK(!low.Empty() && Near(low.maxX, kWaterLineX - Tune::kDryInsetYd));
    CHECK(Near(low.minX, kBackX + Tune::kDryInsetYd));
    Box const high = DryBox(FloodDepth(2, 0.f));
    CHECK(!high.Empty() && Near(high.maxX, XAtDepth(2.f * kBandYd) - Tune::kDryInsetYd));
    CHECK(high.maxX - high.minX > 20.f);               // the back band holds the raid
    CHECK(DryBox(FloodDepth(3, 0.f)).Empty());          // heroic high water: only the floes
    // GZ8 for the bots: him at the back band's front (the 30 s Slam on normal), the raid south of him.
    Vec const atFront{ XAtDepth(2.f * kBandYd + 4.f), -1690.f };
    Box const shoved = SlamSafe(high, atFront, Tune::kSlamMarginYd);
    CHECK(Near(shoved.minX, high.minX + Tune::kSlamMarginYd));      // 11 yd of room behind the south side
    CHECK(Near(shoved.maxX, atFront.x));                             // nobody between him and the water
    CHECK(Near(shoved.minY, high.minY + Tune::kSlamMarginYd) && Near(shoved.maxY, high.maxY - Tune::kSlamMarginYd));
    CHECK(shoved.maxX - shoved.minX >= Tune::kMinDryDepthYd);
    // Every corner of the safe box pushed 11 yd away from him (each axis) stays in the dry box.
    for (float x : { shoved.minX, shoved.maxX })
        for (float y : { shoved.minY, shoved.maxY })
        {
            float const dx = x - atFront.x;
            float const dy = y - atFront.y;
            float const len = std::hypot(dx, dy);
            float const px = len > 0.01f ? x + dx / len * Tune::kSlamPushYd : x;
            float const py = len > 0.01f ? y + dy / len * Tune::kSlamPushYd : y;
            CHECK(px >= high.minX - 0.01f && px <= high.maxX + 0.01f && py >= high.minY - 0.01f
                && py <= high.maxY + 0.01f);
        }
    // Low tide, him in the middle: every side shrinks by the push.
    Box const mid = SlamSafe(low, kArenaCenter, Tune::kSlamMarginYd);
    CHECK(Near(mid.minX, low.minX + Tune::kSlamMarginYd) && Near(mid.maxX, low.maxX - Tune::kSlamMarginYd));
    // Too thin to keep the room: left as it is.
    Box const thin = DryBox(FloodDepth(0, 70.f));
    CHECK(!thin.Empty() && Near(thin.maxX, XAtDepth(70.f) - Tune::kDryInsetYd));
    Box const thinShoved = SlamSafe(thin, kArenaCenter, Tune::kSlamMarginYd);
    CHECK(Near(thinShoved.minX, thin.minX) && Near(thinShoved.maxX, thin.maxX));
    CHECK(DryBox(FloodDepth(0, 76.f)).Empty());         // under 6 yd: not offered

    // ---- the geyser's throw (rule 19: always on the shore) ----
    for (float x = kBackX; x <= kWaterLineX; x += 4.f)
        for (float y = kEastY; y <= kWestY; y += 4.f)
        {
            Throw const t = GeyserThrow({ x, y });
            CHECK(InArena(t.land.x, t.land.y));
            CHECK(t.land.x >= kBackX + Tune::kThrowLandInsetYd - 0.01f
                && t.land.x <= kWaterLineX - Tune::kThrowLandInsetYd + 0.01f);
            CHECK(t.distance <= Tune::kThrowYd + 0.01f);
            CHECK(Near(2.f * t.speedXY * t.speedZ / kGravity, t.distance, 0.05f));
        }
    Throw const corner = GeyserThrow({ -11710.f, -1730.f });
    CHECK(corner.distance > 19.9f);                     // a full throw from the wet corner, inward
    CHECK(corner.land.x < -11710.f);
    CHECK(Near(2.f * SlamSpeedXY() * Tune::kSlamSpeedZ / kGravity, Tune::kSlamPushYd, 0.05f));
    Vec const under = UndertowTo({ -11720.f, -1700.f });
    CHECK(Near(under.x, -11705.f) && !InArena(under.x, under.y));    // into the Deep
    // R-W2-A m3: the Undertow drags the wet, never the Frozen (they stay in their ice), never the dry or the Deep.
    CHECK(UndertowTakes(Wet::Flood, false) && UndertowTakes(Wet::Puddle, false));
    CHECK(!UndertowTakes(Wet::Flood, true) && !UndertowTakes(Wet::Puddle, true));
    CHECK(!UndertowTakes(Wet::Dry, false) && !UndertowTakes(Wet::Deep, false));
    // R-W2-A n1: the lure floats on the lake (the stock z), not 2 yd under it at the spell target's z.
    CHECK(Near(kLureZ, kWaterSurfaceZ, 0.1f) && kLureZ > kPaglesPointe.z + 1.9f);
    Vec const land = SummonLanding({ kBankHome.x, kBankHome.y });
    CHECK(InArena(land.x, land.y));
    CHECK(std::hypot(land.x - kBankHome.x, land.y - kBankHome.y) <= Tune::kSummonLandYd + 4.f);
    Vec const spot = BreathSpot(-1730.f);
    CHECK(BandAt(spot.x) == 2 && spot.y >= kEastY + Tune::kBreathSpotSideInsetYd - 0.01f);
    // The 30 s Breath from the spot reaches over the second band (down the shore).
    CHECK(Depth(spot.x) - Tune::kBreathLengthYd < 2.f * kBandYd);
    CHECK(Near(DiscScale(4.8f), 1.f));

    // ---- rule 30: the cycle's beats ----
    for (bool heroic : { false, true })
    {
        std::vector<CycleBeat> const beats = CycleBeats(heroic);
        for (std::size_t i = 0; i < beats.size(); ++i)
        {
            CHECK(beats[i].atMs < Tune::kCycleMs);
            if (i)
                CHECK(beats[i].atMs >= beats[i - 1].atMs);
        }
        CHECK(TimesOf(beats, Beat::Geyser) == (std::vector<std::uint32_t>{ 0, 20000, 40000 }));
        CHECK(TimesOf(beats, Beat::Breath) == (std::vector<std::uint32_t>{ 10000, 30000, 50000 }));
        CHECK(TimesOf(beats, Beat::Ebb) == (std::vector<std::uint32_t>{ 45000 }));
        CHECK(TimesOf(beats, Beat::ColdSnap) == (std::vector<std::uint32_t>{ 40000 }));
        CHECK(TimesOf(beats, Beat::Slam) == (heroic ? std::vector<std::uint32_t>{ 5000, 37000 }
            : std::vector<std::uint32_t>{ 5000, 30000 }));
        CHECK(TimesOf(beats, Beat::Flood3).size() == (heroic ? 1u : 0u));
        CHECK(TimesOf(beats, Beat::BreathSpot).size() == (heroic ? 1u : 0u));
        // The bars never overlap: Breath 2 s at 10 / 30 / 50, Cold Snap 3 s at 40 (lands at 43, before the ebb).
        for (std::uint32_t b : TimesOf(beats, Beat::Breath))
            CHECK(b + Tune::kBreathCastMs <= Tune::kColdSnapMs || b >= Tune::kColdSnapMs + Tune::kColdSnapCastMs);
        CHECK(Tune::kColdSnapMs + Tune::kColdSnapCastMs < Tune::kEbbMs);
        // Cold Snap lands at high tide (the back band dry on normal, nothing dry but ice on heroic).
        std::uint32_t const lands = Tune::kColdSnapMs + Tune::kColdSnapCastMs;
        CHECK(FloodedBandsAt(lands, heroic) == (heroic ? 3u : 2u));
        // The flood comes before the geyser at 20 s (a geyser on a fresh flood), the Slam before the Breath at 30 s.
        std::size_t flood1 = 0, geyser20 = 0;
        for (std::size_t i = 0; i < beats.size(); ++i)
        {
            if (beats[i].beat == Beat::Flood1)
                flood1 = i;
            if (beats[i].beat == Beat::Geyser && beats[i].atMs == 20000)
                geyser20 = i;
        }
        CHECK(flood1 < geyser20);
    }
    // Heroic: the floe from the 30 s Breath lands at 32 s, 3 s before the back band goes under, and lasts past the ebb.
    CHECK(30000 + Tune::kBreathCastMs + Tune::kDryLookaheadMs <= Tune::kFlood3Ms);
    CHECK(30000 + Tune::kBreathCastMs + Tune::kFloeMs > Tune::kEbbMs);
    // Drenched lasts 8 s after the water: a player out of it by 35 s is dry when Cold Snap lands at 43 s.
    CHECK(Tune::kFlood3Ms + Tune::kDrenchedAfterMs <= Tune::kColdSnapMs + Tune::kColdSnapCastMs);
    // The hard enrage is 6:30.
    CHECK(Tune::kEnrageMs == 390000u);

    return Report("zg_gahzranka_test");
}

// Host tests for ArchaedasLogic.h (Uldaman D9, Archaedas 2748: SP AR0-AR5, rulings 31, 36, 37; s7 #18 A, #22 A,
// #26 (i) (k) (l) A; s3.6, s3.8; rules 24, 39, 44): his spells, texts and tags, the spec's numbers, the marchers per
// wake and the health marks, the ring and its gaps, a lane's legal ends, the Shatterpoint planner, the knockback, the
// Guardians' star, the Warders' gaps and Hardening's clock; F-2e: his Stoned copy, the statues re-forming after a
// Shatterpoint with the ring planner run over whole pulls (decision 1 A, R-2-S3 M-1) and Hardening's aura outliving
// its clock (R-2-S3 M-2).
#include "../src/Uldaman/ArchaedasLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <set>
#include <utility>
#include <vector>

using namespace UldamanArchaedas;
using UldamanRework::kArchaedasSpawn;
using UldamanRework::kWarderPosts;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        std::set<std::uint32_t> const own(kOwnSpells.begin(), kOwnSpells.end());
        CHECK(own.size() == kOwnSpells.size());
        for (std::uint32_t const id : own)
            CHECK(kSpellsArchaedas.Contains(id));
        CHECK(kSpellsArchaedas.first == 215070 && kSpellsArchaedas.last == 215119);
        CHECK(SPELL_WAKE_BEAM == 215070 && SPELL_HARDENED_HIT == 215083);
        // the stock looks and Destroy Earthen Guards are cast as they are, never copied into the slice
        CHECK(!kSpellsArchaedas.Contains(SPELL_ARCHAEDAS_AWAKEN_VISUAL));
        CHECK(!kSpellsArchaedas.Contains(SPELL_STONE_DWARF_AWAKEN_VISUAL));
        CHECK(!kSpellsArchaedas.Contains(UldamanRework::SPELL_DESTROY_EARTHEN_GUARDS));
        // never the hard mode's slice
        for (std::uint32_t const id : own)
            CHECK(!UldamanRework::kSpellsHardMode.Contains(id));

        // the texts: 0-3 stock, 4-6 and 11 D9's, 7-10 the hard mode's
        CHECK(SAY_AGGRO == 0 && YELL_GUARDIANS == 1 && YELL_WARDERS == 2 && SAY_KILL == 3);
        CHECK(EMOTE_WAKE == 4 && EMOTE_TREMOR == 5 && YELL_HARD_MODE == 6 && YELL_DEATH == 11);
        CHECK(kFirstHardModeText == 7 && kLastHardModeText == 10);

        // the tags sit in the block and are distinct
        std::set<std::uint32_t> const tags(kDrillTags.begin(), kDrillTags.end());
        CHECK(tags.size() == kDrillTags.size());
        for (std::uint32_t const t : tags)
            CHECK(t >= kTagBlockFirst && t <= kTagBlockLast);
        CHECK(kTagBlockFirst == 110 && kTagBlockLast == 119);
    }

    void TestNumbers()
    {
        using namespace Tune;
        // SP Build spec AR1-AR5 (N / H)
        CHECK(kWakeFirstMs == 8000 && kWakeEveryMs(false) == 12000 && kWakeEveryMs(true) == 9000);
        CHECK(kLaneWarnMs == 3000 && Near(kMarcherSpeed, 4.f) && Near(kLaneWidthYd, 3.f));
        CHECK(Near(kMarcherPct(false), 40.f) && Near(kMarcherPct(true), 60.f));
        CHECK(Near(kShatterRadiusYd, 10.f) && Near(kShatterPct, 70.f));
        CHECK(Near(kWhirlRadiusYd(false), 5.f) && Near(kWhirlRadiusYd(true), 6.f));
        CHECK(Near(kWhirlPctPerSec(false), 15.f) && Near(kWhirlPctPerSec(true), 25.f) && kWhirlTickMs == 1000);
        CHECK(Near(kWarderRadiusYd, 6.f) && Near(kWarderSpeed, 2.f));
        CHECK(Near(kWarderPct(false), 50.f) && Near(kWarderPct(true), 75.f));
        CHECK(kCrackMs == 8000 && Near(kCrackPctPerSec(false), 8.f) && Near(kCrackPctPerSec(true), 12.f));
        CHECK(kTremorFirstMs == 12000 && kTremorEveryMs == 15000 && kTremorCastMs == 2500);
        CHECK(Near(kTremorRadiusYd, 12.f) && Near(kTremorPct(false), 40.f) && Near(kTremorPct(true), 60.f));
        CHECK(kHardeningFirstMs == 6000 && kHardeningEveryMs == 15000 && kHardeningMs == 10000);
        CHECK(kHardeningSlowPctPerStack == 15 && kHardenedMs == 2000);
        CHECK(Near(kHardenedPct(false), 20.f) && Near(kHardenedPct(true), 30.f));
        CHECK(Near(kGuardiansPct, 70.f) && Near(kWardersPct, 40.f));
        // the stock pull: 4 s after the altar, under the instance's 20 s guard
        CHECK(kWakeDelayMs == 4000 && kWakeDelayMs < UldamanRework::kArchaedasIdleResetMs);
        // every warning above the 1.5 s floor; the cadence leaves the warning plus 0.5 s (RB-29)
        for (std::uint32_t const w : { kLaneWarnMs, kGuardianWakeMs, kWarderWakeMs, kWarderNextLegLeadMs,
                kTremorCastMs })
            CHECK(w >= kWarningFloorMs);
        CHECK(kWakeEveryMs(true) >= kLaneWarnMs + 500 && kTremorEveryMs >= kTremorCastMs + 500);
        // a crack every 2 yd behind a 2 yd/s Warder, 3 yd circles overlap
        CHECK(kCrackRadiusYd * 2.f > kWarderSpeed * float(kCrackEveryMs) / 1000.f);
        // the knockback lands inside the statue ring
        CHECK(kFloorSafeRadiusYd < 30.6f);
    }

    void TestMarchers()
    {
        // normal: 2, then 3 after 70% (ruling 31)
        CHECK(MarchersPerWake(Mode::Normal, 0, false) == 2);
        CHECK(MarchersPerWake(Mode::Normal, 0, true) == 3);
        CHECK(MarchersPerWake(Mode::Normal, 4, true) == 3);     // normal has no steps
        // heroic: 3, 4 at 80%, 5 at 60%, 6 at 40%, 7 at 20% (ruling 36)
        for (std::uint32_t s = 0; s <= 4; ++s)
            CHECK(MarchersPerWake(Mode::Heroic, s, s >= 1) == 3 + s);
        // the hard mode: twice heroic's, 6, 8, 10, 12, 14 (ruling 37, user decision 2 A: heroic's count of each color)
        for (std::uint32_t s = 0; s <= 4; ++s)
            CHECK(MarchersPerWake(Mode::HardMode, s, s >= 1) == 2 * (3 + s));
        CHECK(MarchersPerWake(Mode::HardMode, 4, true) == 14);
        // the ceiling is a net, not a cap the counts reach
        CHECK(MarchersPerWake(Mode::HardMode, 4, true) < Tune::kMarcherCeiling);

        CHECK(ModeFor(false, false) == Mode::Normal && ModeFor(false, true) == Mode::Normal);
        CHECK(ModeFor(true, false) == Mode::Heroic && ModeFor(true, true) == Mode::HardMode);
        CHECK(!HeroicNumbers(Mode::Normal) && HeroicNumbers(Mode::Heroic) && HeroicNumbers(Mode::HardMode));
    }

    void TestMarks()
    {
        std::vector<HealthMark> normal = MarksFor(Mode::Normal);
        CHECK(normal.size() == 2);
        CHECK(Near(normal[0].pct, 70.f) && normal[0].what == Mark::Guardians);
        CHECK(Near(normal[1].pct, 40.f) && normal[1].what == Mark::Warders);

        std::vector<HealthMark> heroic = MarksFor(Mode::Heroic);
        CHECK(heroic.size() == 6);
        for (std::size_t i = 1; i < heroic.size(); ++i)
            CHECK(heroic[i - 1].pct >= heroic[i].pct);
        // 40%: the Warders first, then the step
        std::vector<HealthMark> left = heroic;
        CHECK(TakeCrossed(left, 95.f).empty());
        std::vector<HealthMark> a = TakeCrossed(left, 79.f);
        CHECK(a.size() == 1 && a[0].what == Mark::Step);
        std::vector<HealthMark> b = TakeCrossed(left, 39.f);       // a big hit: 70, 60, 40 (Warders), 40 (step)
        CHECK(b.size() == 4);
        CHECK(b[0].what == Mark::Guardians && b[1].what == Mark::Step && b[2].what == Mark::Warders
            && b[3].what == Mark::Step);
        CHECK(TakeCrossed(left, 39.f).empty());                     // once each
        CHECK(TakeCrossed(left, 0.f).size() == 1 && left.empty());
        CHECK(MarksFor(Mode::HardMode).size() == 6);

        ThresholdLatch latch;
        latch.Arm({ 25.f });
        CHECK(latch.Crossed(30.f).empty() && latch.Crossed(25.f).size() == 1 && latch.Crossed(1.f).empty());
        CHECK(NextDue(9000, 9000, 9100) == 18000);
        CHECK(NextDue(9000, 9000, 40000) == 44500);                 // RB-17: half a period from a late now
    }

    void TestRing()
    {
        Vec2 const c = Center();
        CHECK(Near(c.x, kArchaedasSpawn.x) && Near(c.y, kArchaedasSpawn.y));
        CHECK(Near(AngleBetweenDeg(10.f, 350.f), 20.f) && Near(AngleBetweenDeg(0.f, 180.f), 180.f));
        CHECK(Near(AngleBetweenDeg(370.f, 10.f), 0.f));
        // a point due north (+x) is bearing 0, due west (+y) 90
        CHECK(Near(BearingDeg({ c.x + 10.f, c.y }), 0.f) && Near(BearingDeg({ c.x, c.y + 10.f }), 90.f, 0.05f));
        std::array<Vec2, kGapSlots> const slots = GapSlots();
        for (std::size_t i = 0; i < slots.size(); ++i)
        {
            CHECK(Near(DungeonKit::Distance(slots[i], c), kRingRadiusYd, 0.02f));
            // each slot sits in its gap (the gaps are 44-46 degrees wide: within 22 of the middle)
            float const mid = kGapBearingsDeg[i / kGapSlotsPerGap];
            CHECK(Near(AngleBetweenDeg(BearingDeg(slots[i]), mid), kGapSlotOffsetDeg, 0.05f));
            CHECK(AngleBetweenDeg(BearingDeg(slots[i]), mid) < 22.f);
        }
        // the lower door gap (Temple Door 141869 at bearing 204.6) and the Vault (25.4)
        CHECK(NearestGap(UldamanRework::kTempleDoorLowerSpot.XY()) == 2);
        CHECK(NearestGap(UldamanRework::kVaultSpot.XY()) == 0);
        // the Warder posts (s7 #22 A): in the four gaps, one Warder a gap
        std::set<std::size_t> gaps;
        for (UldamanRework::Point3 const& post : kWarderPosts)
        {
            gaps.insert(NearestGap(post.XY()));
            float const r = DungeonKit::Distance(post.XY(), c);
            CHECK(r > 30.f && r < 33.5f);
        }
        CHECK(gaps.size() == 4);
        // a Warder's leg ends inside the ring, and its next gap is never its own
        for (std::size_t g = 0; g < 4; ++g)
        {
            CHECK(Near(DungeonKit::Distance(WarderGapPoint(g), c), Tune::kWarderGapRadiusYd, 0.02f));
            std::set<std::size_t> seen;
            for (std::uint32_t k = 0; k < 3; ++k)
            {
                std::size_t const next = NextWarderGap(g, [k](std::uint32_t) { return k; });
                CHECK(next != g && next < 4);
                seen.insert(next);
            }
            CHECK(seen.size() == 3);
            CHECK(NextWarderGap(g, {}) != g);
        }
    }

    void TestLaneEnds()
    {
        Vec2 const c = Center();
        std::vector<RingSpot> spots;
        for (float b = 0.f; b < 360.f; b += 30.f)
            spots.push_back({ OnRing(b, kRingRadiusYd), false });
        Vec2 const start = OnRing(0.f, kRingRadiusYd);
        std::vector<bool> freeArr(spots.size(), true);
        std::vector<std::size_t> const ends = LaneEnds(start, spots, freeArr);
        // 90 to 270 by 30: 90, 120, 150, 180, 210, 240, 270
        CHECK(ends.size() == 7);
        for (std::size_t const i : ends)
        {
            CHECK(AngleBetweenDeg(0.f, BearingDeg(spots[i].at)) >= 90.f - 0.01f);
            // a chord 90 degrees or more around is at least 44 yd (NAVMESH 9: 43.9 to 63.3)
            CHECK(DungeonKit::Distance(start, spots[i].at) >= 44.f);
        }
        // taken spots are never ends
        freeArr[6] = false;
        std::vector<std::size_t> const fewer = LaneEnds(start, spots, freeArr);
        CHECK(fewer.size() == 6);
        for (std::size_t const i : fewer)
            CHECK(i != 6);
        // a statue stopped near the middle has no bearing: any free spot
        std::vector<std::size_t> const mid = LaneEnds({ c.x + 1.f, c.y }, spots, freeArr);
        CHECK(mid.size() == 11);
    }

    LaneRun Lane(std::uint32_t id, float fromDeg, float toDeg, std::uint64_t walkAt, bool fresh = true)
    {
        LaneRun l;
        l.id = id;
        l.from = OnRing(fromDeg, kRingRadiusYd);
        l.to = OnRing(toDeg, kRingRadiusYd);
        l.walkAtMs = walkAt;
        l.fresh = fresh;
        return l;
    }

    void TestShatters()
    {
        Vec2 const c = Center();
        // two diameters at right angles from one wake: they meet in the middle at the same time
        LaneRun const a = Lane(1, 0.f, 180.f, 3000);
        LaneRun const b = Lane(2, 90.f, 270.f, 3000);
        std::optional<ShatterPlan> const p = MeetOf(a, b);
        CHECK(p.has_value());
        if (p)
        {
            CHECK(Near(p->at.x, c.x, 0.05f) && Near(p->at.y, c.y, 0.05f));
            CHECK(p->meetMs == 3000 + WalkMs(kRingRadiusYd, Tune::kMarcherSpeed));
            CHECK(p->meetMs < EndMs(a) && p->meetMs < EndMs(b));
        }
        // parallel lanes never meet
        CHECK(!SegmentCross({ 0.f, 0.f }, { 10.f, 0.f }, { 0.f, 1.f }, { 10.f, 1.f }).has_value());
        // s7 #26 (l): the first has reached its end before the second gets to the crossing: no Shatterpoint
        LaneRun const early = Lane(3, 0.f, 180.f, 0);
        LaneRun late = Lane(4, 90.f, 270.f, 0);
        late.walkAtMs = EndMs(early);       // starts when the first is home
        CHECK(!MeetOf(early, late).has_value());
        // later than the crossing but before the first's end: it shatters at the second's arrival
        LaneRun later = Lane(5, 90.f, 270.f, 2000);
        std::optional<ShatterPlan> const q = MeetOf(early, later);
        CHECK(q.has_value() && q->meetMs == ArriveMs(later, q->at) && q->meetMs > ArriveMs(early, q->at));

        // one Shatterpoint per marcher, earliest first; two old lanes never pair with each other
        std::vector<LaneRun> lanes{ Lane(10, 0.f, 180.f, 3000), Lane(11, 90.f, 270.f, 3000),
            Lane(12, 45.f, 225.f, 3000) };
        std::vector<ShatterPlan> const plans = PlanShatters(lanes);
        CHECK(plans.size() == 1);   // three diameters meet in the middle together: one pair, the third walks on
        std::vector<LaneRun> old{ Lane(20, 0.f, 180.f, 0, false), Lane(21, 90.f, 270.f, 0, false) };
        CHECK(PlanShatters(old).empty());
        old[1].fresh = true;
        CHECK(PlanShatters(old).size() == 1);
        old[0].planned = true;
        CHECK(PlanShatters(old).empty());
        // the filter (the hard mode's two colors) drops a pair
        std::vector<LaneRun> two{ Lane(30, 0.f, 180.f, 3000), Lane(31, 90.f, 270.f, 3000) };
        CHECK(PlanShatters(two, [](std::uint32_t, std::uint32_t) { return false; }).empty());
        CHECK(PlanShatters(two, [](std::uint32_t x, std::uint32_t y) { return x == 30 && y == 31; }).size() == 1);
        // the warning to every meeting is at least the lane's (rule 24: a fresh lane steps down kLaneWarnMs on)
        for (ShatterPlan const& s : PlanShatters(lanes))
            CHECK(s.meetMs >= Tune::kLaneWarnMs);
    }

    void TestKnock()
    {
        Vec2 const c = Center();
        Vec2 const from = OnRing(0.f, kRingRadiusYd);
        Vec2 const to = OnRing(180.f, kRingRadiusYd);
        // a player 1 yd to the lane's west side (+y) is thrown west, 8 yd
        Knock const k = KnockFromLane(from, to, { c.x, c.y + 1.f });
        CHECK(Near(k.distance, Tune::kKnockYd, 0.01f));
        CHECK(Near(k.bearing, DungeonKit::kPi / 2.f, 0.01f));
        // and to the east side, east
        Knock const e = KnockFromLane(from, to, { c.x, c.y - 1.f });
        CHECK(Near(e.bearing, 3.f * DungeonKit::kPi / 2.f, 0.01f));
        // near the floor's edge the throw is cut to land inside the safe disc
        Vec2 const edge{ c.x, c.y + 25.f };
        Knock const cut = KnockFromLane(from, to, edge);
        Vec2 const land = DungeonKit::Advance(edge, cut.bearing, cut.distance);
        CHECK(DungeonKit::Distance(land, c) <= Tune::kFloorSafeRadiusYd + 0.01f);
        CHECK(cut.distance < Tune::kKnockYd && cut.distance >= Tune::kKnockMinYd);
        // with no room on its side, across the lane instead (never off the floor)
        Vec2 const rim{ c.x, c.y + 28.5f };
        Knock const flip = KnockFromLane(from, to, rim);
        CHECK(Near(flip.bearing, 3.f * DungeonKit::kPi / 2.f, 0.01f));
        CHECK(DungeonKit::Distance(DungeonKit::Advance(rim, flip.bearing, flip.distance), c)
            <= Tune::kFloorSafeRadiusYd + 0.01f);
        // every throw anywhere on the floor lands inside the safe disc
        for (float x = -28.f; x <= 28.f; x += 4.f)
            for (float y = -28.f; y <= 28.f; y += 4.f)
            {
                Vec2 const p{ c.x + x, c.y + y };
                if (DungeonKit::Distance(p, c) > Tune::kFloorSafeRadiusYd)
                    continue;
                for (float lb : { 0.f, 37.f, 101.f, 199.f })
                {
                    Knock const kk = KnockFromLane(OnRing(lb, kRingRadiusYd), OnRing(lb + 140.f, kRingRadiusYd), p);
                    CHECK(kk.distance <= Tune::kKnockYd + 0.01f);
                    CHECK(DungeonKit::Distance(DungeonKit::Advance(p, kk.bearing, kk.distance), c)
                        <= Tune::kFloorSafeRadiusYd + 0.02f);
                }
            }
        // a player on the line goes to the middle's side
        Vec2 const onLine = DungeonKit::Advance(from, DungeonKit::BearingTo(from, to), 5.f);
        Knock const mid = KnockFromLane(from, OnRing(90.f, kRingRadiusYd), onLine);
        Vec2 const after = DungeonKit::Advance(onLine, mid.bearing, mid.distance);
        CHECK(DungeonKit::Distance(after, c) < DungeonKit::Distance(onLine, c));
        CHECK(RoomAlong(c, 10.f, { c.x + 20.f, c.y }, 0.f) == 0.f);
    }

    void TestStarAndHardening()
    {
        // the six Guardians [DB] (handoff A2 2.2): bearings 25, 83, 144, 203, 264, 329
        std::array<Vec2, 6> const guardians{ { { 121.0f, 280.1f }, { 106.7f, 290.6f }, { 89.7f, 282.8f },
            { 88.1f, 265.3f }, { 102.6f, 255.2f }, { 119.5f, 263.3f } } };
        std::vector<std::size_t> const order = ByBearing(guardians);
        CHECK(order.size() == 6);
        for (std::size_t i = 1; i < order.size(); ++i)
            CHECK(BearingDeg(guardians[order[i - 1]]) <= BearingDeg(guardians[order[i]]));
        for (std::size_t rank = 0; rank < 6; ++rank)
        {
            Vec2 const a = guardians[order[rank]];
            Vec2 const b = guardians[order[StarPartner(rank, 6)]];
            float const len = DungeonKit::Distance(a, b);
            CHECK(len > 29.f && len < 32.5f);      // NAVMESH: 30.1 to 31.4 yd
            // the chord stays off the middle (8.0 to 9.9 yd from him)
            float const midX = (a.x + b.x) / 2.f;
            float const midY = (a.y + b.y) / 2.f;
            float const off = DungeonKit::Distance({ midX, midY }, Center());
            CHECK(off > 7.5f && off < 10.5f);
            CHECK(StarPartner(rank, 6) != rank);
        }
        // six distinct chords: rank -> rank + 2 covers every pair once
        std::set<std::pair<std::size_t, std::size_t>> chords;
        for (std::size_t rank = 0; rank < 6; ++rank)
        {
            std::size_t const p = StarPartner(rank, 6);
            chords.insert({ std::min(rank, p), std::max(rank, p) });
        }
        CHECK(chords.size() == 6);

        CHECK(HardeningStacksAt(0) == 1 && HardeningStacksAt(1999) == 1 && HardeningStacksAt(2000) == 2);
        CHECK(HardeningStacksAt(8000) == 5 && HardeningStacksAt(9999) == 5 && HardeningStacksAt(60000) == 5);
        CHECK(!HardeningPetrifies(9999) && HardeningPetrifies(10000));
        CHECK(Tune::kHardeningMaxStacks * std::uint32_t(Tune::kHardeningSlowPctPerStack) < 100);
    }

    // R-2-S3 M-2: one Hardening in map ticks of `diffMs`. Players update before creatures, so each tick the carrier's
    // aura runs down first, then the boss reads it: gone means "dispelled", elapsed >= 10 s petrifies. The boss sets
    // the duration at the apply and at each stack with `left(elapsed)`. True: the petrify fired.
    bool HardeningPetrifiesInTicks(std::uint32_t diffMs, std::function<std::int32_t(std::uint32_t)> const& left)
    {
        std::uint32_t clock = 0;
        std::int32_t duration = left(0);       // applied in the boss's update at clock 0
        std::uint32_t stacks = 1;
        for (int guard = 0; guard < 1000; ++guard)
        {
            clock += diffMs;
            duration -= std::int32_t(diffMs);   // the carrier's own update (Aura::Update: expired at <= 0)
            if (duration <= 0)
                return false;                   // the boss finds no aura: read as a dispel
            if (HardeningPetrifies(clock))
                return true;
            std::uint32_t const want = HardeningStacksAt(clock);
            if (stacks < want)
            {
                stacks = want;
                duration = left(clock);
            }
        }
        return false;
    }

    void TestHardeningAura()
    {
        // the aura outlives the script's clock by the slack, at the apply and at every stack
        CHECK(Tune::kHardeningAuraSlackMs == 1000);
        CHECK(HardeningAuraLeftMs(0) == std::int32_t(Tune::kHardeningMs + Tune::kHardeningAuraSlackMs));
        for (std::uint32_t e = 0; e <= Tune::kHardeningMs; e += 250)
            CHECK(HardeningAuraLeftMs(e) == std::int32_t(Tune::kHardeningMs - e + Tune::kHardeningAuraSlackMs));
        CHECK(HardeningAuraLeftMs(Tune::kHardeningMs + 500) == std::int32_t(Tune::kHardeningAuraSlackMs));
        // ticks of 50 ms to the slack: the petrify fires every time; the old duration (exactly the time left) never did
        for (std::uint32_t const diff : { 50u, 100u, 137u, 250u, 400u, 999u, 1000u })
        {
            CHECK(HardeningPetrifiesInTicks(diff, [](std::uint32_t e) { return HardeningAuraLeftMs(e); }));
            CHECK(!HardeningPetrifiesInTicks(diff, [](std::uint32_t e)
            {
                return std::int32_t(Tune::kHardeningMs - std::min(e, Tune::kHardeningMs));
            }));
        }
    }

    void TestBossStone()
    {
        // R-2-S3: 10255's FREEZE mechanic is in his stun-immune set: he wears the shared copy (the Keepers' too)
        CHECK(SPELL_BOSS_STONED == UldamanRework::SPELL_STONED_COPY && SPELL_BOSS_STONED == 214721);
        CHECK(UldamanRework::kSpellsShared.Contains(SPELL_BOSS_STONED));
        CHECK(SPELL_BOSS_STONED != UldamanRework::SPELL_STONED && !kSpellsArchaedas.Contains(SPELL_BOSS_STONED));
    }

    void TestReformSpot()
    {
        std::vector<RingSpot> spots;
        for (float b = 0.f; b < 360.f; b += 30.f)
            spots.push_back({ OnRing(b, kRingRadiusYd), false });
        std::vector<bool> freeArr(spots.size(), false);
        // nothing free: nowhere
        CHECK(!ReformSpot(3, spots, freeArr).has_value());
        // its post when free
        freeArr[3] = true;
        freeArr[9] = true;
        CHECK(ReformSpot(3, spots, freeArr) == std::optional<std::size_t>(3));
        // its post taken: the free spot nearest it by bearing (90 -> 120 before 270), ties to the lower index
        freeArr[3] = false;
        freeArr[4] = true;
        CHECK(ReformSpot(3, spots, freeArr) == std::optional<std::size_t>(4));
        freeArr[2] = true;
        CHECK(ReformSpot(3, spots, freeArr) == std::optional<std::size_t>(2));
        freeArr[2] = freeArr[4] = false;
        CHECK(ReformSpot(3, spots, freeArr) == std::optional<std::size_t>(9));
        // across 0 degrees: post 0 taken, 330 and 30 free: the lower index (30)
        std::vector<bool> wrap(spots.size(), false);
        wrap[1] = wrap[11] = true;
        CHECK(ReformSpot(0, spots, wrap) == std::optional<std::size_t>(1));
        CHECK(Tune::kShatterReformMs == 6000 && Tune::kShatterReformMs < Tune::kWakeEveryMs(true));
    }

    // ---- the ring planner over whole pulls (decision 1 A; R-2-S3 M-1) --------------------------------------------
    // Mirrors boss_archaedas_rework.cpp's AR1 bookkeeping with the header's rules: 44 statues in four arcs of 11
    // (NAVMESH 9) plus the 8 gap slots, wakes from 8 s on the mode's cadence and counts (his health falling evenly
    // over the pull: the 20% steps and 70%), a random statue order and end, LaneEnds, PlanShatters (the hard mode: two
    // colors, the colors in turn within a wake), the burst at the meeting, the arrival at the end, the ceiling, and a
    // shattered statue stone again on its post (ReformSpot) `reformMs` after its burst. Players are not modeled (the
    // hard mode's own-color stops only add statues back early).
    struct Rng
    {
        std::uint64_t s;
        std::uint32_t Below(std::uint32_t n)
        {
            s = s * 6364136223846793005ull + 1442695040888963407ull;
            return n ? std::uint32_t(s >> 33) % n : 0;
        }
    };

    struct PullStats
    {
        std::uint32_t wakes = 0;
        std::uint32_t shortWakes = 0;       // a wake that found fewer statues than its count
        std::uint32_t shatters = 0;
        std::uint32_t reforms = 0;
        std::uint32_t maxActive = 0;        // lit or walking right after a wake
    };

    PullStats SimulatePull(Mode mode, std::uint64_t pullMs, std::uint64_t reformMs, std::uint64_t seed)
    {
        enum class St { Stone, Lit, Walking, Gone };
        struct Statue
        {
            St st = St::Stone;
            int spot = -1;
            int post = -1;
            int toSpot = -1;
            Vec2 at;
            LaneRun run;
            bool fresh = false;
            int partner = -1;
            int color = 0;
            std::uint64_t meetMs = 0;
            std::uint64_t endMs = 0;
            std::uint64_t reformAt = 0;
        };
        Rng rng{ seed * 2654435761ull + 17 };
        std::vector<RingSpot> spots;
        for (auto const& [a, b] : { std::pair{ 48.f, 92.f }, { 137.f, 181.f }, { 228.f, 273.f }, { 318.f, 364.f } })
            for (int k = 0; k < 11; ++k)
                spots.push_back({ OnRing(std::fmod(a + (b - a) * float(k) / 10.f, 360.f), kRingRadiusYd), false });
        std::size_t const n = spots.size();
        for (Vec2 const g : GapSlots())
            spots.push_back({ g, true });
        std::vector<int> holder(spots.size(), -1);
        std::vector<bool> reserved(spots.size(), false);
        std::vector<Statue> ws(n);
        for (std::size_t i = 0; i < n; ++i)
        {
            ws[i].spot = ws[i].post = int(i);
            ws[i].at = spots[i].at;
            holder[i] = int(i);
        }
        auto freeSpots = [&]()
        {
            std::vector<bool> f(spots.size());
            for (std::size_t s = 0; s < spots.size(); ++s)
                f[s] = holder[s] < 0 && !reserved[s];
            return f;
        };
        auto leave = [&](int i, std::uint64_t now)
        {
            Statue& w = ws[i];
            if (w.toSpot >= 0)
                reserved[w.toSpot] = false;
            w.toSpot = w.spot = w.partner = -1;
            w.st = St::Gone;
            w.reformAt = now + reformMs;
        };
        PullStats out;
        std::vector<HealthMark> marks = MarksFor(mode);
        std::uint32_t steps = 0;
        bool guardians = false;
        std::uint64_t wakeDue = Tune::kWakeFirstMs;
        for (std::uint64_t now = 0; now <= pullMs; now += 100)
        {
            for (HealthMark const& m : TakeCrossed(marks, 100.f - 100.f * float(now) / float(pullMs)))
            {
                steps += m.what == Mark::Step;
                guardians = guardians || m.what == Mark::Guardians;
            }
            for (std::size_t i = 0; i < n; ++i)            // UpdateShatters
                if (ws[i].partner >= 0 && now >= ws[i].meetMs)
                {
                    int const j = ws[i].partner;
                    ++out.shatters;
                    leave(int(i), now);
                    leave(j, now);
                }
            for (std::size_t i = 0; i < n; ++i)            // UpdateLanes
            {
                Statue& w = ws[i];
                if (w.st == St::Lit && now >= w.run.walkAtMs)
                    w.st = St::Walking;
                if (w.st != St::Walking || now < w.endMs)
                    continue;
                if (w.partner >= 0)
                    ws[w.partner].partner = -1;
                reserved[w.toSpot] = false;
                holder[w.toSpot] = int(i);
                w.spot = w.toSpot;
                w.at = spots[w.spot].at;
                w.toSpot = w.partner = -1;
                w.st = St::Stone;
            }
            for (std::size_t i = 0; i < n; ++i)            // UpdateReforms
            {
                Statue& w = ws[i];
                if (w.st != St::Gone || now < w.reformAt)
                    continue;
                std::optional<std::size_t> const s = ReformSpot(std::size_t(w.post), spots, freeSpots());
                if (!s)
                    continue;
                holder[*s] = int(i);
                w.spot = int(*s);
                w.at = spots[*s].at;
                w.st = St::Stone;
                ++out.reforms;
            }
            if (now < wakeDue)                             // UpdateBeats: Wake
                continue;
            wakeDue = NextDue(wakeDue, Tune::kWakeEveryMs(HeroicNumbers(mode)), now);
            std::uint32_t const wanted = MarchersPerWake(mode, steps, guardians);
            std::uint32_t active = 0;
            std::vector<std::size_t> candidates;
            for (std::size_t i = 0; i < n; ++i)
            {
                active += ws[i].st == St::Lit || ws[i].st == St::Walking;
                if (ws[i].st == St::Stone)
                    candidates.push_back(i);
                ws[i].fresh = false;
            }
            std::uint32_t const want = active + wanted > Tune::kMarcherCeiling
                ? (Tune::kMarcherCeiling > active ? Tune::kMarcherCeiling - active : 0) : wanted;
            for (std::size_t k = candidates.size(); k > 1; --k)
                std::swap(candidates[k - 1], candidates[rng.Below(std::uint32_t(k))]);
            std::uint32_t woken = 0;
            int const first = int(rng.Below(2));
            for (std::size_t const i : candidates)
            {
                if (woken >= want)
                    break;
                Statue& w = ws[i];
                std::vector<std::size_t> const ends = LaneEnds(w.at, spots, freeSpots());
                if (ends.empty())
                    continue;
                std::size_t const end = ends[rng.Below(std::uint32_t(ends.size()))];
                reserved[end] = true;
                if (w.spot >= 0 && holder[w.spot] == int(i))
                    holder[w.spot] = -1;
                w.spot = -1;
                w.toSpot = int(end);
                w.run = LaneRun{};
                w.run.id = std::uint32_t(i);
                w.run.from = w.at;
                w.run.to = spots[end].at;
                w.run.walkAtMs = now + Tune::kLaneWarnMs;
                w.endMs = EndMs(w.run);
                w.st = St::Lit;
                w.fresh = true;
                w.color = (int(woken) + first) % 2;
                w.at = w.run.to;
                ++woken;
            }
            ++out.wakes;
            out.shortWakes += woken < wanted;
            out.maxActive = std::max(out.maxActive, active + woken);
            if (!HeroicNumbers(mode) || !woken)
                continue;
            std::vector<LaneRun> runs;                     // PlanShatterpoints
            for (std::size_t i = 0; i < n; ++i)
                if (ws[i].st == St::Lit || ws[i].st == St::Walking)
                {
                    LaneRun r = ws[i].run;
                    r.planned = ws[i].partner >= 0;
                    r.fresh = ws[i].fresh;
                    runs.push_back(r);
                }
            std::function<bool(std::uint32_t, std::uint32_t)> allowed;
            if (mode == Mode::HardMode)
                allowed = [&ws](std::uint32_t a, std::uint32_t b) { return ws[a].color != ws[b].color; };
            for (ShatterPlan const& p : PlanShatters(runs, allowed))
            {
                if (p.meetMs < now + UldamanRework::kWarningFloorMs)
                    continue;
                ws[p.a].partner = int(p.b);
                ws[p.b].partner = int(p.a);
                ws[p.a].meetMs = ws[p.b].meetMs = p.meetMs;
            }
        }
        return out;
    }

    void TestRingHolds()
    {
        std::uint64_t constexpr kNever = 1000000000ull;
        std::uint32_t constexpr kSeeds = 20;
        // decision 1 A: with the re-form every wake of heroic and the hard mode finds its full count over a 111 s,
        // 180 s and 240 s pull (rulings 36 and 37 hold all fight), under the ceiling, with statues re-forming
        for (Mode const mode : { Mode::Normal, Mode::Heroic, Mode::HardMode })
            for (std::uint64_t const pull : { 111000ull, 180000ull, 240000ull })
                for (std::uint64_t seed = 1; seed <= kSeeds; ++seed)
                {
                    PullStats const p = SimulatePull(mode, pull, Tune::kShatterReformMs, seed);
                    CHECK(p.shortWakes == 0);
                    CHECK(p.wakes >= 8);
                    CHECK(p.maxActive <= Tune::kMarcherCeiling);
                    if (mode != Mode::Normal)
                        CHECK(p.shatters > 0 && p.reforms > 0);
                }
        // the regression (R-2-S3 M-1): with shattered statues gone for good the late wakes run dry, on heroic and
        // far worse in the hard mode; a re-form as slow as 30 s already starves the hard mode
        std::uint32_t heroicShort = 0;
        std::uint32_t hardShort = 0;
        std::uint32_t slowShort = 0;
        for (std::uint64_t seed = 1; seed <= kSeeds; ++seed)
        {
            heroicShort += SimulatePull(Mode::Heroic, 180000, kNever, seed).shortWakes;
            hardShort += SimulatePull(Mode::HardMode, 180000, kNever, seed).shortWakes;
            slowShort += SimulatePull(Mode::HardMode, 180000, 30000, seed).shortWakes;
        }
        CHECK(heroicShort >= kSeeds);
        CHECK(hardShort >= 5 * kSeeds);
        CHECK(slowShort > 0);
    }
}

int main()
{
    TestIds();
    TestNumbers();
    TestMarchers();
    TestMarks();
    TestRing();
    TestLaneEnds();
    TestShatters();
    TestKnock();
    TestStarAndHardening();
    TestHardeningAura();
    TestBossStone();
    TestReformSpot();
    TestRingHolds();
    return Report("uldaman_archaedas_test");
}

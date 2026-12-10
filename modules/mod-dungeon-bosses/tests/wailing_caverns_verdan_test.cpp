// Host tests for VerdanLogic.h (Wailing Caverns D8, Verdan the Everliving 5775): the spell slice, the Living Vine, the
// texts and the row 8 drill tags (710-716); the tuning against the Build spec (docs/dungeons/wailing-caverns-rework.md
// S:1550-1570) and the handoff's digest (section 3.5 D8, 3.6, s7 #10, #23, #29); the attack cadence; Overgrowth (caps,
// the heroic ceiling, reach, the 38 yd ceiling while Serpentis lives, scale, the shake); the Slam cone and the
// Earthshaker circle (Prune); the aim bearing and the tank's Spot; the heroic vine spots and the drag landing on his
// floor (rule 80: off the east rim and the shaft); the Lumbering clock; the rule 18 prune rate; the file pins (NoAssist
// in both UpdateAIs, the slot, the arena guard, rule 47, the registrations, the heroic aims, no cooldown API, sections
// apart).
#include "../src/WailingCaverns/VerdanLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

using namespace WailingCavernsVerdan;
using DungeonKit::Distance;
using DungeonKit::kPi;
using DungeonKit::Vec2;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "WailingCaverns" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    std::size_t Count(std::string const& text, char const* what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + 1))
            ++n;
        return n;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    Vec2 Spawn()
    {
        return { WailingCavernsRework::kVerdanSpawn.x, WailingCavernsRework::kVerdanSpawn.y };
    }

    void TestIds()
    {
        CHECK(kSpellsVerdan.first == 219790 && kSpellsVerdan.last == 219829);
        CHECK(SPELL_SLAM_CAST == 219790);
        CHECK(SPELL_VINE_MARK == 219790 + kSpellsUsed - 1);
        CHECK(SPELL_VINE_MARK <= kSpellsVerdan.last);
        CHECK(NPC_LIVING_VINE == 301805);
        CHECK(NPC_LIVING_VINE >= 301805 && NPC_LIVING_VINE <= 301809);     // section 3.3: D8's creatures
        CHECK(WailingCavernsRework::NPC_VERDAN == 5775);
        CHECK(WailingCavernsRework::BOSS_VERDAN == 6);
        CHECK(WailingCavernsRework::SectionOf(WailingCavernsRework::BOSS_VERDAN)
            == WailingCavernsRework::SECTION_SOUTH);
        CHECK(WailingCavernsRework::SectionOf(WailingCavernsRework::BOSS_SERPENTIS)
            == WailingCavernsRework::SECTION_SOUTH);                        // rule 76: his one cross-boss read
        CHECK(EMOTE_SLAM == 0 && EMOTE_EARTHSHAKER == 1 && EMOTE_FED == 2);
        CHECK(kTagSlam == 710 && kTagEarthshaker == 711 && kTagVines == 712 && kTagVineSpot == 713);
        CHECK(kTagAimSpot == 714 && kTagShake == 715 && kTagDrag == 716);
        CHECK(kTagDrag <= 719);                                             // section 3.9 row 8: 710-719
    }

    void TestTuning()
    {
        using namespace Tune;
        CHECK(kBossHealth(false) == 34000 && kBossHealth(true) == 430000);
        CHECK(kSwingMs == 3000 && Near(kSwingTankPct(false), 12.f) && Near(kSwingTankPct(true), 25.f));
        CHECK(Near(kRunSpeedPct, 60.f));
        CHECK(kSlamWindupMs == 2000 && Near(kSlamArcDeg, 90.f) && Near(kSlamBaseYd, 10.f));
        CHECK(kEarthshakerWindupMs == 3500 && kEarthshakerEverySlams == 3 && Near(kEarthshakerBaseYd, 8.f));
        CHECK(Near(kReachPerStackYd, 1.f));
        CHECK(Near(kSlamPct(false), 40.f) && Near(kSlamPct(true), 60.f) && Near(kSlamPerStackPctHeroic, 10.f));
        CHECK(Near(kShakeBasePct, 4.f) && Near(kShakePerStack, 0.25f));
        CHECK(kVinesFirstMs == 6000 && kVinesEveryMs == 12000 && kVinesWarnMs == 2000);
        CHECK(kVinesTargets(false) == 2 && kVinesTargets(true) == 3 && Near(kVinesRadiusYd, 4.f));
        CHECK(Near(kVinesPct(false), 20.f) && Near(kVinesPct(true), 50.f) && kVinesRootMs == 2000);
        CHECK(kOvergrowthCapNormal == 8 && kTimeStackMs == 20000 && kFeedEveryMs == 10000);
        CHECK(kDragStacks(false) == 1 && kDragStacks(true) == 2 && kDragOutOfReachMs == 4000);
        CHECK(Near(kReachCeilingYd, 38.f));                                 // s7 #23 A
        CHECK(kOvergrowthCeiling < 255);                                    // rule 25: the client counter
        // Rule 81: the normal hits on the teaching ladder, every warning over the floor.
        CHECK(LadderMaxPct(2000) == 40.f && LadderMaxPct(2500) == 40.f && LadderMaxPct(3000) == 50.f);
        CHECK(kSlamPct(false) <= LadderMaxPct(kSlamWindupMs));
        CHECK(kSlamPct(false) <= LadderMaxPct(kEarthshakerWindupMs));
        CHECK(kVinesPct(false) <= LadderMaxPct(kVinesWarnMs));
    }

    void TestCadence()
    {
        // Swing, Slam, swing, Slam, swing, Earthshaker (every third blow), ...
        CHECK(BlowOf(1) == Blow::Swing && BlowOf(2) == Blow::Slam && BlowOf(3) == Blow::Swing);
        CHECK(BlowOf(4) == Blow::Slam && BlowOf(5) == Blow::Swing && BlowOf(6) == Blow::Earthshaker);
        CHECK(BlowOf(12) == Blow::Earthshaker && BlowOf(8) == Blow::Slam && BlowOf(0) == Blow::Swing);
        std::uint32_t swings = 0;
        std::uint32_t slams = 0;
        std::uint32_t shakers = 0;
        for (std::uint32_t a = 1; a <= 60; ++a)
        {
            Blow const b = BlowOf(a);
            swings += b == Blow::Swing;
            slams += b == Blow::Slam;
            shakers += b == Blow::Earthshaker;
        }
        CHECK(swings == 30 && slams == 20 && shakers == 10);
        // A cycle is the swing (3 s) plus the wind-up plus the 3 s to the next swing: about 8 s; three blows (two
        // Slams, an Earthshaker) take about 25.5 s (S:1444: Earthshaker about every 24 s; R-C5 A: a 3.5 s wind-up).
        std::uint32_t const cycle = Tune::kSwingMs + Tune::kSlamWindupMs + Tune::kAfterSlamSwingMs;
        CHECK(cycle == 8000);
        std::uint32_t const three = 2 * cycle + Tune::kSwingMs + Tune::kEarthshakerWindupMs + Tune::kAfterSlamSwingMs;
        CHECK(three == 25500);
        // The first Slam lands 5 s in (a swing at the pull): before the first vines land (8 s). It teaches the bot
        // tank the cone with nothing to aim at (BM-W1: the first Slam cannot be aimed).
        CHECK(Tune::kSwingMs + Tune::kSlamWindupMs < Tune::kVinesFirstMs + Tune::kVinesWarnMs);
        CHECK(NextDue(6000, 12000, 6000) == 18000);
        CHECK(NextDue(6000, 12000, 40000) == 46000);                        // rule 11: never starved
    }

    // R-1-S m4: the time to the next wind-up, and a heroic pull on the swing clock: no vine mark window (its Spots
    // stand in his front) overlaps a Slam or Earthshaker wind-up, and the vines keep their 12 s cadence.
    void TestVineMarksClearOfBlows()
    {
        CHECK(MsToNextBlow(0, 0, false, false) == Tune::kSwingMs);         // attack 1 is a swing, attack 2 the Slam
        CHECK(MsToNextBlow(1, 1200, false, false) == 1200);
        CHECK(MsToNextBlow(2, 3000, false, false) == 6000);                // at a landing: a swing, then the blow
        CHECK(MsToNextBlow(2, 3000, true, false) == 0 && MsToNextBlow(2, 3000, false, true) == 0);
        CHECK(VineMarkMayOpen(Tune::kVineMarkLeadMs, 0) && !VineMarkMayOpen(Tune::kVineMarkLeadMs - 1, 0));
        CHECK(VineMarkMayOpen(0, Tune::kVineMarkDeferMaxMs));
        for (std::uint32_t lag : { 0u, 300u, 700u, 1500u, 2200u })       // the pull's first swing late by `lag`
        {
            std::uint64_t t = 0;
            std::uint32_t timer = lag;
            std::uint32_t attacks = 0;
            bool winding = false;
            std::uint64_t landAt = 0;
            std::uint64_t vinesDue = Tune::kVinesFirstMs;
            std::uint64_t held = 0;
            bool marked = false;
            std::uint32_t vines = 0;
            std::uint32_t overlaps = 0;
            std::vector<std::pair<std::uint64_t, std::uint64_t>> windups;
            std::vector<std::uint64_t> marks;
            while (t < 240000)
            {
                t += 100;
                timer = timer > 100 ? timer - 100 : 0;
                if (winding && t >= landAt)
                {
                    winding = false;
                    timer = Tune::kAfterSlamSwingMs;
                }
                if (!marked && t + Tune::kVineMarkLeadMs >= vinesDue + held)
                {
                    std::uint32_t const toBlow = MsToNextBlow(attacks, timer, winding, false);
                    if (VineMarkMayOpen(toBlow, std::uint32_t(held)))
                    {
                        marked = true;
                        marks.push_back(t);
                    }
                    else
                        held = t + Tune::kVineMarkLeadMs - vinesDue;
                }
                if (t >= vinesDue + held)
                {
                    vinesDue = NextDue(vinesDue, Tune::kVinesEveryMs, t);
                    held = 0;
                    marked = false;
                    ++vines;
                }
                if (!winding && timer == 0)
                {
                    Blow const b = BlowOf(++attacks);
                    timer = Tune::kSwingMs;
                    if (b != Blow::Swing)
                    {
                        winding = true;
                        landAt = t + (b == Blow::Slam ? Tune::kSlamWindupMs : Tune::kEarthshakerWindupMs);
                        windups.emplace_back(t, landAt);
                    }
                }
            }
            for (std::uint64_t m : marks)
                for (auto const& [from, to] : windups)
                    overlaps += m < to && from < m + Tune::kVineMarkLeadMs;
            CHECK(overlaps == 0);
            CHECK(vines >= 19);                                            // 240 s / 12 s, the first at 6 s
            CHECK(marks.size() >= vines);
        }
    }

    void TestOvergrowth()
    {
        // Normal: capped at 8 (an 18 yd Slam, a 16 yd Earthshaker, a 12% shake).
        CHECK(AddOvergrowth(7, 5, false).stacks == 8 && !AddOvergrowth(7, 5, false).ceilingHit);
        CHECK(AddOvergrowth(0, -3, false).stacks == 0);
        CHECK(Near(SlamReach(8, true).yd, 18.f) && Near(EarthshakerReach(8, true).yd, 16.f));
        CHECK(Near(ShakePct(0), 4.f) && Near(ShakePct(1), 5.f) && Near(ShakePct(2), 6.f) && Near(ShakePct(8), 12.f));
        CHECK(Near(SlamPct(false, 8), 40.f));                               // normal: the avoidable hits do not grow
        // Heroic: no design cap; 60% + 10% a stack ("past 7 stacks either kills from full health": 130% at 7).
        CHECK(AddOvergrowth(30, 5, true).stacks == 35 && !AddOvergrowth(30, 5, true).ceilingHit);
        CHECK(Near(SlamPct(true, 0), 60.f) && Near(SlamPct(true, 7), 130.f));
        CHECK(AddOvergrowth(Tune::kOvergrowthCeiling, 1, true).ceilingHit);
        CHECK(AddOvergrowth(Tune::kOvergrowthCeiling, 1, true).stacks == Tune::kOvergrowthCeiling);
        CHECK(AddOvergrowth(3, -10, true).stacks == 0);
        // s7 #23 A: 38 yd while Serpentis lives, uncapped once he is dead (20 stacks: a 30 yd Slam inside his half).
        CHECK(!SlamReach(20, true).ceilingHit && Near(SlamReach(20, true).yd, 30.f));
        CHECK(SlamReach(29, true).ceilingHit && Near(SlamReach(29, true).yd, 38.f));
        CHECK(!SlamReach(29, false).ceilingHit && Near(SlamReach(29, false).yd, 39.f));
        CHECK(Near(EarthshakerReach(40, true).yd, 38.f) && Near(EarthshakerReach(40, false).yd, 48.f));
        // His size.
        CHECK(Near(ScaleFor(0).factor, 1.f) && Near(ScaleFor(8).factor, 1.4f) && Near(ScaleFor(20).factor, 2.f));
        CHECK(ScaleFor(40).ceilingHit && Near(ScaleFor(40).factor, Tune::kScaleCeiling));
        // The clocks: normal one a 20 s (a clean 90 s kill ends at 4), heroic feeding one a 10 s alive.
        CHECK(TimeStacksDue(19999) == 0 && TimeStacksDue(20000) == 1 && TimeStacksDue(90000) == 4);
        CHECK(FeedTicksDue(9999) == 0 && FeedTicksDue(10000) == 1 && FeedTicksDue(35000) == 3);
    }

    void TestPrune()
    {
        Vec2 const apex = Spawn();
        float const facing = 0.f;   // north
        CHECK(InSlam(apex, facing, 10.f, DungeonKit::Advance(apex, 0.f, 9.f)));
        CHECK(InSlam(apex, facing, 10.f, DungeonKit::Advance(apex, 44.f * kPi / 180.f, 9.f)));
        CHECK(!InSlam(apex, facing, 10.f, DungeonKit::Advance(apex, 46.f * kPi / 180.f, 9.f)));   // 90 degrees
        CHECK(!InSlam(apex, facing, 10.f, DungeonKit::Advance(apex, 0.f, 10.5f)));
        CHECK(!InSlam(apex, facing, 10.f, DungeonKit::Advance(apex, kPi, 5.f)));                   // behind him
        CHECK(InEarthshaker(apex, 8.f, DungeonKit::Advance(apex, kPi, 7.9f)));
        CHECK(!InEarthshaker(apex, 8.f, DungeonKit::Advance(apex, kPi, 8.1f)));
        // Ruling 53: each vine cut strips a stack, a blow that cuts any one more.
        CHECK(PruneStrip(0) == 0 && PruneStrip(1) == 2 && PruneStrip(3) == 4);
        std::vector<Vec2> const vines{ DungeonKit::Advance(apex, 0.f, 6.f), DungeonKit::Advance(apex, 0.3f, 7.f),
            DungeonKit::Advance(apex, kPi, 6.f) };
        CHECK(CountCut(vines, apex, facing, 10.f, false) == 2);
        CHECK(CountCut(vines, apex, facing, 10.f, true) == 3);              // Earthshaker cuts all round him
        CHECK(CountCut(vines, apex, kPi, 10.f, false) == 1);
    }

    void TestAim()
    {
        Vec2 const apex = Spawn();
        // Three vines west of him (bearing 90): the aim turns to them; ties go to the tank's own bearing.
        std::vector<Vec2> const west{ DungeonKit::Advance(apex, kPi / 2.f, 6.f),
            DungeonKit::Advance(apex, kPi / 2.f + 0.2f, 7.f), DungeonKit::Advance(apex, kPi / 2.f - 0.2f, 5.f) };
        std::uint32_t count = 0;
        float const b = AimBearing(west, apex, 10.f, 0.f, &count);
        CHECK(count == 3);
        CHECK(std::fabs(b - kPi / 2.f) <= 45.f * kPi / 180.f);
        CHECK(CountCut(west, apex, b, 10.f, false) == 3);
        // Among the bearings that cut all three, the one nearest the tank's (0): the shortest walk.
        CHECK(std::fabs(b - kPi / 2.f) >= 30.f * kPi / 180.f);
        float const fromWest = AimBearing(west, apex, 10.f, kPi / 2.f, &count);
        CHECK(Near(fromWest, kPi / 2.f, 0.01f) && count == 3);
        // Nothing in reach: keep the facing.
        std::vector<Vec2> const far{ DungeonKit::Advance(apex, 1.f, 25.f) };
        CHECK(Near(AimBearing(far, apex, 10.f, 1.5f, &count), 1.5f) && count == 0);
        // The tank's Spot is on his floor, 3 to 6 yd out on the bearing.
        for (int deg = 0; deg < 360; deg += 15)
        {
            float const bearing = float(deg) * kPi / 180.f;
            std::optional<Vec2> const at = AimSpot(apex, bearing);
            if (!at)
                continue;
            CHECK(SpotOk(*at));
            float const d = Distance(apex, *at);
            CHECK(d >= 2.99f && d <= Tune::kAimSpotYd + 0.01f);
        }
        CHECK(AimSpot(apex, 0.f).has_value());
    }

    void TestFloor()
    {
        Vec2 const apex = Spawn();
        CHECK(InRoom(apex));
        CHECK(DistanceToRoomEdge(apex) >= 10.f);
        Vec2 const shaft{ WailingCavernsRework::kShaftMouth.x, WailingCavernsRework::kShaftMouth.y };
        CHECK(!SpotOk(shaft));
        // The east rim (NM: 3-15 yd drops at (-55, 40..52), 28-31 yd from him) is never a spot.
        for (float y = 40.f; y <= 52.f; y += 2.f)
        {
            CHECK(!SpotOk({ -55.f, y }));
            CHECK(!LandingOk({ -55.f, y }));
            CHECK(y < 44.f || !LandingOk({ -56.5f, y }));                 // 1.5 yd inside the rim's bend
        }
        for (Vec2 const& r : kEastRim)
            CHECK(Distance(apex, r) >= 27.f && Distance(apex, r) <= 34.f);  // NM: about 28 to 31 yd from him
        // Heroic vine spots: on his floor, inside his reach, in his front cone, apart from each other.
        for (int deg = 0; deg < 360; deg += 10)
        {
            float const facing = float(deg) * kPi / 180.f;
            for (std::uint32_t stacks : { 0u, 4u, 8u, 20u })
            {
                float const reach = SlamReach(stacks, true).yd;
                std::vector<std::optional<Vec2>> const spots = VineSpots(apex, facing, reach, 3);
                CHECK(spots.size() == 3);
                std::vector<Vec2> placed;
                for (std::optional<Vec2> const& s : spots)
                {
                    if (!s)
                        continue;
                    CHECK(SpotOk(*s));
                    CHECK(InSlam(apex, facing, reach, *s));
                    for (Vec2 const& other : placed)
                        CHECK(Distance(*s, other) >= 1.5f);
                    placed.push_back(*s);
                }
            }
        }
        // Facing the open floor (south-west, toward his half's middle) all three spots exist at 0 stacks.
        float const inward = DungeonKit::BearingTo(apex, { -83.8f, 30.9f }) + kPi;
        std::uint32_t found = 0;
        for (std::optional<Vec2> const& s : VineSpots(apex, DungeonKit::BearingTo(apex, { -100.f, 40.f }), 10.f, 3))
            found += s.has_value();
        CHECK(found == 3);
        (void)inward;
        // The drag lands at his feet on his floor, off the rim.
        for (int deg = 0; deg < 360; deg += 20)
        {
            Vec2 const from = DungeonKit::Advance(apex, float(deg) * kPi / 180.f, 20.f);
            std::optional<Vec2> const at = DragLanding(apex, from, 6.75f);
            CHECK(at.has_value());
            if (at)
                CHECK(Distance(apex, *at) <= 6.76f && SpotOk(*at));
        }
        // R-1-S m5 (rule 80): from anywhere on his floor, the landing is a SpotOk one or none (never his own spot by
        // default, never the rim, the edge or the shaft); standing near the east rim, other bearings still find one.
        std::uint32_t nearRim = 0;
        std::uint32_t nearRimFound = 0;
        for (float x = -110.f; x <= -40.f; x += 1.f)
            for (float y = 0.f; y <= 80.f; y += 1.f)
            {
                Vec2 const p{ x, y };
                if (!InRoom(p))
                    continue;
                for (int deg = 0; deg < 360; deg += 90)
                {
                    std::optional<Vec2> const at = DragLanding(p, DungeonKit::Advance(p, float(deg) * kPi / 180.f,
                        20.f), 6.75f);
                    if (at)
                        CHECK(SpotOk(*at) && Distance(p, *at) <= 6.76f);
                    if (DistanceToRim(p) < 3.f)
                    {
                        ++nearRim;
                        nearRimFound += at.has_value();
                    }
                }
            }
        CHECK(nearRim > 0 && nearRimFound > 0);
        // His floor is inside the island box (the arena guard's bounds, NAVMESH "island").
        for (Vec2 const& p : Room())
            CHECK(WailingCavernsRework::kIslandBox.Contains(p.x, p.y, -25.f));
    }

    void TestLumber()
    {
        LumberClock clock;
        CHECK(!clock.Update(3000, true, false));
        CHECK(!clock.Update(500, true, true));          // his wind-up pauses it
        CHECK(clock.OutMs() == 3000);
        CHECK(clock.Update(1000, true, false));         // 4 s out: dragged
        CHECK(clock.OutMs() == 0);
        CHECK(!clock.Update(3900, true, false));
        CHECK(!clock.Update(100, false, false));        // back in reach: the clock restarts
        CHECK(clock.OutMs() == 0);
    }

    void TestRule18()
    {
        // Heroic prune rate (section 3.6: one stack per 12 s at best): 3 vines root (+3), the next blow cuts all
        // three (-4): -1 a cycle. Two cut and one missed: +1 now and +1 every 10 s it lives.
        CHECK(BestCaseNetPerCycle(3) == -1);
        CHECK(BestCaseNetPerCycle(2) == -1 && BestCaseNetPerCycle(0) == 0);
        CHECK(3 - std::int32_t(PruneStrip(2)) == 0);
        // Normal: a clean 90 s kill ends at 4 stacks (S:1475).
        CHECK(TimeStacksDue(90000) == 4);
        // Normal health window: 222 group DPS x 0.85 x 90 s is about the spec's 17,000; built x2.0 (s7 #5 A).
        CHECK(std::uint32_t(222.0 * 0.85 * 90.0) == 16983);
        CHECK(Tune::kBossHealth(false) == 2 * 17000);
        CHECK(std::uint32_t(4625.0 * 0.85 * 110.0) == 432437);              // heroic 430,000 (the spec's)
    }

    void TestSourcePins()
    {
        std::string const cpp = ReadSource("boss_verdan_the_everliving_rework.cpp");
        CHECK(!cpp.empty());
        // Rule 29 in both AIs, before UpdateVictim.
        CHECK(Count(cpp, "WailingCavernsRework::NoAssist(me);") == 2);
        std::size_t const update = cpp.find("void UpdateAI(uint32 diff) override");
        CHECK(update != std::string::npos);
        CHECK(cpp.find("WailingCavernsRework::NoAssist(me);", update) < cpp.find("UpdateVictim()", update));
        CHECK(Contains(cpp, "BossAI(creature, BOSS_VERDAN)"));
        CHECK(Contains(cpp, "_arena(VerdanArena(), LeashOptions(kKey))"));
        CHECK(Contains(cpp, "OnBossPull(me, kKey);"));
        CHECK(Count(cpp, "ApplySwing();") == 2);                           // ruling 51: reset and pull
        CHECK(Contains(cpp, "me->SetAttackTime(BASE_ATTACK, Tune::kSwingMs);"));
        CHECK(Count(cpp, "me->SetFullHealth();") == 2);                    // rule 47: reset and evade
        CHECK(Contains(cpp, "RegisterDungeonReworkCreatureAI(boss_verdan_the_everliving_rework"));
        CHECK(Contains(cpp, "RegisterDungeonReworkCreatureAI(npc_wc_living_vine"));
        CHECK(Contains(cpp, "WailingCavernsTest::RegisterBoss(\"verdan\""));
        CHECK(Contains(cpp, "d.frontalAims.emplace_back(NPC_LIVING_VINE);"));     // s7 #10 A
        CHECK(Contains(cpp, "d.ignores.emplace_back(NPC_LIVING_VINE);"));
        CHECK(Contains(cpp, ".HoldTankFacing()"));
        CHECK(Contains(cpp, "Tag(kTagSlam)") && Contains(cpp, "Tag(kTagEarthshaker)"));
        CHECK(Contains(cpp, "Tag(kTagVines)"));
        CHECK(Contains(cpp, "Tag(kTagVineSpot)") && Contains(cpp, "Tag(kTagAimSpot)"));
        CHECK(Contains(cpp, "From(BossMechanics::MeasuredFrom::Owner)"));    // Earthshaker: a RunOut (the digest)
        CHECK(Contains(cpp, "SlotState(instance, BOSS_SERPENTIS)"));         // s7 #23 A, the one cross-boss read
        // Loot and hard mode bits never in JustDied (he has none); no cooldown API; no other section's slot read.
        CHECK(!Contains(cpp, "SetHardModeLoot") && !Contains(cpp, "SetLootMode"));
        CHECK(!Contains(cpp, "GetSpellHistory") && !Contains(cpp, "AddCooldown"));
        for (char const* other : { "BOSS_ANACONDRA", "BOSS_COBRAHN", "BOSS_KRESH", "BOSS_MUTANUS", "DATA_FRAGMENT",
            "DATA_HARD_MODE", "DATA_AWAKENING" })
            CHECK(!Contains(cpp, other));
        // Every registration in the logic file of the cpp's tags sits in 710-719.
        CHECK(!Contains(cpp, "Tag(7") && !Contains(cpp, "Tag(6"));
        // R-1-S m4: the marks go through the wait; a blow drops live vine Spots. m5: no landing, no pull.
        CHECK(Contains(cpp, "TryMarkVines();") && Contains(cpp, "VineMarkMayOpen(toBlow"));
        CHECK(cpp.find("CancelAimSpot();\n        CancelVineSpot();") != std::string::npos);
        CHECK(Contains(cpp, "\"drag-no-landing\""));
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestCadence();
    TestVineMarksClearOfBlows();
    TestOvergrowth();
    TestPrune();
    TestAim();
    TestFloor();
    TestLumber();
    TestRule18();
    TestSourcePins();
    return Report("wailing_caverns_verdan_test");
}

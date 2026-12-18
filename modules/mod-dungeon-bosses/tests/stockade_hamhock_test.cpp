// Host tests for HamhockLogic.h (Stormwind Stockade D5, Hamhock 1717): the spell slice and drill tags, the tuning
// against the Build spec and handoff s7 #19 A / #22 A / #28 A, the beats, the volleys and their technical ceiling,
// Static's per-player range and the pair rule, the chain's jump order, Blood on the Stone, and the landing picks on his
// round hall (the gold circle 8 to 18 yd from the nearest player, the fallback, the red bodies clear of the gold), and
// the R-1-B fixes (the hall filter and the body aims' snap, the toss table per instance, the heroic run back: the
// rules and the files' pins).
#include "../src/Stockade/HamhockLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace StockadeHamhock;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Stockade" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 0.001f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::size_t First(std::size_t)
    {
        return 0;
    }

    void TestIds()
    {
        CHECK(kSpellSlice.first == 216810 && kSpellSlice.last == 216869);
        CHECK(SPELL_TOSS_SCOOP == 216810);
        CHECK(SPELL_BLOODLUST == 216826);
        CHECK(SPELL_CHARGE_LOOK == 216827);     // PT1 (user 2026-12-18): the look of his charge to a guard
        CHECK(SPELL_CHARGE_LOOK - SPELL_TOSS_SCOOP + 1 == kSpellCount);
        CHECK(kSpellSlice.Contains(SPELL_STATIC) && kSpellSlice.Contains(SPELL_WINDED));
        // The drill's Hamhock block (BM MechanicDrill.h kStkTagCatch .. kStkTagStaticStacks, WP-G1).
        CHECK(TAG_CATCH == 466 && TAG_BODY == 467 && TAG_SPREAD == 468 && TAG_SPREAD_STATIC == 469);
        CHECK(kDrillTags.size() == 4);
        // This fight's own tags sit outside the drill block (450-475).
        for (std::uint32_t tag : { std::uint32_t(TAG_DROP), std::uint32_t(TAG_CATCH_HIT),
                 std::uint32_t(TAG_CHAIN_TARGET), std::uint32_t(TAG_CRUSH) })
            CHECK(tag > 475);
        // Texts: the stock aggro yell stays group 0 (rule 33); the guard's lines inside Hamhock's band 40-49 on 301520.
        CHECK(SAY_CRUSH == 0 && EMOTE_TOSS == 1 && EMOTE_CHAIN == 2 && EMOTE_BLOODLUST == 3);
        CHECK(SAY_SPLAT == 4 && SAY_THROW_ALL == 5);
        CHECK(kGuardTextBandFirst == 40 && kGuardTextBandLast == 49);
        for (std::uint8_t g : { std::uint8_t(SAY_GUARD_IN_AIR), std::uint8_t(SAY_GUARD_CAUGHT) })
            CHECK(g >= kGuardTextBandFirst && g <= kGuardTextBandLast);
        CHECK(SAY_GUARD_CAUGHT == SAY_GUARD_IN_AIR + 1);
    }

    void TestTuning()
    {
        // HH1 (SP 1355): 10 s then 15 s; heroic 10 s then 12 s; 1.5 s scoop, 3.5 s flight; 3 yd; 20 / 25; 15 / 30.
        CHECK(Tune::kTossFirstMs(false) == 10000 && Tune::kTossEveryMs(false) == 15000);
        CHECK(Tune::kTossFirstMs(true) == 10000 && Tune::kTossEveryMs(true) == 12000);
        CHECK(Tune::kScoopMs == 1500 && Tune::kFlightMs == 3500);
        CHECK(Tune::kScoopMs >= kWarningFloorMs && Tune::kFlightMs >= kWarningFloorMs);
        CHECK(Near(Tune::kCatchRadiusYd, 3.f));
        CHECK(Near(Tune::kCatchPct(false), 20.f) && Near(Tune::kCatchPct(true), 25.f));
        CHECK(Near(Tune::kDropAllPct(false), 15.f) && Near(Tune::kDropAllPct(true), 30.f));
        // s7 #19 A: landings 8 to 18 yd, the fallback at least 6 yd.
        CHECK(Near(Tune::kLandMinYd, 8.f) && Near(Tune::kLandMaxYd, 18.f) && Near(Tune::kLandFallbackMinYd, 6.f));
        CHECK(Tune::kGuardsPerVolley(false) == 1 && Tune::kGuardsPerVolley(true) == 2);
        CHECK(Tune::kWindedMs == 20000);
        // HH2: 8 yd 40% Weakened; heroic 6 yd 60%, no Weakened (s7 #28 A).
        CHECK(Near(Tune::kBodyRadiusYd(false), 8.f) && Near(Tune::kBodyRadiusYd(true), 6.f));
        CHECK(Near(Tune::kBodyPct(false), 40.f) && Near(Tune::kBodyPct(true), 60.f));
        CHECK(Tune::kBodyWeakened(false) && !Tune::kBodyWeakened(true));
        CHECK(Tune::kBloodStonePctPerStack == 15 && Tune::kBloodStoneCap == 3);
        // HH3: 2 s, 5 s then 10 s, 6 s under Bloodlust; 20 / 30 target, 30 / 50 jumps; 8 yd.
        CHECK(Tune::kChainCastMs == 2000 && Tune::kChainFirstMs == 5000);
        CHECK(Tune::kChainEveryMs == 10000 && Tune::kChainLustEveryMs == 6000);
        CHECK(Near(Tune::kChainTargetPct(false), 20.f) && Near(Tune::kChainTargetPct(true), 30.f));
        CHECK(Near(Tune::kChainJumpPct(false), 30.f) && Near(Tune::kChainJumpPct(true), 50.f));
        CHECK(Near(Tune::kChainJumpYd, 8.f) && Near(Tune::kStaticPerStackYd, 1.2f));
        CHECK(Near(Tune::kStaticMaxYd, 38.f));
        // HH4: 2 s, 5 yd, 40 / 60, 15 s then 20 s, heroic follows 1 s.
        CHECK(Tune::kCrushCastMs == 2000 && Tune::kCrushFirstMs == 15000 && Tune::kCrushEveryMs == 20000);
        CHECK(Near(Tune::kCrushRadiusYd, 5.f));
        CHECK(Near(Tune::kCrushPct(false), 40.f) && Near(Tune::kCrushPct(true), 60.f));
        CHECK(Tune::kCrushFollowMs(false) == 0 && Tune::kCrushFollowMs(true) == 1000);
        // HH5: 20 s every 40 s from 20 s, +30%.
        CHECK(Tune::kLustFirstMs == 20000 && Tune::kLustEveryMs == 40000 && Tune::kLustMs == 20000);
        CHECK(Tune::kLustHastePct == 30);
        // No hit scales past 75% (SP approval check).
        for (float pct : { Tune::kCatchPct(true), Tune::kDropAllPct(true), Tune::kBodyPct(true),
                 Tune::kChainTargetPct(true), Tune::kChainJumpPct(true), Tune::kCrushPct(true) })
            CHECK(pct <= 75.f);
    }

    void TestBeats()
    {
        CHECK(NextDue(10000, 15000, 10000) == 25000);
        // A late beat never fires twice in a row (RB-17): half a period from now at least.
        CHECK(NextDue(10000, 15000, 30000) == 37500);
        CHECK(ChainEveryMs(false) == 10000 && ChainEveryMs(true) == 6000);
    }

    void TestVolleys()
    {
        CHECK(GuardsThisVolley(false, 3) == 1 && GuardsThisVolley(false, 0) == 0);
        CHECK(GuardsThisVolley(true, 3) == 2 && GuardsThisVolley(true, 1) == 1 && GuardsThisVolley(true, 0) == 0);
        bool ceiling = true;
        CHECK(BodiesThisVolley(false, 7, &ceiling) == 0 && !ceiling);
        // Heroic: none in the first volley, then one more each (SP 1279-1281).
        CHECK(BodiesThisVolley(true, 0, &ceiling) == 0 && !ceiling);
        CHECK(BodiesThisVolley(true, 1) == 1 && BodiesThisVolley(true, 4) == 4 && BodiesThisVolley(true, 6) == 6);
        CHECK(BodiesThisVolley(true, 11, &ceiling) == 11 && !ceiling);
        // Rule 48: the technical ceiling is reached and reported, never a smaller design cap.
        CHECK(BodiesThisVolley(true, 12, &ceiling) == Tune::kBodiesCeiling && ceiling);
        CHECK(BodiesThisVolley(true, 400, &ceiling) == Tune::kBodiesCeiling && ceiling);
        CHECK(Tune::kBodiesCeiling >= 7);   // past the seventh volley's six, the spec's soft enrage
        CHECK(NormalVolleyKind(2, 1) == NormalVolley::Guard);
        CHECK(NormalVolleyKind(0, 1) == NormalVolley::Body);
        CHECK(NormalVolleyKind(0, 3) == NormalVolley::Body);
        // PT1 (user 2026-12-18): nothing walks back, so a free guard is thrown wherever he stands; None is only every
        // living guard in the air with none dead.
        CHECK(NormalVolleyKind(1, 0) == NormalVolley::Guard && NormalVolleyKind(3, 0) == NormalVolley::Guard);
        CHECK(NormalVolleyKind(0, 0) == NormalVolley::None);
        CHECK(BloodStoneStacks(0) == 0 && BloodStoneStacks(2) == 2 && BloodStoneStacks(3) == 3);
        CHECK(BloodStoneStacks(9) == 3);
    }

    void TestStatic()
    {
        // s7 #19 A: 8 yd, 1.2 a stack: five players fit 14 yd apart through stack 5 and fail at the sixth.
        CHECK(Near(StaticRadius(0), 8.f));
        CHECK(Near(StaticRadius(1), 9.2f));
        CHECK(Near(StaticRadius(5), 14.f));
        CHECK(StaticRadius(6) > 14.f);
        CHECK(Near(StaticRadius(Tune::kStaticCeiling), Tune::kStaticMaxYd));
        CHECK(Near(StaticRadius(255), Tune::kStaticMaxYd));
        // s7 #22 A: the larger of the two, never the sum.
        CHECK(Near(PairRange(8.f, 14.f), 14.f) && Near(PairRange(14.f, 8.f), 14.f));
        CHECK(Reaches(10.f, 8.f, 14.f) && Reaches(10.f, 14.f, 8.f));
        CHECK(!Reaches(15.f, 8.f, 14.f));
        CHECK(!Reaches(20.f, 14.f, 14.f));  // a sum (28) would reach
        CHECK(Reaches(8.f, 8.f, 8.f) && !Reaches(8.01f, 8.f, 8.f));
    }

    void TestChainOrder()
    {
        // Five players on a line.
        auto line = [](float gap, std::vector<float> radii)
        {
            return [gap, radii](std::size_t i, std::size_t j)
            {
                float const d = std::fabs(float(i) - float(j)) * gap;
                return Reaches(d, radii[i], radii[j]);
            };
        };
        std::vector<float> const plain(5, 8.f);
        std::vector<std::size_t> all = ChainOrder(5, 0, line(7.f, plain));
        CHECK(all.size() == 5 && all[0] == 0 && all[1] == 1 && all[4] == 4);
        // Stacked everyone (SP lazy play): four jumps.
        std::vector<std::size_t> stacked = ChainOrder(5, 2, [](std::size_t, std::size_t) { return true; });
        CHECK(stacked.size() == 5 && stacked[0] == 2);
        // Spread past 8 yd: the target alone.
        std::vector<std::size_t> alone = ChainOrder(5, 2, line(9.f, plain));
        CHECK(alone.size() == 1 && alone[0] == 2);
        // Breadth first from the middle: both neighbors in the first round, lowest index first.
        std::vector<std::size_t> mid = ChainOrder(5, 2, line(7.f, plain));
        CHECK(mid.size() == 5 && mid[1] == 1 && mid[2] == 3);
        // Static on one player (stack 2: 10.4 yd) carries the bolt 9 yd to him and from him.
        std::vector<float> one{ 8.f, StaticRadius(2), 8.f, 8.f, 8.f };
        std::vector<std::size_t> carried = ChainOrder(5, 0, line(9.f, one));
        CHECK(carried.size() == 3 && carried[1] == 1 && carried[2] == 2);
        CHECK(ChainOrder(3, 5, line(1.f, plain)).empty());
    }

    // His hall (StockadeRework.h): round, r 16.5 at (105.1, -106.1), z -38 to -31.
    void TestLandings()
    {
        Arena const hall = StockadeRework::HamhockArena();
        float const z = -35.1f;
        std::vector<Vec2> const grid = LandingGrid(hall, z, Tune::kCatchRadiusYd);
        CHECK(grid.size() > 100);
        bool allInside = true;
        for (Vec2 const& p : grid)
            if (!CircleInArena(hall, p, Tune::kCatchRadiusYd, z)
                || DungeonKit::Distance(p, StockadeRework::kHamhockHallCenter)
                    > StockadeRework::kHamhockHallRadius - Tune::kCatchRadiusYd + 0.01f)
                allInside = false;
        CHECK(allInside);
        CHECK(LandingGrid(Arena(), z, 3.f).empty());
        CHECK(LandingGrid(hall, -50.f, 3.f).empty());   // off the hall's z band

        // Five players around him 11 yd apart in a cross: a landing 8 to 18 yd from all of them (or the fallback).
        Vec2 const c = StockadeRework::kHamhockHallCenter;
        std::vector<Vec2> spread{ { c.x, c.y }, { c.x + 11.f, c.y }, { c.x - 11.f, c.y }, { c.x, c.y + 11.f },
            { c.x, c.y - 11.f } };
        LandingRule const rule;
        std::size_t picks = 0;
        for (std::size_t r = 0; r < 20; ++r)
        {
            auto rand = [r](std::size_t n) { return (r * 7919u) % n; };
            std::optional<LandingPick> const pick = PickLanding(grid, spread, {}, rule, rand);
            if (!pick)
                continue;
            ++picks;
            float const d = NearestDistance(grid[pick->index], spread);
            CHECK(pick->fallback ? d >= rule.fallbackMinYd : (d >= rule.minYd && d <= rule.maxYd));
            CHECK(Near(d, pick->nearestYd));
        }
        CHECK(picks == 20);

        // Players everywhere 6 yd apart: nothing 8 yd from all and nothing 6 yd from all: no landing.
        std::vector<Vec2> crowd;
        for (float x = c.x - 18.f; x <= c.x + 18.f; x += 6.f)
            for (float y = c.y - 18.f; y <= c.y + 18.f; y += 6.f)
                crowd.push_back({ x, y });
        CHECK(!PickLanding(grid, crowd, {}, rule, First).has_value());
        // A wider lattice with a 10 yd minimum nothing meets: the fallback, the farthest point at 6 yd or more.
        std::vector<Vec2> sparse;
        for (float x = c.x - 18.f; x <= c.x + 18.f; x += 13.f)
            for (float y = c.y - 18.f; y <= c.y + 18.f; y += 13.f)
                sparse.push_back({ x, y });
        LandingRule tight;
        tight.minYd = 10.f;
        std::optional<LandingPick> const fb = PickLanding(grid, sparse, {}, tight, First);
        CHECK(fb && fb->fallback && fb->nearestYd >= tight.fallbackMinYd);

        // A second gold circle of the volley keeps kGoldApartYd from the first.
        std::optional<LandingPick> const a = PickLanding(grid, spread, {}, rule, First);
        CHECK(a.has_value());
        if (a)
        {
            std::vector<KeepApart> keep{ { grid[a->index], Tune::kGoldApartYd } };
            for (std::size_t r = 0; r < 10; ++r)
            {
                auto rand = [r](std::size_t n) { return (r * 104729u) % n; };
                std::optional<LandingPick> const b = PickLanding(grid, spread, keep, rule, rand);
                if (b)
                    CHECK(DungeonKit::Distance(grid[a->index], grid[b->index]) >= Tune::kGoldApartYd);
            }
        }
        // No players (a GM pull): anything on the floor.
        CHECK(PickLanding(grid, {}, {}, rule, First).has_value());
    }

    void TestBodies()
    {
        Arena const hall = StockadeRework::HamhockArena();
        Vec2 const c = StockadeRework::kHamhockHallCenter;
        std::vector<Vec2> const grid = LandingGrid(hall, -35.1f, Tune::kLandingWallMarginYd);
        float const body = Tune::kBodyRadiusYd(true);
        float const keepYd = Tune::kCatchRadiusYd + body + Tune::kBodyGoldGapYd;
        std::vector<Vec2> const golds{ { c.x + 8.f, c.y } };
        // Two players: one clear of the gold (hit where he stands), one beside it (moved clear of it).
        std::vector<Vec2> const aims{ { c.x - 8.f, c.y }, { c.x + 10.f, c.y } };
        std::vector<Vec2> spots = PickBodySpots(grid, aims, golds, 6, body, Tune::kCatchRadiusYd, First);
        CHECK(spots.size() == 6);
        if (spots.size() == 6)
        {
            CHECK(Near(spots[0].x, aims[0].x) && Near(spots[0].y, aims[0].y));
            for (Vec2 const& s : spots)
                CHECK(DungeonKit::Distance(s, golds[0]) >= keepYd);
            // The extras land near the gold ("near them").
            for (std::size_t i = 2; i < spots.size(); ++i)
                CHECK(DungeonKit::Distance(spots[i], golds[0]) <= keepYd + Tune::kBodyNearGoldYd + 0.01f);
        }
        // Normal: one 8 yd body on a player, no gold in the air.
        std::vector<Vec2> one = PickBodySpots(grid, { { c.x + 3.f, c.y + 3.f } }, {}, 1, Tune::kBodyRadiusYd(false),
            Tune::kCatchRadiusYd, First);
        CHECK(one.size() == 1 && !one.empty() && Near(one[0].x, c.x + 3.f));
        // Nothing clear of the gold: no body, never one on the gold.
        std::vector<Vec2> const tiny{ { c.x, c.y } };
        CHECK(PickBodySpots(tiny, {}, { { c.x, c.y } }, 3, body, Tune::kCatchRadiusYd, First).empty());
        CHECK(PickBodySpots(grid, aims, golds, 0, body, Tune::kCatchRadiusYd, First).empty());
    }

    // R-1-B m-3: a body aim off the grid lands on the grid point nearest it; one on the grid stands.
    void TestHallSnap()
    {
        Arena const hall = StockadeRework::HamhockArena();
        Vec2 const c = StockadeRework::kHamhockHallCenter;
        std::vector<Vec2> const grid = LandingGrid(hall, -35.1f, Tune::kLandingWallMarginYd);
        CHECK(!grid.empty());
        Vec2 const inside{ c.x + 3.3f, c.y - 2.2f };
        Vec2 const kept = SnapToCandidates(inside, grid);
        CHECK(Near(kept.x, inside.x) && Near(kept.y, inside.y));
        // A player in the doorway, past the hall's 16.5 yd: off the arena, snapped onto the floor inside it.
        Vec2 const door{ c.x + 17.5f, c.y };
        CHECK(!hall.Contains(door, -35.1f));
        Vec2 const snapped = SnapToCandidates(door, grid);
        CHECK(!(Near(snapped.x, door.x) && Near(snapped.y, door.y)));
        CHECK(hall.Contains(snapped, -35.1f));
        CHECK(DungeonKit::Distance(snapped, c) <= StockadeRework::kHamhockHallRadius);
        // No grid: the aim stands.
        Vec2 const bare = SnapToCandidates(door, {});
        CHECK(Near(bare.x, door.x) && Near(bare.y, door.y));
    }

    // PT1 (user 2026-12-18): he charges to each guard of a volley in turn, stopping short of him.
    void TestCharge()
    {
        Vec2 const from{ 0.f, 0.f };
        Vec2 const stop = ChargeStop(from, { 10.f, 0.f }, Tune::kChargeStandOffYd);
        CHECK(Near(stop.x, 8.f) && Near(stop.y, 0.f));
        Vec2 const diag = ChargeStop({ 1.f, 1.f }, { 4.f, 5.f }, 2.f);     // 5 yd away: 3 yd along the line
        CHECK(Near(diag.x, 2.8f) && Near(diag.y, 3.4f));
        CHECK(Near(DungeonKit::Distance(diag, { 4.f, 5.f }), 2.f));
        // Already beside him: he stays where he stands.
        Vec2 const close = ChargeStop(from, { 1.5f, 0.f }, Tune::kChargeStandOffYd);
        CHECK(Near(close.x, 0.f) && Near(close.y, 0.f));
        // The timeout: travel time at the charge speed plus the grace; never below the grace.
        CHECK(ChargeTimeoutMs(24.f) == 1000 + Tune::kChargeGraceMs);
        CHECK(ChargeTimeoutMs(0.f) == Tune::kChargeGraceMs);
        CHECK(ChargeTimeoutMs(-3.f) == Tune::kChargeGraceMs);
        CHECK(ChargeTimeoutMs(33.f) > ChargeTimeoutMs(10.f));
        // Across the whole hall (two radii) the charge lands well inside a volley interval.
        CHECK(ChargeTimeoutMs(2.f * StockadeRework::kHamhockHallRadius) < Tune::kTossEveryMs(true));
        CHECK(Tune::kScoopWaitMs > Tune::kScoopMs);
        CHECK(Tune::kChargeArriveYd < Tune::kChargeStandOffYd);
    }

    // R-1-B m-3, m-4, n-1, Q1 B: wired in the boss file and the toss trick (engine code: pinned by text).
    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_hamhock_rework.cpp");
        std::string const toss = ReadSource("HostageTrickToss.cpp");
        std::string const tricks = ReadSource("HostageTricks.h");
        CHECK(!boss.empty() && !toss.empty() && !tricks.empty());
        CHECK(Contains(boss, "_hall.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ())"));
        CHECK(Contains(boss, "SnapToCandidates(DungeonKit::PlaneOf(player), _bodyCandidates)"));
        CHECK(Contains(boss, "HostageTricks::LiveTossLandings(me)"));
        // PT1 (user 2026-12-18): a caught guard stays where he was caught (kneeling); the volley picks free guards.
        CHECK(Contains(boss, "spec.walkBackToPile = false;"));
        CHECK(!Contains(boss, "spec.walkBackToPile = true;") && !Contains(boss, "runBackToPile"));
        CHECK(!Contains(boss, "GuardsOnPile") && !Contains(boss, "HasAura(SPELL_SHACKLED)"));
        CHECK(Contains(boss, "std::vector<Creature*> pool = FreeGuards();"));
        CHECK(Contains(boss, "if (guard && !_inToss.count(guard->GetGUID()))"));
        CHECK(Contains(boss, "_inToss.erase(victim);\n        if (!_engaged)"));
        CHECK(Contains(boss, "StayWhereCaught(victim);"));
        CHECK(Contains(boss, "guard->SetStandState(UNIT_STAND_STATE_KNEEL);"));
        CHECK(!Contains(boss, "if (i == 0)\n                spec.scoopText"));
        // PT1 (user 2026-12-18): the charges. The run updates every tick before the bar check; while it runs the
        // Crush, the lightning, the next volley and his melee wait; each step is logged.
        CHECK(Contains(boss, "UpdateRun();"));
        CHECK(Contains(boss, "if (me->HasUnitState(UNIT_STATE_CASTING))\n            return;\n        if (_run.step != "
            "RunStep::Idle)\n            return;"));
        CHECK(Contains(boss, "MoveCharge(stop.x, stop.y, guard->GetPositionZ(), Tune::kChargeSpeedYd,\n"
            "                    kPointChargeGuard, nullptr, true);"));
        CHECK(Contains(boss, "id == kPointChargeGuard && _run.step == RunStep::Charging"));
        CHECK(Contains(boss, "me->CastSpell(me, SPELL_CHARGE_LOOK, true);"));
        CHECK(Contains(boss, "StartRun(std::move(picks), bodies, bodyDisplay);"));
        for (char const* key : { "LogHh(\"charge\"", "LogHh(\"charge-timeout\"", "LogHh(\"charge-scoop\"",
                 "LogHh(\"charge-thrown\"", "LogHh(\"charge-skip\"", "LogHh(\"return\"" })
            CHECK(Contains(boss, key));
        CHECK(!Contains(boss, "SetInCombatWithZone") && !Contains(boss, "EnterEvadeMode()"));
        CHECK(Contains(tricks, "LiveTossLandings(Creature const* owner)"));
        CHECK(Contains(tricks, "bool runBackToPile = false;"));
        CHECK(Contains(toss, "map ? map->GetInstanceId() : 0u"));
        CHECK(!Contains(toss, "owner.GetRawValue()"));
        CHECK(Contains(toss, "_arena.Contains(PlaneOf(player->GetPosition()), player->GetPositionZ())"));
        CHECK(Contains(toss, "victim->SetWalk(!_spec.runBackToPile);"));
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestBeats();
    TestVolleys();
    TestStatic();
    TestChainOrder();
    TestLandings();
    TestBodies();
    TestHallSnap();
    TestCharge();
    TestFilePins();
    return Report("stockade_hamhock_test");
}

// Host tests for SlipkikLogic.h (Dire Maul D13, Guard Slip'kik 14323): the spell slice, the texts, the stock ids and
// the North drill tags (576-582, 584, 585, 626-628); the tuning against the Build spec
// (docs/dungeons/dire-maul-3-north.md GS1-GS13, Build spec 888-951) and the handoff's digest; his hall (the box, the
// column); the Ice Trap's spot behind a player; the wire partner; the path rules (traps and wires on a throw, a drag or
// a step); the throw's length at the walls; the detour round the Fixed Trap; the favor's ledger; the beat clock; Da
// Court's web (HM11); the file pins (NoAssist first in UpdateAI, the slot, the arena guard, rule 47, KT-DM's Yield, the
// court move's registration, no cooldown API, bots never take a trap apart).
#include "../src/DireMaul/SlipkikLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulSlipkik;
using DungeonKit::Distance;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(kSpellsSlipkik.first == 218140 && kSpellsSlipkik.last == 218199);
        CHECK(SPELL_TRAP_THROW_LOOK == 218140 && SPELL_ICE_ROOT == 218142);
        CHECK(SPELL_TRAP_PARTS == 218157 && SPELL_DISARM == 218158 && SPELL_CAUGHT == 218160);
        CHECK(SPELL_FRENZY == 218161 && SPELL_FRENZY_HEROIC == 218162);
        CHECK(SPELL_COURT_WIRE_HIT == 218140 + kSpellsUsed - 1);
        CHECK(SPELL_COURT_WIRE_HIT <= kSpellsSlipkik.last);
        CHECK(SPELL_STOCK_STRIKE == 15580 && SPELL_STOCK_SAVVY == 22820 && kStockGossipMenu == 5733);
        CHECK(DireMaulRework::NPC_SLIPKIK == 14323 && DireMaulRework::NPC_KNOT == 14338);
        CHECK(DireMaulRework::BOSS_SLIPKIK == 12);
        CHECK(DireMaulRework::FAVOR_SLIPKIK == 3);
        CHECK(DireMaulRework::GO_YIELD_CHEST_SLIPKIK == 301493);
        CHECK(DireMaulRework::SPELL_SLIPKIKS_SAVVY == 217164);     // the favor buff is the instance's, not this WP's
        CHECK(NPC_FIRE_PATCH == 301705);
        CHECK(TrapObjectOf(TrapKind::Ice) == 301517 && TrapObjectOf(TrapKind::Fire) == 301518
            && TrapObjectOf(TrapKind::Spring) == 301519);
        CHECK(GO_BROKEN_TRAP == 179485 && GO_FIXED_TRAP == 179512);
        CHECK(EMOTE_FRENZY == 0 && SAY_DOH == 1 && YELL_AGGRO == 2 && YELL_TRAP == 3 && YELL_YANK == 4
            && YELL_GOTCHA == 5 && YELL_SMASH == 6 && YELL_YIELD == 7 && YELL_DEATH == 8 && SAY_KNOW_STEP == 9);
        CHECK(KNOT_YELL_PULL == 1 && KNOT_YELL_PARTS == 2 && KNOT_YELL_DONE == 3);
        CHECK(kTagIceTrap == 576 && kTagFireTrap == 577 && kTagFirePatch == 578 && kTagSpringTrap == 579
            && kTagTripwire == 580 && kTagShieldCharge == 581 && kTagYank == 582 && kTagGotcha == 584
            && kTagYankMark == 585);
        CHECK(kTagCourtTrap == 626 && kTagCourtWire == 627 && kTagCourtSprung == 628);
        CHECK(TrapTagOf(TrapKind::Ice) == 576 && TrapTagOf(TrapKind::Fire) == 577
            && TrapTagOf(TrapKind::Spring) == 579);
    }

    void TestTuning()
    {
        CHECK(Tune::kBossHealth(false) == 160000 && Tune::kBossHealth(true) == 260000);
        CHECK(Tune::kTrapFirstMs == 6000 && Tune::kTrapEveryMs(false) == 8000 && Tune::kTrapEveryMs(true) == 6000);
        CHECK(Tune::kTrapArmMs == 2000 && Near(Tune::kTrapRadiusYd, 4.f) && Near(Tune::kTrapBehindYd, 5.f));
        CHECK(Near(Tune::kIcePct(false), 30.f) && Near(Tune::kIcePct(true), 40.f) && Tune::kRootMs == 6000);
        CHECK(Near(Tune::kFirePct, 40.f) && Near(Tune::kFirePatchYd, 6.f) && Tune::kFirePatchMs == 20000
            && Tune::kFirePatchTickMs == 1000 && Near(Tune::kFirePatchPct, 20.f));
        CHECK(Near(Tune::kSpringPct, 30.f) && Near(Tune::kSpringThrowYd, 20.f));
        CHECK(Near(Tune::kWireMaxYd, 25.f) && Near(Tune::kWireWidthYd, 1.f));
        CHECK(Tune::kChargeFirstMs == 10000 && Tune::kChargeEveryMs == 14000 && Tune::kChargeMarkMs == 2000);
        CHECK(Near(Tune::kChargeWidthYd, 6.f) && Near(Tune::kChargePct(false), 50.f)
            && Near(Tune::kChargePct(true), 70.f) && Near(Tune::kChargeThrowYd, 15.f));
        CHECK(Tune::kYankFirstMs == 16000 && Tune::kYankEveryMs == 18000 && Tune::kYankMarkMs == 1500);
        CHECK(Near(Tune::kYankPct(false), 20.f) && Near(Tune::kYankPct(true), 30.f));
        CHECK(Near(Tune::kYankMaxRangeYd, 35.f) && Near(Tune::kYankStickYd, 3.f));
        CHECK(Tune::kGotchaCastMs == 3000 && Near(Tune::kGotchaRadiusYd, 4.f));
        CHECK(Near(Tune::kGotchaPct(false), 60.f) && Near(Tune::kGotchaPct(true), 90.f));
        CHECK(Tune::kDisarmMs == 3000 && Tune::kPartsNeeded == 3 && Tune::kCaughtMs == 6000);
        CHECK(Near(Tune::kFrenzyHastePct(false), 50.f) && Near(Tune::kFrenzyHastePct(true), 75.f));
        CHECK(Near(Tune::kFrenzyDamagePct(false), 30.f) && Near(Tune::kFrenzyDamagePct(true), 40.f));
        CHECK(Near(Tune::kYieldPct, 10.f));
        CHECK(Tune::kStrikeEveryMinMs == 5000 && Tune::kStrikeEveryMaxMs == 8000);
        // Rule 18: every warning at least the 1.5 s floor.
        for (std::uint32_t ms : { Tune::kTrapArmMs, Tune::kChargeMarkMs, Tune::kYankMarkMs, Tune::kGotchaCastMs })
            CHECK(ms >= DireMaulRework::kWarningFloorMs);
        CHECK(TrapPct(TrapKind::Ice, false) == 30.f && TrapPct(TrapKind::Ice, true) == 40.f);
        CHECK(TrapPct(TrapKind::Fire, true) == 40.f && TrapPct(TrapKind::Spring, true) == 30.f);
    }

    void TestKinds()
    {
        for (std::uint32_t n = 0; n < 9; ++n)
            CHECK(KindOfThrow(n, false) == TrapKind::Ice);
        CHECK(KindOfThrow(0, true) == TrapKind::Ice && KindOfThrow(1, true) == TrapKind::Fire
            && KindOfThrow(2, true) == TrapKind::Spring && KindOfThrow(3, true) == TrapKind::Ice);
        CHECK(NextDue(6000, 8000, 6000) == 14000);
        CHECK(NextDue(6000, 8000, 13000) == 17000);     // late: half a period from now
    }

    void TestHall()
    {
        CHECK(OnHallFloor({ kSpawn.x, kSpawn.y }));
        CHECK(OnHallFloor({ kBrokenTrapSpot.x, kBrokenTrapSpot.y }));
        CHECK(OnHallFloor({ kKnotSpot.x, kKnotSpot.y }));
        CHECK(!OnHallFloor({ 488.6f, 591.0f }));                // the column
        CHECK(!OnHallFloor({ kHallMinX + 0.5f, 560.f }));       // inside the inset
        CHECK(!OnHallFloor({ 600.f, 560.f }, 2.f));             // no room round it
        CHECK(OnHallFloor({ 520.f, 560.f }, 2.f));
        CHECK(HallPolygon().size() == 4);
        float const width = kHallMaxY - kHallMinY;
        float const length = kHallMaxX - kHallMinX;
        CHECK(Near(length, 152.f) && Near(width, 93.f));        // NAVMESH North 4: 152 by 93, not 52
        CHECK(Near(Distance({ kSpawn.x, kSpawn.y }, { kBrokenTrapSpot.x, kBrokenTrapSpot.y }), 18.4f, 0.3f));
    }

    void TestTrapSpot()
    {
        Vec2 const boss{ 530.f, 560.f };
        Vec2 const player{ 540.f, 560.f };
        std::vector<Vec2> none;
        auto spot = TrapSpotBehind(boss, player, none);
        CHECK(spot.has_value());
        if (spot)
        {
            CHECK(Near(spot->x, 545.f) && Near(spot->y, 560.f));     // 5 yd behind, away from him
            CHECK(Distance(*spot, player) > Tune::kTrapRadiusYd);
        }
        // A standing trap 6.5 yd from the straight spot: it turns (30 degrees, away from it) to keep 8 yd apart.
        std::vector<Vec2> standing{ { 545.f, 553.5f } };
        auto turned = TrapSpotBehind(boss, player, standing);
        CHECK(turned.has_value());
        if (turned)
        {
            CHECK(Distance(*turned, { 545.f, 553.5f }) >= Tune::kTrapMinCenterYd);
            CHECK(Near(Distance(*turned, player), Tune::kTrapBehindYd));
            CHECK(turned->y > 560.f);
        }
        // A standing trap straight behind: no turn up to 90 degrees gets 8 yd from it; the player is skipped.
        CHECK(!TrapSpotBehind(boss, player, std::vector<Vec2>{ { 545.f, 560.f } }).has_value());
        // Against the east wall: straight behind is off the floor; a turned spot is on it with 2 yd round it.
        Vec2 const wallPlayer{ kHallMaxX - 4.f, 560.f };
        auto wall = TrapSpotBehind({ kHallMaxX - 20.f, 560.f }, wallPlayer, none);
        CHECK(wall.has_value());
        if (wall)
            CHECK(OnHallFloor(*wall, Tune::kTrapClearanceYd));
        // Boxed in by standing traps on every turn: skipped.
        std::vector<Vec2> ring;
        for (float deg : Tune::kTrapTurnDeg)
            ring.push_back(DungeonKit::Advance(player, deg * kPi / 180.f, Tune::kTrapBehindYd));
        CHECK(!TrapSpotBehind(boss, player, ring).has_value());
    }

    void TestWirePartner()
    {
        std::vector<Vec2> standing{ { 500.f, 560.f }, { 520.f, 560.f }, { 560.f, 560.f } };
        auto p = WirePartner({ 530.f, 560.f }, standing);
        CHECK(p.has_value() && *p == 1);
        CHECK(!WirePartner({ 530.f, 600.f }, std::vector<Vec2>{ { 530.f, 560.f } }).has_value());  // 40 yd: none
        CHECK(WirePartner({ 530.f, 585.f }, std::vector<Vec2>{ { 530.f, 560.f } }).has_value());   // 25 yd: joined
        CHECK(!WirePartner({ 530.f, 560.f }, std::vector<Vec2>{}).has_value());
    }

    void TestPaths()
    {
        std::vector<TrapOnFloor> traps{ { 1, { 520.f, 560.f }, true }, { 2, { 540.f, 563.f }, true },
            { 3, { 530.f, 575.f }, true }, { 4, { 550.f, 560.f }, false } };
        std::vector<WireOnFloor> wires{ { 1, 3, 4, { 530.f, 575.f }, { 545.f, 575.f }, true } };
        // A drag from (560, 560) to (510, 560): trap 4 is not armed (no spring); traps 2 and 1, nearest the start
        // first.
        PathSprings s = SpringsOnPath({ 560.f, 560.f }, { 510.f, 560.f }, traps, wires);
        CHECK(s.traps.size() == 2 && s.traps[0] == 2 && s.traps[1] == 1);
        CHECK(s.wires.empty());
        // A step across the wire springs both of its traps (3 and 4), the unarmed one included through the wire.
        PathSprings w = SpringsOnPath({ 538.f, 573.f }, { 538.f, 577.f }, std::vector<TrapOnFloor>{}, wires);
        CHECK(w.wires.size() == 1 && w.wires[0] == 1);
        CHECK(w.traps.size() == 2);
        // A dead wire springs nothing.
        wires[0].live = false;
        CHECK(SpringsOnPath({ 538.f, 573.f }, { 538.f, 577.f }, std::vector<TrapOnFloor>{}, wires).traps.empty());
        // Segments.
        CHECK(SlipSegmentsMeet({ 0.f, 0.f }, { 2.f, 2.f }, { 0.f, 2.f }, { 2.f, 0.f }));
        CHECK(!SlipSegmentsMeet({ 0.f, 0.f }, { 1.f, 0.f }, { 0.f, 1.f }, { 1.f, 1.f }));
        CHECK(Near(SlipSegmentGap({ 0.f, 0.f }, { 1.f, 0.f }, { 0.f, 1.f }, { 1.f, 1.f }), 1.f));
        CHECK(SlipSegmentNearPoint({ 0.f, 0.f }, { 10.f, 0.f }, { 5.f, 3.f }, 4.f));
        CHECK(!SlipSegmentNearPoint({ 0.f, 0.f }, { 10.f, 0.f }, { 5.f, 5.f }, 4.f));
        // F-1e (nit): the Charge lane stops at the column, and is whole when clear.
        Vec2 const west{ kColumnMinX - 10.f, 0.5f * (kColumnMinY + kColumnMaxY) };
        Vec2 const east{ kColumnMaxX + 10.f, west.y };
        float const cut = ChargeLaneLength(west, east);
        CHECK(cut > 8.5f && cut <= 10.f);
        Vec2 const clearTo{ west.x, west.y - 15.f };
        CHECK(OnHallFloor(clearTo) && ChargeLaneLength(west, clearTo) == DungeonKit::Distance(west, clearTo));
        // F-1e (Minor 9, Q3): only a step that enters the circle catches him; parked on it, a zero step does not.
        CHECK(SlipEntersCircle({ 0.f, 0.f }, { 10.f, 0.f }, { 5.f, 3.f }, 4.f));
        CHECK(!SlipEntersCircle({ 5.f, 1.f }, { 5.f, 1.f }, { 5.f, 0.f }, 4.f));
        CHECK(!SlipEntersCircle({ 5.f, 1.f }, { 12.f, 1.f }, { 5.f, 0.f }, 4.f));
        CHECK(SlipEntersCircle({ 12.f, 1.f }, { 5.f, 1.f }, { 5.f, 0.f }, 4.f));
    }

    void TestThrow()
    {
        CHECK(Near(ThrowLength({ 520.f, 560.f }, 0.f, 15.f), 15.f));
        // Toward the east wall from 10 yd away: stops inside the inset.
        float const toWall = ThrowLength({ kHallMaxX - 10.f, 560.f }, 0.f, 20.f);
        CHECK(toWall < 10.f && toWall >= 8.5f);
        // Toward the column: stops at its face.
        float const toColumn = ThrowLength({ 470.f, 591.f }, 0.f, 20.f);
        CHECK(toColumn < kColumnMinX - 470.f + 0.01f && toColumn >= kColumnMinX - 470.f - 0.6f);
    }

    void TestDetour()
    {
        Vec2 const trap{ kBrokenTrapSpot.x, kBrokenTrapSpot.y };
        // His line from 20 yd west to 20 yd east of the trap passes over it: a point 7 yd beside it.
        auto d = DetourPoint({ trap.x - 20.f, trap.y + 1.f }, { trap.x + 20.f, trap.y + 1.f }, trap);
        CHECK(d.has_value());
        if (d)
        {
            CHECK(Near(Distance(*d, trap), Tune::kDetourOffsetYd));
            CHECK(OnHallFloor(*d, 1.f));
            CHECK(d->y > trap.y);   // the side away from the trap's center (his line runs 1 yd north of it)
        }
        // A line that misses the trap by more than 6 yd: none.
        CHECK(!DetourPoint({ trap.x - 20.f, trap.y + 10.f }, { trap.x + 20.f, trap.y + 10.f }, trap).has_value());
        // He or his goal inside the avoid circle: none (the fallback line covers it).
        CHECK(!DetourPoint({ trap.x + 1.f, trap.y }, { trap.x + 20.f, trap.y }, trap).has_value());
        CHECK(!DetourPoint({ trap.x - 20.f, trap.y }, { trap.x + 2.f, trap.y }, trap).has_value());
    }

    void TestFavor()
    {
        FavorLedger ledger;
        CHECK(!ledger.Catch(80.f));                         // no Fixed Trap yet
        CHECK(!ledger.AddPart());
        CHECK(!ledger.AddPart());
        CHECK(ledger.AddPart());                            // the third repairs
        CHECK(ledger.Repaired() && ledger.Parts() == 3);
        CHECK(!ledger.AddPart());                           // nothing after the repair
        CHECK(!ledger.YieldsAt(5.f));                       // not caught: he fights on
        CHECK(ledger.Catch(42.f));
        CHECK(!ledger.Catch(40.f));                         // once
        CHECK(ledger.Earned());
        CHECK(!ledger.YieldsAt(10.5f) && ledger.YieldsAt(10.f) && ledger.YieldsAt(3.f));
        // Caught at or below 10%: no yield.
        FavorLedger late;
        late.AddPart(3);
        CHECK(late.Catch(9.f));
        CHECK(!late.Earned() && !late.YieldsAt(5.f));
        // A wipe keeps only the quest's part (A Broken Trap turned in).
        ledger.Reset(true);
        CHECK(ledger.Parts() == 1 && !ledger.Repaired() && !ledger.Caught());
        CHECK(!ledger.AddPart(1) && ledger.AddPart(1));     // the quest's part plus two disarms
        ledger.Reset(false);
        CHECK(ledger.Parts() == 0);
        CHECK(GotchaStillDue(true, true) && !GotchaStillDue(false, true) && !GotchaStillDue(true, false));
        // F-1e (M3, Q2): a dispel mid-walk keeps the walk (and its Catch check); only the blow is skipped on arrival.
        CHECK(GotchaWalkStep(true, false, false, false) == GotchaStep::Walk);
        CHECK(GotchaWalkStep(true, true, false, false) == GotchaStep::Walk);
        CHECK(GotchaWalkStep(true, true, true, false) == GotchaStep::WindUp);
        CHECK(GotchaWalkStep(true, false, true, false) == GotchaStep::Saved);
        CHECK(GotchaWalkStep(true, false, false, true) == GotchaStep::GiveUp);
        CHECK(GotchaWalkStep(true, true, true, true) == GotchaStep::GiveUp);
        CHECK(GotchaWalkStep(false, true, false, false) == GotchaStep::Lost);
    }

    void TestCourt()
    {
        CHECK(Court::kBeatMs == 2500 && Court::kSpringMs == 20000 && Court::kCallMs == 17500);
        CHECK(Court::TrianglesFor(1) == 3 && Court::TrianglesFor(Court::kBeatFinalRound) == 2);
        CHECK(Court::ThrowAtMs(0) == 0 && Court::ThrowAtMs(2) == 5000);
        CHECK(Near(Court::kTrapPct, 90.f) && Near(Court::kWirePct, 90.f) && Near(Court::kSprungPct, 90.f));
        CHECK(Near(Court::kSprungRadiusYd, 8.f));
        Vec2 const middle{ 836.f, 483.f };
        auto pts = Court::TrianglePoints(middle, 0.f);
        for (Vec2 const& p : pts)
            CHECK(Near(Distance(p, middle), Court::kTriangleRadiusYd));
        CHECK(Near(Distance(pts[0], pts[1]), Court::kTriangleRadiusYd * std::sqrt(3.f), 0.05f));
        // A player at the circle's edge: the triangle is pulled in so every trap's circle stays inside.
        Vec2 const edge = DungeonKit::Advance(middle, 1.f, 34.f);
        Vec2 const c = Court::ClampCenter(middle, edge);
        for (Vec2 const& p : Court::TrianglePoints(c, 0.7f))
            CHECK(Distance(p, middle) + Court::kTrapRadiusYd <= Court::kCircleRadiusYd);
        CHECK(Near(Distance(Court::ClampCenter(middle, { 840.f, 483.f }), { 840.f, 483.f }), 0.f));
        // Fits: clear of traps already down; not on top of one.
        std::vector<Vec2> down{ pts[0] };
        CHECK(!Court::TriangleFits(middle, 0.f, down));
        CHECK(Court::TriangleFits({ middle.x + 30.f, middle.y }, 0.f, std::vector<Vec2>{}));
        auto wires = Court::TriangleWires();
        CHECK(wires[0].first == 0 && wires[0].second == 1 && wires[2].first == 2 && wires[2].second == 0);
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_guard_slipkik_rework.cpp");
        std::string const court = ReadSource("slipkik_court_move.cpp");
        CHECK(!boss.empty() && !court.empty());
        CHECK(Contains(boss, "BossAI(creature, BOSS_SLIPKIK)"));
        CHECK(Contains(boss, "_arena(SlipkikHallArena(), LeashOptions(kKey))"));
        CHECK(Contains(boss, "SetFullHealth()"));                   // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "void AddSC_boss_guard_slipkik_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"slipkik\""));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(boss_guard_slipkik_rework"));
        // KT-DM: he yields only through the Yield helper, never from DamageTaken; a yielded AI stays passive.
        CHECK(Contains(boss, "Yield(me, BOSS_SLIPKIK, spec)"));
        CHECK(Contains(boss, "YieldedTick(me);"));
        std::size_t const damageTaken = boss.find("void DamageTaken(");
        std::size_t const nextHook = boss.find("void MovementInform(", damageTaken);
        CHECK(damageTaken != std::string::npos && nextHook != std::string::npos);
        CHECK(boss.substr(damageTaken, nextHook - damageTaken).find("Yield(") == std::string::npos);
        // Rule 8: the catch holds him by SetControlled (he is stun immune).
        CHECK(Contains(boss, "SetControlled(true, UNIT_STATE_STUNNED)"));
        // Ruling 105: bots never take a trap apart (no stalker anchor on either job).
        CHECK(Contains(boss, "spec.anchorEntry = 0;"));
        CHECK(Contains(court, "spec.anchorEntry = 0;"));
        // BM-D3: the standing clear line.
        CHECK(Contains(boss, "DropSpotRule().ClearLine().KeepFarthest()"));
        CHECK(Contains(boss, "ClearLine::FarthestPick("));
        // The dispel list: the root.
        CHECK(Contains(boss, "d.dispels.emplace_back(SPELL_ICE_ROOT"));
        // Da Court's move is registered from AddSC.
        CHECK(Contains(court, "RegisterHenchmanMove(DireMaulHenchmen::MOVE_SLIPKIK_WEB"));
        std::size_t const addsc = boss.find("void AddSC_boss_guard_slipkik_rework()");
        CHECK(addsc != std::string::npos && boss.find("RegisterSlipkikCourtMove();", addsc) != std::string::npos);
        // NoAssist first in his UpdateAI (rule 29).
        std::size_t count = 0;
        for (std::size_t at = boss.find("UpdateAI(uint32"); at != std::string::npos;
             at = boss.find("UpdateAI(uint32", at + 1))
        {
            std::size_t const brace = boss.find('{', at);
            std::size_t const next = boss.find_first_not_of(" \n", brace + 1);
            CHECK(boss.compare(next, 24, "DireMaulRework::NoAssist") == 0);
            ++count;
        }
        CHECK(count == 1);
        // The upstream cooldown APIs are not used.
        for (std::string const* src : { &boss, &court })
            for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown",
                     "ModifySpellCooldown", "GetSpellCooldownDelay", "_AddCreatureSpellCooldown",
                     "RemoveAllSpellCooldown", "ProhibitSpellSchool", "GetSpellCooldownMap" })
                CHECK(!Contains(*src, api));
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_guard_slipkik_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestKinds();
    TestHall();
    TestTrapSpot();
    TestWirePartner();
    TestPaths();
    TestThrow();
    TestDetour();
    TestFavor();
    TestCourt();
    TestFilePins();
    return Report("dire_maul_slipkik_test");
}

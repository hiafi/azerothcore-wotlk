// Host tests for ZevrimLogic.h (Dire Maul D1, Zevrim Thornhoof 11490): the spell slice, creatures, texts and G1-E's
// drill tags; the tuning against the Build spec (docs/dungeons/dire-maul-1-east.md ZT1-ZT7) and the handoff's digest;
// the room and the altar; the pool spots (fallbacks valid, random picks valid) and growth (10 yd at the knife); the
// lanes from the altar to the wall, ledge or prop; the stand spot; the strip verdicts; the bark's cap and technical
// ceiling; Intense Pain's cadence and heroic ramp; the beats; the Sacrifice's phase machine; the rule 18 numbers; the
// file pins (NoAssist, the slot, the arena guard, rule 47, ParkClear only on the short-lived lane).
#include "../src/DireMaul/ZevrimLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulZevrim;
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

    // A deterministic [0, 1) walk (a linear congruential generator).
    struct Walk
    {
        std::uint32_t state = 12345u;

        float operator()()
        {
            state = state * 1103515245u + 12345u;
            return float((state >> 8) & 0xFFFFu) / 65536.f;
        }
    };

    void TestIds()
    {
        CHECK(kSpellsZevrim.first == 217250 && kSpellsZevrim.last == 217309);
        CHECK(SPELL_SACRIFICE_CAST == 217250);
        CHECK(SPELL_LEAP_LOOK == 217250 + kSpellsUsed - 1);
        CHECK(SPELL_LEAP_LOOK <= kSpellsZevrim.last);
        CHECK(NPC_THORN_BINDINGS == 301630 && NPC_BLOOD_POOL == 301631);
        CHECK(YELL_AGGRO == 0 && YELL_DEATH == 4);
        // G1-E's table (INT / F-1 QUEUE): 482 is the tank's own lane, 483 the heroic wall.
        CHECK(kTagPool == 480 && kTagLane == 481 && kTagLaneTank == 482 && kTagWall == 483);
    }

    void TestTuning()
    {
        using namespace Tune;
        CHECK(kBossHealth(false) == 175000 && kBossHealth(true) == 250000);
        CHECK(kBindingsHealth(false) == 4000 && kBindingsHealth(true) == 4800);
        CHECK(kSacrificeFirstMs == 10000);
        CHECK(kSacrificeEveryMs(false) == 25000 && kSacrificeEveryMs(true) == 12500);   // ruling 16
        CHECK(kSacrificeCastMs == 2000 && kBoundMs == 8000);
        CHECK(Near(kLeechPct, 5.f) && Near(kKnifePct, 40.f) && kKnifeBark == 3);
        CHECK(Near(kPoolFromYd, 4.f) && Near(kPoolGrowYdPerSec, 0.75f));
        CHECK(Near(kPoolPct(false), 5.f) && Near(kPoolPct(true), 25.f));
        CHECK(Near(kPoolMinFromAltarYd, 8.f) && Near(kFedHealPct, 1.f));
        CHECK(kRootsFirstMs(false) == 22000 && kRootsFirstMs(true) == 16000 && kRootsEveryMs == 25000);
        CHECK(kRootsWarnMs == 2000 && kRootsTargets == 2 && Near(kLaneWidthYd, 3.f));
        CHECK(Near(kRootsPct(false), 50.f) && Near(kRootsPct(true), 60.f) && kRootsRootMs == 3000);
        CHECK(kBarkEveryMs == 8000 && Near(kBarkPctPerStack, 5.f));
        CHECK(kBarkCap(false) == 10 && kBarkCap(true) == 0 && kBarkTechnicalCeiling == 19);
        CHECK(Near(kWallPct, 30.f) && kWallTickMs == 1000);
        CHECK(kPainTargets == 2 && Near(kPainPctPerTick, 8.f) && kPainTickMs == 3000 && kPainDurationMs == 15000);
        CHECK(kPainEverySacrifices(false) == 1 && kPainEverySacrifices(true) == 2);
        // Every warning at or over the 1.5 s floor.
        CHECK(kSacrificeCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kRootsWarnMs >= DireMaulRework::kWarningFloorMs);
        CHECK(kRootsWarnMs + kWallHotAfterLaneMs >= DireMaulRework::kWarningFloorMs);
        // The bark's technical ceiling stays under 100% damage taken off (20 stacks would make him immune).
        CHECK(BarkDamageTakenPct(kBarkTechnicalCeiling) < 100.f);
        CHECK(Near(BarkDamageTakenPct(kBarkCap(false)), 50.f));
    }

    void TestRoom()
    {
        CHECK(InRoom(PlaneOf(kSpawn)));
        CHECK(InRoom(PlaneOf(kAltar)));
        CHECK(InRoomBand(PlaneOf(kAltar), kAltar.z));
        CHECK(InRoomBand(PlaneOf(kSpawn), kSpawn.z));
        CHECK(!InRoomBand(PlaneOf(kSpawn), kSpawn.z - 16.f));     // the cavern under the ledge
        CHECK(!InRoom({ 0.f, -418.f }));                           // over the west ledge
        CHECK(!InRoom({ 25.f, -450.f }));                          // past the east alcove's curb
        CHECK(!InRoom({ -57.f, -450.f }));                         // past the west alcove's curb
        CHECK(DistanceToProp({ -27.5f, -467.f }) == 0.f);
        CHECK(DistanceToProp(PlaneOf(kAltar)) > 15.f);
        // The bots' bounds lie inside the room.
        for (Vec2 const& p : kBotRoom)
            CHECK(InRoom(p) || DistanceToRoomEdge(p) < 0.01f);
        CHECK(ZevrimArena().Contains(PlaneOf(kSpawn), kSpawn.z));
    }

    void TestStandSpot()
    {
        Vec2 const altar = PlaneOf(kAltar);
        // From the spawn side: 3.5 yd off the stone, toward him.
        Vec2 const spot = AltarStandSpot(PlaneOf(kSpawn));
        CHECK(Near(Distance(spot, altar), Tune::kAltarStandYd, 0.05f));
        CHECK(Distance(spot, PlaneOf(kSpawn)) < Distance(altar, PlaneOf(kSpawn)));
        CHECK(InRoom(spot));
        // From everywhere in the room the spot is on floor.
        for (float x = -50.f; x <= 20.f; x += 5.f)
            for (float y = -472.f; y <= -422.f; y += 5.f)
                if (InRoom({ x, y }))
                    CHECK(InRoom(AltarStandSpot({ x, y })));
        // Standing on the stone: the fallback (toward the spawn), still 3.5 yd off.
        CHECK(Near(Distance(AltarStandSpot(altar), altar), Tune::kAltarStandYd, 0.05f));
    }

    void TestPools()
    {
        for (Vec2 const& p : kPoolFallbacks)
            CHECK(PoolSpotValid(p));
        CHECK(!PoolSpotValid(PlaneOf(kAltar)));                    // the stone stays reachable
        CHECK(!PoolSpotValid({ 0.f, -421.f }));                    // a disc over the ledge
        CHECK(!PoolSpotValid({ -27.5f, -467.f }));                 // on the prop
        Walk walk;
        int fromDraw = 0;
        for (int i = 0; i < 500; ++i)
        {
            Vec2 const p = PickPoolSpot(walk);
            CHECK(PoolSpotValid(p));
            bool fallback = false;
            for (Vec2 const& f : kPoolFallbacks)
                fallback = fallback || (f.x == p.x && f.y == p.y);
            fromDraw += fallback ? 0 : 1;
        }
        CHECK(fromDraw > 450);     // the fallbacks are a last resort
        // An always-missing draw (the corner) falls back.
        Vec2 const fb = PickPoolSpot([] { return 0.f; });
        CHECK(PoolSpotValid(fb));

        // Growth: 4 yd, +0.75 a whole second, 10 yd at the knife (8 s).
        CHECK(Near(PoolRadiusAfter(0).radius, 4.f));
        CHECK(Near(PoolRadiusAfter(999).radius, 4.f));
        CHECK(Near(PoolRadiusAfter(1000).radius, 4.75f));
        CHECK(Near(PoolRadiusAfter(Tune::kBoundMs).radius, 10.f));
        CHECK(!PoolRadiusAfter(Tune::kBoundMs).ceilingHit);
        CHECK(PoolRadiusAfter(60000).ceilingHit && Near(PoolRadiusAfter(60000).radius, Tune::kPoolRadiusCeilingYd));

        std::vector<PoolShape> const pools{ { { 0.f, -445.f }, 4.f } };
        CHECK(InAnyPool({ 3.f, -445.f }, pools));
        CHECK(!InAnyPool({ 5.f, -445.f }, pools));
        CHECK(!InAnyPool({ 0.f, -445.f }, std::vector<PoolShape>{}));
    }

    void TestLanes()
    {
        Vec2 const altar = PlaneOf(kAltar);
        // Every bearing: a lane inside the room, ending at a wall, the ledge or the prop (0.5 yd short).
        for (int deg = 0; deg < 360; deg += 5)
        {
            float const facing = float(deg) * 3.14159265f / 180.f;
            Vec2 const target = DungeonKit::Advance(altar, facing, 6.f);
            Lane const lane = LaneThrough(target, 0.f);
            CHECK(Near(lane.facing, DungeonKit::BearingTo(altar, target), 0.001f));
            CHECK(lane.length > Tune::kAltarSafeYd);
            CHECK(lane.length < 52.f);     // the far corners of the east alcove: about 51 yd
            CHECK(InRoom(lane.end));
            bool const atEdge = DistanceToRoomEdge(lane.end) <= Tune::kLaneInsetYd + 0.05f;
            bool const atProp = DistanceToProp(lane.end) <= Tune::kLaneInsetYd + 0.05f;
            CHECK(atEdge || atProp);
        }
        // North (+x) toward the east alcove: about 48 yd to its end wall; west (+y) the ledge 28 yd off.
        Lane const north = LaneThrough({ altar.x + 10.f, altar.y }, 0.f);
        CHECK(north.length > 40.f && north.length < 49.f);
        Lane const west = LaneThrough({ altar.x, altar.y + 10.f }, 0.f);
        CHECK(Near(west.length, -420.2f - altar.y - Tune::kLaneInsetYd, 0.1f));
        // East (-y): x -25.98 lies in the prop's x span, so the prop (y -463.75) stops the lane short of the wall.
        Lane const east = LaneThrough({ altar.x, altar.y - 10.f }, 0.f);
        CHECK(Near(east.length, altar.y - (-463.75f) - Tune::kLaneInsetYd, 0.1f));
        // A target on the stone takes the fallback facing.
        Lane const onStone = LaneThrough(altar, 1.0f);
        CHECK(Near(onStone.facing, 1.0f));

        // On the lane: past the spared stone end, within half the width (+ reach).
        CHECK(OnLane(north, { altar.x + 10.f, altar.y + 1.4f }, 0.f));
        CHECK(!OnLane(north, { altar.x + 10.f, altar.y + 2.f }, 0.f));
        CHECK(OnLane(north, { altar.x + 10.f, altar.y + 2.f }, Tune::kStripReachYd));
        CHECK(!OnLane(north, { altar.x + 1.f, altar.y }, 0.f));     // the stone's 2 yd are spared
    }

    void TestStrip()
    {
        Vec2 const altar = PlaneOf(kAltar);
        std::vector<Lane> const lanes{ LaneThrough({ altar.x + 10.f, altar.y }, 0.f) };
        Vec2 const onLane{ altar.x + 12.f, altar.y };
        Vec2 const offLane{ altar.x + 12.f, altar.y + 6.f };
        std::vector<PoolShape> const none;
        std::vector<Lane> const noWalls;
        CHECK(StripCheck(onLane, 5, lanes, none, noWalls) == StripVerdict::Stripped);
        CHECK(StripCheck(offLane, 5, lanes, none, noWalls) == StripVerdict::NoLane);
        CHECK(StripCheck(onLane, 0, lanes, none, noWalls) == StripVerdict::NoBark);
        std::vector<PoolShape> const pool{ { onLane, 4.f } };
        CHECK(StripCheck(onLane, 5, lanes, pool, noWalls) == StripVerdict::InBlood);
        std::vector<Lane> const older{ LaneThrough({ altar.x + 10.f, altar.y }, 0.f) };
        CHECK(StripCheck(onLane, 5, lanes, none, older) == StripVerdict::InWall);
        CHECK(std::string(StripVerdictName(StripVerdict::InBlood)) == "in-blood");
    }

    void TestBark()
    {
        // Normal: capped at 10.
        CHECK(BarkAfter(0, 1, false).stacks == 1);
        CHECK(BarkAfter(9, 3, false).stacks == 10 && !BarkAfter(9, 3, false).ceilingHit);
        CHECK(BarkAfter(10, 1, false).stacks == 10);
        // Heroic: no design cap, held at the technical ceiling (logged).
        CHECK(BarkAfter(15, 3, true).stacks == 18 && !BarkAfter(15, 3, true).ceilingHit);
        CHECK(BarkAfter(18, 3, true).stacks == 19 && BarkAfter(18, 3, true).ceilingHit);
        CHECK(BarkAfter(19, 1, true).stacks == 19);
    }

    void TestPain()
    {
        // Normal: every Sacrifice; heroic: every other one (the first, third ...).
        for (std::uint32_t i = 0; i < 6; ++i)
        {
            CHECK(PainDue(false, i));
            CHECK(PainDue(true, i) == (i % 2 == 0));
        }
        CHECK(Near(PainTickPct(false, 0), 8.f) && Near(PainTickPct(false, 4), 8.f));
        CHECK(Near(PainTickPct(true, 0), 8.f));
        CHECK(Near(PainTickPct(true, 1), 12.f));
        CHECK(Near(PainTickPct(true, 2), 18.f));
        CHECK(Near(PainTickPct(true, 4), 40.5f));
        // Normal: 40% over its run.
        float total = 0.f;
        for (std::uint32_t t = 0; t < Tune::kPainDurationMs / Tune::kPainTickMs; ++t)
            total += PainTickPct(false, t);
        CHECK(Near(total, 40.f));
    }

    void TestBeats()
    {
        CHECK(NextDue(10000, 25000, 10000) == 35000);
        CHECK(NextDue(10000, 25000, 30000) == 42500);       // late: never starves the next beat
        CHECK(RootsDueAfterSacrifice(22000, 14000) == 22000);
        CHECK(RootsDueAfterSacrifice(22000, 22500) == 23500);
    }

    void TestSacrificeFlow()
    {
        SacrificeFlow f;
        CHECK(f.Phase() == SacPhase::Idle && !f.Running() && !f.Busy());
        CHECK(f.Start(1000, true));
        CHECK(!f.Start(1000, true));
        CHECK(f.Phase() == SacPhase::Leap && f.Busy());
        CHECK(f.Update(1500) == SacTick::None);
        CHECK(f.Landed(1800));
        CHECK(f.Phase() == SacPhase::Cast);
        CHECK(f.Update(1800) == SacTick::RetryCast);
        f.BarRefused(1800);
        CHECK(f.Update(2000) == SacTick::None);
        CHECK(f.Update(2800) == SacTick::RetryCast);
        CHECK(f.BarTook(2800));
        CHECK(!f.BarTook(2800));
        CHECK(f.BarEndMs() == 4800);
        CHECK(f.Update(4000) == SacTick::None);
        CHECK(f.Update(4800) == SacTick::CastDone);
        CHECK(f.Bind(4800));
        CHECK(f.Phase() == SacPhase::Bound && f.Running() && !f.Busy());
        int leech = 0;
        SacTick last = SacTick::None;
        for (std::uint64_t t = 4800; t <= 4800 + Tune::kBoundMs; t += 100)
        {
            SacTick const tick = f.Update(t);
            leech += tick == SacTick::LeechTick ? 1 : 0;
            if (tick != SacTick::None)
                last = tick;
        }
        CHECK(leech == 7);                  // ticks at 1..7 s; the knife at 8 s
        CHECK(last == SacTick::Knife);
        CHECK(f.Phase() == SacPhase::Idle);

        // A blocked leap casts where he stands.
        SacrificeFlow g;
        g.Start(0, true);
        CHECK(g.Update(Tune::kLeapTimeoutMs) == SacTick::LeapTimedOut);
        CHECK(g.Phase() == SacPhase::Cast);
        // The bar never takes: given up after 3 s (rule 15).
        SacrificeFlow h;
        h.Start(0, false);
        CHECK(h.Update(0) == SacTick::RetryCast);
        h.BarRefused(0);
        CHECK(h.Update(Tune::kCastGiveUpMs) == SacTick::CastGaveUp);
        CHECK(h.Phase() == SacPhase::Idle);
        // Stop from the bind.
        SacrificeFlow k;
        k.Start(0, false);
        k.BarTook(0);
        k.Bind(2000);
        CHECK(k.BoundForMs(5000) == 3000);
        k.Stop(5000);
        CHECK(!k.Running() && k.BoundForMs(6000) == 0);
    }

    void TestRule18()
    {
        // R1 B: bots (about 700 add DPS per three DPS) free the victim inside the 8 s bind with about 15% to spare
        // on heroic (6.9 s) and more on normal (5.7 s); heroic stays the harder (more health, same bind).
        float const bound = float(Tune::kBoundMs) / 1000.f;
        CHECK(SecondsToKill(Tune::kBindingsHealth(false), 700.f) * 1.15f <= bound);
        CHECK(SecondsToKill(Tune::kBindingsHealth(true), 700.f) * 1.15f <= bound);
        CHECK(Tune::kBindingsHealth(true) > Tune::kBindingsHealth(false));
        // A full group on the bindings (about 1,500 per DPS, three DPS) frees the victim well inside 8 s.
        CHECK(SecondsToKill(Tune::kBindingsHealth(true), 4500.f) < 2.f);
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_zevrim_thornhoof_rework.cpp");
        CHECK(!boss.empty());
        CHECK(Contains(boss, "BossAI(creature, BOSS_ZEVRIM)"));
        CHECK(Contains(boss, "ZevrimArena()"));
        CHECK(Contains(boss, "SetFullHealth()"));                   // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "void AddSC_boss_zevrim_thornhoof_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"zevrim\""));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(npc_dm_thorn_bindings"));
        CHECK(Contains(boss, "RegisterSpellScript(spell_dm_zevrim_intense_pain)"));
        // NoAssist first in both UpdateAIs (rule 29).
        std::size_t count = 0;
        for (std::size_t at = boss.find("UpdateAI(uint32"); at != std::string::npos;
             at = boss.find("UpdateAI(uint32", at + 1))
        {
            std::size_t const brace = boss.find('{', at);
            std::size_t const next = boss.find_first_not_of(" \n", brace + 1);
            CHECK(boss.compare(next, 24, "DireMaulRework::NoAssist") == 0);
            ++count;
        }
        CHECK(count == 2);
        // F-1 [BM-D1 -> D1]: ParkClear rides the short-lived lane, never the lasting wall.
        std::size_t const wall = boss.find("void RegisterWall(");
        std::size_t const wallEnd = boss.find("\n    }\n", wall);
        CHECK(wall != std::string::npos);
        CHECK(boss.substr(wall, wallEnd - wall).find("Park") == std::string::npos);
        CHECK(Contains(boss, "ref.Park(me).ParkClear();"));
        // He no longer writes the instance's East data himself (the instance does at DONE).
        CHECK(!Contains(boss, "SetData(0, 1)"));
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_zevrim_thornhoof_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestRoom();
    TestStandSpot();
    TestPools();
    TestLanes();
    TestStrip();
    TestBark();
    TestPain();
    TestBeats();
    TestSacrificeFlow();
    TestRule18();
    TestFilePins();
    return Report("dire_maul_zevrim_test");
}

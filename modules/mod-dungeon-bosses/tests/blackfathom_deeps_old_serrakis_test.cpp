// Host tests for OldSerrakisLogic.h and boss_old_serrakis_rework.cpp (D7, Old Serra'kis): the spell slice and the tag
// block, the slot, the key and the script, the normal health against the HealthModifier (WP-S0's stub tests, kept),
// then D7's rules: the rushes a murk (heroic +1, the ceiling), the murk clock, the lane's overrun, the murk legs inside
// the arena, the floor chase's z (ruling 2 A), the columns under the Kelris hall (ruling 1 A), the fins' ceiling, the
// emote gap, the walkway landings, the current clear of the Fathom Stone (R-1 Q6 A), the pool's players (R-1-C n3),
// the patrol off in the fight (R-1-C M1), the rule 20 heroic timeline and the source rules (NoAssist, rule 108's
// NoTelegraph, the columns, the registrations).
#include "../src/BlackfathomDeeps/OldSerrakisLogic.h"
#include "check.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace OldSerrakis;
namespace R = BlackfathomDeepsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "BlackfathomDeeps";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    // BM-B2's Depth::Column (MechanicDepth.h) on the pool's numbers: the band's top is the surface plus the slack.
    void Column(float surfaceZ, float floorZ, float& z, float& tolerance)
    {
        float const bottom = std::min(floorZ, surfaceZ);
        z = (surfaceZ + bottom) * 0.5f;
        tolerance = (surfaceZ - bottom) * 0.5f + 1.f;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221360 && kSpellSlice.last == 221419);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1010 && kTagBlock.last == 1029);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsSerrakis.Contains(kTagBlock.first) && R::kDrillTagsSerrakis.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestIds()
    {
        CHECK(kSpellsUsed == 13);
        CHECK(SPELL_BREATH == 221360 && SPELL_CURRENT_LOOK == 221372);
        CHECK(SPELL_RUSH_BAR == 221362 && SPELL_RUSH_HIT == 221363 && SPELL_BLEEDING == 221370);
        CHECK(SPELL_CURRENT_LOOK - SPELL_BREATH + 1 == kSpellsUsed);
        CHECK(NPC_FRENZIED_THRESHFIN == 301947 && NPC_SERRAKIS_CURRENT == 301948);
        CHECK(R::kCreaturesSerrakis.first == 301947 && R::kCreaturesSerrakis.last == 301949);
        // G1's row 9 drill tags are the live ones (1010 rush, 1011 Thrash); 1012 is live only.
        CHECK(TAG_RUSH == 1010 && TAG_THRASH == 1011 && TAG_WAKE == 1012);
        CHECK(TEXT_MURK == 0 && TEXT_BLOOD == 1);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_SERRAKIS && kSlot == 5);
        CHECK(kEntry == 4830);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_old_serrakis_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_old_serrakis_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior24) * double(R::HealthModifier::kSerrakis) - 1e-6);
        CHECK(built >= double(R::Health::kSerrakis.normal));
        CHECK(built <= double(R::Health::kSerrakis.normal) + 5.0);
    }

    void TestNumbers()
    {
        // The Build spec table: 40 by 6 on 3 s; 40% / 70%; wake 5% / 8%; Thrash 8 yd, 6 s, 10% / 25% a second.
        CHECK(Tune::kRushWarnMs == 3000 && Near(Tune::kRushLengthYd, 40.f) && Near(Tune::kRushWidthYd, 6.f));
        CHECK(Near(Tune::kRushPct.normal, 40.f) && Near(Tune::kRushPct.heroic, 70.f));
        CHECK(Near(Tune::kWakePct.normal, 5.f) && Near(Tune::kWakePct.heroic, 8.f));
        CHECK(Near(Tune::kThrashRadiusYd, 8.f) && Tune::kThrashMs == 6000 && Tune::kThrashTickMs == 1000);
        CHECK(Near(Tune::kThrashPct.normal, 10.f) && Near(Tune::kThrashPct.heroic, 25.f));
        CHECK(Near(Tune::kThrashSpareDeg, 60.f));
        CHECK(Tune::kFirstMurkMs == 15000 && Tune::kMurkEveryMs == 30000 && Tune::kMurkMs == 4000);
        CHECK(Tune::kBiteEveryMs == 20000 && Tune::kBleedMs == 15000 && Tune::kBleedHundredths == 400);
        CHECK(Tune::kFinsPerBleed == 2 && Tune::kFinHealth == 5000);
        CHECK(Tune::kAfterDeathMs == 60000 && Near(Tune::kCurrentRadiusYd, 4.f));    // R-1 Q6 A: 8 yd cut to 4
        // Ruling 2 A: within about 3 yd of the floor.
        CHECK(Near(Tune::kFloorBandYd, 3.f) && Tune::kFloorLiftYd < Tune::kFloorBandYd);
        // Rule 108: no pool marker before V's smoke answer.
        CHECK(!Tune::kDrawPoolMarkers);
        // The chain check (normal): two rushes and a Thrash tick under 100%.
        CHECK(Tune::kRushPct.normal * 2.f + Tune::kThrashPct.normal < 100.f);
    }

    void TestRushes()
    {
        for (std::uint32_t murk = 0; murk < 20; ++murk)
            CHECK(RushesFor(false, murk) == 2 && !RushesAtCeiling(false, murk));
        CHECK(RushesFor(true, 0) == 3 && RushesFor(true, 1) == 4 && RushesFor(true, 2) == 5);
        CHECK(RushesFor(true, 6) == 9 && !RushesAtCeiling(true, 6));
        CHECK(RushesFor(true, 7) == Tune::kRushCeiling && RushesAtCeiling(true, 7));
        CHECK(RushesFor(true, 4000000000u) == Tune::kRushCeiling);
        for (std::uint32_t murk = 0; murk < 20; ++murk)
            CHECK(RushesFor(true, murk) >= RushesFor(false, murk));     // value order
    }

    void TestMurkClock()
    {
        // Normal: the 30 s beat holds (a cycle's Thrash ends well before it).
        CHECK(NextMurkAt(15000, 15000 + Rule20::CycleMs(2)) == 45000);
        // A late Thrash pushes the next murk to 5 s after it.
        CHECK(NextMurkAt(15000, 44000) == 49000);
        CHECK(NextMurkAt(0, 0) == Tune::kMurkEveryMs);
    }

    void TestOverrun()
    {
        CHECK(Near(RushOverrun(10.f), 30.f));
        CHECK(Near(RushOverrun(35.f), 5.f));
        CHECK(Near(RushOverrun(50.f), Tune::kRushMinOverrunYd));
        // A lane through a player at d is max(40, d + 5) long.
        for (float d : { 0.f, 12.f, 35.f, 36.f, 55.f })
            CHECK(Near(d + RushOverrun(d), std::max(40.f, d + 5.f)));
    }

    void TestMurkPoints()
    {
        Vec2 const c = R::kSerrakisCentroid.XY();
        // From the arena's middle, 30 yd is pulled in to the radius less the margin.
        std::optional<Vec2> const p = MurkPoint(c, 0.f, Tune::kMurkRadiusYd, c, kArenaRadiusYd);
        CHECK(p.has_value());
        if (p)
            CHECK(Near(std::hypot(p->x - c.x, p->y - c.y), kArenaRadiusYd - Tune::kArenaMarginYd, 0.05f));
        // A group near the rim: the outward leg is too short (skipped), the inward one keeps its 30 yd.
        Vec2 const rim{ c.x + 20.f, c.y };
        CHECK(!MurkPoint(rim, 0.f, Tune::kMurkRadiusYd, c, kArenaRadiusYd).has_value());
        std::optional<Vec2> const in = MurkPoint(rim, kPi, Tune::kMurkRadiusYd, c, kArenaRadiusYd);
        CHECK(in.has_value());
        if (in)
        {
            CHECK(Near(std::hypot(in->x - rim.x, in->y - rim.y), Tune::kMurkRadiusYd, 0.05f));
            CHECK(InArena(*in, Tune::kArenaMarginYd - 0.05f));
        }
        // Every leg that exists sits in the arena with the margin.
        for (std::uint32_t leg = 0; leg < Tune::kMurkLegs; ++leg)
            for (bool cw : { false, true })
                if (std::optional<Vec2> q = MurkPoint(rim, MurkLegAngle(1.f, leg, cw), Tune::kMurkRadiusYd, c,
                    kArenaRadiusYd))
                    CHECK(InArena(*q, Tune::kArenaMarginYd - 0.05f));
        CHECK(Near(MurkLegAngle(1.f, 2, false) - 1.f, 2.f * Tune::kMurkStepDeg * kPi / 180.f, 0.001f));
        CHECK(Near(MurkLegAngle(1.f, 2, true) - 1.f, -2.f * Tune::kMurkStepDeg * kPi / 180.f, 0.001f));
    }

    void TestArena()
    {
        Vec2 const c = R::kSerrakisCentroid.XY();
        CHECK(InArena(c));
        CHECK(InArena(Vec2{ c.x + 25.9f, c.y }));
        CHECK(!InArena(Vec2{ c.x + 26.1f, c.y }));
        CHECK(InArena(Vec2{ c.x + 29.9f, c.y }, 0.f));
        // S0's arena is the circle of kArenaRadiusYd on the centroid.
        std::string const header = ReadFile(SourceDir() / "BlackfathomDeepsRework.h");
        CHECK(header.find("ArenaRegion::Circle(kSerrakisCentroid.XY(), 30.f,") != std::string::npos);
    }

    void TestChase()
    {
        float const surface = R::kForgottenPoolSurfaceZ;
        // A tank swimming high: he stays 3 yd over the floor.
        CHECK(Near(ChaseZ(-33.f, true, -45.f, surface), -42.f));
        // A tank on the floor: he stays just over it.
        CHECK(Near(ChaseZ(-45.f, true, -45.f, surface), -44.5f));
        CHECK(Near(ChaseZ(-43.5f, true, -45.f, surface), -43.5f));
        // A high floor: never closer than 1 yd to the surface.
        CHECK(Near(ChaseZ(-30.f, true, -35.2f, surface), surface - 1.f));
        // No floor known: the victim's z, under the surface.
        CHECK(Near(ChaseZ(-40.f, false, 0.f, surface), -40.f));
        CHECK(Near(ChaseZ(-30.f, false, 0.f, surface), surface - 1.f));
        // The plane goal: `reach` short of the victim, or where he is.
        Vec2 const g = ChaseGoal(Vec2{ 0.f, 0.f }, Vec2{ 10.f, 0.f }, 3.f);
        CHECK(Near(g.x, 7.f) && Near(g.y, 0.f));
        Vec2 const s = ChaseGoal(Vec2{ 0.f, 0.f }, Vec2{ 2.f, 0.f }, 3.f);
        CHECK(Near(s.x, 0.f) && Near(s.y, 0.f));
        CHECK(!ChaseMoved(Vec2{ 0.f, 0.f }, -40.f, Vec2{ 1.f, 0.f }, -40.f));
        CHECK(ChaseMoved(Vec2{ 0.f, 0.f }, -40.f, Vec2{ 1.f, 0.f }, -41.5f));
    }

    void TestColumns()
    {
        float const surface = R::kForgottenPoolSurfaceZ;
        // Ruling 1 A: every column reaches from the floor to the surface; its top stays under the Kelris hall.
        for (float floor : { -58.6f, -46.8f, -38.6f, -35.2f })
        {
            float z = 0.f;
            float tol = 0.f;
            Column(surface, floor, z, tol);
            CHECK(z - tol <= floor - 0.99f);
            CHECK(z + tol >= surface + 0.99f);
            CHECK(ColumnClearsHall(z, tol));
            // Thrash's tolerance from his z (floor + 0.5 to floor + 3): ColumnTolerance reaches past both ends.
            for (float lift : { Tune::kFloorLiftYd, Tune::kFloorBandYd })
            {
                float const at = ChaseZ(floor + lift, true, floor, surface);
                float const t = std::max(surface - at, at - floor) + 1.f;
                CHECK(at - t <= floor - 0.99f);
                CHECK(at + t >= surface + 0.99f);
                CHECK(ColumnClearsHall(at, t));
            }
        }
        CHECK(!ColumnClearsHall(-30.f, 5.f));
    }

    void TestFinsAndEmote()
    {
        CHECK(FinsToSpawn(0) == 2 && FinsToSpawn(10) == 2 && FinsToSpawn(11) == 1);
        CHECK(FinsToSpawn(12) == 0 && FinsToSpawn(40) == 0);
        CHECK(BloodEmoteDue(false, 0, 0));
        CHECK(!BloodEmoteDue(true, 10000, 39999));
        CHECK(BloodEmoteDue(true, 10000, 40000));
        CHECK(!BloodEmoteDue(true, 50000, 40000));
    }

    void TestPlaces()
    {
        float const surface = R::kForgottenPoolSurfaceZ;
        CHECK(kCurrentSpot.z < surface - 5.f);
        for (Point3 const& spot : kWalkwayDrySpots)
        {
            CHECK(spot.z > surface + 1.5f);                         // dry: the walkway, over the surface
            float const d = std::hypot(spot.x - kCurrentSpot.x, spot.y - kCurrentSpot.y);
            CHECK(d > Tune::kCurrentRadiusYd && d < 20.f);          // out of the current, near the dive
            float const stone = std::hypot(spot.x - R::kFathomWalkway.x, spot.y - R::kFathomWalkway.y);
            CHECK(stone < 10.f);                                    // by the dive take-off
        }
        for (std::size_t i = 0; i < kWalkwayDrySpots.size(); ++i)
            for (std::size_t j = i + 1; j < kWalkwayDrySpots.size(); ++j)
                CHECK(std::hypot(kWalkwayDrySpots[i].x - kWalkwayDrySpots[j].x,
                    kWalkwayDrySpots[i].y - kWalkwayDrySpots[j].y) >= Tune::kFlingSpacingYd - 0.01f);
        // The landing is the user's floor point (DC's DIVE_ENTRY xy); the current stands beside it (RF-1 Q1 B), within
        // 10 yd, 1.5 to 3 yd over the landing's floor (-44.5).
        CHECK(Near(kDiveLanding.x, -783.956f) && Near(kDiveLanding.y, -70.516f) && Near(kDiveLanding.z, -44.509f));
        float const off = std::hypot(kCurrentSpot.x - kDiveLanding.x, kCurrentSpot.y - kDiveLanding.y);
        CHECK(off >= Tune::kCurrentRadiusYd + Tune::kStoneClearYd && off <= 10.f);
        CHECK(kCurrentSpot.z > kDiveLanding.z && kCurrentSpot.z < kDiveLanding.z + 3.f);
    }

    // R-1 Q6 A (R-1-C m1), RF-1 Q1 B (RF-m2): the current throws a swimmer beside the dive's foot, never one by the
    // Fathom Stone, at the take-off, on the dive line or at the landing (each at least kStoneClearYd outside).
    void TestCurrentClear()
    {
        float const surface = R::kForgottenPoolSurfaceZ;
        CHECK(Tune::kCurrentRadiusYd <= 4.f);
        CHECK(InCurrent(kCurrentSpot.XY(), kCurrentSpot.z));
        CHECK(InCurrent(Vec2{ kCurrentSpot.x + 3.9f, kCurrentSpot.y }, surface - 1.f));
        CHECK(!InCurrent(Vec2{ kCurrentSpot.x + 4.1f, kCurrentSpot.y }, kCurrentSpot.z));
        CHECK(!InCurrent(kCurrentSpot.XY(), surface - 0.2f));                     // at the surface: not under it
        // The Stone and a swimmer beside it (kStoneClearYd round it) and the dive under the take-off.
        CHECK(!InCurrent(R::kFathomStone.XY(), R::kFathomStone.z));
        CHECK(!InCurrent(R::kFathomWalkway.XY(), surface - 1.f));
        float const reach = Tune::kCurrentRadiusYd + Tune::kStoneClearYd;
        auto clearOf = [&](Vec2 p) { return std::hypot(kCurrentSpot.x - p.x, kCurrentSpot.y - p.y) >= reach; };
        CHECK(clearOf(R::kFathomStone.XY()) && clearOf(R::kFathomWalkway.XY()) && clearOf(kDiveLanding.XY()));
        // Every point kStoneClearYd round the Stone, the take-off and the landing, at every depth.
        for (Vec2 const c : { R::kFathomStone.XY(), R::kFathomWalkway.XY(), kDiveLanding.XY() })
            for (int deg = 0; deg < 360; deg += 15)
                for (float r = 0.f; r <= Tune::kStoneClearYd; r += 0.5f)
                    for (float z = kDiveLanding.z; z < surface; z += 2.f)
                    {
                        float const a = float(deg) * 3.14159265f / 180.f;
                        CHECK(!InCurrent(Vec2{ c.x + r * std::cos(a), c.y + r * std::sin(a) }, z));
                    }
        // RF-m2: the user's dive (take-off straight down to the landing, then the landing's column up to the
        // surface: DC's DIVE_ENTRY) never enters it, nor the first 12 yd of the swim on to him (DC's DIVE_FLOOR_2).
        CHECK(!InCurrent(kDiveLanding.XY(), kDiveLanding.z) && !InCurrent(kDiveLanding.XY(), -33.f));
        for (float t = 0.f; t <= 1.f; t += 0.05f)
        {
            Vec2 const dive{ R::kFathomWalkway.x + (kDiveLanding.x - R::kFathomWalkway.x) * t,
                R::kFathomWalkway.y + (kDiveLanding.y - R::kFathomWalkway.y) * t };
            CHECK(!InCurrent(dive, surface - 1.f - t * (surface - 1.f - kDiveLanding.z)));
            CHECK(clearOf(dive));
        }
        float const legX = -803.39f - kDiveLanding.x;
        float const legY = -110.30f - kDiveLanding.y;
        float const leg = std::hypot(legX, legY);
        for (float s = 0.f; s <= 12.f; s += 0.5f)
            CHECK(!InCurrent(Vec2{ kDiveLanding.x + legX / leg * s, kDiveLanding.y + legY / leg * s },
                kDiveLanding.z + 1.5f));
        // The old spot (the landing itself) is the RF-m2 bug: it held the landing.
        CHECK(!(Near(kCurrentSpot.x, kDiveLanding.x) && Near(kCurrentSpot.y, kDiveLanding.y)));
        // The walkway landings stay out of it whatever the radius.
        for (Point3 const& spot : kWalkwayDrySpots)
            CHECK(!InCurrent(spot.XY(), surface - 1.f));
        std::string const text = ReadFile(SourceDir() / "boss_old_serrakis_rework.cpp");
        CHECK(text.find("if (!InCurrent(Vec2{ player->GetPositionX(), player->GetPositionY() }, "
            "player->GetPositionZ()))") != std::string::npos);
        CHECK(text.find("Tune::kCurrentRadiusYd") == std::string::npos);  // the radius lives in InCurrent only
    }

    // R-1-C n3: the murk's middle, the rushes and the wake count the players in the arena's circle and the water only.
    void TestPoolFight()
    {
        float const surface = R::kForgottenPoolSurfaceZ;
        Vec2 const c = R::kSerrakisCentroid.XY();
        CHECK(InPoolFight(c, -45.f));
        CHECK(InPoolFight(Vec2{ c.x + 29.f, c.y }, surface - 1.f));
        CHECK(InPoolFight(Vec2{ c.x, c.y + 10.f }, surface + 0.5f));             // swimming at the surface
        CHECK(!InPoolFight(Vec2{ c.x + 10.f, c.y }, -29.5f));                    // the walkway over the arena
        CHECK(!InPoolFight(Vec2{ c.x + 31.f, c.y }, -45.f));                     // out of the arena's circle
        CHECK(!InPoolFight(R::kFathomWalkway.XY(), R::kFathomWalkway.z));
        std::string const text = ReadFile(SourceDir() / "boss_old_serrakis_rework.cpp");
        CHECK(Count(text, "DungeonKit::PickPlayers(") == 1);                    // PoolPlayers() only
        CHECK(Count(text, "PoolPlayers()") == 4);                                // its definition and 3 users
        CHECK(text.find("return !InPoolFight(Vec2{ p->GetPositionX(), p->GetPositionY() }, p->GetPositionZ());")
            != std::string::npos);
    }

    // R-1-C M1: his patrol stops at the pull (the idle motion, RK Agathelos's PenPatrolOff) and comes back once home.
    void TestPatrol()
    {
        CHECK(PatrolBackDue(true, true, false, false, true));
        CHECK(!PatrolBackDue(false, true, false, false, true));                  // never taken off
        CHECK(!PatrolBackDue(true, false, false, false, true));                  // dead
        CHECK(!PatrolBackDue(true, true, true, false, true));                    // in the fight
        CHECK(!PatrolBackDue(true, true, false, true, true));                    // walking home (evading)
        CHECK(!PatrolBackDue(true, true, false, false, false));                  // a move still running
        std::string const text = ReadFile(SourceDir() / "boss_old_serrakis_rework.cpp");
        std::size_t const engage = text.find("    void JustEngagedWith(Unit* who) override");
        std::size_t const engageEnd = text.find("    void AttackStart(Unit* who) override", engage);
        std::size_t const off = text.find("PatrolOff();", engage);
        CHECK(engage != std::string::npos && engageEnd != std::string::npos && off != std::string::npos);
        CHECK(off < engageEnd);
        CHECK(text.find("me->SetDefaultMovementType(IDLE_MOTION_TYPE);\n        me->GetMotionMaster()->MoveIdle();")
            != std::string::npos);
        CHECK(text.find("me->SetDefaultMovementType(_patrolType);\n        me->GetMotionMaster()->Initialize();")
            != std::string::npos);
        // PatrolBack runs on every tick before the victim gate (out of combat too).
        std::size_t const update = text.find("    void UpdateAI(uint32 diff) override\n    {\n        "
            "BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1");
        std::size_t const back = text.find("PatrolBack();", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && back != std::string::npos && back < victim);
        // Cleanup never clears the latch (only PatrolBack does).
        std::size_t const cleanup = text.find("    void Cleanup()\n");
        std::size_t const cleanupEnd = text.find("_arena.Reset();", cleanup);
        CHECK(cleanup != std::string::npos && text.substr(cleanup, cleanupEnd - cleanup).find("_patrolOff")
            == std::string::npos);
    }

    void TestRule20()
    {
        // 297,000 at 1,776 effective: about 167 s.
        double const killS = double(R::Health::kSerrakis.heroic) / double(Rule20::kEffectiveDps);
        CHECK(killS > 166.0 && killS < 168.0);
        std::array<std::uint64_t, 16> murks{};
        std::uint32_t const n = Rule20::HeroicMurks(std::uint64_t(killS * 1000.0), murks);
        CHECK(n == 4);
        CHECK(murks[0] == Tune::kFirstMurkMs);
        std::uint32_t rushes = 0;
        for (std::uint32_t i = 0; i < n; ++i)
        {
            rushes += RushesFor(true, i);
            if (i)
                CHECK(murks[i] >= murks[i - 1] + Tune::kMurkEveryMs);
        }
        CHECK(rushes == 3 + 4 + 5 + 6);
        std::printf("rule 20: heroic kill %.1f s; murks at", killS);
        for (std::uint32_t i = 0; i < n; ++i)
            std::printf(" %.1f", double(murks[i]) / 1000.0);
        std::printf(" s; rushes %u\n", rushes);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_old_serrakis_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("    void UpdateAI(uint32 diff) override\n    {\n        "
            "BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        // Every add's UpdateAI starts with NoAssist (rule 29): the boss and both adds.
        CHECK(Count(text, "BlackfathomDeepsRework::NoAssist(me);") == 3);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_old_serrakis_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(npc_bfd_frenzied_threshfin_rework, ") != std::string::npos);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(npc_bfd_serrakis_current_rework, ") != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_SERRAKIS), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_old_serrakis_rework()") != std::string::npos);
        // Ruling 1 A, rule 102: the lane and Thrash are columns from the floor (BM-B2's Depth helpers).
        CHECK(text.find("Depth::Column(Pool(), floor)") != std::string::npos);
        CHECK(text.find("Depth::ColumnTolerance(Pool(), z,") != std::string::npos);
        CHECK(Count(text, ".ZTolerance(") == 2);
        // Rule 108: both shapes NoTelegraph while kDrawPoolMarkers is false.
        CHECK(text.find("lane.NoTelegraph();     // rule 108") != std::string::npos);
        CHECK(text.find("zone.NoTelegraph();     // rule 108") != std::string::npos);
        // Ruling 2 A: no engine chase (his own floor chase), the floor from PoolFloorZ.
        CHECK(Count(text, "me->SetCombatMovement(false);") == 2);
        CHECK(text.find("Mechanic::PoolFloorZ(on, x, y)") != std::string::npos);
        // Rule 100: the water box is S0's helper.
        CHECK(text.find("BlackfathomDeepsShared::WaterBox::Polygon(") != std::string::npos);
        CHECK(text.find("BlackfathomDeepsShared::FlingToDrySpot(") != std::string::npos);
        // The tags and the kill order.
        CHECK(text.find(".Tag(TAG_RUSH)") != std::string::npos && text.find(".Tag(TAG_THRASH)") != std::string::npos);
        CHECK(text.find("spec.tag = TAG_WAKE;") != std::string::npos);
        CHECK(text.find("d.targets.emplace_back(uint32(NPC_FRENZIED_THRESHFIN), Tune::kFinPriority)")
            != std::string::npos);
        // Nothing of his is kickable (the kick table): neither bar.
        CHECK(Count(text, ".kickable = false") == 2);
    }
}

int main()
{
    TestSliceAndTags();
    TestIds();
    TestSlotKeyScript();
    TestHealth();
    TestNumbers();
    TestRushes();
    TestMurkClock();
    TestOverrun();
    TestMurkPoints();
    TestArena();
    TestChase();
    TestColumns();
    TestFinsAndEmote();
    TestPlaces();
    TestCurrentClear();
    TestPoolFight();
    TestPatrol();
    TestRule20();
    TestSource();
    return Report("blackfathom_deeps_old_serrakis_test");
}

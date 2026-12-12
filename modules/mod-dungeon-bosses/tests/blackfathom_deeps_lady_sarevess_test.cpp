// Host tests for LadySarevessLogic.h and boss_lady_sarevess_rework.cpp (D3, Lady Sarevess): the spell slice and the
// tag block (G1's numbers), the slot, the key and the script, the normal health against the HealthModifier, the 20 s
// cycle, the volley, the tornado escalation and its ceiling, the fork's edges and line counts, the rule 20 sums, and
// the source rules (NoAssist before UpdateVictim, the arena guard, the registration, the latch, the lockouts, the
// cleanup).
#include "../src/BlackfathomDeeps/LadySarevessLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace LadySarevess;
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

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221120 && kSpellSlice.last == 221179);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 940 && kTagBlock.last == 959);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsSarevess.Contains(kTagBlock.first) && R::kDrillTagsSarevess.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_SAREVESS && kSlot == 1);
        CHECK(kEntry == 4831);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_lady_sarevess_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_lady_sarevess_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin23) * double(R::HealthModifier::kSarevess) - 1e-6);
        CHECK(built >= double(R::Health::kSarevess.normal));
        CHECK(built <= double(R::Health::kSarevess.normal) + 5.0);
    }

    void TestSpellsAndTags()
    {
        CHECK(SPELL_SA_MARK == 221120 && SPELL_SA_TORNADO_TOSS == 221132);
        CHECK(kSpellsUsed == 13);
        CHECK(SPELL_SA_CHILLED + 1 == SPELL_SA_CHILLED_H);
        // G1's drill tags (MechanicDrill.h kBfdTagSa*, row 4): the same number for the same mechanic (rule 29)
        CHECK(TAG_SA_ARROWS == 940 && TAG_SA_ROD == 941 && TAG_SA_FORK == 942 && TAG_SA_FORK_H == 943);
        CHECK(TAG_SA_LINK == 944 && TAG_SA_TORNADO == 945);
        CHECK(TAG_SA_FORK_BAR > TAG_SA_TORNADO && TAG_SA_FORK_BAR <= kTagBlock.last);
        CHECK(NPC_SA_ROD == R::kCreaturesSarevess.first && NPC_SA_TORNADO == NPC_SA_ROD + 1);
        CHECK(YELL_SA_AGGRO == 0 && YELL_SA_DEATH == 1 && EMOTE_SA_FORK == 2);
    }

    void TestCycle()
    {
        // S:510: arrows at 6 s, the cast at 10 s, the strike at 13 s; S:567: the arrows land 4 s before the cast.
        CHECK(MarkAt(0) == 3000 && LandAt(0) == 6000 && CastAt(0) == 10000 && StrikeAt(0) == 13000);
        CHECK(CastAt(0) - LandAt(0) == 4000);
        CHECK(StrikeAt(3) == 73000 && CycleStart(1) == Tune::kCycleMs);
        // a late cast still strikes inside its own cycle
        CHECK(CastDeadline(0) + Tune::kCastMs < CycleStart(1));
        CHECK(CastDeadline(0) >= CastAt(0));
        // warning floors (rule 7)
        CHECK(Tune::kMarkMs >= Tune::kWarnFloorMs && Tune::kCastMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kTornadoWarnMs >= Tune::kWarnFloorMs);
        // the rod stands from the landing to the strike, and longer than one cycle only as a safety net
        CHECK(Tune::kRodLifeMs > StrikeAt(0) - LandAt(0) + Tune::kCastLatestMs - Tune::kCastAtMs);
    }

    void TestNumbers()
    {
        CHECK(MarkCount(false, 5) == 3 && MarkCount(true, 5) == 5);
        CHECK(MarkCount(true, 2) == 2 && MarkCount(false, 0) == 0);
        // Build spec table: own 10 / 15, burst 20 / 40, line 45 / 80, thunder 8 / 10, tornado 40
        CHECK(Tune::kOwnPct(false) == 10.f && Tune::kOwnPct(true) == 15.f);
        CHECK(Tune::kBurstPct(false) == 20.f && Tune::kBurstPct(true) == 40.f);
        CHECK(Tune::kLinePct(false) == 45.f && Tune::kLinePct(true) == 80.f);
        CHECK(Tune::kThunderPct(false) == 8.f && Tune::kThunderPct(true) == 10.f);
        CHECK(Tune::kTornadoPct == 40.f && Tune::kTornadoRadiusYd == 4.f && Tune::kTornadoRoamYd == 30.f);
        CHECK(Tune::kArrowRadiusYd == 8.f && Tune::kLineWidthYd == 3.f && Tune::kChilledSlowPct == 50);
        // every heroic value at or above normal (S:549)
        CHECK(Tune::kMarks(true) >= Tune::kMarks(false) && Tune::kOwnPct(true) >= Tune::kOwnPct(false));
        CHECK(Tune::kBurstPct(true) >= Tune::kBurstPct(false) && Tune::kLinePct(true) >= Tune::kLinePct(false));
        CHECK(Tune::kThunderPct(true) >= Tune::kThunderPct(false));
        // chains: normal burst + line + thunder 73% (S:571); heroic burst + line 120% at 60 on a 3 s warning (S:551)
        CHECK(Tune::kBurstPct(false) + Tune::kLinePct(false) + Tune::kThunderPct(false) == 73.f);
        CHECK(Tune::kBurstPct(true) + Tune::kLinePct(true) == 120.f);
        // 4 yd a second (S:541); the knock up's air time 2 v / g about 1.5 s (g 19.29)
        CHECK(std::fabs(Tune::kTornadoRunRate * 7.f - 4.f) < 0.01f);
        float const air = 2.f * float(Tune::kTossSpeedZ) / 19.29f;
        CHECK(air > 1.4f && air < 1.65f);
        CHECK(Tune::kTossLockMs >= Tune::kTornadoTickMs * 2);
    }

    void TestTornadoes()
    {
        // two at the pull, one more every second cycle: 2, 2, 3, 3, 4 (S:556)
        CHECK(TornadoesFor(0) == 2 && TornadoesFor(1) == 2 && TornadoesFor(2) == 3 && TornadoesFor(3) == 3);
        CHECK(TornadoesFor(4) == 4);
        bool capped = true;
        CHECK(TornadoesFor(5, &capped) == 4 && !capped);
        CHECK(TornadoesFor(12, &capped) == 8 && !capped);
        CHECK(TornadoesFor(14, &capped) == Tune::kTornadoCeiling && capped);
        CHECK(TornadoesWanted(14) == 9);
    }

    void TestFork()
    {
        using V = R::Vec2;
        // the trunk: the nearest rod; no rod: the nearest tornado (index after the rods); nothing: none
        std::vector<V> const rods{ { 10.f, 0.f }, { 3.f, 4.f }, { 0.f, 20.f } };
        std::vector<V> const tornadoes{ { 1.f, 1.f } };
        CHECK(TrunkNode({ 0.f, 0.f }, rods, tornadoes) == std::optional<std::size_t>(1));
        CHECK(TrunkNode({ 0.f, 0.f }, {}, tornadoes) == std::optional<std::size_t>(0));
        CHECK(TrunkNode({ 0.f, 0.f }, { { 5.f, 5.f } }, { { 1.f, 1.f } }) == std::optional<std::size_t>(0));
        CHECK(!TrunkNode({ 0.f, 0.f }, {}, {}));
        std::vector<V> const tornadoesOnly{ { 9.f, 0.f }, { 2.f, 0.f } };
        CHECK(TrunkNode({ 0.f, 0.f }, {}, tornadoesOnly) == std::optional<std::size_t>(1));

        // normal, 3 rods: a trunk and two branches from the trunk rod (S:521)
        std::vector<Edge> const n3 = ForkEdges(3, 0, std::size_t(1), false);
        CHECK(n3.size() == 3 && n3.size() == LineCount(3, 0, false));
        CHECK(n3[0].a == kHer && n3[0].b == 1);
        CHECK(n3[1].a == 1 && n3[2].a == 1 && n3[1].b == 0 && n3[2].b == 2);
        // normal ignores tornadoes
        CHECK(ForkEdges(3, 2, std::size_t(0), false).size() == 3);
        // heroic, 5 rods: 10 links and the trunk (S:539); with 2 tornadoes 21 links and the trunk (S:543)
        CHECK(ForkEdges(5, 0, std::size_t(0), true).size() == 11 && LineCount(5, 0, true) == 11);
        std::vector<Edge> const h7 = ForkEdges(5, 2, std::size_t(2), true);
        CHECK(h7.size() == 22 && LineCount(5, 2, true) == 22);
        CHECK(h7[0].a == kHer && h7[0].b == 2 && !IsLink(h7[0], 5));
        CHECK(std::count_if(h7.begin(), h7.end(), [](Edge const& e) { return IsLink(e, 5); }) == 11);
        // a tornado trunk is a link
        std::vector<Edge> const t2 = ForkEdges(0, 2, std::size_t(1), true);
        CHECK(t2.size() == 2 && IsLink(t2[0], 0) && IsLink(t2[1], 0));
        // edge cases: no trunk, a trunk out of range, one rod
        CHECK(ForkEdges(3, 0, std::nullopt, false).empty());
        CHECK(ForkEdges(3, 0, std::size_t(3), false).empty());
        CHECK(ForkEdges(1, 0, std::size_t(0), false).size() == 1 && LineCount(1, 0, false) == 1);
        CHECK(LineCount(0, 0, true) == 0 && LineCount(0, 0, false) == 0);
        // four tornadoes and five rods: 36 links (S:557) and the trunk
        CHECK(LineCount(5, 4, true) == 37);
    }

    void TestRule20()
    {
        // 205,000 at about 1,776 effective: about 115 s; strikes at 13, 33, 53, 73, 93, 113 s
        CHECK(HeroicKillS() == 115);
        std::uint32_t const strikes = StrikesBefore(HeroicKillS());
        CHECK(strikes == 6);
        std::uint32_t const expect[] = { 22, 22, 29, 29, 37, 37 };
        std::uint32_t most = 0;
        for (std::uint32_t k = 0; k < strikes; ++k)
        {
            std::uint32_t const lines = LineCount(Tune::kMarks(true), TornadoesFor(k), true);
            CHECK(lines == expect[k]);
            most = std::max(most, lines);
        }
        CHECK(most == 37);
        CHECK(TornadoesFor(strikes - 1) == 4);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_lady_sarevess_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_lady_sarevess_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_SAREVESS), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_lady_sarevess_rework()") != std::string::npos);
        // D3: the latch checked every tick before the gate (rule 86, W14), the Spread, the live-length links, the
        // one-line lockout, the toss lockout, the yells and the emote, the cleanup of every aura
        std::size_t const check = text.find("_bars.Check(me)", update);
        std::size_t const busy = text.find("_bars.Busy(me)", update);
        CHECK(check != std::string::npos && busy != std::string::npos && check < busy);
        CHECK(text.find("Mechanic::Spread(me, Tune::kArrowRadiusYd") != std::string::npos);
        CHECK(text.find(".Tag(TAG_SA_ARROWS)") != std::string::npos);
        CHECK(text.find("ref.LiveLength()") != std::string::npos);
        CHECK(text.find("notStruck.excludeAuras = { SPELL_SA_STRUCK }") != std::string::npos);
        CHECK(text.find("notTossed.excludeAuras = { SPELL_SA_TORNADO_TOSS }") != std::string::npos);
        CHECK(text.find(".Tag(TAG_SA_TORNADO)") != std::string::npos);
        CHECK(text.find("Talk(YELL_SA_AGGRO)") != std::string::npos);
        CHECK(text.find("Talk(YELL_SA_DEATH)") != std::string::npos);
        CHECK(text.find("Talk(EMOTE_SA_FORK)") != std::string::npos);
        std::size_t const cleanup = text.find("void Cleanup()");
        CHECK(cleanup != std::string::npos);
        for (char const* aura : { "SPELL_SA_MARK", "SPELL_SA_CHILLED_H", "SPELL_SA_STRUCK", "SPELL_SA_TORNADO_TOSS" })
            CHECK(text.find(aura, cleanup) != std::string::npos);
        CHECK(text.find("_rods.DespawnAll(me)", cleanup) != std::string::npos);
        CHECK(text.find("_tornadoes.DespawnAll(me)", cleanup) != std::string::npos);
        CHECK(text.find("_bars.Cancel(me)", cleanup) != std::string::npos);
        // the helpers never join the fight
        CHECK(text.find("DoZoneInCombat") == std::string::npos);
        // no em dash in the file
        CHECK(text.find("\xE2\x80\x94") == std::string::npos);
    }

    // ---- F-1c (R-1-A) ----------------------------------------------------------------------------------------------

    // m-1 (R-1 ruling 3 A): the island's pool is out of the bots' Spread, line and tornado spots and the tornadoes'
    // roam. The floor is S0's room less the pool's octagon (every vertex of comp 41's water polys inside it).
    void TestFloorWithoutPool()
    {
        R::Arena const room = R::ArenaFor(R::SLOT_SAREVESS);
        R::Arena const floor = SarevessFloorArena();
        CHECK(floor.regions.size() == 8);
        auto onFloor = [&floor](float x, float y, float z) { return floor.Contains(R::Vec2{ x, y }, z); };
        // Pool water (navmesh samples of comp 41's water polys at the surface z, its four extremes last): never floor.
        float const pool[][3] = { { -334.f, 329.f, -55.0f }, { -352.f, 310.f, -55.4f }, { -349.f, 309.f, -55.4f },
            { -327.f, 300.f, -55.2f }, { -340.f, 297.f, -56.0f }, { -353.f, 317.f, -55.1f }, { -315.f, 313.f, -54.9f },
            { -361.f, 316.f, -54.9f }, { -343.f, 332.f, -54.9f }, { -341.f, 289.f, -54.0f } };
        for (auto const& p : pool)
        {
            CHECK(InPool(R::Vec2{ p[0], p[1] }));
            CHECK(room.Contains(R::Vec2{ p[0], p[1] }, p[2]));      // the bug: S0's room holds the pool
            CHECK(!onFloor(p[0], p[1], p[2]));
        }
        // Ground by the pool's rim (comp 41, within 3 yd of the octagon), her spot, the island's best disc, her stock
        // spot and the island's far end: floor.
        float const ground[][3] = { { -326.f, 292.f, -53.3f }, { -336.f, 335.f, -54.5f }, { -332.f, 334.f, -54.5f },
            { -313.f, 319.f, -54.5f }, { -334.f, 333.f, -54.7f }, { -312.f, 316.f, -54.5f },
            { R::kSarevessSpot.x, R::kSarevessSpot.y, R::kSarevessSpot.z }, { -309.8f, 339.8f, -52.8f },
            { R::kSarevessStockSpot.x, R::kSarevessStockSpot.y, R::kSarevessStockSpot.z }, { -351.2f, 403.8f, -54.f } };
        for (auto const& p : ground)
        {
            CHECK(!InPool(R::Vec2{ p[0], p[1] }));
            CHECK(onFloor(p[0], p[1], p[2]));
        }
        // Everywhere in the room: floor exactly when outside the octagon; the octagon is about the pool's size (1,408
        // sq yd of water, 1,661 with the margin and the 158 sq yd of rim ground it takes [navmesh]).
        std::uint32_t cut = 0;
        bool exact = true;
        for (float x = -370.f; x <= -287.f; x += 0.5f)
            for (float y = 286.5f; y <= 423.f; y += 0.5f)
            {
                R::Vec2 const p{ x, y };
                bool const inRoom = room.Contains(p, -53.f);
                exact = exact && onFloor(x, y, -53.f) == (inRoom && !InPool(p));
                cut += inRoom && InPool(p) ? 1 : 0;
            }
        CHECK(exact);
        float const cutSqYd = float(cut) * 0.25f;
        CHECK(cutSqYd > 1408.f && cutSqYd < 1750.f);
        // The room's z band carries over (a body far above or below is on no floor).
        CHECK(!onFloor(R::kSarevessSpot.x, R::kSarevessSpot.y, -40.f));

        // The script: every shape of hers takes the floor, the tornadoes roam it.
        std::string const text = ReadFile(SourceDir() / "boss_lady_sarevess_rework.cpp");
        CHECK(text.find("return BoundsOf(SarevessFloorArena());") != std::string::npos);
        std::size_t within = 0;
        for (std::size_t at = text.find(".Within(IslandFloorBounds())"); at != std::string::npos;
            at = text.find(".Within(IslandFloorBounds())", at + 1))
            ++within;
        CHECK(within == 3);
        CHECK(text.find("FloorBounds(SLOT_SAREVESS)") == std::string::npos);
        CHECK(text.find("_room(SarevessFloorArena())") != std::string::npos);
    }

    // n-1: a rod planted under a tossed player stands on the ground, not in the air; a swimmer's on the water.
    void TestRodZ()
    {
        CHECK(RodZ(-50.f, -53.f, true, false) == -53.f);       // standing, or 3 yd up
        CHECK(RodZ(-47.f, -53.f, true, false) == -53.f);       // a toss's apex, about 6 yd up (was the air before)
        CHECK(RodZ(-44.f, -53.f, true, false) == -44.f);       // past 8 yd: no ground of his
        CHECK(RodZ(-55.f, -70.f, true, true) == -55.f);        // a swimmer: the surface, never the bed
        CHECK(RodZ(-53.f, -53.f, false, false) == -53.f);      // no ground found
        CHECK(kRodMaxDropYd >= 6.f);                            // over the toss's 5.8 yd apex (15 yd/s up)
        std::string const text = ReadFile(SourceDir() / "boss_lady_sarevess_rework.cpp");
        // RF-n2: swimming is the engine's liquid read (bots never set the client swim flag Player::IsInWater reads).
        CHECK(text.find("bool const swimming = (p->GetLiquidData().Status & MAP_LIQUID_STATUS_SWIMMING) != 0;")
            != std::string::npos);
        CHECK(text.find("return RodZ(z, ground, ground > INVALID_HEIGHT, swimming);") != std::string::npos);
        CHECK(text.find("p->IsInWater()") == std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestSpellsAndTags();
    TestCycle();
    TestNumbers();
    TestTornadoes();
    TestFork();
    TestRule20();
    TestSource();
    TestFloorWithoutPool();
    TestRodZ();
    return Report("blackfathom_deeps_lady_sarevess_test");
}

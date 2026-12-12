// Host tests for GelihastLogic.h and boss_gelihast_rework.cpp (D4, Gelihast; the stub WP-S0 pre-wired, handoff
// section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration).
// D4: the call's composition and edges, the Oracle's stand spot and the heroic turn, the net's March window, the
// March's rows, walls and length, Rending Spear, the clock, and the engine file's own rules (NoAssist in every add,
// rule 108's switch, every add registered, the bars on the latch, the cleanup).
#include "../src/BlackfathomDeeps/GelihastLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace Gelihast;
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
        CHECK(kSpellSlice.first == 221180 && kSpellSlice.last == 221239);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 960 && kTagBlock.last == 979);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsGelihast.Contains(kTagBlock.first) && R::kDrillTagsGelihast.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_GELIHAST && kSlot == 2);
        CHECK(kEntry == 6243);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_gelihast_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_gelihast_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior24) * double(R::HealthModifier::kGelihast) - 1e-6);
        CHECK(built >= double(R::Health::kGelihast.normal));
        CHECK(built <= double(R::Health::kGelihast.normal) + 5.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_gelihast_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_gelihast_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_GELIHAST), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_gelihast_rework()") != std::string::npos);
    }

    // ---- D4: GE1 Call the Tribe ----
    void TestCall()
    {
        // Normal: 1 Oracle and 6 Muckdwellers every call (ruling 28), no Carrier.
        for (std::uint32_t i = 0; i < 6; ++i)
        {
            CallPlan const p = CallComposition(i, false);
            CHECK(p.oracles == 1 && p.muckdwellers == 6 && p.puffers == 0 && p.Size() == 7);
        }
        // Heroic: 7, 10, 13, 16 murlocs; 1, 1, 2, 2 Oracles; one Carrier each (four calls: 36 Muckdwellers, 6
        // Oracles, 4 Carriers, the spec's tuning line).
        std::uint32_t const sizes[] = { 7, 10, 13, 16 };
        std::uint32_t const oracles[] = { 1, 1, 2, 2 };
        std::uint32_t muck = 0, ora = 0, puff = 0;
        for (std::uint32_t i = 0; i < 4; ++i)
        {
            CallPlan const p = CallComposition(i, true);
            CHECK(p.Size() == sizes[i]);
            CHECK(p.oracles == oracles[i]);
            CHECK(p.puffers == 1);
            muck += p.muckdwellers;
            ora += p.oracles;
            puff += p.puffers;
        }
        CHECK(muck == 36 && ora == 6 && puff == 4);
        CHECK(CallComposition(10, true).Size() == 37);      // no cap (spec)

        // The edges: inside the cavern (NAVMESH 5.4), at least the Oracle's stand distance from his spot, and the
        // round robin covers every edge once in eight.
        R::Vec2 const boss{ R::kGelihastSpot.x, R::kGelihastSpot.y };
        for (R::Vec2 const& e : kWaveEdges)
        {
            CHECK(e.x >= -453.8f && e.x <= -393.8f && e.y >= -7.2f && e.y <= 54.2f);
            CHECK(DungeonKit::Distance(boss, e) >= Tune::kOracleStandYd);
            CHECK(R::ArenaFor(R::SLOT_GELIHAST).Contains(e, R::kGelihastSpot.z));
        }
        bool seen[kWaveEdges.size()] = {};
        for (std::size_t n = 0; n < kWaveEdges.size(); ++n)
            seen[EdgeFor(3, n)] = true;
        for (bool s : seen)
            CHECK(s);
        CHECK(EdgeFor(7, 1) == 0);
    }

    // ---- D4: GE2 the Oracle's spot and the heroic turn ----
    void TestOracle()
    {
        R::Vec2 const boss{ -412.f, 40.f };
        R::Vec2 const far{ -412.f, 0.f };
        R::Vec2 const stand = OracleStandSpot(boss, far);
        CHECK(std::fabs(DungeonKit::Distance(boss, stand) - Tune::kOracleStandYd) < 0.01f);
        CHECK(std::fabs(stand.x - boss.x) < 0.01f && stand.y < boss.y);
        R::Vec2 const near{ -412.f, 30.f };
        R::Vec2 const kept = OracleStandSpot(boss, near);
        CHECK(kept.x == near.x && kept.y == near.y);        // never past its edge

        std::vector<MenderState> ring{ { 11, true }, { 22, true }, { 33, true } };
        CHECK(NextMender(ring, 0) == std::optional<std::size_t>(0));
        CHECK(NextMender(ring, 11) == std::optional<std::size_t>(1));
        CHECK(NextMender(ring, 33) == std::optional<std::size_t>(0));      // wraps
        ring[1].ready = false;
        CHECK(NextMender(ring, 11) == std::optional<std::size_t>(2));      // skips a busy one
        CHECK(NextMender(ring, 99) == std::optional<std::size_t>(0));      // the last one died: from the start
        for (MenderState& m : ring)
            m.ready = false;
        CHECK(!NextMender(ring, 11));
        CHECK(!NextMender({}, 0));
        CHECK(Tune::kMendingPct.normal == 10.f && Tune::kMendingPct.heroic == 25.f);
        CHECK(Tune::kMendingTurnMs == 10000 && Tune::kMendingEveryMs == 8000 && Tune::kMendingCastMs == 3000);
    }

    // ---- D4: GE3 the net's March window and the nearest net ----
    void TestNet()
    {
        std::uint64_t const call = 40000;
        std::uint64_t const end = call + MarchDurationMs(1);
        CHECK(NetThrowAt(16000, call, end) == 16000);
        CHECK(NetThrowAt(33999, call, end) == 33999);
        CHECK(NetThrowAt(34000, call, end) == end);         // 6 s before the call
        CHECK(NetThrowAt(40000, call, end) == end);
        CHECK(NetThrowAt(end - 1, call, end) == end);       // during the March
        CHECK(NetThrowAt(end, call, end) == end);
        CHECK(NetThrowAt(end + 1, call, end) == end + 1);
        CHECK(NetThrowAt(1000, 3000, 9000) == 9000);        // a call inside the first 6 s
        CHECK(Tune::kNets.normal == 1 && Tune::kNets.heroic == 2);
        CHECK(Tune::kNetThrowMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kNetRootMs == 6000 && Tune::kFrenzyPct == 50);

        CHECK(!NearestNet({ 0.f, 0.f }, {}));
        std::vector<R::Vec2> const nets{ { 10.f, 0.f }, { -3.f, 0.f } };
        CHECK(NearestNet({ 0.f, 0.f }, nets) == std::optional<std::size_t>(1));
        CHECK(NearestNet({ 8.f, 0.f }, nets) == std::optional<std::size_t>(0));
    }

    // ---- D4: GE4 March of the Murlocs ----
    void TestMarch()
    {
        CHECK(MarchRows(0, false) == 1 && MarchRows(5, false) == 1);
        CHECK(MarchRows(0, true) == 2 && MarchRows(1, true) == 3 && MarchRows(2, true) == 4);
        CHECK(MarchRows(3, true) == 4 && MarchRows(9, true) == 4);
        // Four rows, four different walls; two rows in a row cross at right angles.
        for (std::size_t first = 0; first < kMarchWalls.size(); ++first)
        {
            bool used[4] = {};
            for (std::uint32_t row = 0; row < Tune::kMarchRowsMax; ++row)
                used[MarchWallFor(first, row)] = true;
            CHECK(used[0] && used[1] && used[2] && used[3]);
            for (std::uint32_t row = 1; row < Tune::kMarchRowsMax; ++row)
            {
                float const a = kMarchWalls[MarchWallFor(first, row - 1)].facing;
                float const b = kMarchWalls[MarchWallFor(first, row)].facing;
                float const turn = std::fabs(std::remainder(a - b, 2.f * DungeonKit::kPi));
                CHECK(std::fabs(turn - DungeonKit::kPi / 2.f) < 0.01f);
            }
        }
        // Each wall starts on the cavern's edge and travels across it into the room.
        for (MarchWall const& w : kMarchWalls)
        {
            CHECK(w.x >= -453.9f && w.x <= -393.7f && w.y >= -7.3f && w.y <= 54.3f);
            float const half = w.travelYd / 2.f;
            R::Vec2 const mid{ w.x + std::cos(w.facing) * half, w.y + std::sin(w.facing) * half };
            CHECK(std::fabs(mid.x - (-423.8f)) < 1.f && std::fabs(mid.y - 23.5f) < 1.f);
            CHECK(w.widthYd >= 60.f);
            CHECK(w.widthYd / Tune::kMarcherSpacingYd <= float(Tune::kMarcherMax));
        }
        // About 8 s across (the spec's 57 yd in 8 s), plus the warning and the heroic spacing.
        CHECK(std::fabs(57.f / Tune::kMarchSpeed - 8.f) < 0.01f);
        CHECK(MarchDurationMs(1) == 3000 + 9193);
        CHECK(MarchDurationMs(4) == 3000 + 3 * 3000 + 9193);
        CHECK(MarchDurationMs(4) < Tune::kMarchEveryMs);    // the last row is out before the next March
        CHECK(Tune::kMarchWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kMarchGaps == 2 && Tune::kMarchGapYd == 6.f);
        CHECK(Tune::kMarchGaps * Tune::kMarchGapYd + Tune::kMarchGapApartYd <= Tune::kMarchGapSpanYd);
        CHECK(Tune::kMarchPct.normal == 30.f && Tune::kMarchPct.heroic == 60.f);
    }

    // ---- D4: GE5 heroic and the clock ----
    void TestHeroicAndClock()
    {
        CHECK(RendingTakenPct(0) == 0 && RendingTakenPct(1) == 5 && RendingTakenPct(20) == 100);
        CHECK(Tune::kRendingCeiling == 255);
        CHECK(Tune::kSpearWarnMs >= Tune::kWarnFloorMs && Tune::kSpearRadiusYd == 4.f && Tune::kSpearPct == 60.f);
        CHECK(Tune::kPufferSpeed < 7.f);                    // it walks; a player runs 7
        CHECK(Tune::kPufferFuseMs == 2000 && Tune::kPufferBurstYd == 8.f && Tune::kPufferBurstPct == 60.f);
        CHECK(Health::kPufferCarrier == 4000);
        CHECK(Health::kOracle.normal == 1500 && Health::kOracle.heroic == 9000);
        CHECK(Health::kMuckdweller.normal == 250 && Health::kMuckdweller.heroic == 1500);
        CHECK(Health::kNet.normal == 300 && Health::kNet.heroic == 1250);

        CHECK(NextBeat(10000, 10000, 25000) == 35000);
        CHECK(NextBeat(10000, 10500, 25000) == 35000);
        CHECK(NextBeat(10000, 60001, 25000) == 85000);      // a late tick never fires twice
        CHECK(Tune::kCallFirstMs == 10000 && Tune::kCallEveryMs == 25000);
        CHECK(Tune::kNetFirstMs == 16000 && Tune::kNetEveryMs == 15000);
        CHECK(Tune::kMarchFirstMs == 40000 && Tune::kMarchEveryMs == 40000);
        CHECK(Tune::kSpearFirstMs == 12000 && Tune::kSpearEveryMs == 12000);
    }

    // ---- D4: the engine file's own rules ----
    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    void TestEngineSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_gelihast_rework.cpp");
        // Rule 29: every scripted unit's UpdateAI starts with NoAssist (the boss and his four scripted adds).
        CHECK(Count(text, "void UpdateAI(") == 5);
        std::size_t at = 0;
        for (int i = 0; i < 5; ++i)
        {
            at = text.find("void UpdateAI(", at);
            std::size_t const body = text.find('{', at);
            std::size_t const first = text.find_first_not_of(" \n", body + 1);
            CHECK(text.compare(first, 37, "BlackfathomDeepsRework::NoAssist(me);") == 0);
            at = body;
        }
        for (char const* ai : { "npc_bfd_tribe_oracle_rework", "npc_bfd_tribe_muckdweller_rework",
            "npc_bfd_gelihast_net_rework", "npc_bfd_puffer_carrier_rework" })
            CHECK(text.find(std::string("RegisterDungeonReworkCreatureAI(") + ai + ", "
                "BlackfathomDeepsRework::kInstanceScriptName)") != std::string::npos);
        // Rule 108: the switch stays off until the smoke answer, and every shape goes through it.
        CHECK(!Tune::kDrawOnWadingFloor);
        CHECK(Count(text, "FloorDraw(") >= 4);              // the helper, the rows, the spear, the Carrier
        // Rule 86: the bars on the kit's latch; RB-1: one cleanup, the fronts cleared.
        CHECK(text.find("DungeonKit::BarLatch _bars;") != std::string::npos);
        CHECK(text.find("_fronts.Clear(me);") != std::string::npos);
        CHECK(text.find("PublishAgeLadder(me, _ladder, _published)") != std::string::npos);
        for (char const* key : { "\"state\"", "\"call\"", "\"net\"", "\"march\"", "\"spear\"",
            "\"puffer\"" })
            CHECK(text.find(key) != std::string::npos);
    }

    // The body of the member function `signature` (from its line to the next "\n    }\n" at member depth).
    std::string Body(std::string const& text, std::string const& signature)
    {
        std::size_t const at = text.find(signature);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    // ---- F-1d (R-1-B M1): the spear and the Carrier never pick a netted player while anyone else qualifies ----
    void TestNettedPick()
    {
        // Five players: 1 the tank (rule 93: the random player includes him), 2 and 3 netted.
        std::vector<DungeonKit::PickCandidate> candidates;
        for (std::uint64_t id = 1; id <= 5; ++id)
        {
            DungeonKit::PickCandidate c;
            c.id = id;
            c.distance = 10.f;
            c.tank = id == 1;
            candidates.push_back(c);
        }
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        std::vector<std::uint64_t> const netted{ 2, 3 };
        bool seen[6] = {};
        for (std::uint32_t r = 0; r < 30; ++r)
        {
            std::optional<std::size_t> const pick = PickUnnetted(candidates, rule, netted,
                [r](std::uint32_t n) { return r % n; });
            CHECK(pick.has_value());
            if (!pick)
                continue;
            std::uint64_t const id = candidates[*pick].id;
            CHECK(id != 2 && id != 3);
            seen[id] = true;
        }
        CHECK(seen[1] && seen[4] && seen[5]);               // the tank and the free players stay in the pool
        // Everyone netted: the plain rule picks (a spear and a Carrier still come).
        std::vector<std::uint64_t> const all{ 1, 2, 3, 4, 5 };
        CHECK(PickUnnetted(candidates, rule, all, [](std::uint32_t) { return 0u; }).has_value());
        // No net: the plain random player.
        CHECK(PickUnnetted(candidates, rule, {}, [](std::uint32_t) { return 2u; }) == std::optional<std::size_t>(2));
        CHECK(WithoutNetted(rule, netted).exclude.size() == 2);

        // The engine half: the spear's first pick, the Carrier's first pick and its retarget all go through it.
        std::string const text = ReadFile(SourceDir() / "boss_gelihast_rework.cpp");
        std::string const spear = Body(text, "bool StartSpear()");
        CHECK(spear.find("PickUnnetted()") != std::string::npos);
        CHECK(spear.find("RandomPlayer(me)") == std::string::npos);
        std::string const carrier = Body(text, "Creature* SpawnCarrier(");
        CHECK(carrier.find("PickUnnetted()") != std::string::npos);
        CHECK(carrier.find("RandomPlayer(me)") == std::string::npos);
        std::string const netted2 = Body(text, "std::vector<uint64> NettedIds() const");
        CHECK(netted2.find("_netTargets") != std::string::npos && netted2.find("_holds") != std::string::npos);
        std::string const remark = Body(text, "void Remark(ObjectGuid carrierGuid, ObjectGuid pick)");
        CHECK(remark.find("IsNetted(") != std::string::npos && remark.find("->Redirect(") != std::string::npos);
        CHECK(text.find("spec.onTarget = ") != std::string::npos);
    }

    // ---- F-1d (R-1-B m1, m2, m3, m4, n2) ----
    void TestReviewFixes()
    {
        // m1 (section 10, R-1 Q5 A): Weakened on the heroic March too. m2: Hurl Spear carries none.
        CHECK(Tune::kMarchWeakenedHeroic);
        CHECK(!Tune::kSpearWeakened);
        std::string const text = ReadFile(SourceDir() / "boss_gelihast_rework.cpp");
        std::string const spear = Body(text, "bool StartSpear()");
        CHECK(Count(spear, ".Weakened()") == 1);            // only behind the switch
        CHECK(spear.find("if (Tune::kSpearWeakened)\n            circle.Weakened();") != std::string::npos);
        // m3: the spear's target carries its own 2 s mark (the floor stays undrawn under rule 108).
        CHECK(SPELL_SPEAR_MARK == kSpellSlice.first + 16 && kSpellsUsed == 17);
        CHECK(spear.find("TimeAura(me->AddAura(SPELL_SPEAR_MARK, target), Tune::kSpearWarnMs)") != std::string::npos);
        CHECK(Body(text, "void Cleanup()").find("RemoveAurasDueToSpell(SPELL_SPEAR_MARK)") != std::string::npos);
        // m4: a Carrier that retargets marks its new player (queued, drained on his tick) and clears the old mark.
        std::string const remark = Body(text, "void Remark(ObjectGuid carrierGuid, ObjectGuid pick)");
        CHECK(remark.find("AddAura(SPELL_PUFFER_FIXATE, target)") != std::string::npos);
        CHECK(remark.find("RemoveFixate();") != std::string::npos);
        CHECK(Body(text, "void UpdatePuffers()").find("Remark(guid, pick)") != std::string::npos);
        CHECK(Body(text, "void Cleanup()").find("_pufferRetargets.clear();") != std::string::npos);
        // n2 (rule 82): the Oracle's stand point is floor-validated like the edges.
        CHECK(text.find("ai->Stand(FloorSpotNear(stand), me, _heroic);") != std::string::npos);
        CHECK(text.find("DungeonKit::ToPosition(stand,") == std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestSource();
    TestCall();
    TestOracle();
    TestNet();
    TestMarch();
    TestHeroicAndClock();
    TestEngineSource();
    TestNettedPick();
    TestReviewFixes();
    return Report("blackfathom_deeps_gelihast_test");
}

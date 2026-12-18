// Host tests for RazorlashLogic.h and boss_razorlash_rework.cpp (D2, Razorlash; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health
// against the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the
// registration). D2's rules: the ids and tags (G1's numbers), the Tune pins, the same-line widen, the touch, the Lash
// and Reap spacing, the beat, the body slots, Bristle's sum, the cutters, a garden sequence (B12) and the source
// rules (every random pick, the hedge line, the cleanup).
#include "../src/Maraudon/RazorlashLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>

using namespace Razorlash;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222370 && kSpellSlice.last == 222439);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1220 && kTagBlock.last == 1239);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302038 && kCreatureSlice.last == 302045);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_RAZORLASH && kSlot == 1);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 12258);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior46) * double(R::HealthModifier::kRazorlash) - 1e-6);
        CHECK(built >= double(R::Health::kRazorlash.normal));
        CHECK(built <= double(R::Health::kRazorlash.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kRazorlash.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kRazorlash.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestIdsAndTags()
    {
        CHECK(SPELL_LASH == 222370 && SPELL_CLEAVE == 222379);
        CHECK(kSpellsUsed == 10);
        CHECK(NPC_HEDGEROOT == 302038 && NPC_HEDGE_BODY == 302039 && NPC_LASH_STALKER == 302040);
        // G1-TAGS-READY.txt, D2 row 2.
        CHECK(TAG_LASH == 1220 && TAG_HEDGE == 1221 && TAG_REAP == 1222 && TAG_ROOT_STANDING == 1223
            && TAG_BRISTLE == 1224);
    }

    void TestTune()
    {
        CHECK(Tune::kLashFirstMs == 6000 && Tune::kLashEveryMs == 10000 && Tune::kLashWarnMs == 2000);
        CHECK(Tune::kLashWidthYd == 3.f && Tune::kLashLengthYd == 45.f);
        CHECK(Tune::kLashPct.normal == 40.f && Tune::kLashPct.heroic == 70.f);
        CHECK(Tune::kHedgeStartYd == 6.f && Tune::kHedgeLengthYd == 39.f);
        CHECK(Tune::kHedgeStartYd + Tune::kHedgeLengthYd == Tune::kLashLengthYd);
        CHECK(Tune::kWallRayYd >= Tune::kLashLengthYd);
        CHECK(Tune::kHedgeWidenYd == 2.f && Tune::kHedgeMaxWidthYd.normal == 9.f);
        CHECK(Tune::kHedgeMaxWidthYd.heroic >= Tune::kHedgeMaxWidthYd.normal);
        CHECK(Tune::kHedgeLifeMs == 45000);
        CHECK(Tune::kGrowEveryMs == 10000 && Tune::kGrowYd == 5.f);
        CHECK(Tune::kLaceratedPct.normal == 20.f && Tune::kLaceratedPct.heroic == 40.f);
        CHECK(Tune::kLaceratedMs == 6000 && Tune::kLaceratedTicks == 6);
        CHECK(Tune::kBristleEveryMs == 5000);
        CHECK(Tune::kBristlePctPerHedge.normal == 1.5f && Tune::kBristlePctPerHedge.heroic == 2.f);
        CHECK(Tune::kReapFirstMs == 15000 && Tune::kReapEveryMs == 25000 && Tune::kReapCastMs == 3000);
        CHECK(Tune::kReapConeDeg == 120.f && Tune::kReapLengthYd == 25.f);
        CHECK(Tune::kReapPct.normal == 50.f && Tune::kReapPct.heroic == 90.f);
        CHECK(Tune::kSpacingMs == 3000);
        CHECK(Tune::kCleaveMinMs == 7000 && Tune::kCleaveMaxMs == 11000 && Tune::kCleaveWeaponPct == 110.f);
        CHECK(Tune::kRootHealth.normal == 3000 && Tune::kRootHealth.heroic == 9000);
        CHECK(Tune::kCutGateAbove == 4 && Tune::kCutPriority > 0);
        // Rule 49: the registry's live shapes stay far under 256 (every hedge one line, a Lash, a Reap).
        CHECK(Tune::kHedgeCeiling + 2 < 256);
    }

    void TestSameLine()
    {
        std::vector<HedgeLine> live{ HedgeLine{ Vec2{ 6.f, 0.f }, Vec2{ 45.f, 0.f }, 3.f } };
        // The same line (a stack takes every Lash on it): widens.
        CHECK(SameLineHedge(live, Vec2{ 6.f, 0.5f }, Vec2{ 45.f, 0.5f }) == std::optional<std::size_t>(0));
        // Reversed direction is the same line.
        CHECK(SameLineHedge(live, Vec2{ 45.f, 1.f }, Vec2{ 6.f, 1.f }).has_value());
        // A parallel line 4 yd off: half width 1.5 + slack 1.5 = 3 yd: a new hedge.
        CHECK(!SameLineHedge(live, Vec2{ 6.f, 4.f }, Vec2{ 45.f, 4.f }).has_value());
        // Crossing at 90 degrees: a new hedge.
        CHECK(!SameLineHedge(live, Vec2{ 25.f, -20.f }, Vec2{ 25.f, 20.f }).has_value());
        // 15 degrees off through the same middle: widens; 30 degrees: does not.
        float const r15 = 15.f * DungeonKit::kPi / 180.f;
        float const r30 = 30.f * DungeonKit::kPi / 180.f;
        Vec2 const mid{ 25.5f, 0.f };
        auto line = [&](float r) {
            return std::pair<Vec2, Vec2>{ Vec2{ mid.x - 19.5f * std::cos(r), mid.y - 19.5f * std::sin(r) },
                Vec2{ mid.x + 19.5f * std::cos(r), mid.y + 19.5f * std::sin(r) } };
        };
        CHECK(SameLineHedge(live, line(r15).first, line(r15).second).has_value());
        CHECK(!SameLineHedge(live, line(r30).first, line(r30).second).has_value());
        // A wider hedge catches a farther parallel line.
        live[0].width = 7.f;
        CHECK(SameLineHedge(live, Vec2{ 6.f, 4.f }, Vec2{ 45.f, 4.f }).has_value());
        // The nearest of two.
        live.push_back(HedgeLine{ Vec2{ 6.f, 2.f }, Vec2{ 45.f, 2.f }, 3.f });
        CHECK(SameLineHedge(live, Vec2{ 6.f, 2.2f }, Vec2{ 45.f, 2.2f }) == std::optional<std::size_t>(1));
        CHECK(LineAngle(0.1f, 0.1f + DungeonKit::kPi) < 1e-4f);
    }

    void TestWiden()
    {
        CHECK(WidenedWidth(3.f, false) == 5.f);
        CHECK(WidenedWidth(7.f, false) == 9.f);
        CHECK(WidenedWidth(9.f, false) == 9.f);         // 9 yd at most on normal
        CHECK(WidenedWidth(9.f, true) == 11.f);
        CHECK(WidenedWidth(15.f, true) == 15.f);        // the heroic technical ceiling
    }

    void TestTouch()
    {
        Vec2 const a{ 0.f, 0.f };
        Vec2 const b{ 30.f, 0.f };
        // Standing inside, at the edge, outside.
        CHECK(TouchesHedge(a, b, 3.f, Vec2{ 10.f, 1.f }, Vec2{ 10.f, 1.f }));
        CHECK(TouchesHedge(a, b, 3.f, Vec2{ 10.f, 1.5f }, Vec2{ 10.f, 1.5f }));
        CHECK(!TouchesHedge(a, b, 3.f, Vec2{ 10.f, 1.6f }, Vec2{ 10.f, 1.6f }));
        // Running straight through between two polls (Reap's way out through a hedge).
        CHECK(TouchesHedge(a, b, 3.f, Vec2{ 10.f, 3.f }, Vec2{ 10.f, -3.f }));
        // A teleport is a point check only.
        CHECK(SweepFrom(Vec2{ 10.f, 40.f }, Vec2{ 10.f, -5.f }).y == -5.f);
        CHECK(SweepFrom(Vec2{ 10.f, 3.f }, Vec2{ 10.f, -3.f }).y == 3.f);
        CHECK(SweepFrom(std::nullopt, Vec2{ 1.f, 2.f }).x == 1.f);
        // One stack a second.
        CHECK(LaceratedDue(std::nullopt, 0));
        CHECK(!LaceratedDue(std::optional<std::uint64_t>(1000), 1999));
        CHECK(LaceratedDue(std::optional<std::uint64_t>(1000), 2000));
    }

    void TestSpacing()
    {
        // A Lash landing inside (Reap start - 3 s, Reap landing + 3 s) clashes.
        CHECK(Clashes(15000, 18000));           // the Lash lands as the Reap starts
        CHECK(Clashes(12500, 18000));
        CHECK(!Clashes(12000, 18000));          // 3 s before the start: fine
        CHECK(Clashes(20500, 18000));
        CHECK(!Clashes(21000, 18000));          // 3 s after the landing: fine
        // The Reap waits 3 s after the last Lash landed.
        CHECK(SpacedReapStart(15000, { 14000 }) == 17000);
        CHECK(SpacedReapStart(15000, { 11000 }) == 15000);
        // A pending Lash landing at 16 s holds a Reap due at 15 s until 19 s.
        CHECK(SpacedReapStart(15000, { 16000 }) == 19000);
        // A Lash whose landing falls in a casting Reap's window waits for 3 s after the Reap lands.
        CHECK(SpacedLashStart(16000, { 18000 }) == 19000);
        CHECK(Clashes(19000 + Tune::kLashWarnMs, 18000) == false);
        CHECK(SpacedLashStart(26000, { 18000 }) == 26000);
        // Two landings at once: the result clears both.
        std::uint64_t const s = SpacedLashStart(10000, { 13000, 18000 });
        CHECK(!Clashes(s + Tune::kLashWarnMs, 13000) && !Clashes(s + Tune::kLashWarnMs, 18000));
        std::uint64_t const r = SpacedReapStart(10000, { 11000, 20000 });
        CHECK(!Clashes(11000, r + Tune::kReapCastMs) && !Clashes(20000, r + Tune::kReapCastMs));
    }

    void TestBeat()
    {
        CHECK(NextBeat(6000, 6000, 10000) == 16000);
        CHECK(NextBeat(16000, 19000, 10000) == 26000);  // late by 3 s: still on the period
        CHECK(NextBeat(16000, 25000, 10000) == 30000);  // late by 9 s: never sooner than half a period
    }

    void TestBodies()
    {
        // 6..45 yd: slots 1..7 (spots 9, 15, 21, 27, 33, 39, 45); 6..44: 1..6.
        std::vector<std::int32_t> const s = BodySlots(6.f, 45.f);
        CHECK(s.size() == 7 && s.front() == 1 && s.back() == 7);
        CHECK(BodySlots(6.f, 44.f).size() == 6);
        CHECK(BodySpotT(1) == 9.f);
        // A 3 yd hedge at a wall still shows one body.
        CHECK(BodySlots(6.f, 8.f).size() == 1);
        // Growth back through the origin: negative slots.
        std::vector<std::int32_t> const g = BodySlots(-12.f, 0.f);
        CHECK(g.size() == 2 && g.front() == -2 && g.back() == -1);
        CHECK(BodySlots(5.f, 4.f).empty());
        // A full 39 yd hedge: at most 7 bodies; the ceiling holds the heroic 40-hedge ceiling's worth of short ones.
        CHECK(BodySlots(Tune::kHedgeStartYd, Tune::kHedgeStartYd + Tune::kHedgeLengthYd).size() <= 7);
        float const facing = BodyFacing(0.f);
        CHECK(std::fabs(facing - DungeonKit::kPi / 2.f) < 1e-4f);
        CHECK(BodyFacing(DungeonKit::kPi * 1.75f) < DungeonKit::kTwoPi);
    }

    void TestBristleAndCutters()
    {
        CHECK(BristlePct(0, false) == 0.f);
        CHECK(std::fabs(BristlePct(4, false) - 6.f) < 1e-4f);   // ~13% per 10 s at 4-5 hedges (the spec)
        CHECK(std::fabs(BristlePct(4, true) - 8.f) < 1e-4f);    // heroic 16% per 10 s at 4
        CHECK(std::fabs(BristlePct(12, true) - 24.f) < 1e-4f);  // uncut at 2 min: 48% per 10 s
        CHECK(CuttersFor(2) == Cutters::Ranged);
        CHECK(CuttersFor(0) == Cutters::Dps);
    }

    // B12: a heroic garden: 12 Lashes in 2 min on the 10 s beat (first at 6 s) with Reaps every 25 s (first at 15 s),
    // each delayed by the spacing; no Lash ever lands in a Reap's window.
    void TestGardenSequence()
    {
        std::uint64_t lashAt = Tune::kLashFirstMs;
        std::uint64_t reapAt = Tune::kReapFirstMs;
        std::optional<std::uint64_t> lashLand;
        std::optional<std::uint64_t> reapLand;
        std::optional<std::uint64_t> lastLash;
        std::optional<std::uint64_t> lastReap;
        std::vector<std::uint64_t> lashes;
        std::vector<std::uint64_t> reaps;
        for (std::uint64_t now = 0; now <= 120000; now += 100)
        {
            if (lashLand && now >= *lashLand)
            {
                lashes.push_back(*lashLand);
                lastLash = lashLand;
                lashLand.reset();
            }
            if (reapLand && now >= *reapLand)
            {
                reaps.push_back(*reapLand);
                lastReap = reapLand;
                reapLand.reset();
            }
            std::vector<std::uint64_t> rl;
            if (reapLand)
                rl.push_back(*reapLand);
            if (lastReap)
                rl.push_back(*lastReap);
            if (!lashLand && now >= lashAt && SpacedLashStart(now, rl) == now)
            {
                lashAt = NextBeat(lashAt, now, Tune::kLashEveryMs);
                lashLand = now + Tune::kLashWarnMs;
            }
            std::vector<std::uint64_t> ll;
            if (lashLand)
                ll.push_back(*lashLand);
            if (lastLash)
                ll.push_back(*lastLash);
            if (!reapLand && now >= reapAt && SpacedReapStart(now, ll) == now)
            {
                reapAt = NextBeat(reapAt, now, Tune::kReapEveryMs);
                reapLand = now + Tune::kReapCastMs;
            }
        }
        CHECK(lashes.size() >= 11 && lashes.size() <= 12);
        CHECK(reaps.size() >= 4);
        for (std::uint64_t l : lashes)
            for (std::uint64_t r : reaps)
                CHECK(!Clashes(l, r));
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_razorlash_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_razorlash_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_razorlash_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_RAZORLASH), _arena(ArenaFor(SLOT_RAZORLASH), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_RAZORLASH;"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_razorlash_rework()"));
        // D2: the Hedgeroot's script (bound by razorlash.py), NoAssist first in it; every random pick through the
        // room filter (rule 133); the hedge line not Crossable; one Cleanup for reset, evade and death (RB-1).
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_razorlash_hedgeroot, "
            "MaraudonRework::kInstanceScriptName)"));
        std::size_t const root = text.find("struct npc_razorlash_hedgeroot : public ScriptedAI");
        std::size_t const rootUpdate = text.find("void UpdateAI(", root);
        CHECK(root != std::string::npos && rootUpdate != std::string::npos);
        CHECK(text.find("MaraudonRework::NoAssist(me);", rootUpdate) < text.find("struct boss_razorlash_rework"));
        CHECK(Has(text, "_room.Contains(DungeonKit::PlaneOf(p), p->GetPositionZ())"));
        std::size_t const line = text.find("void RegisterLine(Hedge& h)");
        std::size_t const lineEnd = text.find("\n    }\n", line);
        CHECK(line != std::string::npos && lineEnd != std::string::npos);
        CHECK(text.substr(line, lineEnd - line).find("Crossable") == std::string::npos);
        CHECK(Has(text, ".Tag(TAG_HEDGE)") && Has(text, ".Tag(TAG_LASH)") && Has(text, ".Tag(TAG_REAP)"));
        CHECK(Has(text, "p->RemoveAurasDueToSpell(SPELL_LACERATED)"));
        std::size_t const cleanups = [&] {
            std::size_t n = 0;
            for (std::size_t at = text.find("Cleanup();"); at != std::string::npos;
                at = text.find("Cleanup();", at + 1))
                ++n;
            return n;
        }();
        CHECK(cleanups >= 4);       // Reset, the pull, evade, death
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestIdsAndTags();
    TestTune();
    TestSameLine();
    TestWiden();
    TestTouch();
    TestSpacing();
    TestBeat();
    TestBodies();
    TestBristleAndCutters();
    TestGardenSequence();
    TestSource();
    return Report("mara_razorlash_test");
}

// Host tests for RoogugLogic.h (Razorfen Kraul D1, Roogug): the slice, the slot and the health (S0's stub checks), the
// Build spec's numbers, the Pour count and the beats around the Swig, the filler bolt's gap, the heroic chain over
// unlit slicks (touch = centers within 10 yd, a burning pool neither relights nor carries), the per-cast kick switch
// (F17), the Flash sum, the slick cap, the heroic ladder, the tags against drill rows 1 and 2, and source pins on
// boss_roogug_rework.cpp (the kit's latch and PuddleField, no local latch, NoAssist first, the descriptor's one
// kickable cast, the heroic Belch's Avoid circles and every exit cleaning up).
#include "../src/RazorfenKraul/RoogugLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;
using namespace RazorfenKraulRoogug;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::string Script()
    {
        return ReadFile(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul"
            / "boss_roogug_rework.cpp");
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.001f;
    }

    SlickPoint At(float x, float y, bool lit = false)
    {
        SlickPoint p;
        p.at = { x, y };
        p.z = 78.6f;
        p.lit = lit;
        return p;
    }

    void TestSliceSlotHealth()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == kSpellsRoogug.first);
        CHECK(kSpellSlice.last == kSpellsRoogug.last);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_POUR == 220440 && SPELL_EVAPORATE_LOOK == 220454 && kSpellsUsed == 15);
        CHECK(NPC_ROOGUG_SLICK == 301880);
        CHECK(kSlot == BOSS_ROOGUG);
        double const built = std::ceil(double(kBaseHealthPaladin26) * double(HealthModifier::kRoogug));
        CHECK(std::fabs(built - double(Health::kRoogug.normal)) <= 5.0);
        CHECK(Health::kRoogug.normal == 42003 && Health::kRoogug.heroic == 390000);
    }

    void TestSpecNumbers()
    {
        // Pour (S:118-123), Spark (S:124-132), Swig and the Belch (S:133-142).
        CHECK(Tune::kPourFirstMs == 6000 && Tune::kPourEveryMs == 12000);
        CHECK(Near(Tune::kSlickRadiusYd, 5.f));
        CHECK(Tune::kSlickUnlitMs.normal == 8000 && Tune::kSlickUnlitMs.heroic == 0);
        CHECK(Tune::kSparkDelayMs == 1000 && Tune::kSparkCastMs == 3000);
        CHECK(Near(Tune::kSparkPct.normal, 40.f) && Near(Tune::kFlashPct.normal, 5.f));
        CHECK(Tune::kBurnMs.normal == 10000 && Near(Tune::kBurnPct.normal, 5.f) && Tune::kBurnTickMs == 1000);
        CHECK(Near(Tune::kSwigAtPct, 50.f) && Tune::kSwigCastMs == 2000);
        CHECK(Near(Tune::kHeartburnPct.normal, 3.f) && Tune::kHeartburnEveryMs == 3000);
        CHECK(Tune::kBelchAfterSwigMs == 6000 && Tune::kBelchEveryMs == 12000 && Tune::kBelchCastMs == 2000);
        CHECK(Near(Tune::kBelchAngleDeg, 60.f) && Near(Tune::kBelchLengthYd, 20.f));
        CHECK(Near(Tune::kBelchPct.normal, 30.f));
        CHECK(Tune::kBoltCastMs == 3000);
        CHECK(Near(Tune::kChainTouchYd, 10.f));
        // Every telegraph meets the warning floor.
        CHECK(Tune::kSparkCastMs >= kWarningFloorMs && Tune::kBelchCastMs >= kWarningFloorMs);
    }

    void TestBeats()
    {
        CHECK(PourCount(false) == 1 && PourCount(true) == 2);
        CHECK(NextDue(6000, 12000, 6000) == 18000);
        CHECK(NextDue(6000, 12000, 30000) == 36000);           // late: never sooner than half a period from now
        AfterSwig const beats = BeatsAfterSwig(30000);
        CHECK(beats.belchAt == 36000 && beats.pourAt == 42000);
        // The Belch falls halfway between two Pours for the rest of the fight.
        CHECK(beats.pourAt - beats.belchAt == Tune::kPourEveryMs / 2);
        CHECK(Tune::kBelchEveryMs == Tune::kPourEveryMs);
    }

    void TestBoltFits()
    {
        CHECK(BoltFits(1000, 0));
        CHECK(BoltFits(1000, 1000 + Tune::kBoltCastMs + Tune::kBoltSlackMs));
        CHECK(!BoltFits(1000, 1000 + Tune::kBoltCastMs + Tune::kBoltSlackMs - 1));
        CHECK(!BoltFits(5000, 6000));
    }

    void TestChain()
    {
        float const t = Tune::kChainTouchYd;
        // A line of slicks 8 yd apart: one seed lights them all.
        std::vector<SlickPoint> line{ At(0, 0), At(8, 0), At(16, 0), At(24, 0) };
        CHECK(UnlitChain(line, { 0 }, t).size() == 4);
        CHECK(UnlitChain(line, { 0 }, t).front() == 0);
        // Exactly 10 yd touches; 10.1 does not.
        CHECK(UnlitChain({ At(0, 0), At(10, 0) }, { 0 }, t).size() == 2);
        CHECK(UnlitChain({ At(0, 0), At(10.1f, 0) }, { 0 }, t).size() == 1);
        // A burning pool neither relights nor carries the fire past it.
        std::vector<SlickPoint> gap{ At(0, 0), At(8, 0, true), At(16, 0) };
        CHECK(UnlitChain(gap, { 0 }, t).size() == 1);
        CHECK(UnlitChain(gap, { 1 }, t).empty());
        // A slick on another floor (more than the z band) does not touch.
        std::vector<SlickPoint> floors{ At(0, 0), At(5, 0) };
        floors[1].z += Tune::kSlickZBandYd + 1.f;
        CHECK(UnlitChain(floors, { 0 }, t).size() == 1);
        // Two seeds: each slick counted once, the seeds first.
        std::vector<SlickPoint> two{ At(0, 0), At(30, 0), At(8, 0), At(38, 0) };
        std::vector<std::size_t> const both = UnlitChain(two, { 0, 1 }, t);
        CHECK(both.size() == 4 && both[0] == 0 && both[1] == 1);
        CHECK(UnlitChain(two, { 0, 0 }, t).size() == 2);
        CHECK(UnlitChain(two, { 9 }, t).empty());               // an index past the end is ignored
    }

    void TestKickSwitch()
    {
        float const t = Tune::kChainTouchYd;
        // Alone: chain 1, hold on heroic; the reward on normal.
        std::vector<SlickPoint> alone{ At(0, 0), At(30, 0) };
        CHECK(LargestSeedChain(alone, { 0 }, t) == 1);
        CHECK(SparkKickPriority(true, 1) == Tune::kKickPriorityHold && Tune::kKickPriorityHold == 0);
        CHECK(SparkKickPriority(false, 1) == Tune::kKickPriority && Tune::kKickPriority > 0);
        // A new slick touching an old one: chain 2, kick.
        std::vector<SlickPoint> touching{ At(0, 0), At(9, 0) };
        CHECK(LargestSeedChain(touching, { 1 }, t) == 2);
        CHECK(SparkKickPriority(true, 2) == Tune::kKickPriorityChain && Tune::kKickPriorityChain > 0);
        // Two seeds far apart, each alone: the largest single seed chain is 1, not the union.
        std::vector<SlickPoint> pair{ At(0, 0), At(30, 0) };
        CHECK(LargestSeedChain(pair, { 0, 1 }, t) == 1);
        CHECK(SparkKickPriority(true, LargestSeedChain(pair, { 0, 1 }, t)) == Tune::kKickPriorityHold);
        // The kick table: the normal priority never depends on the chain.
        CHECK(SparkKickPriority(false, 9) == Tune::kKickPriority);
    }

    void TestFlashAndCap()
    {
        CHECK(Near(FlashTotalPct(false, 1), 5.f));
        CHECK(Near(FlashTotalPct(true, 12), 96.f));             // S "Twelve slicks in one chain is 96%"
        CHECK(Near(FlashTotalPct(true, 0), 0.f));
        CHECK(SlicksOverCap(0, 2) == 0);
        CHECK(SlicksOverCap(Tune::kMaxSlicks - 1, 1) == 0);
        CHECK(SlicksOverCap(Tune::kMaxSlicks, 2) == 2);
        CHECK(Tune::kMaxSlicks < 256);                          // the registry's cap (RB-57)
    }

    void TestLadder()
    {
        CHECK(HeroicAtLeastNormal());
        CHECK(NormalWorstFromOneFailure() < 100.f);
        CHECK(Near(Tune::kSparkPct.heroic, 60.f) && Near(Tune::kFlashPct.heroic, 8.f));
        CHECK(Near(Tune::kBurnPct.heroic, 20.f) && Tune::kBurnMs.heroic == 20000);
        CHECK(Near(Tune::kBelchPct.heroic, 50.f) && Near(Tune::kHeartburnPct.heroic, 5.f));
    }

    void TestTags()
    {
        // Drill rows 1 and 2 (G1: kRfkTagRg* 750-757, 760-762); 758 is D1's own (the tank park, no drill row).
        CHECK(TAG_POUR == 750 && TAG_BURN == 751 && TAG_SPARK_HOLD == 752 && TAG_SPARK_KICK == 753);
        CHECK(TAG_SPREAD == 754 && TAG_LIGHT == 755 && TAG_CHAIN == 756 && TAG_CHAIN_BELCH == 757);
        CHECK(TAG_PARK == 758);
        CHECK(TAG_BELCH == 760 && TAG_BELCH_CROSS == 761 && TAG_BELCH_SLICK == 762);
        std::size_t live = 0;
        for (DrillTag const& d : RazorfenKraulRoogug::kDrillTags)
        {
            CHECK(d.tag >= 750 && d.tag < 770);
            if (d.live)
                ++live;
        }
        CHECK(RazorfenKraulRoogug::kDrillTags.size() == 11 && live == 7);
    }

    void TestSourcePins()
    {
        std::string const s = Script();
        CHECK(!s.empty());
        // S0's rule: NoAssist before UpdateVictim in UpdateAI.
        std::size_t const update = s.find("void UpdateAI(");
        CHECK(update != std::string::npos);
        std::size_t const noAssist = s.find("RazorfenKraulRework::NoAssist(me)", update);
        std::size_t const victim = s.find("UpdateVictim()", update);
        CHECK(noAssist != std::string::npos && victim != std::string::npos && noAssist < victim);
        // The kit's latch and puddles, never a local latch.
        CHECK(Count(s, "DungeonKit::BarLatch") >= 1 && Count(s, "DungeonKit::PuddleField") >= 1);
        CHECK(Count(s, "bar-lost") == 0 && Count(s, "bar-locked") == 0);
        CHECK(Count(s, "IsSchoolLocked(") == 0 && Count(s, "BarLost(") == 0);
        // One kickable cast in the descriptor (Spark), its priority switched per cast on heroic (F17).
        CHECK(Count(s, "d.interrupts.emplace_back(") == 1);
        CHECK(Count(s, "Mechanic::EditDescriptor(") >= 1 && Count(s, "SparkKickPriority(") >= 1);
        // s7 #9 A: no AvoidTag; the heroic Belch drops clear of the live slicks (G1 row 2: drop=avoid,clear).
        CHECK(Count(s, "AvoidTag") == 0);
        CHECK(Count(s, ".Avoid(") >= 1 && Count(s, ".ClearLine()") >= 1);
        // Every exit cleans up.
        CHECK(Count(s, "Cleanup(") >= 4);
        CHECK(Count(s, "_bars.Reset(") >= 1 && Count(s, "_slicks.Clear(") >= 1);
    }
}

int main()
{
    TestSliceSlotHealth();
    TestSpecNumbers();
    TestBeats();
    TestBoltFits();
    TestChain();
    TestKickSwitch();
    TestFlashAndCap();
    TestLadder();
    TestTags();
    TestSourcePins();
    return Report("razorfen_kraul_roogug_test");
}

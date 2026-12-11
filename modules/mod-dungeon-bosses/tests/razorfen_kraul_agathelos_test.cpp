// Host tests for AgathelosLogic.h (Razorfen Kraul D6, Agathelos the Raging): the slice, the slot and the health (S0's
// stub checks), the tags against drill row 7, the Build spec's numbers, the Rage bar (gain, spend, fill, the Rampage
// ladder, Seething), the rule 90 sums (a whole fight's Rage, perfect and lazy, normal and heroic), one Gore and one
// Tusk Sweep resolve (the split, the marks, double while marked, the heroic stacks, the tank never marked by his own
// Sweep, when Rage is spent), the Gore ring inside the hall from his stop, the Sweep's spot, the beats (and heroic
// together from 50%), the rule 18 numbers, and source pins on boss_agathelos_the_raging_rework.cpp (the kit's latch,
// LaneCharge, Walker and CleanSpot, no local latch, every exit cleans up, the tags, the bots' order and facing, the
// walk's two reports).
#include "../src/RazorfenKraul/AgathelosLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace RazorfenKraulRework;
using namespace RazorfenKraulAgathelos;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path ModuleDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path();
    }

    std::string Script()
    {
        return ReadFile(ModuleDir() / "src" / "RazorfenKraul" / "boss_agathelos_the_raging_rework.cpp");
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

    void TestSliceSlotHealth()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == kSpellsAgathelos.first);
        CHECK(kSpellSlice.last == kSpellsAgathelos.last);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_AT_SEETHING == 220670 && SPELL_AT_KNOCKDOWN == 220683);
        CHECK(kSlot == BOSS_AGATHELOS);
        double const built = std::ceil(double(kBaseHealthWarrior27) * double(HealthModifier::kAgathelos));
        CHECK(std::fabs(built - double(Health::kAgathelos.normal)) <= 5.0);
        // s3.6 (x2.0 on 35,000); heroic 480,000 cut 30% to 336,000 (user rule 20 ruling R3, HANDOFF s10)
        CHECK(Health::kAgathelos.normal == 70000 && Health::kAgathelos.heroic == 336000);
        CHECK(MarkSpell(false) == SPELL_AT_LEFT_FOR_DEAD && MarkSpell(true) == SPELL_AT_LEFT_FOR_DEAD_H);
    }

    void TestTags()
    {
        // drill row 7 (G1: kRfkTagAtGore 810, kRfkTagAtSweep 811, kRfkTagAtGoreH 812, kRfkTagAtSweepH 813)
        CHECK(TAG_AT_GORE == 810 && TAG_AT_SWEEP == 811 && TAG_AT_GORE_H == 812 && TAG_AT_SWEEP_H == 813);
        CHECK(GoreTag(false) == 810 && GoreTag(true) == 812 && SweepTag(false) == 811 && SweepTag(true) == 813);
        CHECK(kAtTagFirst == 810 && kAtTagLast == 819);
        for (std::uint32_t tag : { std::uint32_t(TAG_AT_GORE), std::uint32_t(TAG_AT_SWEEP),
            std::uint32_t(TAG_AT_GORE_H), std::uint32_t(TAG_AT_SWEEP_H), std::uint32_t(TAG_AT_GORE_BAR),
            std::uint32_t(TAG_AT_SWEEP_BAR), std::uint32_t(TAG_AT_SWEEP_SPOT) })
            CHECK(tag >= kAtTagFirst && tag <= kAtTagLast && kDrillTagBlock.Contains(tag));
        // the same numbers in BM's drill (read when the BM tree sits beside this module)
        std::filesystem::path const drill =
            ModuleDir().parent_path() / "mod-boss-mechanics" / "src" / "MechanicDrill.h";
        if (std::filesystem::exists(drill))
        {
            std::string const d = ReadFile(drill);
            CHECK(Count(d, "kRfkTagAtGore = 810;") == 1 && Count(d, "kRfkTagAtSweep = 811;") == 1);
            CHECK(Count(d, "kRfkTagAtGoreH = 812;") == 1 && Count(d, "kRfkTagAtSweepH = 813;") == 1);
        }
        CHECK(kTextCount == 4 && EMOTE_AT_FRENZY == 0 && EMOTE_AT_RAMPAGE == 3);
    }

    void TestNumbers()
    {
        using namespace Tune;
        CHECK(kRageMax == 100 && kRagePerSec == 4 && kRageEnragedPerSec == 8 && kRageSpent == 30);
        CHECK(Near(kEnrageBelowPct, 25.f));
        CHECK(Near(kRampageBasePct(false), 30.f) && Near(kRampageBasePct(true), 40.f));
        CHECK(Near(kRampageStepPct(false), 10.f) && Near(kRampageStepPct(true), 20.f));
        CHECK(Near(kRampageCapNormalPct, 50.f));
        CHECK(kRampageHasteMs == 10000 && kRampageHastePct == 50);
        CHECK(kSeethingEveryMs == 3000 && kSeethingBandRage == 20);
        CHECK(Near(kSeethingPerBandPct(false), 1.f) && Near(kSeethingPerBandPct(true), 2.f));
        CHECK(kGoreFirstMs == 8000 && kGoreEveryMs == 20000 && kGoreWarnMs == 3000);
        CHECK(Near(kGoreRadiusYd, 4.f) && Near(kGoreMinYd, 10.f) && Near(kGoreMaxYd, 15.f));
        CHECK(Near(kGorePct(false), 40.f) && Near(kGorePct(true), 60.f));
        CHECK(Near(kBleedPctPerSec, 3.f) && kBleedMs == 6000 && kBleedTickMs == 1000);
        CHECK(kSweepFirstMs == 18000 && kSweepEveryMs == 20000 && kSweepWarnMs == 2500 && kSweepSeats == 2);
        CHECK(Near(kSweepTotalPct(false), 60.f) && Near(kSweepTotalPct(true), 120.f));
        CHECK(Near(kTogetherBelowPct, 50.f));
        CHECK(kMarkMs == 25000 && kKnockdownMs == 2000 && Near(kMarkedMultiplier, 2.f) && Near(kPerStackPct, 50.f));
        CHECK(kHealthBandPct == 10);
        // the lunge reaches past the farthest ring's far rim
        CHECK(kLungeRayYd > kGoreMaxYd + kLungeOverrunYd);
    }

    void TestRage()
    {
        CHECK(RagePerSec(false) == 4 && RagePerSec(true) == 8);
        CHECK(!Enraged(25.f) && Enraged(24.9f));
        // normal: 30, 40, 50, then 50 (cap); a taken attack resets the streak
        CHECK(Near(RampagePct(false, 0, 0), 30.f) && Near(RampagePct(false, 1, 1), 40.f));
        CHECK(Near(RampagePct(false, 2, 2), 50.f) && Near(RampagePct(false, 7, 7), 50.f));
        // heroic: 40, 60, 80, 100 ... no cap, no reset (the streak is not read)
        CHECK(Near(RampagePct(true, 0, 0), 40.f) && Near(RampagePct(true, 0, 3), 100.f));
        CHECK(Near(RampagePct(true, 0, 5), 140.f));
        // Seething: 1% per full 20 Rage
        CHECK(Near(SeethingPct(false, 0), 0.f) && Near(SeethingPct(false, 19), 0.f));
        CHECK(Near(SeethingPct(false, 20), 1.f));
        CHECK(Near(SeethingPct(false, 99), 4.f) && Near(SeethingPct(false, 100), 5.f));
        CHECK(Near(SeethingPct(true, 60), 6.f) && Near(SeethingPct(true, 250), 10.f));

        RageClock r;
        int seconds = 0;
        while (!r.Gain(false))
            ++seconds;
        CHECK(seconds + 1 == 25 && r.Value() == 0);             // 100 / 4
        CHECK(Near(r.Rampage(false), 30.f) && r.Streak() == 1 && r.Rampages() == 1);
        CHECK(Near(r.Rampage(false), 40.f) && r.Streak() == 2);
        r.Set(50);
        r.Spend();
        CHECK(r.Value() == 20 && r.Streak() == 0 && r.Rampages() == 2);
        CHECK(Near(r.Rampage(false), 30.f));
        r.Set(10);
        r.Spend();
        CHECK(r.Value() == 0);                                  // never below 0
        r.Set(500);
        CHECK(r.Value() == 100);
        r.Reset();
        CHECK(r.Value() == 0 && r.Streak() == 0 && r.Rampages() == 0);
        seconds = 0;
        while (!r.Gain(true))
            ++seconds;
        CHECK(seconds + 1 == 13);                               // 100 / 8, rounded up
    }

    // Rule 90: a whole fight's Rage, second by second. The attacks resolve at their bar's end: Gores 8 + 20k + 3 s,
    // Sweeps 18 + 20k + 2.5 s (taken as 21 + 20k); heroic from `togetherAt` the Sweep rides the Gore.
    struct Fight
    {
        std::vector<std::uint32_t> at;
        std::vector<float> pct;
    };

    Fight Simulate(bool heroic, std::uint32_t fightS, std::uint32_t enrageAtS, bool takeAll,
        std::uint32_t togetherAtS = 100000)
    {
        Fight f;
        RageClock r;
        for (std::uint32_t t = 1; t <= fightS; ++t)
        {
            if (r.Gain(t >= enrageAtS))
            {
                f.at.push_back(t);
                f.pct.push_back(r.Rampage(heroic));
            }
            bool const gore = t >= 11 && (t - 11) % 20 == 0;
            bool const sweep = t >= togetherAtS ? gore : (t >= 21 && (t - 21) % 20 == 0);
            if (takeAll)
                for (int i = 0; i < int(gore) + int(sweep); ++i)
                    r.Spend();
        }
        return f;
    }

    void TestRule90()
    {
        // Normal at the spec's 90 s (enrage near 68 s), every attack taken: two Rampages, both at 30%. The bar peaks
        // 40 above its trough between attacks, so the first comes near 70 s (the spec says "near 90").
        Fight const perfect = Simulate(false, 90, 68, true);
        CHECK((perfect.at == std::vector<std::uint32_t>{ 69, 88 }));
        CHECK(perfect.pct.size() == 2 && Near(perfect.pct[0], 30.f) && Near(perfect.pct[1], 30.f));
        // Nothing taken: every 25 s (faster after the enrage), 30, 40, 50, 50.
        Fight const lazy = Simulate(false, 90, 68, false);
        CHECK((lazy.at == std::vector<std::uint32_t>{ 25, 50, 71, 84 }));
        CHECK(Near(lazy.pct[0], 30.f) && Near(lazy.pct[1], 40.f) && Near(lazy.pct[2], 50.f)
            && Near(lazy.pct[3], 50.f));
        // The built 70,000 at 433 group DPS and 0.90 uptime is about 180 s (enrage near 135 s): every attack taken,
        // four Rampages, each 30% (each attack between them resets the streak).
        Fight const slow = Simulate(false, 180, 135, true);
        CHECK(slow.at.size() == 4);
        for (float p : slow.pct)
            CHECK(Near(p, 30.f));
        // Heroic: the fight's length follows the body (R3: 336,000, HANDOFF s10), at 4,625 group DPS and 0.90
        // uptime; 50% at half of it, the 25% enrage at three quarters.
        std::uint32_t const heroicS = std::uint32_t(std::lround(double(Health::kAgathelos.heroic) / (4625.0 * 0.9)));
        CHECK(heroicS == 81);
        // Every attack taken at the spec's DPS: two Rampages, 40 and 60, the kill before the third.
        Fight const heroic = Simulate(true, heroicS, heroicS * 3 / 4, true, heroicS / 2);
        CHECK(heroic.pct.size() == 2 && Near(heroic.pct.back(), 60.f));
        // Heroic at the bots' half (162 s): every attack taken, the fourth Rampage (100%) still lands near 144 s,
        // about 17 s before the kill. R3 kept the Rampage as built and cut the body; the break-even is about 57% of
        // the spec's DPS (a 142 s kill). Pinned so a retune shows here; the F-1d report carries the sum.
        Fight const heroicSlow = Simulate(true, heroicS * 2, heroicS * 2 * 3 / 4, true, heroicS);
        CHECK(heroicSlow.pct.size() == 4 && heroicSlow.at[3] >= 140 && heroicSlow.at[3] <= 148
            && Near(heroicSlow.pct[3], 100.f));
        Fight const heroicBreakEven = Simulate(true, 142, 106, true, 71);
        CHECK(heroicBreakEven.pct.size() == 3 && Near(heroicBreakEven.pct.back(), 80.f));
        // Heroic, nothing taken: the fourth Rampage (100%) near 81 s, as the spec's "the fourth wipes, at about 100
        // sec" moved up by the shorter fight's earlier enrage.
        Fight const heroicLazy = Simulate(true, heroicS, heroicS * 3 / 4, false, heroicS / 2);
        CHECK(heroicLazy.at.size() >= 4 && heroicLazy.at[3] >= 78 && heroicLazy.at[3] <= 81
            && Near(heroicLazy.pct[3], 100.f));
    }

    Taker T(std::uint64_t id, bool tank = false, bool marked = false, std::uint32_t stacks = 0)
    {
        Taker t;
        t.id = id;
        t.tank = tank;
        t.marked = marked;
        t.stacks = stacks;
        return t;
    }

    float PctOf(Outcome const& o, std::uint64_t id)
    {
        for (Share const& s : o.hits)
            if (s.id == id)
                return s.pct;
        return -1.f;
    }

    bool Marked(Outcome const& o, std::uint64_t id)
    {
        for (std::uint64_t m : o.marks)
            if (m == id)
                return true;
        return false;
    }

    void TestGore()
    {
        // nobody: nothing hit, no Rage spent
        Outcome const none = GoreOutcome(false, {});
        CHECK(none.hits.empty() && none.marks.empty() && !none.spendsRage);
        // normal: 40% and marked; a marked taker 80% and no Rage
        Outcome const one = GoreOutcome(false, { T(1) });
        CHECK(Near(PctOf(one, 1), 40.f) && Marked(one, 1) && one.spendsRage);
        Outcome const marked = GoreOutcome(false, { T(1, false, true) });
        CHECK(Near(PctOf(marked, 1), 80.f) && Marked(marked, 1) && !marked.spendsRage);
        // both in it: each takes his own price; the unmarked one spends the Rage
        Outcome const two = GoreOutcome(false, { T(1, false, true), T(2) });
        CHECK(Near(PctOf(two, 1), 80.f) && Near(PctOf(two, 2), 40.f) && two.spendsRage && two.marks.size() == 2);
        // the tank may take it (and is marked: s7 #28 A)
        Outcome const tank = GoreOutcome(false, { T(9, true) });
        CHECK(Marked(tank, 9) && tank.spendsRage);
        // heroic: 60, 90, 120 by marks; always spends; the tank gains a stack from a Gore
        CHECK(Near(PctOf(GoreOutcome(true, { T(1) }), 1), 60.f));
        CHECK(Near(PctOf(GoreOutcome(true, { T(1, false, false, 1) }), 1), 90.f));
        CHECK(Near(PctOf(GoreOutcome(true, { T(1, false, false, 2) }), 1), 120.f));
        Outcome const heroicTank = GoreOutcome(true, { T(9, true, false, 3) });
        CHECK(Marked(heroicTank, 9) && heroicTank.spendsRage && Near(PctOf(heroicTank, 9), 150.f));
    }

    void TestSweep()
    {
        CHECK(SweepOutcome(false, {}).hits.empty() && !SweepOutcome(false, {}).spendsRage);
        // the tank alone: all 60%, never marked, no Rage
        Outcome const alone = SweepOutcome(false, { T(9, true) });
        CHECK(Near(PctOf(alone, 9), 60.f) && alone.marks.empty() && !alone.spendsRage);
        // the tank and one: 30% each, the partner marked, Rage spent
        Outcome const two = SweepOutcome(false, { T(9, true), T(1) });
        CHECK(Near(PctOf(two, 9), 30.f) && Near(PctOf(two, 1), 30.f) && Marked(two, 1) && !Marked(two, 9));
        CHECK(two.spendsRage);
        // three: 20% each
        Outcome const three = SweepOutcome(false, { T(9, true), T(1), T(2) });
        CHECK(Near(PctOf(three, 1), 20.f) && Near(PctOf(three, 9), 20.f) && three.marks.size() == 2);
        // a marked partner: double, and alone with the tank he spends no Rage
        Outcome const markedPartner = SweepOutcome(false, { T(9, true), T(1, false, true) });
        CHECK(Near(PctOf(markedPartner, 1), 60.f) && Near(PctOf(markedPartner, 9), 30.f) && !markedPartner.spendsRage);
        // a tank marked by a Gore takes his Sweep share double (the spec's lazy-play line)
        Outcome const markedTank = SweepOutcome(false, { T(9, true, true), T(1) });
        CHECK(Near(PctOf(markedTank, 9), 60.f) && markedTank.spendsRage && !Marked(markedTank, 9));
        // heroic: 120% split, each share +50% per mark of its taker; the tank never marked by his own Sweep
        Outcome const h = SweepOutcome(true, { T(9, true, false, 1), T(1, false, false, 2), T(2) });
        CHECK(Near(PctOf(h, 9), 60.f) && Near(PctOf(h, 1), 80.f) && Near(PctOf(h, 2), 40.f));
        CHECK(Marked(h, 1) && Marked(h, 2) && !Marked(h, 9) && h.spendsRage);
        Outcome const hAlone = SweepOutcome(true, { T(9, true) });
        CHECK(Near(PctOf(hAlone, 9), 120.f) && !hAlone.spendsRage && hAlone.marks.empty());
    }

    void TestSpots()
    {
        Vec2 const stop = kAgathelosStop.XY();
        std::vector<Vec2> const ring = GoreRing(stop, 0.3f);
        CHECK(ring.size() == 3 * Tune::kGoreBearings);
        for (std::size_t i = 0; i < ring.size(); ++i)
        {
            float const d = DungeonKit::Distance(stop, ring[i]);
            CHECK(d >= Tune::kGoreMinYd - 0.01f && d <= Tune::kGoreMaxYd + 0.01f);
            if (i < Tune::kGoreBearings)
                CHECK(std::fabs(d - 12.5f) < 0.01f);      // the middle ring first
        }
        // from his stop (the hall center, s7 #24 A) every candidate's whole circle lies inside the hall box (NM: the
        // Gore ring is 100% floor there; the script still checks the floor)
        Arena const hall = AgathelosArena();
        std::size_t inside = 0;
        for (Vec2 const& c : ring)
        {
            bool all = hall.Contains(c, kAgathelosStop.z);
            for (Vec2 const& r : GoreRim(c))
                all = all && hall.Contains(r, kAgathelosStop.z);
            inside += all ? 1 : 0;
        }
        CHECK(inside == ring.size());
        std::vector<Vec2> const rim = GoreRim({ 0.f, 0.f });
        CHECK(rim.size() == Tune::kGoreRimPoints);
        for (Vec2 const& r : rim)
            CHECK(std::fabs(DungeonKit::Distance({ 0.f, 0.f }, r) - Tune::kGoreRadiusYd) < 0.01f);
        // the Sweep: on the tank within 10 yd, else 5 yd in front of him
        Vec2 const boss{ 0.f, 0.f };
        Vec2 const near{ 4.f, 0.f };
        Vec2 const far{ 12.f, 0.f };
        CHECK(DungeonKit::Distance(SweepCenter(boss, 0.f, &near), near) < 0.01f);
        CHECK(DungeonKit::Distance(SweepCenter(boss, 0.f, &far), { 5.f, 0.f }) < 0.01f);
        CHECK(DungeonKit::Distance(SweepCenter(boss, 0.f, nullptr), { 5.f, 0.f }) < 0.01f);
        // the circle test: radius and z band
        CHECK(InCircle({ 0.f, 0.f }, 64.f, 4.f, 5.f, { 3.9f, 0.f }, 64.5f));
        CHECK(!InCircle({ 0.f, 0.f }, 64.f, 4.f, 5.f, { 4.1f, 0.f }, 64.f));
        CHECK(!InCircle({ 0.f, 0.f }, 64.f, 4.f, 5.f, { 1.f, 0.f }, 70.f));
    }

    void TestBeats()
    {
        // the spec's 90 s timeline (S:841): Gore 8, 28, 48, 68, 88; Sweep 18, 38, 58, 78
        std::vector<std::uint64_t> gores;
        for (std::uint64_t due = Tune::kGoreFirstMs; due < 90000; due = NextBeat(due, due, Tune::kGoreEveryMs))
            gores.push_back(due);
        CHECK((gores == std::vector<std::uint64_t>{ 8000, 28000, 48000, 68000, 88000 }));
        std::vector<std::uint64_t> sweeps;
        for (std::uint64_t due = Tune::kSweepFirstMs; due < 90000; due = NextBeat(due, due, Tune::kSweepEveryMs))
            sweeps.push_back(due);
        CHECK((sweeps == std::vector<std::uint64_t>{ 18000, 38000, 58000, 78000 }));
        // a bar never overlaps the next: each ends well before the other starts
        for (std::uint64_t g : gores)
            for (std::uint64_t s : sweeps)
                CHECK(g + Tune::kGoreWarnMs + 2000 <= s || s + Tune::kSweepWarnMs + 2000 <= g);
        CHECK(NextBeat(8000, 9000, 20000) == 28000 && NextBeat(8000, 40000, 20000) == 50000);   // RB-17
        CHECK(!Together(false, 10.f) && !Together(true, 50.f) && Together(true, 49.9f));
    }

    void TestRule18()
    {
        // Normal: the spec's 35,000 at 433 group DPS and 0.90 uptime is about 90 s; the built 70,000 (x2.0, s7 #4 A)
        // about 180 s at the spec's DPS, about 90 s at twice it (the WC clears' x2.0 kills ran 56-120 s).
        double const spec = 35000.0 / (433.0 * 0.9);
        CHECK(spec > 85.0 && spec < 95.0);
        double const built = double(Health::kAgathelos.normal) / (433.0 * 0.9);
        CHECK(built > 175.0 && built < 185.0);
        // Heroic 336,000 (R3: the spec's 480,000 less 30%) at 4,625 and 0.90: about 81 s (the spec's 115 s, S:889,
        // before the cut); the bots' half about 161 s.
        double const heroic = double(Health::kAgathelos.heroic) / (4625.0 * 0.9);
        CHECK(heroic > 78.0 && heroic < 84.0);
        CHECK(heroic * 2.0 > 158.0 && heroic * 2.0 < 165.0);
        // Nine attacks in 90 s and four non-tank players on a 25 s mark: a rotation of three covers the Gores.
        CHECK(Tune::kMarkMs < 3 * Tune::kGoreEveryMs);
    }

    void TestSourcePins()
    {
        std::string const s = Script();
        CHECK(!s.empty());
        CHECK(Count(s, "RazorfenKraulRework::NoAssist(me);") == 1);
        // rule 86: the kit's latch, polled every tick before the gate; no local latch
        CHECK(Count(s, "DungeonKit::BarLatch _bars") == 1);
        CHECK(Count(s, "_bars.Check(me)") == 1 && Count(s, "_bars.OnSpellCast(me, spell)") == 1
            && Count(s, "_bars.OnSpellFailed(me, spell)") == 1);
        CHECK(s.find("_bars.Check(me)") < s.find("if (_bars.Busy(me))"));
        CHECK(Count(s, "IsSchoolLocked(") == 0 && Count(s, "\"bar-lost\"") == 0);
        // rule 91: the lunge through the kit's LaneCharge (raycast and the no-pathfinding state there)
        CHECK(Count(s, "RazorfenKraulKit::LaneCharge _charge") == 1 && Count(s, "_charge.Plan(me, p, spec)") == 1);
        CHECK(Count(s, "_charge.Launch(me, _gore.plan, spec)") == 1 && Count(s, "_charge.Stop(me)") == 1);
        CHECK(Count(s, "_charge.MovementInform(type, id)") == 1 && Count(s, "IGNORE_PATHFINDING") == 0);
        // rule 89: one CleanSpot; rule 88: the rim checked too
        CHECK(Count(s, "RazorfenKraulKit::CleanSpot _clean") == 1 && Count(s, "GoreRim(c)") == 1);
        // the walk: the kit's Walker, the two reports, his home at the stop, the pen patrol off
        CHECK(Count(s, "RazorfenKraulKit::Walker _walker") == 1);
        CHECK(Count(s, "instance->SetData(DATA_AGATHELOS_WALK, WALK_WALKING)") == 1);
        CHECK(Count(s, "SetData(DATA_AGATHELOS_WALK, WALK_AT_STOP)") == 3);     // arrived; home; stuck (R-1-FW m-2)
        CHECK(Count(s, "spec.stuckMs = Tune::kWalkStuckMs;") == 1 && Count(s, "spec.onStuck = ") == 1);
        CHECK(Count(s, "spec.stuckMs = 0;") == 0 && Tune::kWalkStuckMs == 20000);
        // R-1-B n4: the bar latch is checked before the arena gate
        CHECK(s.find("if (auto r = _bars.Check(me))") < s.find("if (!_arena.Update(me, diff))"));
        CHECK(Count(s, "me->SetHomePosition(stop)") == 1 && Count(s, "SetDefaultMovementType(IDLE_MOTION_TYPE)") == 1);
        CHECK(Count(s, "id != kAgathelosWalkDataId") == 1);
        // RB-1: one Cleanup on reset, engage, evade and death
        CHECK(Count(s, "Cleanup();") == 4);
        // the bots: the drill row 7 tags, BM-R1's health band, the tank last on the Gore, the facing held
        CHECK(Count(s, ".Tag(GoreTag(_heroic))") == 1 && Count(s, ".Tag(SweepTag(_heroic))") == 1);
        CHECK(Count(s, "order.mostHealthBandPct = Tune::kHealthBandPct;") == 2);
        // the Gore: normal excludes the marked (drill aura=205009:0:0) and keeps them out; heroic fewest stacks first
        CHECK(Count(s, "order.auraSpell = SPELL_AT_LEFT_FOR_DEAD_H;") == 1);
        CHECK(Count(s, "who.excludeAuras.push_back(SPELL_AT_LEFT_FOR_DEAD);") == 1);
        // the Sweep: unmarked first, never excluded or kept out (the circle sits on the tank, who may carry a mark)
        CHECK(Count(s, "order.auraSpell = MarkSpell(_heroic);") == 1);
        CHECK(Count(s, "order.roleLast = BossMechanics::Role::Tank;") == 1);
        CHECK(Count(s, ".HoldTankFacing()") == 1 && Count(s, "ref.KeepOutIneligible();") == 1);
        // the Rage bar is the kit's PowerMeter
        CHECK(Count(s, "DungeonKit::PowerMeter _meter") == 1 && Count(s, "_meter.End(me)") == 1);
        // the pull line and the slot
        CHECK(Count(s, "OnBossPull(me, kKey)") == 1 && Count(s, "options.bossStateId = BOSS_AGATHELOS") == 1);
    }
}

int main()
{
    TestSliceSlotHealth();
    TestTags();
    TestNumbers();
    TestRage();
    TestRule90();
    TestGore();
    TestSweep();
    TestSpots();
    TestBeats();
    TestRule18();
    TestSourcePins();
    return Report("razorfen_kraul_agathelos_test");
}

// Host tests for KalendrisLogic.h (Dire Maul D7, Magister Kalendris): the spell ids in his slice, the tags, the timers
// and the 1.5 s floor, the shape clock, the beat rule, the numbers (Pain, Mind Blast, Mend, the doubling ceiling), the
// spread, every dispel verdict, the Shade's spot, his hall and the bots' bounds, and the rule 18 numbers.
#include "../src/DireMaul/KalendrisLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

using namespace DireMaulKalendris;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    PlayerPoint At(float x, float y, bool pain, float z = 0.f)
    {
        PlayerPoint p;
        p.p = { x, y };
        p.z = z;
        p.pain = pain;
        return p;
    }

    void TestIds()
    {
        CHECK(kSpellsKalendris.first == 217720 && kSpellsKalendris.last == 217779);
        CHECK(SPELL_SHADOWFORM == 217720 && SPELL_PAIN == 217724 && SPELL_MEND == 217728);
        CHECK(SPELL_PAIN_LOOK == kSpellsKalendris.first + kSpellsUsed - 1);
        for (std::uint32_t i = 0; i < kSpellsUsed; ++i)
            CHECK(kSpellsKalendris.Contains(kSpellsKalendris.first + i));
        CHECK(NPC_SHADE == 301670 && NPC_MAGISTER == 11487);
        CHECK(DireMaulRework::BOSS_KALENDRIS == 6);
        CHECK(kTextGroups == 6 && YELL_DEATH == 5);
        CHECK(kTagPainSpread == 528 && kTagPainRunOut == 529 && kTagPainWalk == 530 && kTagHit == 531);
        CHECK(kPhaseShadow == 1 && kPhaseMagister == 2 && kPhaseSplit == 3);
        CHECK(PhaseId(FightPhase::Split) == kPhaseSplit && PhaseId(FightPhase::Magister) == kPhaseMagister);
        CHECK(SPELL_DARK_CHANNELING == 21157 && GO_AURA_TRAP == 185579);
    }

    void TestTimers()
    {
        CHECK(Tune::kShapeMs == 25000 && Tune::kShiftCastMs == 2000);
        CHECK(Tune::kShiftCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kBlastCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kMendCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kTradeCastMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kJobWarnMs >= DireMaulRework::kWarningFloorMs);
        CHECK(Tune::kHealth.normal == 170000 && Tune::kHealth.heroic == 380000);
        CHECK(Near(Tune::kSplitPct, 75.f) && Near(Tune::kShadeYd, 25.f) && Tune::kTradeEveryMs == 25000);
        // Rule 11: the beat rule
        CHECK(NextDue(5000, 10000, 5000) == 15000);
        CHECK(NextDue(5000, 10000, 14000) == 19000);
    }

    void TestShapeClock()
    {
        ShapeClock c;
        CHECK(!c.Started() && !c.ShiftBarDue(100000) && !c.SwitchDue(100000));
        c.Start(0);
        CHECK(c.Current() == Shape::Shadow && c.Phase() == FightPhase::Shadow && c.Shifts() == 0);
        CHECK(!c.ShiftBarDue(22999) && c.ShiftBarDue(23000));
        CHECK(c.NextShape() == Shape::Magister);
        c.BarStarted();
        CHECK(!c.ShiftBarDue(24000) && !c.SwitchDue(24999) && c.SwitchDue(25000));
        CHECK(c.Switch(25000) == Shape::Magister && c.Shifts() == 1 && c.Phase() == FightPhase::Magister);
        CHECK(c.ShiftBarAt() == 48000 && c.EndsAt() == 50000 && !c.BarIsStarted());
        // MK6: three Mends at 3.5 / 11.5 / 19.5 s each end by the shift bar, the third with kBeatSlackMs to spare
        CHECK(Tune::kMendFirstMs == 3500 && Tune::kBeatSlackMs == 500);
        CHECK(c.Fits(25000 + 3500, Tune::kMendCastMs) && c.Fits(25000 + 19500, Tune::kMendCastMs));
        CHECK(c.Fits(25000 + 19500 + Tune::kBeatSlackMs, Tune::kMendCastMs));
        CHECK(!c.Fits(25000 + 21000, Tune::kMendCastMs));
        CHECK(c.Fits(48000, 0) && !c.Fits(48001, 0));
        // A bar refused never stops the change (the clock rules)
        CHECK(c.SwitchDue(50000) && c.Switch(50000) == Shape::Shadow && c.Shifts() == 2);
        c.Split(60000);
        CHECK(c.IsSplit() && c.Current() == Shape::Magister && c.Phase() == FightPhase::Split);
        CHECK(!c.ShiftBarDue(1000000) && !c.SwitchDue(1000000) && c.Fits(1000000, 3000));
    }

    void TestBeats()
    {
        Beats b;
        b.EnterShadow(1000);
        CHECK(b.painDue == 6000 && b.blastDue == 13000 && b.flayDue == 3000 && b.mendDue == 0);
        b.EnterMagister(26000);
        CHECK(b.mendDue == 29500 && b.painDue == 0 && b.blastDue == 0 && b.flayDue == 0 && b.mends == 0);
        CHECK(!MendDue(b, 29499, false) && MendDue(b, 29500, false));
        b.mends = Tune::kMendPerShape;
        CHECK(!MendDue(b, 40000, false) && MendDue(b, 40000, true));    // the split's Mends have no cap
        Beats s;
        s.EnterShade(70000);
        CHECK(s.painDue == 75000 && s.flayDue == 72000 && s.tradeBarAt == 93000);
    }

    // R-1-W M1: the script's Magister-shape Mend gate (MendDue, Fits, NextDue) run on a clock that steps in uneven
    // world updates. Every step must still give three Mends a shape (the old 4 / 12 / 20 s gave two at any step
    // that missed 20 s exactly).
    std::uint32_t MendsInOneShape(std::uint32_t const* steps, std::size_t stepCount)
    {
        ShapeClock c;
        c.Start(0);
        c.Switch(Tune::kShapeMs);
        std::uint64_t now = Tune::kShapeMs;
        Beats b;
        b.EnterMagister(now);
        std::uint64_t castEnds = 0;
        for (std::size_t i = 0; now < c.ShiftBarAt(); ++i)
        {
            now += steps[i % stepCount];
            if (MendDue(b, now, false) && c.Fits(now, Tune::kMendCastMs) && now >= castEnds)
            {
                ++b.mends;
                castEnds = now + Tune::kMendCastMs;
                b.mendDue = NextDue(b.mendDue, Tune::kMendEveryMs, now);
            }
        }
        return b.mends;
    }

    void TestMendJitter()
    {
        std::uint32_t const exact[] = { 500 };
        std::uint32_t const fifty[] = { 50 };
        std::uint32_t const jittered[] = { 37, 61, 49, 113, 52, 44, 71, 33, 250, 58 };
        std::uint32_t const slow[] = { 400 };
        std::uint32_t const odd[] = { 333, 17, 149 };
        CHECK(MendsInOneShape(exact, 1) == Tune::kMendPerShape);
        CHECK(MendsInOneShape(fifty, 1) == Tune::kMendPerShape);
        CHECK(MendsInOneShape(jittered, 10) == Tune::kMendPerShape);
        CHECK(MendsInOneShape(slow, 1) == Tune::kMendPerShape);
        CHECK(MendsInOneShape(odd, 3) == Tune::kMendPerShape);
    }

    void TestNumbers()
    {
        CHECK(Near(PainTickPct(false), 6.f) && Near(PainTickPct(true), 8.f) && Near(PainTickPct(true, 4), 32.f));
        CHECK(Near(BlastPct(false, 0), 30.f) && Near(BlastPct(false, 3), 75.f));
        CHECK(Near(BlastPct(true, 0), 40.f) && Near(BlastPct(true, 2), 80.f));
        CHECK(Near(MendPct(false, 0), 4.f) && Near(MendPct(false, 3), 10.f) && Near(MendPct(true, 2), 10.f));
        CHECK(Near(Tune::kFlayPctPerSec(false), 15.f) && Near(Tune::kFlayPctPerSec(true), 20.f));
        CHECK(Double(1).stacks == 2 && !Double(1).ceilingHit);
        CHECK(Double(0).stacks == 2);
        CHECK(Double(32).stacks == 64 && !Double(32).ceilingHit);
        CHECK(Double(64).stacks == 128 && Double(64).ceilingHit);
        CHECK(Double(128).stacks == 128 && Double(128).ceilingHit);
        CHECK(Tune::kPainStackCeiling * 2 > 255);
    }

    void TestSpread()
    {
        // 0 and 1 carry; 2 is 6 yd from 0; 3 is 9 yd from 1 (12 yd heroic reach only)
        std::vector<PlayerPoint> pts{ At(0.f, 0.f, true), At(5.f, 0.f, true), At(6.f, 0.f, false),
            At(14.f, 0.f, false) };
        auto normal = SpreadCopies(pts, Tune::kSpreadYd(false));
        CHECK(normal.size() == 1 && normal[0].first == 0 && normal[0].second == 2);
        auto heroic = SpreadCopies(pts, Tune::kSpreadYd(true));
        CHECK(heroic.size() == 2 && heroic[1].first == 1 && heroic[1].second == 3);
        // a player gains one copy a spread
        std::vector<PlayerPoint> one{ At(0.f, 0.f, true), At(2.f, 0.f, true), At(1.f, 0.f, false) };
        CHECK(SpreadCopies(one, 8.f).size() == 1);
        // height: a player 6 yd up is out of reach
        std::vector<PlayerPoint> up{ At(0.f, 0.f, true), At(1.f, 0.f, false, 6.f) };
        CHECK(SpreadCopies(up, 8.f).empty());
        // everyone carries: nothing
        std::vector<PlayerPoint> all{ At(0.f, 0.f, true), At(1.f, 0.f, true) };
        CHECK(SpreadCopies(all, 8.f).empty());
    }

    void TestDispel()
    {
        // the carrier (0, its pain already false), a free player 10 yd away, another 20 yd away
        std::vector<PlayerPoint> pts{ At(0.f, 0.f, false), At(10.f, 0.f, false), At(20.f, 0.f, false) };
        DispelVerdict v = Dispel(false, FightPhase::Shadow, 30.f, pts, 0);
        CHECK(v.kind == DispelKind::Jump && v.to && *v.to == 1);
        v = Dispel(false, FightPhase::Magister, 30.f, pts, 0);
        CHECK(v.kind == DispelKind::Jump && *v.to == 1);
        // nobody free within 15 yd: it ends
        std::vector<PlayerPoint> spaced{ At(0.f, 0.f, false), At(10.f, 0.f, true), At(20.f, 0.f, false) };
        v = Dispel(false, FightPhase::Shadow, 30.f, spaced, 0);
        CHECK(v.kind == DispelKind::End && !v.to);
        v = Dispel(true, FightPhase::Magister, 30.f, spaced, 0);
        CHECK(v.kind == DispelKind::End);
        // heroic Shadowform: jumps and doubles at any range
        v = Dispel(true, FightPhase::Shadow, 30.f, spaced, 0);
        CHECK(v.kind == DispelKind::JumpDouble && *v.to == 2);
        // heroic Shadowform, nobody free: back on the carrier, doubled
        std::vector<PlayerPoint> full{ At(0.f, 0.f, false), At(10.f, 0.f, true) };
        v = Dispel(true, FightPhase::Shadow, 30.f, full, 0);
        CHECK(v.kind == DispelKind::BackDouble && !v.to);
        // heroic split: ends within 10 yd of the Magister, else jumps and doubles
        v = Dispel(true, FightPhase::Split, 9.f, pts, 0);
        CHECK(v.kind == DispelKind::End);
        v = Dispel(true, FightPhase::Split, 10.f, pts, 0);
        CHECK(v.kind == DispelKind::End);
        v = Dispel(true, FightPhase::Split, 10.5f, pts, 0);
        CHECK(v.kind == DispelKind::JumpDouble && *v.to == 1);
        v = Dispel(true, FightPhase::Split, 40.f, full, 0);
        CHECK(v.kind == DispelKind::BackDouble);
        CHECK(std::string_view(DispelKindName(DispelKind::BackDouble)) == "back-double");
    }

    void TestRoom()
    {
        Arena const hall = KalendrisArena();
        Arena const bots = KalendrisBotArena();
        CHECK(hall.Contains(kSpawn.XY(), kSpawn.z));
        CHECK(bots.Contains(kSpawn.XY(), kSpawn.z));
        CHECK(hall.Contains({ 80.f, 492.f }, kFloorZ) && !hall.Contains({ 0.f, 492.f }, kFloorZ));
        CHECK(!hall.Contains({ 0.f, 540.f }, 5.f) && !hall.Contains({ -70.f, 540.f }, kFloorZ));
        CHECK(!bots.Contains({ 0.f, 577.5f }, kFloorZ) && hall.Contains({ 0.f, 577.5f }, kFloorZ));
        for (Vec2 const hole : kStatueHoles)
            CHECK(hall.Contains(hole, kFloorZ) && !ShadeSpotClear(hole));

        std::vector<float> const bearings = ShadeBearingsDeg();
        CHECK(bearings.size() == 24 && Near(bearings[0], 270.f) && Near(bearings[1], 285.f)
            && Near(bearings[2], 255.f) && Near(bearings.back(), 90.f));
        Vec2 const due = AtBearing({ 0.f, 0.f }, 270.f, 25.f);
        CHECK(Near(due.x, 0.f, 0.001f) && Near(due.y, -25.f, 0.001f));
        std::optional<Vec2> const spot = ShadeSpot(kSpawn.XY());
        CHECK(spot && Near(spot->x, 33.14f, 0.01f) && Near(spot->y, 550.552f, 0.01f));
        CHECK(spot && Near(DungeonKit::Distance(*spot, kSpawn.XY()), Tune::kShadeYd, 0.01f));
        // the engine refuses 270: the next one (285)
        std::optional<Vec2> const next = ShadeSpot(kSpawn.XY(), [](Vec2 s) { return s.x > 34.f; });
        CHECK(next && Near(DungeonKit::Distance(*next, kSpawn.XY()), 25.f, 0.01f) && next->x > 34.f);
        // nowhere: nullopt (the engine's fallback)
        CHECK(!ShadeSpot(kSpawn.XY(), [](Vec2) { return false; }));
        // a Magister in the far corner still finds a spot inside the bounds
        std::optional<Vec2> const corner = ShadeSpot({ 80.f, 495.f });
        CHECK(corner && ShadeSpotClear(*corner));
    }

    // Rule 18 (SP "Tuning starting points"): the spec's group DPS 2,900 / 4,625; the bots bring about half.
    void TestRule18()
    {
        float const normal = NormalSeconds(2900.f);
        float const heroic = HeroicSeconds(4625.f);
        CHECK(normal > 80.f && normal < 83.f);              // ~81 s
        CHECK(heroic > 96.f && heroic < 98.f);              // ~97 s
        CHECK(NormalSeconds(1450.f) > 160.f && NormalSeconds(1450.f) < 166.f);      // the bots: ~163 s
        CHECK(HeroicSeconds(2312.5f) > 192.f && HeroicSeconds(2312.5f) < 197.f);    // ~195 s
        // three Mends landed at two Pains add ~24%
        float const mended = NormalSeconds(2900.f, 3, 2);
        CHECK(Near(mended / normal, 1.24f, 0.001f));
    }
}

int main()
{
    TestIds();
    TestTimers();
    TestShapeClock();
    TestBeats();
    TestMendJitter();
    TestNumbers();
    TestSpread();
    TestDispel();
    TestRoom();
    TestRule18();
    return Report("dire_maul_kalendris_test");
}

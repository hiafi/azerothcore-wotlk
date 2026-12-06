// Host tests for JindoLogic.h (Zul'Gurub D9, Jin'do the Hexxer): ids against ZulGurubRework.h, the program and rule
// 30's beat tables, counts at 10 / 20 / 30 / 40, the burn and its ceiling, the Brain Wash clock (the spec's "2, then 5,
// 9 and 14" and "everyone by 6:20 / 5:45"), the growth caps (rule 26), the picks (tanks and carriers last, no tank
// volunteers, heroic carriers always volunteer), the ward shuffle and the plateau's geometry (NM 9, section 7 #21 A).
#include "../src/ZulGurub/JindoLogic.h"
#include "check.h"
#include <cstdint>
#include <cstring>
#include <set>
#include <vector>

using namespace ZulGurubRework;
using namespace ZgJindo;

namespace
{
    // A small deterministic generator for the shuffle draws.
    struct Lcg
    {
        std::uint32_t state = 1;
        float operator()()
        {
            state = state * 1664525u + 1013904223u;
            return float(state >> 8) / float(1u << 24);
        }
    };

    Candidate Cand(std::uint64_t key, bool tank = false, bool carrier = false, bool frog = false)
    {
        Candidate c;
        c.key = key;
        c.tank = tank;
        c.carrier = carrier;
        c.frog = frog;
        return c;
    }

    bool Has(std::vector<std::uint64_t> const& v, std::uint64_t key)
    {
        for (std::uint64_t k : v)
            if (k == key)
                return true;
        return false;
    }

    void TestIds()
    {
        CHECK(kSlot == DATA_JINDO);
        CHECK(kEntry == 11380u);
        CHECK(std::strcmp(kKey, kBossKeys[kSlot]) == 0);
        CHECK(kWave == kSlotWave[kSlot]);
        CHECK(kSpellSlice.first == 216120u && kSpellSlice.last == 216189u);
        CHECK(kSpellSlice.Contains(SPELL_DELUSIONS));
        CHECK(kSpellSlice.Contains(kSpellSlice.first + kSpellCount - 1));
        CHECK(SPELL_TOTEM_LOOK == kSpellSlice.first + kSpellCount - 1);
        CHECK(kCreatureRange.first == 301481u && kCreatureRange.last == 301490u);
        CHECK(NPC_SHADE == 301481u && NPC_PIT_STALKER == kCreatureRange.first + kCreatureCount - 1);
        CHECK(kCreatureRange.Contains(NPC_PIT_STALKER));
        CHECK(!kCreaturesFramework.Contains(kCreatureRange.first));
        // The item sits in the hand-picked part of the `item` block, never in the minted range (71000+).
        CHECK(kItemDelusions >= 70000u && kItemDelusions < 71000u);
        // Texts: the stock groups 0 and 1 stay; the new groups follow them.
        CHECK(TEXT_GRATS == 0 && kFirstNewText == 2 && kLastText == TEXT_WARDS_HEROIC);
        // Tags: inside the Jin'do block of ZulGurubDrillTags.h (370-389), tag = 370 + JD - 1.
        for (std::uint32_t t : { TAG_SHADE_SPOT, TAG_WARD_BURST, TAG_RETURN, TAG_VANISH_SPOT, TAG_WHAMMY })
            CHECK(t > kFirstTag && t <= kLastTag);
        CHECK(TAG_SHADE_SPOT == kFirstTag + 2 - 1 && TAG_WARD_BURST == kFirstTag + 3 - 1);
        CHECK(TAG_RETURN == kFirstTag + 5 - 1 && TAG_VANISH_SPOT == kFirstTag + 6 - 1);
        CHECK(TAG_WHAMMY == kFirstTag + 7 - 1);
        CHECK(kMistressPath == kMistressGuid * 10);
        CHECK(kStockTrollLastGuid - kStockTrollFirstGuid + 1 == 10);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealthPerPlayer == 310000u);
        CHECK(Tune::kHeroicHealthPerPlayer == 375000u);
        CHECK(DungeonKit::RaidCount::HealthFor(20, Tune::kHealthPerPlayer) == 6200000u);
        CHECK(DungeonKit::RaidCount::HealthFor(20, Tune::kHeroicHealthPerPlayer) == 7500000u);
        CHECK(DungeonKit::RaidCount::HealthFor(40, Tune::kHeroicHealthPerPlayer) == 15000000u);
        CHECK(Tune::kHeroicHealthPerPlayer >= Tune::kHealthPerPlayer);         // ruling 51
    }

    void TestProgram()
    {
        // In order, inside the 60 s program; the Hex at 50 comes before the finale.
        for (std::size_t i = 1; i < kProgram.size(); ++i)
            CHECK(kProgram[i - 1].atMs <= kProgram[i].atMs);
        CHECK(kProgram.back().atMs < Tune::kProgramMs);
        CHECK(kProgram[6].beat == Beat::Hex && kProgram[7].beat == Beat::Finale);
        CHECK(kProgram[6].atMs == kProgram[7].atMs);

        std::vector<Beat> const normal = BeatsIn(0, Tune::kProgramMs, false);
        std::vector<Beat> const heroic = BeatsIn(0, Tune::kProgramMs, true);
        CHECK(normal.size() == 9);
        CHECK(heroic.size() == 10);
        std::uint32_t hexes = 0;
        for (Beat b : normal)
            hexes += b == Beat::Hex ? 1 : 0;
        CHECK(hexes == 3);

        // The spec's program: Shades at 5, Hex at 10, wards at 20, Hex at 30, volunteers at 35, Hex and the finale at
        // 50.
        CHECK(BeatsIn(4999, 5000, false).size() == 1 && BeatsIn(4999, 5000, false)[0] == Beat::Shades);
        CHECK(BeatsIn(9999, 10000, false)[0] == Beat::Hex);
        CHECK(BeatsIn(19999, 20000, false)[0] == Beat::Wards);
        CHECK(BeatsIn(24999, 25000, false).empty());
        CHECK(BeatsIn(24999, 25000, true)[0] == Beat::Shuffle);
        CHECK(BeatsIn(29999, 30000, false)[0] == Beat::Hex);
        CHECK(BeatsIn(34999, 35000, false)[0] == Beat::Volunteers);
        CHECK(BeatsIn(49999, 50000, false).size() == 2);

        // JD7: three volleys 2 s apart from 50 s, each landing 2 s later: the last lands by 56 s, inside the vanish
        // (he is back at 60 either way).
        std::uint32_t const lastLands = Tune::kFinaleAtMs + (Tune::kVolleys - 1) * Tune::kVolleyGapMs
            + Tune::kWhammyWarnMs;
        CHECK(lastLands == 56000);
        CHECK(lastLands <= Tune::kFinaleAtMs + Tune::kVanishMs);
        CHECK(Tune::kFinaleAtMs + Tune::kVanishMs == Tune::kProgramMs);

        // Rule 30: no beat but the finale's Hex falls inside the vanish window (50-60), and the volunteers (35) and
        // the shuffle (25) meet no other beat within 3 s.
        CHECK(BeatsIn(Tune::kFinaleAtMs, Tune::kProgramMs - 1, true).size() == 2);   // the two later volleys
        CHECK(BeatsIn(Tune::kVolunteersAtMs, Tune::kVolunteersAtMs + 3000, true).empty());
        CHECK(BeatsIn(22000, 28000, true).size() == 1);

        // The clock.
        CHECK(ClockAt(0).program == 0 && ClockAt(0).ms == 0);
        CHECK(ClockAt(59999).program == 0 && ClockAt(60000).program == 1 && ClockAt(60000).ms == 0);
        CHECK(ClockAt(300000).program == 5 && ClockAt(300000).ms == 0);
    }

    void TestCounts()
    {
        std::uint32_t const sizes[4] = { 10, 20, 30, 40 };
        std::uint32_t const carriers[4] = { 1, 1, 2, 2 };
        std::uint32_t const shades[4] = { 1, 2, 3, 4 };
        std::uint32_t const shadesH[4] = { 2, 4, 6, 8 };
        std::uint32_t const volunteers[4] = { 2, 4, 6, 8 };
        std::uint32_t const whammies[4] = { 3, 7, 10, 13 };
        std::uint32_t const whammiesH[4] = { 5, 10, 15, 20 };
        std::uint32_t const frogsH[4] = { 1, 2, 3, 4 };
        for (int i = 0; i < 4; ++i)
        {
            std::uint32_t const n = sizes[i];
            CHECK(CarrierCount(n) == carriers[i]);
            CHECK(ShadeCount(n, false) == shades[i]);
            CHECK(ShadeCount(n, true) == shadesH[i]);
            CHECK(VolunteerCount(n) == volunteers[i]);
            CHECK(WhammyCount(n, false) == whammies[i]);
            CHECK(WhammyCount(n, true) == whammiesH[i]);
            CHECK(HexExtraCount(n, false) == 0);
            CHECK(HexExtraCount(n, true) == frogsH[i]);
        }
        // The count is clamped 10..40 (5 reads as 10, 45 as 40).
        CHECK(VolunteerCount(5) == 2 && VolunteerCount(45) == 8);
        CHECK(WardCount(false) == 5 && WardCount(true) == 9);           // flat
        CHECK(WhammyPct(false) == 40.f && WhammyPct(true) == 60.f);
        CHECK(WardBurstPct(false) == 30.f && WardBurstPct(true) == 60.f);
        CHECK(WardHealPct(false) == 1 && WardHealPct(true) == 2);
        CHECK(RitualPct(false) == 4.f && RitualPct(true) == 6.f);
        CHECK(Tune::kShadowShockPct == 15.f && Tune::kShadeHealth == 15000u && Tune::kWardHealth == 20000u);
        CHECK(Tune::kTrollHealth == 8000u);
    }

    void TestBurn()
    {
        // Normal: 3% then 4%, 5% ... ; 10 s held is the spec's 75%; the ceiling holds at 12% a second after that.
        CHECK(BurnPct(false, 0) == 0);
        CHECK(BurnPct(false, 1) == 3 && BurnPct(false, 2) == 4 && BurnPct(false, 3) == 5);
        CHECK(BurnTotalPct(false, 10) == 75);
        CHECK(BurnPct(false, 10) == Tune::kBurnCapPct);
        CHECK(BurnPct(false, 11) == Tune::kBurnCapPct && BurnPct(false, 100) == Tune::kBurnCapPct);
        // Heroic: 2% more each second, no ceiling (a 100% guard): 3, 5, 7 ...; a carrier holding 9 s takes 99%.
        CHECK(BurnPct(true, 1) == 3 && BurnPct(true, 2) == 5 && BurnPct(true, 3) == 7);
        CHECK(BurnTotalPct(true, 9) == 99);
        CHECK(BurnTotalPct(true, 10) == 120);
        CHECK(BurnPct(true, 49) == 99 && BurnPct(true, 51) == 100 && BurnPct(true, 1000) == 100);
        // The bots' pass rule fires before the spec's 8 s hold reaches the burn's worst: 8 s is 52% (normal).
        CHECK(BurnTotalPct(false, Tune::kBotPassAfterMs / 1000) == 52);
    }

    void TestBrainWash()
    {
        // From 5:00 every 20 s (heroic 15 s).
        CHECK(BrainWashAt(0, false) == 300000 && BrainWashAt(1, false) == 320000 && BrainWashAt(4, false) == 380000);
        CHECK(BrainWashAt(0, true) == 300000 && BrainWashAt(3, true) == 345000);
        // At 20: 2, then 5, 9, 14 and everyone (20) by the fifth totem at 6:20.
        std::uint32_t const totals[5] = { 2, 5, 9, 14, 20 };
        for (std::uint32_t i = 0; i < 5; ++i)
            CHECK(BrainWashTotal(20, false, i, 20) == totals[i]);
        CHECK(BrainWashAllAt(20, false, 20) == 4);
        CHECK(BrainWashAt(BrainWashAllAt(20, false, 20), false) == 380000);     // 6:20
        // Heroic at 20: 4, then 9, 15 and everyone by 5:45.
        std::uint32_t const totalsH[4] = { 4, 9, 15, 20 };
        for (std::uint32_t i = 0; i < 4; ++i)
            CHECK(BrainWashTotal(20, true, i, 20) == totalsH[i]);
        CHECK(BrainWashAllAt(20, true, 20) == 3);
        CHECK(BrainWashAt(BrainWashAllAt(20, true, 20), true) == 345000);       // 5:45
        // At 10 and 40.
        CHECK(BrainWashCount(10, false, 0) == 1 && BrainWashCount(40, false, 0) == 4);
        CHECK(BrainWashCount(10, true, 0) == 2 && BrainWashCount(40, true, 0) == 8);
        CHECK(BrainWashAllAt(40, false, 40) == 6);          // 4+5+6+7+8+9 = 39 by the sixth; the seventh (7:00) ends it
        // A 4:30 kill (the spec's tuning target) never sees a totem.
        CHECK(BrainWashAt(0, false) > 270000);

        // Rule 30: what each totem meets (within 2 s): normal totems fall on program ms 0, 20 and 40.
        CHECK(BrainWashMeets(0, false, 2000).empty());                         // program start (he is back)
        CHECK(BrainWashMeets(1, false, 2000).size() == 1 && BrainWashMeets(1, false, 2000)[0] == Beat::Wards);
        CHECK(BrainWashMeets(2, false, 2000).empty());                         // 40 s: between volunteers and finale
        CHECK(BrainWashMeets(1, true, 2000).empty());                          // heroic 15 s
        CHECK(BrainWashMeets(2, true, 2000).size() == 1 && BrainWashMeets(2, true, 2000)[0] == Beat::Hex);
        CHECK(BrainWashMeets(3, true, 2000).empty());                          // 45 s
    }

    void TestCaps()
    {
        // Shades: at most three programs' worth (rule 26).
        CHECK(ShadeCap(20, false) == 6 && ShadeCap(20, true) == 12);
        CHECK(ShadesToRaise(20, false, 0) == 2);
        CHECK(ShadesToRaise(20, false, 5) == 1);
        CHECK(ShadesToRaise(20, false, 6) == 0 && ShadesToRaise(20, false, 9) == 0);
        // Wards: at most two games' worth.
        CHECK(WardsToRetire(false, 0) == 0 && WardsToRetire(false, 5) == 0);
        CHECK(WardsToRetire(false, 6) == 1 && WardsToRetire(false, 10) == 5);
        CHECK(WardsToRetire(true, 9) == 0 && WardsToRetire(true, 10) == 1 && WardsToRetire(true, 18) == 9);
    }

    void TestPicks()
    {
        // Brain Wash: tanks and carriers last, in the given (random) order otherwise.
        std::vector<Candidate> c = { Cand(1, true), Cand(2), Cand(3, false, true), Cand(4), Cand(5) };
        std::vector<std::uint64_t> bw = PickBrainWash(c, 3);
        CHECK(bw.size() == 3 && bw[0] == 2 && bw[1] == 4 && bw[2] == 5);
        bw = PickBrainWash(c, 4);
        CHECK(bw.size() == 4 && bw[3] == 1);
        bw = PickBrainWash(c, 10);
        CHECK(bw.size() == 5);

        // Volunteers: never a tank; heroic: every carrier, inside the count when it fits.
        std::vector<Candidate> v = { Cand(10, true), Cand(11), Cand(12, false, true), Cand(13), Cand(14),
            Cand(15, true, true) };
        std::vector<std::uint64_t> pick = PickVolunteers(v, 2, false);
        CHECK(pick.size() == 2 && !Has(pick, 10) && !Has(pick, 15));
        pick = PickVolunteers(v, 2, true);
        CHECK(pick.size() == 2 && pick[0] == 12 && !Has(pick, 15));
        pick = PickVolunteers(v, 10, false);
        CHECK(pick.size() == 4 && !Has(pick, 10) && !Has(pick, 15));
        std::vector<Candidate> carriersOnly = { Cand(20, false, true), Cand(21, false, true), Cand(22) };
        pick = PickVolunteers(carriersOnly, 1, true);
        CHECK(pick.size() == 2 && Has(pick, 20) && Has(pick, 21));     // the count grows to hold every carrier

        // Heroic frogs: never a tank, a carrier or a frog already.
        std::vector<Candidate> h = { Cand(30, true), Cand(31, false, true), Cand(32, false, false, true), Cand(33),
            Cand(34) };
        pick = PickHexExtra(h, 5);
        CHECK(pick.size() == 2 && pick[0] == 33 && pick[1] == 34);

        // The pull's carriers: non-tanks first.
        std::vector<Candidate> p = { Cand(40, true), Cand(41, true), Cand(42) };
        pick = PickCarriers(p, 2);
        CHECK(pick.size() == 2 && pick[0] == 42 && pick[1] == 40);

        // R-W2-B M2: room for the item ranks before the tank rule (a carrier without it can never pass).
        Candidate full = Cand(43);
        full.room = false;
        Candidate fullTank = Cand(44, true);
        fullTank.room = false;
        std::vector<Candidate> r = { full, Cand(45, true), fullTank, Cand(46) };
        pick = PickCarriers(r, 2);
        CHECK(pick.size() == 2 && pick[0] == 46 && pick[1] == 45);
        pick = PickCarriers(r, 3);
        CHECK(pick.size() == 3 && pick[2] == 43);                       // full bags only when nobody else is left
        pick = PickCarriers({ full, fullTank }, 1);
        CHECK(pick.size() == 1 && pick[0] == 43);                       // still non-tanks first among the full
    }

    // R-W2-B B1: the pass moves on the boss's next update, one per thrower and per catcher a batch.
    void TestPassQueue()
    {
        PassQueue q;
        CHECK(q.Empty());
        CHECK(!q.Push(0, 2) && !q.Push(1, 0) && !q.Push(3, 3));
        CHECK(q.Push(1, 2));
        CHECK(!q.Push(1, 3));           // the same thrower again (one item, one pass)
        CHECK(!q.Push(4, 2));           // the same catcher again (CatchOk would refuse a carrier anyway)
        CHECK(!q.Push(2, 5));           // the catcher throwing before it caught
        CHECK(!q.Push(6, 1));           // to the thrower before it let go
        CHECK(q.Push(7, 8));
        CHECK(q.Size() == 2);
        std::vector<PassQueue::Pass> const batch = q.Take();
        CHECK(batch.size() == 2 && batch[0].thrower == 1 && batch[0].catcher == 2 && batch[1].thrower == 7);
        CHECK(q.Empty());
        CHECK(q.Push(2, 1));            // next batch: the catcher may pass it back
        q.Clear();
        CHECK(q.Empty());
    }

    // R-W2-B M1 and m2: the swap off a frog, and the curse again when nobody carries.
    void TestRecovery()
    {
        CHECK(SwapOffFrog(true, true, false));
        CHECK(!SwapOffFrog(false, true, false));    // no victim (vanished, AttackStop)
        CHECK(!SwapOffFrog(true, false, false));    // the victim is no frog
        CHECK(!SwapOffFrog(true, true, true));      // the vanish: no swap to an unseen boss
        CHECK(RecurseDue(0, false, 1));
        CHECK(!RecurseDue(1, false, 20));
        CHECK(!RecurseDue(0, true, 20));            // a pass in flight carries it
        CHECK(!RecurseDue(0, false, 0));            // nobody on the plateau
    }

    void TestShuffle()
    {
        Lcg rng;
        for (std::uint32_t n = 2; n <= Tune::kWardHeroicCount; ++n)
            for (std::uint32_t real = 0; real < n; ++real)
                for (int round = 0; round < 40; ++round)
                {
                    std::vector<std::uint32_t> to = ShuffleWards(n, real, rng);
                    std::set<std::uint32_t> seen(to.begin(), to.end());
                    CHECK(to.size() == n && seen.size() == n && *seen.rbegin() == n - 1);
                    CHECK(to[real] != real);                    // the real ward always moves
                }
        CHECK(ShuffleWards(1, 0, rng).size() == 1);
        // No real ward in this game (all down or none planted): a plain permutation.
        std::vector<std::uint32_t> none = ShuffleWards(9, 9, rng);
        CHECK(std::set<std::uint32_t>(none.begin(), none.end()).size() == 9);
    }

    void TestGeometry()
    {
        Spot const spawn{ kJindoSpawn.x, kJindoSpawn.y };
        Spot const pit{ kPitCenter.x, kPitCenter.y };
        CHECK(InPlateau(spawn.x, spawn.y, kJindoSpawn.z));
        CHECK(InPlateau(pit.x, pit.y, kPitCenter.z));
        CHECK(!NearStructure(spawn.x, spawn.y));            // he stands just south of its clearance
        CHECK(NearStructure(-11507.5f, -1275.5f));          // NM 9's structure
        CHECK(InPit(pit.x, pit.y) && !InPit(spawn.x, spawn.y));
        // NM 9: 71.5 yd from his spawn to the trolls' centroid (the walk back 74).
        float const d = Dist2d(spawn, pit);
        CHECK(d > 70.5f && d < 72.5f);
        CHECK(kPitWalkBackYd >= d);
        // Section 7 #21 A: the landing copies the stock target at z 78 (the stock z 90 dropped 12.1 yd).
        CHECK(kPitLanding.z == 78.f && kPitLanding.x == -11582.9f && kPitLanding.y == -1251.15f);
        CHECK(kPitLanding.z - kPitCenter.z < 1.f);
        for (std::uint32_t i = 0; i < 8; ++i)
        {
            Spot const s = RingSpot({ kPitLanding.x, kPitLanding.y }, kPitLandingRingYd, i, 8);
            CHECK(InPit(s.x, s.y));
            CHECK(Dist2d(s, { kPitLanding.x, kPitLanding.y }) > kPitLandingRingYd - 0.01f);
            Spot const t = RingSpot(pit, kPitTrollRingYd, i, 8);
            CHECK(InPit(t.x, t.y) && Dist2d(t, pit) < kTrollLeashYd);
            // A volunteer and a troll stand within the 10 yd sight of a carrier among them.
            CHECK(Dist2d(s, t) <= kPitLandingRingYd + kPitTrollRingYd + 1.f);
            CHECK(kPitLandingRingYd + kPitTrollRingYd + 1.f <= Tune::kShownYd + 1.f);
        }
        // JD6: a vanish spot 12-30 yd from where he stood, on the plateau, clear of the structure.
        CHECK(VanishSpotOk(spawn, { spawn.x - 20.f, spawn.y }));        // 20 yd south: open floor (NM 9 runs)
        CHECK(!VanishSpotOk(spawn, { spawn.x - 5.f, spawn.y }));        // too close
        CHECK(!VanishSpotOk(spawn, { spawn.x - 35.f, spawn.y }));       // too far
        CHECK(!VanishSpotOk(spawn, { -11507.5f, -1275.5f + 12.f }));    // beside the structure
        CHECK(!VanishSpotOk({ kPlateauMaxX - 2.f, -1300.f }, { kPlateauMaxX + 13.f, -1300.f }));   // off the plateau
        // The spot rules fit: the shades' and wards' rings lie inside the 30 yd the spec allows.
        CHECK(Tune::kShadeMaxYd <= 30.f && Tune::kWardMaxYd <= 30.f && Tune::kVanishMaxYd <= 30.f);
        CHECK(Tune::kShownYd == 10.f && Tune::kPassRangeYd == 30.f);
        // The Withered Mistress's first point (section 7 #21 A) is clear of the fight (NM 9: the patrol passed 7.3 yd).
        CHECK(Dist2d(spawn, { -11573.3f, -1292.32f }) > 55.f);
    }
}

int main()
{
    TestIds();
    TestHealth();
    TestProgram();
    TestCounts();
    TestBurn();
    TestBrainWash();
    TestCaps();
    TestPicks();
    TestPassQueue();
    TestRecovery();
    TestShuffle();
    TestGeometry();
    return Report("zg_jindo_test");
}

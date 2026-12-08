// Host tests for LethtendrisLogic.h (Dire Maul D3, Lethtendris with Pimgib): the spell ids in her slice, the timers and
// the 1.5 s floor, the loop's order and numbers, Gorged's factors, Void Arc's jumps, the Flow's cycle (fed, the cut,
// Withdrawal, the summon, the pull with Pimgib missing), Blast Wave's trigger, the heroic enrage, her floor and the
// bots' bounds (the Web, the Park donut, the ledge), the spec's cycle-rate table, and the rule 18 numbers (the spec's
// group DPS against the bots' throughput).
#include "../src/DireMaul/LethtendrisLogic.h"
#include "check.h"
#include <cmath>

using namespace DireMaulLethtendris;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSpells()
    {
        CHECK(kSpellsLethtendris.first == 217370 && kSpellsLethtendris.last == 217429);
        CHECK(SPELL_VOID_BOLT == 217370 && SPELL_GORGED == 217378 && SPELL_WEB_FLOOR == 217390);
        CHECK(SPELL_WEB_FLOOR == kSpellsLethtendris.first + kSpellsUsed - 1);
        for (std::uint32_t i = 0; i < kSpellsUsed; ++i)
            CHECK(kSpellsLethtendris.Contains(kSpellsLethtendris.first + i));
        CHECK(NPC_WEB_FLOW == 301640);
        CHECK(DireMaulRework::GO_THE_WEB == 301499);
        CHECK(kTextGroups == 6 && YELL_DEATH == 5);
        CHECK(kTagVoidArc == 493 && kTagBlastWave == 494 && kTagNearWeb == 495 && kTagWebPark == 496
            && kTagHit == 497);
    }

    void TestLoop()
    {
        CHECK(NextCast(LoopCast::VoidBolt) == LoopCast::VoidArc);
        CHECK(NextCast(LoopCast::VoidArc) == LoopCast::Volley);
        CHECK(NextCast(LoopCast::Volley) == LoopCast::VoidBolt);
        CHECK(SpellOf(LoopCast::VoidBolt) == SPELL_VOID_BOLT && SpellOf(LoopCast::Volley) == SPELL_VOLLEY);
        CHECK(LoopCastOf(SPELL_VOID_ARC) == LoopCast::VoidArc);
        CHECK(!LoopCastOf(SPELL_COME_BACK));
        CHECK(CastMsOf(LoopCast::VoidBolt) + CastMsOf(LoopCast::VoidArc) + CastMsOf(LoopCast::Volley) == 8500);
        CHECK(Near(BasePctOf(LoopCast::VoidBolt, false), 40.f) && Near(BasePctOf(LoopCast::VoidBolt, true), 50.f));
        CHECK(Near(BasePctOf(LoopCast::VoidArc, false), 25.f) && Near(BasePctOf(LoopCast::VoidArc, true), 30.f));
        CHECK(Near(BasePctOf(LoopCast::Volley, false), 15.f) && Near(BasePctOf(LoopCast::Volley, true), 20.f));
        // SP: at 0 stacks a loop deals ~190% over five players (40 + 3 x 25 + 5 x 15); at 4 ~304%, at 6 ~361%
        auto loopPct = [](std::uint32_t n) {
            return ScaledPct(40.f, n) + 3.f * ScaledPct(25.f, n) + 5.f * ScaledPct(15.f, n);
        };
        CHECK(Near(loopPct(0), 190.f));
        CHECK(Near(loopPct(4), 304.f));
        CHECK(Near(loopPct(6), 361.f));
    }

    void TestGorged()
    {
        CHECK(Near(GorgedFactor(0), 1.f) && Near(GorgedFactor(4), 1.6f));
        CHECK(Near(ScaledPct(40.f, 2), 52.f));
        CHECK(Near(SizeFactor(0), 1.f) && Near(SizeFactor(5), 1.2f));
        CHECK(Near(SizeFactor(15), 1.6f) && Near(SizeFactor(40), 1.6f));    // the size stops, the damage does not
        CHECK(WithdrawalPct(0) == 0 && WithdrawalPct(4) == 200);
        CHECK(Near(FedDamagePct(6), 90.f));
    }

    void TestArc()
    {
        // first at 0,0; B 6 yd, C 12 yd from first (6 from B), D 30 yd away, E above (z +8)
        std::vector<ArcPoint> pts{ { { 0.f, 0.f }, 16.f }, { { 6.f, 0.f }, 16.f }, { { 12.f, 0.f }, 16.f },
            { { 30.f, 0.f }, 16.f }, { { 1.f, 1.f }, 24.f } };
        std::vector<std::size_t> order = ArcChain(pts, 0);
        CHECK(order.size() == 3 && order[0] == 0 && order[1] == 1 && order[2] == 2);
        // nobody within 10 yd: the first alone
        std::vector<ArcPoint> lone{ { { 0.f, 0.f }, 16.f }, { { 20.f, 0.f }, 16.f } };
        CHECK(ArcChain(lone, 0).size() == 1);
        // the nearest first, never back to a struck one
        std::vector<ArcPoint> tri{ { { 0.f, 0.f }, 16.f }, { { 9.f, 0.f }, 16.f }, { { 3.f, 0.f }, 16.f } };
        order = ArcChain(tri, 0);
        CHECK(order.size() == 3 && order[1] == 2 && order[2] == 1);
        CHECK(ArcChain(tri, 7).empty());
    }

    void TestCycle()
    {
        FlowCycle c;
        CHECK(c.Phase() == FlowPhase::Idle);
        c.Start(0, true);
        CHECK(c.Fed() && c.Stacks() == 0);
        CHECK(c.Update(4999).stacksAdded == 0);
        CHECK(c.Update(5000).stacksAdded == 1 && c.Stacks() == 1);
        CHECK(c.Update(20000).stacksAdded == 3 && c.Stacks() == 4);       // a slow tick catches up
        std::optional<std::uint32_t> spent = c.PimgibDied(21000);
        CHECK(spent && *spent == 4 && c.Stacks() == 0 && c.Phase() == FlowPhase::Withdrawal);
        CHECK(!c.PimgibDied(21500));
        CHECK(!c.Update(40999).withdrawalOver);
        CHECK(c.Update(41000).withdrawalOver && c.Phase() == FlowPhase::Summon);
        CHECK(c.SummonDone(44000) && c.Fed() && c.Summons() == 1 && c.Cuts() == 1);
        CHECK(c.Update(48999).stacksAdded == 0 && c.Update(49000).stacksAdded == 1);
        CHECK(!c.SummonDone(50000));
        // a cut before the first stack spends nothing
        FlowCycle quick;
        quick.Start(0, true);
        spent = quick.PimgibDied(3000);
        CHECK(spent && *spent == 0);
        // a pull with Pimgib dead or missing starts at the summon
        FlowCycle missing;
        missing.Start(0, false);
        CHECK(missing.Phase() == FlowPhase::Summon);
        CHECK(missing.SummonDone(3000) && missing.Fed());
        // rule 48: the technical ceiling
        FlowCycle longFeed;
        longFeed.Start(0, true);
        FlowTick const t = longFeed.Update(5000ull * 300);
        CHECK(longFeed.Stacks() == Tune::kGorgedTechnicalCeiling && t.ceilingHit);
        longFeed.Stop(1);
        CHECK(longFeed.Phase() == FlowPhase::Idle);
    }

    void TestTriggers()
    {
        CHECK(BlastWaveDue(true, false, 10000, 10000, 7.9f));
        CHECK(!BlastWaveDue(true, false, 10000, 10000, 8.1f));
        CHECK(!BlastWaveDue(true, true, 10000, 10000, 2.f));
        CHECK(!BlastWaveDue(true, false, 9999, 10000, 2.f));
        CHECK(!BlastWaveDue(false, false, 10000, 0, 2.f));
        CHECK(Tune::kBlastWaveRadiusYd > Tune::kBlastWaveTriggerYd);
        CHECK(StarvedDue(true, false, 210000) && !StarvedDue(true, false, 209999));
        CHECK(!StarvedDue(false, false, 500000) && !StarvedDue(true, true, 220000));
    }

    void TestRoom()
    {
        DungeonKit::Arena const floor = LethtendrisArena();
        DungeonKit::Arena const bots = LethtendrisBotArena();
        CHECK(floor.Contains(kSpawn.XY(), kSpawn.z));
        CHECK(floor.Contains(kWebSpot.XY(), kWebSpot.z));
        CHECK(floor.Contains(kPimgibSpot.XY(), kPimgibSpot.z));
        CHECK(bots.Contains(kSpawn.XY(), kFloorZ) && bots.Contains(kPimgibSpot.XY(), kFloorZ));
        CHECK(!floor.Contains({ -75.f, -451.f }, 16.4f));          // the stair down
        CHECK(!bots.Contains({ 0.f, -428.f }, 16.4f));            // 3 yd off the open west ledge
        CHECK(!bots.Contains({ 16.f, -450.f }, 16.4f));           // the east strip
        CHECK(kBotMaxY <= -427.2f - 3.f + 0.01f);
        // her spawn sits in the Park donut (15-40 yd from the Web): the bots' tank need not drag her
        float const fromWeb = DungeonKit::Distance(kSpawn.XY(), kWebSpot.XY());
        CHECK(fromWeb >= Tune::kParkInnerYd && fromWeb <= Tune::kParkOuterYd);
        CHECK(DungeonKit::Distance(kPimgibSpot.XY(), kWebSpot.XY()) < Tune::kPimgibLeashYd + 0.01f);
        // the donut has floor inside the bots' bounds 15-40 yd east of the Web
        CHECK(bots.Contains({ kWebSpot.x + 25.f, kWebSpot.y }, kFloorZ));
    }

    // SP "What a stack buys" (normal kill 7 s, heroic 9 s) and the heroic time to kill
    void TestRates()
    {
        float const normal[] = { 1.39f, 1.61f, 1.77f, 1.90f, 2.00f };
        float const heroic[] = { 1.33f, 1.55f, 1.72f, 1.85f, 1.96f };
        for (std::uint32_t n = 2; n <= 6; ++n)
        {
            CHECK(Near(CycleRate(n, 7.f), normal[n - 2], 0.012f));
            CHECK(Near(CycleRate(n, 9.f), heroic[n - 2], 0.012f));
            CHECK(Near(CycleSeconds(n), 5.f * float(n) + 23.f));
        }
        CHECK(Near(CycleRate(1, 7.f), 1.107f, 0.005f));
        // heroic: the group's 4,160 a second (4,625 at 0.9 uptime)
        float const group = 4625.f * 0.9f;
        float const hp = float(Tune::kHealth.heroic);
        CHECK(hp / group > 120.f);                                    // bare: fails
        CHECK(Near(hp / (group * CycleRate(2, 9.f)), 127.f, 1.5f));   // 2 stacks: fails
        CHECK(Near(hp / (group * CycleRate(3, 9.f)), 109.f, 1.5f));   // 3 stacks: passes
        CHECK(Near(hp / (group * CycleRate(4, 9.f)), 98.f, 1.5f));
        // normal: 2,900 at 0.9 cutting at 4: about 90 s
        CHECK(Near(float(Tune::kHealth.normal) / (2900.f * 0.9f * CycleRate(4, 7.f)), 90.f, 1.5f));
    }

    // Rule 18 (R1 B): the bots bring about half the spec's group DPS. Pimgib dies to them inside the 5 s to her next
    // stack with about 15% to spare, so they cut at the hold's 4 like the spec's group; the heroic enrage leaves them
    // about 15% over their kill.
    void TestBotNumbers()
    {
        float const botNormal = 2900.f * 0.9f / 2.f;      // ~1,305
        float const botHeroic = 4625.f * 0.9f / 2.f;      // ~2,080
        float const killNormal = float(Tune::kPimgibHealth.normal) / botNormal;     // ~3.8 s
        float const killHeroic = float(Tune::kPimgibHealth.heroic) / botHeroic;     // ~3.8 s
        float const stackS = float(Tune::kGorgedEveryMs) / 1000.f;
        CHECK(killNormal * 1.15f <= stackS && killHeroic * 1.15f <= stackS);
        CHECK(Tune::kPimgibHealth.heroic > Tune::kPimgibHealth.normal);
        std::uint32_t const cutNormal = StacksAtCut(Tune::kHoldStacks, killNormal);
        std::uint32_t const cutHeroic = StacksAtCut(Tune::kHoldStacks, killHeroic);
        CHECK(cutNormal == Tune::kHoldStacks && cutHeroic == Tune::kHoldStacks);
        float const heroicTtk = float(Tune::kHealth.heroic) / (botHeroic * CycleRate(cutHeroic, killHeroic));
        CHECK(heroicTtk > 175.f && heroicTtk < 190.f);                        // about 183 s
        CHECK(heroicTtk * 1.14f <= float(Tune::kEnrageMs) / 1000.f);         // under Starved with about 15% spare
        float const normalTtk = float(Tune::kHealth.normal) / (botNormal * CycleRate(cutNormal, killNormal));
        CHECK(normalTtk > 160.f && normalTtk < 185.f);                        // about 173 s, no enrage
        // the spec's group (Pimgib 1.9 s / 1.9 s now): far under the enrage
        CHECK(float(Tune::kHealth.heroic) / (4625.f * 0.9f * CycleRate(4, 2.f)) < 100.f);
    }
}

namespace
{
    // R13 A: one Collar roll per fight. A death inside her fight is emptied; one outside it keeps its loot.
    void TestPimgibLoot()
    {
        CHECK(!PimgibDeathKeepsLoot(true, true));
        CHECK(PimgibDeathKeepsLoot(true, false));
        CHECK(PimgibDeathKeepsLoot(false, false));
        CHECK(PimgibDeathKeepsLoot(false, true));
    }
}

int main()
{
    TestSpells();
    TestLoop();
    TestGorged();
    TestArc();
    TestCycle();
    TestTriggers();
    TestRoom();
    TestRates();
    TestBotNumbers();
    TestPimgibLoot();
    return Report("dire_maul_lethtendris_test");
}

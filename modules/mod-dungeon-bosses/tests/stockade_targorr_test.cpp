// Host tests for TargorrLogic.h (Stormwind Stockade D1, Targorr the Dread (1696)): the spell ids in his slice, the
// timers and the 1.5 s floor, the Execution's guard order (normal each guard once, heroic the row wraps), the shield's
// size on the built health (s3.6) and the heroic growth (SP 381-383), Blood on the Axe's cap, the Chop lane (20 yd, in
// the room, a sidestep off it), the stand spots and the block in the room, the trick's phase machine, the beat clock
// (RB-17) and the Chop's restart offset (rule 42), and the rule 20 numbers (the shield against the group's DPS).
#include "../src/Stockade/TargorrLogic.h"
#include "check.h"
#include <cmath>

using namespace StockadeTargorr;
using StockadeRework::HostageBit;
using StockadeRework::kHostageSpots;
using StockadeRework::kTargorrBlock;
using StockadeRework::TRIO_TARGORR;

namespace
{
    bool Near(float a, float b, float eps = 0.05f)
    {
        return std::fabs(a - b) <= eps;
    }

    bool InRoom(Vec2 p)
    {
        return StockadeRework::TargorrArena().Contains(p, kTargorrBlock.z);
    }

    void TestSpells()
    {
        CHECK(kSpellsTargorr.first == 216580 && kSpellsTargorr.last == 216639);
        for (std::uint32_t id : { std::uint32_t(SPELL_CHOP_CAST), std::uint32_t(SPELL_CHOP_HIT),
            std::uint32_t(SPELL_HEADSMANS_GUARD), std::uint32_t(SPELL_GUARD_RAISE), std::uint32_t(SPELL_EXECUTION),
            std::uint32_t(SPELL_EXECUTION_KILL), std::uint32_t(SPELL_STAGGERED), std::uint32_t(SPELL_STAGGER_SHAKE),
            std::uint32_t(SPELL_BLOOD_ON_THE_AXE), std::uint32_t(SPELL_DRAGGED_GRIP), std::uint32_t(SPELL_DRAGGED_STUN),
            std::uint32_t(SPELL_ON_THE_BLOCK), std::uint32_t(SPELL_SHATTER), std::uint32_t(SPELL_SHATTER_LOOK) })
            CHECK(kSpellsTargorr.Contains(id));
        CHECK(SPELL_SHATTER_LOOK == kSpellsTargorr.first + kSpellsUsed - 1);
        CHECK(SPELL_EXECUTION == 216584 && SPELL_HEADSMANS_GUARD == 216582);
        // stock kept spells are outside every build slice
        CHECK(!StockadeRework::kSpellsReservation.Contains(SPELL_ENRAGE));
        CHECK(!StockadeRework::kSpellsReservation.Contains(SPELL_DUAL_WIELD));
        // the drill tags are G1's row 1 numbers
        CHECK(kTagChop == 450 && kTagChopChain == 451);
        // texts: stock group 0 kept, new 1-6; the guard's in their own band
        CHECK(EMOTE_FRENZY == 0 && EMOTE_CHOP == 1 && EMOTE_BLOCK == 6);
        CHECK(GUARD_YELL_FREE == 10 && GUARD_SAY_SAVED == 11);
    }

    void TestTimers()
    {
        CHECK(Tune::kChopCastMs == 2000 && Tune::kChopFirstMs == 8000 && Tune::kChopEveryMs == 12000);
        CHECK(Tune::kChopFrenzyEveryMs == 8000);
        CHECK(Tune::kExecutionFirstMs == 15000);
        CHECK(Tune::kExecutionEveryMs(false) == 25000 && Tune::kExecutionEveryMs(true) == 20000);
        CHECK(Tune::kChannelMs == 5000 && Tune::kStaggerMs == 3000);
        CHECK(Tune::kChainChops == 3 && Tune::kChainStepMs == 1500);
        CHECK(Tune::kChopPct(false) == 40.f && Tune::kChopPct(true) == 60.f);
        CHECK(Tune::kChopWidthYd == 5.f && Tune::kChopLengthYd == 20.f);
        CHECK(Tune::kShatterPct == 15.f && Tune::kFrenzyPct == 30.f && Tune::kBloodPctPerStack == 15.f);
        CHECK(Tune::kGripStunMs == 2000);
        // every warning holds the 1.5 s floor
        CHECK(Tune::kChopCastMs >= StockadeRework::kWarningFloorMs);
        CHECK(Tune::kChainStepMs >= StockadeRework::kWarningFloorMs);
        CHECK(Tune::kChannelMs >= StockadeRework::kWarningFloorMs);

        // RB-17: the next beat is a period after the due time, and never closer than half a period from now
        CHECK(NextDue(8000, 12000, 8000) == 20000);
        CHECK(NextDue(8000, 12000, 30000) == 36000);
        // rule 42: the Chop comes no sooner than 4 s after an Execution ends
        CHECK(ChopDueAfterExecution(20000, 25000) == 29000);
        CHECK(ChopDueAfterExecution(40000, 25000) == 40000);
        CHECK(ChopEveryMs(false) == 12000 && ChopEveryMs(true) == 8000);

        // normal: three Executions, at 15, 40 and 65 s, the Chops in between
        std::uint64_t due = Tune::kExecutionFirstMs;
        std::uint32_t n = 0;
        while (ExecutionAllowed(false, false, n))
        {
            ++n;
            due = NextDue(due, Tune::kExecutionEveryMs(false), due);
        }
        CHECK(n == 3);
        CHECK(!ExecutionAllowed(false, true, 0));       // none after TG5 on normal
        CHECK(ExecutionAllowed(true, true, 50));        // heroic: no end
    }

    void TestGuardOrder()
    {
        // left to right as seen facing north: guard 0 (y 5.155) first
        CHECK(kHostageSpots[HostageBit(TRIO_TARGORR, 0)].y > kHostageSpots[HostageBit(TRIO_TARGORR, 2)].y);
        // normal: each guard once, in order, the dead skipped
        CHECK(NextGuard(false, 0x7, 0x0, std::nullopt) == 0u);
        CHECK(NextGuard(false, 0x7, 0x1, 0u) == 1u);
        CHECK(NextGuard(false, 0x7, 0x3, 1u) == 2u);
        CHECK(!NextGuard(false, 0x7, 0x7, 2u));
        CHECK(NextGuard(false, 0x5, 0x1, 0u) == 2u);   // guard 1 died
        CHECK(!NextGuard(false, 0x0, 0x0, std::nullopt));
        // heroic: a saved guard goes back in the row, the row wraps
        CHECK(NextGuard(true, 0x7, 0x7, 2u) == 0u);
        CHECK(NextGuard(true, 0x5, 0x7, 0u) == 2u);
        CHECK(NextGuard(true, 0x5, 0x7, 2u) == 0u);
        CHECK(NextGuard(true, 0x2, 0x7, 1u) == 1u);    // the last one left, again
        CHECK(!NextGuard(true, 0x0, 0x7, 1u));          // nobody chained: a player
    }

    void TestShield()
    {
        std::uint32_t const normal = StockadeRework::Health::kTargorr.normal;
        std::uint32_t const heroic = StockadeRework::Health::kTargorr.heroic;
        // normal: the spec's flat 740 at every Execution, whatever his health (ruling 2026-12-06)
        CHECK(ShieldPct(false, 0).pct == 0.f && Tune::kShieldFlatNormal == 740);
        CHECK(ShieldFor(false, 0, normal) == 740 && ShieldFor(false, 2, normal) == 740);
        CHECK(ShieldFor(false, 0, 1) == 740);
        // heroic keeps the percent of his health
        CHECK(ShieldFor(true, 0, heroic) == 7500 && ShieldFor(true, 2, heroic) == 11250);
        // SP 381: 7,500, 9,375, 11,250 at 375,000
        CHECK(ShieldAbsorb(heroic, ShieldPct(true, 0).pct) == 7500);
        CHECK(ShieldAbsorb(heroic, ShieldPct(true, 1).pct) == 9375);
        CHECK(ShieldAbsorb(heroic, ShieldPct(true, 2).pct) == 11250);
        // the seventh shield is 5% (the soft enrage, SP 382)
        CHECK(Near(ShieldPct(true, 6).pct, 5.f, 0.001f));
        // rule 48: the technical ceiling (196 earlier Executions), logged
        CHECK(!ShieldPct(true, 195).ceilingHit);
        CHECK(ShieldPct(true, 196).ceilingHit && ShieldPct(true, 500).pct == 100.f);
        CHECK(ShieldAbsorb(0, 4.f) == 1);

        // Rule 20 (the window): the shield against the spec's group DPS and the measured bot factor (x2.0, s3.6).
        // Spec group 352, 299 at 0.85 uptime: the flat 740 breaks in about 2.5 s (SP 341: 2.1 s at the full 352),
        // leaving half the 5 s channel for the kick; at half the spec's DPS (the bots' low estimate) about 4.9 s.
        float const shieldN = float(ShieldFor(false, 0, normal));
        CHECK(shieldN / 352.f > 2.f && shieldN / 352.f < 2.2f);
        CHECK(shieldN / 299.f > 2.4f && shieldN / 299.f < 2.55f);
        CHECK(shieldN / 150.f < 5.f);
        // heroic: group 3,931 at 0.85: the first shield in 1.9 s, the seventh (5%) in 4.8 s (the soft enrage)
        CHECK(Near(float(ShieldAbsorb(heroic, ShieldPct(true, 0).pct)) / 3931.f, 1.9f, 0.05f));
        CHECK(Near(float(ShieldAbsorb(heroic, ShieldPct(true, 6).pct)) / 3931.f, 4.77f, 0.05f));
    }

    void TestBlood()
    {
        BloodStep s = BloodAfter(0, false);
        CHECK(s.stacks == 1 && !s.ceilingHit);
        s = BloodAfter(2, false);
        CHECK(s.stacks == 3 && !s.ceilingHit);
        s = BloodAfter(3, false);
        CHECK(s.stacks == 3 && !s.ceilingHit);          // the normal cap (three guards)
        s = BloodAfter(3, true);
        CHECK(s.stacks == 4);                           // heroic: no cap
        s = BloodAfter(254, true);
        CHECK(s.stacks == 255 && s.ceilingHit);         // the client's counter (rule 48)
        s = BloodAfter(255, true);
        CHECK(s.stacks == 255 && s.ceilingHit);
    }

    void TestChopLane()
    {
        Vec2 const spawn{ StockadeRework::kTargorrSpawn.x, StockadeRework::kTargorrSpawn.y };
        float const z = StockadeRework::kTargorrSpawn.z;
        // a player 6 yd south: the lane is 20 yd long (or clipped short of the south wall)
        DungeonKit::LinePath p = ChopPath(spawn, Vec2{ spawn.x - 6.f, spawn.y }, 0.f, z);
        CHECK(p.length <= Tune::kChopLengthYd + 0.01f);
        CHECK(InRoom(p.end));
        // across the room's length (east to west wall is ~15 yd): clipped by the wall, end inside
        p = ChopPath(spawn, Vec2{ spawn.x, spawn.y + 3.f }, 0.f, z);
        CHECK(p.clipped && InRoom(p.end) && p.length < Tune::kChopLengthYd);
        // a player 25 yd away: still 20 yd (or clipped), never to the player
        Vec2 const farFrom{ 150.f, 0.5f };
        p = ChopPath(farFrom, Vec2{ 172.f, 0.5f }, 0.f, z);
        CHECK(Near(p.length, 20.f) && !p.clipped);
        // a player on top of him: the facing he has, still a lane
        p = ChopPath(spawn, spawn, 1.5f, z);
        CHECK(p.length > 0.f && Near(p.facing, 1.5f, 0.001f));
        // a 10.5 yd sidestep: the half width (2.5 yd) is small against the room's 15 yd width (SP 337, s3.5 D1)
        CHECK(Tune::kChopWidthYd / 2.f + 0.5f < 7.5f);
    }

    void TestSpotsAndBlock()
    {
        // the block is guard 1's spot and inside the room (rule 44: the heroic grip's landing)
        Vec2 const block{ kTargorrBlock.x, kTargorrBlock.y };
        CHECK(InRoom(block));
        CHECK(Near(block.x, kHostageSpots[HostageBit(TRIO_TARGORR, 1)].x, 0.001f));
        // his stand spot in front of each kneeling guard (facing 3.1: south) is on his floor, 2.5 yd off
        Vec2 const owner{ StockadeRework::kTargorrSpawn.x, StockadeRework::kTargorrSpawn.y };
        for (std::uint32_t g = 0; g < StockadeRework::kGuardsPerTrio; ++g)
        {
            auto const& at = kHostageSpots[HostageBit(TRIO_TARGORR, g)];
            Vec2 const guard{ at.x, at.y };
            Vec2 const stand = StandSpot(guard, at.o, owner, Tune::kStandOffYd);
            CHECK(InRoom(stand));
            CHECK(!StockadeRework::InsideProp(stand));
            CHECK(Near(DungeonKit::Distance(guard, stand), Tune::kStandOffYd));
            CHECK(stand.x < guard.x);      // south of the guard, toward the room
            // the run from his spawn: 11.2-12.0 yd (s3.5 D1), well under the 4 s timeout at a run
            float const run = DungeonKit::Distance(owner, stand);
            CHECK(run > 6.f && run < 12.5f);
        }
        // a player on the block: toward the owner
        Vec2 const playerStand = StandSpot(block, std::nullopt, owner, Tune::kStandOffYd);
        CHECK(InRoom(playerStand) && Near(DungeonKit::Distance(block, playerStand), Tune::kStandOffYd));
        CHECK(StandSpot(owner, std::nullopt, owner, 2.5f).x == owner.x);
    }

    void TestFlow()
    {
        // a clean save: run, brace, channel, the kick refused under the shield, then taken after the break
        ExecutionFlow f;
        CHECK(!f.Running() && f.Start(0, true) && f.Phase() == ExecPhase::Run);
        CHECK(!f.Start(10, true));
        CHECK(f.Update(1000) == ExecTick::None);
        CHECK(f.Arrive(1500) && f.Phase() == ExecPhase::Brace);
        CHECK(f.ChannelStarted(1600) && f.Channeling());
        CHECK(f.ChannelEndMs() == 6600);
        CHECK(!f.Kick(2000, true) && f.Channeling());       // the shield holds: no kick
        CHECK(f.ChannelVanishedEarly(3000) && !f.ChannelVanishedEarly(6400));
        CHECK(f.Kick(4000, false) && f.Phase() == ExecPhase::Stagger);
        CHECK(f.Update(6999) == ExecTick::None);
        CHECK(f.Update(7000) == ExecTick::StaggerOver && !f.Running());

        // a loss: the channel runs its 5 s
        ExecutionFlow g;
        g.Start(0, false);
        CHECK(g.Phase() == ExecPhase::Brace);
        g.ChannelStarted(100);
        CHECK(g.Update(5099) == ExecTick::None);
        CHECK(g.Update(5100) == ExecTick::ChannelDone && !g.Running());
        CHECK(!g.Kick(5200, false));                         // after the end a kick is nothing

        // RB-4: a blocked run channels where he stands after 4 s
        ExecutionFlow h;
        h.Start(0, true);
        CHECK(h.Update(3999) == ExecTick::None);
        CHECK(h.Update(4000) == ExecTick::RunTimedOut && h.Phase() == ExecPhase::Brace);
        // rule 15: refused for 3 s, the round is stopped
        CHECK(h.Update(6999) == ExecTick::None);
        CHECK(h.Update(7000) == ExecTick::BraceGaveUp && !h.Running());

        // Stop from any phase
        ExecutionFlow s;
        s.Start(0, true);
        s.Stop(10);
        CHECK(!s.Running() && s.Phase() == ExecPhase::Idle);

        // the hard mode's own numbers (D6H passes the spec's channel and stagger)
        ExecutionFlow hm(5000, 3000);
        hm.Start(0, false);
        hm.ChannelStarted(0);
        CHECK(hm.ChannelMs() == 5000 && hm.ChannelEndMs() == 5000);
    }

    void TestChain()
    {
        // TG4: lanes at +0, +1.5, +3.0 s; each lands 1.5 s later, the last at 4.5 s, inside the 5 s channel
        CHECK(ChainChopRegisterMs(1000, 0) == 1000);
        CHECK(ChainChopRegisterMs(1000, 1) == 2500);
        CHECK(ChainChopRegisterMs(1000, 2) == 4000);
        CHECK(ChainChopRegisterMs(0, Tune::kChainChops - 1) + Tune::kChainStepMs <= Tune::kChannelMs);
    }

    void TestFrenzy()
    {
        CHECK(!FrenzyDue(false, 30.1f));
        CHECK(FrenzyDue(false, 30.f));
        CHECK(!FrenzyDue(true, 10.f));
        // SP 368: the last 30% at x2.0 health, three guards on normal: 45 a second each against 299 group DPS
        float const last = 0.3f * float(StockadeRework::Health::kTargorr.normal);
        float const clean = last / (299.f + 3.f * float(StockadeRework::kFreedGuardDps.normal));
        float const lost = last / 299.f;
        CHECK(clean < lost);       // the failing path is longer
    }
}

int main()
{
    TestSpells();
    TestTimers();
    TestGuardOrder();
    TestShield();
    TestBlood();
    TestChopLane();
    TestSpotsAndBlock();
    TestFlow();
    TestChain();
    TestFrenzy();
    return Report("stockade_targorr_test");
}

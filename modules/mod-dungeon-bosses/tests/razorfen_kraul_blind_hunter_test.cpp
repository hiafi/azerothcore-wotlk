// Host tests for BlindHunterLogic.h and boss_blind_hunter_rework.cpp (D7, the Blind Hunter, the 30% rare, "Screech";
// handoff section 3.5 D7 digest, 3.6, 3.9 row 8, section 7 #8, #17, #22, #33, #34): the spell slice and the tags, the
// spec's numbers and the teaching ladder, the cycle's clock (undisturbed, late, a bar that fails), the strike ledger
// (one hit a player a Screech), the dive's aim, the haste stacks, Lost's ring, the rule 18 and rule 90 fight numbers,
// the normal health against the HealthModifier, and the source's rules (the kit's bar latch, the strict HoldStill on
// heroic only, the lane charge, NoAssist, no roll of his own, the Lost ring walk).
#include "../src/RazorfenKraul/BlindHunterLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace RazorfenKraulBlindHunter;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    void TestSlicesAndTags()
    {
        CHECK(RazorfenKraulRework::kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(RazorfenKraulRework::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == RazorfenKraulRework::kSpellsBlindHunter.first);
        CHECK(kSpellSlice.last == RazorfenKraulRework::kSpellsBlindHunter.last);
        CHECK(kSpellSlice.first == 220710 && kSpellSlice.last == 220729);
        CHECK(SPELL_SCREECH == 220710 && SPELL_DIVE_LOOK == 220711 && SPELL_DIVE_HIT == 220712);
        CHECK(SPELL_LOST == 220713 && SPELL_SENSES == 220714 && SPELL_SHOCK == 220715);
        CHECK(kSpellsUsed <= kSpellSlice.Size() && kSpellsUsed == 6);
        for (std::uint32_t id : { std::uint32_t(SPELL_SCREECH), std::uint32_t(SPELL_DIVE_LOOK),
            std::uint32_t(SPELL_DIVE_HIT), std::uint32_t(SPELL_LOST), std::uint32_t(SPELL_SENSES),
            std::uint32_t(SPELL_SHOCK) })
            CHECK(kSpellSlice.Contains(id));
        CHECK(kSlot == RazorfenKraulRework::BOSS_BLIND_HUNTER && kSlot == 7);
        CHECK(RazorfenKraulRework::NPC_BLIND_HUNTER == 4425);
        CHECK(std::string(RazorfenKraulRework::kBossKeys[RazorfenKraulRework::BOSS_BLIND_HUNTER]) == "hunter");
        // G1's row 8 block (tags 820-829): the live fight posts 820; 821 is the drill's group tag only.
        CHECK(TAG_SCREECH == 820 && TAG_BAR_MUST_LAND == 821);
        CHECK(TAG_SCREECH >= 820 && TAG_SCREECH <= 829 && TAG_BAR_MUST_LAND >= 820 && TAG_BAR_MUST_LAND <= 829);
        CHECK(TEXT_SCREECH == 0);
    }

    void TestHealth()
    {
        // The normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and
        // the heroic table (handoff 3.6: 34,000 normal, 250,000 heroic).
        double const built = std::ceil(double(RazorfenKraulRework::kBaseHealthWarrior27)
            * double(RazorfenKraulRework::HealthModifier::kBlindHunter));
        CHECK(std::fabs(built - double(RazorfenKraulRework::Health::kBlindHunter.normal)) <= 5.0);
        CHECK(RazorfenKraulRework::Health::kBlindHunter.normal == 34000);
        CHECK(RazorfenKraulRework::Health::kBlindHunter.heroic == 250000);
        CHECK(RazorfenKraulRework::Health::kBlindHunter.heroic > RazorfenKraulRework::Health::kBlindHunter.normal);
    }

    void TestSpecNumbers()
    {
        // Build spec: Screech first at 8 s, every 12 s (heroic 8 to 14 s), a 2 s bar then a 2 s window, 40% (heroic
        // 70%) and Weakened; Lost 25% more damage for 4 s; heroic 20% haste a landed dive; Shock 6 to 9 s, 7%
        // (heroic 25%, section 7 #33).
        CHECK(Tune::kFirstScreechMs == 8000);
        CHECK(Tune::kScreechMinMs(false) == 12000 && Tune::kScreechMaxMs(false) == 12000);
        CHECK(Tune::kScreechMinMs(true) == 8000 && Tune::kScreechMaxMs(true) == 14000);
        CHECK(Tune::kScreechBarMs == 2000 && Tune::kWindowMs == 2000);
        CHECK(Tune::kDivePct(false) == 40.f && Tune::kDivePct(true) == 70.f);
        CHECK(Tune::kLostMs == 4000 && Tune::kLostTakenPct == 25.f);
        CHECK(Tune::kHastePctPerStack == 20 && Tune::kHasteStackCeiling == 255);
        CHECK(Tune::kShockMinMs == 6000 && Tune::kShockMaxMs == 9000 && Tune::kShockRangeYd == 30.f);
        CHECK(Tune::kFirstShockMinMs == 3000 && Tune::kFirstShockMaxMs == 5000);
        CHECK(Tune::kShockPct(false) == 7.f && Tune::kShockPct(true) == 25.f);
        // The stock Shock (109 to 117, mean 113) is 6.9% of the level 27 non-tank row of 1,644.
        CHECK(std::fabs(113.f / 1644.f * 100.f - Tune::kShockPct(false)) < 0.5f);
        // Rule 81: the bar clears the floor and the normal dive sits on the ladder.
        CHECK(Tune::kScreechBarMs >= RazorfenKraulRework::kWarnFloorMs);
        CHECK(LadderMaxPct(1000) == 20.f && LadderMaxPct(1500) == 30.f && LadderMaxPct(2000) == 40.f
            && LadderMaxPct(3000) == 50.f && LadderMaxPct(500) == 0.f);
        CHECK(Tune::kDivePct(false) <= LadderMaxPct(Tune::kScreechBarMs));
        // Heroic is stronger than normal on every value.
        CHECK(Tune::kDivePct(true) > Tune::kDivePct(false) && Tune::kShockPct(true) > Tune::kShockPct(false));
        CHECK(Tune::kScreechMinMs(true) < Tune::kScreechMinMs(false));
        // The cycle fits inside the shortest period of either difficulty.
        CHECK(CycleMs() == 8000);
        CHECK(CycleMs() <= Tune::kScreechMinMs(true) && CycleMs() <= Tune::kScreechMinMs(false));
        // The first Shock lands before the first Screech (the stock SmartAI's 3 to 5 s).
        CHECK(Tune::kFirstShockMaxMs < Tune::kFirstScreechMs);
        // Rule 91: the dive stops short of the player and runs at a speed worth a charge.
        CHECK(Tune::kDiveStopShortYd > 0.f && Tune::kDiveSpeedYdPerSec >= 7.f);
        CHECK(Tune::kDiveSlackMs >= 500 && Tune::kRetryMs >= 500);
    }

    void TestPeriodPicks()
    {
        CHECK(NextDue(8000, 8000, 12000) == 20000);
        CHECK(NextDue(8000, 20000, 12000) == 26000);     // a very late beat: now + period / 2, never starved
        CHECK(PickMs(6000, 9000, 0.f) == 6000 && PickMs(6000, 9000, 0.999999f) == 9000);
        CHECK(PickMs(6000, 9000, -1.f) == 6000 && PickMs(6000, 9000, 2.f) == 9000);
        for (float r = 0.f; r < 1.f; r += 0.01f)
        {
            std::uint32_t const normal = ScreechPeriodMs(false, r);
            std::uint32_t const heroic = ScreechPeriodMs(true, r);
            CHECK(normal == 12000);
            CHECK(heroic >= 8000 && heroic <= 14000);
        }
        CHECK(ScreechPeriodMs(true, 0.f) == 8000 && ScreechPeriodMs(true, 0.999999f) == 14000);
    }

    struct Played
    {
        std::vector<std::uint64_t> starts;      // the bar starts
        std::uint32_t losts = 0;
    };

    // Plays the clock the way the fight does, one tick at a time. `failEvery`: every Nth Screech has a mover (the
    // window closes with hits, no Lost); the others close empty and go to Lost.
    Played Play(bool heroic, std::uint64_t endMs, std::uint32_t tickMs, std::uint32_t failEvery, float roll)
    {
        Played out;
        Clock clock;
        clock.Arm(0, Tune::kFirstShockMinMs);
        std::uint32_t n = 0;
        for (std::uint64_t now = 0; now <= endMs; now += tickMs)
        {
            switch (clock.stage)
            {
                case Stage::Melee:
                    if (clock.ScreechDue(now))
                    {
                        out.starts.push_back(now);
                        clock.BeginBar(now, ScreechPeriodMs(heroic, roll));
                        ++n;
                    }
                    break;
                case Stage::Bar:
                    if (now >= clock.barEnd)
                        clock.BarLanded();
                    break;
                case Stage::Window:
                    if (now >= clock.windowEnd)
                    {
                        if (failEvery && n % failEvery == 0)
                            clock.Release();
                        else
                        {
                            clock.BeginLost(now);
                            ++out.losts;
                        }
                    }
                    break;
                case Stage::Lost:
                    if (clock.LostOver(now))
                        clock.Release();
                    break;
            }
        }
        return out;
    }

    void TestClock()
    {
        // Normal on time: 8, 20, 32 ... a fixed 12 s from each due time.
        Played const normal = Play(false, 130000, 100, 0, 0.f);
        CHECK(normal.starts.size() == 11);
        CHECK(normal.starts.front() == 8000);
        for (std::size_t i = 1; i < normal.starts.size(); ++i)
            CHECK(normal.starts[i] - normal.starts[i - 1] == 12000);
        CHECK(normal.losts >= 10);
        // Heroic at the shortest period (8 s): Lost ends first, then the bar starts on the next tick.
        Played const quick = Play(true, 130000, 100, 0, 0.f);
        CHECK(quick.starts.front() == 8000);
        for (std::size_t i = 1; i < quick.starts.size(); ++i)
        {
            std::uint64_t const gap = quick.starts[i] - quick.starts[i - 1];
            CHECK(gap >= CycleMs() && gap <= 8200);
        }
        // Heroic at the longest period (14 s).
        Played const slow = Play(true, 130000, 100, 0, 0.999999f);
        for (std::size_t i = 1; i < slow.starts.size(); ++i)
            CHECK(slow.starts[i] - slow.starts[i - 1] == 14000);
        // Windows with movers (no Lost) keep the same cadence.
        Played const moved = Play(false, 130000, 100, 1, 0.f);
        CHECK(moved.losts == 0 && moved.starts == normal.starts);
        // Coarse ticks (a laggy server, 700 ms): a beat is late and the next one is never starved nor early.
        Played const late = Play(false, 130000, 700, 0, 0.f);
        CHECK(late.starts.size() >= 9);
        for (std::size_t i = 1; i < late.starts.size(); ++i)
            CHECK(late.starts[i] - late.starts[i - 1] >= 6000);
        // The stage gates: Busy while a bar, a window or Lost runs; Screech and Shock only in melee.
        Clock clock;
        clock.Arm(0, 4000);
        CHECK(!clock.Busy() && clock.Armed() && !clock.ScreechDue(7999) && clock.ScreechDue(8000));
        CHECK(!clock.ShockDue(3999) && clock.ShockDue(4000));
        clock.BeginBar(8000, 12000);
        CHECK(clock.Busy() && !clock.ScreechDue(30000) && !clock.ShockDue(30000) && clock.screeches == 1);
        CHECK(clock.barEnd == 10000 && clock.windowEnd == 12000 && clock.screechDue == 20000);
        CHECK(!clock.WindowOpen(10500));     // still the bar
        clock.BarLanded();
        CHECK(clock.WindowOpen(10500) && clock.WindowOpen(11999) && !clock.WindowOpen(12000));
        clock.BeginLost(12000);
        CHECK(clock.Busy() && !clock.LostOver(15999) && clock.LostOver(16000));
        clock.Release();
        CHECK(!clock.Busy() && !clock.ScreechDue(19999) && clock.ScreechDue(20000));
        // A bar that did not land: no window, the Screech again after the retry, the count back.
        clock.BeginBar(20000, 12000);
        CHECK(clock.screeches == 2);
        clock.BarFailed(20500, Tune::kRetryMs);
        CHECK(!clock.Busy() && clock.screeches == 1 && clock.screechDue == 21500 && clock.windowEnd == 0);
        clock.BarLanded();     // not in a bar: nothing changes
        CHECK(clock.stage == Stage::Melee);
        clock.Disarm();
        CHECK(!clock.Armed() && !clock.ScreechDue(100000) && !clock.ShockDue(100000));
        // Shock's own beat: its own gap after the last one.
        Clock shock;
        shock.Arm(0, 4000);
        shock.ShockFired(4000, 7000);
        CHECK(!shock.ShockDue(10999) && shock.ShockDue(11000));
    }

    void TestLedger()
    {
        StrikeLedger ledger;
        CHECK(ledger.Queue(11) && ledger.Queue(22) && !ledger.Queue(11));      // once in the queue
        CHECK(ledger.Queued() == 2);
        CHECK(ledger.NextDive() == 11 && ledger.NextDive() == 22 && ledger.NextDive() == 0);
        CHECK(ledger.Strike(11) && !ledger.Strike(11));                        // one hit a player a Screech
        CHECK(!ledger.Queue(11));                                              // a struck mover is never queued
        CHECK(ledger.Struck(11) && !ledger.Struck(22) && ledger.StruckCount() == 1);
        // A struck mover leaves the queue (a close strike, or the resolve got there first).
        CHECK(ledger.Queue(33) && ledger.Queue(44));
        CHECK(ledger.Strike(33));
        CHECK(ledger.NextDive() == 44);
        // The resolve's hits: those no dive reached, in order, without repeats.
        std::vector<std::uint64_t> const hits{ 11, 22, 55, 22, 44 };
        std::vector<std::uint64_t> const unreached = ledger.Unreached(hits);
        CHECK(unreached.size() == 3 && unreached[0] == 22 && unreached[1] == 55 && unreached[2] == 44);
        for (std::uint64_t guid : unreached)
            CHECK(ledger.Strike(guid));
        CHECK(ledger.StruckCount() == 5 && ledger.Unreached(hits).empty());
        // A new Screech starts clean.
        ledger.Clear();
        CHECK(ledger.StruckCount() == 0 && ledger.Queued() == 0 && ledger.Queue(11));
    }

    void TestDiveAim()
    {
        Vec2 const from{ 0.f, 0.f };
        Vec2 const farMover{ 20.f, 0.f };
        Vec2 const nearMover{ 3.f, 0.f };
        Vec2 const edgeMover{ RazorfenKraulKit::kLaneMinYd + Tune::kDiveStopShortYd, 0.f };
        // Far: he runs and stops short, on the line to the mover.
        DiveAim const far = DiveAimAt(from, farMover, Tune::kDiveStopShortYd);
        CHECK(far.run && std::fabs(far.at.x - 18.5f) < 0.01f && std::fabs(far.at.y) < 0.01f);
        // Near (inside the shortest lane plus the stop): no run, the hit lands where he stands.
        DiveAim const nearAim = DiveAimAt(from, nearMover, Tune::kDiveStopShortYd);
        CHECK(!nearAim.run);
        DiveAim const edge = DiveAimAt(from, edgeMover, Tune::kDiveStopShortYd);
        CHECK(edge.run && std::fabs(DungeonKit::Distance(from, edge.at) - RazorfenKraulKit::kLaneMinYd) < 0.01f);
        // The lane the aim makes is never shorter than the kit's shortest lane (so it is never refused).
        for (float d = 5.f; d < 45.f; d += 1.f)
        {
            DiveAim const aim = DiveAimAt(from, Vec2{ 0.f, d }, Tune::kDiveStopShortYd);
            CHECK(aim.run);
            CHECK(DungeonKit::Distance(from, aim.at) >= RazorfenKraulKit::kLaneMinYd - 0.001f);
        }
        // His room's longest line is past the navmesh raycast (so the raycast is a real limit worth the plan's check).
        float const diagonal = std::hypot(2203.8f - 2156.8f, 1985.2f - 1943.8f);
        CHECK(diagonal > Tune::kDiveRayYd && Tune::kDiveRayYd >= 40.f);
    }

    void TestHaste()
    {
        // R-1-B Q2 B: a stack only for a landed dive, only on heroic.
        CHECK(SensesOnStrike(true, true) && !SensesOnStrike(true, false));
        CHECK(!SensesOnStrike(false, true) && !SensesOnStrike(false, false));
        CHECK(HasteStacksAfter(0, 1) == 1 && HasteStacksAfter(5, 3) == 8);
        CHECK(HasteStacksAfter(254, 1) == 255 && HasteStacksAfter(255, 1) == 255 && HasteStacksAfter(250, 40) == 255);
        CHECK(HastePct(1) == 20 && HastePct(5) == 100 && HastePct(0) == 0);
        // A 2 s swing at 1, 4 and 10 stacks.
        CHECK(std::fabs(SwingMs(2000.f, 1) - 1666.67f) < 0.5f);
        CHECK(std::fabs(SwingMs(2000.f, 4) - 1111.11f) < 0.5f);
        CHECK(std::fabs(SwingMs(2000.f, 10) - 666.67f) < 0.5f);
        CHECK(SwingMs(2000.f, 0) == 2000.f);
    }

    void TestLostRing()
    {
        Vec2 const center{ 2190.f, 1965.f };
        auto all = [](Vec2) { return true; };
        std::vector<Vec2> const full = LostLegs(center, Tune::kLostRingRadiusYd, Tune::kLostRingPoints, 0.3f, all);
        CHECK(full.size() == Tune::kLostRingPoints && LostCanCircle(full.size()));
        for (Vec2 const& p : full)
            CHECK(std::fabs(DungeonKit::Distance(center, p) - Tune::kLostRingRadiusYd) < 0.01f);
        // The room's east side: only the ring points inside the real arena stay.
        auto const room = RazorfenKraulRework::BlindHunterArena();
        float const z = RazorfenKraulRework::kBlindHunterSpot.z;
        auto inRoom = [&room, z](Vec2 p) { return room.Contains(p, z); };
        Vec2 const spot = RazorfenKraulRework::kBlindHunterSpot.XY();
        std::vector<Vec2> const wall = LostLegs(spot, Tune::kLostRingRadiusYd, Tune::kLostRingPoints, 0.f, inRoom);
        CHECK(!wall.empty() && wall.size() < Tune::kLostRingPoints);
        for (Vec2 const& p : wall)
            CHECK(room.Contains(p, z));
        CHECK(room.Contains(spot, z));     // the stock spawn lies inside his room (section 7 #22 A)
        // The room's middle: every point stays.
        Vec2 const mid{ 2180.f, 1964.f };
        CHECK(LostLegs(mid, Tune::kLostRingRadiusYd, Tune::kLostRingPoints, 0.f, inRoom).size()
            == Tune::kLostRingPoints);
        // Too few clean points: he stands (a logged state, not a wall walk).
        CHECK(!LostCanCircle(0) && !LostCanCircle(2) && LostCanCircle(3));
        CHECK(LostLegs(center, 5.f, 8, 0.f, [](Vec2) { return false; }).empty());
        // The legs wrap round the ring: a 4 s Lost with a leg every half second is one lap of eight points.
        CHECK(Tune::kLostMs / Tune::kLostLegMs == Tune::kLostRingPoints);
        for (std::size_t i = 0; i < 20; ++i)
            CHECK(DungeonKit::Distance(LostLegAt(full, i), full[i % full.size()]) < 0.001f);
        CHECK(LostLegAt(std::vector<Vec2>(), 3).x == 0.f);
    }

    void TestFightNumbers()
    {
        // Rule 18: the spec's group DPS (433 normal, 4,625 heroic, uptime 0.9) and the bots' about half.
        std::uint32_t const specNormal = FightMs(17000, kSpecGroupDps, kUptime);       // the spec's 17,000
        std::uint32_t const builtNormal = FightMs(RazorfenKraulRework::Health::kBlindHunter.normal,
            static_cast<std::uint32_t>(kSpecGroupDps * kBotThroughput), kUptime);       // built x2.0, bots at half
        std::uint32_t const specHeroic = FightMs(RazorfenKraulRework::Health::kBlindHunter.heroic,
            kSpecGroupDpsHeroic, kUptime);
        std::uint32_t const botHeroic = FightMs(RazorfenKraulRework::Health::kBlindHunter.heroic,
            static_cast<std::uint32_t>(kSpecGroupDpsHeroic * kBotThroughput), kUptime);
        CHECK(specNormal >= 43000 && specNormal <= 44500);       // the spec's "about 45 sec"
        CHECK(specHeroic >= 59000 && specHeroic <= 61000);       // the spec's "about 60 sec"
        CHECK(botHeroic >= 2 * specHeroic - 200 && botHeroic <= 2 * specHeroic + 200);
        CHECK(builtNormal >= 4 * specNormal - 1000);             // x2.0 health at half the damage: four times
        // Screeches begun: first at 8 s, then every period.
        CHECK(ScreechesIn(7999, 12000) == 0 && ScreechesIn(8000, 12000) == 1 && ScreechesIn(20000, 12000) == 2);
        CHECK(ScreechesIn(specNormal, 12000) == 3);
        CHECK(ScreechesIn(builtNormal, 12000) >= 13 && ScreechesIn(builtNormal, 12000) <= 15);
        CHECK(ScreechesIn(specHeroic, 8000) == 7);
        CHECK(ScreechesIn(botHeroic, 8000) == 15 && ScreechesIn(botHeroic, 11000) == 11);
        // Rule 90: the worst heroic haste (every player failing every Screech) against what the 5 players can do. An
        // upper bound since R-1-B Q2 B: only a mover the dive reached adds a stack (not one struck at the close).
        CHECK(WorstStacks(15, 5) == 75);
        CHECK(HastePct(WorstStacks(15, 5)) == 1500);
        CHECK(SwingMs(2000.f, WorstStacks(15, 5)) < 150.f);
        // The spec fight (60 s) with one mover a Screech: 7 stacks, +140%.
        CHECK(WorstStacks(7, 1) == 7 && HastePct(7) == 140);
        // The ceiling is the client's counter and is reached only by 255 landed dives.
        CHECK(WorstStacks(60, 5) == Tune::kHasteStackCeiling);
    }

    void TestSource()
    {
        std::string const cpp = ReadFile(SourceDir() / "boss_blind_hunter_rework.cpp");
        CHECK(!cpp.empty());
        // Rule 29: NoAssist before UpdateVictim in UpdateAI.
        std::size_t const update = cpp.find("void UpdateAI(");
        std::size_t const assist = cpp.find("RazorfenKraulRework::NoAssist(me);", update);
        std::size_t const victim = cpp.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && assist != std::string::npos && assist < victim);
        // Rule 86: the kit's bar latch, never a per-boss copy: one bar through it, checked every tick, both hooks.
        CHECK(Count(cpp, "DungeonKit::BarLatch _bars;") == 1);
        CHECK(Count(cpp, "_bars.Start(me, me, kScreechBar)") == 1);
        CHECK(Count(cpp, "_bars.Check(me)") == 1);
        CHECK(Count(cpp, "_bars.OnSpellCast(me, spell)") == 1 && Count(cpp, "_bars.OnSpellFailed(me, spell)") == 1);
        CHECK(Count(cpp, "_bars.Cancel(me)") == 1 && Count(cpp, "_bars.Reset()") == 1);
        CHECK(Count(cpp, ".kickable = false") == 1);
        // R-1-B Q2 B: only the dive's own strike passes `dove`; the other four reasons strike with no stack.
        CHECK(Count(cpp, "target, \"dive\", true);") == 1 && Count(cpp, "if (SensesOnStrike(_heroic, dove))") == 1);
        CHECK(Count(cpp, "if (_heroic)\n            stacks = AddSenses();") == 0 && Count(cpp, "AddSenses();") == 1);
        CHECK(Count(cpp, "_barSpell") == 0);
        // The registry HoldStill is the one mechanic; the strict form only on heroic (section 7 #34).
        CHECK(Count(cpp, "Mechanic::HoldStill(") == 1 && Count(cpp, "TAG_SCREECH") >= 2);
        std::size_t const strict = cpp.find(".Strict()");
        CHECK(strict != std::string::npos && Count(cpp, ".Strict()") == 1);
        std::size_t const guard = cpp.rfind("if (_heroic)", strict);
        CHECK(guard != std::string::npos && strict - guard < 120);
        CHECK(Count(cpp, ".Weakened()") == 0);     // BM-R1: it does not fit a HoldStill; the script adds the stack
        CHECK(Count(cpp, "BossMechanics::Weakened::AddStack(player)") == 1);
        // The failure callback queues only (rule 11): it never registers a mechanic, casts or strikes.
        std::size_t const failure = cpp.find("OnScreechFailure()\n");
        std::size_t const drain = cpp.find("void DrainFailures()");
        CHECK(failure != std::string::npos && drain != std::string::npos && failure < drain);
        std::string const callback = cpp.substr(failure, drain - failure);
        CHECK(Count(callback, "Mechanic::") == 0 && Count(callback, "CastSpell") == 0
            && Count(callback, "Strike(") == 0 && Count(callback, "_failures.push_back(ev.player)") == 1);
        // The dive is the kit's lane charge (IGNORE_PATHFINDING set and cleared there, rule 91), stopped on every exit.
        CHECK(Count(cpp, "UNIT_STATE_IGNORE_PATHFINDING") == 0 && Count(cpp, "MoveCharge") == 0);
        CHECK(Count(cpp, "_lane.Launch(me, plan, _laneSpec)") == 1 && Count(cpp, "_lane.Stop(me)") == 1);
        CHECK(Count(cpp, "_lane.Update(me, diff)") == 1 && Count(cpp, "_lane.MovementInform(type, id)") == 1);
        CHECK(Count(cpp, "_laneSpec.room = &_room;") == 1);
        // The hit is the script's exact amount on the reference row (tank row on the tank, rule 93), Shock the same.
        CHECK(Count(cpp, "DungeonKit::RefFlatOn(me, player, pct)") == 1);
        CHECK(Count(cpp, "DungeonKit::RefFlatOn(me, target, pct)") == 1);
        CHECK(Count(cpp, "SPELLVALUE_BASE_POINT0") == 2);
        CHECK(Count(cpp, "RandomPlayer(me, Tune::kShockRangeYd)") == 1);       // the tank included
        // No roll of his own, the loot and hard mode bits untouched; the roll hold comes after _Reset.
        CHECK(Count(cpp, "SetHardModeLoot") == 0 && Count(cpp, "RollOnce") == 0);
        std::size_t const reset = cpp.find("_Reset();");
        std::size_t const hold = cpp.find("HoldAbsentRoll();");
        CHECK(reset != std::string::npos && hold != std::string::npos && reset < hold);
        CHECK(Count(cpp, "RareDespawnNow(roll, SlotState(instance, BOSS_BLIND_HUNTER)") == 1);
        // Lost's ring is the clean filter's (room and floor), walked by timed legs, combat movement given back.
        CHECK(Count(cpp, "_clean.Clean(me, ") == 1 && Count(cpp, "MovePoint(kLostPointId") == 1);
        CHECK(Count(cpp, "SetCombatMovement(false)") == 1);
        CHECK(Count(cpp, "SetCombatMovement(_lostPrevCombatMovement)") == 1);
        // Cleanup is the one place that undoes a pull (reset, evade, death, a new pull): every aura, mover, handle.
        std::size_t const cleanup = cpp.find("void Cleanup()");
        CHECK(cleanup != std::string::npos);
        std::string const body = cpp.substr(cleanup, 1400);
        CHECK(Count(body, "_bars.Cancel(me)") == 1 && Count(body, "_lane.Stop(me)") == 1
            && Count(body, "RestoreCombatMovement()") == 1);
        CHECK(Count(body, "RemoveAurasDueToSpell(SPELL_LOST)") == 1
            && Count(body, "RemoveAurasDueToSpell(SPELL_SENSES)") == 1);
        CHECK(Count(body, "Mechanic::Cancel(me, _screech)") == 1 && Count(body, "_arena.Reset()") == 1);
        // The emote (type 41) is text group 0.
        CHECK(Count(cpp, "Talk(TEXT_SCREECH)") == 1);
        // One INFO line per firing: the key is the instance's boss key and the dbtest table's.
        CHECK(Count(cpp, "char constexpr kKey[] = \"hunter\";") == 1);
        CHECK(Count(cpp, "RegisterBoss(kKey, TestCommands())") == 1);
        CHECK(Count(cpp, "OnBossPull(me, kKey)") == 1);
        // Heroic numbers only behind the map's difficulty.
        CHECK(Count(cpp, "_heroic = IsHeroicMap(me);") == 1);
    }
}

int main()
{
    TestSlicesAndTags();
    TestHealth();
    TestSpecNumbers();
    TestPeriodPicks();
    TestClock();
    TestLedger();
    TestDiveAim();
    TestHaste();
    TestLostRing();
    TestFightNumbers();
    TestSource();
    return Report("razorfen_kraul_blind_hunter_test");
}

// Host tests for AggemLogic.h (Razorfen Kraul D3, Aggem Thorncurse): the slice, the slot and the health (S0's stub
// checks), the Build spec's numbers, the 75 s timeline (S:478-480), Thorncurse's percents and stacks, one thorn tick
// (friends, carriers on each other, the carrier itself on heroic, boars, lethal thorn kills and heroic cleanses), the
// heroic spread by contact, the boar's lane clock, the heroic damage cut with the thorns' budget, the bots' Stack
// anchor, the summon cap, the tags against drill row 4, and source pins on boss_aggem_thorncurse_rework.cpp (the kit's
// latch, LaneCharge and SummonSet, no local latch, every exit cleans up, the held dispel and the target priority).
#include "../src/RazorfenKraul/AggemLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;
using namespace RazorfenKraulAggem;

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
            / "boss_aggem_thorncurse_rework.cpp");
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
        CHECK(kSpellSlice.first == kSpellsAggem.first);
        CHECK(kSpellSlice.last == kSpellsAggem.last);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_AG_THORNCURSE == 220550 && SPELL_AG_SPIRIT_HIDE == 220563);
        CHECK(kSlot == BOSS_AGGEM);
        double const built = std::ceil(double(kBaseHealthPaladin27) * double(HealthModifier::kAggem));
        CHECK(std::fabs(built - double(Health::kAggem.normal)) <= 5.0);
        CHECK(Health::kAggem.normal == 56001 && Health::kAggem.heroic == 430000);   // s3.6 (x2.0 on 28,000)
        CHECK(Health::kBoarSpirit.normal == 4000 && Health::kBoarSpirit.heroic == 60000);
        CHECK(ThornSpell(false) == SPELL_AG_THORNCURSE && ThornSpell(true) == SPELL_AG_THORNCURSE_H);
    }

    void TestTags()
    {
        // drill row 4 (G1: kRfkTagAgThorns 780, kRfkTagAgLane 781, kRfkTagAgOnBoar 782)
        CHECK(TAG_AG_THORNS == 780 && TAG_AG_LANE == 781 && TAG_AG_ON_BOAR == 782);
        CHECK(kTagFirst == 780 && kTagLast == 789);
        for (std::uint32_t tag : { std::uint32_t(TAG_AG_THORNS), std::uint32_t(TAG_AG_LANE),
            std::uint32_t(TAG_AG_ON_BOAR), std::uint32_t(TAG_AG_SUMMON_BAR) })
            CHECK(tag >= kTagFirst && tag <= kTagLast && kDrillTagBlock.Contains(tag));
        CHECK(kTextCount == 4 && YELL_AG_DEATH == 3);
    }

    void TestNumbers()
    {
        using namespace Tune;
        CHECK(kCurseFirstMs == 8000 && kCurseEveryMs == 20000 && kCurseNormalMs == 12000);
        CHECK(Near(kThornYd, 5.f) && kThornTickMs == 1000);
        CHECK(Near(kFriendPct(false), 8.f) && Near(kFriendPct(true), 10.f));
        CHECK(Near(kBoarPct(false), 20.f) && Near(kBoarPct(true), 20.f));
        CHECK(kStackEveryMs == 4000 && Near(kFriendPerStackPct, 2.f) && Near(kSelfPerStackPct, 1.f)
            && Near(kBoarPerStackPct, 5.f));
        CHECK(kSpreadTicks == 2);
        CHECK(kSummonCastMs == 1500 && kSummonEveryMs(false) == 15000 && kSummonEveryMs(true) == 12000);
        CHECK(kBoarCapNormal == 3);
        CHECK(kLaneWarnMs == 2500 && kLaneEveryMs == 8000 && kDazeMs == 3000 && Near(kLaneWidthYd, 4.f));
        CHECK(Near(kLanePct(false), 40.f) && Near(kLanePct(true), 60.f));
        CHECK(Near(kHoofPct(false), 3.f) && Near(kHoofPct(true), 5.f));
        CHECK(Near(kBoarOtherTakenPct(false), 100.f) && Near(kBoarOtherTakenPct(true), 25.f));
        CHECK(Near(kTwoCarriersBelowPct, 50.f));
        CHECK(kLaneWarnMs >= Tune::kWarningFloorMs && kSummonCastMs >= Tune::kWarningFloorMs);
    }

    // S:478-480: boars at 0, 15, 30, 45, 60; curses at 8, 28, 48, 68 in a 75 s fight; every curse with a boar out.
    void TestTimeline()
    {
        std::vector<std::uint64_t> boars;
        for (std::uint64_t due = 0; due < 75000; due = NextBeat(due, due, Tune::kSummonEveryMs(false)))
            boars.push_back(due);
        CHECK((boars == std::vector<std::uint64_t>{ 0, 15000, 30000, 45000, 60000 }));
        std::vector<std::uint64_t> curses;
        for (std::uint64_t due = Tune::kCurseFirstMs; due < 75000; due = NextBeat(due, due, Tune::kCurseEveryMs))
            curses.push_back(due);
        CHECK((curses == std::vector<std::uint64_t>{ 8000, 28000, 48000, 68000 }));
        for (std::uint64_t c : curses)
            CHECK(c > boars.front() + Tune::kSummonCastMs);
        // a late beat is never starved (RB-17)
        CHECK(NextBeat(8000, 9000, 20000) == 28000);
        CHECK(NextBeat(8000, 40000, 20000) == 50000);
        // two carriers from 50%
        CHECK(CursesPerCast(100.f) == 1 && CursesPerCast(50.f) == 1 && CursesPerCast(49.9f) == 2);
    }

    void TestStacksAndPcts()
    {
        CHECK(GainedStacks(false, 40000) == 0);
        CHECK(GainedStacks(true, 3999) == 0 && GainedStacks(true, 4000) == 1);
        CHECK(GainedStacks(true, 8000) == 2);       // S:500 "within about 8 sec (2 stacks, 2% per sec to itself)"
        CHECK(GainedStacks(true, 40000) == 10);     // S:501 "at 10 stacks after 40 sec"
        CHECK(AuraCount(0) == 1 && AuraCount(10) == 11 && AuraCount(1000) == Tune::kAuraStackCeiling);
        ThornPcts const n = ThornPctsFor(false, 7);
        CHECK(Near(n.friendPct, 8.f) && Near(n.selfPct, 0.f) && Near(n.boarPct, 20.f));
        ThornPcts const h0 = ThornPctsFor(true, 0);
        CHECK(Near(h0.friendPct, 10.f) && Near(h0.selfPct, 0.f) && Near(h0.boarPct, 20.f));
        ThornPcts const h2 = ThornPctsFor(true, 2);
        CHECK(Near(h2.friendPct, 14.f) && Near(h2.selfPct, 2.f) && Near(h2.boarPct, 30.f));
        ThornPcts const h10 = ThornPctsFor(true, 10);
        CHECK(Near(h10.friendPct, 30.f) && Near(h10.selfPct, 10.f) && Near(h10.boarPct, 70.f));
    }

    ThornPlayer P(std::uint64_t id, float x, float y, bool carrier = false, std::uint32_t gained = 0, float z = 70.f)
    {
        ThornPlayer p;
        p.id = id;
        p.at = { x, y };
        p.z = z;
        p.carrier = carrier;
        p.gained = gained;
        return p;
    }

    ThornBoar B(std::uint64_t id, float x, float y, std::uint32_t health, std::uint32_t maxHealth = 4000)
    {
        ThornBoar b;
        b.id = id;
        b.at = { x, y };
        b.z = 70.f;
        b.health = health;
        b.maxHealth = maxHealth;
        return b;
    }

    std::size_t CountKind(ThornTick const& t, ThornKind kind)
    {
        std::size_t n = 0;
        for (ThornHit const& h : t.hits)
            n += h.kind == kind ? 1 : 0;
        return n;
    }

    void TestThornTickNormal()
    {
        // a carrier at the origin; a friend at 4 yd (hit), one at 6 yd (safe), one at 4 yd but 6 yd below (safe)
        std::vector<ThornPlayer> players{ P(1, 0, 0, true), P(2, 4, 0), P(3, 6, 0), P(4, 0, 4, false, 0, 64.f) };
        std::vector<ThornBoar> boars{ B(10, 3, 3, 4000), B(11, 10, 0, 4000) };
        ThornTick const t = ResolveThorns(false, players, boars);
        CHECK(CountKind(t, ThornKind::Friend) == 1);
        CHECK(CountKind(t, ThornKind::Self) == 0);
        CHECK(CountKind(t, ThornKind::Boar) == 1);
        for (ThornHit const& h : t.hits)
        {
            if (h.kind == ThornKind::Friend)
                CHECK(h.target == 2 && h.carrier == 1 && Near(h.pct, 8.f));
            if (h.kind == ThornKind::Boar)
                CHECK(h.target == 10 && h.amount == 800 && !h.lethal);   // 20% of 4,000
        }
        CHECK(t.kills.empty() && t.cleansed.empty());
        CHECK(t.touched.size() == 1 && t.touched.count(2) == 1);
        // the boar dies in 5 ticks beside one carrier (S:463 "dead in 5 sec")
        std::uint32_t health = 4000;
        int ticks = 0;
        while (health > 0 && ticks < 10)
        {
            ThornTick const k = ResolveThorns(false, { P(1, 0, 0, true) }, { B(10, 3, 0, health) });
            ++ticks;
            health = k.kills.empty() ? health - 800 : 0;
            if (!k.kills.empty())
            {
                CHECK(k.kills.front().boar == 10 && k.kills.front().carriers.size() == 1);
                CHECK(k.cleansed.empty());      // normal: no cleanse (the curse ends after 12 s)
            }
        }
        CHECK(ticks == 5);
    }

    void TestTwoCarriers()
    {
        // two carriers 4 yd apart hurt each other (S:465); both on one boar from opposite sides, 10 yd apart (S:503)
        ThornTick const t = ResolveThorns(false, { P(1, 0, 0, true), P(2, 4, 0, true) }, {});
        CHECK(CountKind(t, ThornKind::Friend) == 2);
        CHECK(t.touched.empty());       // carriers are not "touched" (they carry already)
        ThornTick const s = ResolveThorns(true, { P(1, -5, 0, true), P(2, 5, 0, true) }, { B(10, 0, 0, 1000, 60000) });
        CHECK(CountKind(s, ThornKind::Friend) == 0);
        CHECK(CountKind(s, ThornKind::Boar) == 1);  // the first carrier's 12,000 kills it; the second hits nothing
        CHECK(s.kills.size() == 1 && s.kills.front().carriers.size() == 1);
        ThornTick const both = ResolveThorns(true, { P(1, -5, 0, true), P(2, 5, 0, true) },
            { B(10, 0, 0, 20000, 60000) });
        CHECK(both.kills.size() == 1 && both.kills.front().carriers.size() == 2);
        CHECK(both.cleansed.size() == 2);   // heroic: both carriers cleansed by the one kill
    }

    void TestThornTickHeroic()
    {
        // heroic, a carrier with 2 gained stacks: friends 14%, itself 2%, boars 30%
        ThornTick const t = ResolveThorns(true, { P(1, 0, 0, true, 2), P(2, 3, 0) }, { B(10, 0, 3, 60000, 60000) });
        CHECK(CountKind(t, ThornKind::Self) == 1);
        for (ThornHit const& h : t.hits)
        {
            if (h.kind == ThornKind::Friend)
                CHECK(Near(h.pct, 14.f));
            if (h.kind == ThornKind::Self)
                CHECK(h.target == 1 && Near(h.pct, 2.f));
            if (h.kind == ThornKind::Boar)
                CHECK(h.amount == 18000);
        }
        // no self hit at 0 gained stacks
        CHECK(CountKind(ResolveThorns(true, { P(1, 0, 0, true, 0) }, {}), ThornKind::Self) == 0);
        // a dead boar (health 0) is never hit or "killed" again
        ThornTick const dead = ResolveThorns(true, { P(1, 0, 0, true) }, { B(10, 1, 0, 0, 60000) });
        CHECK(dead.hits.empty() && dead.kills.empty());
    }

    void TestSpreadByContact()
    {
        std::map<std::uint64_t, std::uint32_t> inRow;
        CHECK(StepContact(inRow, { 2, 3 }).empty());
        CHECK(inRow.size() == 2);
        std::vector<std::uint64_t> const spread = StepContact(inRow, { 2 });     // 2 again: cursed; 3 stepped out
        CHECK(spread.size() == 1 && spread.front() == 2);
        CHECK(inRow.empty());
        CHECK(StepContact(inRow, { 3 }).empty());       // 3 starts over
        CHECK(StepContact(inRow, {}).empty() && inRow.empty());
        CHECK(StepContact(inRow, { 3 }).empty());
    }

    void TestBoarCycle()
    {
        CHECK(BoarCycle::FirstMark(1000) == 3000);
        CHECK(BoarCycle::LaunchAt(3000) == 5500);
        CHECK(BoarCycle::DazeEnd(7100) == 10100);
        CHECK(BoarCycle::NextMark(3000, 7100) == 11000);         // 8 s after the mark
        CHECK(BoarCycle::NextMark(3000, 9000) == 12000);         // never inside the daze
        // a 39 yd lane at 24 yd/s: about 1.6 s of run, so a boar stands from about 4.1 s to 8 s after its mark
        float const runMs = 39.f / Tune::kChargeSpeed * 1000.f;
        CHECK(runMs > 1500.f && runMs < 1700.f);
        CHECK(Tune::kLaneWarnMs + std::uint32_t(runMs) + Tune::kDazeMs < Tune::kLaneEveryMs);
    }

    void TestBoarTaken()
    {
        std::uint32_t budget = 0;
        CHECK(BoarTaken(false, 1000, budget) == 1000);
        CHECK(BoarTaken(true, 1000, budget) == 250);            // 75% less from anything but thorns
        budget = 12000;
        CHECK(BoarTaken(true, 12000, budget) == 12000 && budget == 0);  // the thorns pass whole
        budget = 500;
        CHECK(BoarTaken(true, 1500, budget) == 500 + 250 && budget == 0);
        budget = 800;
        CHECK(BoarTaken(false, 800, budget) == 800 && budget == 0);     // normal spends the budget too
    }

    void TestStackBoarAndCap()
    {
        std::vector<StackBoar> boars{ { { 10.f, 0.f }, true }, { { 2.f, 0.f }, false }, { { 5.f, 0.f }, true } };
        CHECK(!PickStackBoar(boars, {}));
        std::optional<std::size_t> const pick = PickStackBoar(boars, { { 0.f, 0.f } });
        CHECK(pick && *pick == 2);      // the nearest standing one (the charging one at 2 yd is skipped)
        CHECK(!PickStackBoar({ { { 1.f, 0.f }, false } }, { { 0.f, 0.f } }));
        CHECK(SummonAllowed(false, 2) && !SummonAllowed(false, 3));
        CHECK(SummonAllowed(true, 3) && SummonAllowed(true, Tune::kBoarCeiling - 1)
            && !SummonAllowed(true, Tune::kBoarCeiling));
        // registry budget (rule 49): a lane per boar plus one Spread and one Stack, far under 256
        CHECK(Tune::kBoarCeiling + 2 < 256);
    }

    // Rule 18 (s3.6): the boars against the spec's group DPS and the bots' measured throughput (about half).
    void TestRule18()
    {
        double const specGroupDps = 433.0;
        double const botGroupDps = specGroupDps / 2.0;
        double const byHand = double(Health::kBoarSpirit.normal) / specGroupDps;
        CHECK(byHand > 9.0 && byHand < 9.5);                    // S:476 "about 10 sec ... by hand"
        CHECK(double(Health::kBoarSpirit.normal) / botGroupDps < 2 * Tune::kSummonEveryMs(false) / 1000.0);
        CHECK(100.0 / Tune::kBoarPct(false) == 5.0);            // 5 s beside one carrier, at any throughput
        // heroic by hand: 60,000 at a quarter of 4,625 is 52 s: the thorns are the way (ruling 16)
        CHECK(double(Health::kBoarSpirit.heroic) / (4625.0 * Tune::kBoarOtherTakenPct(true) / 100.0) > 50.0);
    }

    void TestSourcePins()
    {
        std::string const s = Script();
        CHECK(!s.empty());
        CHECK(Count(s, "RazorfenKraulRework::NoAssist(me);") == 2);
        // rule 86: the kit's latch, polled every tick before the gate; no local latch
        CHECK(Count(s, "DungeonKit::BarLatch _bars") == 1);
        CHECK(Count(s, "_bars.Check(me)") == 1 && Count(s, "_bars.OnSpellCast(me, spell)") == 1
            && Count(s, "_bars.OnSpellFailed(me, spell)") == 1);
        CHECK(s.find("_bars.Check(me)") < s.find("if (_bars.Busy(me))"));
        CHECK(Count(s, "IsSchoolLocked(") == 0 && Count(s, "\"bar-lost\"") == 0);
        // rule 87, W15: the boars in a SummonSet, despawned through it
        CHECK(Count(s, "RazorfenKraulKit::SummonSet _boars") == 1 && Count(s, "_boars.DespawnAll(me)") == 1);
        // rule 91: the lanes through the kit's LaneCharge (raycast and IGNORE_PATHFINDING there), stopped on every
        // exit of the boar
        CHECK(Count(s, "RazorfenKraulKit::LaneCharge _charge") == 1 && Count(s, "charge.PickAim(") == 1);
        CHECK(Count(s, "_charge.Stop(me)") == 1 && Count(s, "_charge.MovementInform(type, id)") == 1);
        CHECK(Count(s, "IGNORE_PATHFINDING") == 0);   // the kit sets and clears it
        // rule 89: one CleanSpot
        CHECK(Count(s, "RazorfenKraulKit::CleanSpot _clean") == 1);
        // RB-1: one Cleanup on reset, engage, evade and death
        CHECK(Count(s, "Cleanup();") == 4);
        // the bots: boars below him, the curse held, the tags
        CHECK(Count(s, "d.targets.emplace_back(uint32(NPC_BOAR_SPIRIT), int8(-1)") == 1);
        CHECK(Count(s, "BossMechanics::Condition::AnyOf({})") == 1);
        CHECK(Count(s, ".Tag(TAG_AG_THORNS)") == 1 && Count(s, ".Tag(TAG_AG_ON_BOAR)") == 1);
        CHECK(Count(s, "spec.strike.tag = TAG_AG_LANE") == 1);
        CHECK(Count(s, ".SelfTrigger(ThornSpell(_heroic), 1)") == 1);
        // the boar never melees
        std::size_t const boar = s.find("struct npc_rfk_boar_spirit_rework");
        std::size_t const boss = s.find("struct boss_aggem_thorncurse_rework : public BossAI");
        CHECK(boar != std::string::npos && boss != std::string::npos && boar < boss);
        CHECK(Count(s.substr(boar, boss - boar), "DoMeleeAttackIfReady();") == 0);
        // the pull line and the slot
        CHECK(Count(s, "OnBossPull(me, kKey)") == 1 && Count(s, "options.bossStateId = BOSS_AGGEM") == 1);
    }
}

int main()
{
    TestSliceSlotHealth();
    TestTags();
    TestNumbers();
    TestTimeline();
    TestStacksAndPcts();
    TestThornTickNormal();
    TestTwoCarriers();
    TestThornTickHeroic();
    TestSpreadByContact();
    TestBoarCycle();
    TestBoarTaken();
    TestStackBoarAndCap();
    TestRule18();
    TestSourcePins();
    return Report("razorfen_kraul_aggem_test");
}

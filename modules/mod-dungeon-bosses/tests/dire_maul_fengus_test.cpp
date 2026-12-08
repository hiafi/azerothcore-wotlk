// Host tests for FengusLogic.h (Dire Maul D12, Guard Fengus 14321): the spell slice, the texts, the stock ids and the
// North drill tags (568, 569, 620, 621); the tuning against the Build spec (docs/dungeons/dire-maul-3-north.md GF1-GF8,
// Build spec 643-688; Da Court HM6/HM7) and the handoff's digest; the courtyard (the room, the pillars and the block,
// the kept patrol nodes); the Ferocity count (normal ten a chase; heroic no cap, one a blow from Blood in the Air;
// all dropped at each mark, R20 D); Winded and the yield; the Shield Charge rule and lane clip; the mark pick; Da
// Court's timeline; the rule 18 numbers; the file pins (NoAssist first in UpdateAI, the slot, the arena guard, rule
// 47, KT-DM's Yield, the KnockbackByScript ControlEntry, the court moves' registration, no cooldown API).
#include "../src/DireMaul/FengusLogic.h"
#include "check.h"
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DireMaulFengus;
using DungeonKit::Distance;

namespace
{
    std::string ReadSource(char const* file)
    {
        std::ifstream in(std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "DireMaul" / file);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Contains(std::string const& text, char const* what)
    {
        return text.find(what) != std::string::npos;
    }

    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(kSpellsFengus.first == 218080 && kSpellsFengus.last == 218139);
        CHECK(SPELL_MARK == 218080);
        CHECK(SPELL_STRIKE == 218082 && SPELL_WINDED == 218086);
        CHECK(SPELL_COURT_WHIRL_LOOK == 218080 + kSpellsUsed - 1);
        CHECK(SPELL_COURT_WHIRL_LOOK <= kSpellsFengus.last);
        CHECK(SPELL_STOCK_FEROCITY_BUFF == 22817 && kGossipMenu == 5734 && kGossipOptionBuff == 0);
        CHECK(DireMaulRework::NPC_FENGUS == 14321);
        CHECK(DireMaulRework::BOSS_FENGUS == 11);
        CHECK(DireMaulRework::FAVOR_FENGUS == 2);
        CHECK(DireMaulRework::GO_YIELD_CHEST_FENGUS == 301492);
        CHECK(DireMaulRework::SPELL_FENGUS_FEROCITY == 217163);     // the favor buff is the instance's, not this WP's
        CHECK(EMOTE_STOCK_FRENZY == 0 && YELL_AGGRO == 1 && YELL_CHASE == 2 && YELL_SHRUG == 3 && EMOTE_WINDED == 4
            && YELL_BLOOD == 5 && YELL_YIELD == 6 && YELL_DEATH == 7);
        CHECK(kTagChase == 568 && kTagShieldCharge == 569 && kTagCourtChase == 620 && kTagCourtWhirl == 621);
    }

    void TestTuning()
    {
        CHECK(Tune::kBossHealth(false) == 180000 && Tune::kBossHealth(true) == 290000);
        CHECK(Tune::kMarkWaitMs == 2000 && Tune::kChaseMs == 30000);
        CHECK(Tune::kStackEveryMs == 3000 && Tune::kNormalStackCap == 10);
        CHECK(Tune::kChaseMs / Tune::kStackEveryMs == Tune::kNormalStackCap);   // "ten stacks by the end"
        CHECK(Near(Tune::kBaseRunPct, 70.f) && Near(Tune::kRunPctPerStack, 10.f));
        CHECK(Near(Tune::kBlowPct(false), 30.f) && Near(Tune::kBlowPct(true), 40.f));
        CHECK(Near(Tune::kChargeMinYd, 20.f) && Tune::kChargeEveryMs == 10000);
        CHECK(Tune::kChargeWarnMs == 2000 && Tune::kChargeWarnMs >= 1500);   // the 1.5 s floor
        CHECK(Tune::kMarkWaitMs >= 1500);
        CHECK(Near(Tune::kChargeWidthYd, 4.f));
        CHECK(Near(Tune::kChargePct(false), 50.f) && Near(Tune::kChargePct(true), 70.f));
        CHECK(Tune::kWindedMs == 5000 && Tune::kWindedDamageTakenPct == 50);
        CHECK(Tune::kBloodStacksPerBlow == 1 && Near(Tune::kBloodHealPct, 1.f));     // R20 D: one a blow (was two)
        CHECK(Tune::kYieldWinded == 2 && Near(Tune::kYieldPct, 10.f));
        CHECK(Tune::kRetryMs == 1000);
        // Da Court: four chases of 5 s, 90% plus 10% a second, 90% blows, the 8 yd Whirlwind on a 1 s telegraph
        // (ruling 102: the hard mode's own floor).
        CHECK(Tune::kCourtChases == 4 && Tune::kCourtCycleMs == 5000);
        CHECK(Tune::kCourtWhirlWarnMs == 1000 && Near(Tune::kCourtWhirlRadiusYd, 8.f));
        CHECK(Near(Tune::kCourtBaseRunPct, 90.f) && Near(Tune::kCourtRunPctPerSecond, 10.f));
        CHECK(Near(Tune::kCourtBlowPct, 90.f) && Near(Tune::kCourtWhirlPct, 90.f));
    }

    void TestRoom()
    {
        CHECK(InRoomBand(PlaneOf(kSpawn), kSpawn.z));
        CHECK(OnFloor(PlaneOf(kSpawn), 1.f));
        CHECK(!InRoomBand(PlaneOf(kSpawn), 2.9f));      // the lower floor of the stock patrol legs
        CHECK(!InRoom({ 300.f, 258.f }) && !InRoom({ 385.f, 330.f }));
        for (Obstacle const& o : kObstacles)
        {
            CHECK(InRoom({ o.x, o.y }));
            CHECK(InObstacle({ o.x, o.y }));
            CHECK(!OnFloor({ o.x, o.y }));
        }
        CHECK(kObstacles.size() == kPillarCount + 3);
        // The twelve patrol nodes kept (waypoint_data 2480790 after this WP's rev): on the floor, off every pillar.
        Spot const kept[] = {
            { 316.544f, 258.267f, 11.224f }, { 352.225f, 259.882f, 11.2058f }, { 379.29f, 259.856f, 11.4396f },
            { 383.125f, 280.371f, 12.2359f }, { 384.398f, 315.244f, 11.212f }, { 385.826f, 281.056f, 12.2359f },
            { 385.666f, 260.202f, 11.4396f }, { 407.447f, 256.024f, 12.2342f }, { 444.092f, 255.388f, 11.2098f },
            { 407.48f, 258.508f, 12.2342f }, { 384.614f, 256.412f, 11.4396f }, { 358.866f, 258.309f, 12.2341f },
        };
        for (Spot const& s : kept)
        {
            CHECK(InRoomBand(PlaneOf(s), s.z));
            CHECK(OnFloor(PlaneOf(s)));
        }
        // The leash arena holds the spawn and every kept node.
        Arena const arena = CourtyardArena();
        CHECK(arena.Contains(PlaneOf(kSpawn), kSpawn.z));
        for (Spot const& s : kept)
            CHECK(arena.Contains(PlaneOf(s), s.z));
    }

    void TestFerocityNormal()
    {
        CHECK(Near(RunPct(0), 70.f) && Near(RunPct(3), 100.f) && Near(RunPct(4), 110.f) && Near(RunPct(10), 170.f));
        CHECK(SwingMs(0) == 2000 && SwingMs(10) == 1000 && SwingMs(15) == 800 && SwingMs(4) == 1429);
        FerocityCount f(false);
        f.NewChase();
        CHECK(f.Stacks() == 0);
        f.SetElapsed(2999);
        CHECK(f.Stacks() == 0);
        f.SetElapsed(3000);
        CHECK(f.Stacks() == 1);
        f.SetElapsed(29999);
        CHECK(f.Stacks() == 9);
        f.SetElapsed(30000);
        CHECK(f.Stacks() == 10);
        f.SetElapsed(45000);
        CHECK(f.Stacks() == 10);    // the cap
        f.OnBlow();
        CHECK(f.Stacks() == 10 && f.Raw() == 15);   // no Blood in the Air on normal
        f.NewChase();
        CHECK(f.Stacks() == 0);     // all dropped at each mark
        CHECK(!f.CeilingHit());
    }

    void TestFerocityHeroic()
    {
        FerocityCount f(true);
        f.NewChase();
        f.SetElapsed(30000);
        CHECK(f.Stacks() == 10);
        f.OnBlow();
        f.OnBlow();
        f.OnBlow();
        CHECK(f.Stacks() == 13);    // R20 D: one a blow (was two), no cap
        f.NewChase();
        CHECK(f.Stacks() == 0 && f.Raw() == 0);     // R20 D: every stack dropped at a new mark (no half carry)
        f.SetElapsed(3000);
        CHECK(f.Stacks() == 1);
        f.OnBlow();
        CHECK(f.Stacks() == 2);
        f.NewChase();
        CHECK(f.Stacks() == 0);
        CHECK(Near(RunPct(5), 120.f) && Near(RunPct(8), 150.f));    // the spec's heroic examples
        for (int k = 0; k < 100; ++k)
            f.OnBlow();
        CHECK(f.CeilingHit() && f.Stacks() == Tune::kStackCeiling);
        f.Reset();
        CHECK(f.Stacks() == 0 && f.Heroic());
    }

    void TestSpeed()
    {
        CHECK(Near(SlowedRate(100.f, 0), 1.f));
        CHECK(Near(SlowedRate(170.f, 0), 1.7f));
        CHECK(Near(SlowedRate(100.f, -50), 0.5f));
        CHECK(Near(SlowedRate(170.f, -70), 0.51f));
        CHECK(Near(SlowedRate(100.f, -150), 0.f));
        CHECK(Near(SlowedRate(100.f, 30), 1.f));    // a positive modifier is not a slow
        // A player runs 7 yd/s: he passes a running player at the fourth stack (the spec's text).
        CHECK(RunPct(3) <= 100.f && RunPct(4) > 100.f);
    }

    void TestWindedYield()
    {
        CHECK(WindedAfter(ChaseEnd::TimedOut, 0));
        CHECK(!WindedAfter(ChaseEnd::TimedOut, 1));
        CHECK(!WindedAfter(ChaseEnd::TargetDied, 0));   // GF8 / ruling 130
        CHECK(!WindedAfter(ChaseEnd::TargetLost, 0));
        CHECK(YieldOnHit(15.f, 9.f, 2, false) == YieldCall::Yield);
        CHECK(YieldOnHit(15.f, 10.f, 2, false) == YieldCall::Yield);
        CHECK(YieldOnHit(15.f, 9.f, 3, false) == YieldCall::Yield);
        CHECK(YieldOnHit(15.f, 9.f, 1, false) == YieldCall::Lose);
        CHECK(YieldOnHit(15.f, 11.f, 0, false) == YieldCall::None);
        CHECK(YieldOnHit(9.f, 5.f, 2, false) == YieldCall::None);
        CHECK(YieldOnHit(15.f, 9.f, 2, true) == YieldCall::None);
        CHECK(ClampToYieldLine(20000, 100000, 50000) == 10000);
        CHECK(ClampToYieldLine(20000, 100000, 5000) == 5000);
        CHECK(ClampToYieldLine(10000, 100000, 500) == 0);
        CHECK(ClampToYieldLine(10500, 100000, 100) == 100);
        CHECK(ClampToYieldLine(20000, 180001, 50000) == 20000 - 18001);    // the line rounds up
    }

    void TestCharge()
    {
        CHECK(!ChargeDue(20.f, 0, std::nullopt));
        CHECK(ChargeDue(20.5f, 0, std::nullopt));
        CHECK(!ChargeDue(25.f, 9999, std::optional<std::uint64_t>(0)));
        CHECK(ChargeDue(25.f, 10000, std::optional<std::uint64_t>(0)));
        // A clear lane ends at the player's spot.
        std::optional<Vec2> e = ChargeEnd({ 330.f, 300.f }, { 350.f, 300.f });
        CHECK(e && Near(e->x, 350.f) && Near(e->y, 300.f));
        // A pillar on the lane: 1.5 yd short of its 4 yd wide contact.
        e = ChargeEnd({ 345.f, 267.1f }, { 385.f, 267.1f });
        CHECK(e.has_value());
        if (e)
        {
            CHECK(e->x < 365.4f - 3.3f - Tune::kChargeWidthYd * 0.5f);
            CHECK(e->x > 365.4f - 3.3f - Tune::kChargeWidthYd * 0.5f - Tune::kObstaclePadYd - 0.6f);
            CHECK(Distance({ 345.f, 267.1f }, *e) >= Tune::kChargeMinLengthYd);
            CHECK(OnFloor(*e, Tune::kChargeWidthYd * 0.5f));
        }
        // Too short after the clip: no Charge.
        CHECK(!ChargeEnd({ 355.f, 267.1f }, { 385.f, 267.1f }));
        // The courtyard's edge clips too.
        e = ChargeEnd({ 330.f, 250.f }, { 300.f, 250.f });
        CHECK(e && InRoom(*e) && e->x < 316.f);
        CHECK(!ChargeEnd({ 320.f, 250.f }, { 300.f, 250.f }));
        CHECK(!ChargeEnd({ 330.f, 250.f }, { 330.2f, 250.f }));
        // The block's three circles stop a lane along it.
        e = ChargeEnd({ 400.f, 275.1f }, { 450.f, 275.1f });
        CHECK(e && e->x < 422.7f - 6.f);
    }

    void TestMark()
    {
        auto first = [](std::size_t) { return std::size_t(0); };
        auto lastOf = [](std::size_t n) { return n - 1; };
        std::vector<MarkCandidate> c = { { 1, true, false }, { 2, true, false }, { 3, false, false } };
        CHECK(PickMark(c, 1, first) == std::optional<std::size_t>(1));        // not the one just chased
        CHECK(PickMark(c, 1, lastOf) == std::optional<std::size_t>(1));       // never off his floor
        CHECK(PickMark(c, 0, lastOf) == std::optional<std::size_t>(1));
        c[1].marked = true;
        CHECK(PickMark(c, 0, first) == std::optional<std::size_t>(0));        // RB-70: no live mark first
        CHECK(PickMark(c, 1, first) == std::optional<std::size_t>(1));        // ... unless nobody else
        std::vector<MarkCandidate> one = { { 7, true, false } };
        CHECK(PickMark(one, 7, first) == std::optional<std::size_t>(0));      // alone: the same player again
        std::vector<MarkCandidate> none = { { 7, false, false } };
        CHECK(!PickMark(none, 0, first));
        CHECK(!PickMark(std::vector<MarkCandidate>{}, 0, first));
    }

    void TestCourt()
    {
        CHECK(CourtTotalMs(Tune::kCourtChases) == 20000);
        CHECK(CourtTotalMs(0) == 0);
        CourtStep s = CourtStepAt(0, 4);
        CHECK(s.phase == CourtPhase::Chase && s.index == 0 && s.inCycleMs == 0);
        s = CourtStepAt(3999, 4);
        CHECK(s.phase == CourtPhase::Chase && s.index == 0);
        s = CourtStepAt(4000, 4);
        CHECK(s.phase == CourtPhase::Whirl && s.index == 0);
        s = CourtStepAt(4999, 4);
        CHECK(s.phase == CourtPhase::Whirl && s.index == 0);
        s = CourtStepAt(5000, 4);
        CHECK(s.phase == CourtPhase::Chase && s.index == 1 && s.inCycleMs == 0);
        s = CourtStepAt(14500, 4);
        CHECK(s.phase == CourtPhase::Whirl && s.index == 2);
        s = CourtStepAt(19999, 4);
        CHECK(s.phase == CourtPhase::Chase && s.index == 3);   // no Whirlwind after the last chase
        CHECK(CourtStepAt(20000, 4).phase == CourtPhase::Done);
        CHECK(CourtStepAt(0, 0).phase == CourtPhase::Done);
        std::uint32_t whirls = 0;
        bool inWhirl = false;
        for (std::uint32_t t = 0; t < CourtTotalMs(4); t += 100)
        {
            bool const w = CourtStepAt(t, 4).phase == CourtPhase::Whirl;
            if (w && !inWhirl)
                ++whirls;
            inWhirl = w;
        }
        CHECK(whirls == 3);
        CHECK(Near(CourtRunPct(0), 90.f) && Near(CourtRunPct(999), 90.f) && Near(CourtRunPct(1000), 100.f)
            && Near(CourtRunPct(4999), 130.f));
        CHECK(CourtSwingMs(0) == 2000 && CourtSwingMs(4000) == SwingMs(4) && CourtSwingMs(3999) == SwingMs(3));
    }

    void TestRule18()
    {
        CHECK(Near(SecondWindedAtS(), 69.f));
        // Normal: group 2,900 at 0.75 uptime (about 2,175 a second) deals about 161,000 by 69 s with two windows:
        // 10% of 180,000 left. With no clean chase a kill takes about 83 s.
        float const normal = DamageBy(SecondWindedAtS(), 2, 2175.f);
        CHECK(normal > 160000.f && normal < 162000.f);
        CHECK(Near(float(Tune::kBossHealth(false)) / 2175.f, 82.76f, 0.05f));
        // Heroic: group 4,625 at 0.75 (about 3,470 a second): about 257,000 by 69 s, close to the yield at 261,000.
        float const heroic = DamageBy(SecondWindedAtS(), 2, 3470.f);
        CHECK(heroic > 256000.f && heroic < 258000.f);
        CHECK(heroic < float(Tune::kBossHealth(true)) * (100.f - Tune::kYieldPct) / 100.f);
    }

    void TestFilePins()
    {
        std::string const boss = ReadSource("boss_guard_fengus_rework.cpp");
        CHECK(!boss.empty());
        CHECK(Contains(boss, "BossAI(creature, BOSS_FENGUS)"));
        CHECK(Contains(boss, "CourtyardArena()"));
        CHECK(Contains(boss, "SetFullHealth()"));                   // rule 47
        CHECK(Contains(boss, "OnBossPull(me, kKey"));
        CHECK(Contains(boss, "void AddSC_boss_guard_fengus_rework()"));
        CHECK(Contains(boss, "DireMaulTest::RegisterBoss(\"fengus\""));
        CHECK(Contains(boss, "RegisterDungeonReworkCreatureAI(boss_guard_fengus_rework"));
        // KT-DM: he yields only through the Yield helper, never from DamageTaken; a yielded AI stays passive.
        CHECK(Contains(boss, "Yield(me, BOSS_FENGUS, spec)"));
        CHECK(Contains(boss, "YieldedTick(me);"));
        std::size_t const damageTaken = boss.find("void DamageTaken(");
        std::size_t const nextHook = boss.find("void SpellHit(", damageTaken);
        CHECK(damageTaken != std::string::npos && nextHook != std::string::npos);
        CHECK(boss.substr(damageTaken, nextHook - damageTaken).find("Yield(") == std::string::npos);
        // F-1 QUEUE [BM-D2 -> D12]: the push by script (the counter) and KnockbackByScript on every ControlEntry.
        std::size_t entries = 0;
        for (std::size_t at = boss.find("ControlEntry::Kinds("); at != std::string::npos;
             at = boss.find("ControlEntry::Kinds(", at + 1))
        {
            std::size_t const end = boss.find(';', at);
            CHECK(boss.substr(at, end - at).find(".KnockbackByScript()") != std::string::npos);
            ++entries;
        }
        CHECK(entries == 2);
        CHECK(Contains(boss, "DireMaulRework::ShrugItOff("));
        // Da Court's moves (HenchmanMoves.h) are registered from AddSC.
        CHECK(Contains(boss, "RegisterHenchmanMove(DireMaulHenchmen::MOVE_FENGUS_CHASE"));
        CHECK(Contains(boss, "RegisterHenchmanMove(DireMaulHenchmen::MOVE_FENGUS_WHIRLWIND"));
        std::size_t const addsc = boss.find("void AddSC_boss_guard_fengus_rework()");
        CHECK(addsc != std::string::npos && boss.find("RegisterFengusCourtMoves();", addsc) != std::string::npos);
        // NoAssist first in his UpdateAI (rule 29).
        std::size_t count = 0;
        for (std::size_t at = boss.find("UpdateAI(uint32"); at != std::string::npos;
             at = boss.find("UpdateAI(uint32", at + 1))
        {
            std::size_t const brace = boss.find('{', at);
            std::size_t const next = boss.find_first_not_of(" \n", brace + 1);
            CHECK(boss.compare(next, 24, "DireMaulRework::NoAssist") == 0);
            ++count;
        }
        CHECK(count == 1);
        // The upstream cooldown APIs are not used.
        for (char const* api : { "HasSpellCooldown", "AddSpellCooldown", "RemoveSpellCooldown", "ModifySpellCooldown",
                 "GetSpellCooldownDelay", "_AddCreatureSpellCooldown", "RemoveAllSpellCooldown", "ProhibitSpellSchool",
                 "GetSpellCooldownMap" })
            CHECK(!Contains(boss, api));
        bool listed = false;
        for (char const* f : DireMaulRework::kBossFiles)
            listed = listed || std::string(f) == "boss_guard_fengus_rework.cpp";
        CHECK(listed);
    }
}

int main()
{
    TestIds();
    TestTuning();
    TestRoom();
    TestFerocityNormal();
    TestFerocityHeroic();
    TestSpeed();
    TestWindedYield();
    TestCharge();
    TestMark();
    TestCourt();
    TestRule18();
    TestFilePins();
    return Report("dire_maul_fengus_test");
}

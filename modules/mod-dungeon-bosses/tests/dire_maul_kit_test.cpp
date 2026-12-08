// Host tests for the Dire Maul KT-DM kit (handoff section 3.11; F4, F36, F52, F62): the shared kit's pure rules
// DungeonKitTurnedLogic.h (Turned: the release line, the floor, the top-up, all turned), DungeonKitControlCountLogic.h
// (the control-kind counter: Shrug It Off), DungeonKitObjectJobLogic.h (the job at a named object), and Dire Maul's
// DireMaulKitLogic.h (ids, the Fengus rule, the yield outcome); plus source checks on the engine glue (the yield
// helper never credits, sets DONE or places a chest: S0's instance does; the object script and the floor hook are
// registered; the kit's control kinds are pinned to mod-boss-mechanics' at compile time).
#include "DireMaulKitLogic.h"
#include "DireMaulRework.h"
#include "DungeonKitControlCountLogic.h"
#include "DungeonKitObjectJobLogic.h"
#include "DungeonKitTurnedLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace DungeonKit;
using namespace DireMaulRework;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream ss;
        ss << in.rdbuf();
        return ss.str();
    }

    std::filesystem::path ModuleSrc()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src";
    }

    // The text of a function body: from `signature` to the first line that is exactly "    }" after it.
    std::string Body(std::string const& text, std::string const& signature)
    {
        std::size_t const at = text.find(signature);
        if (at == std::string::npos)
            return {};
        std::size_t const end = text.find("\n    }\n", at);
        return text.substr(at, end == std::string::npos ? std::string::npos : end - at);
    }

    // ---- Turned (F36, rule 59) -------------------------------------------------------------------------------------

    void TestReleaseLine()
    {
        CHECK(ReleaseLine(6000, 50) == 3000);
        CHECK(ReleaseLine(6001, 50) == 3000);       // rounded down
        CHECK(ReleaseLine(1, 50) == 1);             // at least 1
        CHECK(ReleaseLine(6000, 0) == 0);           // no line
        CHECK(ReleaseLine(0, 50) == 0);
        CHECK(ReleaseLine(6000, 150) == 6000);      // capped at 100%
        CHECK(ReleaseLine(4000000000u, 50) == 2000000000u);   // no overflow

        CHECK(ShouldRelease(3000, 6000, 50));
        CHECK(ShouldRelease(1, 6000, 50));
        CHECK(!ShouldRelease(3001, 6000, 50));
        CHECK(!ShouldRelease(1, 6000, 0));          // no line: never by health
    }

    void TestFloor()
    {
        // A hit that would cross the line stops at it; the next does nothing.
        CHECK(FloorDamage(3500, 6000, 50, 200) == 200);
        CHECK(FloorDamage(3500, 6000, 50, 500) == 500);
        CHECK(FloorDamage(3500, 6000, 50, 501) == 500);
        CHECK(FloorDamage(3500, 6000, 50, 100000) == 500);
        CHECK(FloorDamage(3000, 6000, 50, 100) == 0);
        CHECK(FloorDamage(2000, 6000, 50, 100) == 0);
        CHECK(FloorDamage(2000, 6000, 0, 100) == 100);  // no line: the hit as it is
        CHECK(FloorDamage(6000, 6000, 50, 0) == 0);

        // Walk a turned 6,000 health player down with a stream of overkill hits: never below the line.
        std::uint32_t health = 6000;
        for (int i = 0; i < 50; ++i)
            health -= FloorDamage(health, 6000, 50, 900);
        CHECK(health == 3000);
    }

    void TestFill()
    {
        CHECK(FillTarget(1200, 6000, 100) == 6000);
        CHECK(FillTarget(6000, 6000, 100) == 6000);
        CHECK(FillTarget(1200, 6000, 0) == 1200);   // as it is
        CHECK(FillTarget(5000, 6000, 60) == 5000);  // never lowered
        CHECK(FillTarget(1000, 6000, 60) == 3600);
        // The designer's "costs about 5 sec": a full 6,000 player at 90% less damage under a group's 6,000 raw DPS
        // (four players at 1,500) reaches the line in 5 s.
        std::uint32_t health = FillTarget(2500, 6000, kTurnedFillPct);
        int ms = 0;
        while (!ShouldRelease(health, 6000, kTurnedReleasePct) && ms < 60000)
        {
            health -= FloorDamage(health, 6000, kTurnedReleasePct, 6000 / 10 / 4);   // 250 ms of 600 DPS after the cut
            ms += 250;
        }
        CHECK(ms == 5000);
    }

    void TestAllTurned()
    {
        CHECK(AllTurned(5, 5));
        CHECK(AllTurned(1, 1));
        CHECK(!AllTurned(5, 4));
        CHECK(!AllTurned(0, 0));                    // nobody alive: not "all turned" (a wipe is a wipe)
        CHECK(AllTurned(3, 4));                     // a stale count never hides it
    }

    void TestTurnedNames()
    {
        CHECK(std::string(TurnResultName(TurnResult::Turned)) == "turned");
        CHECK(std::string(TurnResultName(TurnResult::Failed)) == "failed");
        CHECK(std::string(TurnedReleaseName(TurnedRelease::Health)) == "health");
        CHECK(std::string(TurnedReleaseName(TurnedRelease::Script)) == "script");
        CHECK(kTurnedReleasePct == 50);
    }

    // ---- The control-kind counter (F62; GF3 Shrug It Off) --------------------------------------------------------

    std::uint8_t Bit(ControlKindId k)
    {
        return ControlKindBit(k);
    }

    void TestKindsMatchBm()
    {
        // mod-boss-mechanics' order (MechanicDescriptor.h ControlKind); DungeonKitControlCount.cpp static_asserts it.
        CHECK(Bit(ControlKindId::Slow) == 0x01);
        CHECK(Bit(ControlKindId::Root) == 0x02);
        CHECK(Bit(ControlKindId::Stun) == 0x04);
        CHECK(Bit(ControlKindId::Knockback) == 0x08);
        CHECK(Bit(ControlKindId::Taunt) == 0x10);
        CHECK(kControlKindAll == 0x1F);
        CHECK(kControlAuraKinds == (kControlKindAll & ~Bit(ControlKindId::Knockback)));
        CHECK(kWorthSpent == 0 && kWorthHalf == 1 && kWorthFull == 2);
        CHECK(std::string(ControlKindIdName(ControlKindId::Knockback)) == "knockback");
    }

    void TestShrugStun()
    {
        ControlCount c(ShrugItOffRule());
        CHECK(c.WorthOf(ControlKindId::Stun) == kWorthFull);
        // First: full, at most 4 s (a 6 s stun lands at 4 s; a 2 s one keeps 2 s).
        ControlVerdict v = c.Use(Bit(ControlKindId::Stun), 6000);
        CHECK(v.hasAuraKind && v.auraMs == 4000 && !v.AnyShrugged() && v.firstUse == Bit(ControlKindId::Stun));
        CHECK(v.place[2] == 0);
        CHECK(c.WorthOf(ControlKindId::Stun) == kWorthHalf);
        // Second: half of the capped time.
        v = c.Use(Bit(ControlKindId::Stun), 6000);
        CHECK(v.auraMs == 2000 && !v.AnyShrugged() && v.firstUse == 0 && v.place[2] == 1);
        CHECK(c.WorthOf(ControlKindId::Stun) == kWorthSpent);
        // Third and later: nothing (the aura goes), shrugged.
        v = c.Use(Bit(ControlKindId::Stun), 6000);
        CHECK(v.auraMs == 0 && v.AllShrugged());
        v = c.Use(Bit(ControlKindId::Stun), 2000);
        CHECK(v.auraMs == 0 && v.AllShrugged() && c.Uses(ControlKindId::Stun) == 4);
        // Other kinds are their own counts.
        CHECK(c.WorthOf(ControlKindId::Root) == kWorthFull);
        v = c.Use(Bit(ControlKindId::Root), 2000);
        CHECK(v.auraMs == 2000);
        // A new chase: fresh.
        c.Reset();
        CHECK(c.FreshBits() == kControlKindAll && c.WorthOf(ControlKindId::Stun) == kWorthFull);
        v = c.Use(Bit(ControlKindId::Stun), 3000);
        CHECK(v.auraMs == 3000);
    }

    void TestShrugTaunt()
    {
        ControlCount c(ShrugItOffRule());
        ControlVerdict v = c.Use(Bit(ControlKindId::Taunt), 3000);
        CHECK(v.tauntMs == 3000 && v.auraMs == 3000);
        v = c.Use(Bit(ControlKindId::Taunt), 3000);
        CHECK(v.tauntMs == 1500 && v.auraMs == 1500);
        v = c.Use(Bit(ControlKindId::Taunt), 3000);
        CHECK(v.tauntMs == 0 && v.auraMs == 0 && v.AllShrugged());
        // The taunt's time does not depend on its aura (a taunt-immune chaser has none).
        ControlCount d(ShrugItOffRule());
        CHECK(d.Use(Bit(ControlKindId::Taunt), 0).tauntMs == 3000);
    }

    void TestShrugKnockbackAndMixed()
    {
        ControlCount c(ShrugItOffRule());
        ControlVerdict v = c.Use(Bit(ControlKindId::Knockback), 0);
        CHECK(v.knockbackPct == 100 && !v.hasAuraKind && v.auraMs == 0);
        v = c.Use(Bit(ControlKindId::Knockback), 0);
        CHECK(v.knockbackPct == 50);
        v = c.Use(Bit(ControlKindId::Knockback), 0);
        CHECK(v.knockbackPct == 0 && v.AllShrugged());

        // Typhoon: a knockback and a daze, both counted; the aura follows the slow.
        ControlCount t(ShrugItOffRule());
        std::uint8_t const typhoon = Bit(ControlKindId::Knockback) | Bit(ControlKindId::Slow);
        v = t.Use(typhoon, 6000);
        CHECK(v.kinds == typhoon && v.knockbackPct == 100 && v.auraMs == 4000);
        CHECK(t.Uses(ControlKindId::Knockback) == 1 && t.Uses(ControlKindId::Slow) == 1);
        // A plain slow next: its second use, half.
        v = t.Use(Bit(ControlKindId::Slow), 6000);
        CHECK(v.auraMs == 2000);
        // A stun plus a slow when the slow is spent: the aura holds the shortest (0: removed), the stun is fresh.
        v = t.Use(Bit(ControlKindId::Stun) | Bit(ControlKindId::Slow), 3000);
        CHECK(v.auraMs == 0 && v.shrugged == Bit(ControlKindId::Slow) && v.AnyShrugged() && !v.AllShrugged());
        // Fresh: everything but the slow (the stun and the knockback are at half, still worth something).
        CHECK(t.FreshBits() == (kControlKindAll & ~Bit(ControlKindId::Slow)));
        CHECK(t.WorthOf(ControlKindId::Stun) == kWorthHalf && t.WorthOf(ControlKindId::Knockback) == kWorthHalf);
        // Kinds outside the five are ignored.
        CHECK(t.Use(0xE0, 3000).kinds == 0);
    }

    void TestRuleSteps()
    {
        ControlCountRule rule = ShrugItOffRule();
        rule.steps = 2;     // only full and half, half for ever
        ControlCount c(rule);
        CHECK(c.Use(Bit(ControlKindId::Root), 4000).auraMs == 4000);
        CHECK(c.Use(Bit(ControlKindId::Root), 4000).auraMs == 2000);
        CHECK(c.Use(Bit(ControlKindId::Root), 4000).auraMs == 2000);
        rule.steps = 0;     // clamped to 1: always the first step
        ControlCount d(rule);
        CHECK(d.Use(Bit(ControlKindId::Root), 4000).auraMs == 4000);
        CHECK(d.Use(Bit(ControlKindId::Root), 4000).auraMs == 4000);
        rule.steps = 9;     // clamped to kControlSteps
        ControlCount e(rule);
        for (int i = 0; i < 6; ++i)
            e.Use(Bit(ControlKindId::Root), 4000);
        CHECK(e.Uses(ControlKindId::Root) == 6 && e.NextPct(ControlKindId::Root) == 0);
        // No cap: the spell's own time.
        ControlCountRule open = ShrugItOffRule();
        open.capMs = { { 0, 0, 0, 0, 0 } };
        ControlCount f(open);
        CHECK(f.Use(Bit(ControlKindId::Stun), 8000).auraMs == 8000);
    }

    // ---- The job at a named object (F52; IM9) ------------------------------------------------------------------

    void TestJobRules()
    {
        CHECK(JobUserStep(true, true, false) == JobUser::Done);
        CHECK(JobUserStep(true, true, true) == JobUser::Done);
        CHECK(JobUserStep(true, false, false) == JobUser::OutOfRange);
        CHECK(JobUserStep(false, true, true) == JobUser::Casting);
        CHECK(JobUserStep(false, false, true) == JobUser::Casting);
        CHECK(JobUserStep(false, true, false) == JobUser::Broken);
        CHECK(std::string(kJobUserNames[static_cast<std::uint8_t>(JobUser::Broken)]) == "broken");

        // The bots' Soak: named and open, no human at it, and a second since the last human cast stopped.
        CHECK(JobSoakWanted(true, true, false, 1000, 1000));
        CHECK(!JobSoakWanted(true, true, false, 999, 1000));
        CHECK(!JobSoakWanted(true, true, true, 5000, 1000));
        CHECK(!JobSoakWanted(true, false, false, 5000, 1000));
        CHECK(!JobSoakWanted(false, true, false, 5000, 1000));
        CHECK(JobSoakWanted(true, true, false, 0, 0));

        // A human and a bot on the same poll: the human.
        CHECK(PickJobTaker(true, true) == JobTaker::Human);
        CHECK(PickJobTaker(false, true) == JobTaker::Bot);
        CHECK(PickJobTaker(true, false) == JobTaker::Human);
        CHECK(PickJobTaker(false, false) == JobTaker::None);
    }

    // ---- Dire Maul's kit values -----------------------------------------------------------------------------------

    void TestIds()
    {
        CHECK(SPELL_KIT_TURNED >= kSpellsKit.first && SPELL_KIT_TURNED <= kSpellsKit.last);
        CHECK(SPELL_KIT_FORGE >= kSpellsKit.first && SPELL_KIT_FORGE <= kSpellsKit.last);
        CHECK(SPELL_KIT_FORGED >= kSpellsKit.first && SPELL_KIT_FORGED <= kSpellsKit.last);
        CHECK(SPELL_KIT_TURNED != SPELL_KIT_FORGE && SPELL_KIT_FORGE != SPELL_KIT_FORGED);
        CHECK(NPC_KIT_DWELL_POINT >= kCreaturesShared.first && NPC_KIT_DWELL_POINT <= kCreaturesShared.last);
        CHECK(NPC_KIT_DWELL_POINT != NPC_FEL_RIPE_GLOW);
        CHECK(std::string(kDwellObjectScript) == "go_dm_dwell_object");
        CHECK(kForgeDwellMs == 5000 && kForgeRadiusYd > 0.f && kForgeUseRangeYd >= kForgeRadiusYd);
    }

    void TestShrugRuleValues()
    {
        ControlCountRule const r = ShrugItOffRule();
        for (std::size_t k = 0; k < kControlKindCount; ++k)
        {
            CHECK(r.pct[k][0] == 100 && r.pct[k][1] == 50 && r.pct[k][2] == 0);
        }
        CHECK(r.steps == 3);
        CHECK(r.capMs[0] == 4000 && r.capMs[1] == 4000 && r.capMs[2] == 4000);
        CHECK(r.tauntMs[0] == 3000 && r.tauntMs[1] == 1500 && r.tauntMs[2] == 0);
    }

    void TestYieldOutcome()
    {
        CHECK(YieldOutcome(false, true, false, true) == YieldResult::NotDireMaul);
        CHECK(YieldOutcome(true, false, false, true) == YieldResult::NotHenchman);
        CHECK(YieldOutcome(true, true, false, true) == YieldResult::Yielded);
        CHECK(YieldOutcome(true, true, false, false) == YieldResult::Refused);   // the instance said no
        CHECK(YieldOutcome(true, true, true, true) == YieldResult::Refused);     // already yielded (a GM, a repeat)
        CHECK(std::string(YieldResultName(YieldResult::Yielded)) == "yielded");
        CHECK(std::string(YieldResultName(YieldResult::NotDireMaul)) == "not-dire-maul");
        // Every henchman slot has a favor (the helper's slot check).
        for (std::uint32_t slot : { std::uint32_t(BOSS_MOLDAR), std::uint32_t(BOSS_KREEG), std::uint32_t(BOSS_FENGUS),
                 std::uint32_t(BOSS_SLIPKIK), std::uint32_t(BOSS_KROMCRUSH) })
            CHECK(FavorOfSlot(slot).has_value());
        CHECK(!FavorOfSlot(BOSS_GORDOK).has_value());
    }

    // ---- Source checks on the engine glue ------------------------------------------------------------------------

    void TestSources()
    {
        std::filesystem::path const src = ModuleSrc();
        std::string const kit = ReadFile(src / "DireMaul" / "DireMaulKit.cpp");
        CHECK(!kit.empty());
        // S0's deviation: the yield helper asks the instance and never credits, sets DONE or places a chest itself.
        std::string const yield = Body(kit,
            "YieldResult Yield(Creature* henchman, uint32 slot, YieldSpec const& spec)");
        CHECK(!yield.empty());
        CHECK(yield.find("SetData(DATA_YIELD, slot)") != std::string::npos);
        CHECK(yield.find("UpdateEncounterState") == std::string::npos);
        CHECK(yield.find("SetBossState") == std::string::npos);
        CHECK(yield.find("PlaceChest") == std::string::npos);
        CHECK(yield.find("SummonGameObject") == std::string::npos);
        CHECK(yield.find("IsYielded(henchman)") != std::string::npos);     // read back before the unit part
        // The object script and the floor hook are registered with the kit's GO scripts.
        CHECK(kit.find("RegisterDungeonReworkGameObjectAI(go_dm_dwell_object, DireMaulRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(kit.find("DungeonKit::AddSC_dungeon_kit_turned();") != std::string::npos);
        // The counter's kinds are pinned to mod-boss-mechanics' (compile time).
        std::string const counter = ReadFile(src / "Kit" / "DungeonKitControlCount.cpp");
        CHECK(counter.find("static_assert(ControlKindBit(ControlKindId::Taunt)") != std::string::npos);
        CHECK(counter.find("BossMechanics::ControlKindsOf(spell)") != std::string::npos);
        // Turned's poll releases by the pure rule and the hook floors by it.
        std::string const turned = ReadFile(src / "Kit" / "DungeonKitTurned.cpp");
        CHECK(turned.find("ShouldRelease(player->GetHealth()") != std::string::npos);
        CHECK(turned.find("damage = FloorDamage(") != std::string::npos);
        CHECK(turned.find("UNITHOOK_ON_DAMAGE") != std::string::npos);
    }
}

int main()
{
    TestReleaseLine();
    TestFloor();
    TestFill();
    TestAllTurned();
    TestTurnedNames();
    TestKindsMatchBm();
    TestShrugStun();
    TestShrugTaunt();
    TestShrugKnockbackAndMixed();
    TestRuleSteps();
    TestJobRules();
    TestIds();
    TestShrugRuleValues();
    TestYieldOutcome();
    TestSources();
    return Report("dire_maul_kit_test");
}

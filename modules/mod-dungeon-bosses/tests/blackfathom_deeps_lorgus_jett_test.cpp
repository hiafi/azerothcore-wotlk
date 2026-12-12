// Host tests for LorgusJettLogic.h and boss_lorgus_jett_rework.cpp (D5, Lorgus Jett; the stub WP-S0 pre-wired, handoff
// section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration).
// D5 extends it with its own rules.
#include "../src/BlackfathomDeeps/LorgusJettLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace LorgusJett;
namespace R = BlackfathomDeepsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "BlackfathomDeeps";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 221240 && kSpellSlice.last == 221299);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 980 && kTagBlock.last == 999);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsLorgus.Contains(kTagBlock.first) && R::kDrillTagsLorgus.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_LORGUS && kSlot == 3);
        CHECK(kEntry == 12902);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_lorgus_jett_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_lorgus_jett_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin24) * double(R::HealthModifier::kLorgus) - 1e-6);
        CHECK(built >= double(R::Health::kLorgus.normal));
        CHECK(built <= double(R::Health::kLorgus.normal) + 5.0);
    }

    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.01f;
    }

    void TestIdsAndTags()
    {
        CHECK(SPELL_LIGHTNING_SHIELD == 221240);
        CHECK(SPELL_STATIC == 221241);
        CHECK(SPELL_ZAP == 221242);
        CHECK(SPELL_LIGHTNING_BOLT == 221243);
        CHECK(SPELL_LIGHTNING_BOLT_HIT == 221244);
        CHECK(SPELL_OVERLOAD_HIT == 221245);
        CHECK(SPELL_OVERLOAD_LOOK == 221246);
        CHECK(SPELL_GROUNDED == 221247);
        CHECK(SPELL_SHIELD_RECAST == 221248);
        CHECK(SPELL_CHARGE_BOLT == 221249);
        CHECK(SPELL_STORMCALL_PULSE == 221250);
        CHECK(kSpellsUsed == SPELL_STORMCALL_PULSE - kSpellSlice.first + 1);
        CHECK(NPC_STORMCALL_TOTEM == 301940 && NPC_GROUNDING_TOTEM == 301941);
        // G1's row 7 numbers: 980 Overload, 981 totem, 982 bolt, 983 recast; 984 and 985 live only.
        CHECK(TAG_OVERLOAD == 980 && TAG_TOTEM == 981 && TAG_BOLT == 982 && TAG_RECAST == 983);
        CHECK(TAG_ZAP == 984 && TAG_CHARGE_BOLT == 985);
        CHECK(TEXT_AGGRO == 0 && TEXT_OVERLOAD == 1 && TEXT_RECAST == 2 && TEXT_DEATH == 3);
    }

    void TestCharges()
    {
        CHECK(ShieldCharges(false, 0) == 6 && ShieldCharges(false, 5) == 6);
        CHECK(ShieldCharges(true, 0) == 8 && ShieldCharges(true, 1) == 10 && ShieldCharges(true, 3) == 14);
        CHECK(ShieldCharges(true, 1000) == Tune::kChargeCeiling);
        CHECK(!ChargesAtCeiling(false, 1000));
        CHECK(!ChargesAtCeiling(true, 15) && ChargesAtCeiling(true, 16));
        CHECK(StormcallTotems(false, 0) == 1 && StormcallTotems(false, 7) == 1);
        CHECK(StormcallTotems(true, 0) == 1 && StormcallTotems(true, 3) == 4);
        CHECK(StormcallTotems(true, 100) == Tune::kTotemCeiling);
        CHECK(TotemsToPlant(3, 0) == 3 && TotemsToPlant(3, 10) == 2 && TotemsToPlant(3, 12) == 0);
        CHECK(TotemsToPlant(1, 40) == 0);
    }

    void TestZap()
    {
        CHECK(StaticCap(false) == 3 && StaticCap(true) == Tune::kStaticCeiling);
        CHECK(StaticAfterZap(false, 0) == 1 && StaticAfterZap(false, 2) == 3 && StaticAfterZap(false, 3) == 3);
        CHECK(StaticAfterZap(false, 9) == 3);
        CHECK(StaticAfterZap(true, 3) == 4 && StaticAfterZap(true, 20) == 20);
        CHECK(Near(ZapPct(false, 0), 8.f) && Near(ZapPct(false, 1), 12.f) && Near(ZapPct(false, 2), 18.f));
        CHECK(Near(ZapPct(false, 3), 27.f) && Near(ZapPct(false, 7), 27.f));
        // T-1 Q1 C: heroic is a flat 15% a spend whatever the Static (the old growth gave 22.5% at 1, 33.75% at 2);
        // heroic Static still stacks to the ceiling (the spend count the bot hold reads).
        CHECK(Near(ZapPct(true, 0), 15.f) && Near(ZapPct(true, 1), 15.f) && Near(ZapPct(true, 2), 15.f));
        CHECK(Near(ZapPct(true, 6), 15.f) && Near(ZapPct(true, 20), 15.f) && Near(ZapPct(true, 99), 15.f));
        CHECK(Tune::kZapCountedStatic.normal == 3 && Tune::kZapCountedStatic.heroic == 0);
        CHECK(StaticAfterZap(true, 5) == 6 && StaticAfterZap(true, 19) == 20);
        CHECK(Tune::kHoldAtStatic.normal == 2 && Tune::kHoldAtStatic.heroic == 6);
    }

    void TestSpendDispelRegen()
    {
        CHECK(CanSpend(false, 0, 0));
        CHECK(!CanSpend(true, 1000, 2000) && CanSpend(true, 1000, 2500) && CanSpend(true, 1000, 9000));
        CHECK(!CanSpend(true, 5000, 4000));
        CHECK(ChargesAfterDispel(false, 6) == 0 && ChargesAfterDispel(false, 1) == 0);
        CHECK(ChargesAfterDispel(true, 8) == 4 && ChargesAfterDispel(true, 9) == 5);
        CHECK(ChargesAfterDispel(true, 1) == 1 && ChargesAfterDispel(true, 0) == 0);
        // Section 10, R-1 Q4 B: every heroic dispel halves what is left (24, 12, 6, 3, 2, 1, then 1 stays).
        std::uint32_t const ladder[] = { 24, 12, 6, 3, 2, 1, 1 };
        for (std::size_t i = 0; i + 1 < sizeof(ladder) / sizeof(ladder[0]); ++i)
            CHECK(ChargesAfterDispel(true, ladder[i]) == ladder[i + 1]);
        // R-1-B n1: the static test firing sets the hold count, never past it.
        CHECK(StaticToHold(false, 0) == 2 && StaticToHold(false, 1) == 1 && StaticToHold(false, 2) == 0);
        CHECK(StaticToHold(false, 3) == 0);
        CHECK(StaticToHold(true, 0) == 6 && StaticToHold(true, 1) == 5 && StaticToHold(true, 7) == 0);
        CHECK(ChargesAfterRegen(3, 1, 6) == 4 && ChargesAfterRegen(5, 3, 6) == 6 && ChargesAfterRegen(6, 2, 6) == 6);
        CHECK(ChargesAfterRegen(0, 0, 6) == 0 && ChargesAfterRegen(9, 1, 6) == 9);
        CHECK(NextDue(4000, 4100, 4000) == 8000 && NextDue(4000, 20000, 4000) == 22000);
    }

    void TestBoltsAndShield()
    {
        CHECK(!ShieldTimedOut(false, 0, 1000000));
        CHECK(!ShieldTimedOut(true, 1000, 12999) && ShieldTimedOut(true, 1000, 13000));
        CHECK(NextBoltAt(false, 1000, 4000) == 4500);
        CHECK(NextBoltAt(true, 1000, 4000) == 11000);
        CHECK(GroundedBonusPct(false) == 50 && GroundedBonusPct(true) == 0);
        CHECK(Tune::kOverloadWarnMs >= Tune::kWarnFloorMs && Tune::kBoltCastMs >= Tune::kWarnFloorMs);
        CHECK(Near(Tune::kBoltPct.normal, 20.f) && Near(Tune::kBoltPct.heroic, 40.f));
        CHECK(Near(Tune::kOverloadPct.normal, 35.f) && Near(Tune::kOverloadPct.heroic, 70.f));
        CHECK(Tune::kGroundedMs == 8000 && Tune::kRecastStopMs == 4000 && Tune::kRecastCastMs == 3000);
    }

    void TestSpread()
    {
        CHECK(SpreadCharges(5, 0).empty());
        std::vector<std::uint32_t> const a = SpreadCharges(7, 3);
        CHECK(a.size() == 3 && a[0] == 3 && a[1] == 2 && a[2] == 2);
        std::vector<std::uint32_t> const b = SpreadCharges(2, 5);
        CHECK(b.size() == 5 && b[0] == 1 && b[1] == 1 && b[2] == 0 && b[4] == 0);
        std::uint32_t sum = 0;
        for (std::uint32_t n : SpreadCharges(23, 5))
            sum += n;
        CHECK(sum == 23);
    }

    // One heroic shield of `charges`: `spenders` players try a direct hit on him every 0.5 s, in order, each on its
    // own 1.5 s gap. Player 0 is the tank and never holds; with `bots`, every other one holds at `holdAt` Static. The
    // shield ends spent out or at 12 s (the leftovers thrown).
    struct ShieldRun
    {
        std::vector<std::uint32_t> zaps;
        std::vector<float> pct;
        std::uint32_t thrown = 0;
        std::uint64_t spentOutMs = 0;
    };

    ShieldRun RunShield(std::uint32_t charges, std::uint32_t spenders, bool bots,
        std::uint32_t holdAt = Tune::kHoldAtStatic.heroic)
    {
        ShieldRun run;
        run.zaps.assign(spenders, 0);
        run.pct.assign(spenders, 0.f);
        std::vector<std::uint64_t> last(spenders, 0);
        for (std::uint64_t now = 0; now < Tune::kShieldLifeMs.heroic && charges; now += 500)
        {
            for (std::uint32_t i = 0; i < spenders && charges; ++i)
            {
                std::uint32_t const stacks = run.zaps[i];       // every zap of one shield refreshes the 10 s Static
                if (bots && i != 0 && stacks >= holdAt)
                    continue;
                if (!CanSpend(stacks != 0, last[i], now))
                    continue;
                last[i] = now;
                --charges;
                run.pct[i] += ZapPct(true, stacks);
                run.zaps[i] = StaticAfterZap(true, stacks);
                if (!charges)
                    run.spentOutMs = now;
            }
        }
        run.thrown = charges;
        return run;
    }

    void TestRule20()
    {
        CHECK(Rule20::kHeroicCycleMs == 25000);
        CHECK(Rule20::kHeroicSpendable == 8);
        CHECK(ShieldCharges(true, 0) <= Rule20::kHeroicSpendable);     // the first heroic shield can be spent out
        // D5 Q1 B: each attacker on its own 1.5 s gap, so five players spend up to 40 a 12 s shield, and every
        // heroic shield up to the charge ceiling fits (the growth stays uncapped below the ceiling).
        CHECK(Rule20::kGroupSize == 5 && Rule20::kHeroicGroupSpendable == 40);
        CHECK(Tune::kChargeCeiling == 40);
        for (std::uint32_t cycle = 0; cycle < 40; ++cycle)
            CHECK(ShieldCharges(true, cycle) <= Rule20::kHeroicGroupSpendable);
        CHECK(ShieldCharges(true, 8) == 24 && ShieldCharges(true, 16) == 40 && ShieldCharges(true, 30) == 40);
        // Five attackers hitting every 0.5 s through one 12 s shield, each on its own gap: 8 spends each, 40 in all.
        std::uint32_t spent = 0;
        for (std::uint32_t attacker = 0; attacker < Rule20::kGroupSize; ++attacker)
        {
            bool before = false;
            std::uint64_t last = 0;
            for (std::uint64_t now = 0; now < Tune::kShieldLifeMs.heroic; now += 500)
            {
                if (!CanSpend(before, last, now))
                    continue;
                before = true;
                last = now;
                ++spent;
            }
        }
        CHECK(spent == Rule20::kHeroicGroupSpendable);

        // T-3: the flat zap and the hold at 6. Each heroic shield of the kill (cycles 0-8, 8 to 24 charges), for a bot
        // group (the tank who never holds and three DPS bots who hold at 6 Static; the healer deals no damage) and
        // for five humans who never hold: nothing thrown, every player's zaps of the shield under the row.
        CHECK(Rule20::kHeroicZapsUnderRow == 6 && Rule20::kBotSpenders == 4 && Rule20::kBotGroupUnderRow == 24);
        CHECK(Rule20::kHeroicKillCycles == 9 && ShieldCharges(true, Rule20::kHeroicKillCycles - 1) == 24);
        for (std::uint32_t cycle = 0; cycle < Rule20::kHeroicKillCycles; ++cycle)
        {
            ShieldRun const bots = RunShield(ShieldCharges(true, cycle), Rule20::kBotSpenders, true);
            CHECK(bots.thrown == 0);
            for (std::uint32_t i = 0; i < Rule20::kBotSpenders; ++i)
                CHECK(bots.zaps[i] <= Rule20::kHeroicZapsUnderRow && bots.pct[i] < Rule20::kRowPct);
            ShieldRun const humans = RunShield(ShieldCharges(true, cycle), Rule20::kGroupSize, false);
            CHECK(humans.thrown == 0);
            for (std::uint32_t i = 0; i < Rule20::kGroupSize; ++i)
                CHECK(humans.zaps[i] <= 5 && humans.pct[i] <= 75.f + 0.01f);
        }
        // The last shield of the kill: 6 zaps each, 90%, spent out by 7.5 s.
        ShieldRun const last = RunShield(24, Rule20::kBotSpenders, true);
        CHECK(last.zaps[0] == 6 && last.zaps[1] == 6 && last.zaps[3] == 6 && Near(last.pct[0], 90.f));
        CHECK(last.spentOutMs == 7500);
        // Past the kill (a slow group's cycle 10, 26 charges): the DPS bots hold at 6 and the tank spends the other 8
        // (120% of his row) before the clock; nothing thrown. The bound the report names.
        ShieldRun const over = RunShield(ShieldCharges(true, 9), Rule20::kBotSpenders, true);
        CHECK(over.thrown == 0 && over.zaps[0] == 8 && over.zaps[1] == 6);
        // The old hold at 2 on the same 24: the DPS bots stop at 2, the tank spends 8 on his gap, 10 are thrown.
        ShieldRun const oldHold = RunShield(24, Rule20::kBotSpenders, true, Tune::kHoldAtStatic.normal);
        CHECK(oldHold.thrown == 10);
        // Section 10, R-1 Q4 B (per dispel): purges only lower the charges, so every shield of the kill purged any
        // number of times (each dispel halving what is left) still throws nothing and keeps every player under the
        // row, for bots and for humans.
        for (std::uint32_t cycle = 0; cycle < Rule20::kHeroicKillCycles; ++cycle)
            for (std::uint32_t purges = 1; purges <= 5; ++purges)
            {
                std::uint32_t charges = ShieldCharges(true, cycle);
                for (std::uint32_t p = 0; p < purges; ++p)
                    charges = ChargesAfterDispel(true, charges);
                ShieldRun const bots = RunShield(charges, Rule20::kBotSpenders, true);
                ShieldRun const humans = RunShield(charges, Rule20::kGroupSize, false);
                CHECK(bots.thrown == 0 && humans.thrown == 0);
                for (std::uint32_t i = 0; i < Rule20::kBotSpenders; ++i)
                    CHECK(bots.zaps[i] <= Rule20::kHeroicZapsUnderRow && bots.pct[i] < Rule20::kRowPct);
                for (std::uint32_t i = 0; i < Rule20::kGroupSize; ++i)
                    CHECK(humans.pct[i] < Rule20::kRowPct);
            }
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_lorgus_jett_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_lorgus_jett_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_LORGUS), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        // D5 Q1 B: the spend gap is kept per attacker (the owner player's guid), cleared with every shield.
        CHECK(text.find("std::map<ObjectGuid, uint64> _lastSpendBy;") != std::string::npos);
        CHECK(text.find("_lastSpendBy[player->GetGUID()] = _now;") != std::string::npos);
        CHECK(text.find("_spentAny") == std::string::npos && text.find("_lastSpendAt") == std::string::npos);
        CHECK(text.find("void AddSC_boss_lorgus_jett_rework()") != std::string::npos);

        // D5 pins: the bars through the kit latch (rule 86), the hold (rule 104), the kicks and the purge, the totem
        // scripts registered and NoAssist in their tick, only direct hits spend a charge.
        CHECK(text.find("DungeonKit::BarLatch _bars;") != std::string::npos);
        CHECK(text.find("HoldEntry::Attacks(NPC_LORGUS, SPELL_LIGHTNING_SHIELD).ForBotsAt(held)") != std::string::npos);
        CHECK(text.find("BotCondition::Stacks(SPELL_STATIC") != std::string::npos);
        CHECK(text.find("uint32(SPELL_LIGHTNING_BOLT), Tune::kBoltKickPriority") != std::string::npos);
        CHECK(text.find("uint32(SPELL_SHIELD_RECAST), Tune::kRecastKickPriority") != std::string::npos);
        CHECK(text.find("d.purges.emplace_back(uint32(NPC_LORGUS), uint32(SPELL_LIGHTNING_SHIELD)")
            != std::string::npos);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(npc_bfd_stormcall_totem_rework, ") != std::string::npos);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(npc_bfd_grounding_totem_rework, ") != std::string::npos);
        std::size_t const totem = text.find("struct npc_bfd_lorgus_totem");
        std::size_t const boss = text.find("struct boss_lorgus_jett_rework");
        std::size_t const totemAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", totem);
        CHECK(totem != std::string::npos && boss != std::string::npos && totemAssist < boss);
        CHECK(text.find("type != DIRECT_DAMAGE && type != SPELL_DIRECT_DAMAGE") != std::string::npos);
        CHECK(text.find(".Weakened()") != std::string::npos);
        // R-1-B n1: the static test firing tops the player up to the hold through StaticToHold.
        CHECK(text.find("StaticToHold(_heroic, DungeonKit::Stacks(target, SPELL_STATIC))") != std::string::npos);
        // No per-boss latch copy (the kit_bar_latch rule).
        CHECK(text.find("struct BarState") == std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestIdsAndTags();
    TestCharges();
    TestZap();
    TestSpendDispelRegen();
    TestBoltsAndShield();
    TestSpread();
    TestRule20();
    TestSource();
    return Report("blackfathom_deeps_lorgus_jett_test");
}

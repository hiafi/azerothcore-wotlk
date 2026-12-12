// Host tests for AkumaiLogic.h and boss_akumai_rework.cpp (D8, Aku'mai; the stub WP-S0 pre-wired, handoff
// section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration).
// D8's rules: the ids, the numbers and their order (heroic at or above normal), the timeline (no cast window
// overlaps another), the stacks and their ceiling, the wash and the pools' water, the glow steps, the GPS pools (no
// overlap at the built radius, PoolAt), the puddles kept off the pools, the tank's pool, the lob, the globule's
// clock, the R-1-C fixes (the aura cap, the thrown kit's puddle, the pruned handles), the rule 20 numbers and the
// source rules (rule 108 switch, the bots' Soak, the park, the add's NoAssist).
#include "../src/BlackfathomDeeps/AkumaiLogic.h"
#include "check.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace Akumai;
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
        CHECK(kSpellSlice.first == 221420 && kSpellSlice.last == 221479);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1030 && kTagBlock.last == 1039);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsAkumai.Contains(kTagBlock.first) && R::kDrillTagsAkumai.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_AKUMAI && kSlot == 7);
        CHECK(kEntry == 4829);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_akumai_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_akumai_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior24) * double(R::HealthModifier::kAkumai) - 1e-6);
        CHECK(built >= double(R::Health::kAkumai.normal));
        CHECK(built <= double(R::Health::kAkumai.normal) + 5.0);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_akumai_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(");
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_akumai_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_AKUMAI), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_akumai_rework()") != std::string::npos);
    }
}

namespace
{
    bool Near(float a, float b, float eps = 1e-4f)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestIds()
    {
        CHECK(SPELL_BLAST == 221420);
        CHECK(SPELL_BURST_LOOK == 221434);
        CHECK(kSpellsUsed == 15);
        CHECK(SPELL_BLAST + kSpellsUsed - 1 <= kSpellSlice.last);
        // G1 row 10's tags (drill registry) and D8's own two.
        CHECK(TAG_BLAST == 1030 && TAG_POOL == 1031 && TAG_SPIT == 1032 && TAG_PARK == 1033 && TAG_DARK_POOL == 1034);
        CHECK(TAG_BURST == 1035 && TAG_PUDDLE == 1036);
        CHECK(kTagBlock.Contains(TAG_PUDDLE));
        CHECK(NPC_CLEANSING_POOL == 301950 && NPC_CORROSIVE_GLOBULE == 301951 && NPC_VOID_GLOBULE == 301952);
        CHECK(NPC_VOIDSPAWN == 301953 && NPC_SPIT_PUDDLE == 301954);
        CHECK(R::kCreaturesAkumai.Contains(NPC_SPIT_PUDDLE));
        CHECK(TEXT_BLAST_MARK == 0 && TEXT_POOL_DARK == 1 && TEXT_VOID_PULL == 2 && TEXT_DARK_PROTECTION == 3);
    }

    void TestNumbers()
    {
        AkumaiNumbers const n = NumbersFor(false);
        AkumaiNumbers const h = NumbersFor(true);
        // The Build spec's values.
        CHECK(n.blastMarks == 1 && h.blastMarks == 2);
        CHECK(Near(n.blastPct, 30.f) && Near(h.blastPct, 60.f));
        CHECK(Near(BlastPassPct(n.blastPct), 10.f) && Near(BlastPassPct(h.blastPct), 20.f));
        CHECK(n.blastWeakened && !h.blastWeakened);
        CHECK(Near(n.spitPct, 20.f) && Near(h.spitPct, 40.f));
        CHECK(n.spitWeakened && !h.spitWeakened);
        CHECK(!n.puddles && h.puddles);
        CHECK(n.biteEveryMs == 10000 && h.biteEveryMs == 8000);
        CHECK(n.cloudEveryMs == 30000 && h.cloudEveryMs == 30000);
        CHECK(n.poolWashes == 0 && h.poolWashes == 8);
        CHECK(!n.globulesBurst && h.globulesBurst);
        CHECK(n.globuleHealth == 300 && h.globuleHealth == 1500);
        CHECK(h.globuleBurstMs == 10000 && Near(h.burstPct, 20.f));
        CHECK(h.puddleLifeMs == 20000 && Near(h.puddlePct, 2.f));
        // Value order: heroic at or above normal on every value (a faster cadence is a smaller period).
        CHECK(h.blastMarks >= n.blastMarks && h.blastPct >= n.blastPct && h.spitPct >= n.spitPct);
        CHECK(h.biteEveryMs <= n.biteEveryMs && h.cloudEveryMs <= n.cloudEveryMs);
        CHECK(h.blastEveryMs <= n.blastEveryMs && h.spitEveryMs <= n.spitEveryMs);
        CHECK(h.globuleHealth >= n.globuleHealth);
        StackDef const cn = CorrosionDef(false);
        StackDef const ch = CorrosionDef(true);
        CHECK(cn.Set() && ch.Set());
        CHECK(cn.auraSpell == SPELL_CORROSION && cn.tickSpell == SPELL_CORROSION_TICK);
        CHECK(Near(cn.tickPct, 1.f) && Near(ch.tickPct, 1.5f));
        CHECK(cn.globuleEntry == NPC_CORROSIVE_GLOBULE && cn.burstSpell == SPELL_BURST_HIT);
        // F70: normal 3 (the tank with the group), heroic 4, the tank 5.
        CHECK(cn.washAt == 3 && cn.tankWashAt == 3 && ch.washAt == 4 && ch.tankWashAt == 5);
        CHECK(!StackDef().Set());
        KitSpells const kit;
        CHECK(kit.stack == StackKind::Corrosion && kit.school == 3 && !kit.puddlesStay);
        CHECK(kit.blastBar == SPELL_BLAST && kit.spitHit == SPELL_SPIT_HIT && kit.puddleTag == TAG_PUDDLE);
        // Rule 7: every warning at or above the floor.
        CHECK(Tune::kBlastMarkMs >= Tune::kWarnFloorMs && Tune::kSpitWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kBlastPasses == 3);
        // Rule 108: off until V's smoke answer.
        CHECK(!Tune::kDrawFloorMarkers);
    }

    // No cast window overlaps another in the first 300 s: the Blast (bar and breath), the Spit (its warning) and the
    // Cloud (its bar): responses at once stay 3 (S:1340).
    void TestTimeline()
    {
        for (std::uint32_t t = 0; t <= 300000; t += 250)
        {
            bool blast = false;
            for (std::uint32_t at = Tune::kBlastFirstMs; at <= 300000; at += Tune::kBlastEveryMs)
                blast = blast || (t >= at && t < at + Tune::kBlastMarkMs + Tune::kBlastBreathMs);
            bool spit = false;
            for (std::uint32_t at = Tune::kSpitFirstMs; at <= 300000; at += Tune::kSpitEveryMs)
                spit = spit || (t >= at && t < at + Tune::kSpitWarnMs);
            bool cloud = false;
            for (std::uint32_t at = Tune::kCloudFirstMs; at <= 300000; at += Tune::kCloudEveryMs)
                cloud = cloud || (t >= at && t < at + Tune::kCloudCastMs);
            CHECK(int(blast) + int(spit) + int(cloud) <= 1);
        }
        CHECK(Tune::kSpitFirstMs - Tune::kBlastFirstMs == Tune::kBlastEveryMs / 2);
        CHECK(NextDue(8000, 20000, 8000) == 28000);
        CHECK(NextDue(8000, 20000, 40000) == 50000);     // late: never two at once
    }

    void TestStacks()
    {
        CHECK(StacksAfter(0, 1).stacks == 1 && !StacksAfter(0, 1).capped);
        CHECK(StacksAfter(3, -5).stacks == 0);
        CHECK(StacksAfter(Tune::kStackCeiling, 1).stacks == Tune::kStackCeiling);
        CHECK(StacksAfter(Tune::kStackCeiling, 1).capped);
        CHECK(Tune::kStackCeiling < 255);       // rule 25: under the client's counter
        CHECK(Near(TickPct(1.5f, 4), 6.f));
        // S:1356: a Blast (30%) and its 3 stacks ticking for 20 s (60%) stay under 100% on normal.
        CHECK(NumbersFor(false).blastPct + TickPct(CorrosionDef(false).tickPct, 3) * 20.f < 100.f);
    }

    void TestWash()
    {
        WashTake t = TakeWash(5, 2, 0, false);
        CHECK(t.corrosion == 5 && t.seep == 2 && t.Total() == 7);
        t = TakeWash(5, 2, 4, true);
        CHECK(t.seep == 2 && t.corrosion == 2);     // Seep first, then what the water allows
        t = TakeWash(3, 0, 8, true);
        CHECK(t.corrosion == 3 && t.seep == 0);
        t = TakeWash(3, 1, 0, true);
        CHECK(t.Total() == 0);
        CHECK(WashesAfter(8, 3) == 5 && WashesAfter(2, 5) == 0);
        CHECK(PoolClaimRank(false, 0) == 1 && PoolClaimRank(true, 6) == 6 && PoolClaimRank(true, 0) == 0);
        // The glow: eight steps, shrinking, full at 8, the floor at 1.
        float last = 2.f;
        for (std::uint32_t left = 8; left >= 1; --left)
        {
            float const f = PoolGlowFraction(left, 8);
            CHECK(f < last);
            last = f;
        }
        CHECK(Near(PoolGlowFraction(8, 8), 1.f) && Near(PoolGlowFraction(1, 8), Tune::kPoolGlowFloor));
        CHECK(Near(PoolGlowFraction(3, 0), 1.f));   // normal: no limit, full
    }

    void TestPools()
    {
        auto const& pools = R::kAkumaiPools;
        // The user's GPS spots: no two overlap at the built radius (the spec's 5 would: pools 0 and 1 are 6.5 apart).
        float closest = 1000.f;
        for (std::size_t i = 0; i < pools.size(); ++i)
            for (std::size_t j = i + 1; j < pools.size(); ++j)
                closest = std::min(closest, std::hypot(pools[i].x - pools[j].x, pools[i].y - pools[j].y));
        CHECK(closest > 2.f * Tune::kPoolRadiusYd);
        CHECK(closest < 2.f * 5.f);
        for (std::size_t i = 0; i < pools.size(); ++i)
        {
            auto at = PoolAt(pools[i].x, pools[i].y, pools[i].z, pools);
            CHECK(at && *at == i);
            at = PoolAt(pools[i].x + Tune::kPoolRadiusYd - 0.1f, pools[i].y, pools[i].z, pools);
            CHECK(at.has_value());
            CHECK(!PoolAt(pools[i].x, pools[i].y, pools[i].z + Tune::kPoolZBandYd + 1.f, pools));
            CHECK(!PuddleClearOfPools(pools[i].x, pools[i].y, pools));
        }
        CHECK(!PoolAt(R::kAkumaiTankSpot.x, R::kAkumaiTankSpot.y, R::kAkumaiTankSpot.z, pools));
        CHECK(PuddleClearOfPools(R::kAkumaiTankSpot.x, R::kAkumaiTankSpot.y, pools));
        // Every pool inside her arena.
        for (auto const& p : pools)
            CHECK(R::AkumaiArena().Contains(DungeonKit::Vec2{ p.x, p.y }, p.z));
        // The tank's pool: never dark, the most water (heroic), then the nearest; normal: the nearest.
        std::array<PoolChoice, 4> c{ { { 3, false, 10.f }, { 6, false, 30.f }, { 6, false, 20.f }, { 8, true, 5.f } } };
        CHECK(BestPool(c, true) == std::optional<std::size_t>(2));
        CHECK(BestPool(c, false) == std::optional<std::size_t>(0));
        for (auto& p : c)
            p.dark = true;
        CHECK(!BestPool(c, true));
    }

    void TestLobAndGlobule()
    {
        CHECK(LobLaunchDelayMs(0.f) == Tune::kSpitWarnMs);
        CHECK(LobLaunchDelayMs(20.f) == 1000);
        CHECK(LobLaunchDelayMs(60.f) == 0);
        CHECK(GlobuleStage(0) == 0 && GlobuleStage(6999) == 0);
        CHECK(GlobuleStage(7000) == 1 && GlobuleStage(8600) == 2 && GlobuleStage(10000) == 3);
    }

    // R-1-C n2: the aura shows the ledger up to its own cap; m2: the puddle of the kit a glob was thrown with; m3: the
    // tracked handles pruned of the gone ones.
    void TestReviewFixes()
    {
        CHECK(ShownStacks(5, 9) == 5 && ShownStacks(9, 9) == 9 && ShownStacks(10, 9) == 9);
        CHECK(ShownStacks(40, 0) == 40);                    // no cap on the aura: the ledger itself
        KitSpells const corrosive;
        PuddleSpec const fades = PuddleFor(corrosive, 20000);
        CHECK(!fades.stays && fades.lifeMs == 20000 && fades.school == 3);
        CHECK(fades.hit == SPELL_PUDDLE_HIT && fades.look == SPELL_PUDDLE_LOOK && fades.tag == TAG_PUDDLE);
        KitSpells stay = corrosive;
        stay.puddlesStay = true;
        CHECK(PuddleFor(stay, 20000).stays && PuddleFor(stay, 20000).lifeMs == 0);
        std::vector<int> handles{ 1, 2, 3, 4, 5, 0 };
        CHECK(PruneHandles(handles, [](int h) { return h != 0 && h % 2 == 1; }) == 3);
        CHECK((handles == std::vector<int>{ 1, 3, 5 }));
        CHECK(PruneHandles(handles, [](int) { return true; }) == 0 && handles.size() == 3);
        std::string const text = ReadFile(SourceDir() / "boss_akumai_rework.cpp");
        // m2: the spec is taken at the throw and the landing uses it, never the kit of the moment.
        CHECK(text.find("lob.spec = PuddleFor(_kit, _numbers.puddleLifeMs);") != std::string::npos);
        CHECK(text.find("AddPuddle(it->at, it->spec);") != std::string::npos);
        std::size_t const add = text.find("    void AddPuddle(Position const& at, PuddleSpec const& spec)");
        std::size_t const addEnd = text.find("    void UpdatePuddles()", add);
        CHECK(add != std::string::npos && addEnd != std::string::npos);
        CHECK(text.substr(add, addEnd - add).find("_kit.") == std::string::npos);
        // n1: the cap's line once a pull.
        CHECK(text.find("if (!_puddleCapLogged)") != std::string::npos);
        // n2: SyncAura clamps to the aura's StackAmount.
        CHECK(text.find("ShownStacks(stacks, info ? info->StackAmount : 0)") != std::string::npos);
        // m3: pruned on the 1 s stack tick.
        std::size_t const tick = text.find("_tickAt = NextDue(_tickAt, Tune::kStackTickMs, _now);");
        CHECK(tick != std::string::npos && text.find("PruneTracked();", tick) == text.find("PruneTracked();"));
        CHECK(text.find("PruneHandles(_handles,") != std::string::npos);
    }

    // Rule 20 (rule 111): the built heroic timeline at the pinned basis.
    void TestRule20()
    {
        CHECK(Rule20::kBossKillS == 101);
        CHECK(Rule20::kCloudCasts == 3 && Rule20::kCloudStacks == 15);
        CHECK(Rule20::kBiteStacks == 12);
        CHECK(Rule20::kUnavoidableStacks == 27 && Rule20::kUnavoidableStacks <= Rule20::kWater);
        CHECK(Rule20::kGlobuleSeconds == 22 && Rule20::kKillWithGlobulesS == 123);
    }

    void TestD8Source()
    {
        std::string const text = ReadFile(SourceDir() / "boss_akumai_rework.cpp");
        // The add's NoAssist (rule 29) before its UpdateVictim.
        std::size_t const add = text.find("struct npc_corrosive_globule_rework");
        CHECK(add != std::string::npos);
        std::size_t const update = text.find("void UpdateAI(", add);
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(npc_corrosive_globule_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)") != std::string::npos);
        // Rule 86: the latch's Check every tick before its gate.
        std::size_t const check = text.find("_bars.Check(me)");
        std::size_t const busy = text.find("_bars.Busy(me)");
        CHECK(check != std::string::npos && busy != std::string::npos && check < busy);
        // F70: the pools' Soak for the bots.
        for (char const* pin : { ".MissedSoak(BossMechanics::MissedSoakMode::Never)", ".OneClaimPerBot()",
            ".ClaimAt(cond)", ".NoClaimDuring(TAG_BLAST)", "Mechanic::SetClaimRank(me, p.soak", ".ParkTogether(me)",
            "ref.Damage(pct).TankDamage(pct)", "FloorMarker(ref, BossMechanics::Color::Red)",
            "PublishAgeLadder(me, _ladder", "Talk(TEXT_POOL_DARK)", "Talk(TEXT_BLAST_MARK, target)",
            "PuddleClearOfPools(", "Log(\"stack-ceiling\"", "Log(\"globule-capped\"", "Log(\"puddle-capped\"" })
            CHECK(text.find(pin) != std::string::npos);
        // Rule 108: no shape draws unless the switch says so (the park and the helpers are NoTelegraph outright).
        CHECK(text.find("if (Tune::kDrawFloorMarkers)") != std::string::npos);
        CHECK(text.find("uint32 constexpr kDisplayDarkPool = 90927;") != std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestSource();
    TestIds();
    TestNumbers();
    TestTimeline();
    TestStacks();
    TestWash();
    TestPools();
    TestLobAndGlobule();
    TestReviewFixes();
    TestRule20();
    TestD8Source();
    return Report("blackfathom_deeps_akumai_test");
}

// Host tests for DefendersLogic.h and defenders_sunken_temple.cpp (D8, the statue Defenders; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health, and
// the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D8 extends it with its own
// rules: the ids, the kit's values with this WP's ids, the powers and extras per Defender, the guard lists, the rules
// (WaveDue, RenewPick, MayRaise, PctOf), the summary line and the engine's source rules (both AIs, the end paths).
#include "../src/SunkenTemple/DefendersLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <set>
#include <string>
#include <vector>

using namespace Defenders;
namespace R = SunkenTempleRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "SunkenTemple";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    bool Has(std::string const& text, std::string const& what)
    {
        return text.find(what) != std::string::npos;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 224310 && kSpellSlice.last == 224369);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1570 && kTagBlock.last == 1589);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302210 && kCreatureSlice.last == 302219);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kFirstSlot == 9 && kLastSlot == 14);
        CHECK(std::string(kKey) == R::kKeyDefenders);
        for (std::uint32_t i = 0; i < R::kStatueCount; ++i)
            CHECK(R::DefenderSlot(R::kDefenderEntries[i]) == kFirstSlot + i);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kStatueDefender.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestIds()
    {
        CHECK(SPELL_STRIKE == 224310 && SPELL_FIREBOLT == 224330);
        CHECK(SPELL_FIREBOLT - SPELL_STRIKE + 1 == kSpellsUsed);
        CHECK(NPC_VOIDWALKER == 302210 && NPC_SKELETON == 302215);
        CHECK(NPC_SKELETON - NPC_VOIDWALKER + 1 == kCreaturesUsed);
        CHECK(kGuardianEntries[0] == NPC_VOIDWALKER && kGuardianEntries[1] == NPC_SUCCUBUS
            && kGuardianEntries[2] == NPC_IMP);
        CHECK(std::string(kAddScriptName) == "npc_sunk_defender_add_rework");
        // G1-TAGS-READY's numbers (D8 block): the same mechanics at the same tags.
        CHECK(TAG_REND == 1570 && TAG_FRAILTY == 1571 && TAG_CLEAVE == 1572 && TAG_FORK == 1573);
        CHECK(TAG_TOTEM == 1574 && TAG_SHIELD_WALL == 1575 && TAG_VOLLEY == 1576 && TAG_GUARDIANS == 1577);
        CHECK(TAG_WARD == 1578 && TAG_LIVE == 1579 && TAG_BAR_BOLT == 1580 && TAG_BAR_WAVE == 1581);
    }

    void TestKit()
    {
        for (bool heroic : { false, true })
        {
            SunkenTempleKit::DefenderKit const k = KitFor(heroic);
            CHECK(k.rending.strikeSpell == SPELL_STRIKE && k.rending.bleedSpell == SPELL_REND);
            CHECK(k.frailty.castSpell == SPELL_FRAILTY_BAR);
            CHECK(k.frailty.debuffSpell == (heroic ? SPELL_FRAILTY_H : SPELL_FRAILTY));
            CHECK(k.fork.spell == SPELL_FORK_LOOK && k.fork.resolveSpell == SPELL_FORK && k.fork.tag == TAG_FORK);
            CHECK(k.wall.lookAura == SPELL_SHIELD_WALL && k.wall.tag == TAG_SHIELD_WALL);
            CHECK(k.volley.castSpell == SPELL_VOLLEY_BAR && k.volley.resolveSpell == SPELL_VOLLEY);
            CHECK(k.volley.tag == TAG_VOLLEY);
            CHECK(k.ward.wardEntry == NPC_HEALING_WARD && k.ward.healSpell == SPELL_WARD_HEAL);
            // KT-ST's preset values stand (the designer defaults).
            SunkenTempleKit::DefenderKit const preset = SunkenTempleKit::StatueDefenderKit(heroic);
            CHECK(k.rending.pctPerStack == preset.rending.pctPerStack);
            CHECK(k.rending.maxStacks == preset.rending.maxStacks);
            CHECK(k.frailty.damageTakenPct == preset.frailty.damageTakenPct);
            CHECK(k.fork.pct == preset.fork.pct && k.volley.pct == preset.volley.pct);
            CHECK(k.ward.lifeMs == preset.ward.lifeMs && k.ward.wardHealth == preset.ward.wardHealth);
            CHECK(k.wall.judgeRadiusYd == 12.f);
        }
        CHECK(KitFor(false).rending.maxStacks == 5 && KitFor(true).rending.maxStacks == 0);
    }

    void TestPowersAndExtras()
    {
        // Statue n's Defender holds power n (S0 Q7): one signature each, the kept stock kit around it.
        std::uint8_t seen = 0;
        for (std::uint32_t i = 0; i < R::kStatueCount; ++i)
        {
            std::uint32_t const entry = R::kDefenderEntries[i];
            std::uint8_t const mask = PowersOf(entry);
            CHECK(mask != 0 && (mask & (mask - 1)) == 0);
            CHECK((seen & mask) == 0);
            seen |= mask;
            CHECK(StatueOf(entry) == i + 1);
        }
        CHECK(seen == SunkenTempleKit::kAllDefenderPowers);
        CHECK(PowersOf(5720) == 0 && ExtrasOf(5720) == EXTRA_NONE && StatueOf(5720) == 0);
        CHECK(ExtrasOf(R::kDefenderEntries[0]) == EXTRA_NONE);                          // Gasher
        CHECK(ExtrasOf(R::kDefenderEntries[1]) == EXTRA_CLEAVE);                        // Zul'Lor
        CHECK(ExtrasOf(R::kDefenderEntries[2]) == EXTRA_TOTEM);                         // Zolo
        CHECK(ExtrasOf(R::kDefenderEntries[3]) == EXTRA_SLAM);                          // Loro
        CHECK(ExtrasOf(R::kDefenderEntries[4]) == (EXTRA_GUARDIANS | EXTRA_BOLT));      // Hukku
        CHECK(ExtrasOf(R::kDefenderEntries[5]) == (EXTRA_WAVE | EXTRA_RENEW));          // Mijan
    }

    void TestGuards()
    {
        std::set<std::uint32_t> all;
        std::uint32_t count = 0;
        for (std::uint32_t statue = 1; statue <= R::kStatueCount; ++statue)
            for (std::uint32_t id : GuardsOf(statue))
                if (id)
                {
                    all.insert(id);
                    ++count;
                }
        CHECK(count == 16 && all.size() == count);      // P089, P088, P094, P085, P095 three each; P086 one
        CHECK(GuardsOf(6)[0] == 33628 && GuardsOf(6)[1] == 0);
        CHECK(GuardsOf(0)[0] == 0 && GuardsOf(7)[0] == 0);
    }

    void TestTune()
    {
        // Heroic at least normal on every value (rule: heroic carries the mechanic further, never softer).
        CHECK(Tune::kStrikePct.heroic >= Tune::kStrikePct.normal);
        CHECK(Tune::kCleavePct.heroic >= Tune::kCleavePct.normal);
        CHECK(Tune::kCleaveTankPct.heroic >= Tune::kCleaveTankPct.normal);
        CHECK(Tune::kSlamPct.heroic >= Tune::kSlamPct.normal && Tune::kBoltPct.heroic >= Tune::kBoltPct.normal);
        CHECK(Tune::kLashPct.heroic >= Tune::kLashPct.normal);
        CHECK(Tune::kFireboltPct.heroic >= Tune::kFireboltPct.normal);
        CHECK(Tune::kTotemHealth.heroic >= Tune::kTotemHealth.normal);
        CHECK(Tune::kSkeletonHealth.heroic >= Tune::kSkeletonHealth.normal);
        CHECK(Tune::kGuardianHealth.heroic >= Tune::kGuardianHealth.normal);
        CHECK(Tune::kWaveHealPct.heroic >= Tune::kWaveHealPct.normal);
        // Rule 7: every warned shape warns at least the floor.
        CHECK(Tune::kCleaveWarnMs >= Tune::kWarnFloorMs);
        // A kick reward below the Volley's priority.
        CHECK(Tune::kKickBolt < KitFor(false).volley.kickPriority);
        CHECK(Tune::kKickWave < KitFor(false).volley.kickPriority);
        CHECK(Tune::kSkeletonCeiling >= 1 && Tune::kRaiseEveryMs <= Tune::kTotemLifeMs);
    }

    void TestRules()
    {
        CHECK(WaveDue(49.f, 0, 0) && !WaveDue(50.f, 0, 0) && !WaveDue(10.f, 999, 1000));
        CHECK(!RenewPick({}, 90.f));
        CHECK(!RenewPick({ 95.f, 100.f }, 90.f));
        CHECK(RenewPick({ 95.f, 60.f, 40.f }, 90.f) == std::optional<std::size_t>(2));
        CHECK(RenewPick({ 80.f, 80.f }, 90.f) == std::optional<std::size_t>(0));
        CHECK(MayRaise(Tune::kRaiseEveryMs, 0) && !MayRaise(Tune::kRaiseEveryMs - 1, 0));
        CHECK(!MayRaise(Tune::kRaiseEveryMs, Tune::kSkeletonCeiling));
        CHECK(PctOf(10000, 5.f) == 500 && PctOf(10000, 0.f) == 0);
        Counters c;
        c.bolts = 3;
        c.waveKicks = 2;
        std::string const line = SummaryLine(c);
        CHECK(Has(line, "bolts=3") && Has(line, "wave_kicks=2") && Has(line, "adds_killed=0"));
        CHECK(Has(line, "guards=0") && Has(line, "skeleton_ceiling=0"));
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "defenders_sunken_temple.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_atalai_defender_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_atalai_defender_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, DefenderSlot(creature->GetEntry()))"));
        }
        {
            // The add AI: NoAssist before UpdateVictim, registered and named as defenders.py binds it.
            std::size_t const add = text.find("struct npc_sunk_defender_add_rework : public ScriptedAI");
            std::size_t const update = text.find("void UpdateAI(", add);
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(add != std::string::npos && update != std::string::npos);
            CHECK(noAssist != std::string::npos && victim != std::string::npos && noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_sunk_defender_add_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
        }
        // KT-ST's driver, armed with this WP's kit; every end path through one Cleanup (rule 6).
        CHECK(Has(text, "_powers.Arm(me, KitFor(_heroic), PowersOf(me->GetEntry())"));
        CHECK(Has(text, "_powers.DamageTaken(me, attacker, damage);"));
        CHECK(Has(text, "_powers.OnSpellCast(me, spell);") && Has(text, "_powers.OnSpellFailed(me, spell);"));
        CHECK(Has(text, "_powers.Stop(me, why);"));
        CHECK(Has(text, "Cleanup(\"reset\");") && Has(text, "Cleanup(\"pull\");"));
        CHECK(Has(text, "Cleanup(\"evade\");") && Has(text, "Cleanup(\"death\");"));
        CHECK(Has(text, "Summary(\"evade\");") && Has(text, "Summary(\"death\");"));
        CHECK(Has(text, "LogSummary(me, kKey,"));
        CHECK(Has(text, "summons.DespawnAll();"));
        // F-1: the kept stock kits run on the kit's shared DefenderExtras driver (no local copy left), and the held
        // shapes keep his ledge (rule 12: SetBounds before Arm).
        CHECK(Has(text, "SunkenTempleKit::DefenderExtras _extras;"));
        CHECK(Has(text, "_extras.Arm(me, _extraBits, _heroic, _bounds, std::move(hooks));"));
        CHECK(Has(text, "hooks.renewAllies = [this]() { return Guards(); };"));
        CHECK(Has(text, "_extras.Update(me, diff);") && Has(text, "_extras.Act(me);"));
        CHECK(Has(text, "_extras.OnSpellCast(me, spell);") && Has(text, "_extras.OnSpellFailed(me, spell);"));
        CHECK(Has(text, "_extras.OnAddDied(summon);") && Has(text, "_extras.Stop(me);"));
        CHECK(Has(text, "SummaryLine(_extras.Counters())"));
        for (char const* gone : { "void Cleave(", "void Totem(", "void UpdateTotems(", "void RaiseSkeleton(",
                 "bool ShieldSlam(", "void SummonGuardians(", "void StartBolt(", "void StartWave(", "void Renew(",
                 "void OnBarEnded(DungeonKit::BarResult const& r)\n    {\n        switch (r.tag)\n        {\n"
                 "            case TAG_BAR_BOLT", "kBoltBar", "kWaveBar", "_ceilingLogged" })
            CHECK(!Has(text, gone));
        {
            std::size_t const set = text.find("_powers.SetBounds(_bounds);");
            std::size_t const arm = text.find("_powers.Arm(me, KitFor(_heroic)");
            CHECK(set != std::string::npos && arm != std::string::npos && set < arm);
        }
        // The guard link both ways, by spawn id.
        CHECK(Has(text, "GetCreatureBySpawnIdStore().equal_range(spawnId)"));
        CHECK(Has(text, "PullGuards(who);") && Has(text, "PollGuards(diff);"));
        CHECK(Has(text, "{ \"state\",") && Has(text, "{ \"guards\","));
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_defenders_sunken_temple_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestIds();
    TestKit();
    TestPowersAndExtras();
    TestGuards();
    TestTune();
    TestRules();
    TestSource();
    return Report("sunk_defenders_test");
}

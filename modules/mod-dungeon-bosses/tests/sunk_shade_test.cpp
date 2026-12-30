// Host tests for ShadeOfEranikusLogic.h and boss_shade_of_eranikus_rework.cpp (D6, the Shade of Eranikus): the spell
// slice, the tag block (G1's numbers) and the creature slice, the entry and the key, the health, the timetable (the
// 30 s cycle, the Roar's skips, his own sleeps on the 45 s clock, the clouds and the heroic sets), the sleep and
// Restless rules, the Soak counts, the personal Nightmares, the rule 20 budget, and the source rules (NoAssist before
// UpdateVictim in every struct, the registrations, the hooks ShadeFight.h promises D6H).
#include "../src/SunkenTemple/ShadeOfEranikusLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <numeric>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace ShadeOfEranikus;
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
        CHECK(kSpellSlice.first == 224060 && kSpellSlice.last == 224159);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1510 && kTagBlock.last == 1529);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302160 && kCreatureSlice.last == 302174);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_SHADE && kSlot == 8);
        CHECK(kEntry == 5709);
        CHECK(std::string(kKey) == R::kKeyShade);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kShade.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSpellsAndTags()
    {
        CHECK(SPELL_SH_CLOUD_LOOK == 224060 && SPELL_SH_SLEPT == 224079);
        CHECK(kSpellsUsed == 20);
        std::set<std::uint32_t> const spells = { SPELL_SH_CLOUD_LOOK, SPELL_SH_SLEEP, SPELL_SH_RESTLESS,
            SPELL_SH_RESTLESS_HIT, SPELL_SH_NIGHTMARE_BAR, SPELL_SH_NIGHTMARE, SPELL_SH_ROAR_BAR, SPELL_SH_ROAR,
            SPELL_SH_ROAR_FEAR, SPELL_SH_BREATH_LOOK, SPELL_SH_BREATH, SPELL_SH_CORROSION, SPELL_SH_SWEEP_LOOK,
            SPELL_SH_SWEEP, SPELL_SH_POISON, SPELL_SH_POISON_IMPACT, SPELL_SH_DREAMER_SLEEPS, SPELL_SH_PULSE,
            SPELL_SH_DREAM_RETURNS, SPELL_SH_SLEPT };
        CHECK(spells.size() == kSpellsUsed);
        for (std::uint32_t id : spells)
            CHECK(kSpellSlice.Contains(id));
        // G1-TAGS-READY row 6: the same number for the same mechanic.
        CHECK(TAG_SH_CLOUD == 1510 && TAG_SH_NIGHTMARE_SOAK == 1511 && TAG_SH_ROAR == 1512);
        CHECK(TAG_SH_BREATH == 1513 && TAG_SH_SWEEP == 1514 && TAG_SH_DREAMWALKER == 1515);
        CHECK(TAG_SH_WHELP == 1516 && TAG_SH_NIGHTMARE_ADD == 1517 && TAG_SH_LIVE == 1518);
        // The WP's own live-only tags, inside the block and below D6H's.
        for (std::uint32_t tag : { std::uint32_t(TAG_SH_NIGHTMARE), std::uint32_t(TAG_SH_ROAR_BAR),
            std::uint32_t(TAG_SH_NIGHTMARE_BAR), std::uint32_t(TAG_SH_PULSE) })
            CHECK(tag >= 1519 && kTagBlock.Contains(tag) && !R::kDrillTagsShadeHardMode.Contains(tag));
        CHECK(NPC_SH_DREAMWALKER == 302160 && NPC_SH_WHELP == 302161 && NPC_SH_NIGHTMARE == 302162);
        CHECK(NPC_SH_CLOUD == 302163 && kCreatureSlice.Contains(NPC_SH_CLOUD));
        CHECK(JoinsHisFight(NPC_SH_DREAMWALKER) && JoinsHisFight(NPC_SH_WHELP) && JoinsHisFight(NPC_SH_NIGHTMARE));
        CHECK(!JoinsHisFight(NPC_SH_CLOUD) && !JoinsHisFight(kEntry));
        CHECK(kTextGroupLastD6 >= SAY_SH_DEATH);
        CHECK(Visuals::SH_CLOUD == 94212 && Visuals::SH_NIGHTMARE == 94214 && Visuals::SH_SLEEP == 94216);
    }

    void TestTimetable()
    {
        // The 30 s cycle (S:1340): Breath 5, 15, 25; Sweep 10, 20; Roar 12; Nightmare cast 22, lands 26; poison 27.
        CHECK(BreathAt(0) == 5000 && BreathAt(1) == 15000 && BreathAt(2) == 25000 && BreathAt(3) == 35000);
        CHECK(SweepAt(0) == 10000 && SweepAt(1) == 20000 && SweepAt(2) == 40000 && SweepAt(3) == 50000);
        CHECK(RoarAt(0) == 12000 && RoarLandAt(0) == 15000 && RoarAt(2) == 72000);
        CHECK(NightmareCastAt(0) == 22000 && NightmareLandAt(0) == 26000);
        std::uint64_t const lands[] = { 26000, 56000, 86000, 116000, 146000 };
        for (std::uint32_t k = 0; k < 5; ++k)
            CHECK(NightmareLandAt(k) == lands[k]);
        CHECK(PoisonAt(0) == 27000 && PoisonAt(1) == 57000);
        // His own sleeps: 30, 75, 120, 165 (decision 47 B).
        std::uint64_t const sleeps[] = { 30000, 75000, 120000, 165000 };
        for (std::uint32_t k = 0; k < 4; ++k)
        {
            CHECK(DreamerSleepAt(k) == sleeps[k]);
            CHECK(DreamerWakeAt(k) == sleeps[k] + 10000);
            CHECK(IsDreamerSleepStart(sleeps[k]));
        }
        CHECK(!IsDreamerSleepStart(0) && !IsDreamerSleepStart(45000) && !IsDreamerSleepStart(29999));
        // The Roar is skipped at 72 and 162 s only (decision 59), in the first ten minutes.
        std::vector<std::uint32_t> skipped;
        for (std::uint32_t n = 0; n < 20; ++n)
            if (RoarSkipped(n))
                skipped.push_back(n);
        CHECK(skipped.size() >= 2 && skipped[0] == 2 && skipped[1] == 5);
        CHECK(RoarAt(2) == 72000 && RoarAt(5) == 162000);
        for (std::uint32_t n : skipped)
            CHECK(IsDreamerSleepStart(RoarLandAt(n)));
        // Normal clouds 2, 10, 18; heroic sets 11, 41, 71 (15 s before each Nightmare) of 5, 4, 3, 2, 1, then none.
        CHECK(CloudAt(0) == 2000 && CloudAt(1) == 10000 && CloudAt(2) == 18000);
        CHECK(SetAt(0) == 11000 && SetAt(1) == 41000 && SetAt(2) == 71000);
        std::uint32_t const sizes[] = { 5, 4, 3, 2, 1, 0, 0 };
        for (std::uint32_t k = 0; k < 7; ++k)
            CHECK(SetSize(k) == sizes[k]);
        CHECK(WhelpAt(0) == 20000 && WhelpAt(1) == 40000);
        // The second sleep runs into the third Nightmare, cast in his sleep (S:1362).
        CHECK(NightmareCastAt(2) > DreamerSleepAt(1) && NightmareCastAt(2) < DreamerWakeAt(1));
        // A cloud armed before the Nightmare's claim window opens is a shelter: the first normal clouds are.
        CHECK(CloudAt(0) + Tune::kCloudArmMs + Tune::kNightmareLeadMs < NightmareLandAt(0));
        CHECK(SetAt(0) + Tune::kCloudArmMs + Tune::kNightmareLeadMs < NightmareLandAt(0));
        CHECK(SetAt(0) + Tune::kCloudArmMs + Tune::kCloudLifeMs > NightmareLandAt(0) + Tune::kCloudAliveMarginMs);
    }

    void TestSleepRules()
    {
        // Sleeping is the shelter: 7% (the registry's 70% through the 90% cut) against 75% / 120% awake.
        CHECK(std::fabs(SleeperHitPct() - 70.f) < 0.01f);
        CHECK(std::fabs(AfterSleepPct(SleeperHitPct()) - Tune::kNightmareAsleepPct) < 0.01f);
        CHECK(Tune::kNightmarePct.normal == 75.f && Tune::kNightmarePct.heroic == 120.f);
        // The claimer is asleep at the landing: in 1.5 s before it, asleep by the next poll, the sleep lasts 2 s.
        CHECK(Tune::kNightmareLeadMs + Tune::kTickMs < Tune::kSleepMs);
        CHECK(Tune::kSleepMs - Tune::kNightmareLeadMs - Tune::kTickMs >= Tune::kNightmareStayMs);
        // A cloud entered at any moment of the bar holds its sleeper past the landing; outside the bar it is 2 s.
        std::uint64_t const land = NightmareLandAt(1);
        for (std::uint64_t t = NightmareCastAt(1); t < land; t += 50)
            CHECK(t + CloudSleepMs(t, land) >= land + Tune::kSleepPastLandingMs && CloudSleepMs(t, land) >= 2000);
        CHECK(CloudSleepMs(NightmareCastAt(1), land) == 4500 && CloudSleepMs(land - 1500, land) == 2000);
        CHECK(CloudSleepMs(land, land) == 2000 && CloudSleepMs(land + 1, land) == 2000);
        CHECK(CloudSleepMs(5000, 0) == 2000);
        // Restless: 10 s; heroic 5 s more for every earlier sleep; the 120 s technical ceiling.
        CHECK(RestlessMs(false, 0) == 10000 && RestlessMs(false, 7) == 10000);
        CHECK(RestlessMs(true, 0) == 10000 && RestlessMs(true, 1) == 15000 && RestlessMs(true, 4) == 30000);
        CHECK(RestlessMs(true, 22) == 120000 && !RestlessCeilingBinds(true, 22));
        CHECK(RestlessMs(true, 23) == 120000 && RestlessCeilingBinds(true, 23));
        CHECK(!RestlessCeilingBinds(false, 1000));
        // The Restless clock: whole seconds inside from the moment Restless starts.
        RestlessClock clock;
        CHECK(NewRestlessSeconds(clock, 2250) == 0);     // woke inside after 2 s of sleep: the clock starts here
        CHECK(NewRestlessSeconds(clock, 3000) == 0);
        CHECK(NewRestlessSeconds(clock, 3250) == 1);
        CHECK(NewRestlessSeconds(clock, 3500) == 0);
        CHECK(NewRestlessSeconds(clock, 5250) == 2);     // a long tick pays each second
        CHECK(NewRestlessSeconds(clock, 250) == 0);      // out and back in: a new stay
        CHECK(NewRestlessSeconds(clock, 1250) == 1);
        // A whelp's touch.
        CHECK(TouchWakes(2.5f) && TouchWakes(0.f) && !TouchWakes(2.6f));
    }

    void TestSoakCounts()
    {
        auto sum = [](std::vector<std::uint32_t> const& v) { return std::accumulate(v.begin(), v.end(), 0u); };
        CHECK(SoakCounts(5, 0).empty());
        std::vector<std::uint32_t> const two = SoakCounts(5, 2);
        CHECK(two.size() == 2 && two[0] == 3 && two[1] == 2 && sum(two) == 5);
        std::vector<std::uint32_t> const four = SoakCounts(5, 4);
        CHECK(four.size() == 4 && four[0] == 2 && four[3] == 1 && sum(four) == 5);
        std::vector<std::uint32_t> const many = SoakCounts(2, 5);
        CHECK(many.size() == 5 && many[0] == 1 && many[1] == 1 && many[2] == 0 && sum(many) == 2);
        CHECK(sum(SoakCounts(0, 3)) == 0);
    }

    void TestAddsAndHeals()
    {
        CHECK(PersonalNightmareHealth(0) == 8000 && PersonalNightmareHealth(1) == 10000);
        CHECK(PersonalNightmareHealth(4) == 16000);
        CHECK(PersonalNightmareHealth(46) == 100000 && !PersonalNightmareCeilingBinds(46));
        CHECK(PersonalNightmareHealth(47) == 100000 && PersonalNightmareCeilingBinds(47));
        CHECK(DreamHealAllowed(false, 0) && DreamHealAllowed(false, 1) && !DreamHealAllowed(false, 2));
        CHECK(DreamHealAllowed(true, 0) && DreamHealAllowed(true, 9));
        CHECK(Tune::kDreamwalkerHealth.normal == 12000 && Tune::kDreamwalkerHealth.heroic == 20000);
        CHECK(Tune::kWhelpHealth == 4000 && Tune::kWhelpsPerWave == 2);
    }

    void TestBudget()
    {
        CHECK(Budget::kHeroicNightmares == 160000);
        CHECK(Budget::kHeroicWhelps == 56000);
        CHECK(Budget::kHeroicDreamwalkers == 60000);
        CHECK(Budget::kHeroicAdds == 276000);
        // 47% of what the group deals in 150 s (flagged add-heavy by the spec).
        CHECK(Budget::kHeroicAdds * 100 / Budget::kHeroicGroupDealt == 46);
        CHECK(Budget::kDreamwalkerDps.normal == 1200 && Budget::kDreamwalkerDps.heroic == 2000);
        // Normal at the built x2.0 health: 300,000 + two Dreamwalkers at 1,887 a second, about 2 min 52 s.
        CHECK(Budget::kNormalSeconds >= 160 && Budget::kNormalSeconds <= 180);
    }

    void TestFightSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_shade_of_eranikus_rework.cpp");
        // Every struct of the file runs NoAssist before UpdateVictim (rule 29), and each is registered once.
        for (char const* name : { "boss_shade_of_eranikus_rework", "npc_lumbering_dreamwalker_rework",
            "npc_shade_nightmare_whelp_rework", "npc_shade_personal_nightmare_rework" })
        {
            std::size_t const at = text.find(std::string("\nstruct ") + name + " : public");
            CHECK(at != std::string::npos);
            if (at == std::string::npos)
                continue;
            std::size_t const update = text.find("void UpdateAI(", at);
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const next = text.find("\nstruct ", at + 1);
            CHECK(update != std::string::npos && noAssist != std::string::npos
                && (next == std::string::npos || noAssist < next));
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(victim == std::string::npos || noAssist < victim);
            std::string const reg = std::string("RegisterDungeonReworkCreatureAI(") + name
                + ", SunkenTempleRework::kInstanceScriptName)";
            CHECK(text.find(reg) != std::string::npos && text.find(reg) == text.rfind(reg));
        }
        // The registry shapes and the bots' boss data (handoff D6 digest).
        CHECK(Has(text, ".ClaimWindow(Ms(Tune::kNightmareLeadMs), Ms(Tune::kNightmareStayMs))"));
        CHECK(Has(text, "soak.LiftForClaimer(zone)"));
        // The bar's safety net: the cloud's sleep follows the bar, the landing polls once more, a Lull stays 2 s.
        CHECK(Has(text, "Sleep(p, id.value_or(0), \"cloud\", CloudSleepMs(_fightMs, BarLandsAt()));"));
        CHECK(Has(text, "_clouds.PuddleAt(p->GetPosition()))\n                OnCloudTick(p, 0);"));
        CHECK(Has(text, "return Sleep(player, 0, why);"));
        CHECK(Has(text, "notRestless.excludeAuras = { SPELL_SH_RESTLESS }"));
        CHECK(Has(text, "soak.OneClaimPerBot()") && Has(text, "order.auraSpell = SPELL_SH_SLEPT"));
        CHECK(Has(text, "BossMechanics::TankExempt::Yes") && Has(text, "cone.Rear()"));
        CHECK(Has(text, "d.interrupts.emplace_back(kEntry, SPELL_SH_ROAR_BAR"));
        CHECK(Has(text, "d.dispels.emplace_back(SPELL_SH_POISON"));
        CHECK(Has(text, "d.ignores.emplace_back(NPC_SH_CLOUD)"));
        // R-ST2 B (CLEAR1): the bots never break Deep Slumber 224061, in the one Describe every mode shares.
        CHECK(SPELL_SH_SLEEP == 224061);
        CHECK(Has(text, "d.keepControls.push_back(SPELL_SH_SLEEP);"));
        CHECK(Has(text, "_package->DescribeExtra(*this, d)"));
        CHECK(Has(text, "JoinsHisFight(summon->GetEntry())"));
        CHECK(Has(text, "LogSummary(me, kKey, Summary())"));
        // Every package hook is called (D6-SHADEFIGHT-READY).
        for (char const* hook : { "_package->OnEngage(*this)", "_package->OnUpdate(*this, diff)",
            "_package->OnEnd(*this, won)", "_package->OnDreamerSleeps(*this, k)",
            "_package->OnNightmareCast(*this, k, landsAt)", "_package->OnNightmareLanded(*this, k, sleepers)",
            "_package->OnAddDied(*this, summon, killer)" })
            CHECK(Has(text, hook));
        // The stock passives are cast as they are; stock War Stomp and Deep Slumber are never cast.
        CHECK(Has(text, "SPELL_STOCK_PASSIVE_VISUAL, SPELL_STOCK_THRASH"));
        CHECK(!Has(text, "11876") && !Has(text, "12890"));

        std::string const hooks = ReadFile(SourceDir() / "ShadeFight.h");
        for (char const* call : { "virtual uint32 AddCloud(", "virtual void RemoveCloud(",
            "virtual std::vector<CloudView> Clouds() const", "virtual void SetCloudRise(",
            "virtual void SetCloudLifeMs(", "virtual void SetDreamerSleeps(", "virtual bool PutToSleep(",
            "virtual bool IsAsleep(", "virtual uint32 TimesSlept(", "virtual uint64 NextNightmareAtMs() const",
            "virtual uint32 NightmaresLanded() const", "virtual void OnDreamerSleeps(",
            "virtual void OnNightmareCast(", "virtual void OnNightmareLanded(", "virtual void OnAddDied(" })
            CHECK(Has(hooks, call));
        // D6H -> D6 (F-1 QUEUE): a soak tag per cloud, and a cloud raised during the Nightmare's bar gets its Soak.
        CHECK(Has(hooks, "char const* why, uint32 soakTag = 0)"));
        CHECK(Has(text, "info.soakTag = soakTag;") && Has(text, ".Tag(ShelterTag(info->second))"));
        CHECK(Has(text, "return info.soakTag ? info.soakTag : uint32(TAG_SH_NIGHTMARE_SOAK);"));
        CHECK(Has(text, "if (_nightmareCastK > _nightmareLandK)") && Has(text, "LateShelter(added.id);"));
        CHECK(!Has(text, ".Tag(TAG_SH_NIGHTMARE_SOAK)"));
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_shade_of_eranikus_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(",
                text.find("struct boss_shade_of_eranikus_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_shade_of_eranikus_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_SHADE)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_shade_of_eranikus_rework()"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    TestSpellsAndTags();
    TestTimetable();
    TestSleepRules();
    TestSoakCounts();
    TestAddsAndHeals();
    TestBudget();
    TestFightSource();
    return Report("sunk_shade_test");
}

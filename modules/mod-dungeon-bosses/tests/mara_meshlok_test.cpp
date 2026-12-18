// Host tests for MeshlokLogic.h and boss_meshlok_rework.cpp (D4, Meshlok the Harvester, the 15% rare): the spell
// slice, the tag block (G1's numbers 1260-1265) and the creature slice, the entry and the key, the health against the
// HealthModifier, the Tune pins against the build spec (B21), heroic at or above normal (rule 136), the pure rules
// (Sow count, the 12 yd reach, ripening, the pulse, Fattened's cap, ceiling and size, the tank's zone), a whole normal
// Sow cycle and a heroic crop as sequences on the AI's clock (B12), the rule 20 heroic timeline (rule 111), and the
// source rules (NoAssist before UpdateVictim in the boss and the pod, the arena guard, the registration of both
// scripts, the kit's Feast, KillOrderBook, BarLatch and FollowThenLand, the floor filter, no IsInWater, the cleanup).
#include "../src/Maraudon/MeshlokLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Meshlok;
namespace R = MaraudonRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Maraudon";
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

    bool Near(double a, double b, double eps = 1e-4)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222510 && kSpellSlice.last == 222549);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(SPELL_SEED == 222510 && SPELL_SPORES == 222511 && SPELL_SOW_LOOK == 222512);
        CHECK(SPELL_POD_PULSE == 222513 && SPELL_RIPE == 222514 && SPELL_HARVEST == 222515);
        CHECK(SPELL_FATTENED == 222516 && SPELL_FATTENED_HEROIC == 222517);
        CHECK(SPELL_WAR_STOMP == 222518 && SPELL_WAR_STOMP_HIT == 222519 && SPELL_WAR_STOMP_LOOK == 222520);
        CHECK(kSpellsUsed == 11);
        CHECK(kTagBlock.first == 1260 && kTagBlock.last == 1279);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        // G1-TAGS-READY.txt row 4: the same number for the same mechanic (rule 29)
        CHECK(TAG_SOW == 1260 && TAG_TANK_SEED == 1261 && TAG_BUMPER_CROP == 1262);
        CHECK(TAG_HARVEST == 1263 && TAG_WAR_STOMP == 1264 && TAG_POD_PULSE == 1265);
        CHECK(TAG_SEED_MARK == 1266 && TAG_SPROUT == 1267 && TAG_BAR_WAR_STOMP == 1268 && TAG_BAR_HARVEST == 1269);
        CHECK(kCreatureSlice.first == 302054 && kCreatureSlice.last == 302059);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(NPC_BOG_POD == 302054);
        CHECK(std::string(kPodScriptName) == "npc_mara_bog_pod_rework");
        CHECK(SPELL_STOCK_STRIKE == 13446);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::kBossCount);     // the rare has no slot (section 7 #13 A)
        CHECK(std::string(kKey) == R::kMeshlokKey);
        CHECK(kEntry == 12237);
        CHECK(R::kImmunityMeshlok == 1979);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior46) * double(R::HealthModifier::kMeshlok) - 1e-6);
        CHECK(built >= double(R::Health::kMeshlok.normal));
        CHECK(built <= double(R::Health::kMeshlok.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kMeshlok.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kMeshlok.heroic);
        CHECK(Tune::kHealth.normal == 130000 && Tune::kHealth.heroic == 240000);
        CHECK(Tune::kPodHealth.normal == 2500 && Tune::kPodHealth.heroic == 6000);
    }

    // B21: the build spec's numbers (S:837-869), the digest's and section 3.6's.
    void TestTunePins()
    {
        CHECK(Tune::kSowFirstMs == 8000 && Tune::kSowEveryMs == 15000);
        CHECK(Tune::kSeedCarryMs == 6000 && Tune::kSproutDelayMs == 3000 && Tune::kRipeMs == 15000);
        CHECK(Tune::kSeedAuraMs > Tune::kSeedCarryMs);
        CHECK(Near(Tune::kSporesPct.normal, 8.f) && Near(Tune::kSporesPct.heroic, 15.f));
        CHECK(Near(Tune::kPulsePct.normal, 3.f) && Near(Tune::kPulsePct.heroic, 4.f));
        CHECK(Tune::kPulseEveryMs == 3000);
        CHECK(Near(Tune::kReachYd, 12.f) && Near(Tune::kTankZoneYd, 17.f));
        CHECK(Tune::kCarryRunOutYd >= Tune::kReachYd);
        CHECK(Tune::kPileFromBossYd >= Tune::kReachYd + Tune::kPileRadiusYd - 0.01f);
        CHECK(Tune::kHarvestCastMs == 2000);
        CHECK(Near(Tune::kHarvestHealPct.normal, 8.f) && Near(Tune::kHarvestHealPct.heroic, 10.f));
        CHECK(Tune::kFattenedPct.normal == 15 && Tune::kFattenedPct.heroic == 20);
        CHECK(Tune::kFattenedCap.normal == 4);
        CHECK(Tune::kFattenedCap.heroic == 40);     // RB-121's ceiling (no design cap)
        CHECK(Near(Tune::kGrowthPerStack, 0.10f));
        CHECK(Tune::kStompCastMs == 2000 && Tune::kStompEveryMs == 20000);
        CHECK(Tune::kStompCastMs >= Tune::kWarnFloorMs);   // rule 7: the warning ladder
        CHECK(Near(Tune::kStompYd, 8.f));
        CHECK(Near(Tune::kStompPct.normal, 35.f) && Near(Tune::kStompPct.heroic, 60.f));
        CHECK(Tune::kStrikeMinMs == 5000 && Tune::kStrikeMaxMs == 7000);
        CHECK(Tune::kPodSafetyCap >= 40);           // a whole heroic two-minute fight's pods fit
    }

    // Rule 136: every heroic value at least the normal one.
    void TestHeroicFloors()
    {
        CHECK(Tune::kPodHealth.heroic >= Tune::kPodHealth.normal);
        CHECK(Tune::kSporesPct.heroic >= Tune::kSporesPct.normal);
        CHECK(Tune::kPulsePct.heroic >= Tune::kPulsePct.normal);
        CHECK(Tune::kHarvestHealPct.heroic >= Tune::kHarvestHealPct.normal);
        CHECK(Tune::kFattenedPct.heroic >= Tune::kFattenedPct.normal);
        CHECK(Tune::kFattenedCap.heroic >= Tune::kFattenedCap.normal);
        CHECK(Tune::kGrowthCap.heroic >= Tune::kGrowthCap.normal);
        CHECK(Tune::kStompPct.heroic >= Tune::kStompPct.normal);
        CHECK(Tune::kHealth.heroic >= Tune::kHealth.normal);
    }

    void TestRules()
    {
        CHECK(SeedsPerSow(false, 5) == 1 && SeedsPerSow(true, 5) == 5);
        CHECK(SeedsPerSow(true, 3) == 3 && SeedsPerSow(false, 0) == 0 && SeedsPerSow(true, 0) == 0);
        CHECK(EatenAtOnce(0.f) && EatenAtOnce(11.9f));
        CHECK(!EatenAtOnce(12.f) && !EatenAtOnce(30.f));   // "drop 12 yd or more from him"
        CHECK(!PodRipe(1000, 15999) && PodRipe(1000, 16000));
        CHECK(FirstPulse(5000) == 8000);
        CHECK(WantsPod(true, false) && WantsPod(false, true) && !WantsPod(false, false));
        CHECK(NextBeat(8000, 8000, 15000) == 23000);
        CHECK(NextBeat(8000, 30000, 15000) == 37500);      // a late beat does not fire twice
        // Fattened: normal cap 4 is +60% (S:793 "60% harder (cap)"); a whole missed heroic crop is +100% (S:813)
        CHECK(FattenedTotalPct(4, false) == 60 && FattenedTotalPct(9, false) == 60);
        CHECK(FattenedTotalPct(5, true) == 100 && FattenedTotalPct(40, true) == 800);
        CHECK(FattenedTotalPct(99, true) == 800);
        // size: 10% a stack, the visual caps
        CHECK(Near(FattenedScale(0, false), 1.f) && Near(FattenedScale(2, false), 1.2f));
        CHECK(Near(FattenedScale(4, false), 1.4f) && Near(FattenedScale(10, false), 1.4f));
        CHECK(Near(FattenedScale(5, true), 1.5f) && Near(FattenedScale(40, true), 1.5f));
        // the tank's zone: 17 yd, plus the heroic pile's spread (capped)
        CHECK(Near(TankZoneRadius(0.f), 17.f) && Near(TankZoneRadius(-3.f), 17.f));
        CHECK(Near(TankZoneRadius(6.f), 23.f) && Near(TankZoneRadius(50.f), 17.f + Tune::kTankZoneSpreadCapYd));
        // a tank standing just outside the zone keeps him off every pod: he trails within melee (5 yd), and the
        // zone's edge minus that is still at least the reach (S:858 "3 sec at run speed is 21 yd")
        CHECK(Tune::kTankZoneYd - 5.f >= Tune::kReachYd);
        // a whole missed heroic crop is half his health back (S:813)
        CHECK(Near(5.f * Tune::kHarvestHealPct.heroic, 50.f));
    }

    // B12: one normal Sow cycle on the AI's clock: the beat, the drop, the sprout, the pulses, ripe at 32 s, and the
    // next beat before it ripens (the pods overlap by design: about 10% per 10 s on the healer, S:788).
    void TestNormalSequence()
    {
        std::uint64_t sow = Tune::kSowFirstMs;
        std::uint64_t const drop = sow + Tune::kSeedCarryMs;
        std::uint64_t const sprout = drop + Tune::kSproutDelayMs;
        CHECK(drop == 14000 && sprout == 17000);
        CHECK(!PodRipe(sprout, 31999) && PodRipe(sprout, 32000));
        std::vector<std::uint64_t> pulses;
        for (std::uint64_t at = FirstPulse(sprout); at <= 32000; at = NextBeat(at, at, Tune::kPulseEveryMs))
            pulses.push_back(at);
        CHECK(pulses.size() == 5 && pulses.front() == 20000 && pulses.back() == 32000);
        sow = NextBeat(sow, sow, Tune::kSowEveryMs);
        CHECK(sow == 23000 && sow < sprout + Tune::kRipeMs);
        // the War Stomp's first beat sits between the first drop and sprout, off the Sow beats
        CHECK(Tune::kStompFirstMs > drop - 1 && Tune::kStompFirstMs < sprout);
        CHECK(Tune::kStompFirstMs % Tune::kSowEveryMs != Tune::kSowFirstMs % Tune::kSowEveryMs);
        // group damage floor (S:787-788): spores 8% per 15 s plus one pod's 3% per 3 s is about 10% per 10 s
        double const per10 = (Tune::kSporesPct.normal * 10.0 / 15.0) + (Tune::kPulsePct.normal * 10.0 / 3.0);
        CHECK(per10 > 9.0 && per10 < 16.0);
        // chain to 100% (S:799): Stomp, spores and a pulse
        CHECK(Near(Tune::kStompPct.normal + Tune::kSporesPct.normal + Tune::kPulsePct.normal, 46.f));
    }

    // B12: a heroic Bumper Crop: five seeds, five pods at once, ripe together; a crop is 30,000 health, under the
    // 15 s ripening window at the pinned basis (S:818, section 3.6).
    void TestHeroicCrop()
    {
        std::uint32_t const seeds = SeedsPerSow(true, 5);
        CHECK(seeds == 5);
        std::uint32_t const crop = seeds * Tune::kPodHealth.heroic;
        CHECK(crop == 30000);
        double const basis = 3930.0;    // section 3.6 pinned heroic basis (1,250 per DPS x 3.7 x 0.85, RB-147)
        double const cropSeconds = double(crop) / basis;
        CHECK(cropSeconds > 7.0 && cropSeconds < 8.0);                  // S:818 "7.6 sec"
        CHECK(cropSeconds * 1000.0 < double(Tune::kRipeMs));
        // five live pods pulse 20% a beat (S:815)
        CHECK(Near(float(seeds) * Tune::kPulsePct.heroic, 20.f));
        // a crop dropped short: 5 x 10% healed and +100% damage
        CHECK(FattenedTotalPct(seeds, true) == 100);
    }

    // Rule 20 / rule 111: the heroic timeline on the built numbers. Eight Sows in about two minutes (8, 23, ... 113 s),
    // 40 pods (240,000) plus his 240,000: 480,000 at 3,930 is 122 s (S:817 "about 2 min"; the section 3.6 row's 61 s
    // is his health alone).
    void TestRule20Timeline()
    {
        double const basis = 3930.0;
        double const bossOnly = double(Tune::kHealth.heroic) / basis;
        CHECK(bossOnly > 60.0 && bossOnly < 62.0);
        std::uint32_t sows = 0;
        for (std::uint64_t at = Tune::kSowFirstMs; at < 122000; at = NextBeat(at, at, Tune::kSowEveryMs))
            ++sows;
        CHECK(sows == 8);
        double const pods = double(sows) * 5.0 * double(Tune::kPodHealth.heroic);
        double const total = (double(Tune::kHealth.heroic) + pods) / basis;
        CHECK(total > 115.0 && total < 130.0);
        CHECK(Tune::kFattenedCap.heroic >= sows * 5);   // the ceiling sits at a whole fight's pods
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_meshlok_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_meshlok_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        // the pod's UpdateAI runs NoAssist too (rule 29) and never swings
        std::size_t const pod = text.find("struct npc_mara_bog_pod_rework : public ScriptedAI");
        CHECK(pod != std::string::npos);
        std::size_t const podUpdate = text.find("void UpdateAI(", pod);
        CHECK(podUpdate != std::string::npos);
        CHECK(text.find("MaraudonRework::NoAssist(me);", podUpdate) != std::string::npos);
        CHECK(text.find("DoMeleeAttackIfReady", pod) == std::string::npos);
        CHECK(Has(text, "me->SetControlled(true, UNIT_STATE_ROOT);"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_meshlok_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_mara_bog_pod_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "ScriptedAI(creature), _arena(MeshlokArena(), LeashOptions(kKey))"));
        CHECK(Has(text, "MeshlokDespawnNow(instance->GetData(DATA_MESHLOK_ROLL)"));
        // R-1-FW M1: a real kill sets the rare's flag here, in JustDied (a despawn never does)
        {
            std::size_t const died = text.find("void JustDied(Unit* killer) override",
                text.find("struct boss_meshlok_rework : public"));
            std::size_t const diedEnd = text.find("void OnSpellCast(", died);
            CHECK(died != std::string::npos && diedEnd != std::string::npos);
            CHECK(text.substr(died, diedEnd - died).find("instance->SetData(DATA_MESHLOK_KILLED, 1);")
                != std::string::npos);
        }
        // R-1-A m2: a Sow during a meal (StandStill clears his target) still finds the tank on the threat list
        CHECK(Has(text, "Unit const* tank = FightTank();") && !Has(text, "Unit const* tank = me->GetVictim();"));
        CHECK(Has(text, "return me->GetThreatMgr().GetCurrentVictim();"));
        CHECK(!Has(text, "BossAI("));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_meshlok_rework()"));
        // the shared helpers, never a local copy (section 3.11)
        CHECK(Has(text, "DungeonKit::Feast _feast;") && Has(text, "DungeonKit::FeastHow::BossWalks"));
        CHECK(Has(text, "DungeonKit::KillOrderBook _podOrder;") && Has(text, "_podOrder.Update(me, diff);"));
        CHECK(Has(text, "DungeonKit::BarLatch _bars{ kLogDungeon, kKey };"));
        CHECK(Has(text, "DungeonKit::FollowThenLand(me, carrier"));
        CHECK(Has(text, ".From(BossMechanics::MeasuredFrom::Owner)"));
        CHECK(Has(text, "tankOnly.roles = BossMechanics::Role::Tank;"));
        CHECK(Has(text, "zone.Eligible(tankOnly).NoTelegraph()"));
        CHECK(Has(text, "Mechanic::Stack(me, BossMechanics::Anchor(*pile)"));
        CHECK(Has(text, "shown.Decoy().Tag(TAG_SPROUT)"));
        // rule 133: every landing through the floor filter; B16: never IsInWater
        CHECK(Has(text, "MeshlokFloorFilter(kMeshlokSpot.z)"));
        CHECK(Has(text, "FloorAt(me, filter, wanted)") && Has(text, "SlideToFloor(me, filter"));
        CHECK(Has(text, "FloorAtBearing(me, filter, center, bearing, Tune::kPileFromBossYd)"));
        CHECK(!Has(text, "IsInWater"));
        // the War Stomp hits the tank too (mechanics include the tank) and is Weakened
        CHECK(Has(text, "ref.Damage(pct).TankDamage(pct)") && Has(text, ".Weakened()"));
        // boss AoEs hit in-combat enemies only: the spores and the pulses walk his threat list
        CHECK(Has(text, "GetThreatMgr().GetUnsortedThreatList()"));
        // RB-1: one cleanup takes back pods, seeds, shapes, bars, stacks and size
        std::size_t const cleanup = text.find("void Cleanup()");
        CHECK(cleanup != std::string::npos);
        std::string const body = text.substr(cleanup, text.find("DungeonKit::ArenaGuard _arena;", cleanup) - cleanup);
        for (char const* call : { "_feast.Stop();", "_feast.ResetStacks();", "_podOrder.Clear(me);",
                                  "_podSet.DespawnAll(me);", "Mechanic::Cancel(me, t.handle);", "_bars.Cancel(me);",
                                  "RemoveAurasDueToSpell(SPELL_SEED", "RemoveAurasDueToSpell(SPELL_FATTENED)",
                                  "RemoveAurasDueToSpell(SPELL_FATTENED_HEROIC)",
                                  "SetObjectScale(me->GetNativeObjectScale())", "_arena.Reset();" })
            CHECK(Has(body, call));
        // the RB-121 ceiling's log line
        CHECK(Has(text, "\"fattened-ceiling\""));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestTunePins();
    TestHeroicFloors();
    TestRules();
    TestNormalSequence();
    TestHeroicCrop();
    TestRule20Timeline();
    TestSource();
    return Report("mara_meshlok_test");
}

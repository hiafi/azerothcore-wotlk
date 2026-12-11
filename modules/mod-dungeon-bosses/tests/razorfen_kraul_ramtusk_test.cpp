// Host tests for RamtuskLogic.h (Razorfen Kraul D4, Overlord Ramtusk): the slice, the slot and the health (S0's stub
// checks), the Build spec's numbers, the 85 s timeline (S:613-614), the holder poll (kept, passed, thrown, died,
// gone, a stray second holder), the throw's pick (heroic fewest Marks, not slowed, farthest), Reclaim's hit and whiff,
// the burn and its hold costs (S:651-652), the spear turn and the heroic axe, the Totemic's pick, the Berserker's
// swing, the tags against drill row 5 (BM MechanicDrill.h when it is beside us), rule 18's numbers, and source pins on
// boss_overlord_ramtusk_rework.cpp (the kit's latch, LaneCharge, ClickJobs, SummonSet and Chaser, no local latch,
// every exit cleans up, the Pass and the descriptor, NoAssist in every AI).
#include "../src/RazorfenKraul/RamtuskLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace RazorfenKraulRework;
using namespace RazorfenKraulRamtusk;

namespace
{
    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::filesystem::path ModuleDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path();
    }

    std::string Script()
    {
        return ReadFile(ModuleDir() / "src" / "RazorfenKraul" / "boss_overlord_ramtusk_rework.cpp");
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    bool Near(double a, double b, double eps = 1e-3)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSliceSlotHealth()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == kSpellsRamtusk.first);
        CHECK(kSpellSlice.last == kSpellsRamtusk.last);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kSpellSlice.Contains(SPELL_RT_PLANT_LOOK) && kSpellSlice.Contains(SPELL_RT_BERSERKER_SWING));
        CHECK(SPELL_RT_PLANT_LOOK == 220590 && SPELL_RT_RECLAIM == 220600 && SPELL_RT_BERSERKER_SWING == 220618);
        CHECK(kSlot == BOSS_RAMTUSK);
        double const built = std::ceil(double(kBaseHealthWarrior27) * double(HealthModifier::kRamtusk));
        CHECK(std::fabs(built - double(Health::kRamtusk.normal)) <= 5.0);
        CHECK(Health::kRamtusk.heroic > Health::kRamtusk.normal);
        CHECK(HeldSpell(false) == SPELL_RT_HELD && HeldSpell(true) == SPELL_RT_HELD_CURSED);
        CHECK(NPC_BANNER == NPC_WAR_BANNER);
        CHECK(kSpearhideGuidA == 87387 && kSpearhideGuidB == 87388);
        CHECK(kTextCount == 8 && YELL_RT_VICTORY == 0 && YELL_RT_BERSERKER_DOWN == 7);
    }

    // Drill row 5 (G1): the same number for the same mechanic (rule 29); live: the spear, the clap and the retake.
    void TestTags()
    {
        std::set<std::uint32_t> tags;
        for (RamtuskDrillTag const& t : kRamtuskDrillTags)
        {
            CHECK(t.tag >= kTagFirst && t.tag <= kTagLast);
            tags.insert(t.tag);
            CHECK(t.live == (t.tag == TAG_RT_SPEAR || t.tag == TAG_RT_CLAP || t.tag == TAG_RT_RETAKE));
        }
        CHECK(tags.size() == kRamtuskDrillTags.size());
        CHECK(kTagFirst == 790 && kTagLast == 799);
        CHECK(TAG_RT_CATCH == 790 && TAG_RT_SPEAR == 791 && TAG_RT_CLAP == 792 && TAG_RT_RECLAIM == 793);
        CHECK(TAG_RT_CHARGE == 794 && TAG_RT_RETAKE == 795);
        // BM's drill header beside the module (CORE modules/mod-boss-mechanics): the same names and numbers
        std::filesystem::path const bm = ModuleDir().parent_path() / "mod-boss-mechanics";
        std::string const drill = ReadFile(bm / "src" / "MechanicDrill.h");
        if (!drill.empty())
            for (RamtuskDrillTag const& t : kRamtuskDrillTags)
                CHECK(Count(drill, std::string(t.drillName) + " = " + std::to_string(t.tag) + ";") == 1);
        // the bar ids are latch ids, never registry tags
        CHECK(BAR_RT_RECLAIM < kTagFirst && BAR_RT_WAVE < kTagFirst);
    }

    void TestNumbers()
    {
        CHECK(Tune::kPlantedDamagePct(false) == 25.f && Tune::kPlantedDamagePct(true) == 50.f);
        CHECK(Tune::kMendPct(false) == 0.625f && Tune::kMendPct(true) == 2.f && Tune::kMendEveryMs == 2000);
        CHECK(Tune::kTearOutMs == 1000 && Tune::kSoakDwellMs == 1000);
        CHECK(Tune::kRallyPct == 10.f);
        CHECK(Tune::kReclaimCastMs == 3000 && Tune::kReclaimEveryMs == 12000 && Tune::kReclaimFrenzyMs == 9000);
        CHECK(Tune::kReclaimPct(false) == 45.f && Tune::kReclaimPct(true) == 70.f);
        CHECK(Tune::kWarCryPct(false) == 4.f && Tune::kWarCryPct(true) == 6.f);
        CHECK(Tune::kOffBalanceMs == 4000 && Tune::kOffBalancePct == 20.f);
        CHECK(Tune::kNoThrowMs == 3000 && Tune::kPassRangeYd == 30.f);
        CHECK(Tune::kSpearEveryMs == 8000 && Tune::kSpearWarnMs == 2000 && Tune::kSpearYd == 5.f);
        CHECK(Tune::kSpearPct(false) == 30.f && Tune::kSpearPct(true) == 50.f);
        CHECK(Tune::kClapFirstMs == 8000 && Tune::kClapEveryMs == 15000 && Tune::kClapWarnMs == 2000);
        CHECK(Tune::kClapYd == 10.f && Tune::kClapPct(false) == 30.f && Tune::kClapPct(true) == 50.f);
        CHECK(Tune::kSlowMs == 4000);
        CHECK(Tune::kWaveCastMs == 2500 && Tune::kWaveFirstMs == 6000 && Tune::kWaveEveryMs == 10000);
        CHECK(Tune::kWaveHealPct == 15.f && Tune::kSwingPct == 30.f);
        CHECK(Tune::kBandageCastMs == 2500 && Tune::kBandageEveryMs == 10000 && Tune::kBandagePct == 5.f);
        CHECK(Tune::kFrenzyHastePct == 30.f);
        // the warning ladder (S:622-623): Reclaim 45% on a 3 s cast (allows 50%), spear and clap 30% on 2 s
        CHECK(Tune::kReclaimCastMs >= 3000 && Tune::kReclaimPct(false) <= 50.f);
        CHECK(Tune::kSpearWarnMs >= 2000 && Tune::kClapWarnMs >= 2000);
        // the plant and the band's spot stay inside his room (the arena box is 50 by 79 yd)
        CHECK(Tune::kPlantNearYd + Tune::kPlantSearchYd < 25.f && Tune::kBandNearYd < 25.f);
        CHECK(Tune::kChargeRayYd >= 79.f);
    }

    // S:613-614: the banner torn out at about 3 s; Thunderclap at 8, 23, 38, 53, 68, 83; Reclaim at 14, 26, 38 and
    // every 12 s (12 s after the take); a spear every 8 s.
    void TestTimeline()
    {
        std::vector<std::uint64_t> claps;
        for (std::uint64_t due = Tune::kClapFirstMs; due <= 85000; due = NextBeat(due, due, Tune::kClapEveryMs))
            claps.push_back(due / 1000);
        CHECK((claps == std::vector<std::uint64_t>{ 8, 23, 38, 53, 68, 83 }));
        std::uint64_t const take = 2000;
        std::vector<std::uint64_t> reclaims;
        for (std::uint64_t due = take + ReclaimEveryMs(false, false); due <= 50000;
            due = NextBeat(due, due, ReclaimEveryMs(false, false)))
            reclaims.push_back(due / 1000);
        CHECK((reclaims == std::vector<std::uint64_t>{ 14, 26, 38, 50 }));
        std::uint32_t spears = 0;
        for (std::uint64_t due = Tune::kSpearFirstMs; due <= 85000; due = NextBeat(due, due, Tune::kSpearEveryMs))
            ++spears;
        CHECK(spears == 10);
        // a late beat is never starved
        CHECK(NextBeat(12000, 30000, 12000) == 36000);
        CHECK(ReclaimEveryMs(true, false) == 12000 && ReclaimEveryMs(true, true) == 9000);
        CHECK(ReclaimEveryMs(false, true) == 12000);     // the frenzy is heroic only
    }

    void TestHolderPoll()
    {
        // nobody, then a take the script did not see
        HolderStep s = StepHolder(0, {}, false, false);
        CHECK(s.kind == HolderKind::None && s.holder == 0);
        s = StepHolder(0, { 7 }, false, false);
        CHECK(s.kind == HolderKind::Taken && s.holder == 7);
        // kept
        s = StepHolder(7, { 7 }, true, true);
        CHECK(s.kind == HolderKind::Same && s.holder == 7 && s.extra.empty());
        // the bots' Pass (MoveAura): another player has it now
        s = StepHolder(7, { 9 }, true, true);
        CHECK(s.kind == HolderKind::Passed && s.holder == 9);
        // a human's cancel: alive, in the map, nobody has it
        s = StepHolder(7, {}, true, true);
        CHECK(s.kind == HolderKind::Thrown && s.holder == 0);
        // died, gone (gone wins: a player who left is not judged alive or dead)
        s = StepHolder(7, {}, false, true);
        CHECK(s.kind == HolderKind::Died);
        s = StepHolder(7, {}, true, false);
        CHECK(s.kind == HolderKind::Gone);
        s = StepHolder(7, {}, false, false);
        CHECK(s.kind == HolderKind::Gone);
        // two holders: the old one keeps it, the stray copy is stripped
        s = StepHolder(7, { 9, 7 }, true, true);
        CHECK(s.kind == HolderKind::Same && s.holder == 7 && s.extra == std::vector<std::uint64_t>{ 9 });
        s = StepHolder(7, { 9, 11 }, true, true);
        CHECK(s.kind == HolderKind::Passed && s.holder == 9 && s.extra == std::vector<std::uint64_t>{ 11 });
        // the 3 s hold
        CHECK(!CanThrow(0) && !CanThrow(2999) && CanThrow(3000) && CanThrow(9000));
    }

    void TestCatcher()
    {
        std::vector<CatchCandidate> c{
            { 1, 0, false, true, 5.f },     // the holder
            { 2, 2, false, true, 25.f },    // far, two Marks
            { 3, 0, true, true, 30.f },     // farthest, slowed
            { 4, 0, false, true, 12.f },    // no Mark, not slowed, nearer
            { 5, 0, false, false, 40.f },   // out of range
        };
        std::optional<std::size_t> pick = PickCatcher(c, 1, false);
        CHECK(pick && *pick == 1);      // normal: not slowed, then farthest (Marks ignored)
        pick = PickCatcher(c, 1, true);
        CHECK(pick && *pick == 3);      // heroic: the fewest Marks first, then not slowed
        CHECK(!PickCatcher({ c[0], c[4] }, 1, true));     // only the holder and one out of range
        // a slowed catcher is still taken when nobody else is in range
        pick = PickCatcher({ c[0], c[2] }, 1, false);
        CHECK(pick && *pick == 1);
    }

    void TestReclaimAndBurn()
    {
        CHECK(ReclaimHits(7, 7));
        CHECK(!ReclaimHits(7, 9));      // passed in time: a whiff
        CHECK(!ReclaimHits(7, 0));      // thrown away or dropped: a whiff
        CHECK(!ReclaimHits(0, 0));
        // R-1-A m3: a charge only at a target on his floor
        CHECK(ChargeAllowed(true, true));
        CHECK(!ChargeAllowed(false, true) && !ChargeAllowed(true, false) && !ChargeAllowed(false, false));
        // s10 R5 B: 2% a second plus 0.25% per Mark (the spec's 1% per Mark gave 12%, 18%, 24%, 30%, 36% a 6 s hold)
        CHECK(Tune::kBurnBasePct == 2.f && Tune::kBurnPerMarkPct == 0.25f);
        CHECK(Near(HoldCostPct(0, 6), 12.0) && Near(HoldCostPct(1, 6), 13.5) && Near(HoldCostPct(2, 6), 15.0));
        CHECK(Near(HoldCostPct(3, 6), 16.5) && Near(HoldCostPct(4, 6), 18.0));
        CHECK(Near(BurnPct(0), 2.0) && Near(BurnPct(4), 3.0));     // the fifth hold burns 3% a second (was 6%)
        CHECK(Near(DamageMult(true, false), 1.25) && Near(DamageMult(true, true), 1.5));
        CHECK(Near(DamageMult(false, false), 1.0) && Near(DamageMult(false, true), 1.0));
        // the worst failed Reclaim on normal stays under 100% even planted-free: 45% plus a spear and a clap (S:624)
        CHECK(Tune::kReclaimPct(false) + Tune::kSpearPct(false) + Tune::kClapPct(false) == 105.f);
    }

    void TestSpearTurn()
    {
        CHECK(NextThrower(false, 0, true, true) == Thrower::SpearhideA);
        CHECK(NextThrower(false, 1, true, true) == Thrower::SpearhideB);
        CHECK(NextThrower(false, 2, true, true) == Thrower::SpearhideA);
        CHECK(NextThrower(false, 1, true, false) == Thrower::None);       // a dead Spearhide throws nothing
        CHECK(NextThrower(false, 0, false, true) == Thrower::None);
        CHECK(NextThrower(true, 0, true, false) == Thrower::SpearhideA);  // heroic: one Spearhide, every 8 s
        CHECK(NextThrower(true, 1, true, false) == Thrower::SpearhideA);
        CHECK(NextThrower(true, 5, false, false) == Thrower::Axe);        // its job falls to him
    }

    void TestBand()
    {
        std::vector<BandMember> band{ { 1, 80.f, true }, { 2, 40.f, false }, { 3, 55.f, true }, { 4, 100.f, true } };
        std::optional<std::size_t> pick = PickLowest(band);
        CHECK(pick && *pick == 2);      // the dead one is skipped
        CHECK(!PickLowest({ { 1, 100.f, true } }));
        pick = PickLowest({ { 1, 50.f, true }, { 2, 50.f, true } });
        CHECK(pick && *pick == 0);
        CHECK(SwingMs(100.f) == 2000 && SwingMs(50.f) == 2000 && SwingMs(49.f) == 1333);
    }

    // Rule 18 (s3.6, S:666-670): the spec's group DPS against the bots' measured throughput (about half).
    void TestRule18()
    {
        double const specNormal = 433.0;
        double const botNormal = specNormal / 2.0;
        double const normalPool = double(Health::kRamtusk.normal) + 2.0 * double(Health::kSpearhide.normal);
        double const byHand = normalPool / (specNormal * 0.85);
        CHECK(byHand > 150.0 && byHand < 155.0);        // 56,000 at 433 x 0.85: about 152 s (the spec's 87 s on 32,000)
        // s10 R4 A: the planted mend on him alone is about 150 a second (0.625% of 48,000 every 2 s), under the bots'
        // 216, so a failed take costs time, not the kill (was 1%: 240 a second over 216, D4 Q2)
        double const mendNormal = double(Health::kRamtusk.normal) * Tune::kMendPct(false) / 100.0
            / (double(Tune::kMendEveryMs) / 1000.0);
        CHECK(Near(mendNormal, 150.0) && mendNormal < botNormal);
        // the bots' pool with the banner planted the whole time: 56,000 at 216 - 150 = 66 net on him, still a kill
        CHECK(botNormal - mendNormal > 60.0);
        double const specHeroic = 4625.0;
        double const heroicPool = double(Health::kRamtusk.heroic) + 3.0 * 40000.0;
        CHECK(heroicPool / (specHeroic * 0.85) > 110.0 && heroicPool / (specHeroic * 0.85) < 120.0);
        // a missed Healing Wave on him: 15% of 330,000 = 49,500, about 10.7 s of the spec's group damage
        double const wave = double(Health::kRamtusk.heroic) * Tune::kWaveHealPct / 100.0;
        CHECK(wave / specHeroic > 10.0 && wave / specHeroic < 11.0);
        CHECK(Health::kSpearhide.normal == 4000 && Health::kTotemic == 40000 && Health::kBerserker == 40000);
        // s10 R5 B, rule 90: the bots' heroic at about half speed (450,000 at 2,312 x 0.85: about 230 s) is about 38
        // holds of 6 s, about 8 a player (the Pass ranks the fewest Marks first). Marks stay uncapped; the eighth hold
        // (7 Marks) costs 22.5% (was 54%) and the eight holds 138% of the row across 230 s (was 264%).
        double const botHeroic = heroicPool / (specHeroic / 2.0 * 0.85);
        CHECK(botHeroic > 225.0 && botHeroic < 235.0);
        CHECK(Near(HoldCostPct(7, 6), 22.5));
        double eight = 0.0;
        for (std::uint32_t m = 0; m < 8; ++m)
            eight += HoldCostPct(m, 6);
        CHECK(Near(eight, 138.0));
        // the worst-case growth stays bounded per hold: twice the bots' Marks (15) still costs under 35% a 6 s hold
        CHECK(HoldCostPct(15, 6) < 35.0 && HoldCostPct(15, 6) > HoldCostPct(7, 6));
    }

    void TestSourcePins()
    {
        std::string const s = Script();
        CHECK(!s.empty());
        // rule 29: NoAssist every tick in his AI and in the band's one base (the Spearhides, Totemic and Berserker)
        CHECK(Count(s, "RazorfenKraulRework::NoAssist(me);") == 2);
        CHECK(Count(s, ": public RamtuskBandAI") == 3 && Count(s, "void UpdateAI(uint32 diff) final") == 1);
        // rule 86: the kit's latch (his and the Totemic's), polled every tick before the gate; no local latch
        CHECK(Count(s, "DungeonKit::BarLatch _bars") == 2);
        CHECK(Count(s, "_bars.Check(me)") == 2 && Count(s, "_bars.OnSpellCast(me, spell)") == 2
            && Count(s, "_bars.OnSpellFailed(me, spell)") == 2);
        CHECK(Count(s, "IsSchoolLocked(") == 0 && Count(s, "\"bar-lost\"") == 0);
        CHECK(Count(s, ".kickable = true") == 2);       // the bandage and Healing Wave only
        // rule 87, W15: the band in a SummonSet, despawned through it
        CHECK(Count(s, "RazorfenKraulKit::SummonSet _band") == 1 && Count(s, "_band.DespawnAll(me)") == 1);
        // rule 91, W24: the charge through the kit's LaneCharge (raycast, IGNORE_PATHFINDING there), stopped on exit
        CHECK(Count(s, "RazorfenKraulKit::LaneCharge _charge") == 1 && Count(s, "_charge.Plan(me, p, spec)") == 1);
        CHECK(Count(s, "_charge.Stop(me)") == 1 && Count(s, "_charge.MovementInform(type, id)") == 1);
        CHECK(Count(s, "IGNORE_PATHFINDING") == 0);
        CHECK(Count(s, "spec.strike.overrun = 0.f") == 1);
        // rule 89: one CleanSpot
        CHECK(Count(s, "RazorfenKraulKit::CleanSpot _clean") == 1);
        // R-1-A m3: the charge only at a target on his floor (room box and z band, clean of the drops)
        CHECK(Count(s, "if (!ChargeAllowed(inRoom, _clean.Clean(me, p->GetPosition())))") == 1);
        CHECK(Count(s, "\"charge-off-floor\"") == 1);
        // ruling 35: the click and the Soak through the kit's ClickJobs, humans among the carriers
        CHECK(Count(s, "DungeonKit::ClickJobs _clicks") == 1 && Count(s, "spec.botCarriers =") == 1);
        CHECK(Count(s, "spec.tag = TAG_RT_RETAKE") == 1 && Count(s, "_clicks.NameForBots(me, id)") == 1);
        // the Berserker's chase through the kit's Chaser
        CHECK(Count(s, "DungeonKit::Chaser _chase") == 1 && Count(s, "_chase.Stop(me)") == 1);
        // RB-1: one Cleanup on reset, engage (the band stays), evade and death
        CHECK(Count(s, "Cleanup();") == 3 && Count(s, "Cleanup(true);") == 1);
        // the bots: the Pass (deadline the Reclaim cast, the 3 s hold, heroic fewest Marks), kill order, kicks
        CHECK(Count(s, "PassEntry::MovingAura(HeldSpell(_heroic), Tune::kPassRangeYd)") == 1);
        CHECK(Count(s, "PassTrigger::Casting(NPC_RAMTUSK, SPELL_RT_RECLAIM)") == 1);
        CHECK(Count(s, ".MinHold(Ms(Tune::kNoThrowMs))") == 1 && Count(s, "RankByStacks(SPELL_RT_MARK, true)") == 1);
        CHECK(Count(s, "d.targets.emplace_back(uint32(NPC_SPEARHIDE)") == 2);
        CHECK(Count(s, "d.interrupts.emplace_back(") == 2);
        CHECK(Count(s, ".Tag(TAG_RT_SPEAR)") == 1 && Count(s, ".Tag(TAG_RT_CLAP)") == 1);
        CHECK(Count(s, ".Tag(TAG_RT_CATCH)") == 0 && Count(s, ".Tag(TAG_RT_RECLAIM)") == 0);
        // the Berserker swings by script only
        std::size_t const berserker = s.find("void npc_rfk_war_band_berserker_rework::BandUpdate");
        std::size_t const tests = s.find("`.dbtest kraul ramtusk <subcommand>`");
        CHECK(berserker != std::string::npos && tests != std::string::npos && berserker < tests);
        CHECK(Count(s.substr(berserker, tests - berserker), "DoMeleeAttackIfReady();") == 0);
        // the pull line, the slot, the four AIs and the test commands
        CHECK(Count(s, "OnBossPull(me, kKey)") == 1 && Count(s, "options.bossStateId = BOSS_RAMTUSK") == 1);
        CHECK(Count(s, "RegisterDungeonReworkCreatureAI(") == 4);
        CHECK(Count(s, "RazorfenKraulTest::RegisterBoss(\"ramtusk\", TestCommands())") == 1);
    }
}

int main()
{
    TestSliceSlotHealth();
    TestTags();
    TestNumbers();
    TestTimeline();
    TestHolderPoll();
    TestCatcher();
    TestReclaimAndBurn();
    TestSpearTurn();
    TestBand();
    TestRule18();
    TestSourcePins();
    return Report("razorfen_kraul_ramtusk_test");
}

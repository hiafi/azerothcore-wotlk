// Host tests for IdolLogic.h and boss_the_idol_rework.cpp (D1, The Idol and Plaguemaw; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice and the tag block, the entry and the key, the health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration). D1
// adds the wave table, the exits, the clock rules, the start and wipe rules, Devour's menu, the tags against G1 and
// the source rules of the controller, the wave units and the mouth.
#include "../src/RazorfenDowns/IdolLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace Idol;
namespace R = RazorfenDownsRework;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenDowns";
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
        CHECK(kSpellSlice.first == 221600 && kSpellSlice.last == 221699);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1060 && kTagBlock.last == 1079);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsIdol.first == kTagBlock.first && R::kDrillTagsIdol.last == kTagBlock.last);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_IDOL && kSlot == 4);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 8516);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior37) * double(R::HealthModifier::kPlaguemaw) - 1e-6);
        CHECK(built >= double(R::Health::kPlaguemaw.normal));
        CHECK(built <= double(R::Health::kPlaguemaw.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kPlaguemaw.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kPlaguemaw.heroic);
    }

    void TestUnits()
    {
        CHECK(kPlaguemawEntry == 7356 && kActionPlaguemawDied == 1);
        CHECK(R::kCreaturesIdol.Contains(R::NPC_PATRON) && R::kCreaturesIdol.Contains(R::NPC_IDOL_MOUTH_TRIGGER));
    }


    void TestWaves()
    {
        // The spec's table (S:142-148): normal 6 / 4+2 / 4+1+1 / 2+Chef, heroic 8 / 5+2 / 4+1+1 / 2+Chef.
        CHECK(kWaveCount == 4);
        CHECK(Wave(0, false).patrons == 6 && Wave(0, false).Total() == 6);
        CHECK(Wave(0, true).patrons == 8 && Wave(0, true).Total() == 8);
        CHECK(Wave(1, false).patrons == 4 && Wave(1, false).flamecallers == 2 && Wave(1, false).Total() == 6);
        CHECK(Wave(1, true).patrons == 5 && Wave(1, true).flamecallers == 2 && Wave(1, true).Total() == 7);
        for (bool heroic : { false, true })
        {
            CHECK(Wave(2, heroic).patrons == 4 && Wave(2, heroic).flamecallers == 1 && Wave(2, heroic).captains == 1);
            CHECK(Wave(3, heroic).patrons == 2 && Wave(3, heroic).chefs == 1 && Wave(3, heroic).Total() == 3);
            CHECK(Wave(4, heroic).Total() == 0);
        }
        // Rule 20 sums (the report's numbers): normal 9,000 / 12,000 / 14,000 / 15,000; heroic 36,000 / 37,500 /
        // 36,500 / 39,000.
        CHECK(WaveHealth(Wave(0, false), false) == 9000 && WaveHealth(Wave(1, false), false) == 12000);
        CHECK(WaveHealth(Wave(2, false), false) == 14000 && WaveHealth(Wave(3, false), false) == 15000);
        CHECK(WaveHealth(Wave(0, true), true) == 36000 && WaveHealth(Wave(1, true), true) == 37500);
        CHECK(WaveHealth(Wave(2, true), true) == 36500 && WaveHealth(Wave(3, true), true) == 39000);
        CHECK(HealthOf(NPC_PATRON, true) == 4500 && HealthOf(NPC_CHEF, false) == 12000 && HealthOf(7356, true) == 0);
        // One wave every 20 s from the start, Plaguemaw 20 s after the last one, the heroic walkers 20 s after him.
        CHECK(WaveDueMs(0) == 0 && WaveDueMs(3) == 60000);
        CHECK(Tune::kPlaguemawAtMs == WaveDueMs(kWaveCount));
        CHECK(WalkersDueMs(0) == Tune::kPlaguemawAtMs + Tune::kWalkersEveryMs && WalkersDueMs(2) == 140000);
    }

    void TestExits()
    {
        // The waves (and the heroic walkers) alternate NW (the way in) and SW only (the user's GM answer (d)); the east
        // exit is gone; Plaguemaw by NE, the only exit inside IdolArena (his arena guard evades him off it), never a
        // wave's.
        std::set<std::uint32_t> seen;
        for (std::uint32_t i = 0; i < kWaveCount + 3; ++i)
        {
            CHECK(WaveExit(i) < R::kIdolExits.size());
            CHECK(WaveExit(i) != kPlaguemawExit);
            seen.insert(WaveExit(i));
        }
        CHECK((seen == std::set<std::uint32_t>{ 0, 1 }) && WaveExit(0) == 0 && WaveExit(1) == 1);
        CHECK(WaveExit(4) == WaveExit(0) && R::kIdolExits.size() == 3);
        DungeonKit::Arena const room = R::IdolArena();
        R::Point3 const& ne = R::kIdolExits[kPlaguemawExit];
        CHECK(room.Contains(ne.XY(), ne.z));
        // The wipe check's room (R-1-A M2, the user: a doorway counts as inside): the room, NE, and the NW and SW
        // doorways out past their exit points and the 3 yd jitter; not the room west of the gong.
        DungeonKit::Arena const wipeRoom = R::IdolWipeArena();
        for (std::uint32_t exit : { 0u, 1u })
        {
            R::Point3 const& p = R::kIdolExits[exit];
            CHECK(!room.Contains(p.XY(), p.z) && wipeRoom.Contains(p.XY(), p.z));
            for (float dx : { -Tune::kExitJitterYd, Tune::kExitJitterYd })
                for (float dy : { -Tune::kExitJitterYd, Tune::kExitJitterYd })
                    CHECK(wipeRoom.Contains(R::Vec2{ p.x + dx * 0.7f, p.y + dy * 0.7f }, p.z));
        }
        CHECK(wipeRoom.Contains(ne.XY(), ne.z) && wipeRoom.Contains(R::kChannelPoint.XY(), R::kChannelPoint.z));
        CHECK(!wipeRoom.Contains(R::kWebFightSpot.XY(), R::kWebFightSpot.z));
        CHECK(room.Contains(R::kChannelPoint.XY(), R::kChannelPoint.z));
        // The Breath's apex (the mouth's x, y at the channel point's z) is in the room, 11 yd from the channel point
        // (handoff D1).
        CHECK(room.Contains(R::kIdolMouth.XY(), R::kChannelPoint.z));
        float const apex = std::hypot(R::kIdolMouth.x - R::kChannelPoint.x, R::kIdolMouth.y - R::kChannelPoint.y);
        CHECK(apex > 10.f && apex < 12.f);
    }

    void TestClock()
    {
        // ID2: one stack at the start, one per 20 s, one per landed Stoke, at most 10 (the user's #8 B).
        CHECK(HeatStacks(0, 0) == 1 && HeatStacks(19999, 0) == 1 && HeatStacks(20000, 0) == 2);
        CHECK(HeatStacks(160000, 0) == 9 && HeatStacks(40000, 3) == 6);
        CHECK(Tune::kHeatCap == 10 && HeatStacks(180000, 0) == 10 && HeatStacks(600000, 0) == 10);
        CHECK(HeatStacks(160000, 4) == 10 && HeatStacks(100000, 3) == 9);
        // R-1-A M1: the aura lapses (a few ticks) unless the controller's 1 s tick refreshes it.
        CHECK(Tune::kHeatAuraMs > Tune::kTickMs && Tune::kHeatAuraMs >= 2 * Tune::kHeatTickMs);
        CHECK(Tune::kHeatTickMs == 2000 && Tune::kHeatHundredths == 50);
        // ID7 (rule 112): no living player in the room for 3 s.
        CHECK(!WipeDue(1, 60000) && !WipeDue(0, 2000) && WipeDue(0, 3000));
        CHECK(Tune::kTickMs <= Tune::kWipeGraceMs);
    }

    void TestStart()
    {
        namespace State = DungeonKit::State;
        CHECK(StartOffered(State::NotStarted, false, true));
        CHECK(StartOffered(State::ToBeDecided, false, true));
        CHECK(!StartOffered(State::InProgress, false, true) && !StartOffered(State::Done, false, true));
        CHECK(!StartOffered(State::NotStarted, true, true) && !StartOffered(State::NotStarted, false, false));
        CHECK(StartCheck(false, 0, true) == StartRefusal::NotOffered);
        CHECK(StartCheck(true, 2, true) == StartRefusal::Hostiles);
        CHECK(StartCheck(true, 0, false) == StartRefusal::Starter);
        CHECK(StartCheck(true, 0, true) == StartRefusal::None);
        CHECK(kGossipMenu == 5300066 && kGossipActionBegin == 1001 && kQuestIdol == 3525);
        CHECK(std::string(kOptionBegin) == "Begin the ritual.");
    }

    void TestDevour()
    {
        CHECK(Edible(NPC_PATRON, false) && Edible(NPC_FLAMECALLER, false) && Edible(NPC_CAPTAIN, false));
        CHECK(!Edible(NPC_CHEF, false) && Edible(NPC_CHEF, true));
        CHECK(!Edible(NPC_MOUTH, true) && !Edible(kPlaguemawEntry, true) && !Edible(kEntry, true));
        CHECK(FoodRank(NPC_PATRON) < FoodRank(NPC_FLAMECALLER) && FoodRank(NPC_FLAMECALLER) < FoodRank(NPC_CAPTAIN));
        CHECK(FoodRank(NPC_CAPTAIN) < FoodRank(NPC_CHEF));
        CHECK(Tune::kGluttedCap.normal == 5 && Tune::kGluttedCap.heroic == 0);
        CHECK(MealStacks(NPC_CHEF) == 3 && MealStacks(NPC_PATRON) == 1 && MealStacks(NPC_CAPTAIN) == 1);
        CHECK(Tune::kDevourEveryMs == 5000 && Tune::kDevourRangeYd == 30.f && Tune::kDevourHealPct == 2.5f);
    }

    void TestTagsAndSpells()
    {
        // G1's numbers (BM MechanicDrill.h kRfdTagId*, G1-TAGS-READY).
        CHECK(TAG_FLAME_SPIT == 1060 && TAG_SPIT_FAT == 1061 && TAG_FLAME_STRIKE == 1062 && TAG_STRIKE_KICK == 1063);
        CHECK(TAG_WAVE_STANDING == 1064 && TAG_BREATH == 1065 && TAG_MEAT_HOOK == 1066 && TAG_CHEF_BODY == 1067);
        CHECK(TAG_CLEAVER == 1068 && TAG_BELCH == 1069 && TAG_H_PATRON_FED == 1070 && TAG_H_BLOODLUST_KICK == 1071);
        CHECK(TAG_H_STOKE_KICK == 1072 && TAG_H_CAPTAIN_STANDING == 1073 && TAG_H_FLAME_SPIT == 1074);
        CHECK(TAG_H_BREATH == 1075 && TAG_H_SPIT_FAT == 1076 && TAG_MEAT_HOOK_LINE == 1077);
        std::set<std::uint32_t> tags;
        for (DrillTag const& t : kIdolDrillTags)
        {
            CHECK(kTagBlock.Contains(t.tag));
            tags.insert(t.tag);
        }
        CHECK(tags.size() == kIdolDrillTags.size() && tags.count(TAG_MEAT_HOOK_LINE) == 0);
        CHECK(SpitTag(true) == TAG_H_FLAME_SPIT && FatTag(false) == TAG_SPIT_FAT && BreathTag(true) == TAG_H_BREATH);
        CHECK(SPELL_OVEN_HEAT == 221600 && SPELL_BELCH_BURST == 221627 && kSpellsUsed == 28);
        CHECK(SPELL_FLAME_STRIKE_BAR == 221603 && SPELL_STOKE_BAR == 221621 && SPELL_BLOODLUST_BAR == 221622);
        CHECK(SPELL_BLOODLUST == 221623 && SPELL_PUTRID_STENCH == 221619 && SPELL_HUNGRY == 221624);
        CHECK(NPC_OVEN == 301974 && NPC_MOUTH == 301975 && NPC_CHEF == 301973);
        // Kill order (Build spec "Boss data") and kicks.
        CHECK(kPrioCaptain > kPrioFlamecaller && kPrioFlamecaller > kPrioPatron && kPrioPatron > kPrioChef);
        CHECK(kPrioChef > kPrioPlaguemaw && kPrioPlaguemaw > 0);
        CHECK(kKickBloodlust > kKickStoke && kKickStoke > kKickFlameStrike);
    }

    void TestTune()
    {
        // The spec's numbers (S:94-300): normal / heroic.
        CHECK(Tune::kSpitCount.normal == 2 && Tune::kSpitCount.heroic == 3 && Tune::kSpitRadiusYd == 5.f);
        CHECK(Tune::kSpitPct.normal == 30.f && Tune::kSpitPct.heroic == 50.f && Tune::kFatPct == 2.f);
        CHECK(Tune::kFatMs == 8000 && Tune::kFatTickMs == 1000);
        CHECK(Tune::kBreathAngleDeg == 30.f && Tune::kBreathLengthYd == 40.f && Tune::kBreathWarnMs == 2000);
        CHECK(Tune::kBreathPct.normal == 40.f && Tune::kBreathPct.heroic == 60.f);
        CHECK(Tune::kStrikePct.normal == 30.f && Tune::kStrikeCastMs == 2000 && Tune::kStrikeEveryMs == 8000);
        CHECK(Tune::kCommandPct.normal == 50 && Tune::kCommandPct.heroic == 100 && Tune::kCommandRangeYd == 15.f);
        CHECK(Tune::kCommandAuraMs > Tune::kCommandPulseMs);
        CHECK(Tune::kHookWidthYd == 3.f && Tune::kHookWindMs == 1500 && Tune::kHookEveryMs == 12000);
        CHECK(Tune::kCleaverLengthYd == 8.f && Tune::kCleaverEveryMs == 8000);
        CHECK(Tune::kBelchRadiusYd == 10.f && Tune::kBelchEveryMs == 15000 && Tune::kBelchPct.heroic == 50.f);
        CHECK(Tune::kLustHastePct == 30 && Tune::kLustRetryMs == 20000 && Tune::kStokeCastMs == 2500);
        CHECK(Tune::kStenchMs == 10000 && Tune::kStenchStatPct == 10);
        // The Chef's two bars never overlap their own periods.
        CHECK(Tune::kHookEveryMs > Tune::kHookWindMs && Tune::kCleaverEveryMs > Tune::kCleaverWindMs);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_the_idol_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_plaguemaw_rework : public"));
        std::size_t const noAssist = text.find("RazorfenDownsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_plaguemaw_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, "RazorfenDownsTest::RegisterBoss(kKey, TestCommands())"));
        // RF-1 m1: Plaguemaw's guard is the wipe room (the doorways count for him as for the wipe), not IdolArena.
        CHECK(Has(text, "_arena(IdolWipeArena(), LeashOptions(\"plaguemaw\"))"));
        CHECK(!Has(text, "_arena(ArenaFor(SLOT_IDOL)"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_the_idol_rework()"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_belnistrasz_rework, "
            "RazorfenDownsRework::kInstanceScriptName)"));
        // Plaguemaw's death tells the controller; the controller owns slot 4 and writes its DONE.
        CHECK(Has(text, "controller->AI()->DoAction(Idol::kActionPlaguemawDied);"));
        CHECK(Has(text, "instance->SetBossState(SLOT_IDOL, DONE);"));
        // D1's units: the wave AI (NoAssist before UpdateVictim), the mouth, the registrations, the bars.
        CHECK(Has(text, std::string("\nstruct ") + kWaveScript + " : public ScriptedAI"));
        CHECK(Has(text, std::string("\nstruct ") + kMouthScript + " : public ScriptedAI"));
        CHECK(Has(text, std::string("RegisterDungeonReworkCreatureAI(") + kWaveScript
            + ", RazorfenDownsRework::kInstanceScriptName)"));
        CHECK(Has(text, std::string("RegisterDungeonReworkCreatureAI(") + kMouthScript
            + ", RazorfenDownsRework::kInstanceScriptName)"));
        std::size_t const wave = text.find(std::string("\nstruct ") + kWaveScript);
        std::size_t const waveUpdate = text.find("void UpdateAI(", wave);
        std::size_t const waveNoAssist = text.find("RazorfenDownsRework::NoAssist(me);", waveUpdate);
        std::size_t const waveVictim = text.find("UpdateVictim()", waveUpdate);
        CHECK(wave != std::string::npos && waveNoAssist < waveVictim);
        // Rule 86: every bar through the kit's latch; Plaguemaw describes no encounter (the mouth's is the only one).
        CHECK(Has(text, "DungeonKit::BarLatch _bars;"));
        // R-1-A M2: the wipe counts the doorways (IdolWipeArena); M1: the heat is refreshed, so it lapses off the room.
        std::size_t const wipe = text.find("bool CheckWipe()");
        CHECK(wipe != std::string::npos && text.find("InWipeRoom(player)", wipe) < text.find("void Wipe(", wipe));
        CHECK(Has(text, "heat->SetDuration(heat->GetMaxDuration());"));
        std::size_t const plaguemaw = text.find("struct boss_plaguemaw_rework : public");
        CHECK(text.find("BeginEncounter", plaguemaw) == std::string::npos);
        CHECK(text.find("Mechanic::Describe(", plaguemaw) == std::string::npos);
        // Rule 123: the quest credit for every map player holding 3525; the wipe end writes NOT_STARTED.
        CHECK(Has(text, "player->AreaExploredOrEventHappens(kQuestIdol);"));
        CHECK(Has(text, "instance->SetBossState(SLOT_IDOL, NOT_STARTED);"));
        CHECK(Has(text, "Mechanic::EndEncounter(mouth);"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestUnits();
    TestWaves();
    TestExits();
    TestClock();
    TestStart();
    TestDevour();
    TestTagsAndSpells();
    TestTune();
    TestSource();
    return Report("razorfen_downs_the_idol_test");
}

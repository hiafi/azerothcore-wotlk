// Host tests for HalmgarLogic.h and boss_earthcaller_halmgar_rework.cpp (WP-D5, Earthcaller Halmgar, the 30% rare;
// handoff section 3.5 D5 digest, 3.6, section 7 #12 A, #17 A, #21 A, #33 A): the spell slice and its names, the spec's
// numbers and the teaching ladder, the walk-out sums behind the 4 s heroic wind-up, one volley's slams on the Rumbler's
// clock (normal one, heroic two 2 s apart), the heroic growth, the clock, the normal health against the
// HealthModifier and the heroic table, the rule 18 fight numbers, and the source's rules (the saved roll is the
// instance's, NoAssist in every AI, one latch and one summon set, the registry shapes' flags, sections apart).
#include "../src/RazorfenKraul/HalmgarLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace RazorfenKraulHalmgar;
using RazorfenKraulRework::BOSS_HALMGAR;
using RazorfenKraulRework::kBaseHealthPaladin27;
using RazorfenKraulRework::kBaseHealthWarrior27;
using RazorfenKraulRework::kSpellsHalmgar;
using RazorfenKraulRework::kSpellsReservation;
namespace H = RazorfenKraulRework::Health;
namespace R = DungeonKit::Roll;
namespace S = DungeonKit::State;

namespace
{
    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul";
    }

    std::string ReadFile(std::filesystem::path const& path)
    {
        std::ifstream in(path);
        std::stringstream text;
        text << in.rdbuf();
        return text.str();
    }

    std::size_t Count(std::string const& text, std::string const& what)
    {
        std::size_t n = 0;
        for (std::size_t at = text.find(what); at != std::string::npos; at = text.find(what, at + what.size()))
            ++n;
        return n;
    }

    void TestSlices()
    {
        CHECK(kSpellsReservation.Contains(kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellSlice.first == kSpellsHalmgar.first && kSpellSlice.last == kSpellsHalmgar.last);
        CHECK(kSpellSlice.first == 220650 && kSpellSlice.last == 220669);
        CHECK(kSpellsUsed == 12 && kSpellsUsed <= kSpellSlice.Size());
        CHECK(kSlot == BOSS_HALMGAR && kSlot == 6);
        CHECK(SPELL_LIGHTNING_BOLT == 220650 && SPELL_LIGHTNING_BOLT_HIT == 220651 && SPELL_TOTEM_LAND == 220652);
        CHECK(SPELL_SLOW == 220653 && SPELL_SLOW_HEROIC == 220654 && SPELL_SLAM_WINDUP == 220655);
        CHECK(SPELL_SLAM_WINDUP_HEROIC == 220656 && SPELL_SLAM_WINDUP_SECOND == 220657);
        CHECK(SPELL_GROUND_SLAM_HIT == 220658 && SPELL_SUMMON_RUMBLER == 220659 && SPELL_SLAM_LOOK == 220660);
        CHECK(SPELL_SLOW_LOOK == 220661 && SPELL_SLOW_LOOK == kSpellSlice.first + kSpellsUsed - 1);
        for (std::uint32_t id : { std::uint32_t(SPELL_LIGHTNING_BOLT), std::uint32_t(SPELL_SLOW_LOOK) })
            CHECK(kSpellSlice.Contains(id));
        // No other WP's slice overlaps this one.
        for (auto const& other : RazorfenKraulRework::kSpellSlices)
            if (other.first != kSpellSlice.first)
                CHECK(other.last < kSpellSlice.first || other.first > kSpellSlice.last);
        // His two creatures (301889, 301890) are in the reservation and distinct.
        CHECK(RazorfenKraulRework::NPC_STONE_RUMBLER == 301889 && RazorfenKraulRework::NPC_EARTHBIND_TOTEM == 301890);
        CHECK(RazorfenKraulRework::kCreaturesReservation.Contains(RazorfenKraulRework::NPC_STONE_RUMBLER));
        CHECK(RazorfenKraulRework::kCreaturesReservation.Contains(RazorfenKraulRework::NPC_EARTHBIND_TOTEM));
        CHECK(RazorfenKraulRework::NPC_HALMGAR == 4842);
        // The tags: D5's block 800-809 (handoff 3.9 row 6), distinct; 802 is G1's live slam tag.
        std::set<std::uint32_t> const tags{ TAG_AFFLICT_DRILL, TAG_TOTEM_DRILL, TAG_SLAM, TAG_SLOW_AREA, TAG_BOLT };
        CHECK(tags.size() == 5);
        for (std::uint32_t tag : tags)
            CHECK(tag >= 800 && tag <= 809 && RazorfenKraulRework::kDrillTags.Contains(tag));
        CHECK(TAG_SLAM == 802 && TAG_AFFLICT_DRILL == 800 && TAG_TOTEM_DRILL == 801);
        // The slot, the name and the key S0 bound.
        CHECK(std::string(RazorfenKraulRework::kBossKeys[BOSS_HALMGAR]) == "halmgar");
        CHECK(std::string(RazorfenKraulRework::kBossNames[BOSS_HALMGAR]) == "Earthcaller Halmgar");
        CHECK(RazorfenKraulRework::IsRareSlot(BOSS_HALMGAR));
        CHECK(RazorfenKraulRework::RollDataOf(BOSS_HALMGAR) == RazorfenKraulRework::DATA_HALMGAR_ROLL);
        CHECK(RazorfenKraulRework::kRarePresentPct == 30);
    }

    void TestSpecNumbers()
    {
        // Build spec: a totem from 6 s every 12 s (heroic two); an 8 yd slam, a 3 s wind-up (heroic 4 s: #21 A), 40%
        // (heroic 60%) and Weakened, heroic slams 2 s apart; the slow 8 yd, 50% (heroic 70%); 15% growth; 5 s resummon.
        CHECK(Tune::kFirstTotemMs == 6000 && Tune::kTotemEveryMs == 12000);
        CHECK(Tune::kTotems(false) == 1 && Tune::kTotems(true) == 2);
        CHECK(Tune::kSlamRadiusYd == 8.f && Tune::kSlowRadiusYd == 8.f);
        CHECK(Tune::kWindupMs(false) == 3000 && Tune::kWindupMs(true) == 4000);
        CHECK(Tune::kSlamPct(false) == 40.f && Tune::kSlamPct(true) == 60.f);
        CHECK(Tune::kSlamApartMs == 2000);
        CHECK(Tune::kSlowPct(false) == 50.f && Tune::kSlowPct(true) == 70.f);
        CHECK(Tune::kGrowPct == 15.f);
        CHECK(Tune::kResummonMs == 5000);
        // Stock Lightning Bolt: every 3 to 3.5 s, a 3 s cast; the placeholders (s7 #33 A).
        CHECK(Tune::kBoltEveryMinMs == 3000 && Tune::kBoltEveryMaxMs == 3500 && Tune::kBoltCastMs == 3000);
        CHECK(Tune::kBoltPct(false) == 5.f && Tune::kBoltPct(true) == 8.f);
        // Rule 81: the warnings clear the 1.5 s floor; the normal slam is on the ladder; both heroic bars are warnings.
        CHECK(Tune::kWindupMs(false) >= RazorfenKraulRework::kWarningFloorMs);
        CHECK(Tune::kSlamApartMs >= RazorfenKraulRework::kWarningFloorMs);
        CHECK(LadderMaxPct(1000) == 20.f && LadderMaxPct(1500) == 30.f && LadderMaxPct(2000) == 40.f
            && LadderMaxPct(3000) == 50.f && LadderMaxPct(500) == 0.f);
        CHECK(Tune::kSlamPct(false) <= LadderMaxPct(Tune::kWindupMs(false)));
        CHECK(Tune::kBoltPct(false) < Tune::kSlamPct(false));
        // The slow rider outlasts its tick (no flicker inside the area) and ends soon after a player leaves.
        CHECK(Tune::kSlowRiderMs >= 2 * Tune::kSlowTickMs && Tune::kSlowRiderMs <= 2000);
    }

    void TestWalkOut()
    {
        // S:742: "at half speed the edge is just reachable from the middle": 8 yd at 7 x 0.5 = 3.5 yd/s = 2.29 s.
        CHECK(WalkOutMs(false) == 2286);
        CHECK(WalkOutMs(false) < Tune::kWindupMs(false));
        // Heroic: 8 yd at 7 x 0.3 = 2.1 yd/s = 3.81 s: reachable inside 4 s, not inside 3 s (the reason for #21 A).
        CHECK(WalkOutMs(true) == 3810);
        CHECK(WalkOutMs(true) < Tune::kWindupMs(true) && WalkOutMs(true) > Tune::kWindupMs(false));
        CHECK(Tune::kWindupMs(true) - WalkOutMs(true) == 190);      // the 0.19 s of margin the report quotes
        CHECK(WalkMs(8.f, 7.f, 100.f) == 0xFFFFFFFFu);              // a root never arrives
        CHECK(WalkMs(0.f, 7.f, 50.f) == 0);
        CHECK(WalkMs(7.f, 7.f, 0.f) == 1000);
    }

    void TestSlamSteps()
    {
        // Normal: one totem, a 3 s bar from its landing, the slam at 3 s.
        SlamStep const n0 = StepOf(false, 0);
        CHECK(n0.index == 0 && n0.barStartMs == 0 && n0.castMs == 3000 && n0.warnMs == 3000);
        CHECK(n0.spell == SPELL_SLAM_WINDUP);
        // Heroic: the first a 4 s bar, the slam at 4 s; the second a 2 s bar that starts then, the slam at 6 s.
        SlamStep const h0 = StepOf(true, 0);
        SlamStep const h1 = StepOf(true, 1);
        CHECK(h0.barStartMs == 0 && h0.castMs == 4000 && h0.warnMs == 4000 && h0.spell == SPELL_SLAM_WINDUP_HEROIC);
        CHECK(h1.barStartMs == 4000 && h1.castMs == 2000 && h1.warnMs == 6000 && h1.spell == SPELL_SLAM_WINDUP_SECOND);
        CHECK(h1.warnMs - h0.warnMs == Tune::kSlamApartMs);                         // slammed 2 s apart
        CHECK(h1.barStartMs + h1.castMs == h1.warnMs && h0.barStartMs + h0.castMs == h0.warnMs);
        CHECK(h1.barStartMs == h0.barStartMs + h0.castMs);                          // one bar at a time on the Rumbler
        // A volley's slams are all done before the next volley's totems.
        CHECK(VolleyBusyMs(false) == 3000 && VolleyBusyMs(true) == 6000);
        CHECK(VolleyBusyMs(true) < Tune::kTotemEveryMs);
        // Both heroic victims can walk out: the first has 4 s, the second 6 s, the slowed walk takes 3.81 s.
        CHECK(h0.warnMs >= WalkOutMs(true) && h1.warnMs >= WalkOutMs(true));
        // The count: the spec's, never more than the players.
        CHECK(TotemCount(false, 5) == 1 && TotemCount(true, 5) == 2 && TotemCount(true, 1) == 1);
        CHECK(TotemCount(true, 0) == 0 && TotemCount(false, 0) == 0);
        // The bars are three distinct spells and the heroic 4 s is not the normal 3 s.
        CHECK(WindupSpell(false, 0) != WindupSpell(true, 0) && WindupSpell(true, 0) != WindupSpell(true, 1));
        CHECK(WindupSpell(false, 1) == SPELL_SLAM_WINDUP);      // normal never has a second
    }

    void TestGrowth()
    {
        CHECK(GrowsOnSlam(true, true) && !GrowsOnSlam(true, false));
        CHECK(!GrowsOnSlam(false, true) && !GrowsOnSlam(false, false));         // never on normal
        CHECK(GrowthMult(0) == 1.f);
        CHECK(std::fabs(GrowthMult(1) - 1.15f) < 1e-5f);
        CHECK(std::fabs(GrowthMult(2) - 1.3225f) < 1e-4f);
        CHECK(std::fabs(GrowthMult(10) - 4.0456f) < 1e-3f);        // no cap: ten living-totem slams are about 4x
        CHECK(GrowthMult(20) > GrowthMult(10));
        for (std::uint32_t n = 1; n < 40; ++n)
            CHECK(GrowthMult(n) > GrowthMult(n - 1));
    }

    void TestClock()
    {
        // max(due + period, now + period / 2): on time, late, very late.
        CHECK(NextDue(6000, 6000, 12000) == 18000);
        CHECK(NextDue(6000, 6300, 12000) == 18000);
        CHECK(NextDue(6000, 14000, 12000) == 20000);
        CHECK(NextDue(6000, 20000, 12000) == 26000);
        CHECK(ResummonDue(10000) == 15000);
        CHECK(BoltDelayMs(0.f) == 3000 && BoltDelayMs(1.f) == 3500 && BoltDelayMs(0.5f) == 3250);
        CHECK(BoltDelayMs(-1.f) == 3000 && BoltDelayMs(2.f) == 3500);
        // A cast that starts every 3 to 3.5 s with a 3 s bar always has time to finish before the next one.
        CHECK(Tune::kBoltCastMs <= Tune::kBoltEveryMinMs);
    }

    void TestRoll()
    {
        // The rare's roll is the instance's: absent and not done he leaves; present or done he stays.
        using namespace RazorfenKraulRework;
        CHECK(RareHidden(R::Absent, S::NotStarted) && RareHidden(R::Absent, S::InProgress));
        CHECK(!RareHidden(R::Absent, S::Done) && !RareHidden(R::Present, S::NotStarted));
        CHECK(!RareHidden(R::Unrolled, S::NotStarted));
        CHECK(RareDespawnNow(R::Absent, S::NotStarted, true, false));
        CHECK(!RareDespawnNow(R::Absent, S::NotStarted, true, true));       // never under a fight
        CHECK(!RareDespawnNow(R::Absent, S::NotStarted, false, false));
        CHECK(!RareDespawnNow(R::Present, S::NotStarted, true, false));
        CHECK(RareCountsDone(R::Absent, S::NotStarted) && RareCountsDone(R::Present, S::Done));
        CHECK(!RareCountsDone(R::Present, S::NotStarted));
    }

    void TestHealth()
    {
        // Halmgar: ceil(690 x 49.28) within 5 of 34,004 (the S0 binding); the heroic table.
        double const built = std::ceil(double(kBaseHealthPaladin27)
            * double(RazorfenKraulRework::HealthModifier::kHalmgar));
        CHECK(std::fabs(built - double(H::kHalmgar.normal)) <= 5.0);
        CHECK(H::kHalmgar.heroic > H::kHalmgar.normal && H::kHalmgar.heroic == 250000);
        // The adds (the DT's HealthModifier 15.00 and 0.125 on the warrior base 800): 12,000 and 100.
        CHECK(std::fabs(double(kBaseHealthWarrior27) * 15.0 - double(H::kStoneRumbler.normal)) <= 5.0);
        CHECK(std::fabs(double(kBaseHealthWarrior27) * 0.125 - double(H::kEarthbindTotem.normal)) <= 5.0);
        CHECK(H::kStoneRumbler.normal == 12000 && H::kStoneRumbler.heroic == 150000);
        CHECK(H::kEarthbindTotem.normal == 100 && H::kEarthbindTotem.heroic == 4000);
        CHECK(Tune::kRumblerHealth(false) == 12000 && Tune::kRumblerHealth(true) == 150000);
        CHECK(Tune::kTotemHealth(false) == 100 && Tune::kTotemHealth(true) == 4000);
        // The spec's build table is 17,000 normal; the build's normal is x2.0 of it (handoff 3.6).
        CHECK(H::kHalmgar.normal >= 2 * 17000 - 5 && H::kHalmgar.normal <= 2 * 17000 + 5);
    }

    void TestRule18()
    {
        // Rule 18 / 20: the totem's kill time against one player's DPS. Heroic 4,000 health: the dungeon target is
        // 1,250 DPS a player at level 60 (heroic).
        CHECK(std::fabs(TotemKillSeconds(true, 1250.f, 1) - 3.2f) < 1e-3f);
        CHECK(std::fabs(TotemKillSeconds(true, 1250.f, 3) - 1.0667f) < 1e-3f);
        // Bots at about half throughput (the report's note): 6.4 s alone, 2.1 s with three together.
        CHECK(std::fabs(TotemKillSeconds(true, 625.f, 1) - 6.4f) < 1e-3f);
        CHECK(std::fabs(TotemKillSeconds(true, 625.f, 3) - 2.1333f) < 1e-3f);
        // A lone victim: kill (3.2 s) and then the full speed walk out (1.14 s) does not fit the 4 s wind-up, so the
        // slowed walk-out (3.8 s) is the way out: #21 A keeps it reachable, the kill is a reward, never a need.
        CHECK(!KillThenLeave(true, 1250.f, 1));
        CHECK(KillThenLeave(true, 1250.f, 3));      // two helpers: 1.07 s + 1.14 s fits
        // Normal: 100 health goes in one hit.
        CHECK(TotemKillSeconds(false, 100.f, 1) == 1.f);
        CHECK(KillThenLeave(false, 100.f, 1));
        CHECK(TotemKillSeconds(true, 0.f, 1) == 0.f && TotemKillSeconds(true, 100.f, 0) == 0.f);
    }

    // The source's rules.
    void TestSource()
    {
        std::string const cpp = ReadFile(SourceDir() / "boss_earthcaller_halmgar_rework.cpp");
        CHECK(!cpp.empty());
        // Rule 29: NoAssist in each of the three AIs (the boss, the Rumbler, the totem), before UpdateVictim.
        CHECK(Count(cpp, "RazorfenKraulRework::NoAssist(me);") == 3);
        CHECK(Count(cpp, "\nstruct boss_earthcaller_halmgar_rework") == 1);
        CHECK(Count(cpp, "\nstruct npc_rfk_stone_rumbler_rework") == 1);
        CHECK(Count(cpp, "\nstruct npc_rfk_earthbind_totem_rework") == 1);
        CHECK(Count(cpp, "RegisterDungeonReworkCreatureAI(") == 3);
        // The saved roll is the instance's (#17 A): he reads it, never writes or rolls it.
        CHECK(Count(cpp, "SetData(") == 0 && Count(cpp, "RollOnce(") == 0 && Count(cpp, "urand(") == 0);
        CHECK(Count(cpp, "RareDespawnNow(") == 1);
        // Rule 47: full health on reset and on evade.
        CHECK(Count(cpp, "me->SetFullHealth();") == 2);
        // Rule 86: every bar through the kit's latch (no copy of its words), Check before the gate, hooks, cancel.
        CHECK(Count(cpp, "\"bar-lost\"") == 0 && Count(cpp, "IsSchoolLocked(") == 0);
        CHECK(Count(cpp, "_bars.Check(me)") == 2 && Count(cpp, "_bars.Busy(me)") >= 3);
        CHECK(Count(cpp, "_bars.OnSpellCast(me, spell)") == 2 && Count(cpp, "_bars.OnSpellFailed(me, spell)") == 2);
        CHECK(Count(cpp, "_bars.Cancel(me)") == 2);
        // Rule 87: one SummonSet, swapped out before the first despawn; BossAI's list never used.
        CHECK(Count(cpp, "RazorfenKraulKit::SummonSet _set;") == 1 && Count(cpp, "_set.DespawnAll(me)") == 1);
        CHECK(Count(cpp, "summons.") == 0);
        // Rule 85: the slow area is a PuddleField and never a hand-rolled radius.
        CHECK(Count(cpp, "DungeonKit::PuddleField _slow;") == 1 && Count(cpp, "_slow.Add(me, spot, area)") == 1);
        CHECK(Count(cpp, "_slow.Update(me, diff,") == 1 && Count(cpp, "_slow.Clear(me)") == 1);
        // The slam is a registry Circle with the floor bounds, the tag and the resolve copy, Weakened.
        CHECK(Count(cpp, "Mechanic::Circle(") == 1);
        CHECK(Count(cpp, ".Within(FloorBounds(BOSS_HALMGAR))") == 1);
        CHECK(Count(cpp, ".Tag(TAG_SLAM)") == 1 && Count(cpp, ".Spell(SPELL_GROUND_SLAM_HIT)") == 1);
        CHECK(Count(cpp, ".Weakened()") == 1);
        // The bolt is the registry's too (RegistryHit with the resolve copy and no Weakened).
        CHECK(Count(cpp, "DungeonKit::RegistryHit(") == 1 && Count(cpp, "spec.weakened = false;") == 1);
        // The Circle's callback captures a map and a guid (never a Unit*) and the work is queued (rule 11).
        CHECK(Count(cpp, "Map* map = me->GetMap();") == 1 && Count(cpp, "ObjectGuid const guid = me->GetGUID();") == 1);
        // Cleanup is the one place of RB-1: reset, evade, death and a new pull all call it.
        CHECK(Count(cpp, "Cleanup(false);") == 3 && Count(cpp, "Cleanup(true);") == 1);
        // The tank is a possible pick (rule 93): the kit's rule, not a hand-made filter.
        CHECK(Count(cpp, "RandomPlayerRule()") >= 1 && Count(cpp, "nonTank") == 0);
        // The log lines name the mechanic, the health and the clock.
        CHECK(Count(cpp, "\"{} hp={:.1f} t={}\"") == 1);
        // No texts: the spec has none (rule 99 has nothing to render).
        CHECK(Count(cpp, "creature_text") == 0 && Count(cpp, "Talk(") == 0);
        // Style: no tabs, no line over 120 columns, no em dash.
        std::size_t start = 0;
        bool tabs = false;
        bool longLine = false;
        for (std::size_t at = 0; at <= cpp.size(); ++at)
            if (at == cpp.size() || cpp[at] == '\n')
            {
                if (at - start > 120)
                    longLine = true;
                start = at + 1;
            }
            else if (cpp[at] == '\t')
                tabs = true;
        CHECK(!tabs && !longLine);
        CHECK(cpp.find("\xE2\x80\x94") == std::string::npos);
        std::string const logic = ReadFile(SourceDir() / "HalmgarLogic.h");
        CHECK(!logic.empty() && logic.find("\xE2\x80\x94") == std::string::npos);
        // The logic header carries no engine header.
        CHECK(Count(logic, "#include \"Creature.h\"") == 0 && Count(logic, "#include \"Unit.h\"") == 0);
    }
}

int main()
{
    TestSlices();
    TestSpecNumbers();
    TestWalkOut();
    TestSlamSteps();
    TestGrowth();
    TestClock();
    TestRoll();
    TestHealth();
    TestRule18();
    TestSource();
    return Report("razorfen_kraul_halmgar_test");
}

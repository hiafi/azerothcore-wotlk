// Host tests for RotgripLogic.h and boss_rotgrip_rework.cpp (D6, Rotgrip; the stub WP-S0 pre-wired,
// handoff section 3.2): the spell slice, the tag block and the creature slice, the entry and the key, the health
// against the HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the
// registration). D6's rules: Blood Scent (the pick, ties, the taunt hold), the stack limits and ticks, Stitched
// Shut, the slicks (life, growth, ceilings, the body touch), Blood Frenzy, Fatal Bite (due, lands, spared), the
// Tune pins (B21: the spec's numbers, heroic at least normal), the tags (G1), the rule 20 row and the engine's source
// rules (the kit pieces it must use, the queued Snap victims, the Rotjaw's script).
#include "../src/Maraudon/RotgripLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Rotgrip;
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

    bool Near(double a, double b, double eps = 1e-3)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222620 && kSpellSlice.last == 222689);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1300 && kTagBlock.last == 1319);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302070 && kCreatureSlice.last == 302075);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
        // The ids and G1's tag numbers (G1-TAGS-READY: 1300 slick, 1301 Snap, 1302 Rotjaw, 1303 live-only).
        CHECK(SPELL_BLEEDING == 222620 && SPELL_ROTJAW_BITE == 222632 && kSpellsUsed == 13);
        CHECK(NPC_BLOOD_SLICK == 302070 && NPC_YOUNG_ROTJAW == 302071);
        CHECK(TAG_SLICK == 1300 && TAG_SNAP == 1301 && TAG_ROTJAW == 1302 && TAG_SCENT == 1303);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_ROTGRIP && kSlot == 6);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(kEntry == 13596);
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthWarrior48) * double(R::HealthModifier::kRotgrip) - 1e-6);
        CHECK(built >= double(R::Health::kRotgrip.normal));
        CHECK(built <= double(R::Health::kRotgrip.normal) + 5.0);
        CHECK(Tune::kHealth.normal == R::Health::kRotgrip.normal);
        CHECK(Tune::kHealth.heroic == R::Health::kRotgrip.heroic);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
        CHECK(Tune::kHealth.normal == 250000 && Tune::kHealth.heroic == 350000 && Tune::kRotjawHealth == 5000);
    }

    // B21: the spec's numbers (S:1200-1236, section 10 #27 A) and heroic at least normal (rule 136).
    void TestTunePins()
    {
        CHECK(Tune::kTauntHoldMs == 6000);
        CHECK(Near(Tune::kBleedPctPerStack.normal, 1.5) && Near(Tune::kBleedPctPerStack.heroic, 3.0));
        CHECK(Tune::kBleedTickMs == 3000 && Tune::kBleedCap.normal == 10 && Tune::kBleedCap.heroic == 0);
        CHECK(Tune::kBleedCeiling == 255 && Tune::kBloodFrenzyCeiling == 255);
        CHECK(Near(Tune::kStitchAbovePct, 90.0) && Tune::kStitchEveryMs == 1000 && Tune::kStitchStacks == 1);
        CHECK(Tune::kPunctureEveryMs == 6000 && Tune::kPunctureStacks == 1);
        CHECK(Near(Tune::kSlickRadiusYd, 4.0) && Tune::kSlickLifeMs.normal == 30000 && Tune::kSlickLifeMs.heroic == 0);
        CHECK(Near(Tune::kSlickGrowPerThrashYd.normal, 0.0) && Near(Tune::kSlickGrowPerThrashYd.heroic, 1.0));
        CHECK(Near(Tune::kFrenziedDamagePct, 25.0) && Near(Tune::kBloodFrenzyPct, 5.0));
        CHECK(Tune::kSnapFirstMs == 8000 && Tune::kSnapEveryMs == 12000 && Tune::kSnapCastMs == 2000);
        CHECK(Near(Tune::kSnapArcDeg, 90.0) && Near(Tune::kSnapLengthYd, 12.0));
        CHECK(Near(Tune::kSnapPct.normal, 40.0) && Near(Tune::kSnapPct.heroic, 70.0));
        CHECK(Tune::kSnapStacks.normal == 2 && Tune::kSnapStacks.heroic == 3);
        CHECK(Tune::kThrashEveryMs == 20000 && Tune::kThrashStacks == 1);
        CHECK(Near(Tune::kThrashPct.normal, 6.0) && Near(Tune::kThrashPct.heroic, 12.0));
        CHECK(Near(Tune::kFatalBiteAtPct, 35.0) && Tune::kFatalBiteWarnMs == 3000 && Tune::kFatalBiteGapMs == 15000);
        CHECK(Near(Tune::kFatalBitePct.normal, 50.0) && Near(Tune::kFatalBitePct.heroic, 150.0));
        CHECK(Near(Tune::kFatalBiteHealPct.normal, 5.0) && Near(Tune::kFatalBiteHealPct.heroic, 10.0));
        CHECK(Tune::kFatalBiteHealUntilPct > Tune::kFatalBiteAtPct);
        CHECK(Tune::kRotjawBiteMs == 6000 && Tune::kRotjawBiteStacks == 1);
        // Rule 136: every heroic value at least the normal one.
        CHECK(Tune::kBleedPctPerStack.heroic >= Tune::kBleedPctPerStack.normal);
        CHECK(Tune::kSnapPct.heroic >= Tune::kSnapPct.normal && Tune::kSnapStacks.heroic >= Tune::kSnapStacks.normal);
        CHECK(Tune::kThrashPct.heroic >= Tune::kThrashPct.normal);
        CHECK(Tune::kFatalBitePct.heroic >= Tune::kFatalBitePct.normal);
        CHECK(Tune::kFatalBiteHealPct.heroic >= Tune::kFatalBiteHealPct.normal);
        CHECK(BleedLimit(true) >= BleedLimit(false));
        // Rule 7: every warning at least the floor.
        CHECK(Tune::kSnapCastMs >= Tune::kWarnFloorMs && Tune::kFatalBiteWarnMs >= Tune::kWarnFloorMs);
    }

    void TestBloodScent()
    {
        std::vector<ScentCandidate> const none;
        CHECK(BloodScentPick(none, 7) == 0);                            // nobody bleeds: threat
        CHECK(BloodScentPick({ { 1, 0 }, { 2, 0 } }, 1) == 0);           // zero stacks count as none
        CHECK(BloodScentPick({ { 1, 3 }, { 2, 5 }, { 3, 4 } }, 1) == 2);    // the most stacks
        CHECK(BloodScentPick({ { 1, 5 }, { 2, 5 } }, 2) == 2);           // a tie keeps his target
        CHECK(BloodScentPick({ { 2, 5 }, { 1, 5 } }, 1) == 1);           // ... whatever the order
        CHECK(BloodScentPick({ { 1, 5 }, { 2, 5 } }, 9) == 1);           // a tie without him: the first listed
        CHECK(BloodScentPick({ { 1, 6 }, { 2, 5 } }, 2) == 1);           // more beats the current target
        CHECK(TauntHolds(1000, 7000) && TauntHolds(6999, 7000) && !TauntHolds(7000, 7000));
        CHECK(!TauntHolds(0, 0));
    }

    void TestBleeding()
    {
        CHECK(BleedLimit(false) == 10 && BleedLimit(true) == 255);
        CHECK(AddStacks(0, 1, false) == 1 && AddStacks(9, 2, false) == 10 && AddStacks(10, 5, false) == 10);
        CHECK(AddStacks(10, 5, true) == 15 && AddStacks(254, 3, true) == 255);
        CHECK(Near(BleedTickPct(false, 4), 6.0) && Near(BleedTickPct(true, 4), 12.0));
        CHECK(Near(BleedTickPct(false, 10), 15.0) && Near(BleedTickPct(false, 0), 0.0));
        CHECK(StitchCloses(90.1f, false) && !StitchCloses(90.f, false) && !StitchCloses(100.f, true));
        CHECK(!StitchCloses(50.f, false));
        // The spec's lazy play: an unhealed ranged player at a Thrash stack every 20 s is at 4 by 80 s.
        CHECK(BeatsBy(80.f, Tune::kThrashEveryMs, Tune::kThrashEveryMs) * Tune::kThrashStacks == 4);
    }

    void TestSlicks()
    {
        CHECK(!SlickEnds(29999, false) && SlickEnds(30000, false));
        CHECK(!SlickEnds(30000, true) && !SlickEnds(3600000, true));    // heroic: the whole fight
        CHECK(Near(SlickRadius(false, 5), 4.0) && Near(SlickRadius(true, 0), 4.0) && Near(SlickRadius(true, 5), 9.0));
        CHECK(Near(SlickRadius(true, 1000), Tune::kSlickRadiusCeilingYd));     // RB-121: the ceiling
        CHECK(!SlickOverCeiling(59) && SlickOverCeiling(60));
        std::vector<SlickCircle> const slicks{ { 0.f, 0.f, 4.f }, { 20.f, 0.f, 4.f } };
        CHECK(TouchesSlick(3.f, 0.f, 0.f, slicks) && !TouchesSlick(5.f, 0.f, 0.f, slicks));
        CHECK(TouchesSlick(7.f, 0.f, 4.167f, slicks));                   // his body (a big crocolisk) touches it
        CHECK(!TouchesSlick(10.f, 0.f, 4.167f, slicks));
        CHECK(TouchesSlick(17.f, 0.f, 0.f, slicks) && !TouchesSlick(10.f, 10.f, 1.f, {}));
        CHECK(NextBloodFrenzy(0) == 1 && NextBloodFrenzy(254) == 255 && NextBloodFrenzy(255) == 255);
        CHECK(Near(PoolScale(6.5f), 1.0) && Near(PoolScale(4.f), 4.0 / 6.5));
    }

    void TestFatalBite()
    {
        CHECK(FatalBiteLow(35.f) && !FatalBiteLow(35.1f));
        CHECK(FatalBiteDue(0, 0, false, false, true));                  // the first roar
        CHECK(!FatalBiteDue(5000, 0, false, false, false));             // nobody low
        CHECK(!FatalBiteDue(5000, 0, false, true, true));               // one pending
        CHECK(!FatalBiteDue(14999, 0, true, false, true) && FatalBiteDue(15000, 0, true, false, true));
        CHECK(FatalBiteLands(20.f, true) && FatalBiteLands(35.f, true));
        CHECK(!FatalBiteLands(36.f, true) && !FatalBiteLands(10.f, false));     // healed above it, or dead: spared
    }

    // Rule 20 (section 3.6): the heroic row on the pinned basis 3,930, the Rotjaws included.
    void TestRule20()
    {
        CHECK(Near(RotjawsPerSec(), 1.0 / 6.0, 1e-4));
        float const heroic = HeroicKillSec(3930.f);
        CHECK(heroic > 112.f && heroic < 114.f);                        // 350,000 / (3,930 - 833)
        CHECK(Near(HeroicKillSec(500.f), 0.0));                         // below the Rotjaws' rate: never
        float const normal = NormalKillSec(1640.f);
        CHECK(normal > 152.f && normal < 153.f);                        // the spec's 1,640 at x2.0 health
        uint32_t const punctures = BeatsBy(heroic, Tune::kPunctureEveryMs, Tune::kPunctureEveryMs);
        uint32_t const snaps = BeatsBy(heroic, Tune::kSnapFirstMs, Tune::kSnapEveryMs);
        uint32_t const thrashes = BeatsBy(heroic, Tune::kThrashEveryMs, Tune::kThrashEveryMs);
        CHECK(punctures == 18 && snaps == 9 && thrashes == 5);
        CHECK(Near(SlickRadius(true, thrashes), 9.0));
        CHECK(punctures + snaps < Tune::kSlickCeiling);                 // one Snap victim each: under the ceiling
        CHECK(punctures < Tune::kRotjawCeiling);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_rotgrip_rework.cpp");
        CHECK(!text.empty());
        std::size_t const update = text.find("void UpdateAI(",
            text.find("struct boss_rotgrip_rework : public"));
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_rotgrip_rework, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(text, "MaraudonTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "BossAI(creature, SLOT_ROTGRIP), _arena(ArenaFor(SLOT_ROTGRIP), LeashOptions(kKey))"));
        CHECK(Has(text, "options.bossStateId = SLOT_ROTGRIP;"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_rotgrip_rework()"));

        // D6: the kit pieces (rule 86 BarLatch, P3 KillOrderBook, P5 PuddleField), the rule 133 floor filter, the
        // Rotjaw's script and its NoAssist, the queued Snap victims (never a registration inside the resolve), the
        // rule 47 full health, the HealUntil entry, the fixate (Blood Scent) and its clear in Cleanup.
        CHECK(Has(text, "DungeonKit::BarLatch _bars"));
        CHECK(Has(text, "if (auto r = _bars.Check(me))"));
        CHECK(Has(text, "DungeonKit::KillOrderBook _order"));
        CHECK(Has(text, "DungeonKit::PuddleField _slicks"));
        CHECK(Has(text, "FloorFilterFor(SLOT_ROTGRIP"));
        CHECK(Has(text, "RegisterDungeonReworkCreatureAI(npc_young_rotjaw, MaraudonRework::kInstanceScriptName)"));
        std::size_t const jaw = text.find("struct npc_young_rotjaw : public");
        std::size_t const jawUpdate = text.find("void UpdateAI(", jaw);
        CHECK(jaw != std::string::npos && text.find("MaraudonRework::NoAssist(me);", jawUpdate)
            < text.find("UpdateVictim()", jawUpdate));
        CHECK(Has(text, "ai->QueueSnapVictim(hit);") && Has(text, "DrainSnapVictims();"));
        CHECK(Has(text, "me->SetFullHealth();    // rule 47"));
        CHECK(Has(text, "d.healUntil.emplace_back(uint32(SPELL_FATAL_BITE_MARK)"));
        CHECK(Has(text, "threat.FixateTarget(want);") && Has(text, "me->GetThreatMgr().ClearFixate();"));
        CHECK(Has(text, "_tauntUntil = _now + Tune::kTauntHoldMs;"));
        CHECK(!Has(text, "cancel the") && !Has(text, "Cancel the"));
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestTunePins();
    TestBloodScent();
    TestBleeding();
    TestSlicks();
    TestFatalBite();
    TestRule20();
    TestSource();
    return Report("mara_rotgrip_test");
}

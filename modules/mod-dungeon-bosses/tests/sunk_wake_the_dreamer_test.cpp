// Host tests for WakeTheDreamerLogic.h, shade_of_eranikus_hard_mode.cpp and go_essence_font_wake.cpp (D6H, Wake the
// Dreamer): the slices, G1's tags, the texts' groups, the health, the waves, stage 2 and the beds, the holds, the
// Lull's timing, the Scalebane, the font's rules, the rule 20 budget, and the source rules (the package registration,
// the fight hooks, the font's menu and toggle, the boss's hard mode pull).
#include "../src/SunkenTemple/WakeTheDreamerLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace WakeTheDreamer;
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
        CHECK(kSpellSlice.first == 224160 && kSpellSlice.last == 224239);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1530 && kTagBlock.last == 1539);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302175 && kCreatureSlice.last == 302189);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_SHADE && kKillSlot == R::SLOT_HM_SHADE);
        CHECK(kEntry == 5709 && kFontEntry == 148512);
        CHECK(kGameObjectSlice.first == 301629 && kGameObjectSlice.last == 301629);
        CHECK(std::string(kKey) == R::kKeyShadeHardMode);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth == R::Health::kShadeHardMode);
        CHECK(Tune::kHealth >= R::Health::kShade.heroic);
        CHECK(Tune::kHealth == 400000);
    }

    namespace S = ShadeOfEranikus;

    void TestIds()
    {
        CHECK(kSpellsUsed == 5);
        CHECK(SPELL_HM_LULL_BAR == 224160 && SPELL_HM_SUNDER == 224164);
        CHECK(NPC_HM_WYRMKIN == 302175 && NPC_HM_WANDERER == 302176 && NPC_HM_SCALEBANE == 302177);
        CHECK(IsBrood(NPC_HM_WYRMKIN) && IsBrood(NPC_HM_WANDERER) && IsBrood(NPC_HM_SCALEBANE));
        CHECK(!IsBrood(S::NPC_SH_WHELP) && !IsBrood(S::NPC_SH_NIGHTMARE) && !IsBrood(kEntry));
        // G1-TAGS-READY: the same numbers for the same mechanics.
        CHECK(TAG_HM_BED == 1530 && TAG_HM_LULL == 1531 && TAG_HM_CLEAVE == 1532);
        CHECK(TAG_HM_WANDERER == 1533 && TAG_HM_BROOD == 1534 && TAG_HM_HOLDS == 1535);
        CHECK(TAG_HM_LULL_BAR == 1536 && kTagBlock.Contains(TAG_HM_LULL_BAR));
        // creature_text: after D6's groups.
        CHECK(YELL_HM_WAKE == 10 && YELL_HM_BROOD == 11 && YELL_HM_STAGE2 == 12);
        CHECK(YELL_HM_WAKE > S::kTextGroupLastD6);
        CHECK(Visuals::kStage2BodyCdi == 2717 && Visuals::kStage2BodyScale == 0.8f);
    }

    // The spec's wave table: 30 / 75 / 120 / 165 s; a Wyrmkin; Wyrmkin and Wanderer; Scalebane and Wyrmkin; Scalebane
    // and two Wyrmkin.
    void TestWaves()
    {
        CHECK(Tune::kWaveCount == 4);
        CHECK(WaveAt(0) == 30000 && WaveAt(1) == 75000 && WaveAt(2) == 120000 && WaveAt(3) == 165000);
        for (std::uint32_t k = 0; k < 3; ++k)
            CHECK(WaveAt(k) == S::DreamerSleepAt(k));             // with his sleeps
        CHECK(WaveOf(0).wyrmkin == 1 && WaveOf(0).Count() == 1);
        CHECK(WaveOf(1).wyrmkin == 1 && WaveOf(1).wanderer == 1 && WaveOf(1).Count() == 2);
        CHECK(WaveOf(2).wyrmkin == 1 && WaveOf(2).scalebane == 1 && WaveOf(2).Count() == 2);
        CHECK(WaveOf(3).wyrmkin == 2 && WaveOf(3).scalebane == 1 && WaveOf(3).Count() == 3);
        CHECK(WaveOf(4).Count() == 0);
        // The spec's wave health with a Dreamwalker (20,000) beside the first three: 35, 50, 65 and 60 thousand.
        std::uint32_t const walker = S::Tune::kDreamwalkerHealth.heroic;
        CHECK(WaveHealth(0) + walker == 35000 && WaveHealth(1) + walker == 50000);
        CHECK(WaveHealth(2) + walker == 65000 && WaveHealth(3) == 60000);
        CHECK(BroodHealth(NPC_HM_WYRMKIN) == 15000 && BroodHealth(NPC_HM_WANDERER) == 15000);
        CHECK(BroodHealth(NPC_HM_SCALEBANE) == 30000 && BroodHealth(kEntry) == 0);
        CHECK(WaveOffsetYd(0) == 0.f && WaveOffsetYd(1) == 4.f && WaveOffsetYd(2) == -4.f && WaveOffsetYd(3) == 8.f);
        // three adds fit the 38 yd opening
        CHECK(WaveOffsetYd(2) > -19.f && WaveOffsetYd(1) < 19.f);
    }

    void TestStage2AndBeds()
    {
        CHECK(Stage2Due(false, 40.f) && Stage2Due(false, 12.f));
        CHECK(!Stage2Due(false, 40.5f) && !Stage2Due(true, 10.f));
        CHECK(Tune::kCloudLifeMs == 20000 && Tune::kCloudLifeMs < S::Tune::kCloudLifeMs);
        CHECK(Tune::kBedLifeMs == 15000 && Tune::kBedArmMs == 0);
        CHECK(GivesBed(S::NPC_SH_WHELP) && GivesBed(S::NPC_SH_NIGHTMARE) && GivesBed(NPC_HM_WYRMKIN));
        CHECK(GivesBed(NPC_HM_WANDERER) && GivesBed(NPC_HM_SCALEBANE));
        CHECK(!GivesBed(S::NPC_SH_DREAMWALKER) && !GivesBed(S::NPC_SH_CLOUD) && !GivesBed(kEntry));
        CHECK(BedWanted(true, S::NPC_SH_WHELP, true));
        CHECK(!BedWanted(false, S::NPC_SH_WHELP, true));        // stage 1: no beds
        CHECK(!BedWanted(true, S::NPC_SH_WHELP, false));        // outside the room
        // A bed shelters the Nightmare when made 15 s to 4 s before it (alive past the landing, Soak at the cast).
        std::uint64_t const n = S::NightmareLandAt(5);                 // 176 s
        CHECK(BedShelters(n - 14000, n) && BedShelters(n - 4000, n));
        CHECK(!BedShelters(n - 15000, n));                       // gone at the landing
        CHECK(!BedShelters(n - 3999, n));                        // inside the bar: no Soak
        // The last wave lands 11 s before the 176 s Nightmare: its adds are beds if they die in time.
        CHECK(n - WaveAt(3) == 11000 && BedShelters(WaveAt(3) + 5000, n));
    }

    void TestHolds()
    {
        CHECK(Tune::kHoldPct == 20.f);
        CHECK(Tune::kHoldReleaseMs == 14000);
        CHECK(BedShelters(0, Tune::kHoldReleaseMs));
        CHECK(kHeldEntries.size() == 4);
        bool wanderer = false;
        bool whelp = false;
        for (std::uint32_t e : kHeldEntries)
        {
            wanderer = wanderer || e == NPC_HM_WANDERER;
            whelp = whelp || e == S::NPC_SH_WHELP;
            CHECK(GivesBed(e));
        }
        CHECK(!wanderer && whelp);
    }

    void TestLull()
    {
        CHECK(Tune::kLullCastMs == 2500 && Tune::kLullEveryMs == 12000);
        CHECK(Tune::kLullKickPriority > 2);                       // above the Roar's
        std::uint64_t const n = S::NightmareLandAt(1);                 // 56 s
        // Landing more than 2.25 s before: a cost (Restless at the Nightmare), cast at once.
        CHECK(!LullShelters(n - 2251, n) && LullStartAt(n - 2251 - 2500, n) == n - 2251 - 2500);
        // Landing in the last 2.25 s (asleep through it): deferred to land a tick after.
        CHECK(LullShelters(n - 2250, n) && LullShelters(n, n));
        CHECK(LullStartAt(n - 2500, n) == n + 250 - 2500);
        CHECK(LullStartAt(n - 3000, n) + Tune::kLullCastMs == n + Tune::kTickMs);
        // After the landing: at once.
        CHECK(!LullShelters(n + 1, n) && LullStartAt(n, n) == n);
    }

    void TestScalebane()
    {
        CHECK(Tune::kCleaveWarnMs >= Tune::kWarnFloorMs);
        CHECK(Tune::kCleavePct == 50.f && Tune::kCleavePct >= S::Tune::kBreathPct.heroic);
        CHECK(Tune::kCleaveEveryMs == 8000 && Tune::kCleaveArcDeg == 90.f && Tune::kCleaveLengthYd == 8.f);
        CHECK(SunderAfter(0) == 1 && SunderAfter(4) == 5 && SunderAfter(5) == 5 && SunderAfter(9) == 5);
        CHECK(SunderArmorPct(1) == 8 && SunderArmorPct(Tune::kSunderMaxStacks) == 40);
    }

    void TestFont()
    {
        CHECK(FontOffersOption(true, false, true, false));
        CHECK(!FontOffersOption(false, false, true, false));     // closed: normal, the Shade fighting or DONE
        CHECK(!FontOffersOption(true, true, true, false));       // a bot (rule 160)
        CHECK(!FontOffersOption(true, false, false, false));     // dead
        CHECK(!FontOffersOption(true, false, true, true));       // in combat
        CHECK(ActionFor(false) == kActionWake && ActionFor(true) == kActionSleep);
        CHECK(WantedFor(kActionWake) == 1 && WantedFor(kActionSleep) == 0 && WantedFor(7) == 2);
        CHECK(std::string(RefusalNotice(R::ArmCheck::InCombat)).find("combat") != std::string::npos);
        CHECK(std::string(RefusalNotice(R::ArmCheck::Done)).find("gone") != std::string::npos);
        CHECK(std::string(kOptionWake) == "Wake the dreamer.");
        // The instance's arm check: the hard mode only on heroic, never for a bot, in combat or once DONE.
        CHECK(R::ShadeHardModeCheck(true, 0, false, false) == R::ArmCheck::Ok);
        CHECK(R::ShadeHardModeCheck(false, 0, false, false) == R::ArmCheck::NotHeroic);
        CHECK(R::ShadeHardModeCheck(true, 0, true, false) == R::ArmCheck::Bot);
    }

    void TestBudget()
    {
        namespace B = Budget;
        CHECK(B::kGroupDps == 4717);
        CHECK(B::kStage1Dealt == 589625 && B::kStage2Dealt == 353775);
        CHECK(B::Stage1Nightmares() == 144000 && B::kStage1Whelps == 48000);
        CHECK(B::kStage1Dreamwalkers == 60000 && B::kStage1Brood == 90000);
        CHECK(B::kStage1OnHim == 247625 && B::kStage1OnHim >= 240000);
        CHECK(B::kStage2Whelps == 32000 && B::kStage2Brood == 60000);
        CHECK(B::kStage2OnHim == 161775 && B::kStage2OnHim >= 160000);
        CHECK(B::kBusiestDealt == 212265);
    }

    void TestSource()
    {
        {
            std::string const text = ReadFile(SourceDir() / "shade_of_eranikus_hard_mode.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "void AddSC_shade_of_eranikus_hard_mode_rework()"));
            CHECK(Has(text, "SunkenTempleTest::RegisterBoss(WakeTheDreamer::kKey, TestCommands())"));
            CHECK(Has(text, "ShadeRework::WakeTheDreamerRegistered()"));
            CHECK(Has(text, "ShadeRework::RegisterWakeTheDreamer("));
            CHECK(Has(text, "SetBodyHealth(boss, Tune::kHealth);"));
            CHECK(Has(text, "fight.SetCloudLifeMs(Tune::kCloudLifeMs);"));
            CHECK(Has(text, "fight.SetCloudRise(false);") && Has(text, "fight.SetDreamerSleeps(false);"));
            // D6H -> D6 (F-1 QUEUE): a bed's Soak posts G1's 1530, not D6's 1511.
            CHECK(Has(text, "fight.AddCloud(at, Tune::kBedLifeMs, Tune::kBedArmMs, \"bed\", TAG_HM_BED)"));
            CHECK(Has(text, "HoldEntry::Attacks(entry, 0,"));
            CHECK(Has(text, "clock.HeldUntilWithin(Tune::kHoldReleaseMs)"));
            CHECK(Has(text, "fight->PutToSleep(target, \"lull\")"));
            CHECK(Has(text, "fight->RemoveCloud(id, \"wanderer\")"));
            CHECK(Has(text, "BossMechanics::TankExempt::Yes"));
            CHECK(Has(text, "LogSummary(boss, kKey,"));           // rule 156
            CHECK(Has(text, "SetBodyHealth(boss, _baseHealth);"));  // a wipe restores the body
            CHECK(Has(text, "SunkenTempleRework::NoAssist(me);"));   // rule 29
            for (char const* script : { "npc_shade_hm_wyrmkin_rework", "npc_shade_hm_wanderer_rework",
                "npc_shade_hm_scalebane_rework" })
                CHECK(Has(text, std::string("RegisterDungeonReworkCreatureAI(") + script + ","));
        }
        {
            std::string const text = ReadFile(SourceDir() / "go_essence_font_wake.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "struct go_essence_font_wake : public GameObjectAI"));
            CHECK(Has(text, "RegisterDungeonReworkGameObjectAI(go_essence_font_wake, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "void AddSC_go_essence_font_wake_rework()"));
            CHECK(Has(text, "instance->SetGuidData(DATA_SHADE_HM_TOGGLE, player->GetGUID());"));
            CHECK(Has(text, "IsBotPlayer(player)"));                  // rule 160
            CHECK(Has(text, "player->PrepareGossipMenu(me, me->GetGOInfo()->questgiver.gossipID, true);"));
            CHECK(Has(text, "SendGossipMenuFor(player, player->GetGossipTextId(me), me->GetGUID());"));
            CHECK(!Has(text, "SendPreparedGossip"));                  // would send the bare quest list
            CHECK(Has(text, "shade->AI()->Talk(WakeTheDreamer::YELL_HM_WAKE);"));
            CHECK(!Has(text, "LogFont(\"armed\"") && !Has(text, "LogFont(\"use\""));   // the instance's one line
        }
        {
            std::string const text = ReadFile(SourceDir() / "ShadeFight.h");
            CHECK(!text.empty());
            CHECK(Has(text, "class ShadeFight"));
            CHECK(Has(text, "class WakeTheDreamerPackage"));
            CHECK(Has(text, "void RegisterWakeTheDreamer(WakeTheDreamerFactory factory);"));
            CHECK(Has(text, "ShadeFight* FindShadeFight(Map* map);"));
        }
        {
            std::string const text = ReadFile(SourceDir() / "boss_shade_of_eranikus_rework.cpp");
            CHECK(!text.empty());
            CHECK(Has(text, "_package = ShadeRework::CreateWakeTheDreamer(*this);"));
            CHECK(Has(text, "instance->GetData(DATA_SHADE_HM_PULL) != 0"));
            CHECK(Has(text, "SunkenTempleTest::HandleShadeHardMode"));
        }
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestIds();
    TestWaves();
    TestStage2AndBeds();
    TestHolds();
    TestLull();
    TestScalebane();
    TestFont();
    TestBudget();
    TestSource();
    return Report("sunk_wake_the_dreamer_test");
}

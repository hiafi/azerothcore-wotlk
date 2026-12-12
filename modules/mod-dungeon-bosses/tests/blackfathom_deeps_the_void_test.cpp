// Host tests for TheVoidLogic.h, akumai_hard_mode.cpp and go_twilight_reliquary.cpp (D8H, The Void and the Twilight
// Reliquary; handoff section 3.5 D8H, 3.7): the spell slice and the tag block, the instance's arming rules the package
// consumes (ReliquaryOpen, VoidArmAllowed, VoidPull, VoidLootLit, GmVoidAllowed), the hard mode at least heroic on
// every value, Shadow Seep's math and the tenth stack, the Voidspawn ledger (the shield always falls), the Void kit and
// the Seep def D8 runs (and the thrown kit's puddle across the swap, R-1 Q7 A), the Reliquary's refusals and menu,
// the rule 20 sums, the engine facts the Seep aura leans on, and the source rules (NoAssist first in both adds, the
// factory, the bots refused before the write).
#include "../src/BlackfathomDeeps/TheVoidLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace TheVoid;
namespace R = BlackfathomDeepsRework;

namespace
{
    std::uint32_t constexpr kNotStarted = DungeonKit::State::NotStarted;
    std::uint32_t constexpr kInProgress = DungeonKit::State::InProgress;
    std::uint32_t constexpr kDone = DungeonKit::State::Done;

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
        CHECK(kSpellSlice.first == 221480 && kSpellSlice.last == 221539);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1040 && kTagBlock.last == 1049);
        CHECK(R::kDrillTagsAkumai.Contains(kTagBlock.first) && R::kDrillTagsAkumai.Contains(kTagBlock.last));
        CHECK(!Akumai::kTagBlock.Contains(kTagBlock.first) && !kTagBlock.Contains(Akumai::kTagBlock.last));
        CHECK(kSlot == R::SLOT_AKUMAI && kEntry == 4829 && kReliquaryEntry == 301580);
        CHECK(R::kGameObjectsReservation.Contains(kReliquaryEntry));
        CHECK(std::string(kKey) == R::kVoidKey && std::string(kReliquaryKey) == R::kReliquaryKey);
    }

    void TestArming()
    {
        // The Reliquary: heroic, Kelris DONE, Aku'mai neither fighting nor DONE.
        CHECK(R::ReliquaryOpen(true, kDone, kNotStarted));
        CHECK(!R::ReliquaryOpen(false, kDone, kNotStarted));
        CHECK(!R::ReliquaryOpen(true, kNotStarted, kNotStarted));
        CHECK(!R::ReliquaryOpen(true, kInProgress, kNotStarted));
        CHECK(!R::ReliquaryOpen(true, kDone, kInProgress));
        CHECK(!R::ReliquaryOpen(true, kDone, kDone));
        // A use arms, a second use disarms; a repeat of the same value is refused.
        CHECK(R::VoidArmAllowed(true, kDone, kNotStarted, 0, 1));
        CHECK(R::VoidArmAllowed(true, kDone, kNotStarted, 1, 0));
        CHECK(!R::VoidArmAllowed(true, kDone, kNotStarted, 1, 1));
        CHECK(!R::VoidArmAllowed(true, kDone, kNotStarted, 0, 0));
        CHECK(!R::VoidArmAllowed(true, kDone, kInProgress, 0, 1));
        CHECK(!R::VoidArmAllowed(false, kDone, kNotStarted, 0, 1));
        // The pull and the loot bit (set at the pull, never in JustDied).
        CHECK(R::VoidPull(true, 1) && !R::VoidPull(false, 1) && !R::VoidPull(true, 0));
        CHECK(R::VoidLootLit(true, kInProgress) && !R::VoidLootLit(true, kNotStarted) && !R::VoidLootLit(false,
            kInProgress));
        // The GM path: heroic only to arm; never while she fights or once she is DONE.
        CHECK(R::GmVoidAllowed(true, kNotStarted, 1) && R::GmVoidAllowed(false, kNotStarted, 0));
        CHECK(!R::GmVoidAllowed(false, kNotStarted, 1) && !R::GmVoidAllowed(true, kInProgress, 0));
        CHECK(!R::GmVoidAllowed(true, kDone, 1));
    }

    void TestNumbers()
    {
        // The hard mode is at least heroic on every value (memory rule): her health first.
        CHECK(Tune::kHealth == 600000);
        CHECK(Tune::kHealth >= R::Health::kAkumai.heroic);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestAtLeastHeroic()
    {
        Akumai::AkumaiNumbers const heroic = Akumai::NumbersFor(true);
        Akumai::AkumaiNumbers const normal = Akumai::NumbersFor(false);
        CHECK(AtLeastHeroic(heroic));
        CHECK(!AtLeastHeroic(normal));
        Akumai::AkumaiNumbers const raised = RaiseToHeroic(normal);
        CHECK(AtLeastHeroic(raised));
        // Raising never softens a value that is already harder than heroic.
        Akumai::AkumaiNumbers harder = heroic;
        harder.blastEveryMs -= 1000;
        harder.blastPct += 10.f;
        harder.biteEveryMs -= 1000;
        Akumai::AkumaiNumbers const kept = RaiseToHeroic(harder);
        CHECK(kept.blastEveryMs == harder.blastEveryMs && kept.blastPct == harder.blastPct);
        CHECK(kept.biteEveryMs == harder.biteEveryMs);
        // The pools' water is the spec's "equal": 8 washes, never more.
        Akumai::AkumaiNumbers wetter = heroic;
        wetter.poolWashes = heroic.poolWashes + 1;
        CHECK(!AtLeastHeroic(wetter));
        CHECK(RaiseToHeroic(wetter).poolWashes == heroic.poolWashes);
        // Every number of the package against heroic's: health, the Void Globule, the burst.
        CHECK(Tune::kHealth >= R::Health::kAkumai.heroic);
        CHECK(Tune::kVoidGlobuleHealth >= heroic.globuleHealth);
        CHECK(Tune::kVoidspawnRefill == Akumai::Tune::kPoolWashes);
        CHECK(Tune::kSeepWashAt <= Akumai::Tune::kWashAt.heroic);
    }

    void TestSeep()
    {
        CHECK(SeepAuraStacks(0) == 0 && SeepAuraStacks(3) == 3 && SeepAuraStacks(9) == 9 && SeepAuraStacks(15) == 9);
        CHECK(SeepHealthPct(1) == -10 && SeepHealthPct(9) == -90 && SeepHealthPct(12) == -90);
        CHECK(SeepShadowTakenPct(1) == 25 && SeepShadowTakenPct(4) == 100 && SeepShadowTakenPct(10) == 225);
        CHECK(!SeepKills(9) && SeepKills(10) && SeepKills(99));
        // The aura at its cap leaves health; the tenth stack (the ledger's) is the death.
        CHECK(Tune::kSeepAuraCap * Tune::kSeepHealthCutPct < 100);
        CHECK(Tune::kSeepDeathStacks == Tune::kSeepAuraCap + 1);
        CHECK(Tune::kSeepDeathStacks <= Akumai::Tune::kStackCeiling);
        Akumai::StackDef const d = SeepDef();
        CHECK(d.Set() && d.auraSpell == SPELL_SHADOW_SEEP && d.tickSpell == 0);
        CHECK(d.globuleEntry == NPC_VOID_GLOBULE && d.burstSpell == SPELL_VOID_BURST_HIT && d.burstSchool == 5);
        CHECK(d.washAt == Tune::kSeepWashAt && d.tankWashAt == Tune::kSeepTankWashAt && d.washAt == 3);
    }

    void TestKit()
    {
        Akumai::KitSpells const k = VoidKit();
        CHECK(k.stack == Akumai::StackKind::Seep && k.school == 5 && k.puddlesStay);
        CHECK(k.blastBar == SPELL_VOID_BLAST && k.blastHit == SPELL_VOID_BLAST_HIT);
        CHECK(k.blastLook == SPELL_VOID_BLAST_LOOK);
        CHECK(k.biteLook == SPELL_VOID_FANG && k.cloudBar == SPELL_VOID_CLOUD && k.cloudLook == SPELL_VOID_CLOUD_LOOK);
        CHECK(k.spitLob == SPELL_VOID_SPIT_LOB && k.spitHit == SPELL_VOID_SPIT_HIT);
        CHECK(k.puddleHit == SPELL_VOID_PUDDLE_HIT && k.puddleLook == SPELL_VOID_PUDDLE_LOOK);
        CHECK(k.puddleTag == TAG_VOID_PUDDLE && std::string(k.name) == "void");
        // Every kit spell is in the slice and differs from hers.
        Akumai::KitSpells const corrosive;
        for (std::uint32_t id : { k.blastBar, k.blastHit, k.blastLook, k.biteLook, k.cloudBar, k.cloudLook, k.spitLob,
                 k.spitHit, k.puddleHit, k.puddleLook })
            CHECK(kSpellSlice.Contains(id));
        CHECK(corrosive.blastBar != k.blastBar && corrosive.stack == Akumai::StackKind::Corrosion);
        // The Voidspawn ranks above both globule ladders (10..6, 5..1).
        CHECK(Tune::kVoidspawnPriority > 10);
        // R-1 Q7 A (R-1-C m2): a glob thrown before 50% (her kit) lands as its fading Nature puddle after the swap; one
        // thrown after it (the Void kit) stays the fight as Shadow.
        Akumai::PuddleSpec const before = Akumai::PuddleFor(corrosive, 20000);
        CHECK(!before.stays && before.lifeMs == 20000 && before.school == 3 && before.tag == Akumai::TAG_PUDDLE);
        CHECK(before.hit == corrosive.puddleHit && before.hit != k.puddleHit);
        Akumai::PuddleSpec const after = Akumai::PuddleFor(k, 20000);
        CHECK(after.stays && after.lifeMs == 0 && after.school == 5 && after.tag == TAG_VOID_PUDDLE);
        CHECK(after.hit == SPELL_VOID_PUDDLE_HIT && after.look == SPELL_VOID_PUDDLE_LOOK);
        // R-1-C n2: Seep's ledger reaches the death value; the aura shows its cap (9), as SeepAuraStacks.
        CHECK(Akumai::ShownStacks(Tune::kSeepDeathStacks, Tune::kSeepAuraCap)
            == SeepAuraStacks(Tune::kSeepDeathStacks));
    }

    void TestShieldAndLedger()
    {
        CHECK(!ShieldDue(51.f, false) && ShieldDue(50.f, false) && ShieldDue(12.f, false));
        CHECK(!ShieldDue(40.f, true));
        CHECK(Tune::kDarkProtectionPct == -99);     // not an immunity (ruling 57)
        VoidspawnLedger l;
        CHECK(!l.ShieldUp() && l.Standing() == 0 && !l.ShieldFalls());
        l.Rise();
        CHECK(l.ShieldUp() && l.Standing() == Tune::kVoidspawnCount);
        CHECK(l.Fall(0) && !l.Fall(0));             // a pool refills once
        CHECK(!l.Fall(Tune::kVoidspawnCount));      // out of range
        CHECK(!l.ShieldFalls() && l.Standing() == 3);
        CHECK(l.Fall(1) && l.Fall(2) && l.Standing() == 1 && l.ShieldUp());
        CHECK(l.Fall(3) && l.ShieldFalls() && !l.ShieldFalls() && !l.ShieldUp());
        // A failed rise counts as fallen at once: the shield still falls when the rest die (RB-48).
        VoidspawnLedger m;
        m.Rise();
        CHECK(m.Fall(2));
        CHECK(m.Fall(0) && m.Fall(1) && m.Fall(3) && m.ShieldFalls());
        // All four failing: the shield falls in the same tick it rose.
        VoidspawnLedger n;
        n.Rise();
        for (std::size_t i = 0; i < Tune::kVoidspawnCount; ++i)
            n.Fall(i);
        CHECK(n.ShieldFalls());
    }

    void TestReliquary()
    {
        CHECK(RefusalFor(true, true, false, true) == Refusal::Bot);
        CHECK(RefusalFor(true, false, true, false) == Refusal::Bot);   // bots first, whatever else
        CHECK(RefusalFor(false, false, false, true) == Refusal::Dead);
        CHECK(RefusalFor(false, true, true, true) == Refusal::InCombat);
        CHECK(RefusalFor(false, true, false, false) == Refusal::Closed);
        CHECK(RefusalFor(false, true, false, true) == Refusal::None);
        CHECK(std::string(RefusalNotice(Refusal::Bot)).empty());       // no line for a bot
        CHECK(!std::string(RefusalNotice(Refusal::Closed)).empty());
        CHECK(ActionFor(false) == kReliquaryActionArm && ActionFor(true) == kReliquaryActionUndo);
        CHECK(WantedFor(kReliquaryActionArm) == 1 && WantedFor(kReliquaryActionUndo) == 0);
        CHECK(kReliquaryTextOpen != kReliquaryTextArmed && kReliquaryTextOpen == 900125);
        // The wreath: heroic with the flag, until she is DONE.
        CHECK(WreathWanted(true, 1, kNotStarted) && WreathWanted(true, 1, kInProgress));
        CHECK(!WreathWanted(true, 1, kDone) && !WreathWanted(true, 0, kNotStarted) && !WreathWanted(false, 1,
            kNotStarted));
    }

    void TestRule20()
    {
        CHECK(Rule20::kHumanEffectiveDps == 4440 && Rule20::kBotGroupDps == 2220 && Rule20::kBotEffectiveDps == 1776);
        CHECK(Rule20::kVoidspawnTotal == 100000);
        CHECK(Rule20::kHumanBossS == 135 && Rule20::kHumanVoidspawnS == 18);
        CHECK(Rule20::kHumanFightS == 153);
        // The spec's "about 3 min" for a human group (the globules on top).
        CHECK(Rule20::kHumanFightS >= 120 && Rule20::kHumanFightS <= 240);
        CHECK(Rule20::kBotBossS == 337 && Rule20::kBotVoidspawnS == 45);
        // The water covers the unavoidable stacks (the pools refill once each).
        CHECK(Rule20::kWater == 64 && Rule20::kUnavoidableStacks <= Rule20::kWater);
    }

    // The engine facts the Seep aura leans on (core source, read-only): an aura's amount times its stacks, and aura
    // 133 as a percent modifier of maximum health.
    void TestEngineFacts()
    {
        std::filesystem::path const core = SourceDir().parent_path().parent_path().parent_path().parent_path() / "src"
            / "server" / "game" / "Spells" / "Auras" / "SpellAuraEffects.cpp";
        std::string const effects = ReadFile(core);
        CHECK(effects.find("amount *= GetBase()->GetStackAmount();") != std::string::npos);
        std::size_t const handler = effects.find("void AuraEffect::HandleAuraModIncreaseHealthPercent(");
        CHECK(handler != std::string::npos);
        CHECK(effects.find("ApplyStatPctModifier(UNIT_MOD_HEALTH, TOTAL_PCT", handler) != std::string::npos);
    }

    void TestSource()
    {
        std::string const hard = ReadFile(SourceDir() / "akumai_hard_mode.cpp");
        CHECK(hard.find("void AddSC_akumai_hard_mode_rework()") != std::string::npos);
        CHECK(hard.find("BlackfathomDeepsTest::RegisterBoss(TheVoid::kKey") != std::string::npos);
        std::string const reliquary = ReadFile(SourceDir() / "go_twilight_reliquary.cpp");
        CHECK(reliquary.find("RegisterDungeonReworkGameObjectAI(go_twilight_reliquary, "
            "BlackfathomDeepsRework::kInstanceScriptName)") != std::string::npos);
        CHECK(reliquary.find("void AddSC_go_twilight_reliquary_rework()") != std::string::npos);
        // Bots never use the Reliquary (rule 34 as substituted), checked before the write.
        std::size_t const bot = reliquary.find("IsBotPlayer(player)");
        std::size_t const write = reliquary.find("instance->SetData(DATA_VOID_ARMED");
        CHECK(bot != std::string::npos && write != std::string::npos && bot < write);
        CHECK(std::string(R::kReliquaryScriptName) == "go_twilight_reliquary");
        // The confirm box on the option, and the write rechecked at the select.
        CHECK(reliquary.find("TheVoid::kConfirmUndo : TheVoid::kConfirmArm") != std::string::npos);
        std::size_t const select = reliquary.find("bool GossipSelect(");
        CHECK(select != std::string::npos && reliquary.find("Refused(player, instance, \"select\")", select)
            < reliquary.find("instance->SetData(DATA_VOID_ARMED", select));
        // The package: the factory, the Seep def and the heroic values at the pull, the kit at 50%.
        CHECK(hard.find("AkumaiRework::RegisterAkumaiHardMode(") != std::string::npos);
        CHECK(hard.find("fight.SetStackDef(Akumai::StackKind::Seep, SeepDef());") != std::string::npos);
        CHECK(hard.find("numbers = RaiseToHeroic(numbers);") != std::string::npos);
        CHECK(hard.find("fight.SetKit(VoidKit());") != std::string::npos);
        CHECK(hard.find("fight.RefillPool(") != std::string::npos);
        // Both adds: registered, and NoAssist before UpdateVictim (rule 29).
        for (char const* name : { "npc_voidspawn_rework", "npc_void_globule_rework" })
        {
            CHECK(hard.find(std::string("RegisterDungeonReworkCreatureAI(") + name) != std::string::npos);
            std::size_t const at = hard.find(std::string("struct ") + name);
            CHECK(at != std::string::npos);
            std::size_t const update = hard.find("void UpdateAI(", at);
            std::size_t const assist = hard.find("BlackfathomDeepsRework::NoAssist(me);", update);
            std::size_t const victim = hard.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && assist != std::string::npos && victim != std::string::npos
                && assist < victim);
        }
        // The loot bit is the instance's at the pull: never in a JustDied here.
        CHECK(hard.find("SetHardModeLoot") == std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestArming();
    TestNumbers();
    TestAtLeastHeroic();
    TestSeep();
    TestKit();
    TestShieldAndLedger();
    TestReliquary();
    TestRule20();
    TestEngineFacts();
    TestSource();
    return Report("blackfathom_deeps_the_void_test");
}

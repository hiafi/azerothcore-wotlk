// Host tests for MotherOfTheCentaurLogic.h, theradras_hard_mode.cpp and npc_zaetar_bound_spirit.cpp (D9H, the hard
// mode Mother of the Centaur; WP-S0 pre-wired the stub, handoff section 3.2): the spell slice, the tag block and the
// creature slice with the pinned entries, the keys, the health against the heroic, the Khans' schedule and arrivals,
// Blood of the Khans, the War Standard's haste, the Free trigger, the numbers raised on D9's (rule 136), and the source
// rules (the factory and the test table registered, NoAssist before UpdateVictim in every hostile add, the bots refused
// at the Bound Spirit and the ghosts, the instance the only writer of the flag and the only taker of the amulet).
#include "../src/Maraudon/MotherOfTheCentaurLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

using namespace MotherOfTheCentaur;
namespace R = MaraudonRework;
namespace T = Theradras;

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

    bool Near(float a, float b, float eps)
    {
        return std::fabs(a - b) <= eps;
    }

    void TestSliceAndTags()
    {
        CHECK(kSpellSlice.first == 222910 && kSpellSlice.last == 223009);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1380 && kTagBlock.last == 1399);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302100 && kCreatureSlice.last == 302111);
        // The pinned names sit inside the slice.
        for (std::uint32_t id : { std::uint32_t(R::NPC_FIGHT_KHAN_FIRST), std::uint32_t(R::NPC_FIGHT_KHAN_LAST),
            std::uint32_t(R::NPC_WAR_STANDARD), std::uint32_t(R::NPC_ZAETAR_FREED),
            std::uint32_t(R::NPC_ZAETAR_BOUND_SPIRIT), std::uint32_t(R::NPC_SPIRIT_OF_GELK),
            std::uint32_t(R::NPC_SPIRIT_OF_KOLK), std::uint32_t(R::NPC_SPIRIT_OF_MAGRA) })
            CHECK(kCreatureSlice.Contains(id));
        CHECK(R::NPC_FIGHT_KHAN_LAST - R::NPC_FIGHT_KHAN_FIRST + 1 == 5);
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSpells()
    {
        // Contiguous from the slice's first id, in the declaration order theradras_hard_mode.py pins.
        std::uint32_t const ids[] = { SPELL_BLOOD_OF_THE_KHANS, SPELL_MENDING_BAR, SPELL_MENDING_HEAL,
            SPELL_STAMPEDE_BAR, SPELL_STAMPEDE_HIT, SPELL_STAMPEDE_LOOK, SPELL_SWEEP_BAR, SPELL_SWEEP_HIT,
            SPELL_WAR_STANDARD_HASTE, SPELL_VOLLEY_LOOK, SPELL_VOLLEY_HIT, SPELL_ZAETAR_ROOT, SPELL_ZAETAR_HEAL,
            SPELL_BOUND_CALM };
        CHECK(sizeof(ids) / sizeof(ids[0]) == kSpellsUsed);
        for (std::uint32_t i = 0; i < kSpellsUsed; ++i)
        {
            CHECK(ids[i] == kSpellSlice.first + i);
            CHECK(kSpellSlice.Contains(ids[i]));
        }
        CHECK(SPELL_STOCK_MANIFEST_SPIRIT == 21960);
        // Tags: G1's published meanings (row 10) and the bars' ids, all in the block.
        CHECK(TAG_MENDING == 1380 && TAG_STAMPEDE == 1381 && TAG_SWEEP == 1382 && TAG_STANDARD == 1383);
        CHECK(TAG_VOLLEY == 1384 && TAG_KHAN == 1385 && TAG_FREE == 1386);
        std::set<std::uint32_t> const tags{ TAG_MENDING, TAG_STAMPEDE, TAG_SWEEP, TAG_STANDARD, TAG_VOLLEY, TAG_KHAN,
            TAG_FREE, TAG_BAR_MENDING, TAG_BAR_STAMPEDE, TAG_BAR_SWEEP };
        CHECK(tags.size() == 10);
        for (std::uint32_t t : tags)
            CHECK(kTagBlock.Contains(t));
        // Texts: groups 10-19 of 12201 are D9H's.
        CHECK(YELL_MOTHER_START == 10 && EMOTE_KHAN_ARRIVES == 11 && EMOTE_MENDING == 12);
        CHECK(EMOTE_MENDING <= T::kTextGroupHardModeLast);
        CHECK(kYellZaetarFree == 0 && kWhisperBoundArmed == 0);
        // Gossip and npc_text: the first of the shared Q and D9H block.
        CHECK(kBoundSpiritMenu == 5300068 && kGhostMenu == 5300069);
        CHECK(kBoundSpiritText == 900192 && kGhostText == 900193);
    }

    void TestEntryAndKeys()
    {
        CHECK(kSlot == R::SLOT_THERADRAS && kEntry == 12201);
        CHECK(std::string(kKey) == R::kHardModeKey && std::string(kBoundSpiritKey) == R::kBoundSpiritKey);
        CHECK(kBoundSpiritEntry == 302107);
        for (Khan k : kKhanOrder)
        {
            Khan back = Khan::Veng;
            CHECK(KhanOf(KhanEntry(k), back) && back == k);
            CHECK(KhanEntry(k) >= R::NPC_FIGHT_KHAN_FIRST && KhanEntry(k) <= R::NPC_FIGHT_KHAN_LAST);
        }
        Khan none = Khan::Gelk;
        CHECK(!KhanOf(R::NPC_WAR_STANDARD, none) && !KhanOf(R::NPC_KHAN_GELK, none));
        CHECK(std::string(KhanName(Khan::Gelk)) == "gelk" && std::string(KhanName(Khan::Veng)) == "veng");
        // The inside ghosts manifest into the stock Khans (12239-12241's SmartAI targets).
        CHECK(GhostKhanEntry(R::NPC_SPIRIT_OF_GELK) == 13741);
        CHECK(GhostKhanEntry(R::NPC_SPIRIT_OF_KOLK) == 13742);
        CHECK(GhostKhanEntry(R::NPC_SPIRIT_OF_MAGRA) == 13740);
        CHECK(GhostKhanEntry(R::NPC_SPIRIT_OF_VENG) == 0 && GhostKhanEntry(R::NPC_ZAETAR_BOUND_SPIRIT) == 0);
        CHECK(std::string(kKhanScriptName) == "npc_mara_mother_khan_rework");
        CHECK(std::string(kGhostScriptName) == "npc_mara_khan_ghost_rework");
    }

    void TestHealth()
    {
        // The hard mode at least the heroic (mem:feedback_hard-mode-at-least-heroic).
        CHECK(Tune::kHealth == R::Health::kMother && Tune::kHealth >= R::Health::kTheradras.heroic);
        CHECK(Tune::kHealth == 430000);
        CHECK(Tune::kFightKhanHealth == 50000 && Tune::kWarStandardHealth == 15000);
        CHECK(PackageNumbersAtLeastSpec());
    }

    void TestSchedule()
    {
        // S:1767-1770: 10, 40, 70, 100, 130 s on the fight's clock.
        std::uint32_t const at[] = { 10000, 40000, 70000, 100000, 130000 };
        for (std::uint32_t i = 0; i < kKhanCount; ++i)
        {
            CHECK(Tune::kKhanAtMs[i] == at[i]);
            CHECK(!KhanDue(at[i] - 1, i));
            CHECK(KhanDue(at[i], i));
            CHECK(KhanDue(at[i] + 50000, i));       // a late tick still calls him
        }
        CHECK(!KhanDue(0, 0));
        CHECK(!KhanDue(999999, kKhanCount));        // never a sixth
        CHECK(kKhanOrder[0] == Khan::Gelk && kKhanOrder[1] == Khan::Kolk && kKhanOrder[2] == Khan::Magra);
        CHECK(kKhanOrder[3] == Khan::Maraudos && kKhanOrder[4] == Khan::Veng);
        // Arrivals: 28 yd from the Remains (NAVMESH 5.9), facing it, distinct.
        for (std::uint32_t i = 0; i < kKhanCount; ++i)
        {
            R::Point3 const& p = kKhanArrivals[i];
            float const d = std::hypot(p.x - R::kRemains.x, p.y - R::kRemains.y);
            CHECK(Near(d, kKhanArrivalYd, 0.15f));
            float const face = std::atan2(R::kRemains.y - p.y, R::kRemains.x - p.x);
            CHECK(Near(face, p.o, 0.01f));
            CHECK(Near(p.z, R::kRemains.z, 0.01f));
            for (std::uint32_t j = i + 1; j < kKhanCount; ++j)
                CHECK(std::hypot(p.x - kKhanArrivals[j].x, p.y - kKhanArrivals[j].y) > 10.f);
        }
    }

    void TestBloodAndHaste()
    {
        // Her stacks are the living Khans; a Khan's his living brothers.
        CHECK(BloodStacks(0, false) == 0 && BloodStacks(0, true) == 0);
        CHECK(BloodStacks(1, false) == 1 && BloodStacks(1, true) == 0);
        CHECK(BloodStacks(3, false) == 3 && BloodStacks(3, true) == 2);
        CHECK(BloodStacks(5, false) == 5 && BloodStacks(5, true) == 4);
        CHECK(BloodStacks(9, false) == Tune::kBloodCeiling);       // never above the five Khans
        CHECK(Tune::kBloodPct == 20.f);
        // "Five Khans alive: 100% more damage on everything" (S:1796).
        CHECK(Near(float(BloodStacks(5, false)) * Tune::kBloodPct, 100.f, 0.01f));

        // The War Standard: a stack a second while one stands, to the ceiling; gone with the last banner.
        std::uint32_t h = 0;
        for (int s = 0; s < 30; ++s)
            h = HasteStacksAfterTick(h, 1);
        CHECK(h == Tune::kStandardHasteCeiling);
        CHECK(HasteStacksAfterTick(0, 2) == 1 && HasteStacksAfterTick(7, 1) == 8);
        CHECK(HasteStacksAfterTick(12, 0) == 0);
        CHECK(Tune::kStandardHasteCeiling == 20 && Tune::kStandardHastePct == 5.f);
    }

    void TestFreeAndNumbers()
    {
        CHECK(!FreeReady(4, 0));        // Veng has not come
        CHECK(!FreeReady(5, 1));
        CHECK(FreeReady(5, 0));
        CHECK(NextDue(15000, 15000, 15000) == 30000);
        CHECK(NextDue(15000, 40000, 15000) == 55000);       // never in the past

        T::Numbers const heroic = T::NumbersFor(true);
        T::Numbers const bound = MotherNumbers(heroic);
        CHECK(!bound.cracking);                             // the sons hold the chains
        CHECK(bound.pinColumn[0] == 0 && bound.pinColumn[1] == 2 && bound.pinColumn[2] == 2);
        CHECK(bound.stoneskinPct[std::size_t(bound.pinColumn[0])] == 40.f);     // Stoneskin 40% on purpose
        CHECK(bound.dustOuterPct[2] == 8.f && bound.dustInnerYd[2] == 40.f);    // Dust at its third column
        CHECK(bound.gazeCastMs[2] == 1000 && bound.gazePct[2] == 90.f);         // Sight at its third column
        CHECK(T::NumbersAtLeast(bound, heroic));            // rule 136 (Stoneskin excluded by the rule)
        T::Numbers const freed = FreeNumbers(bound);
        CHECK(freed.griefClockMs == 5000 && freed.griefClockMs <= heroic.griefClockMs);
        CHECK(freed.griefCeiling >= heroic.griefCeiling && freed.griefCeiling == 40);
        CHECK(T::NumbersAtLeast(freed, heroic));
        CHECK(freed.unbound);                               // every power goes Unbound together

        // Kolk, Magra, Veng and Zaetar: the spec's numbers (S:1767-1786).
        CHECK(Tune::kMendingEveryMs == 12000 && Tune::kMendingCastMs == 3000 && Tune::kMendingHealPct == 4.f);
        CHECK(Tune::kStampedeEveryMs == 10000 && Tune::kStampedeWidthYd == 6.f && Tune::kStampedePct == 80.f);
        CHECK(Tune::kStampedeCastMs == 2000);
        CHECK(Tune::kSweepEveryMs == 8000 && Tune::kSweepCastMs == 2000 && Tune::kSweepPct == 80.f);
        CHECK(Tune::kStandardEveryMs == 20000);
        CHECK(Tune::kVolleyEveryMs == 8000 && Tune::kVolleyCount == 3 && Tune::kVolleyYd == 8.f);
        CHECK(Tune::kVolleyWarnMs == 2000 && Tune::kVolleyPct == 60.f);
        CHECK(Tune::kZaetarRootMs == 3000 && Tune::kZaetarRootEveryMs == 15000);
        CHECK(Tune::kZaetarHealEveryMs == 3000 && Tune::kZaetarHealPct == 5.f);
    }

    // Rule 29: the add's UpdateAI calls NoAssist before UpdateVictim (the struct's own UpdateAI).
    bool NoAssistFirst(std::string const& text, std::string const& structName)
    {
        std::size_t const at = text.find("struct " + structName);
        if (at == std::string::npos)
            return false;
        std::size_t const update = text.find("void UpdateAI(", at);
        std::size_t const next = text.find("\nstruct ", at + 1);
        if (update == std::string::npos || (next != std::string::npos && update > next))
            return false;
        std::size_t const noAssist = text.find("MaraudonRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        return noAssist != std::string::npos && (next == std::string::npos || noAssist < next)
            && (victim == std::string::npos || noAssist < victim);
    }

    void TestSource()
    {
        std::string const hard = ReadFile(SourceDir() / "theradras_hard_mode.cpp");
        CHECK(!hard.empty());
        CHECK(Has(hard, "void AddSC_theradras_hard_mode_rework()"));
        CHECK(Has(hard, "MaraudonTest::RegisterBoss(MotherOfTheCentaur::kKey, TestCommands())"));
        CHECK(!Has(hard, "struct boss_"));      // D9H runs inside Theradras's AI (TheradrasFight.h)
        CHECK(Has(hard, "TheradrasRework::RegisterMotherOfTheCentaur("));
        for (char const* name : { kKhanScriptName, kStandardScriptName, kZaetarFreedScriptName, kGhostScriptName })
        {
            CHECK(Has(hard, std::string("RegisterDungeonReworkCreatureAI(") + name
                + ", MaraudonRework::kInstanceScriptName);"));
            CHECK(Has(hard, std::string("struct ") + name + " : public ScriptedAI"));
        }
        CHECK(NoAssistFirst(hard, kKhanScriptName));
        CHECK(NoAssistFirst(hard, kStandardScriptName));
        CHECK(NoAssistFirst(hard, kGhostScriptName));
        // Her body, the numbers raised, the Free order (the clock before the breaks), the book republished.
        CHECK(Has(hard, "SetBodyHealth(boss, Tune::kHealth);"));
        CHECK(Has(hard, "fight.Numbers() = MotherNumbers(fight.Numbers());"));
        std::size_t const freeNumbers = hard.find("fight.Numbers() = FreeNumbers(fight.Numbers());");
        std::size_t const shatter = hard.find("fight.ShatterAll(\"free\");");
        CHECK(freeNumbers != std::string::npos && shatter != std::string::npos && freeNumbers < shatter);
        CHECK(Has(hard, "_order.Publish(boss, true);"));
        CHECK(Has(hard, "SetBodyHealth(boss, _baseHealth);"));      // a wipe restores her body
        CHECK(Has(hard, "d.interrupts.emplace_back(KhanEntry(Khan::Gelk), SPELL_MENDING_BAR"));
        CHECK(Has(hard, ".kickable = true"));       // Mending is the fight's kick
        // Rule 138: the ghosts refuse bots (the amulet and the manifest).
        CHECK(Has(hard, "IsBotPlayer(player)"));
        CHECK(Has(hard, "GhostKhanEntry(_ghostEntry)"));
        // R-1-B m1: a respawned ghost (JustRespawned calls Reset; Respawn keeps the AI) is a ghost again.
        {
            std::size_t const ghost = hard.find("struct npc_mara_khan_ghost_rework");
            std::size_t const reset = hard.find("void Reset() override", ghost);
            std::size_t const clear = hard.find("if (me->GetEntry() == _ghostEntry)\n            _manifested = false;",
                reset);
            std::size_t const passive = hard.find("me->SetReactState(REACT_PASSIVE);", reset);
            CHECK(ghost != std::string::npos && reset != std::string::npos);
            CHECK(clear != std::string::npos && passive != std::string::npos && clear < passive);
            CHECK(clear < hard.find("void sGossipHello", reset));
        }
        // The instance owns the flag, the loot bit and the amulet (rules 98, 127; section 7 #15 A).
        CHECK(!Has(hard, "SetData(DATA_HARD_MODE") && !Has(hard, "SetGuidData(DATA_HARD_MODE"));
        CHECK(!Has(hard, "DestroyItemCount(") && !Has(hard, "SetHardModeLoot"));

        std::string const bound = ReadFile(SourceDir() / "npc_zaetar_bound_spirit.cpp");
        CHECK(!bound.empty());
        CHECK(Has(bound, "RegisterDungeonReworkCreatureAI(npc_zaetar_bound_spirit, "
            "MaraudonRework::kInstanceScriptName)"));
        CHECK(Has(bound, "void AddSC_npc_zaetar_bound_spirit_rework()"));
        CHECK(Has(bound, "MaraudonTest::RegisterBoss(MotherOfTheCentaur::kBoundSpiritKey, TestCommands())"));
        // Rule 34: bots never arm; the instance is the only writer of the flag (rule 98).
        CHECK(Has(bound, "IsBotPlayer(player)"));
        CHECK(Has(bound, "instance->SetGuidData(DATA_HARD_MODE_ARM, player->GetGUID());"));
        CHECK(!Has(bound, "SetData(DATA_HARD_MODE_ARMED") && !Has(bound, "SetData(DATA_GM_HARD_MODE"));
        CHECK(!Has(bound, "DestroyItemCount("));    // the amulet is taken by the instance at the kill
        // D9H: the calm (section 7 #25 A), its own greeting, the whisper only on a fresh arming.
        CHECK(Has(bound, "MotherOfTheCentaur::SPELL_BOUND_CALM"));
        CHECK(Has(bound, "SendGossipMenuFor(player, MotherOfTheCentaur::kBoundSpiritText, me->GetGUID());"));
        CHECK(Has(bound, "armed && !wasArmed ? WhisperAll() : 0"));
    }
}

int main()
{
    TestSliceAndTags();
    TestSpells();
    TestEntryAndKeys();
    TestHealth();
    TestSchedule();
    TestBloodAndHaste();
    TestFreeAndNumbers();
    TestSource();
    return Report("mara_mother_of_the_centaur_test");
}

// Host tests for KelrisLogic.h and boss_kelris_rework.cpp (D6, Twilight Lord Kelris; the stub WP-S0 pre-wired, handoff
// section 3.2): the spell slice and the tag block, the slot, the key and the script, the normal health against the
// HealthModifier, and the stub's source rules (NoAssist before UpdateVictim, the arena guard, the registration).
// D6's own: the cadence (NextDue, DreamsBy), the nightmare counts and their ceiling, the drift geometry, the wake
// outcomes, the heroic seats, the rule 20 numbers, the reused Wailing Caverns kit ids (read from FangLordDream.h) and
// the engine half's source rules (the bar latch, the evade hold, the boss data, the adds' registration).
#include "../src/BlackfathomDeeps/KelrisLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Kelris;
namespace R = BlackfathomDeepsRework;

namespace
{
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
        CHECK(kSpellSlice.first == 221300 && kSpellSlice.last == 221359);
        CHECK(kSpellSlice.Size() == 60);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1000 && kTagBlock.last == 1009);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(R::kDrillTagsKelris.Contains(kTagBlock.first) && R::kDrillTagsKelris.Contains(kTagBlock.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestSlotKeyScript()
    {
        CHECK(kSlot == R::SLOT_KELRIS && kSlot == 6);
        CHECK(kEntry == 4832);
        CHECK(std::string(kKey) == R::kBossKeys[kSlot]);
        CHECK(std::string(R::kBossScriptNames[kSlot]) == "boss_kelris_rework");
        CHECK(std::string(R::kBossFiles[kSlot]) == "boss_kelris_rework.cpp");
    }

    void TestHealth()
    {
        // Built health = ceil(basehp0 x HealthModifier): within 5 of the section 3.6 normal number.
        double const built = std::ceil(double(R::kBaseHealthPaladin24) * double(R::HealthModifier::kKelris) - 1e-6);
        CHECK(built >= double(R::Health::kKelris.normal));
        CHECK(built <= double(R::Health::kKelris.normal) + 5.0);
    }

    void TestIds()
    {
        CHECK(SPELL_THE_DREAM == 221300 && SPELL_WAKING_LIGHT_LOOK == 221305);
        CHECK(kSpellSlice.first + kSpellsUsed - 1 == SPELL_WAKING_LIGHT_LOOK);
        CHECK(NPC_WAKING_LIGHT == 301943 && NPC_NIGHTMARE == 301944 && NPC_WAKING_NIGHTMARE == 301945
            && NPC_WAKING_LIGHT_TWIN == 301946);
        CHECK(R::kCreaturesKelris.Contains(NPC_NIGHTMARE) && R::kCreaturesKelris.Contains(NPC_WAKING_NIGHTMARE));
        // G1's row 8 tags (BM MechanicDrill.h kBfdTagKe*): 1000-1005; 1006 is the live timeout's own.
        CHECK(TAG_DREAM == 1000 && TAG_LIGHT == 1001 && TAG_NIGHTMARE == 1002 && TAG_WAKING == 1003
            && TAG_MIND_BLAST == 1004 && TAG_SEAT == 1005 && TAG_TIMEOUT == 1006);
        CHECK(TEXT_AGGRO == 0 && TEXT_SLEEP == 1 && TEXT_DEATH == 2 && TEXT_DREAM == 3 && LIGHT_TEXT_MARK == 0);
    }

    // The reused dream kit: the ids here match Wailing Caverns' FangLordDream.h.
    void TestKitIds()
    {
        std::string const text = ReadFile(SourceDir().parent_path() / "WailingCaverns" / "FangLordDream.h");
        CHECK(!text.empty());
        CHECK(text.find("SPELL_DREAMING              = " + std::to_string(kKitDreaming)) != std::string::npos);
        CHECK(text.find("SPELL_DREAM_OVERLAY_GREEN   = " + std::to_string(kKitDreamOverlay)) != std::string::npos);
        CHECK(text.find("SPELL_DREAM_WAKE            = " + std::to_string(kKitDreamWake)) != std::string::npos);
    }

    void TestTune()
    {
        CHECK(Tune::kDreamFirstMs == 12000 && Tune::kDreamEveryMs == 20000 && Tune::kDreamCastMs == 1500);
        CHECK(Tune::kDreamLimitMs == 12000);
        CHECK(Tune::kDreamers.normal == 1 && Tune::kDreamers.heroic == 2);
        CHECK(Tune::kLightMinYd == 25.f && Tune::kLightMaxYd == 30.f && Tune::kLightReachYd == 3.f);
        CHECK(Tune::kLucidMs == 10000 && Tune::kLucidPct == 30);
        CHECK(Tune::kTimeoutPct.normal == 40.f && Tune::kTimeoutPct.heroic == 80.f);
        CHECK(Tune::kNightmares.normal == 4 && Tune::kNightmares.heroic == 6 && Tune::kHeroicNightmareStep == 2);
        CHECK(Tune::kNightmareRadiusYd == 4.f);
        CHECK(Tune::kWakingHealth.normal == 800 && Tune::kWakingHealth.heroic == 7500);
        CHECK(Tune::kMindBlastCastMs == 2000);
        CHECK(Tune::kMindBlastEveryMs.normal == 8000 && Tune::kMindBlastEveryMs.heroic == 10000);
        CHECK(Tune::kMindBlastPct.normal == 30.f && Tune::kMindBlastPct.heroic == 50.f);
        CHECK(Tune::kMindBlastKickPriority.normal == 2 && Tune::kMindBlastKickPriority.heroic == 3);
        CHECK(Tune::kWakingPriority == 3);
        // Rule 7: every bar at least the warning floor.
        CHECK(Tune::kDreamCastMs >= Tune::kWarnFloorMs && Tune::kMindBlastCastMs >= Tune::kWarnFloorMs);
    }

    void TestCadence()
    {
        CHECK(NextDue(12000, 12000, 20000) == 32000);
        CHECK(NextDue(12000, 40000, 20000) == 50000);      // late: never starved (now + period / 2)
        CHECK(DreamsBy(0) == 0 && DreamsBy(11999) == 0 && DreamsBy(12000) == 1);
        CHECK(DreamsBy(31999) == 1 && DreamsBy(32000) == 2);
        CHECK(DreamsBy(191000) == 9);
        CHECK(Dreamers(false) == 1 && Dreamers(true) == 2);
    }

    void TestNightmares()
    {
        for (std::uint32_t cast = 0; cast < 20; ++cast)
            CHECK(NightmaresPerDreamer(false, cast) == 4);
        CHECK(NightmaresPerDreamer(true, 0) == 6);
        CHECK(NightmaresPerDreamer(true, 1) == 8);
        CHECK(NightmaresPerDreamer(true, 2) == 10);
        CHECK(NightmaresPerDreamer(true, 3) == 12);
        CHECK(NightmaresPerDreamer(true, 9) == 24);
        CHECK(NightmaresPerDreamer(true, 50) == Tune::kNightmareCeiling);
        CHECK(NightmaresPerDreamer(true, 0xFFFFFFFFu) == Tune::kNightmareCeiling);     // no overflow
        CHECK(!NightmaresAtCeiling(false, 50));
        CHECK(!NightmaresAtCeiling(true, 8) && NightmaresAtCeiling(true, 9));
    }

    void TestDrifts()
    {
        CHECK(NightmareDrifts(Vec2{ 0.f, 0.f }, Vec2{ 30.f, 0.f }, 0, 8.f).empty());
        std::vector<Drift> const d = NightmareDrifts(Vec2{ 0.f, 0.f }, Vec2{ 30.f, 0.f }, 4, 8.f);
        CHECK(d.size() == 4);
        for (std::size_t i = 0; i < d.size(); ++i)
        {
            float const along = 30.f * float(i + 1) / 5.f;
            CHECK(std::fabs(d[i].along - along) < 1e-3f);
            // Across the way (north-south here), 8 yd to each side of it.
            CHECK(std::fabs(d[i].a.x - along) < 1e-3f && std::fabs(d[i].b.x - along) < 1e-3f);
            CHECK(std::fabs(std::fabs(d[i].a.y - d[i].b.y) - 16.f) < 1e-3f);
            CHECK(std::fabs(d[i].a.y + d[i].b.y) < 1e-3f);
            // The start lies on the segment.
            CHECK(std::fabs(d[i].start.x - along) < 1e-3f && std::fabs(d[i].start.y) <= 8.f + 1e-3f);
            if (i)
                CHECK(d[i].towardB != d[i - 1].towardB);
        }
        // A way shorter than 1 yd runs north (no division by zero).
        std::vector<Drift> const tiny = NightmareDrifts(Vec2{ 5.f, 5.f }, Vec2{ 5.f, 5.f }, 2, 8.f);
        CHECK(tiny.size() == 2);
        for (Drift const& t : tiny)
            CHECK(std::isfinite(t.a.x) && std::isfinite(t.a.y) && std::isfinite(t.b.x) && std::isfinite(t.b.y));
        // The ceiling's count still fits.
        CHECK(NightmareDrifts(Vec2{ 0.f, 0.f }, Vec2{ 0.f, 28.f }, Tune::kNightmareCeiling, 8.f).size()
            == Tune::kNightmareCeiling);
    }

    void TestOutcomes()
    {
        using DungeonKit::DreamWake;
        CHECK(OutcomeOf(DreamWake::Job) == WakeOutcome::Lucid);
        CHECK(OutcomeOf(DreamWake::Door) == WakeOutcome::Lucid);
        CHECK(OutcomeOf(DreamWake::Timer) == WakeOutcome::Timeout);
        CHECK(OutcomeOf(DreamWake::Died) == WakeOutcome::None);
        CHECK(OutcomeOf(DreamWake::Evade) == WakeOutcome::None);
        CHECK(OutcomeOf(DreamWake::Reset) == WakeOutcome::None);
        CHECK(OutcomeOf(DreamWake::OwnerDied) == WakeOutcome::None);
        CHECK(OutcomeOf(DreamWake::Left) == WakeOutcome::None);
    }

    void TestSeats()
    {
        DungeonKit::PortalRules const rules = SeatRules();
        CHECK(rules.excludeTank && rules.excludeVictim && !rules.excludeOnlyHealer);

        using Seats = std::array<std::uint64_t, Tune::kSlots>;
        using Need = std::array<bool, Tune::kSlots>;
        // Both lights empty: the first two of the order.
        Seats s = AssignSeats(Seats{ 0, 0 }, Need{ true, true }, { 7, 8, 9 });
        CHECK(s[0] == 7 && s[1] == 8);
        // A held seat is kept while its bot is still in the order; the other takes the next free one.
        s = AssignSeats(Seats{ 8, 0 }, Need{ true, true }, { 7, 8, 9 });
        CHECK(s[0] == 8 && s[1] == 7);
        // A lost bot (no longer in the order) is replaced.
        s = AssignSeats(Seats{ 5, 7 }, Need{ true, true }, { 7, 9 });
        CHECK(s[0] == 9 && s[1] == 7);
        // A light that needs no seat gets none, and frees its bot.
        s = AssignSeats(Seats{ 7, 8 }, Need{ false, true }, { 7, 8 });
        CHECK(s[0] == 0 && s[1] == 8);
        // Fewer bots than lights: the rest stay empty.
        s = AssignSeats(Seats{ 0, 0 }, Need{ true, true }, { 4 });
        CHECK(s[0] == 4 && s[1] == 0);
        s = AssignSeats(Seats{ 0, 0 }, Need{ true, true }, {});
        CHECK(s[0] == 0 && s[1] == 0);

        // The kit's order with this fight's rules: ranged first, never the tank or his victim, the healer last
        // (even the only one).
        std::vector<DungeonKit::PortalCandidate> all;
        DungeonKit::PortalCandidate c;
        c.guid = 1;
        c.role = DungeonKit::PortalRole::Tank;
        all.push_back(c);
        c.guid = 2;
        c.role = DungeonKit::PortalRole::Healer;
        all.push_back(c);
        c.guid = 3;
        c.role = DungeonKit::PortalRole::Melee;
        all.push_back(c);
        c.guid = 4;
        c.role = DungeonKit::PortalRole::Ranged;
        all.push_back(c);
        c.guid = 5;
        c.victim = true;
        all.push_back(c);
        c.guid = 6;
        c.victim = false;
        c.dreaming = true;
        all.push_back(c);
        std::vector<std::uint64_t> const order = DungeonKit::PortalBotOrder(all, rules, 8);
        CHECK(!order.empty() && order.front() == 4);
        CHECK(std::find(order.begin(), order.end(), 1) == order.end());
        CHECK(std::find(order.begin(), order.end(), 5) == order.end());
        CHECK(std::find(order.begin(), order.end(), 6) == order.end());
        CHECK(!order.empty() && order.back() == 2);
    }

    void TestRule20()
    {
        CHECK(Rule20::kEffectiveGroupDps == 1776);
        CHECK(R::Health::kKelris.heroic == 340000);
        CHECK(Rule20::kHeroicKillMs / 1000 == 191);
        CHECK(Rule20::kHeroicDreams == 9);
        CHECK(Rule20::kHeroicLastNightmares == 22);
        CHECK(Rule20::kHeroicLastNightmares <= Tune::kNightmareCeiling);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_kelris_rework.cpp");
        CHECK(!text.empty());
        // The boss's own UpdateAI (the kit units' AIs stand before his struct).
        std::size_t const boss = text.find("\nstruct boss_kelris_rework");
        CHECK(boss != std::string::npos);
        std::size_t const update = text.find("void UpdateAI(", boss);
        std::size_t const noAssist = text.find("BlackfathomDeepsRework::NoAssist(me);", update);
        std::size_t const victim = text.find("UpdateVictim()", update);
        CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
        CHECK(noAssist < victim);
        CHECK(text.find("RegisterDungeonReworkCreatureAI(boss_kelris_rework, "
            "BlackfathomDeepsRework::kInstanceScriptName)")
            != std::string::npos);
        CHECK(text.find("BlackfathomDeepsTest::RegisterBoss(kKey") != std::string::npos);
        CHECK(text.find("_arena(ArenaFor(SLOT_KELRIS), LeashOptions(kKey))") != std::string::npos);
        CHECK(text.find("OnBossPull(me, kKey") != std::string::npos);
        CHECK(text.find("void AddSC_boss_kelris_rework()") != std::string::npos);
        // D6's engine half.
        std::size_t const check = text.find("_bars.Check(me)", update);
        CHECK(check != std::string::npos && check < victim);
        CHECK(text.find("_bars.OnSpellCast(me, spell)") != std::string::npos);
        CHECK(text.find("_bars.OnSpellFailed(me, spell)") != std::string::npos);
        CHECK(text.find(".kickable = false") != std::string::npos);    // the Dream must land
        std::size_t const evade = text.find("void EnterEvadeMode(");
        std::size_t const hold = text.find("_dream.HoldsEvade(me, why)", evade);
        std::size_t const cleanup = text.find("Cleanup(DreamWake::Evade)", evade);
        CHECK(evade != std::string::npos && hold != std::string::npos && cleanup != std::string::npos);
        CHECK(hold < cleanup);
        CHECK(text.find("_dream.Holding(me)") != std::string::npos);
        CHECK(text.find("_dream.ReleaseAll(me, why)") != std::string::npos);
        CHECK(text.find("d.targets.emplace_back(uint32(NPC_WAKING_NIGHTMARE), Tune::kWakingPriority)")
            != std::string::npos);
        CHECK(text.find("d.interrupts.emplace_back(uint32(NPC_KELRIS), uint32(SPELL_MIND_BLAST)") != std::string::npos);
        CHECK(text.find("Mechanic::Describe(me, std::move(d))") != std::string::npos);
        CHECK(text.find("DungeonKit::AddSC_dungeon_kit_dream();") != std::string::npos);
        CHECK(text.find("DungeonKit::DreamTouchSpec(") != std::string::npos);
        CHECK(text.find("DungeonKit::WakeAsAdd(") != std::string::npos);
        CHECK(text.find("spec.creatureEntry = NPC_WAKING_LIGHT_TWIN") != std::string::npos);
        CHECK(text.find("Talk(TEXT_DREAM, dreamer)") != std::string::npos);
        CHECK(text.find("Talk(TEXT_SLEEP)") != std::string::npos);
        CHECK(text.find("DungeonKit::ApplySide(ref, DungeonKit::DreamSide::Dream, kKitDreaming)") != std::string::npos);
        // Never an empty carrier set on a seat (an empty one is everyone).
        CHECK(text.find("never an empty carrier set") != std::string::npos);
        for (char const* script : { "npc_bfd_kelris_light_rework", "npc_bfd_kelris_nightmare_rework",
            "npc_bfd_waking_nightmare_rework" })
        {
            CHECK(text.find(std::string("RegisterDungeonReworkCreatureAI(") + script + ", "
                "BlackfathomDeepsRework::kInstanceScriptName)") != std::string::npos);
            // Every add's UpdateAI calls NoAssist (rule 29).
            std::size_t const at = text.find(std::string("struct ") + script);
            CHECK(at != std::string::npos);
            std::size_t const upd = text.find("void UpdateAI(", at);
            std::size_t const call = text.find("BlackfathomDeepsRework::NoAssist(me);", upd);
            std::size_t const next = text.find("\nstruct ", at + 1);
            CHECK(upd != std::string::npos && call != std::string::npos && call < next);
        }
        // BossAI's summon list is never used (no kit unit zoned into the fight).
        CHECK(text.find("BossAI::JustSummoned") == std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestSlotKeyScript();
    TestHealth();
    TestIds();
    TestKitIds();
    TestTune();
    TestCadence();
    TestNightmares();
    TestDrifts();
    TestOutcomes();
    TestSeats();
    TestRule20();
    TestSource();
    return Report("blackfathom_deeps_kelris_test");
}

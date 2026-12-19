// Host tests for WeaverLogic.h and boss_weaver_rework.cpp (D2, Weaver; the stub WP-S0 pre-wired, handoff section 3.2):
// the spell slice, the tag block and the creature slice, the entry and the key, the health, and the stub's source rules
// (NoAssist before UpdateVictim, the arena guard, the registration); D2's pure rules and the engine's wiring.
#include "../src/SunkenTemple/WeaverLogic.h"
#include "check.h"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace Weaver;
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
        CHECK(kSpellSlice.first == 223680 && kSpellSlice.last == 223759);
        CHECK(R::kSpellsReservation.Contains(kSpellSlice.first) && R::kSpellsReservation.Contains(kSpellSlice.last));
        CHECK(kSpellsUsed <= kSpellSlice.Size());
        CHECK(kTagBlock.first == 1430 && kTagBlock.last == 1449);
        CHECK(R::kDrillTagBlock.Contains(kTagBlock.first) && R::kDrillTagBlock.Contains(kTagBlock.last));
        CHECK(kCreatureSlice.first == 302130 && kCreatureSlice.last == 302134);
        CHECK(R::kCreaturesReservation.Contains(kCreatureSlice.first)
            && R::kCreaturesReservation.Contains(kCreatureSlice.last));
        CHECK(Tune::kWarnFloorMs >= 1500);
    }

    void TestEntryAndKey()
    {
        CHECK(kSlot == R::SLOT_WEAVER && kSlot == 2);
        CHECK(kEntry == 5720);
        CHECK(std::string(kKey) == R::kKeyWeaver);
    }

    void TestHealth()
    {
        CHECK(Tune::kHealth.normal == R::Health::kWeaver.normal);
        CHECK(Tune::kHealth.heroic > Tune::kHealth.normal);
    }

    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_weaver_rework.cpp");
        CHECK(!text.empty());
        {
            std::size_t const update = text.find("void UpdateAI(", text.find("struct boss_weaver_rework : public"));
            std::size_t const noAssist = text.find("SunkenTempleRework::NoAssist(me);", update);
            std::size_t const victim = text.find("UpdateVictim()", update);
            CHECK(update != std::string::npos && noAssist != std::string::npos && victim != std::string::npos);
            CHECK(noAssist < victim);
            CHECK(Has(text, "RegisterDungeonReworkCreatureAI(boss_weaver_rework, "
                "SunkenTempleRework::kInstanceScriptName)"));
            CHECK(Has(text, "BossAI(creature, SLOT_WEAVER)"));
        }
        CHECK(Has(text, "SunkenTempleTest::RegisterBoss(kKey, TestCommands())"));
        CHECK(Has(text, "OnBossPull(me, kKey"));
        CHECK(Has(text, "void AddSC_boss_weaver_rework()"));
    }

    // The rotation: Spit, Lance, Buffet from the pull; heroic's second pair takes the next spell (never the same).
    void TestRotation()
    {
        CHECK(CastFor(0) == Cast::Spit && CastFor(1) == Cast::Lance && CastFor(2) == Cast::Buffet);
        CHECK(CastFor(3) == Cast::Spit);
        for (std::uint32_t i = 0; i < 9; ++i)
            CHECK(CastFor(i, 0) != CastFor(i, 1));
        CHECK(CastFor(0, 1) == Cast::Lance && CastFor(2, 1) == Cast::Spit);
        CHECK(BarFor(Cast::Spit, Cast::Lance, true) == Cast::Lance);
        CHECK(BarFor(Cast::Buffet, Cast::Spit, true) == Cast::Buffet);
        CHECK(BarFor(Cast::Spit, Cast::Lance, false) == Cast::Spit);
        CHECK(CastMs(Cast::Spit) == 2000 && CastMs(Cast::Lance) == 3000 && CastMs(Cast::Buffet) == 2000);
        CHECK(EchoWarnMs(Cast::Lance) == 5000 && EchoWarnMs(Cast::Spit) == 4000);
        for (Cast c : { Cast::Spit, Cast::Lance, Cast::Buffet })
            CHECK(CastMs(c) >= Tune::kWarnFloorMs);     // rule 7
    }

    // A thread: 15 s, casts at 3 and 9 s, the debuff outlives it; the last cast's echo lands inside it.
    void TestThread()
    {
        CHECK(!CastDue(2999, 0) && CastDue(3000, 0));
        CHECK(!CastDue(8999, 1) && CastDue(9000, 1));
        CHECK(!CastDue(14000, 2));
        CHECK(Tune::kBoundAuraMs > Tune::kThreadMs);
        CHECK(Tune::kSecondCastMs + EchoWarnMs(Cast::Lance) < Tune::kThreadMs);
        CHECK(PairsFor(0, false) == 0 && PairsFor(1, true) == 0);
        CHECK(PairsFor(2, false) == 1 && PairsFor(5, false) == 1);
        CHECK(PairsFor(3, true) == 1 && PairsFor(4, true) == 2 && PairsFor(5, true) == 2);
    }

    // Ruling 19's numbers: 25% each done right, 150% for a helper who shares both, five stacked 10% then 60%.
    void TestLance()
    {
        auto near = [](float a, float b) { return a > b - 0.01f && a < b + 0.01f; };
        CHECK(near(LanceSharePct(2, false, false), 25.f));
        CHECK(near(LanceSharePct(2, false, true), 150.f));
        CHECK(near(LanceSharePct(5, true, false), 10.f));
        CHECK(near(LanceSharePct(5, true, true), 60.f));
        CHECK(near(LanceSharePct(1, false, false), 50.f) && near(LanceSharePct(1, true, false), 75.f));
        CHECK(near(LanceSharePct(0, false, false), 50.f));

        std::vector<std::uint64_t> const fight{ 1, 2, 3, 4, 5 };
        LanceCarriers const n = LanceCarriersFor(fight, 1, 2, {}, 0, false);
        CHECK((n.first == std::vector<std::uint64_t>{ 3, 4, 5 }) && n.echo == n.first);
        LanceCarriers const h = LanceCarriersFor(fight, 1, 2, { 3, 4 }, 5, true);
        CHECK((h.first == std::vector<std::uint64_t>{ 5 }) && (h.echo == std::vector<std::uint64_t>{ 3, 4 }));
        LanceCarriers const noFree = LanceCarriersFor({ 1, 2, 3, 4 }, 1, 2, { 3, 4 }, 0, true);
        CHECK(noFree.first == noFree.echo && noFree.echo.size() == 2);
        LanceCarriers const gone = LanceCarriersFor({ 1, 2, 3 }, 1, 2, { 3, 4 }, 5, true);
        CHECK((gone.first == std::vector<std::uint64_t>{ 3 }) && (gone.echo == std::vector<std::uint64_t>{ 3 }));
        LanceCarriers const heroicOnePair = LanceCarriersFor({ 1, 2, 3 }, 1, 2, {}, 0, true);
        CHECK((heroicOnePair.first == std::vector<std::uint64_t>{ 3 }));
    }

    // Rule 153: heroic at least normal on every value; the pools' heroic life is the fight, with a ceiling.
    void TestHeroicFloors()
    {
        CHECK(Tune::kSpitPct.heroic >= Tune::kSpitPct.normal);
        CHECK(Tune::kBuffetPct.heroic >= Tune::kBuffetPct.normal);
        CHECK(Tune::kLanceAlonePct.heroic >= Tune::kLanceAlonePct.normal);
        CHECK(PoolLifeMs(false) == 45000 && PoolLifeMs(true) == 0);
        CHECK(!PoolOverCeiling(40) && PoolOverCeiling(41));
    }

    void TestThrow()
    {
        CHECK(ThrowYd(30.f) == 15.f && ThrowYd(15.f) == 15.f);
        CHECK(ThrowYd(10.f) == 9.f);
        CHECK(ThrowYd(2.5f) == 0.f && ThrowYd(0.f) == 0.f);
    }

    void TestTexts()
    {
        CHECK(BindEmote({}).empty());
        CHECK(BindEmote({ { "Ann", "Bo" } }) == "%s binds the fates of Ann and Bo.");
        CHECK(BindEmote({ { "Ann", "Bo" }, { "Cy", "Di" } }) == "%s binds the fates of Ann and Bo, and of Cy and Di.");
        Counters c;
        c.threads = 3;
        c.barsLost = 1;
        std::string const line = SummaryLine(c);
        CHECK(Has(line, "threads=3 ") && Has(line, "bars_lost=1") && Has(line, "lanced_twice=0"));
    }

    // The ids and tags match G1's table and the slices.
    void TestIds()
    {
        CHECK(SPELL_BOUND_FATES == kSpellSlice.first);
        CHECK(SPELL_BUFFET_SPLASH == kSpellSlice.first + kSpellsUsed - 1);
        CHECK(NPC_ACID_POOL == kCreatureSlice.first && NPC_FATE_STALKER == kCreatureSlice.first + 1);
        CHECK(TAG_SPIT == 1430 && TAG_SPIT_POOL == 1431 && TAG_LANCE == 1432 && TAG_BUFFET == 1433);
        CHECK(TAG_LANCE_CROSSED == 1434 && TAG_BOUND == 1435 && TAG_LANCED == 1436);
        for (std::uint32_t t : { TAG_BAR_SPIT, TAG_BAR_LANCE, TAG_BAR_BUFFET })
            CHECK(kTagBlock.Contains(t));
    }

    // The engine's wiring: the summary, the bars, one pool set, the Lance's helper rules, the throw.
    void TestEngineSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_weaver_rework.cpp");
        for (char const* pin : { "LogSummary(me, kKey", "DungeonKit::BarLatch _bars", "Mechanic::ZoneSet(me",
            "Mechanic::ZoneSetAdd(", "Mechanic::ZoneSetRemove(", ".OneClaimPerBot()", ".KeepOutIneligible()",
            ".ClaimWindow(", "ThrowFrom(hit", ".Weakened()", ".Within(_bounds)", "excludeAuras = { SPELL_LANCED }",
            "_bars.Check(me)", "Talk(EMOTE_WV_LANCE)", "Mechanic::Cancel(me, h)" })
            CHECK(Has(text, pin));
        // RB-64: the throw runs from UpdateAI, never inside OnHit.
        std::size_t const onHit = text.find(".OnHit(");
        CHECK(onHit != std::string::npos);
        std::size_t const onHitEnd = text.find("});", onHit);
        CHECK(text.substr(onHit, onHitEnd - onHit).find("ThrowFrom") == std::string::npos);
        // One ZoneSet for every pool (rule 154).
        std::size_t const first = text.find("Mechanic::ZoneSet(me");
        CHECK(text.find("Mechanic::ZoneSet(me", first + 1) == std::string::npos);
    }
}

int main()
{
    TestSliceAndTags();
    TestEntryAndKey();
    TestHealth();
    TestSource();
    TestRotation();
    TestThread();
    TestLance();
    TestHeroicFloors();
    TestThrow();
    TestTexts();
    TestIds();
    TestEngineSource();
    return Report("sunk_weaver_test");
}

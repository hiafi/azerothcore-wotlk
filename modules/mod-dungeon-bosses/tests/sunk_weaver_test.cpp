// Host tests for WeaverLogic.h and boss_weaver_rework.cpp (D2, Weaver; the stub WP-S0 pre-wired, handoff section 3.2):
// the spell slice, the tag block and the creature slice, the entry and the key, the health, and the stub's source rules
// (NoAssist before UpdateVictim, the arena guard, the registration); D2's pure rules and the engine's wiring.
#include "../src/SunkenTemple/WeaverLogic.h"
#include "check.h"
#include <cmath>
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

        using V = std::vector<std::uint64_t>;
        V const fight{ 1, 2, 3, 4, 5 };
        LanceCarriers const n = LanceCarriersFor(fight, 1, 2, 0, 0, Cast::Spit, 0, false);
        CHECK((n.first == V{ 3, 4, 5 }) && n.echo == n.first && n.firstLeadMs == 0 && n.echoLeadMs == 0);
        // Normal ignores the other pair's picks (one pair only).
        CHECK((LanceCarriersFor(fight, 1, 2, 3, 4, Cast::Spit, 5, false).first == V{ 3, 4, 5 }));
        // GA-m4: heroic with a free player: the first is his (no window), the echo only the other pair's target,
        // its window opening after its own Spit landed (2 s; the echo lands at 5 s: the full 1.5 s lead).
        LanceCarriers const h = LanceCarriersFor(fight, 1, 2, 4, 3, Cast::Spit, 5, true);
        CHECK((h.first == V{ 5 }) && (h.echo == V{ 4 }) && h.firstLeadMs == 0 && h.echoLeadMs == 1500);
        // Nobody free: the other pair's target helps the first (its Spit landed at 2 s, the Lance lands at 3 s: a
        // 1 s window) and its partner the echo (its echo landed at 4 s, the Lance's echo at 5 s: 1 s).
        LanceCarriers const noFree = LanceCarriersFor({ 1, 2, 3, 4 }, 1, 2, 4, 3, Cast::Buffet, 0, true);
        CHECK((noFree.first == V{ 4 }) && (noFree.echo == V{ 3 }));
        CHECK(noFree.firstLeadMs == 1000 && noFree.echoLeadMs == 1000);
        // A helper gone: the other one of its pair.
        LanceCarriers const gone = LanceCarriersFor({ 1, 2, 3 }, 1, 2, 4, 3, Cast::Spit, 5, true);
        CHECK((gone.first == V{ 3 }) && (gone.echo == V{ 3 }));
        LanceCarriers const targetGone = LanceCarriersFor({ 1, 2, 3, 5 }, 1, 2, 4, 3, Cast::Spit, 5, true);
        CHECK((targetGone.echo == V{ 3 }) && targetGone.echoLeadMs == 1000);
        // The other pair gone entirely: as normal (everyone but the pair).
        LanceCarriers const heroicOnePair = LanceCarriersFor({ 1, 2, 3 }, 1, 2, 0, 0, Cast::Spit, 0, true);
        CHECK((heroicOnePair.first == V{ 3 }) && heroicOnePair.firstLeadMs == 0);
        CHECK(CrossedLeadMs(5000, 2000) == 1500 && CrossedLeadMs(3000, 2000) == 1000 && CrossedLeadMs(3000, 4000)
            == 1500);
    }

    // GA-M2 (ruling #10 A): the Lance goes on the member not Lanced at its landing; the thread 1 heroic sequence.
    void TestLanceTarget()
    {
        CHECK(LanceOnFirst(false, true, false) && !LanceOnFirst(true, false, true));
        CHECK(LanceOnFirst(false, false, true) && !LanceOnFirst(false, false, false));
        CHECK(LanceOnFirst(true, true, true) && !LanceOnFirst(true, true, false));
        // Thread 1 heroic: pair 1's Lance lands at 6 s and echoes at 8 s; its echo helper comes from pair 0 and is
        // Lanced 8-13 s. Pair 0's Lance (cast 1 at 9 s) lands at 12 s: it goes on the other member of pair 0.
        std::uint32_t const echoAt = 3000 + EchoWarnMs(Cast::Lance);
        std::uint32_t const lancedUntil = echoAt + Tune::kLancedMs;
        std::uint32_t const nextLands = 9000 + CastMs(Cast::Lance);
        CHECK(CastFor(0, 1) == Cast::Lance && CastFor(1, 0) == Cast::Lance);
        CHECK(echoAt == 8000 && lancedUntil == 13000 && nextLands == 12000 && nextLands < lancedUntil);
        bool const helperLanced = lancedUntil > nextLands;
        for (bool random : { true, false })
        {
            CHECK(!LanceOnFirst(helperLanced, false, random));     // the helper is first: the Lance goes second
            CHECK(LanceOnFirst(false, helperLanced, random));
        }
        // The helper then carries the echo at 14 s, after its Lanced ended.
        CHECK(nextLands + Tune::kEchoDelayMs >= lancedUntil);
    }

    // Ruling #5 A: a Buffet throw runs along the hall toward its center line, never across toward the ring's edge.
    void TestHallThrow()
    {
        auto dist = [](Vec2 a, Vec2 b) { return DungeonKit::Distance(a, b); };
        Vec2 const boss = R::kWeaverSpot.XY();
        // Her spot is on the center line's hall (within half the 15.5 yd width).
        CHECK(dist(boss, HallPointAt(PlaceOnHall(boss).arc)) < 7.75f);
        for (float x = -520.f; x <= -420.f; x += 10.f)
        {
            Vec2 const c = HallPointAt(PlaceOnHall({ x, 185.f }).arc);
            for (float lat : { -6.f, 0.f, 6.f })
            {
                Vec2 const at{ c.x, c.y + lat };
                // Straight across either way (+y and -y), and along it: the landing stays within the hall's half.
                for (float away : { DungeonKit::kPi / 2.f, -DungeonKit::kPi / 2.f, 0.f, DungeonKit::kPi, 0.6f })
                {
                    float const b = BuffetThrowBearing(at, away, Tune::kBuffetThrowYd, boss);
                    Vec2 const land = DungeonKit::Advance(at, b, Tune::kBuffetThrowYd);
                    CHECK(dist(land, HallPointAt(PlaceOnHall(land).arc)) <= 7.f);
                }
            }
        }
        // Along the hall the throw keeps its side: away north (+x) flies north, south flies south.
        Vec2 const mid{ -470.f, 192.5f };
        CHECK(std::cos(BuffetThrowBearing(mid, 0.f, 15.f, boss)) > 0.8f);
        CHECK(std::cos(BuffetThrowBearing(mid, DungeonKit::kPi, 15.f, boss)) < -0.8f);
        // Straight across the hall's local bearing: away from her along the hall.
        Vec2 const northOfHer{ -455.f, 190.f };
        float const acrossN = PlaceOnHall(northOfHer).bearing + DungeonKit::kPi / 2.f;
        CHECK(std::cos(BuffetThrowBearing(northOfHer, acrossN, 15.f, boss)) > 0.8f);
        Vec2 const southOfHer{ -480.f, 189.5f };
        float const acrossS = PlaceOnHall(southOfHer).bearing - DungeonKit::kPi / 2.f;
        CHECK(std::cos(BuffetThrowBearing(southOfHer, acrossS, 15.f, boss)) < -0.8f);
        // RF-1A NT-3: past either end of the center line (her circle reaches past the east end) a throw away runs on
        // along the end segment, never back toward the end point (and her).
        {
            std::size_t const n = kHallCenter.size();
            float const east = DungeonKit::BearingTo(kHallCenter[n - 2], kHallCenter[n - 1]);
            Vec2 const pastEast = DungeonKit::Advance(kHallCenter[n - 1], east, 4.f);
            CHECK(std::cos(BuffetThrowBearing(pastEast, east, Tune::kBuffetThrowYd, boss) - east) > 0.9f);
            float const west = DungeonKit::BearingTo(kHallCenter[1], kHallCenter[0]);
            Vec2 const pastWest = DungeonKit::Advance(kHallCenter[0], west, 4.f);
            CHECK(std::cos(BuffetThrowBearing(pastWest, west, Tune::kBuffetThrowYd, boss) - west) > 0.9f);
            // inside the line the point is unchanged; past an end it extends the end segment
            CHECK(dist(HallPointAt(0.f), kHallCenter[0]) < 0.01f);
            CHECK(dist(HallPointAt(-5.f), DungeonKit::Advance(kHallCenter[0], west, 5.f)) < 0.01f);
        }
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
            "_bars.Check(me)", "Talk(EMOTE_WV_LANCE)", "Mechanic::Cancel(me, h)", "BuffetThrowBearing(at,",
            "LanceOnFirst(IsLanced(pair.a, lands), IsLanced(pair.b, lands), random)", "helpers.echoLeadMs",
            "ref.ClaimWindow(Ms(leadMs)" })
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
    TestLanceTarget();
    TestHallThrow();
    TestHeroicFloors();
    TestThrow();
    TestTexts();
    TestIds();
    TestEngineSource();
    return Report("sunk_weaver_test");
}

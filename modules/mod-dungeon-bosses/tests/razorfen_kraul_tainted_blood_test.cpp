// Host tests for TaintedBloodLogic.h (D9; WP-S0's stub test, D9 extends it): the slice, the slot, the spells, the
// normal health against the HealthModifier (built = ceil(basehp0 x modifier), within 5 of the table) and the heroic
// table; the Curse's timing and the 1.5 s floor; the three sheds (the threshold rule, one shed a threshold, a heal back
// never sheds again); the bearing rules (floor the whole way, 15 of 24 on the ruled spot's shape, the heroic pair kept
// apart, the narrow cave fallback, uniform rolls); the Clot's heal and crawl (10 s, slow, root); the puddle numbers;
// the source pins (the kit's latch and summon set, no BossAI::JustSummoned, NoAssist, the registrations).
#include "../src/RazorfenKraul/TaintedBloodLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <vector>

using namespace RazorfenKraulRework;
namespace TB = RazorfenKraulTaintedBlood;

namespace
{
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

    std::filesystem::path SourceDir()
    {
        return std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "RazorfenKraul";
    }

    // A roll that returns the scripted indexes in turn and records every `n` it was asked for.
    struct ScriptedRoll
    {
        std::vector<std::uint32_t> picks;
        std::vector<std::uint32_t> asked;
        std::size_t at = 0;

        std::uint32_t operator()(std::uint32_t n)
        {
            asked.push_back(n);
            std::uint32_t const pick = at < picks.size() ? picks[at] : 0;
            ++at;
            return pick;
        }
    };

    std::vector<std::uint32_t> Pick(std::vector<std::uint32_t> const& valid, std::uint32_t count,
        std::uint32_t apart, ScriptedRoll& roll)
    {
        return TB::PickBearings(valid, count, apart, [&roll](std::uint32_t n) { return roll(n); });
    }

    std::vector<std::uint32_t> AllSteps()
    {
        std::vector<std::uint32_t> out;
        for (std::uint32_t i = 0; i < TB::Tune::kBearingCount; ++i)
            out.push_back(i);
        return out;
    }

    void TestIdsAndHealth()
    {
        CHECK(kSpellsReservation.Contains(TB::kSpellSlice.first));
        CHECK(kSpellsReservation.Contains(TB::kSpellSlice.last));
        CHECK(TB::kSpellSlice.first == kSpellsTaintedBlood.first);
        CHECK(TB::kSpellSlice.last == kSpellsTaintedBlood.last);
        CHECK(TB::kSpellsUsed == 4);
        CHECK(TB::kSpellsUsed <= TB::kSpellSlice.Size());
        CHECK(TB::kSlot == BOSS_TAINTED_BLOOD);
        CHECK(TB::kFirstSpell == TB::kSpellSlice.first);
        CHECK(TB::kLastSpell == TB::kSpellSlice.first + TB::kSpellsUsed - 1);
        std::set<std::uint32_t> const ids{ TB::SPELL_CURSE_OF_BLOOD, TB::SPELL_CLOT_ABSORBED, TB::SPELL_PUDDLE_TICK,
            TB::SPELL_PUDDLE_LOOK };
        CHECK(ids.size() == TB::kSpellsUsed);
        for (std::uint32_t id : ids)
            CHECK(TB::kSpellSlice.Contains(id));
        CHECK(NPC_TAINTED_BLOOD == 301898 && NPC_CLOT == 301899 && NPC_TAINTED_PUDDLE_STALKER == 301900);
        CHECK(kTaintedBloodSpawnGuid == std::uint32_t(NPC_TAINTED_BLOOD) * 10);

        double const built = std::ceil(double(kBaseHealthWarrior27) * double(HealthModifier::kTaintedBlood));
        CHECK(std::fabs(built - double(Health::kTaintedBlood.normal)) <= 5.0);
        CHECK(Health::kTaintedBlood.heroic > Health::kTaintedBlood.normal);
        // the Clot: 3.75 on the warrior base 800 is the spec's 3,000; heroic 15,000 is H's override (the spec's 30,000
        // halved by the user's rule 20 ruling R2, HANDOFF s10)
        CHECK(std::lround(double(kBaseHealthWarrior27) * 3.75) == long(Health::kClot.normal));
        CHECK(Health::kClot.normal == 3000 && Health::kClot.heroic == 15000);
    }

    void TestTextsTagsAndPriorities()
    {
        CHECK(TB::EMOTE_SHED == 0 && TB::EMOTE_SHED_TWO == 1 && TB::EMOTE_ABSORB == 2);
        CHECK(TB::TAG_PUDDLE == 860 && TB::TAG_CURSE == 861 && TB::TAG_SHED == 862);
        CHECK(TB::TAG_PUDDLE >= 860 && TB::TAG_SHED <= 869);   // G1's block for D9
        CHECK(TB::kKillClotPriority > 0 && TB::kDispelCursePriority > 0);
    }

    void TestCurse()
    {
        using namespace TB::Tune;
        CHECK(kCurseFirstMs == 5000 && kCurseEveryMs == 20000 && kCurseCastMs == 2000);
        CHECK(kCurseCastMs >= kWarnFloorMs);                 // the teaching tier: a warning of at least 1.5 s
        CHECK(kCurseDurationMs == 120000 && kCursePct == 20);
        CHECK(kCurseEveryMs > kCurseCastMs);                    // the bar is over long before the next one is due
        // the casts in a 2 minute fight: 5, 25, 45, ..., 105 s
        std::uint32_t casts = 0;
        for (std::uint32_t at = kCurseFirstMs; at < 120000; at += kCurseEveryMs)
            ++casts;
        CHECK(casts == 6);
    }

    void TestSheds()
    {
        using namespace TB::Tune;
        CHECK(kShedAtPct[0] == 75.f && kShedAtPct[1] == 50.f && kShedAtPct[2] == 25.f && kShedCount == 3);
        CHECK(kClotsPerShed.normal == 1 && kClotsPerShed.heroic == 2);
        // the threshold rule
        CHECK(!TB::NextShedDue(0, 100.f) && !TB::NextShedDue(0, 75.1f));
        CHECK(TB::NextShedDue(0, 75.f) && *TB::NextShedDue(0, 75.f) == 0);
        CHECK(TB::NextShedDue(0, 40.f) && *TB::NextShedDue(0, 40.f) == 0);   // a burst: one shed a tick, in order
        CHECK(TB::NextShedDue(1, 40.f) && *TB::NextShedDue(1, 40.f) == 1);
        CHECK(TB::NextShedDue(2, 25.f) && *TB::NextShedDue(2, 25.f) == 2);
        CHECK(!TB::NextShedDue(1, 60.f));       // a Clot healed him back above 50: no second shed at 50 or 75
        CHECK(!TB::NextShedDue(3, 1.f));        // the cap: three sheds
        // every threshold sheds exactly once down a fight that heals back up between them
        std::uint32_t sheds = 0;
        for (float hp : { 100.f, 80.f, 74.f, 90.f, 70.f, 49.f, 60.f, 48.f, 24.f, 40.f, 20.f, 5.f })
            if (TB::NextShedDue(sheds, hp))
                ++sheds;
        CHECK(sheds == 3);
    }

    void TestBearingsAndFloor()
    {
        using namespace TB::Tune;
        CHECK(kBearingCount == 24 && kShedYd == 15.f);
        CHECK(std::fabs(TB::BearingOfStep(0)) < 1e-6f);
        CHECK(std::fabs(TB::BearingOfStep(6) - DungeonKit::kTwoPi / 4.f) < 1e-5f);
        CHECK(std::fabs(TB::BearingOfStep(24) - TB::BearingOfStep(0)) < 1e-6f);     // wraps
        std::vector<float> const probes = TB::ProbeDistances();
        CHECK(probes.size() == 8 && probes.front() == 2.f && probes.back() == 15.f);   // 2, 4 ... 14, then 15
        CHECK(TB::ProbeDistances(15.f, 0.f).empty() && TB::ProbeDistances(0.f).empty());

        // floor the whole way: a flat line, a slope inside the step, a cliff, a hole, another level
        std::vector<std::optional<float>> flat(probes.size(), 60.4f);
        CHECK(TB::FloorAllTheWay(60.4f, flat));
        std::vector<std::optional<float>> slope;
        for (std::size_t i = 0; i < probes.size(); ++i)
            slope.push_back(60.4f + 2.f * float(i + 1));        // 2 yd a probe: inside 2.5
        CHECK(TB::FloorAllTheWay(60.4f, slope));
        std::vector<std::optional<float>> cliff = flat;
        cliff[3] = 40.f;
        CHECK(!TB::FloorAllTheWay(60.4f, cliff));
        std::vector<std::optional<float>> hole = flat;
        hole[5] = std::nullopt;
        CHECK(!TB::FloorAllTheWay(60.4f, hole));
        std::vector<std::optional<float>> upperLevel(probes.size(), 70.f);
        CHECK(!TB::FloorAllTheWay(60.4f, upperLevel));
        CHECK(!TB::FloorAllTheWay(60.4f, {}));
        CHECK(!TB::FloorAllTheWay(60.4f, std::vector<std::optional<float>>{ 60.4f, 60.4f, 64.f }));  // 3.6 over 2.5
        // the end of the line decides too (a wall's top 15 yd out)
        std::vector<std::optional<float>> lastBad = flat;
        lastBad.back() = std::nullopt;
        CHECK(!TB::FloorAllTheWay(60.4f, lastBad));
    }

    void TestPickBearings()
    {
        using namespace TB::Tune;
        CHECK(TB::StepsApart(0, 0) == 0 && TB::StepsApart(0, 12) == 12 && TB::StepsApart(23, 1) == 2);
        CHECK(TB::StepsApart(1, 23) == 2 && TB::StepsApart(5, 17) == 12 && TB::StepsApart(3, 8) == 5);

        // normal: one, uniform over the valid ones (the roll is asked for exactly the valid count)
        ScriptedRoll one;
        one.picks = { 3 };
        std::vector<std::uint32_t> valid{ 2, 5, 8, 9, 12, 14, 17, 20, 21, 22, 23, 0, 1, 3, 4 };    // 15 of 24
        std::vector<std::uint32_t> const first = Pick(valid, 1, kBearingApartSteps, one);
        CHECK(first.size() == 1 && first[0] == valid[3]);
        CHECK(one.asked.size() == 1 && one.asked[0] == 15);

        // heroic: two, the second at least 4 steps (60 degrees) from the first, from the far ones only
        ScriptedRoll two;
        two.picks = { 0, 0 };
        std::vector<std::uint32_t> const pair = Pick(valid, 2, kBearingApartSteps, two);
        CHECK(pair.size() == 2 && pair[0] != pair[1]);
        CHECK(TB::StepsApart(pair[0], pair[1]) >= kBearingApartSteps);
        CHECK(two.asked.size() == 2 && two.asked[0] == 15 && two.asked[1] < 15);    // a smaller pool the second time
        for (std::uint32_t const step : pair)
            CHECK(std::find(valid.begin(), valid.end(), step) != valid.end());

        // every rolled pair over every first pick on the full ring stays apart
        for (std::uint32_t firstRoll = 0; firstRoll < kBearingCount; ++firstRoll)
            for (std::uint32_t secondRoll = 0; secondRoll < kBearingCount; ++secondRoll)
            {
                ScriptedRoll roll;
                roll.picks = { firstRoll, secondRoll };
                std::vector<std::uint32_t> const both = Pick(AllSteps(), 2, kBearingApartSteps, roll);
                CHECK(both.size() == 2 && TB::StepsApart(both[0], both[1]) >= kBearingApartSteps);
            }

        // a narrow cave: only 0, 1 and 2 are valid, none four apart: the second is any other valid one
        ScriptedRoll narrow;
        narrow.picks = { 0, 0 };
        std::vector<std::uint32_t> const near = Pick({ 0, 1, 2 }, 2, kBearingApartSteps, narrow);
        CHECK(near.size() == 2 && near[0] != near[1]);
        // fewer valid than asked: only those come back (the caller logs it); none: nothing
        ScriptedRoll few;
        CHECK(Pick({ 7 }, 2, kBearingApartSteps, few).size() == 1);
        CHECK(Pick({}, 2, kBearingApartSteps, few).empty());
        CHECK(Pick(valid, 0, kBearingApartSteps, few).empty());
    }

    void TestClotHealAndCrawl()
    {
        using namespace TB::Tune;
        CHECK(TB::ClotHeal(Health::kTaintedBlood.normal) == 4000);
        CHECK(TB::ClotHeal(Health::kTaintedBlood.heroic) == 25000);
        CHECK(TB::ClotHeal(5) == 1);            // never zero
        CHECK(TB::ClotHeal(0) == 1);
        CHECK(TB::ClotHeal(1000, 15.f) == 150);

        CHECK(kCrawlMs == 10000 && kClotReachYd == 2.f && kHealPct == 10.f);
        float const speed = TB::CrawlSpeed();
        CHECK(std::fabs(speed - 1.3f) < 1e-5f);                             // (15 - 2) yd in 10 s
        CHECK(TB::CrawlSpeed(15.f, 2.f, 0) == 0.f && TB::CrawlSpeed(2.f, 2.f, 10000) == 0.f);
        CHECK(TB::CrawlTimeMs(kShedYd - kClotReachYd, speed, 0) == 10000);  // the spec's 10 s
        CHECK(TB::CrawlTimeMs(kShedYd - kClotReachYd, speed, 50) == 20000); // a 50% slow doubles it
        CHECK(TB::CrawlTimeMs(kShedYd - kClotReachYd, speed, 100) == 0xFFFFFFFFu);    // a root: never
        CHECK(TB::CrawlTimeMs(kShedYd - kClotReachYd, speed, 150) == 0xFFFFFFFFu);    // clamped, still a root
        CHECK(TB::CrawlTimeMs(kShedYd - kClotReachYd, speed, -20) == 10000);          // a haste is not a slow
        // the safety arrival comes well after a rooted-and-released Clot could have been killed
        CHECK(kClotSafetyMs > kCrawlMs * 4);
        CHECK(kClotStuckMs < kClotSafetyMs);

        // rule 18 (the numbers the report repeats): the DPS the group needs to kill the Clots inside the crawl
        double const normalDps = double(Health::kClot.normal) / (double(kCrawlMs) / 1000.0);
        double const heroicDps = double(Health::kClot.heroic) * double(kClotsPerShed.heroic)
            / (double(kCrawlMs) / 1000.0);
        CHECK(std::lround(normalDps) == 300);
        CHECK(std::lround(heroicDps) == 3000);
        // R2 (a bot group stops one of the two): the bots' half of the 4,625 group DPS at 0.90 uptime is about 2,081.
        // One heroic Clot dies in about 7.2 s of the 10 s crawl (2.8 s for the switch); both would take 14.4 s, so
        // one arrives. The spec's group (4,162 at that uptime) stops both in 7.2 s.
        double const botDps = 4625.0 * 0.5 * 0.9;
        double const oneClotS = double(Health::kClot.heroic) / botDps;
        CHECK(oneClotS > 7.0 && oneClotS < 7.5 && oneClotS < double(kCrawlMs) / 1000.0);
        CHECK(2.0 * oneClotS > double(kCrawlMs) / 1000.0);
        CHECK(double(Health::kClot.heroic) * double(kClotsPerShed.heroic) / (4625.0 * 0.9) < 7.5);
        // R-1-B m5: the straight crawl holds only while the raycast reaches him (rule 91: >= dist - 1).
        CHECK(TB::LineReaches(13.f, 13.f) && TB::LineReaches(12.1f, 13.f) && !TB::LineReaches(11.9f, 13.f));
        CHECK(TB::LineReaches(0.f, 1.f) && !TB::LineReaches(0.f, 3.f));
        CHECK(kClotLineCheckMs == 500 && kClotLineSlackYd == 1.f);
    }

    void TestPuddle()
    {
        using namespace TB::Tune;
        CHECK(kPuddleRadiusYd == 4.f && kPuddleTickPct == 20.f && kPuddleTickMs == 1000);
        CHECK(kPuddleTickHundredths == 2000);
        CHECK(kPuddleArmMs >= kWarnFloorMs);                 // the marker shows 1.5 s before it counts
        CHECK(kPuddleCleanMarginYd > 0.f);
        // a shed spot never lands on a puddle: the CleanSpot circle is radius + margin
        CHECK(kPuddleRadiusYd + kPuddleCleanMarginYd == 5.5f);
        // the worst case the report sums: six Clots dead on heroic (three sheds of two) cover at most six 4 yd discs
        double const disc = 3.14159265358979 * double(kPuddleRadiusYd) * double(kPuddleRadiusYd);
        CHECK(std::lround(disc * 6.0) == 302);
    }

    // The source pins: the kit's helpers, never a local copy (rules 29, 85-87, 89), the registrations.
    void TestSource()
    {
        std::string const text = ReadFile(SourceDir() / "boss_the_tainted_blood_rework.cpp");
        CHECK(!text.empty());
        CHECK(Count(text, "DungeonKit::BarLatch _bars;") == 1);                             // rule 86
        CHECK(Count(text, "_bars.Check(me)") == 1 && Count(text, "_bars.Busy(me)") == 2);
        CHECK(Count(text, "_bars.Start(me, tank, kCurseBar)") == 1);
        CHECK(Count(text, "_bars.OnSpellCast(me, spell)") == 1 && Count(text, "_bars.OnSpellFailed(me, spell)") == 1);
        CHECK(Count(text, "DungeonKit::PuddleField _field;") == 1);                         // rule 85
        CHECK(Count(text, "RazorfenKraulKit::CleanSpot _clean;") == 1);                     // rule 89
        CHECK(Count(text, "RazorfenKraulKit::SummonSet _clots;") == 1);                     // rule 87
        CHECK(Count(text, "RazorfenKraulKit::SummonSet _stalkers;") == 1);
        CHECK(Count(text, "_clots.DespawnAll(me);") == 1 && Count(text, "_stalkers.DespawnAll(me);") == 1);
        CHECK(Count(text, "BossAI::JustSummoned(") == 0 && Count(text, "DoZoneInCombat(") == 0);   // no combat pull
        CHECK(Count(text, "std::vector<ObjectGuid>") == 0 && Count(text, "GuidList") == 0);
        CHECK(Count(text, "RazorfenKraulRework::NoAssist(me);") == 2);                      // the boss and the Clot
        CHECK(Count(text, "REACT_PASSIVE") == 2);
        CHECK(Count(text, "spec.ignorePathfinding = _straight;") == 1);                     // W25, R-1-B m5
        CHECK(Count(text, "GetFirstCollisionPosition(dist, me->GetRelativeAngle(boss))") == 1);
        CHECK(Count(text, "CheckLine(diff);") == 1 && Count(text, "_straight = StraightTo(boss);") == 1);
        CHECK(Count(text, "_bars(kLogDungeon, kKey)") == 1 && Count(text, "_bars(\"rfk\"") == 0);     // R-1-B n1
        CHECK(Count(text, "RazorfenKraulKit::Walker _walker;") == 1);
        CHECK(Count(text, "SPELLVALUE_BASE_POINT0") == 1);                                  // the heal's base point
        CHECK(Count(text, "FloorAllTheWay(startZ, floors)") == 1 && Count(text, "PickBearings(") == 1);
        CHECK(Count(text, "IsWithinLOS(") == 1);
        CHECK(Count(text, "TempSummon") >= 3);
        // the three registrations and the shell
        CHECK(Count(text, "RegisterDungeonReworkCreatureAI(boss_the_tainted_blood_rework,") == 1);
        CHECK(Count(text, "RegisterDungeonReworkCreatureAI(npc_rfk_clot,") == 1);
        CHECK(Count(text, "RegisterDungeonReworkCreatureAI(npc_rfk_tainted_puddle,") == 1);
        CHECK(Count(text, "RazorfenKraulTest::RegisterBoss(\"tainted\", TestCommands());") == 1);
        // the puddle is heroic only; the shed is two on heroic through the table, not a literal
        CHECK(Count(text, "if (Heroic())\n            AddPuddle(") == 1);
        CHECK(Count(text, "kClotsPerShed.Get(Heroic())") == 1);
        // no hand-rolled latch or flag, no raw numbers of the Tune in the engine file
        CHECK(Count(text, "_barUp") == 0 && Count(text, "_casting") == 0);
        CHECK(Count(text, "3018980") == 0 && Count(text, "75.f") == 0 && Count(text, "15.f") == 0);
    }
}

int main()
{
    TestIdsAndHealth();
    TestTextsTagsAndPriorities();
    TestCurse();
    TestSheds();
    TestBearingsAndFloor();
    TestPickBearings();
    TestClotHealAndCrawl();
    TestPuddle();
    TestSource();
    return Report("razorfen_kraul_tainted_blood_test");
}

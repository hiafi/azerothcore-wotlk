// Host tests for LucifronLogic.h (D1, Lucifron): the ids and slices, the clocks, the curses, the party, the bots'
// orders and the kill time the numbers add up to.
#include "../src/MoltenCore/LucifronLogic.h"
#include "check.h"
#include <cmath>
#include <set>
#include <string>

using namespace McLucifron;

namespace
{
    bool Near(float a, float b)
    {
        return std::fabs(a - b) < 0.01f;
    }

    auto const kFirst = [](std::uint32_t) { return 0u; };

    float EdgeYd(DungeonKit::ArenaRegion const& r, float x, float y)
    {
        float best = 1.0e9f;
        for (std::size_t i = 0; i < r.polygon.size(); ++i)
        {
            auto const& a = r.polygon[i];
            auto const& b = r.polygon[(i + 1) % r.polygon.size()];
            float const dx = b.x - a.x;
            float const dy = b.y - a.y;
            float const len2 = dx * dx + dy * dy;
            float const t = len2 > 0.f ? std::clamp(((x - a.x) * dx + (y - a.y) * dy) / len2, 0.f, 1.f) : 0.f;
            best = std::min(best, std::hypot(x - (a.x + t * dx), y - (a.y + t * dy)));
        }
        return best;
    }

    void TestSlot()
    {
        CHECK(kSlot == SLOT_LUCIFRON);
        CHECK(kBossEntries[kSlot] == NPC_LUCIFRON);
        CHECK(SlotOfKey(kBossKeys[kSlot]) == kSlot);
        CHECK(kHealthPerPlayer[kSlot].normal == 235000);
        CHECK(kHealthPerPlayer[kSlot].heroic == 262500);
    }

    void TestIds()
    {
        CHECK(kSpellFirst == SPELL_CURSE_OF_DOOM && kSpellLast == SPELL_AMBUSH);
        CHECK(kSpellFirst >= kSpellsLucifron.first && kSpellLast <= kSpellsLucifron.last);
        std::set<std::uint32_t> entries;
        for (std::uint8_t k = 0; k < KIND_COUNT; ++k)
        {
            CaptiveRow const& row = kCaptives[k];
            CHECK(row.entry >= kCreaturesLucifron.first && row.entry <= kCreaturesLucifron.last);
            CHECK(KindOf(row.entry) == Kind(k));
            entries.insert(row.entry);
        }
        CHECK(entries.size() == KIND_COUNT);
        CHECK(KindOf(NPC_LUCIFRON) == KIND_COUNT);
        for (std::uint32_t tag : { TAG_LEAP, TAG_FLAMESTRIKE, TAG_FLAMESTRIKE_BURN, TAG_EXHAUSTION, TAG_ROGUE,
            TAG_PARK })
            CHECK(tag >= 1620 && tag <= 1634);
    }

    void TestClocks()
    {
        CHECK(NextDue(15000, 20000, 0) == 15000);
        CHECK(NextDue(15000, 20000, 15000) == 35000);
        CHECK(NextDue(15000, 20000, 54999) == 55000);
        CHECK(NextDue(15000, 20000, 96000) == 115000);  // a long stall skips beats, it never fires them in a row
        CHECK(NextDue(5, 0, 100) == 5);

        // Ten minutes: a wave never shares a second with a curse round.
        std::set<std::uint32_t> rounds;
        for (std::uint32_t t = Tune::kCurseFirstMs; t < 600000; t += Tune::kCurseEveryMs)
            rounds.insert(t / 1000);
        std::uint32_t wavesIn270 = 0;
        for (std::uint32_t t = Tune::kWaveFirstMs; t < 600000; t += Tune::kWaveEveryMs)
        {
            CHECK(!rounds.count(t / 1000));
            wavesIn270 += t < 270000 ? 1 : 0;
        }
        CHECK(wavesIn270 == 4);         // the design's clean kill: 0:30, 1:30, 2:30, 3:30

        // A Doom has always landed before the next round, and a bearer can hold every other curse at once.
        CHECK(Tune::kDoomMs + Tune::kDoomSlackMs < Tune::kCurseEveryMs);
        CHECK(Tune::kCurseMs > Tune::kCurseEveryMs);
        // A strike's ground is out before the next strike's lands; one strike at a time.
        CHECK(Tune::kStrikeCastMs < Tune::kStrikeEveryMs);
        CHECK(Tune::kBurnMs / Tune::kBurnTickMs == 4);
        CHECK(Tune::kLeapFlightMs < Tune::kLeapWarnMs && Tune::kLeapWarnMs < Tune::kLeapEveryMs);
    }

    void TestCounts()
    {
        CHECK(CursePer(false) == 4 && CursePer(true) == 3);
        CHECK(CurseKinds(false) == 3 && CurseKinds(true) == 4);
        // 5 and 7 at 20, the design's numbers.
        CHECK(int(std::lround(20.0 / CursePer(false))) == 5);
        CHECK(int(std::lround(20.0 / CursePer(true))) == 7);
    }

    void TestCursePick()
    {
        std::set<int> normal;
        std::set<int> heroic;
        for (std::uint32_t i = 0; i < 12; ++i)
        {
            auto const at = [i](std::uint32_t n) { return i % n; };
            normal.insert(PickCurse(0, false, at));
            heroic.insert(PickCurse(0, true, at));
        }
        CHECK(normal == (std::set<int>{ CURSE_DOOM, CURSE_ELEMENTS, CURSE_EXHAUSTION }));
        CHECK(heroic.size() == CURSE_COUNT);
        // Never one they carry while another is open.
        for (std::uint32_t carried = 0; carried < 15; ++carried)
            for (std::uint32_t i = 0; i < 4; ++i)
                CHECK(!(carried & (1u << PickCurse(carried, true, [i](std::uint32_t n) { return i % n; }))));
        CHECK(PickCurse((1u << CURSE_DOOM) | (1u << CURSE_ELEMENTS), false, kFirst) == CURSE_EXHAUSTION);
        // All of them: a fresh one of the difficulty's.
        CHECK(PickCurse(0x7, false, [](std::uint32_t n) { return n - 1; }) == CURSE_EXHAUSTION);
        CHECK(PickCurse(0xF, true, [](std::uint32_t n) { return n - 1; }) == CURSE_RECKLESSNESS);
    }

    void TestWeakness()
    {
        CHECK(WeaknessAfter(0, 0) == 0);
        CHECK(WeaknessAfter(0, 3) == 3);
        CHECK(WeaknessAfter(4, 3) == 5);
        CHECK(WeaknessAfter(5, 0xFFFFFFFFu) == 5);      // no overflow
        // The design: Doom is survived clean and lethal at two stacks; lethal under Recklessness.
        CHECK(TakenPct(Tune::kDoomPct, 0, false) < 100.f);
        CHECK(TakenPct(Tune::kDoomPct, 2, false) >= 100.f);
        CHECK(TakenPct(Tune::kDoomPct, 0, true) >= 100.f);
        CHECK(Near(TakenPct(8.f, 5, false), 14.f));

        HitQueue q;
        CHECK(q.Empty() && q.Take().empty());
        q.Note(7);
        q.Note(7);
        q.Note(9);
        auto const hits = q.Take();
        CHECK(hits.size() == 2 && hits.at(7) == 2 && hits.at(9) == 1);
        CHECK(q.Empty());
    }

    void TestDoom()
    {
        CHECK(StepDoom(true, 9999, 10000) == DoomStep::Ticking);
        CHECK(StepDoom(false, 9999, 10000) == DoomStep::Lifted);
        CHECK(StepDoom(true, 10000, 10000) == DoomStep::Lands);
        // One long update past the slack: the aura ran out by itself, the hit still lands.
        CHECK(StepDoom(false, 11500, 10000) == DoomStep::Lands);
    }

    void TestParty()
    {
        CHECK(CaptiveCount(false) == 3 && CaptiveCount(true) == 4);
        std::uint32_t n = 0;
        std::uint32_t h = 0;
        for (std::uint8_t k = 0; k < KIND_COUNT; ++k)
        {
            n += Joins(Kind(k), false) ? 1 : 0;
            h += Joins(Kind(k), true) ? 1 : 0;
        }
        CHECK(n == CaptiveCount(false) && h == CaptiveCount(true));
        CHECK(!Joins(KIND_ROGUE, false) && !Joins(KIND_COUNT, true));
        CHECK(PartyHealthPerPlayer(false) == 25000);    // 500,000 a wave at 20
        CHECK(PartyHealthPerPlayer(true) == 32000);

        // Priest, mage, warrior; heroic priest, rogue, mage, warrior; Lucifron (0) last.
        CHECK(KillPriority(KIND_PRIEST, false) > KillPriority(KIND_MAGE, false));
        CHECK(KillPriority(KIND_MAGE, false) > KillPriority(KIND_WARRIOR, false));
        CHECK(KillPriority(KIND_WARRIOR, false) > 0);
        CHECK(KillPriority(KIND_PRIEST, true) > KillPriority(KIND_ROGUE, true));
        CHECK(KillPriority(KIND_ROGUE, true) > KillPriority(KIND_MAGE, true));
        CHECK(KillPriority(KIND_MAGE, true) > KillPriority(KIND_WARRIOR, true));
        CHECK(KillPriority(KIND_WARRIOR, true) > 0);

        CHECK(kCaptives[KIND_MAGE].still && kCaptives[KIND_PRIEST].still);
        CHECK(!kCaptives[KIND_WARRIOR].still && !kCaptives[KIND_ROGUE].still);

        CHECK(Near(HitPct(60.f, false, false), 60.f));
        CHECK(Near(HitPct(60.f, true, false), 75.f));
        // Koro's standard: a quarter more, on top of the other quarter.
        CHECK(Near(HitPct(60.f, false, true), 75.f));
        CHECK(Near(HitPct(60.f, true, true), 93.75f));
        CHECK(HealPct(false, 0) == 5 && HealPct(false, 3) == 5);
        CHECK(HealPct(true, 0) == 5 && HealPct(true, 3) == 20);     // the design's "20% back"

        CHECK(!MostHurt({}).has_value());
        CHECK(*MostHurt({ 80.f, 35.f, 90.f }) == 1);
        CHECK(*MostHurt({ 100.f, 100.f }) == 0);
    }

    void TestSpots()
    {
        Arena const room = LucifronArena();
        CHECK(room.regions.size() == 1);
        DungeonKit::ArenaRegion const& r = room.regions.front();
        CHECK(room.Contains({ kHomeX, kHomeY }, -189.669f));
        CHECK(EdgeYd(r, kHomeX, kHomeY) >= 8.f);
        for (CaptiveRow const& row : kCaptives)
        {
            CHECK(room.Contains({ row.x, row.y }, kFloorZ));
            CHECK(EdgeYd(r, row.x, row.y) >= 3.f);      // along the walls, never in them
            float const yd = std::hypot(row.x - kHomeX, row.y - kHomeY);
            CHECK(yd >= 12.f && yd <= 34.f);
        }
        CHECK(room.Contains({ kWarriorTankX, kWarriorTankY }, kFloorZ));
        CHECK(EdgeYd(r, kWarriorTankX, kWarriorTankY) >= 8.f);
        // Out of the clap's reach of Lucifron's melee, within a healer's 36.5 yd of him.
        float const apart = std::hypot(kWarriorTankX - kHomeX, kWarriorTankY - kHomeY);
        CHECK(apart > Tune::kClapYd + 10.f && apart < 36.5f);
    }

    void TestDispelOrder()
    {
        DispelRanks const normal = RanksFor(false, { 0, 0, 0 });
        CHECK(normal[CURSE_DOOM] == kDoomRank);
        CHECK(normal[CURSE_ELEMENTS] == 1 && normal[CURSE_EXHAUSTION] == 1 && normal[CURSE_RECKLESSNESS] == 1);

        DispelRanks const away = RanksFor(true, {});
        CHECK(away == normal);

        DispelRanks const all = RanksFor(true, { 6000, 2000, 0 });
        CHECK(all[CURSE_DOOM] > all[CURSE_RECKLESSNESS]);
        CHECK(all[CURSE_RECKLESSNESS] > all[CURSE_EXHAUSTION]);
        CHECK(all[CURSE_EXHAUSTION] > all[CURSE_ELEMENTS]);
        CHECK(all[CURSE_ELEMENTS] > 1);

        DispelRanks const mageOnly = RanksFor(true, { 6000, kNever, kNever });
        CHECK(mageOnly[CURSE_ELEMENTS] == 4);
        CHECK(mageOnly[CURSE_EXHAUSTION] == 1 && mageOnly[CURSE_RECKLESSNESS] == 1);
    }

    void TestPrey()
    {
        CHECK(PickPrey({}, kFirst) == 0);
        CHECK(PickPrey({ { 1, 10.f, false }, { 2, 80.f, true }, { 3, 40.f, true } }, kFirst) == 3);
        CHECK(PickPrey({ { 1, 10.f, false }, { 2, 80.f, false } }, [](std::uint32_t) { return 1u; }) == 2);
        // The rogue is slower than a clean player and faster than an Exhausted one.
        CHECK(Tune::kRogueSpeed < 7.f);
        CHECK(Tune::kRogueSpeed > 7.f * float(100 - Tune::kExhaustionPct) / 100.f);
    }

    double WaveHealth(std::uint32_t players, bool heroic)
    {
        return double(PartyHealthPerPlayer(heroic)) * players;
    }

    double BossHealth(std::uint32_t players, bool heroic)
    {
        return double(heroic ? kHealthPerPlayer[kSlot].heroic : kHealthPerPlayer[kSlot].normal) * players;
    }

    // Lucifron and the four waves of a clean kill, at the design's effective raid DPS: 4.5 and 5 minutes. Both end at
    // or past 4:30, when a fifth wave is sent: a slower raid gets it too (the report's throughput rows).
    void TestKillTime()
    {
        CHECK(std::fabs((BossHealth(20, false) + 4 * WaveHealth(20, false)) / 24800.0 - 270.0) < 1.0);
        CHECK(std::fabs((BossHealth(20, true) + 4 * WaveHealth(20, true)) / 26040.0 - 300.0) < 1.0);
        CHECK(Tune::kWaveFirstMs + 4 * Tune::kWaveEveryMs == 270000);
    }
}

int main()
{
    TestSlot();
    TestIds();
    TestClocks();
    TestCounts();
    TestCursePick();
    TestWeakness();
    TestDoom();
    TestParty();
    TestSpots();
    TestDispelOrder();
    TestPrey();
    TestKillTime();
    return Report("mcore_lucifron_test");
}

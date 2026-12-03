// Host tests for the shared kit's instanced raid frame (Zul'Gurub WP KT-R, HANDOFF section 3.2.1, section 5):
// DungeonKitRaidLogic.h (the map count, the test knobs and the live-fight book, loot draws and chest rows, fight ends,
// spirit form, the moving vehicle's path, seen only near, the power-bar meter) with DungeonKitRaidCount.h and
// DungeonKitLoot.h. The engine parts (RaidBossAI, AddLoot, LootChest, SpiritForm, CarryVehicle, SeenNear, PowerMeter)
// are syn.sh-checked; their in-game behavior is playtest work.
#include "DungeonKitLoot.h"
#include "DungeonKitRaidCount.h"
#include "DungeonKitRaidLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <set>
#include <string>
#include <vector>

using namespace DungeonKit;
using namespace DungeonKit::Raid;

namespace
{
    std::vector<std::uint32_t> List(std::uint32_t n, std::uint32_t first = 1000)
    {
        std::vector<std::uint32_t> out;
        for (std::uint32_t i = 0; i < n; ++i)
            out.push_back(first + i);
        return out;
    }

    bool AllDistinct(std::vector<std::uint32_t> items)
    {
        std::sort(items.begin(), items.end());
        return std::adjacent_find(items.begin(), items.end()) == items.end();
    }

    bool AllIn(std::vector<std::uint32_t> const& items, std::vector<std::uint32_t> const& pool)
    {
        for (std::uint32_t i : items)
            if (std::find(pool.begin(), pool.end(), i) == pool.end())
                return false;
        return true;
    }

    // `players` non-GM heads (every other one dead), plus `gms` GMs and `spectators` spectators.
    std::vector<MapHead> Heads(std::uint32_t players, std::uint32_t gms = 0, std::uint32_t spectators = 0)
    {
        std::vector<MapHead> out;
        for (std::uint32_t i = 0; i < players; ++i)
            out.push_back({ false, false, i % 2 == 0 });
        for (std::uint32_t i = 0; i < gms; ++i)
            out.push_back({ true, false, true });
        for (std::uint32_t i = 0; i < spectators; ++i)
            out.push_back({ false, true, true });
        return out;
    }

    // The map count (section 7 #6 A; section 5: ReadMap at 1-45 with GMs out and dead players in).
    void TestCountMapHeads()
    {
        CHECK(CountMapHeads({}) == 0);
        for (std::uint32_t n = 1; n <= 45; ++n)
        {
            CHECK(CountMapHeads(Heads(n)) == n);              // the dead count (half of them are dead)
            CHECK(CountMapHeads(Heads(n, 2)) == n);           // GMs never count
            CHECK(CountMapHeads(Heads(n, 1, 1)) == n);        // spectators never count
        }
        std::vector<MapHead> allDead(20, MapHead{ false, false, false });
        CHECK(CountMapHeads(allDead) == 20);
        CHECK(CountMapHeads(Heads(0, 3)) == 0);
    }

    // The held count: read once at the pull, then the rules of section 3.6.
    void TestHeldCount()
    {
        RaidCount::Hold hold;
        hold.Observe(CountMapHeads(Heads(20, 1)));
        CHECK(hold.Held() == 20);
        CHECK(hold.Clamped() == 20);
        CHECK(hold.Loot() == 4);

        // Section 3.6 table: 1 per 2/3/4/5 and 1 per 7/10/20 at 10/20/30/40.
        struct Row { std::uint32_t players, k, want; };
        Row const rows[] = {
            { 10, 2, 5 }, { 10, 3, 3 }, { 10, 4, 3 }, { 10, 5, 2 }, { 10, 7, 1 }, { 10, 10, 1 }, { 10, 20, 1 },
            { 20, 2, 10 }, { 20, 3, 7 }, { 20, 4, 5 }, { 20, 5, 4 }, { 20, 7, 3 }, { 20, 10, 2 }, { 20, 20, 1 },
            { 30, 2, 15 }, { 30, 3, 10 }, { 30, 4, 8 }, { 30, 5, 6 }, { 30, 7, 4 }, { 30, 10, 3 }, { 30, 20, 2 },
            { 40, 2, 20 }, { 40, 3, 13 }, { 40, 4, 10 }, { 40, 5, 8 }, { 40, 7, 6 }, { 40, 10, 4 }, { 40, 20, 2 },
        };
        for (Row const& r : rows)
            CHECK(RaidCount::Targets(r.players, r.k) == r.want);

        // Below 10 and above 40 scaling clamps; loot does not (section 7 #1 B: unclamped, minimum 1).
        CHECK(RaidCount::Targets(4, 5) == 2);
        CHECK(RaidCount::Targets(45, 5) == 8);
        struct LootRow { std::uint32_t held, items; };
        LootRow const loot[] = { { 0, 1 }, { 1, 1 }, { 4, 1 }, { 5, 1 }, { 9, 1 }, { 10, 2 }, { 20, 4 }, { 30, 6 },
            { 40, 8 }, { 45, 9 } };
        for (LootRow const& l : loot)
            CHECK(RaidCount::LootItems(l.held) == l.items);

        // Health per player x clamped count saturates; Hakkar heroic at 40 fits uint32.
        CHECK(RaidCount::HealthFor(40, 1055000) == 42200000u);
        CHECK(RaidCount::HealthFor(20, 223000) == 4460000u);
        CHECK(RaidCount::HealthFor(5, 223000) == 2230000u);         // 10 at least
        CHECK(RaidCount::HealthFor(40, std::numeric_limits<std::uint32_t>::max())
            == std::numeric_limits<std::uint32_t>::max());

        // A test count override is an Observe of the override in place of the read.
        RaidCount::Hold overridden;
        overridden.Observe(10);
        CHECK(overridden.Held() == 10 && overridden.Loot() == 2 && overridden.Targets(5) == 2);
    }

    void TestScaledPerPlayer()
    {
        CHECK(ScaledPerPlayer(0, 50) == 0);
        CHECK(ScaledPerPlayer(223000, 100) == 223000);
        CHECK(ScaledPerPlayer(223000, 50) == 111500);
        CHECK(ScaledPerPlayer(223000, 1) == 2230);
        CHECK(ScaledPerPlayer(3, 10) == 1);                  // never 0 for a real per-player value
        CHECK(RaidCount::HealthFor(20, ScaledPerPlayer(515000, 40)) == 4120000u);
    }

    // `.dbtest <x> health|count`: armed per instance for the next pull only, refused mid-fight, cleared at its end,
    // lapsing after 10 min unused (LS Z1).
    void TestFightBookKnobs()
    {
        FightBook book;
        Key const a = (std::uint64_t(309) << 32) | 7;
        Key const b = (std::uint64_t(309) << 32) | 8;
        std::uint64_t t = 1000;

        CHECK(book.ArmHealth(a, 0, t) == ArmResult::Invalid);
        CHECK(book.ArmHealth(a, 101, t) == ArmResult::Invalid);
        CHECK(book.ArmCount(a, kMaxTestCount + 1, t) == ArmResult::Invalid);
        CHECK(book.Empty());

        CHECK(book.ArmHealth(a, 40, t) == ArmResult::Armed);
        CHECK(book.ArmCount(a, 20, t) == ArmResult::Armed);
        CHECK(book.Armed(a, t).healthPct == 40 && book.Armed(a, t).count == 20);
        CHECK(book.LifeLeftMs(a, t) == kKnobLifeMs);
        CHECK(!book.Armed(b, t).Any());                      // per instance

        // A pull takes them: the next pull sees none.
        LiveFight f;
        f.boss = 42;
        f.bossKey = "jeklik";
        bool lapsed = true;
        TestKnobs const taken = book.Take(a, t + 5000, &lapsed);
        CHECK(!lapsed && taken.healthPct == 40 && taken.count == 20);
        CHECK(!book.Armed(a, t).Any() && book.LifeLeftMs(a, t) == 0);
        CHECK(!book.Take(a, t).Any());
        f.healthPct = taken.healthPct;
        f.held = taken.count;
        CHECK(!book.Open(a, f));
        CHECK(book.AnyOpen(a) && !book.AnyOpen(b));
        CHECK(book.Live(a) && book.Live(a)->healthPct == 40 && book.Live(a)->held == 20);
        CHECK(book.AllLive().size() == 1);

        // Refused while the fight runs; another instance is free.
        CHECK(book.ArmHealth(a, 50, t) == ArmResult::FightOpen);
        CHECK(book.ArmCount(a, 10, t) == ArmResult::FightOpen);
        CHECK(book.ArmHealth(b, 50, t) == ArmResult::Armed);
        CHECK(!book.Armed(a, t).Any());

        // The fight ends: arming works again; clearing values drop the record.
        CHECK(book.Close(a, 42));
        CHECK(!book.Close(a, 42));
        CHECK(!book.AnyOpen(a) && !book.Live(a));
        CHECK(book.ArmHealth(a, 30, t) == ArmResult::Armed);
        CHECK(book.ArmHealth(a, 100, t) == ArmResult::Cleared);
        CHECK(!book.Armed(a, t).Any());
        CHECK(book.ArmCount(a, 5, t) == ArmResult::Armed);
        CHECK(book.ArmCount(a, 0, t) == ArmResult::Cleared);
        CHECK(!book.Armed(a, t).Any());

        // Knobs nobody took lapse: a GM's leftover never reaches a real raid's pull.
        CHECK(book.ArmHealth(a, 25, t) == ArmResult::Armed);
        CHECK(book.Armed(a, t + kKnobLifeMs - 1).healthPct == 25);
        CHECK(!book.Armed(a, t + kKnobLifeMs).Any());
        TestKnobs const late = book.Take(a, t + kKnobLifeMs, &lapsed);
        CHECK(lapsed && !late.Any());
        // A fresh arm after a lapse never revives the old knob; arming either knob restarts the life of both.
        CHECK(book.ArmHealth(a, 25, t) == ArmResult::Armed);
        CHECK(book.ArmCount(a, 12, t + kKnobLifeMs + 1) == ArmResult::Armed);
        CHECK(book.Armed(a, t + kKnobLifeMs + 1).healthPct == 100 && book.Armed(a, t + kKnobLifeMs + 1).count == 12);
        CHECK(book.ArmHealth(a, 60, t + 2 * kKnobLifeMs) == ArmResult::Armed);
        CHECK(book.ArmCount(a, 15, t + 2 * kKnobLifeMs + 100) == ArmResult::Armed);
        CHECK(book.Armed(a, t + 3 * kKnobLifeMs + 50).healthPct == 60);
        CHECK(book.Take(a, t + 3 * kKnobLifeMs + 50).count == 15);

        // A stale record of the same boss is replaced; Forget drops an instance.
        CHECK(!book.Open(b, f));
        CHECK(book.Open(b, f));
        CHECK(book.OpenCount(b) == 1);
        book.Forget(b);
        CHECK(!book.AnyOpen(b) && !book.Armed(b, t).Any());
        CHECK(book.Empty());
    }

    void TestKnobsStruct()
    {
        TestKnobs k;
        CHECK(!k.Any() && !k.Scaled());
        k.healthPct = 60;
        CHECK(k.Any() && k.Scaled());
        k.Clear();
        k.count = 12;
        CHECK(k.Any() && !k.Scaled());
        CHECK(TestKnobs::ValidPct(1) && TestKnobs::ValidPct(100) && !TestKnobs::ValidPct(0));
        CHECK(TestKnobs::ValidCount(0) && TestKnobs::ValidCount(80) && !TestKnobs::ValidCount(81));
    }

    // Loot draws (section 7 #7 A, Df-23): distinct capped at the list, repeats for mounts.
    void TestPickDraw()
    {
        std::mt19937 gen(1729);
        auto rng = [&gen](std::size_t n) { return std::uniform_int_distribution<std::size_t>(0, n - 1)(gen); };

        std::vector<std::uint32_t> const hm = List(6);
        for (std::uint32_t asked : { 1u, 4u, 6u, 12u })
        {
            std::vector<std::uint32_t> const picks = PickDraw(hm, asked, Draw::Distinct, rng);
            CHECK(picks.size() == std::min<std::size_t>(asked, 6));
            CHECK(AllDistinct(picks) && AllIn(picks, hm));
        }

        std::vector<std::uint32_t> const mounts = { 19902, 19872 };
        std::vector<std::uint32_t> const four = PickDraw(mounts, 4, Draw::Repeat, rng);
        CHECK(four.size() == 4 && AllIn(four, mounts));
        std::vector<std::uint32_t> const eight = PickDraw(mounts, 8, Draw::Repeat, rng);
        CHECK(eight.size() == 8 && AllIn(eight, mounts));

        // Repeats are equal chance per distinct item (duplicates in the pool count once).
        std::map<std::uint32_t, int> seen;
        std::vector<std::uint32_t> const skewed = { 1, 1, 1, 2 };
        for (std::uint32_t item : PickDraw(skewed, 4000, Draw::Repeat, rng))
            ++seen[item];
        CHECK(seen.size() == 2);
        CHECK(seen[1] > 1700 && seen[1] < 2300);

        CHECK(PickDraw({}, 3, Draw::Repeat, rng).empty());
        CHECK(PickDraw({}, 3, Draw::Distinct, rng).empty());
        CHECK(PickDraw(hm, 0, Draw::Repeat, rng).empty());
        CHECK(std::string(DrawName(Draw::Repeat)) == "repeat");
    }

    // The ladder at 40 with five aspects passes 18 rows: it spills into a second chest.
    void TestChestRows()
    {
        CHECK(ChestRows(0).empty());
        CHECK(ChestRows(5) == std::vector<std::uint32_t>{ 5 });
        CHECK(ChestRows(18) == std::vector<std::uint32_t>{ 18 });
        CHECK((ChestRows(19) == std::vector<std::uint32_t>{ 18, 1 }));
        CHECK((ChestRows(21) == std::vector<std::uint32_t>{ 18, 3 }));
        CHECK((ChestRows(37) == std::vector<std::uint32_t>{ 18, 18, 1 }));
        CHECK((ChestRows(7, 3) == std::vector<std::uint32_t>{ 3, 3, 1 }));
        CHECK(ChestRows(7, 0).empty());
        CHECK(kLootRowCap == 18);
    }

    void TestFightEnds()
    {
        CHECK(EvadeReasonFor(true, true) == FightEnd::Gm);
        CHECK(EvadeReasonFor(true, false) == FightEnd::Gm);
        CHECK(EvadeReasonFor(false, false) == FightEnd::Wipe);
        CHECK(EvadeReasonFor(false, true) == FightEnd::Evade);
        CHECK(std::string(FightEndName(FightEnd::Kill)) == "kill");
        CHECK(std::string(FightEndName(FightEnd::Wipe)) == "wipe");
        CHECK(HealthPctText(634, 1000) == "hp=63.4");
        CHECK(HealthPctText(1, 3) == "hp=33.3");
        CHECK(HealthPctText(0, 0) == "hp=0.0");
        CHECK(HealthPctText(42200000, 42200000) == "hp=100.0");
        CHECK(HealthPctText(1, 42200000) == "hp=0.0");
        CHECK(std::string(ArmResultName(ArmResult::FightOpen)).find("refused") == 0);
    }

    // Spirit form: a catch reserves a free spirit; a raise spends it; with none free a death is a death.
    void TestSpiritBook()
    {
        SpiritBook b;
        CHECK(b.Catch(1, 0) == CatchResult::Disarmed);
        b.Arm(2);
        CHECK(b.Armed() && b.Free() == 2);
        CHECK(b.Catch(1, 100) == CatchResult::Caught);
        CHECK(b.Catch(1, 150) == CatchResult::AlreadyGhost);
        CHECK(b.Free() == 1);
        CHECK(b.Catch(2, 200) == CatchResult::Caught);
        CHECK(b.Free() == 0);
        CHECK(b.Catch(3, 300) == CatchResult::NoTarget);    // two spirits, two ghosts running: the third dies
        CHECK(b.Ghosts() == 2 && b.IsGhost(1) && !b.IsGhost(3));

        CHECK(b.Raise(1));
        CHECK(!b.Raise(1));
        CHECK(b.Targets() == 1 && b.Ghosts() == 1 && b.Free() == 0);
        CHECK(b.Drop(2));                                    // left the map: no spirit spent
        CHECK(b.Targets() == 1 && b.Free() == 1);
        CHECK(b.Catch(3, 400) == CatchResult::Caught);

        // Overdue ghosts (maxGhostMs), none with 0.
        CHECK(b.Overdue(400 + 59999, 60000).empty());
        CHECK(b.Overdue(400 + 60000, 60000) == std::vector<Key>{ 3 });
        CHECK(b.Overdue(1000000, 0).empty());

        // A spirit killed by the boss: fewer targets; the running ghost keeps its claim.
        b.SetTargets(0);
        CHECK(b.Free() == 0 && b.Catch(4, 500) == CatchResult::NoTarget);

        std::vector<Key> const restored = b.Disarm();
        CHECK(restored == std::vector<Key>{ 3 });
        CHECK(!b.Armed() && b.Ghosts() == 0 && b.Free() == 0);
        CHECK(b.Catch(5, 600) == CatchResult::Disarmed);

        // Ten spirits: ten deaths in a row are caught, the eleventh is not until one is raised.
        SpiritBook ten;
        ten.Arm(10);
        for (Key k = 1; k <= 10; ++k)
            CHECK(ten.Catch(k, k) == CatchResult::Caught);
        CHECK(ten.Catch(11, 11) == CatchResult::NoTarget);
        CHECK(ten.Raise(5));
        CHECK(ten.Targets() == 9 && ten.Free() == 0);       // nine spirits for nine running ghosts
        CHECK(ten.Catch(11, 12) == CatchResult::NoTarget);
    }

    void TestCarryPath()
    {
        CarryPath path;
        CHECK(path.Empty() && path.Done() && !path.Next());
        path.Set({ { 0.f, 0.f, 0.f }, { 3.f, 4.f, 0.f }, { 3.f, 14.f, 0.f } });
        CHECK(!path.Done() && path.Legs() == 3 && path.NextIndex() == 0);
        CHECK(path.NextPointId() == CarryPath::kBasePointId);
        CHECK(std::abs(path.RemainingYd({ 0.f, 0.f, 0.f }) - 15.f) < 0.01f);
        CHECK(!path.Arrived(CarryPath::kBasePointId + 1));    // not the current leg
        CHECK(path.Arrived(CarryPath::kBasePointId));
        CHECK(!path.Arrived(CarryPath::kBasePointId));        // a repeat inform is ignored
        CHECK(path.NextIndex() == 1 && path.NextPointId() == CarryPath::kBasePointId + 1);
        CHECK(std::abs(path.RemainingYd({ 0.f, 0.f, 0.f }) - 15.f) < 0.01f);
        CHECK(std::abs(path.RemainingYd({ 3.f, 4.f, 0.f }) - 10.f) < 0.01f);
        CHECK(path.Arrived(CarryPath::kBasePointId + 1));
        CHECK(path.Arrived(CarryPath::kBasePointId + 2));
        CHECK(path.Done() && !path.Next());
        CHECK(path.RemainingYd({ 3.f, 14.f, 0.f }) == 0.f);
        path.Clear();
        CHECK(path.Empty());
    }

    void TestRevealLatch()
    {
        using Step = RevealLatch::Step;
        RevealRule rule;
        rule.radiusYd = 3.f;
        rule.hideAfterMs = 1000;

        RevealLatch l;
        CHECK(!l.Shown());
        CHECK(l.Update(false, 250, rule) == Step::None);
        CHECK(l.Update(true, 250, rule) == Step::Shown);
        CHECK(l.Update(true, 250, rule) == Step::None && l.Shown());
        CHECK(l.Update(false, 500, rule) == Step::None);       // inside the grace
        CHECK(l.Update(true, 250, rule) == Step::None);        // back in range: the grace restarts
        CHECK(l.Update(false, 750, rule) == Step::None);
        CHECK(l.Update(false, 250, rule) == Step::Hidden);
        CHECK(!l.Shown());

        RevealRule now = rule;
        now.hideAfterMs = 0;
        RevealLatch m;
        CHECK(m.Update(true, 250, now) == Step::Shown);
        CHECK(m.Update(false, 250, now) == Step::Hidden);

        RevealRule found = rule;
        found.latch = true;
        RevealLatch f;
        CHECK(f.Update(true, 250, found) == Step::Shown);
        CHECK(f.Update(false, 100000, found) == Step::None && f.Shown());

        RevealLatch g;
        g.Force(true);
        CHECK(g.Shown() && g.Update(true, 250, rule) == Step::None);
        g.Force(false);
        CHECK(!g.Shown() && g.Update(true, 250, rule) == Step::Shown);
    }

    // Mandokir's experience (100 a level, wraps) and Bethekk's Gaze (stops at 100, an emote at 75).
    void TestMeterTrack()
    {
        MeterTrack xp(100, true);
        MeterStep s = xp.Add(25);
        CHECK(s.value == 25 && s.fills == 0);
        s = xp.Add(75);
        CHECK(s.value == 0 && s.fills == 1);
        s = xp.Add(230);
        CHECK(s.value == 30 && s.fills == 2);
        s = xp.Add(-50);
        CHECK(s.value == 0 && s.fills == 0);
        xp.Set(150);
        CHECK(xp.Value() == 99);

        MeterTrack gaze(100, false, { 75 });
        s = gaze.Add(70);
        CHECK(s.value == 70 && s.crossed.empty() && s.fills == 0);
        s = gaze.Add(10);
        CHECK(s.value == 80 && s.crossed == std::vector<std::uint32_t>{ 75 });
        s = gaze.Add(10);
        CHECK(s.crossed.empty());
        s = gaze.Add(50);
        CHECK(s.value == 100 && s.fills == 1);
        s = gaze.Add(5);
        CHECK(s.value == 100 && s.fills == 0);                // full: no second fill
        gaze.Reset();
        s = gaze.Add(100);
        CHECK(s.fills == 1 && s.crossed == std::vector<std::uint32_t>{ 75 });

        // A wrap crosses each threshold once per lap.
        MeterTrack laps(100, true, { 50 });
        s = laps.Add(260);
        CHECK(s.fills == 2 && s.value == 60 && s.crossed.size() == 3);
        CHECK(MeterTrack(0).Max() == 1);
    }
}

int main()
{
    TestCountMapHeads();
    TestHeldCount();
    TestScaledPerPlayer();
    TestFightBookKnobs();
    TestKnobsStruct();
    TestPickDraw();
    TestChestRows();
    TestFightEnds();
    TestSpiritBook();
    TestCarryPath();
    TestRevealLatch();
    TestMeterTrack();
    return Report("kit_raid_test");
}

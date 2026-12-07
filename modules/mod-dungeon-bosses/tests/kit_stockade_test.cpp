// Host tests for the shared dungeon kit's Stormwind Stockade additions (WP KT-S, HANDOFF section 3.11): the straight
// trail (DungeonKitTrailLogic.h, F21), the guard book and duels (DungeonKitGuardLogic.h, F2, F44-F46) and the lantern
// assigner (DungeonKitLanternLogic.h, F53, F54), and the wipe rule (R-1-FW M-1: GuardsHoldOff, the arena guard's
// FightUnit / EmptyFightTimer). GuardRoster, LanternAssigner and CrawlPickupSpec::trail are engine
// code (syn.sh compiles them; the guards, the duels' rings and Lights Out are playtest items and G1 drill row 8).
#include "DungeonKitArena.h"
#include "DungeonKitGuardLogic.h"
#include "DungeonKitLanternLogic.h"
#include "DungeonKitTrailLogic.h"
#include "check.h"
#include <cmath>
#include <cstdint>
#include <map>
#include <vector>

using namespace DungeonKit;

namespace
{
    bool Near(float a, float b, float eps = 0.01f)
    {
        return std::fabs(a - b) <= eps;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Trail (F21)
    // ----------------------------------------------------------------------------------------------------------------

    // HANDOFF D4: Kam's trails 20.6, 22.6 and 18.3 yd, run in 8 s: 2.58, 2.82, 2.28 yd/s.
    void TestKamTrails()
    {
        std::vector<Vec2> const t1{ { 134.575f, -69.795f }, { 154.842f, -73.644f } };
        std::vector<Vec2> const t2{ { 131.035f, -73.908f }, { 151.804f, -82.756f } };
        std::vector<Vec2> const t3{ { 138.838f, -62.528f }, { 156.675f, -66.518f } };
        CHECK(Near(TrailLength(t1), 20.63f, 0.05f));
        CHECK(Near(TrailLength(t2), 22.58f, 0.05f));
        CHECK(Near(TrailLength(t3), 18.28f, 0.05f));
        CHECK(Near(TrailSpeedFor(TrailLength(t1), 8000), 2.58f));
        CHECK(Near(TrailSpeedFor(TrailLength(t2), 8000), 2.82f));
        CHECK(Near(TrailSpeedFor(TrailLength(t3), 8000), 2.28f));
        CHECK(TrailSpeedFor(0.f, 8000) == 0.f && TrailSpeedFor(10.f, 0) == 0.f);
        // Heroic: 1 s faster per round, floor 1 s (rule 48): 7 s, 6 s, ... 1 s.
        CHECK(Near(TrailSpeedFor(TrailLength(t1), 7000), 2.95f));
        CHECK(Near(TrailSpeedFor(TrailLength(t1), 1000), 20.63f, 0.05f));
        // Trail 2 with a bend point on the floor side: a longer polyline, each leg straight.
        std::vector<Vec2> const bent{ { 131.035f, -73.908f }, { 144.5f, -78.4f }, { 151.804f, -82.756f } };
        CHECK(TrailLength(bent) > TrailLength(t2) && TrailLength(bent) < TrailLength(t2) + 0.5f);
    }

    void TestNearestOnTrail()
    {
        std::vector<Vec2> const l{ { 0.f, 0.f }, { 10.f, 0.f }, { 10.f, 10.f } };
        CHECK(TrailLength(l) == 20.f);
        TrailNear n = NearestOnTrail(l, { 5.f, 0.8f });
        CHECK(Near(n.distance, 0.8f) && n.segment == 0 && Near(n.along, 5.f));
        n = NearestOnTrail(l, { 9.2f, 4.f });
        CHECK(Near(n.distance, 0.8f) && n.segment == 1 && Near(n.along, 14.f));
        n = NearestOnTrail(l, { 13.f, 14.f });      // past the end: the end point
        CHECK(Near(n.distance, 5.f) && n.segment == 1 && Near(n.along, 20.f));
        // KD3: a landing within 1 yd lights a spark; 1.2 yd does not.
        CHECK(NearTrail(l, { 5.f, 0.99f }, 1.f));
        CHECK(!NearTrail(l, { 5.f, 1.2f }, 1.f));
        CHECK(NearTrail(l, { 10.9f, 5.f }, 1.f));
        CHECK(!NearTrail(std::vector<Vec2>{}, { 0.f, 0.f }, 100.f));
        std::vector<Vec2> const one{ { 1.f, 1.f } };
        CHECK(Near(NearestOnTrail(one, { 4.f, 5.f }).distance, 5.f));
        // PointAlong
        Vec2 p = PointAlong(l, 15.f);
        CHECK(Near(p.x, 10.f) && Near(p.y, 5.f));
        p = PointAlong(l, -3.f);
        CHECK(p.x == 0.f && p.y == 0.f);
        p = PointAlong(l, 99.f);
        CHECK(p.x == 10.f && p.y == 10.f);
    }

    void TestTrailWalkOrders()
    {
        std::vector<Vec2> const l{ { 0.f, 0.f }, { 10.f, 0.f }, { 10.f, 10.f } };
        TrailWalk w;
        CHECK(!w.Started() && w.Update({ 0.f, 0.f }, true, 1000).order == TrailWalk::Order::None);
        TrailWalk::Step s = w.Start(l, { 0.f, 0.f });
        CHECK(s.order == TrailWalk::Order::Move && s.index == 1 && s.to.x == 10.f && s.to.y == 0.f);
        CHECK(w.Started() && !w.Done() && Near(w.RemainingYd({ 0.f, 0.f }), 20.f));
        // walking, not there: nothing; idle too soon after the order: nothing; idle 250 ms on: re-issued
        CHECK(w.Update({ 3.f, 0.f }, false, 100).order == TrailWalk::Order::None);
        CHECK(w.Update({ 3.f, 0.f }, true, 100).order == TrailWalk::Order::None);
        s = w.Update({ 3.f, 0.f }, true, 50);
        CHECK(s.order == TrailWalk::Order::Move && s.index == 1);
        CHECK(w.Update({ 3.f, 0.f }, true, 100).order == TrailWalk::Order::None);   // the re-issue reset the gap
        // the bend: still moving 0.3 yd short of point 1, nothing (no corner cut); stopped there, the next leg
        CHECK(w.Update({ 9.7f, 0.f }, false, 50).order == TrailWalk::Order::None);
        s = w.Update({ 9.7f, 0.f }, true, 50);
        CHECK(s.order == TrailWalk::Order::Move && s.index == 2 && s.to.x == 10.f && s.to.y == 10.f);
        CHECK(Near(w.RemainingYd({ 10.f, 2.f }), 8.f));
        // the end: on the point while moving counts (snap); Done once, then nothing
        s = w.Update({ 10.f, 9.97f }, false, 50);
        CHECK(s.order == TrailWalk::Order::Done && s.index == 2);
        CHECK(w.Done() && w.RemainingYd({ 10.f, 10.f }) == 0.f);
        CHECK(w.Update({ 10.f, 10.f }, true, 1000).order == TrailWalk::Order::None);
        // a spark lit mid-trail (a bomb on segment 1) walks only the rest
        s = w.Start(l, { 10.3f, 6.f });
        CHECK(s.order == TrailWalk::Order::Move && s.index == 2 && Near(w.RemainingYd({ 10.f, 6.f }), 4.f));
        // added on the last point: done at once; fewer than two points: done
        CHECK(w.Start(l, { 10.f, 10.1f }).order == TrailWalk::Order::Done && w.Done());
        CHECK(w.Start({ { 1.f, 1.f } }, { 0.f, 0.f }).order == TrailWalk::Order::Done);
        CHECK(w.Start({}, { 0.f, 0.f }).order == TrailWalk::Order::Done);
        w.Clear();
        CHECK(!w.Started() && !w.Done() && w.Points().empty());
        // added on point 1 (the bend itself): straight to point 2
        s = w.Start(l, { 10.f, 0.1f });
        CHECK(s.order == TrailWalk::Order::Move && s.index == 2);
    }

    // A walker at 2.82 yd/s on 50 ms ticks takes the next leg the tick it reaches a point: the bent trail 2 is done
    // in its length / speed plus at most a tick or two (no pause at the bend), and never leaves the polyline.
    void TestTrailWalkTiming()
    {
        std::vector<Vec2> const bent{ { 131.035f, -73.908f }, { 144.5f, -78.4f }, { 151.804f, -82.756f } };
        float const len = TrailLength(bent);
        float const speed = TrailSpeedFor(len, 8000);
        TrailWalk w;
        Vec2 pos = bent[0];
        TrailWalk::Step s = w.Start(bent, pos);
        CHECK(s.order == TrailWalk::Order::Move);
        Vec2 to = s.to;
        std::uint32_t t = 0;
        std::uint32_t moves = 1;
        float worstOff = 0.f;
        bool done = false;
        while (t < 20000 && !done)
        {
            t += 50;
            float const step = speed * 0.05f;
            float const d = Distance(pos, to);
            bool idle = false;
            if (d <= step)
            {
                pos = to;
                idle = true;
            }
            else
            {
                pos = { pos.x + (to.x - pos.x) / d * step, pos.y + (to.y - pos.y) / d * step };
            }
            worstOff = std::max(worstOff, NearestOnTrail(bent, pos).distance);
            s = w.Update(pos, idle, 50);
            if (s.order == TrailWalk::Order::Move)
            {
                to = s.to;
                ++moves;
            }
            done = s.order == TrailWalk::Order::Done;
        }
        CHECK(done);
        CHECK(moves == 2);
        CHECK(t >= 7800 && t <= 8150);
        CHECK(worstOff < 0.01f);                               // float noise only; a corner cut is 0.1+ yd
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Guards (F2, rule 40)
    // ----------------------------------------------------------------------------------------------------------------

    void TestGuardBook()
    {
        CHECK(GuardFaction(GuardState::Bound) == 35 && GuardFaction(GuardState::Free) == 495);
        CHECK(GuardFaction(GuardState::Dead) == 35);
        GuardBook b;
        CHECK(!b.Add(0, 0));
        CHECK(b.Add(11, 0) && b.Add(12, 0) && b.Add(13, 0));        // Targorr's trio
        CHECK(b.Add(41, 3, GuardState::Free, 2));                   // Hamhock's: two duels
        CHECK(b.Add(99, kNoTrio, GuardState::Free, 0));             // capacity clamped up to 1
        CHECK(b.Add(98, kNoTrio, GuardState::Free, 9));             // ... and down to 4
        CHECK(!b.Add(11, 2));
        CHECK(b.Find(41)->duelCapacity == 2 && b.Find(99)->duelCapacity == 1);
        CHECK(b.Find(98)->duelCapacity == kMaxDuelCapacity);
        CHECK(b.Find(12)->trio == 0 && b.Find(12)->state == GuardState::Bound);
        CHECK(b.Count() == 6 && b.Count(0) == 3 && b.Count(kAnyTrio, GuardState::Free) == 3);
        CHECK(b.SetState(12, GuardState::Free) && !b.SetState(12, GuardState::Free));
        CHECK(b.Count(0, GuardState::Free) == 1);
        CHECK((b.Keys(0) == std::vector<GuardKey>{ 11, 12, 13 }));
        CHECK((b.Keys(0, GuardState::Bound) == std::vector<GuardKey>{ 11, 13 }));
        // dead stays dead
        CHECK(b.SetState(13, GuardState::Dead) && !b.SetState(13, GuardState::Free));
        CHECK(b.Find(13)->state == GuardState::Dead && b.Count(0, GuardState::Dead) == 1);
        CHECK(!b.SetState(77, GuardState::Free) && !b.SetCapacity(77, 2));
        CHECK(b.SetCapacity(11, 2) && b.Find(11)->duelCapacity == 2);
        CHECK(b.Remove(13) && !b.Remove(13) && b.Size() == 5);
        CHECK(b.Add(13, 0) && b.Find(13)->state == GuardState::Bound);   // respawned by the instance
        b.Clear();
        CHECK(b.Size() == 0 && !b.Find(11));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Duels (F44-F46, ruling 36)
    // ----------------------------------------------------------------------------------------------------------------

    void TestDuelStartAndCapacity()
    {
        DuelBook d;
        CHECK(d.LengthMs() == 30000 && DuelBook(0).LengthMs() == 30000);
        CHECK(d.Start(0, 500, 0) == 0 && d.Start(11, 0, 0) == 0 && d.Start(11, 11, 0) == 0);
        std::uint32_t const a = d.Start(11, 501, 1000);
        CHECK(a != 0 && d.ById(a)->slot == 0 && d.Dueling(11) && d.DuelsOf(11) == 1);
        CHECK(d.Start(11, 502, 1000) == 0);                     // one at a time
        CHECK(d.Start(12, 501, 1000) == 0);                     // a rioter fights one guard
        // Hamhock's guard: two at once, the second on ring slot 1
        std::uint32_t const h1 = d.Start(41, 511, 2000, 2);
        std::uint32_t const h2 = d.Start(41, 512, 2500, 2);
        CHECK(h1 && h2 && d.ById(h1)->slot == 0 && d.ById(h2)->slot == 1);
        CHECK(d.Start(41, 513, 2500, 2) == 0 && !d.FreeSlot(41, 2));
        CHECK(d.EndByRioter(511).has_value() && *d.FreeSlot(41, 2) == 0);
        std::uint32_t const h3 = d.Start(41, 513, 3000, 2);
        CHECK(h3 && d.ById(h3)->slot == 0);                     // the freed ring slot again
        CHECK(!d.EndByRioter(511).has_value());
        CHECK(d.ByRioter(512)->guard == 41 && !d.ByRioter(999));
        CHECK(d.Of(41).size() == 2 && d.Of(41).front().rioter == 512);
        std::vector<Duel> const ended = d.EndByGuard(41);
        CHECK(ended.size() == 2 && !d.Dueling(41) && d.Size() == 1);
        d.Clear();
        CHECK(d.Size() == 0 && d.OldestRioter() == 0 && !d.Oldest());
    }

    void TestDuelTimerAndOldest()
    {
        DuelBook d;
        std::uint32_t const a = d.Start(11, 501, 0);
        std::uint32_t const b = d.Start(12, 502, 5000);
        std::uint32_t const c = d.Start(13, 503, 5000);
        CHECK(d.Oldest()->id == a && d.OldestRioter() == 501);
        CHECK(d.LeftMs(a, 0) == 30000 && d.LeftMs(a, 29999) == 1 && d.LeftMs(a, 30000) == 0);
        CHECK(d.LeftMs(999, 0) == 0);
        // a player kills the oldest rioter at 29.9 s: guard 11 lives, the kill order moves to the next oldest
        CHECK(d.Expired(29900).empty());
        CHECK(d.EndByRioter(501)->guard == 11);
        CHECK(d.OldestRioter() == 502);                         // equal starts: the one started first
        // 35 s: both remaining duels reach 30 s together, oldest first
        CHECK(d.Expired(34999).empty());
        std::vector<Duel> const out = d.Expired(35000);
        CHECK(out.size() == 2 && out[0].id == b && out[1].id == c);
        CHECK(d.Size() == 0 && d.OldestRioter() == 0);
        // a guard takes a new rioter after his duel ends: a fresh 30 s
        std::uint32_t const e = d.Start(11, 504, 40000);
        CHECK(d.LeftMs(e, 40000) == 30000 && d.Expired(69999).empty() && d.Expired(70000).size() == 1);
        // a shorter book (tests, a tuning switch)
        DuelBook shortBook(10000);
        shortBook.Start(1, 2, 0);
        CHECK(shortBook.Expired(10000).size() == 1);
    }

    // Rule 43: one rioter per guard first, then the nearest, then the lowest key; a capacity-2 guard takes a second
    // only when every other guard holds one.
    void TestPickDuelGuard()
    {
        DuelBook d;
        std::vector<DuelCandidate> const c{ { 11, 1, 9.f }, { 12, 1, 4.f }, { 41, 2, 6.f }, { 13, 1, 4.f } };
        CHECK(PickDuelGuard(c, d) == 12);                       // nearest; 12 before 13 (lower key at equal range)
        d.Start(12, 501, 0);
        CHECK(PickDuelGuard(c, d) == 13);
        d.Start(13, 502, 0);
        CHECK(PickDuelGuard(c, d) == 41);
        d.Start(41, 503, 0, 2);
        CHECK(PickDuelGuard(c, d) == 11);                       // 41 has room but already one duel
        d.Start(11, 504, 0);
        CHECK(PickDuelGuard(c, d) == 41);                       // the second duel
        d.Start(41, 505, 0, 2);
        CHECK(PickDuelGuard(c, d) == 0);                        // nobody has room
        CHECK(PickDuelGuard(std::vector<DuelCandidate>{}, d) == 0);
        CHECK(PickDuelGuard(std::vector<DuelCandidate>{ { 0, 1, 1.f } }, DuelBook()) == 0);
    }

    // HM3: 190 per s; TG5: 45 / 625 per s. The clock pays whole seconds.
    void TestHitClock()
    {
        HitClock h;
        CHECK(h.Advance(400) == 0 && h.Advance(400) == 0 && h.Advance(400) == 1);
        CHECK(h.Advance(2500) == 2);                            // 200 carried + 2500 = 2.7 s
        std::uint32_t total = 0;
        for (int i = 0; i < 600; ++i)
            total += h.Advance(50);                             // 30 s at 50 ms ticks
        CHECK(total == 30 || total == 31);
        h.Reset();
        CHECK(h.Advance(999) == 0 && h.Advance(1) == 1);
        CHECK(HitClock(0).PeriodMs() == 1000);
    }

    // R-1-FW M-1 / R-1-BZ M2: the freed guards never carry a fight the group has left.
    void TestWipeRule()
    {
        // The roster: hits and auto-engage stop only for a shielded owner with no player-side unit left.
        CHECK(GuardsHoldOff(true, true, false));
        CHECK(!GuardsHoldOff(true, true, true));      // the group still fights
        CHECK(!GuardsHoldOff(true, false, false));    // the owner is not a named boss
        CHECK(!GuardsHoldOff(false, true, false));    // opted out

        // The arena guard: who keeps a boss fighting.
        FightUnit const guardInside{ .alive = true, .playerSide = false, .inside = true };
        FightUnit const playerOutside{ .alive = true, .playerSide = true, .inside = false };
        FightUnit const petInside{ .alive = true, .playerSide = true, .inside = true };
        FightUnit const deadPlayer{ .alive = false, .playerSide = true, .inside = true };
        // The old rule (every caller before the Stockade): a guard inside keeps him there.
        CHECK(KeepsFight(guardInside, false, true));
        CHECK(!KeepsFight(playerOutside, false, true));
        // The Stockade rule: only the group counts.
        CHECK(!KeepsFight(guardInside, true, true));
        CHECK(KeepsFight(petInside, true, true));
        CHECK(!KeepsFight(deadPlayer, true, true) && !KeepsFight(deadPlayer, false, false));
        // No-players (inside or out): a player off the arena still keeps the fight; a full wipe with guards does not.
        CHECK(AnyKeepsFight({ guardInside, playerOutside }, true, false));
        CHECK(!AnyKeepsFight({ guardInside, guardInside, deadPlayer }, true, false));
        CHECK(AnyKeepsFight({ guardInside, deadPlayer }, false, false));     // the old rule: the scenario of M-1
        CHECK(!AnyKeepsFight({}, true, false));

        // The timer: the Stockade's 2 s at the guard's 250 ms checks.
        EmptyFightTimer t;
        for (int i = 0; i < 7; ++i)
            CHECK(!t.Update(false, 250, 2000));
        CHECK(t.EmptyMs() == 1750);
        CHECK(!t.Update(true, 250, 2000) && t.EmptyMs() == 0);  // someone came back: starts over
        bool fired = false;
        for (int i = 0; i < 8; ++i)
            fired = t.Update(false, 250, 2000);
        CHECK(fired && t.EmptyMs() == 0);                       // fires at 2 s and starts over
        EmptyFightTimer off;
        CHECK(!off.Update(false, 60000, 0));                    // limit 0: never
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lanterns (F53, F54, section 7 #23 A)
    // ----------------------------------------------------------------------------------------------------------------

    void TestLanternBook()
    {
        LanternBook b;
        b.Upsert(0, { 0.f, 0.f });
        CHECK(b.Size() == 0);
        b.Upsert(1, { 0.f, 0.f });
        b.Upsert(2, { 8.f, 0.f }, kLanternWideRadiusYd);        // Dextren's guard: 8 yd
        b.Upsert(3, { 30.f, 0.f });
        CHECK(b.Size() == 3 && b.Usable(1, 0) && b.Find(2)->radius == 8.f);
        // light at a spot: the nearest usable center holding it
        CHECK(b.LightAt({ 3.f, 0.f }, 0) == 1);
        CHECK(b.LightAt({ 5.f, 0.f }, 0) == 2);                 // in both: 2 is nearer (3 yd against 5)
        CHECK(b.LightAt({ 15.f, 0.f }, 0) == 2 && !b.InLight({ 20.f, 0.f }, 0));
        // the Flurry: dark 6 s, the later end kept
        CHECK(b.Darken(2, 1000));
        CHECK(!b.Usable(2, 6999) && b.Usable(2, 7000));
        CHECK(LanternBook::Dark(*b.Find(2), 1000) && !LanternBook::Dark(*b.Find(2), 7000));
        CHECK(b.LightAt({ 5.f, 0.f }, 2000) == 1 && b.LightAt({ 15.f, 0.f }, 2000) == 0);
        CHECK(b.Darken(2, 5000, 1000) && !b.Usable(2, 6999));   // a shorter later darken does not shorten it
        CHECK(b.Darken(2, 5000, 4000) && !b.Usable(2, 8999) && b.Usable(2, 9000));
        // the guard moves: the light moves with him
        b.Upsert(3, { 40.f, 0.f });
        CHECK(b.Size() == 3 && b.LightAt({ 38.f, 0.f }, 0) == 3);
        // a dead guard's lantern is never usable and cannot be darkened
        CHECK(b.SetAlive(1, false) && !b.SetAlive(1, false));
        CHECK(!b.Usable(1, 0) && !b.Darken(1, 0) && !LanternBook::Dark(*b.Find(1), 0));
        CHECK(b.UsableNow(20000).size() == 2 && b.UsableNow(3000).size() == 1);
        CHECK(!b.Darken(77, 0) && b.Remove(3) && !b.Remove(3) && b.Size() == 2);
    }

    // Five players, the tank and two melee with the tank, the healer and a ranged spread by the cap.
    void TestAssignBasics()
    {
        std::vector<Lantern> const lanterns{
            { 101, { 0.f, 0.f }, 5.f, true, 0 },
            { 102, { 12.f, 0.f }, 5.f, true, 0 },
            { 103, { 0.f, 12.f }, 5.f, true, 0 },
        };
        std::vector<LanternSeeker> const players{
            { 1, { 10.f, 1.f }, LanternRole::Tank },
            { 2, { 11.f, -1.f }, LanternRole::Melee },
            { 3, { 9.f, 2.f }, LanternRole::Melee },
            { 4, { 9.f, 3.f }, LanternRole::Other },            // the healer, near the tank's lantern
            { 5, { 1.f, 10.f }, LanternRole::Other },
        };
        Vec2 const boss{ 13.f, 1.f };
        LanternMap const a = AssignLanterns(players, lanterns, boss, {});
        CHECK(a.size() == 5);
        CHECK(a.at(1) == 102 && a.at(2) == 102 && a.at(3) == 102); // the tank's lantern nearest the boss, melee too
        CHECK(a.at(4) == 101);                                  // 102 is full (3 >= 2): the nearest with room
        CHECK(a.at(5) == 103);
        // no limit: the healer joins the nearest
        LanternRules open;
        open.perLantern = 0;
        CHECK(AssignLanterns(players, lanterns, boss, {}, open).at(4) == 102);
        // melee not tied to the tank: they spread like the others
        LanternRules loose;
        loose.meleeWithTank = false;
        LanternMap const l = AssignLanterns(players, lanterns, boss, {}, loose);
        CHECK(l.at(2) == 102 && l.at(3) == 101 && l.at(4) == 101);
        // no usable lantern: nobody has light
        CHECK(AssignLanterns(players, std::vector<Lantern>{}, boss, {}).empty());
        // no tank alive: melee are placed as the others
        std::vector<LanternSeeker> const noTank(players.begin() + 1, players.end());
        LanternMap const n = AssignLanterns(noTank, lanterns, boss, {});
        CHECK(n.size() == 4 && n.at(2) == 102 && n.at(3) == 102 && n.at(4) == 101);
        // a zero key is skipped
        std::vector<LanternSeeker> const zero{ { 0, { 0.f, 0.f }, LanternRole::Other } };
        CHECK(AssignLanterns(zero, lanterns, boss, {}).empty());
    }

    // F54: the tank keeps his lantern through a dash unless another is more than 3 yd nearer the boss.
    void TestTankHysteresis()
    {
        std::vector<Lantern> const lanterns{
            { 101, { 0.f, 0.f }, 5.f, true, 0 },
            { 102, { 10.f, 0.f }, 5.f, true, 0 },
        };
        std::vector<LanternSeeker> const tank{ { 1, { 0.f, 0.f }, LanternRole::Tank } };
        LanternMap prev{ { 1, 101 } };
        // the boss at 6: 101 is 6 yd off, 102 4 yd: within 3 yd, keep
        CHECK(AssignLanterns(tank, lanterns, { 6.f, 0.f }, prev).at(1) == 101);
        // the boss at 7: 7 against 3, more than 3 yd nearer: move
        CHECK(AssignLanterns(tank, lanterns, { 7.f, 0.f }, prev).at(1) == 102);
        // no previous: the nearest outright
        CHECK(AssignLanterns(tank, lanterns, { 6.f, 0.f }, {}).at(1) == 102);
        // the previous lantern went dark (not in the usable list): the nearest
        std::vector<Lantern> const only102{ lanterns[1] };
        CHECK(AssignLanterns(tank, only102, { 0.f, 0.f }, prev).at(1) == 102);
    }

    // No churn: a player stays while his lantern is usable and under the cap; a dark or dead lantern re-sends its
    // players at once, and only them.
    void TestStabilityAndReassign()
    {
        LanternBook book;
        for (std::uint64_t k = 0; k < 4; ++k)
            book.Upsert(201 + k, { 10.f * static_cast<float>(k), 0.f });
        std::vector<LanternSeeker> players{
            { 1, { 0.f, 0.f }, LanternRole::Tank },
            { 4, { 9.f, 0.f }, LanternRole::Other },
            { 5, { 21.f, 0.f }, LanternRole::Other },
        };
        Vec2 const boss{ 1.f, 0.f };
        LanternMap a = AssignLanterns(players, book.UsableNow(0), boss, {});
        CHECK(a.at(1) == 201 && a.at(4) == 202 && a.at(5) == 203);
        // players drift toward other lanterns: nobody moves (their lanterns hold)
        players[1].at = { 19.f, 0.f };
        players[2].at = { 29.f, 0.f };
        LanternMap b = AssignLanterns(players, book.UsableNow(100), boss, a);
        CHECK(b == a && ChangedPlayers(a, b).empty());
        // the Flurry darkens 203: player 5 is re-sent (to the nearest: 204), the others stay
        CHECK(book.Darken(203, 100));
        LanternMap c = AssignLanterns(players, book.UsableNow(200), boss, b);
        CHECK(c.at(1) == 201 && c.at(4) == 202 && c.at(5) == 204);
        CHECK((ChangedPlayers(b, c) == std::vector<LanternKey>{ 5 }));
        // relit: player 5 stays at 204 (no churn back)
        LanternMap d = AssignLanterns(players, book.UsableNow(6200), boss, c);
        CHECK(d == c);
        // 202's guard dies: player 4 to the nearest usable with room
        book.SetAlive(202, false);
        LanternMap e = AssignLanterns(players, book.UsableNow(6300), boss, d);
        CHECK(e.at(4) == 203 && e.at(5) == 204 && e.at(1) == 201);
        // every assigned lantern is usable in the same book (the assigner and the protect list read one truth)
        for (auto const& [player, lantern] : e)
            CHECK(book.Usable(lantern, 6300));
        // the carriers per lantern
        auto const byLantern = CarriersByLantern(e);
        CHECK(byLantern.size() == 3 && byLantern.at(201) == std::vector<LanternKey>{ 1 });
        // a player who left: changed (absent)
        LanternMap f = e;
        f.erase(5);
        CHECK((ChangedPlayers(e, f) == std::vector<LanternKey>{ 5 }));
    }

    // The hard mode at 20%: twelve lanterns round the hall, the Flurry darkens a 90 degree slice; five players all
    // stand in usable light, the tank's at the boss, none sent to a dark one, and the cap holds while room exists.
    void TestTwelveLanterns()
    {
        LanternBook book;
        Vec2 const center{ 105.1f, -106.1f };
        for (int i = 0; i < 12; ++i)
        {
            float const o = kTwoPi * static_cast<float>(i) / 12.f;
            book.Upsert(300 + static_cast<std::uint64_t>(i), Advance(center, o, 10.f), i < 3 ? 8.f : 5.f);
        }
        Vec2 const boss = Advance(center, 0.f, 6.f);
        std::vector<LanternSeeker> const players{
            { 1, Advance(center, 0.f, 7.f), LanternRole::Tank },
            { 2, Advance(center, 0.2f, 7.f), LanternRole::Melee },
            { 3, Advance(center, 2.f, 9.f), LanternRole::Other },
            { 4, Advance(center, 3.f, 9.f), LanternRole::Other },
            { 5, Advance(center, 4.f, 9.f), LanternRole::Other },
        };
        LanternMap a = AssignLanterns(players, book.UsableNow(0), boss, {});
        CHECK(a.size() == 5 && a.at(1) == 300 && a.at(2) == 300);
        // the Flurry faces the tank's bearing: lanterns 11, 0, 1 dark
        for (std::uint64_t k : { 311u, 300u, 301u })
            CHECK(book.Darken(k, 1000));
        LanternMap b = AssignLanterns(players, book.UsableNow(1000), boss, a);
        CHECK(b.size() == 5);
        for (auto const& [player, lantern] : b)
        {
            CHECK(book.Usable(lantern, 1000));
            CHECK(lantern != 300 && lantern != 301 && lantern != 311);
        }
        CHECK(b.at(2) == b.at(1));                              // melee still with the tank
        std::map<LanternKey, int> load;
        for (auto const& [player, lantern] : b)
            ++load[lantern];
        for (auto const& [lantern, n] : load)
            CHECK(n <= 2 || lantern == b.at(1));
        // every lantern dead but one: everyone shares it
        for (std::uint64_t k = 300; k < 312; ++k)
            if (k != 306)
                book.SetAlive(k, false);
        LanternMap c = AssignLanterns(players, book.UsableNow(9000), boss, b);
        CHECK(c.size() == 5);
        for (auto const& [player, lantern] : c)
            CHECK(lantern == 306);
    }
}

int main()
{
    TestKamTrails();
    TestNearestOnTrail();
    TestTrailWalkOrders();
    TestTrailWalkTiming();
    TestGuardBook();
    TestDuelStartAndCapacity();
    TestDuelTimerAndOldest();
    TestPickDuelGuard();
    TestHitClock();
    TestWipeRule();
    TestLanternBook();
    TestAssignBasics();
    TestTankHysteresis();
    TestStabilityAndReassign();
    TestTwelveLanterns();
    return Report("kit_stockade_test");
}

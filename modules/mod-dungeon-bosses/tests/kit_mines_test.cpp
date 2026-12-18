// Host tests for the shared dungeon kit's two-ring mines (Gnomeregan WP-KT-G, F42; SP MT5, MT14):
// DungeonKitMineLogic.h (MineRings, InBlast, MineBook, BlastHeat); Maraudon KT-MAR (F80, section 7 #8 A): the moving
// mines and the field's rules (DigStep, DiggersWithin, ChainTargets, MineDwell, MineDig), a heroic sequence over N
// cycles (B12: Bombs lay, a dig gathers, a chain clears), and pins on TwoRingMines::Dig and MineField.
#include "DungeonKitMineLogic.h"
#include "check.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace DungeonKit;

namespace
{
    void TestRings()
    {
        CHECK((MineRings{ 3.f, 6.f }.Valid()));                     // MT5: trigger 3 yd, blast 6 yd
        CHECK((MineRings{ 3.f, 3.f }.Valid()));                     // the registry's one-ring mine
        CHECK(!(MineRings{ 6.f, 3.f }.Valid()));
        CHECK(!(MineRings{ 0.f, 6.f }.Valid()));
    }

    // Everyone inside the blast ring is hit, not only who set it off; the height band keeps other floors out.
    void TestBlast()
    {
        Vec2 const mine{ -531.f, 670.f };
        float const z = -326.5f;
        CHECK(InBlast(mine, z, { -531.f, 670.f }, z, 6.f, 6.f));
        CHECK(InBlast(mine, z, { -525.f, 670.f }, z, 6.f, 6.f));             // the edge
        CHECK(InBlast(mine, z, { -527.f, 673.f }, z + 2.f, 6.f, 6.f));        // 5 yd: the blast, not the trigger
        CHECK(!InBlast(mine, z, { -524.9f, 670.f }, z, 6.f, 6.f));
        CHECK(!InBlast(mine, z, { -531.f, 670.f }, z + 6.5f, 6.f, 6.f));
        CHECK(InBlast(mine, z, { -531.f, 670.f }, z - 6.f, 6.f, 6.f));
    }

    void TestBook()
    {
        MineBook b;
        b.Add(1, 0, 3000, 45000);                                   // normal: arms in 3 s, 45 s life
        b.Add(2, 1000, 3000, 60000);                                // heroic: 60 s
        b.Add(3, 2000, 3000, 0);                                    // no life
        CHECK(b.Count() == 3 && b.Has(2) && !b.Has(4));
        CHECK(!b.Armed(1, 2999) && b.Armed(1, 3000));
        CHECK(b.ArmedCount(3999) == 1 && b.ArmedCount(4000) == 2 && b.ArmedCount(5000) == 3);
        CHECK(!b.Armed(9, 100000));

        // MT14: the Detonator sets off the armed mines only (every one on request); oldest first.
        CHECK(b.Detonations(3500, true) == (std::vector<std::uint32_t>{ 1 }));
        CHECK(b.Detonations(3500, false) == (std::vector<std::uint32_t>{ 1, 2, 3 }));
        CHECK(b.Detonations(5000, true) == (std::vector<std::uint32_t>{ 1, 2, 3 }));

        // Lives run out without a blast; a mine with no life never does.
        CHECK(b.Expired(44999).empty());
        CHECK(b.Expired(45000) == (std::vector<std::uint32_t>{ 1 }));
        CHECK(b.Expired(70000) == (std::vector<std::uint32_t>{ 1, 2 }));
        CHECK(b.Remove(1) && !b.Remove(1));
        CHECK(b.Ids() == (std::vector<std::uint32_t>{ 2, 3 }));

        // Re-adding an id replaces it (its clocks restart).
        b.Add(2, 10000, 3000, 1000);
        CHECK(b.Count() == 2 && !b.Armed(2, 12000) && b.Expired(11000) == (std::vector<std::uint32_t>{ 2 }));
        CHECK(b.ArmAt(2) == 13000u && !b.ArmAt(9).has_value());
        b.Clear();
        CHECK(b.Count() == 0 && b.Detonations(0, false).empty());
    }

    // GN2 A: the bots' blast rings are hot only over a detonator's bar (plus the slack), on the mines it sets off.
    void TestHeat()
    {
        BlastHeat h;
        CHECK(!h.Live(0) && h.LeftMs(0) == 0 && !h.Covers(0, 0));     // cold until a bar starts
        h.Arm(20000, 3000, 1000, true);                                 // a 3 s bar at 20 s, 1 s slack
        CHECK(h.Live(20000) && h.Live(23999) && !h.Live(24000));
        CHECK(h.LeftMs(20000) == 4000 && h.LeftMs(23500) == 500 && h.LeftMs(24000) == 0);
        CHECK(h.Covers(5000, 20000));                                   // armed long ago
        CHECK(!h.Covers(std::nullopt, 20000));                          // RF7 N5: an unknown mine is never covered
        // RF7 I1: a hot ring resolves at the land, whenever it registers, and stays hot past the window's end.
        for (std::uint32_t now : { 20000u, 21234u, 22999u })
        {
            BlastHeat::RingTiming const t = h.RingAt(now, 1000);
            CHECK(now + t.warnMs == 23000);
            CHECK(t.holdMs == 2000 && now + t.warnMs + t.holdMs >= 24000);
            CHECK(h.LandLeftMs(now) == t.warnMs);
        }
        CHECK(h.LandLeftMs(23000) == 0 && h.RingAt(23500, 1000).warnMs == 0);  // landed: no new ring
        CHECK(h.Covers(23000, 20000));                                  // arms before the land: set off too
        CHECK(!h.Covers(23001, 20000));                                 // arms after the land: never blows
        CHECK(!h.Covers(5000, 24000));                                  // the window is over
        h.Stop();                                                       // a kick
        CHECK(!h.Live(21000) && !h.Covers(5000, 21000));
        h.Arm(40000, 3000, 1000, false);                                // every mine, armed or not
        CHECK(h.Covers(50000, 41000));
        h.Arm(60000, 3000, 1000, true);                                 // a new bar replaces the window
        CHECK(h.Live(63500) && !h.Covers(63500, 61000));
    }

    // ---- Maraudon KT-MAR (F80) ----

    bool NearV(Vec2 a, Vec2 b, float eps = 0.01f)
    {
        return std::fabs(a.x - b.x) <= eps && std::fabs(a.y - b.y) <= eps;
    }

    void TestDigStep()
    {
        Vec2 const goal{ 10.f, 0.f };
        CHECK(NearV(DigStep({ 0.f, 0.f }, goal, 3.5f, 1000), { 3.5f, 0.f }));     // 3.5 yd/s
        CHECK(NearV(DigStep({ 0.f, 0.f }, goal, 3.5f, 250), { 0.875f, 0.f }));
        CHECK(NearV(DigStep({ 9.f, 0.f }, goal, 3.5f, 1000), goal));             // never past the goal
        CHECK(NearV(DigStep({ 0.f, 0.f }, goal, 3.5f, 10000, 2.f), { 8.f, 0.f })); // stopYd
        CHECK(NearV(DigStep({ 9.f, 0.f }, goal, 3.5f, 1000, 2.f), { 9.f, 0.f }));  // already inside stopYd: stays
        CHECK(NearV(DigStep({ 0.f, 0.f }, goal, 0.f, 1000), { 0.f, 0.f }));
        CHECK(NearV(DigStep(goal, goal, 3.5f, 1000), goal));
        // diagonal: the step is along the line
        Vec2 const d = DigStep({ 0.f, 0.f }, { 3.f, 4.f }, 2.5f, 1000);
        CHECK(NearV(d, { 1.5f, 2.f }));
    }

    void TestDiggersAndChain()
    {
        std::vector<MineSpot> mines{
            { 1, { 0.f, 0.f }, 0.f, true },
            { 2, { 15.f, 0.f }, 0.f, true },
            { 3, { 20.f, 0.f }, 0.f, true },        // the edge counts
            { 4, { 21.f, 0.f }, 0.f, true },
            { 5, { 5.f, 0.f }, 0.f, false },        // arming
            { 6, { 3.f, 0.f }, 10.f, true },        // another floor
        };
        std::vector<std::uint32_t> d = DiggersWithin(mines, { 0.f, 0.f }, 0.f, 20.f, 6.f, true);
        CHECK((d == std::vector<std::uint32_t>{ 1, 2, 3 }));
        d = DiggersWithin(mines, { 0.f, 0.f }, 0.f, 20.f, 6.f, false);
        CHECK((d == std::vector<std::uint32_t>{ 1, 2, 3, 5 }));
        // Chain Reaction within 8 yd: nearest first, never the mine that blew, arming ones too unless armedOnly
        std::vector<std::uint32_t> c = ChainTargets(mines, { 0.f, 0.f }, 0.f, 8.f, 6.f, false, 1);
        CHECK((c == std::vector<std::uint32_t>{ 5 }));
        c = ChainTargets(mines, { 14.f, 0.f }, 0.f, 8.f, 6.f, false, 0);
        CHECK((c == std::vector<std::uint32_t>{ 2, 3, 4 }));
        c = ChainTargets(mines, { 0.f, 0.f }, 0.f, 8.f, 6.f, true, 1);
        CHECK(c.empty());
        CHECK(ChainTargets(mines, { 0.f, 0.f }, 0.f, 0.f, 6.f, false, 0).empty());   // normal: no chains
    }

    void TestDwellAndDig()
    {
        MineDwell w;
        CHECK(w.Step(1, true, 250, 0));             // grace 0: at once
        CHECK(!w.Step(2, true, 250, 500));          // first poll inside: 0 ms
        CHECK(!w.Step(2, true, 250, 500));          // 250
        CHECK(w.Step(2, true, 250, 500));           // 500: off
        CHECK(!w.Step(3, true, 250, 500));
        CHECK(!w.Step(3, false, 250, 500));         // stepped out: reset
        CHECK(!w.Step(3, true, 250, 500) && !w.Step(3, true, 250, 500));
        w.Forget(3);
        CHECK(w.Count() == 2);
        w.Clear();
        CHECK(w.Count() == 0);

        MineDig dig;
        CHECK(!dig.Live(0) && !dig.Digging(1));
        dig.Begin({ 1, 2, 3 }, 10000, 8000, 3.5f);
        CHECK(dig.Live(10000) && dig.Digging(2) && !dig.Digging(4) && dig.Speed() == 3.5f);
        dig.Drop(2);                                // blew up on the way
        CHECK(!dig.Digging(2) && dig.Ids().size() == 2);
        CHECK(dig.Live(17999) && !dig.Live(18000) && !dig.Digging(1));   // the beacon's 8 s
        dig.Begin({ 7 }, 0, 0, 3.5f, 1.f);          // 0: until Stop
        CHECK(dig.Live(600000) && dig.StopYd() == 1.f);
        dig.Stop();
        CHECK(!dig.Live(600000));
    }

    // B12 over N cycles: heroic Gizlock (rulings 8, section 7 #8 A). Every 12 s a Bomb lays 3 mines 6-8 yd round a
    // player; every 25 s a dig pulls the armed mines within 20 yd at 3.5 yd/s for 8 s onto the marked player, where a
    // mine within 3 yd goes off and chains within 8 yd. The field never counts against a cap; the chain clears clumps.
    void TestHeroicSequence()
    {
        MineBook book;
        std::vector<MineSpot> field;
        MineDig dig;
        std::uint32_t nextId = 1;
        std::uint32_t blown = 0;
        std::uint32_t peak = 0;
        Vec2 const marked{ 0.f, 0.f };
        std::uint32_t const step = 250;
        for (std::uint32_t now = 0; now <= 120000; now += step)
        {
            if (now % 12000 == 0 && now)
                for (int k = 0; k < 3; ++k)
                {
                    float const a = float(nextId) * 2.1f;
                    MineSpot m{ nextId, { 12.f + 7.f * std::cos(a), 7.f * std::sin(a) }, 0.f, false };
                    book.Add(nextId, now, 3000, 0);
                    field.push_back(m);
                    ++nextId;
                }
            for (MineSpot& m : field)
                m.armed = book.Armed(m.id, now);
            if (now % 25000 == 0 && now)
                dig.Begin(DiggersWithin(field, marked, 0.f, 20.f, 6.f, true), now, 8000, 3.5f);
            if (dig.Live(now))
                for (MineSpot& m : field)
                    if (dig.Digging(m.id))
                        m.at = DigStep(m.at, marked, dig.Speed(), step);
            // the marked player trips a mine within 3 yd; it chains within 8 yd (one ring per tick)
            std::vector<std::uint32_t> wave;
            for (MineSpot const& m : field)
                if (m.armed && InBlast(m.at, 0.f, marked, 0.f, 3.f, 6.f))
                {
                    wave.push_back(m.id);
                    break;
                }
            while (!wave.empty())
            {
                std::vector<std::uint32_t> next;
                for (std::uint32_t id : wave)
                {
                    auto it = std::find_if(field.begin(), field.end(), [id](MineSpot const& m) { return m.id == id; });
                    if (it == field.end())
                        continue;
                    MineSpot const gone = *it;
                    field.erase(it);
                    book.Remove(id);
                    dig.Drop(id);
                    ++blown;
                    for (std::uint32_t o : ChainTargets(field, gone.at, 0.f, 8.f, 6.f, false, id))
                        if (std::find(next.begin(), next.end(), o) == next.end())
                            next.push_back(o);
                }
                wave = next;
            }
            peak = std::max<std::uint32_t>(peak, std::uint32_t(field.size()));
            CHECK(book.Count() == field.size());
        }
        CHECK(nextId - 1 == 30);                    // 10 Bombs x 3 by 2 min
        CHECK(blown > 0);                           // the digs gathered mines onto the mark and they chained
        CHECK(peak <= 30);
    }

    void TestEngineSources()
    {
        std::filesystem::path const kit = std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Kit";
        auto read = [](std::filesystem::path const& p)
        {
            std::ifstream in(p);
            std::stringstream t;
            t << in.rdbuf();
            return t.str();
        };
        std::string const mines = read(kit / "DungeonKitMines.cpp");
        std::string const field = read(kit / "DungeonKitMineField.cpp");
        std::string const fieldH = read(kit / "DungeonKitMineField.h");
        CHECK(!mines.empty() && !field.empty() && !fieldH.empty());
        // Move keeps the arming time it has left; the dig steps after the blasts
        CHECK(mines.find("uint32 const armLeft = armAt && *armAt > _nowMs ? *armAt - _nowMs : 0;")
            != std::string::npos);
        CHECK(mines.find("StepDig(owner, diff);") > mines.find("for (uint32 const id : _book.Expired(_nowMs))"));
        // a mine that blew leaves the dig
        CHECK(mines.find("_dig.Drop(id);") != std::string::npos && field.find("_dig.Drop(id);") != std::string::npos);
        // the field is ONE ZoneSet; circles move by remove + add; nothing shows by default
        CHECK(field.find("Mechanic::ZoneSet(owner, setSpec)") != std::string::npos);
        CHECK(field.find("Mechanic::ZoneSetRemove(owner, _set, e.circle);") != std::string::npos);
        CHECK(fieldH.find("bool rings = false;") != std::string::npos);
        // the chain waits for the next Update (never inside a callback, one ring per update)
        std::size_t const update = field.find("void MineField::Update");
        CHECK(update != std::string::npos && field.find("chain.swap(_chain);", update) != std::string::npos);
        CHECK(field.find("_chain.push_back(other);") != std::string::npos);
        // engine order (M16): chain, lives, poll, dig
        std::size_t const chain = field.find("chain.swap(_chain);", update);
        std::size_t const lives = field.find("_book.Expired(_nowMs)", update);
        std::size_t const poll = field.find("Poll(owner);", update);
        std::size_t const digStep = field.find("StepDig(owner, diff);", update);
        CHECK(chain < lives && lives < poll && poll < digStep);
    }
}

int main()
{
    TestRings();
    TestBlast();
    TestBook();
    TestHeat();
    TestDigStep();
    TestDiggersAndChain();
    TestDwellAndDig();
    TestHeroicSequence();
    TestEngineSources();
    return Report("kit_mines_test");
}

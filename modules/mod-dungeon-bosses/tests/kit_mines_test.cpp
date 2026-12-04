// Host tests for the shared dungeon kit's two-ring mines (Gnomeregan WP-KT-G, F42; SP MT5, MT14):
// DungeonKitMineLogic.h (MineRings, InBlast, MineBook, BlastHeat).
#include "DungeonKitMineLogic.h"
#include "check.h"
#include <cstdint>
#include <optional>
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
}

int main()
{
    TestRings();
    TestBlast();
    TestBook();
    TestHeat();
    return Report("kit_mines_test");
}

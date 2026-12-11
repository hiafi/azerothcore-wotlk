// Host tests for the shared kit's touches (Blackfathom Deeps KT-BFD, F52 and F55): DungeonKitTouchLogic.h's
// PickTouches (Kelris's drifting nightmares touched by dreamers) and OccupancyLatch (the heroic light that lights its
// dream twin only while occupied), and the engine file's pins (dreamers only, the add stands up awake, the twin is
// dark at Stop).
#include "DungeonKitTouchLogic.h"
#include "check.h"
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace DungeonKit;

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

    void TestPickTouches()
    {
        // two 4 yd nightmares, three dreamers
        std::vector<TouchBody> const bodies{ { { 0.f, 0.f }, 0.f, 4.f }, { { 10.f, 0.f }, 0.f, 4.f } };
        std::vector<TouchPoint> points{ { { 3.f, 0.f }, 0.f, 0.f }, { { 20.f, 0.f }, 0.f, 0.f },
            { { 10.f, 3.9f }, 0.f, 0.f } };
        std::vector<TouchHit> hits = PickTouches(bodies, points, 6.f);
        CHECK(hits.size() == 2);
        if (hits.size() == 2)
        {
            CHECK(hits[0].body == 0 && hits[0].point == 0);         // 3 yd: the nearest pair first
            CHECK(hits[1].body == 1 && hits[1].point == 2);         // 3.9 yd
        }
        // the edge counts; just past it does not
        points = { { { 4.f, 0.f }, 0.f, 0.f } };
        CHECK(PickTouches(bodies, points, 6.f).size() == 1);
        points = { { { 4.1f, 0.f }, 0.f, 0.f } };
        CHECK(PickTouches(bodies, points, 6.f).empty());
        // the player's own reach adds
        points = { { { 4.4f, 0.f }, 0.f, 0.5f } };
        CHECK(PickTouches(bodies, points, 6.f).size() == 1);
        // another floor (the z band) never touches
        points = { { { 1.f, 0.f }, 7.f, 0.f } };
        CHECK(PickTouches(bodies, points, 6.f).empty());
        // one player between both: one touch a poll (the nearer body), or both without onePerPoint
        points = { { { 5.5f, 0.f }, 0.f, 0.f } };
        std::vector<TouchBody> const wide{ { { 0.f, 0.f }, 0.f, 6.f }, { { 10.f, 0.f }, 0.f, 6.f } };
        hits = PickTouches(wide, points, 6.f);
        CHECK(hits.size() == 1 && hits[0].body == 1);               // 4.5 yd beats 5.5
        CHECK(PickTouches(wide, points, 6.f, false).size() == 2);
        // two players on one body: it is touched once, by the nearer
        points = { { { 2.f, 0.f }, 0.f, 0.f }, { { 1.f, 0.f }, 0.f, 0.f } };
        hits = PickTouches(bodies, points, 6.f);
        CHECK(hits.size() == 1 && hits[0].point == 1);
        CHECK(PickTouches({}, points, 6.f).empty() && PickTouches(bodies, {}, 6.f).empty());
    }

    void TestOccupancy()
    {
        // lit at once, dark after 500 ms empty; a step off and back within the window keeps it lit
        OccupancyLatch latch(0, 500);
        CHECK(!latch.Lit());
        CHECK(latch.Update(false, 250) == OccupancyChange::None);
        CHECK(latch.Update(true, 250) == OccupancyChange::Lit && latch.Lit() && latch.Lights() == 1);
        CHECK(latch.Update(true, 250) == OccupancyChange::None);
        CHECK(latch.Update(false, 250) == OccupancyChange::None && latch.Lit());
        CHECK(latch.Update(true, 250) == OccupancyChange::None && latch.Lit());     // back on: still lit
        CHECK(latch.Update(false, 250) == OccupancyChange::None);
        CHECK(latch.Update(false, 250) == OccupancyChange::Dark && !latch.Lit());
        CHECK(latch.Update(false, 250) == OccupancyChange::None);
        CHECK(latch.Update(true, 250) == OccupancyChange::Lit && latch.Lights() == 2);

        // lit only after a second on it
        OccupancyLatch slow(1000, 0);
        CHECK(slow.Update(true, 250) == OccupancyChange::None);
        CHECK(slow.Update(true, 500) == OccupancyChange::None);
        CHECK(slow.Update(false, 250) == OccupancyChange::None);                    // stepping off restarts it
        CHECK(slow.Update(true, 750) == OccupancyChange::None);
        CHECK(slow.Update(true, 250) == OccupancyChange::Lit);
        CHECK(slow.Update(false, 1) == OccupancyChange::Dark);                      // dark at once (0)
        slow.Reset();
        CHECK(!slow.Lit() && slow.Lights() == 0);
    }

    void TestEngineSource()
    {
        std::filesystem::path const kit = std::filesystem::path(__FILE__).parent_path().parent_path() / "src" / "Kit";
        std::string const cpp = ReadFile(kit / "DungeonKitTouch.cpp");
        CHECK(!cpp.empty());
        // F52: only dreamers touch a dream unit; the add stands up awake where it was, after the dream unit goes
        CHECK(Count(cpp, "return IsDreaming(who) && (!base || base(who));") == 1);
        std::size_t const gone = cpp.find("unit->DespawnOrUnsummon();");
        std::size_t const add = cpp.find("TempSummon* add = owner->SummonCreature(entry, at, type, despawnMs);");
        CHECK(gone != std::string::npos && add != std::string::npos && gone < add);
        CHECK(Count(cpp, "add->SetPhaseMask(awakePhase ? awakePhase : 1, true);") == 1);
        // a consumed unit leaves the set before its callback; a cleared set stops the poll's touches
        CHECK(Count(cpp, "if (_spec.consume && !_units.erase(unitGuid))") == 1);
        CHECK(Count(cpp, "break;      // a callback cleared the set") == 1);
        // F55: a dreamer never occupies the awake spot; the twin stands in the dream phase; Stop darkens a lit twin
        CHECK(Count(cpp, "(_spec.awakeOnly && IsDreaming(player))") == 1);
        CHECK(Count(cpp, "SetPhaseMask(_spec.phaseMask, true);") == 2);
        CHECK(Count(cpp, "Darken(owner, \"stop\");") == 1);
        // the header is not part of DungeonKit.h (dungeon-local names stay theirs)
        CHECK(Count(ReadFile(kit / "DungeonKit.h"), "DungeonKitTouch.h") == 0);
        CHECK(Count(ReadFile(kit / "DungeonKit.h"), "DungeonKitLanes.h") == 0);
    }
}

int main()
{
    TestPickTouches();
    TestOccupancy();
    TestEngineSource();
    return Report("kit_touch_test");
}

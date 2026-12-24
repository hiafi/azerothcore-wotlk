// Host tests for mod-dungeon-checkpoint's release rule and reach gate, which Molten Core is the first map to use.
#include "../../mod-dungeon-checkpoint/src/dungeon_checkpoint_release.h"
#include "../src/MoltenCore/MoltenCoreRework.h"
#include "check.h"

using namespace DungeonCheckpointRelease;

namespace
{
    void TestRelease()
    {
        for (bool const raid : { false, true })
            for (bool const fight : { false, true })
            {
                // A map outside the list never holds a ghost and never raises one: the plain release does it all.
                CHECK(!HoldsGhost({ false, raid, fight }) && !RaisesGhosts({ false, raid, fight }));
                // A listed raid holds during a fight and raises outside one; a listed dungeon does neither.
                CHECK(HoldsGhost({ true, raid, fight }) == (raid && fight));
                CHECK(RaisesGhosts({ true, raid, fight }) == (raid && !fight));
            }
    }

    void TestGate()
    {
        ReachGate gate;
        CHECK(ParseGate("409:9:8", gate) && gate.mapId == 409 && gate.order == 9);
        CHECK(gate.bossSlot == MoltenCoreRework::SLOT_MAJORDOMO);
        CHECK(ParseGate("  70:3:1 ", gate) && gate.mapId == 70 && gate.order == 3 && gate.bossSlot == 1);
        for (char const* bad : { "", " ", "409", "409:9", "409:9:", "409:9:8:1", "409:9:8x", "a:9:8", "409 :9:8",
            "409::8", "-1:9:8" })
            CHECK(!ParseGate(bad, gate));

        std::vector<ReachGate> const gates{ { 409, 9, 8 } };
        CHECK(GateSlot(gates, 409, 9) == 8);
        CHECK(GateSlot(gates, 409, 8) == -1 && GateSlot(gates, 70, 9) == -1 && GateSlot({}, 409, 9) == -1);
    }
}

int main()
{
    TestRelease();
    TestGate();
    return Report("mcore_checkpoint");
}

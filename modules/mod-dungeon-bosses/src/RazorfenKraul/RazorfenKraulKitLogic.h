/*
 * mod-dungeon-bosses, Razorfen Kraul: the pure half of the build's shared patterns (handoff section 3.11, "Shared
 * patterns"; WC RETRO proposal 4 B), host-tested by tests/razorfen_kraul_kit_test.cpp. The engine half is
 * RazorfenKraulKit.h (LaneCharge, Walker, CleanSpot, SummonSet). Owned by WP-S0 until it reports, then by the
 * orchestrator (a WP asks for a change in its report).
 *
 * Promoted to the shared kit by Blackfathom Deeps KT-BFD (F80): the rules live in src/Kit/DungeonKitLaneLogic.h with
 * the same code and numbers; these are Razorfen Kraul's names for them (using-declarations, so a file that sees both
 * namespaces sees one entity). Hazard, RingCandidates and SpiralCandidates keep their names here; the kit calls them
 * CleanHazard, CleanRingCandidates and CleanSpiralCandidates.
 *
 *   H2 lane charge     LanePlanFrom (the LineStrike path cut at the navmesh raycast, W24), LaneReaches (lane >= dist
 *                      - 1), FirstReaching (the aim pick: the first candidate whose lane reaches, else the fallback),
 *                      LaneRunMs and ChargeClock (a charge that does not arrive is finished by a teleport, logged),
 *                      LaneFloorSearchZ and LaneEndZ (the run ends on the floor at the lane's end; INT, D3 and D4)
 *   H3 walker          WalkClock: Walking, Arrived, TargetGone, Stuck (no progress for a window); WalkRate (yd/s and
 *                      a slow as the engine's MOVE_RUN rate)
 *   CleanSpot (W23)    CleanFilter: one cover filter per boss (circles and lanes, a margin, the room), RingCandidates
 *                      and NearestClean for park, claim and recovery picks
 *   SummonSet (W15)    GuidSetCore: add, remove, TakeAll (a swap into a local first: a despawn callback that removes
 *                      from the set never touches the container being walked)
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_KIT_LOGIC_H

#include "DungeonKitArena.h"
#include "DungeonKitLaneLogic.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include <cstdint>
#include <vector>

namespace RazorfenKraulKit
{
    using DungeonKit::Arena;
    using DungeonKit::Vec2;

    // H2: lane charge and daze (Aggem's boars, Ramtusk's Reclaim charge, Agathelos's Gore lunge; rule 91, W24, W25)
    using DungeonKit::kLaneReachSlackYd;
    using DungeonKit::kLaneMinYd;
    using DungeonKit::LaneReaches;
    using DungeonKit::LanePlan;
    using DungeonKit::kLaneFloorMaxStepYd;
    using DungeonKit::LaneFloorSearchZ;
    using DungeonKit::LaneEndZ;
    using DungeonKit::kLaneFloorSearches;
    using DungeonKit::LaneFloorSearchZs;
    using DungeonKit::LaneExpectedEndZ;
    using DungeonKit::LaneEndZPick;
    using DungeonKit::kLaneDefaultZBandYd;
    using DungeonKit::kLaneZSlackYd;
    using DungeonKit::LaneZTolerance;
    using DungeonKit::LanePlanFrom;
    using DungeonKit::LaneAim;
    using DungeonKit::FirstReaching;
    using DungeonKit::LaneRunMs;
    using DungeonKit::ChargeStep;
    using DungeonKit::ChargeClock;

    // H3: walker to a ground object (Charlga to her pools, the hard mode's Risen, the Clots)
    using DungeonKit::kPlayerRunYdPerSec;
    using DungeonKit::WalkRate;
    using DungeonKit::WalkStep;
    using DungeonKit::WalkTuning;
    using DungeonKit::WalkClock;

    // CleanSpot (W23): one cover filter per boss, used by its park, claim and recovery picks
    using DungeonKit::kCleanMarginYd;
    using Hazard = DungeonKit::CleanHazard;
    using DungeonKit::CleanFilter;
    using DungeonKit::NearestClean;

    inline std::vector<Vec2> RingCandidates(Vec2 center, float radius, std::uint32_t count, float startAngle)
    {
        return DungeonKit::CleanRingCandidates(center, radius, count, startAngle);
    }

    inline std::vector<Vec2> SpiralCandidates(Vec2 center, float maxRadius, float step, std::uint32_t count,
        float startAngle)
    {
        return DungeonKit::CleanSpiralCandidates(center, maxRadius, step, count, startAngle);
    }

    // SummonSet (W15): the raw ids of a boss's tracked summons
    using DungeonKit::GuidSetCore;
}

#endif

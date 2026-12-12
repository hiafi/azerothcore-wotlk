/*
 * mod-dungeon-bosses, Blackfathom Deeps: the engine glue of the skeleton (WP-S0; handoff section 3.2 "Shared helpers",
 * section 3.11). The pure halves are BlackfathomDeepsRework.h (ids, rules, rooms) and BlackfathomDeepsSharedLogic.h
 * (P2, P5); the shared kit (src/Kit/) is under all of it. Owned by WP-S0 until it reports, then by the orchestrator (a
 * WP asks for a change in its report). (The handoff calls this `BlackfathomDeepsKit`; that name is KT-BFD's.)
 *
 *   NoAssist              rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before UpdateVictim() (the
 *                         template's DONT_CALL_ASSISTANCE stops only the first call). Every boss and boss add, called
 *                         qualified: `BlackfathomDeepsRework::NoAssist(me);` (tests/blackfathom_deeps_test.cpp checks
 *                         every `struct boss_` of every listed boss file).
 *   LeashOptions          the arena guard of a Blackfathom Deeps boss: the arena leash, no grips (the kit's
 *                         LeashPreset).
 *   OnBossPull            the pull line: "blackfathom-deeps-build <boss> pull health=<max> heroic=<0|1>
 *                         hardmode=<0|1>".
 *   LogFiring             a firing line: "blackfathom-deeps-build <boss> <mechanic> hp=<pct> t=<s>[ <detail>]".
 *   BoundsOf, FloorBounds the bots' hard bounds (`.Within(...)`): a slot's room (ArenaFor) with its z band (RB-80).
 *   Instance helpers      BfdInstance (the instance or nullptr off map 48 or under another script), SlotState.
 *   RandomPlayer          the "random player" of the specs: the tank included unless the spec says otherwise (rule
 *                         93); RandomPlayerRule() for PickPlayers.
 *   IsBotPlayer           a playerbot (no live socket): bots never use the Reliquary, never light a lit fire.
 *
 *   BlackfathomDeepsShared::CleanSpot   W23: the kit's cover filter (src/Kit/DungeonKitLanes.h) with the slot's room.
 *   BlackfathomDeepsShared::SummonSet, Walker, LaneCharge: the kit's (KT-BFD F62, F80), named here for the boss files.
 *   BlackfathomDeepsShared::WaterBoxWatch  P2: who is in a WaterBox and for how long (the map's live players, and
 *                         their pets when asked); Update returns the ones in the water with their dwell.
 *   BlackfathomDeepsShared::Fling / FlingToDrySpot  P2: throw a unit to a spot (MotionMaster::MoveJump; a player's
 *                         pet and guardians follow to a spot 2 yd past it, or back with PetSide::Back) or to the
 *                         nearest free dry spot of a list (PickDrySpot) [unverified in game: a jump that starts
 *                         under water].
 *   BlackfathomDeepsShared::PublishAgeLadder  P5: the ladder's priorities into the owner's descriptor (targets by
 *                         guid, oldest highest); the entries it wrote last time are replaced.
 *
 * Lambdas kept by these helpers capture guids only, never a Unit*.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_SHARED_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_SHARED_H

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKit.h"
#include "DungeonKitLanes.h"
#include "MechanicRegistry.h"
#include "ObjectGuid.h"
#include <optional>
#include <string>
#include <utility>
#include <vector>

class Creature;
class InstanceScript;
class Player;
class Unit;
class WorldObject;

namespace BlackfathomDeepsRework
{
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;

    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode = false);

    // `fightMs`: the time since the pull (the boss WP's own clock).
    void LogFiring(Creature* boss, char const* bossKey, char const* mechanic, uint32 fightMs,
        std::string const& detail = {});

    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    BossMechanics::SpotBounds FloorBounds(uint32 slot);

    InstanceScript* BfdInstance(WorldObject const* o);

    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    DungeonKit::PickRule RandomPlayerRule(float maxRange = 100.f);
    Player* RandomPlayer(Creature* me, float maxRange = 100.f);

    bool IsBotPlayer(Player const* player);
}

namespace BlackfathomDeepsShared
{
    using DungeonKit::kLaneChargePointId;
    using DungeonKit::LaneChargeSpec;
    using DungeonKit::LaneCharge;
    using DungeonKit::kWalkPointId;
    using DungeonKit::WalkSpec;
    using DungeonKit::Walker;
    using DungeonKit::SummonSet;

    // ----------------------------------------------------------------------------------------------------------------
    // CleanSpot (W23): the kit's, with the room of a Blackfathom Deeps slot
    // ----------------------------------------------------------------------------------------------------------------
    class CleanSpot : public DungeonKit::CleanSpot
    {
    public:
        explicit CleanSpot(uint32 slot, float margin = DungeonKit::kCleanMarginYd);
    };

    // ----------------------------------------------------------------------------------------------------------------
    // P2: the water box watch and the fling
    // ----------------------------------------------------------------------------------------------------------------
    struct InWaterBody
    {
        ObjectGuid guid;
        uint32 dwellMs = 0;
    };

    class WaterBoxWatch
    {
    public:
        explicit WaterBoxWatch(WaterBox box, uint32 graceMs = 1000, bool withPets = false)
            : _box(std::move(box)), _ledger(graceMs), _withPets(withPets) { }

        // Every live, attackable player of `ref`'s map (and its pet when withPets) is ticked; returns the bodies in the
        // water now with their dwell. Bodies that left the map drop out on their own (no tick means no entry).
        std::vector<InWaterBody> Update(WorldObject const* ref, uint32 diff);

        bool InBox(Unit const* unit) const;
        uint32 DwellMs(ObjectGuid guid) const { return _ledger.DwellMs(guid.GetRawValue()); }
        void Reset(ObjectGuid guid) { _ledger.Reset(guid.GetRawValue()); }
        void Clear() { _ledger.Clear(); }
        WaterBox const& Box() const { return _box; }

    private:
        WaterBox _box;
        DwellLedger _ledger;
        bool _withPets;
    };

    // Where a flung player's pet lands: 2 yd past the spot along the throw (away from the take-off), or 2 yd back
    // toward the take-off (a throw off a rock into the water, Baron's Wash: past would be on or under the shore lip).
    enum class PetSide : uint8
    {
        Past,
        Back,
    };

    // Throws `who` to `spot` (MoveJump at speedXY / speedZ). A player's pet and guardians jump to a spot 2 yd beside
    // it, on `petSide`. False when `who` cannot be moved (dead, rooted by the engine, off the map).
    bool Fling(Unit* who, Point3 const& spot, float speedXY, float speedZ, PetSide petSide = PetSide::Past);

    // Fling to the nearest free dry spot (PickDrySpot); the spot is appended to `taken`. std::nullopt (and no throw)
    // when none fits.
    std::optional<Point3> FlingToDrySpot(Unit* who, std::vector<Point3> const& drySpots, float minYd, float maxYd,
        std::vector<Point3>& taken, float spacingYd, float speedXY, float speedZ);

    // ----------------------------------------------------------------------------------------------------------------
    // P5: the age ladder into the descriptor
    // ----------------------------------------------------------------------------------------------------------------
    struct AgeLadderSpec
    {
        int8 top = 5;           // the oldest add's target priority (the boss is 0)
        int8 step = 1;
        int8 floor = 1;
        BossMechanics::Who who = BossMechanics::Who::Dps;
    };

    // Writes `ladder`'s priorities into `owner`'s descriptor as TargetEntry::ForUnit rows, replacing the rows of the
    // guids in `published` (the last call's); `published` becomes this call's list.
    void PublishAgeLadder(Unit* owner, AgeLadder const& ladder, std::vector<uint64>& published,
        AgeLadderSpec const& spec = {});
}

#endif

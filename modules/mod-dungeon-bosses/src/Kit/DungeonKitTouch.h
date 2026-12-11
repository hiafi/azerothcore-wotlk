/*
 * mod-dungeon-bosses, the shared dungeon kit (Blackfathom Deeps KT-BFD, handoff section 3.11 P3 and P9, F52 and F55):
 * touches on moving units, a dream unit that wakes as an add, and a spot that lights a dream twin while someone stands
 * on it. The pure rules are DungeonKitTouchLogic.h. Not included by DungeonKit.h: include this header.
 *
 *   MovingTouch    a set of moving units (summoned by the boss: Kelris's drifting nightmares, a roaming orb) that a
 *                  player touches by walking into one (2D radius, z band), polled every pollMs; onTouch(owner, unit,
 *                  player) once per touch. `consume` (default) takes the unit out of the set at its touch (the script
 *                  despawns or turns it); otherwise a per unit and player latch. Units that die or despawn leave the
 *                  set on their own. A stationary patch is PuddleField's (Touching), not this.
 *   DreamTouchSpec F52: a MovingTouchSpec for dream units, eligible only for dreaming players (IsDreaming: any
 *                  registered dream aura), so the awake group never touches what it cannot see.
 *   WakeAsAdd      F52: the touched dream unit leaves the dream (despawned) and an add of `entry` stands up awake at
 *                  its spot (phase awakePhase); the script then fixes it on its target (Chaser on the healer, F53).
 *   OccupancyTwin  F55 (Kelris heroic, Blind Dream): an awake spot (the light, burning in the waking world); while an
 *                  eligible awake player stands on it (OccupancyLatch debounce) its twin (a GO or a creature) stands
 *                  in the dream phase at twinAt, despawned when the spot is empty again. onLit hands the script the
 *                  twin (open its DreamJobSpec job there) and the occupant; onDark runs before the despawn (close the
 *                  job). The bots' side is the script's: a held awake Soak on the spot (DwellSoaks with Ordering:
 *                  ranged first, healer last, never the tank) as the WC lights do.
 *
 * Owned by one AI: Update from UpdateAI (also while holding for a dream), Stop / Clear from Reset, JustDied and
 * EnterEvadeMode. Lambdas capture guids or the owning AI only.
 *
 *     DungeonKit::MovingTouch _touch;                                         // Kelris's member
 *     _touch.Start(DungeonKit::DreamTouchSpec({ .radius = 4.f, .onTouch = [this](Creature* owner, Creature* n,
 *         Player* who) { if (Creature* add = DungeonKit::WakeAsAdd(owner, n, NPC_WAKING_NIGHTMARE)) Chase(add); },
 *         .dungeon = "blackfathom-deeps-build", .boss = "kelris", .name = "nightmare" }));
 *     _touch.Add(_dream.World().SummonDream(me, NPC_NIGHTMARE, spot));        // each drifting nightmare
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TOUCH_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_TOUCH_H

#include "Define.h"
#include "DungeonKitDreamLogic.h"
#include "DungeonKitTouchLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "TemporarySummon.h"
#include <functional>
#include <map>
#include <utility>
#include <vector>

class Creature;
class Player;
class WorldObject;

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // MovingTouch (P3 on moving units, F52)
    // ----------------------------------------------------------------------------------------------------------------

    struct MovingTouchSpec
    {
        float radius = 4.f;                 // a unit's touch radius (2D), plus the player's own reach below
        float playerReach = 0.f;
        float zBand = 6.f;                  // |dz| still a touch
        uint32 pollMs = 250;
        bool consume = true;                // a touched unit leaves the set
        uint32 latchMs = 3000;              // consume false: the same unit and player touch again after this
        bool onePerPlayer = true;           // a player touches at most one unit a poll
        // Who can touch besides the kit's rule (in the world, alive, no GM). Capture guids only.
        std::function<bool(Player* who)> eligible;
        // Every touch, after the poll's pick (Add, Remove and Clear are safe here). Capture guids or the owning AI.
        std::function<void(Creature* owner, Creature* unit, Player* who)> onTouch;
        char const* dungeon = "kit";        // LogMechanic: "<dungeon> <boss> <name>-touch unit=<entry> player=<name>"
        char const* boss = "touch";
        char const* name = "touch";
    };

    // F52: `spec` for dream units: only dreaming players touch (and `spec.eligible` on top).
    MovingTouchSpec DreamTouchSpec(MovingTouchSpec spec);

    class MovingTouch
    {
    public:
        void Start(MovingTouchSpec spec);
        // A unit joins the set (null or already in: false). Its radius is the spec's unless `radius` > 0.
        bool Add(Creature* unit, float radius = 0.f);
        bool Remove(ObjectGuid unit);
        void Update(Creature* owner, uint32 diff);
        // Ends the watch: forgets the set and the latches (the units stay: the owner's summon list despawns them).
        // Start again for the next one. Safe inside onTouch (the rest of the poll's touches are dropped).
        void Clear();

        bool Active() const { return _active; }
        std::size_t Count() const { return _units.size(); }
        bool Contains(ObjectGuid unit) const { return _units.count(unit) != 0; }
        uint32 Touches() const { return _touches; }

    private:
        MovingTouchSpec _spec;
        std::map<ObjectGuid, float> _units;             // unit -> its radius
        std::map<std::pair<ObjectGuid, ObjectGuid>, uint32> _latched;   // (unit, player) -> clock ms of the touch
        uint32 _pollLeftMs = 0;
        uint32 _clockMs = 0;
        uint32 _touches = 0;
        bool _active = false;
        bool _running = false;              // inside Update: onTouch may Add or Remove
    };

    // F52: `unit` (a dream-phase summon) leaves the dream: despawned, and `entry` summoned by `owner` at its spot in
    // phase `awakePhase` (1: the waking world). Null when the unit or the owner is gone, or the summon failed (logged).
    Creature* WakeAsAdd(Creature* owner, Creature* unit, uint32 entry, uint32 awakePhase = 1,
        TempSummonType type = TEMPSUMMON_CORPSE_TIMED_DESPAWN, uint32 despawnMs = 10000,
        char const* dungeon = "kit", char const* boss = "touch");

    // ----------------------------------------------------------------------------------------------------------------
    // OccupancyTwin (F55)
    // ----------------------------------------------------------------------------------------------------------------

    struct OccupancyTwinSpec
    {
        Position spot;                      // the awake spot
        float radius = 3.f;                 // 2D
        float zBand = 4.f;
        uint32 litAfterMs = 0;              // occupied this long: lit (0: at once)
        uint32 darkAfterMs = 500;           // empty this long: dark (a step off and back keeps it)
        uint32 pollMs = 250;
        bool awakeOnly = true;              // a dreaming player never occupies it (IsDreaming)
        // Who occupies it besides the kit's rule (in the world, alive, no GM, awakeOnly). Capture guids only.
        std::function<bool(Player* who)> eligible;
        // The twin: a GO (goEntry) or else a creature (creatureEntry), summoned by the owner at twinAt and put in
        // phaseMask (the dream) while lit; despawned when dark and at Stop.
        uint32 goEntry = 0;
        uint32 creatureEntry = 0;
        Position twinAt;
        uint32 phaseMask = kDreamPhase;
        // Capture guids or the owning AI only. onLit: after the twin stands (twin null when its summon failed);
        // occupant: the nearest eligible player on the spot. onDark: the spot emptied (or Stop while lit), before the
        // twin despawns.
        std::function<void(Creature* owner, WorldObject* twin, Player* occupant)> onLit;
        std::function<void(Creature* owner, ObjectGuid twin)> onDark;
        char const* dungeon = "kit";        // LogMechanic: "<dungeon> <boss> <name>-lit|-dark|-stop"
        char const* boss = "twin";
        char const* name = "twin";
    };

    class OccupancyTwin
    {
    public:
        // Watches the spot (dark at first). False: no owner, or no twin entry.
        bool Start(Creature* owner, OccupancyTwinSpec spec);
        void Update(Creature* owner, uint32 diff);
        // Dark (onDark when lit), the twin despawned, the watch over.
        void Stop(Creature* owner);

        bool Active() const { return _active; }
        bool Lit() const { return _latch.Lit(); }
        uint32 Lights() const { return _latch.Lights(); }
        ObjectGuid Twin() const { return _twin; }
        ObjectGuid Occupant() const { return _occupant; }

    private:
        Player* NearestOccupant(Creature* owner) const;
        void Light(Creature* owner, Player* occupant);
        void Darken(Creature* owner, char const* why);

        OccupancyTwinSpec _spec;
        OccupancyLatch _latch;
        ObjectGuid _twin;
        ObjectGuid _occupant;
        uint32 _sinceMs = 0;
        bool _active = false;
    };
}

#endif

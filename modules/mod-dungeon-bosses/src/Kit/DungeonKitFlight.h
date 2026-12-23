/*
 * mod-dungeon-bosses, the shared dungeon kit (Molten Core WP KT-MC, F18): the straight flight, a fear that runs its
 * victim in one straight line away from a source (Magmadar's Panic) instead of the stock random run.
 *
 * What it is built on (there is no movement force in 3.3.5). The fear is a real one: a SPELL_AURA_MOD_FEAR aura, so
 * fear breaks, Fear Ward, Tremor Totem, dispels and the aura's own damage interrupt all work, the server refuses the
 * victim's own movement (UNIT_STATE_FLEEING) and the client has given up control (SMSG_CLIENT_CONTROL_UPDATE). Only the
 * path is replaced: the random fleeing generator the engine started is taken off the controlled slot, and a server
 * spline (MotionMaster::MoveCharge, the way every charge moves a player) runs the line. Bots and real clients take the
 * same spline. At a wall, a drop or the lava's edge the line is cut (the navmesh collision, then the floor walked in
 * steps), and the victim stands there feared until the aura ends (section 7.7 m).
 *
 * The fear spell must bind the aura script `spell_dungeon_straight_flight` (DT: scripted_by): it ends the spline with
 * the aura, before the engine gives control back. Without it a broken fear would still run to the end of its line.
 * Give the spell MOD_FEAR in effect 0, Mechanic FEAR, and AuraInterruptFlags TAKE_DAMAGE for "ends on any damage".
 *
 * Only a live run proves: that the client plays the line smoothly from a moving start (a lagging client snaps to the
 * server's spot, as with a stock fear), and that a bot's own movement does not fight the spline.
 *
 *     DungeonKit::StraightFlights _panic;                                  // the boss AI's member
 *     _panic.Start(me, player, { .fearSpell = SPELL_PANIC, .yards = heroic ? 28.f : 21.f,
 *         .onLeg = [this](Player* p, Vec2 from, Vec2 to) { CountPools(p, from, to); } });
 *     _panic.Update(me, diff);                                             // UpdateFight
 *     _panic.Clear(me);                                                    // OnFightEnd: every fear goes with it
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FLIGHT_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_FLIGHT_H

#include "Define.h"
#include "DungeonKitFlightLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <vector>

class Player;
class Unit;
class WorldObject;

namespace DungeonKit
{
    // The aura script every straight flight's fear spell binds.
    inline constexpr char kStraightFlightScript[] = "spell_dungeon_straight_flight";

    struct FlightSpec
    {
        uint32 fearSpell = 0;               // required: MOD_FEAR in effect 0, bound to kStraightFlightScript
        float yards = 21.f;                 // 3 s at 7 yd/s
        float speed = 7.f;                  // yd/s (a player runs 7)
        // Every kLegMs of the run, the leg just run: LegEnters (DungeonKitFlightLogic.h) for the pools crossed. Capture
        // guids or the owning AI only.
        std::function<void(Player* runner, Vec2 from, Vec2 to)> onLeg;
        std::function<void(ObjectGuid runner, FlightEnd why)> onEnd;    // the run is over (the fear may still last)
        char const* dungeon = "kit";
        char const* boss = "flight";
    };

    class StraightFlights
    {
    public:
        static constexpr uint32 kLegMs = 100;

        // Fears `target` and runs it straight away from `source` (a unit: the caster; a different `from` point may be
        // given). False when the fear did not land (immune, dead, a fear break up): nothing else happens then. A
        // rooted or stunned target is feared and starts to run when it can.
        bool Start(Unit* source, Player* target, FlightSpec const& spec, Position const* from = nullptr);
        void Update(WorldObject* owner, uint32 diff);
        // Every fear this set gave is removed (every end path).
        void Clear(WorldObject* owner);

        bool Flying(ObjectGuid runner) const;
        std::size_t Count() const { return _runs.size(); }

    private:
        struct Run
        {
            ObjectGuid runner;
            FlightSpec spec;
            Vec2 last;
            bool running = true;        // false: at the end of its line, the fear still on
        };

        void Finish(Run& run, FlightEnd why);

        std::vector<Run> _runs;
        uint32 _legMs = 0;
    };

    // The spline part alone, for a unit already feared: its random run is replaced by the line. Returns the yards it
    // will run (0: no room; it stands where it is).
    float LaunchStraight(Unit* runner, float bearing, float yards, float speed);
    // Ends the spline part (the aura script; safe on a unit that does not run).
    void StopStraight(Unit* runner);
}

#endif

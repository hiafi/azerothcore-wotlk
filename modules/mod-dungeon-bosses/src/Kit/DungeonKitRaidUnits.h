/*
 * mod-dungeon-bosses, the shared dungeon kit (Zul'Gurub WP KT-R, HANDOFF section 3.2.1): three unit helpers of the
 * raid frame. Pure state in DungeonKitRaidLogic.h (CarryPath, RevealLatch, MeterTrack); host-tested there.
 *
 *   CarryVehicle   (F29, section 7 #26 A) a creature with a stock vehicle id (Mar'li's cocoon: Vehicle 531, seat 0)
 *                  seats a player (SeatInVehicle: stuns and Ice Block do not refuse it) and walks MovePoint legs at a
 *                  walk or a run, one leg at a time; every way out ejects (the Val'kyr pattern, ruling 68): Release,
 *                  the vehicle's death, evade, despawn and the dead-man switch (the owner gone). A carry that ends
 *                  "over the edge" is a scripted death by the boss (onArrive), never physics.
 *   SeenNear       (F19) units seen only near a viewer. Flip mode (the spec's "raid-wide visibility flip", SPEC Arlokk
 *                  Build spec): the unit is hidden from every player (server-side GM visibility: it still sees, moves,
 *                  attacks and is attacked by nothing that cannot see it) and shown to everyone while a viewer stands
 *                  within the radius (any living non-GM player, or the listed viewers only: Jin'do's carrier), hidden
 *                  again after a grace, or latched once found. Viewer mode (Jin'do's vanish, JD6): the unit carries an
 *                  invisibility type and only the listed viewers in range detect it; see SeenNearViewer below.
 *   PowerMeter     (F31) a meter on a creature's power bar: the power type switched (energy by default), max and value
 *                  set and reasserted each beat, the template power type restored at the end. Optional mirror on an
 *                  aura's stack count (the fallback if the client does not draw a non-mana bar on a boss frame;
 *                  [unverified in game], the playtest checks it). Thresholds and fills from MeterTrack.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_UNITS_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_RAID_UNITS_H

#include "Define.h"
#include "DungeonKitLogic.h"
#include "DungeonKitRaidLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "SharedDefines.h"
#include <functional>
#include <map>
#include <optional>
#include <utility>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;

namespace DungeonKit
{
    // ----------------------------------------------------------------------------------------------------------------
    // CarryVehicle: one vehicle creature carrying a seated player along legs
    //
    //     // in the cocoon's AI (a ScriptedAI on a creature with VehicleId 531):
    //     DungeonKit::CarryVehicle _carry;
    //     void Wrap(Player* p) { if (_carry.Seat(me, p)) _carry.Start(me, LegsToTheField(), false); }
    //     void MovementInform(uint32 type, uint32 id) override
    //     {
    //         if (_carry.OnMovementInform(me, type, id))  // the last leg arrived
    //             ...;                                     // the nest: feed, or over the edge: a scripted death
    //     }
    //     void UpdateAI(uint32 diff) override { _carry.Update(me, diff, !OwnerAlive()); }
    //     void JustDied(Unit*) override { _carry.Release(me); }   // and EnterEvadeMode, OnDespawn
    // ----------------------------------------------------------------------------------------------------------------
    class CarryVehicle
    {
    public:
        static constexpr uint32 kPollMs = 500;
        static constexpr uint32 kStallMs = 3000;   // no progress this long on a leg: the leg is sent again

        // Seats `player` in `vehicle`'s `seat` (DungeonKit::SeatInVehicle). False when the player cannot ride now;
        // LastRefusal / LastCastResult then say why (SeatInVehicleWhy).
        bool Seat(Creature* vehicle, Player* player, int8 seat = 0);
        // Walks (or runs) `legs` from where the vehicle stands, one MovePoint a leg.
        void Start(Creature* vehicle, std::vector<Position> const& legs, bool run = false);
        // From the vehicle AI's MovementInform: true when the LAST leg arrived (the carry is done; nothing ejects).
        bool OnMovementInform(Creature* vehicle, uint32 type, uint32 id);
        // Every update: the dead-man switch (`ownerGone`: eject and despawn, ReleaseOrphanedVehicle) and a stalled
        // leg sent again. True when the vehicle is being released.
        bool Update(Creature* vehicle, uint32 diff, bool ownerGone);
        // Stops, ejects every passenger (each by its seat's exit), clears the path. Every way out calls it.
        void Release(Creature* vehicle);

        bool Moving() const { return !_path.Empty() && !_path.Done(); }
        bool Arrived() const { return !_path.Empty() && _path.Done(); }
        ObjectGuid Passenger() const { return _passenger; }
        SeatRefusal LastRefusal() const { return _lastRefusal; }
        uint32 LastCastResult() const { return _lastCast; }
        std::size_t LegIndex() const { return _path.NextIndex(); }
        // Yards left on the path from where the vehicle stands.
        float RemainingYd(Creature const* vehicle) const;

    private:
        void SendLeg(Creature* vehicle);

        Raid::CarryPath _path;
        bool _run = false;
        ObjectGuid _passenger;
        uint32 _pollMs = 0;
        uint32 _stallMs = 0;
        float _lastLeft = 0.f;
        SeatRefusal _lastRefusal = SeatRefusal::None;
        uint32 _lastCast = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // SeenNear: units hidden until a viewer comes near
    //
    //     DungeonKit::SeenNear _prowlers;                              // the boss's member
    //     Raid::RevealRule rule; rule.radiusYd = 3.f;
    //     _prowlers.Add(prowler, rule);                              // hidden now
    //     _prowlers.onShown = [this](Creature* c, Player* by) { ... };
    //     UpdateFight: _prowlers.Update(me, diff);                   OnFightEnd: _prowlers.Clear(me, true);
    //
    // Jin'do's Shades: SetViewers({ carrier }) so only the carrier within 10 yd shows them (to everyone).
    // ----------------------------------------------------------------------------------------------------------------
    // Viewer mode (JD6): the unit gets `invisType` at `invisValue` (or the data aura `invisAura`, which must be a
    // MOD_INVISIBILITY aura of that type with no duration: a creature made invisible without a permanent aura
    // cannot see, so cannot attack, players who do not detect it, WorldObject::CanDetectInvisibilityOf); each
    // viewer in range gets the detection, taken away when it leaves. Use it on a unit that does not fight (the
    // vanished boss holding still) or give it `invisAura`. The default type, INVISIBILITY_UNK10, is detected only by
    // Northrend quest and phase auras (no level-60 raider carries one; type 11 is Zul'Farrak Zum'rah's).
    struct SeenNearViewer
    {
        InvisibilityType invisType = INVISIBILITY_UNK10;
        int32 invisValue = 1000;
        uint32 invisAura = 0;
    };

    class SeenNear
    {
    public:
        static constexpr uint32 kPollMs = 250;

        enum class Mode : uint8
        {
            Flip,       // hidden from everyone until a viewer is near, then shown to everyone (raid-wide)
            Viewer,     // shown only to the viewers in range (an invisibility type the viewers detect)
        };

        using ViewerMode = SeenNearViewer;

        // Hides `unit` now and tracks it. A unit already tracked takes the new rule.
        void Add(Creature* unit, Raid::RevealRule const& rule, Mode mode = Mode::Flip, ViewerMode viewer = {});
        // Stops tracking `unit`; `show` leaves it visible (else hidden as it is).
        void Remove(Creature* unit, bool show = true);
        // Every tracked unit off the list; `show` makes them visible (the fight's end: despawns usually follow).
        void Clear(WorldObject* owner, bool show = true);
        // The viewers (raw players); empty = every living non-GM player on the map.
        void SetViewers(std::vector<ObjectGuid> viewers) { _viewers = std::move(viewers); }
        // Shown or hidden now, the grace cleared (a gong's 5 s reveal: Force(true), then Force(false) later).
        void Force(Creature* unit, bool shown);
        // Every 250 ms from the owner's update.
        void Update(WorldObject* owner, uint32 diff);

        bool IsShown(ObjectGuid unit) const;
        std::size_t Count() const { return _units.size(); }

        std::function<void(Creature* unit, Player* by)> onShown;     // `by` null when forced
        std::function<void(Creature* unit)> onHidden;

    private:
        struct Entry
        {
            Raid::RevealRule rule;
            Raid::RevealLatch latch;
            Mode mode = Mode::Flip;
            ViewerMode viewer;
            std::vector<ObjectGuid> detecting;     // Viewer mode: the players given the detection now
        };

        void Apply(Creature* unit, Entry& e, bool shown);
        void SetDetect(Player* p, ViewerMode const& v, bool on) const;
        void ClearDetect(WorldObject* owner, Entry& e);

        std::map<ObjectGuid, Entry> _units;
        std::vector<ObjectGuid> _viewers;
        uint32 _pollMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // PowerMeter: a meter on a creature's power bar
    //
    //     DungeonKit::PowerMeter _xp;                                  // Mandokir: 100 a level, wraps
    //     OnPull:   _xp.Begin(me, { POWER_ENERGY, 100, true, {} });
    //     a gain:   Raid::MeterStep s = _xp.Add(me, 25); for (fills) LevelUp();
    //     OnBeat:   _xp.Reassert(me);                                  OnFightEnd: _xp.End(me);
    // ----------------------------------------------------------------------------------------------------------------
    struct MeterSpec
    {
        Powers power = POWER_ENERGY;                // the bar's type (rage and runic power show tenths in the client)
        uint32 max = 100;
        bool wrap = false;                          // a fill carries over (levels) or stops at max (the Feast)
        std::vector<uint32> thresholds;             // crossed upward once per fill (Bethekk's emote at 75)
        uint32 mirrorAura = 0;                      // optional: the value as this aura's stack count (0..255)
    };

    class PowerMeter
    {
    public:
        // Switches `unit`'s power type to spec.power with that max at 0 (the template's type is kept for End) and
        // stops its power regeneration for the meter's life (the meter is the only writer).
        void Begin(Creature* unit, MeterSpec spec);
        // Adds (negative takes away) and shows it. The fills and thresholds crossed come back.
        Raid::MeterStep Add(Creature* unit, int32 delta);
        void Set(Creature* unit, uint32 value);
        // Each beat: power type, max, value and the mirror aura written again (an aura or a stat update may reset them;
        // rule 31).
        void Reassert(Creature* unit);
        // The template's power type back, the meter at 0, the mirror aura off, power regeneration on.
        void End(Creature* unit);

        bool Active() const { return _active; }
        uint32 Value() const { return _track.Value(); }
        uint32 Max() const { return _track.Max(); }

    private:
        void Show(Creature* unit);

        MeterSpec _spec;
        Raid::MeterTrack _track;
        std::optional<Powers> _templatePower;
        bool _active = false;
    };
}

#endif

/*
 * mod-dungeon-bosses, Sunken Temple: the engine glue of the skeleton (WP-S0; handoff section 3.2 "SunkenTempleShared",
 * section 3.11 P3, P4, P7, P11, P12). The pure half is SunkenTempleRework.h (ids, rules, rooms, BuffedPct,
 * ThrowLanding, BeatDueWithin); KT-ST's SunkenTempleKit.h (DefenderPowers, the two worlds) and the shared kit
 * (src/Kit/) are under it. Owned by WP-S0 until it reports, then by the orchestrator (a WP asks for a change in its
 * report).
 *
 *   NoAssist              rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before UpdateVictim() (the
 *                         template's DONT_CALL_ASSISTANCE stops only the first call). Every boss and boss add, called
 *                         qualified: `SunkenTempleRework::NoAssist(me);` (tests/sunk_test.cpp checks every
 *                         `struct boss_` of every listed boss file).
 *   LeashOptions          the arena guard of a Sunken Temple boss: the arena leash, no grips (the kit's LeashPreset).
 *   OnBossPull            the pull line: "sunken-temple-build <key> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   LogFiring             a firing line: "sunken-temple-build <key> <mechanic> hp=<pct> t=<s>[ <detail>]".
 *   LogSummary            rule 156: the one-line fight summary of the mechanic counters ("... <key> summary <...>").
 *   BoundsOf, FloorBounds the bots' hard bounds (`.Within(...)`, rule 12): a slot's room (ArenaFor) with its z band.
 *   Instance helpers      SunkInstance (the instance or nullptr off map 109 or under another script), SlotState.
 *   RandomPlayer          the "random player" of the specs: the tank included (rule 16); RandomPlayerRule().
 *   IsBotPlayer           a playerbot (no live socket): bots never use the Essence Font or light a statue (rule 160).
 *   FillEgg               WP Q / F-Q: fills one holder's Egg of Hakkar (the Avatar's death and the entry catch-up).
 *   ThrowFrom (P3)        a throw of a set length straight away from a point, on the room's floor (PushAlong): Turn
 *                         Back, Gale, Wing Buffet, Tail Sweep, Sweeping Slam. GripTo: a pull to a point (JumpTo):
 *                         Divine Storm, D7H's grips. FloorPolygon: a slot room's outline for both.
 *   BeatClock (P4)        a shared clock for held kills: `HoldEntry::Attacks(entry, 0, Condition::AllOf({
 *                         Condition::BelowPct(20), clock.HeldUntilWithin(15000) }))` holds the kill until 15 s
 *                         before the next beat (D6H's Nightmare, D7H's chain).
 *   BuffedPct (P7)        pure, in SunkenTempleRework.h (rule 148).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHARED_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHARED_H

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKit.h"
#include "DungeonKitEdges.h"
#include "DungeonKitLanes.h"
#include "MechanicDescriptor.h"
#include "MechanicRegistry.h"
#include "Position.h"
#include "SunkenTempleRework.h"
#include <memory>
#include <span>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Player;
class Unit;
class WorldObject;

namespace SunkenTempleRework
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

    // Rule 156: one line at the fight's end (a kill, a wipe or an evade) with the mechanic counters,
    // "<name>=<n> ..." (the WP's own words).
    void LogSummary(Creature* boss, char const* bossKey, std::string const& counters);

    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    BossMechanics::SpotBounds FloorBounds(uint32 slot);

    InstanceScript* SunkInstance(WorldObject const* o);

    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    DungeonKit::PickRule RandomPlayerRule(float maxRange = 100.f);
    Player* RandomPlayer(Creature* me, float maxRange = 100.f);

    bool IsBotPlayer(Player const* player);

    // WP Q / F-Q: one player's Egg of Hakkar fill (AvatarOfHakkarLogic.h Egg::FillsEgg decides): the empty egg in the
    // bags goes first, so the filled one takes its slot; a failed store (never expected) gives the empty egg back.
    // True when filled. Called on the player's own map only: the Avatar's death (every player on the map) and the
    // instance's OnPlayerEnter catch-up (Egg::CatchUpFill).
    bool FillEgg(Player* player);

    // ----------------------------------------------------------------------------------------------------------------
    // P3: throws and grips
    // ----------------------------------------------------------------------------------------------------------------
    // The outline of a slot's room (the polygon of ArenaFor(slot)). Empty for a slot with none and for a room of more
    // than one region (the lair's three boxes): a throw or a grip never runs on one part alone; use FloorBounds or
    // ArenaFor(slot).Contains there.
    std::vector<Vec2> FloorPolygon(uint32 slot);

    // Throws `unit` `yd` straight away from `from` (ThrowBearing: a unit on the point flies along `onPointBearing`),
    // landing on `floor` when the throw stays on it, else over its edge (the kit's PushAlong). Not pushed: a dead
    // unit, one not in the world, a totem or a vehicle passenger.
    DungeonKit::EdgePushResult ThrowFrom(Unit* unit, Vec2 from, float yd, std::span<Vec2 const> floor,
        float onPointBearing, DungeonKit::EdgePushOptions const& options = {});

    // Pulls `unit` to `dest` in `flightMs` (the kit's JumpTo; the look spell first when given). False for a dead unit
    // or one not in the world.
    bool GripTo(Unit* unit, Position const& dest, uint32 flightMs = 600, uint32 lookSpell = 0,
        Unit* lookCaster = nullptr);

    // ----------------------------------------------------------------------------------------------------------------
    // P4: the beat clock (copies share one clock, so a HoldEntry condition built from it reads the live beat)
    // ----------------------------------------------------------------------------------------------------------------
    class BeatClock
    {
    public:
        BeatClock();

        void SetNextBeat(uint32 inMs);          // the next beat `inMs` from now
        void Clear();                           // no beat scheduled (never due; holds stay on)
        bool DueWithin(uint32 windowMs) const;  // the beat is at most `windowMs` away (or past)
        uint32 MsToBeat() const;                // 0xFFFFFFFF with no beat

        // A HoldEntry condition: true (hold on) while the beat is more than `windowMs` away or none is scheduled.
        BossMechanics::Condition HeldUntilWithin(uint32 windowMs) const;

    private:
        std::shared_ptr<uint64> _beatAtMs;      // game-time ms; 0 = none
    };
}

namespace SunkenTempleShared
{
    using DungeonKit::kWalkPointId;
    using DungeonKit::WalkSpec;
    using DungeonKit::Walker;
    using DungeonKit::SummonSet;

    // CleanSpot (W23): the kit's cover filter with the room of a Sunken Temple slot or any arena.
    class CleanSpot : public DungeonKit::CleanSpot
    {
    public:
        explicit CleanSpot(uint32 slot, float margin = DungeonKit::kCleanMarginYd);
        CleanSpot(SunkenTempleRework::Arena room, float margin);
    };
}

#endif

/*
 * mod-dungeon-bosses, the shared dungeon kit (WP-K0): the arena guard, Captain Greenskin's "the fight stays on the
 * ship" (Deadmines playtest 1, item 2) made generic. The pure half (Arena, GripTracker, LandingToward) is
 * DungeonKitArena.h.
 *
 * ArenaGuard, owned by a boss AI:
 *
 *     DungeonKit::ArenaGuard _arena{ kMyArena, MyArenaOptions() };
 *     void JustEngagedWith(Unit* who) override { BossAI::JustEngagedWith(who); _arena.Engage(me); ... }
 *     void UpdateAI(uint32 diff) override
 *     {
 *         if (!UpdateVictim())
 *             return;
 *         if (!_arena.Update(me, diff))
 *             return;                 // he left his arena: evading
 *         ...
 *     }
 *     void Reset() / EnterEvadeMode() / JustDied(): _arena.Reset();
 *
 *   - the pull (Engage, with gripOnPull): everyone in combat with the boss (his threat list: players, pets, guardians,
 *     bots) who is off the arena is gripped onto it at once; with pullGraceMs, only those still off it (or farther
 *     than pullMaxYd from the boss) when the grace ends, and no grip back before then;
 *   - during the fight (gripBack): a unit off the arena for graceMs (continuously) is gripped back, then left alone for
 *     cooldownMs, or its flight time + 0.5 s when that is longer (no second grip mid-air: GripCooldownMs);
 *   - holdWhileVictimOff: the boss never chases a victim who is off the arena (he holds; the grip brings it back);
 *   - switchWhenVictimOff: while the top of his threat list is off the arena, the boss turns to the highest-threat
 *     unit on it (a threat fixate the guard sets and clears; a fixate the script set itself is left alone); with
 *     nobody on it he holds as above;
 *   - evadeWhenBossOff: the boss evades (EVADE_REASON_BOUNDARY) once he has been off it himself for bossGraceMs (0:
 *     at the first check; the leash). With leashSkipAirborne a check while he jumps or falls (his own leap, a drop
 *     between floors) neither counts nor evades;
 *   - evadeNoTargetInsideMs: ... or when nobody in combat with him has been on it that long (a grip-less arena);
 *     with insidePlayerSideOnly only players and the units they control count (a friendly NPC on his threat list,
 *     the Stockade's freed guards, does not keep him there);
 *   - evadeNoPlayersMs: he evades (EVADE_REASON_NO_HOSTILES) when no living player or player-controlled unit has
 *     been on his threat list that long, wherever it stands (a wipe with friendly NPCs still fighting him).
 *   A grip: the boss casts `gripSpell` (the look; triggered) on the unit, then the unit jumps (JumpTo; with teleport:
 *   a near teleport) to `landing`
 *   (default: landYd from the boss toward where it was, clamped into landBox; the floor height under it, searched
 *   from the top of the boss's region; a point the arena does not hold falls back to the boss's own spot, so a
 *   polygon or multi-region arena should give landBox or `landing`). Units farther than maxGripYd, totems and
 *   vehicles are never gripped, nor units the skipGrip option names (SkipEngagedWithOtherBoss: a unit in combat with
 *   another guarded boss). Units that left the map are forgotten at the next check.
 *
 * The pause (Razorfen Downs KT-RFD, F67): Pause(boss, reason) suspends the grips, the switch, the boss leash and the
 * nobody-inside evade (the hold and the no-players wipe check stay, by option) until Resume; The Long Cold's Cast Down
 * puts the whole group 139-201 yd down the ramp while the boss stays at the summit.
 *
 * Confinement, for cells and jails ("server-side movement ignores closed doors", SFK handoff kit #1b): ConfineIn
 * keeps a unit inside a cell (off it for the grace: put back), KeepOut keeps everyone else out of one (inside for the
 * grace: put out). Update sweeps the map's players and their pets; a fence forgets units it no longer sees.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_ARENA_GUARD_H
#define MOD_DUNGEON_BOSSES_KIT_ARENA_GUARD_H

#include "DungeonKitArena.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Unit;
class WorldObject;

namespace DungeonKit
{
    struct ArenaGuardOptions
    {
        uint32 graceMs = GripTracker::kDefaultGraceMs;          // off the arena this long: gripped back
        uint32 cooldownMs = GripTracker::kDefaultCooldownMs;    // after a grip, left alone this long
        uint32 checkMs = 250;                                   // how often Update sweeps
        float maxGripYd = 120.f;                                // never grip a unit farther than this from the boss
        bool gripOnPull = true;
        // > 0: the pull grip waits this long (no grip back meanwhile), then brings in whoever is still off the arena.
        uint32 pullGraceMs = 0;
        // > 0: that pull grip also brings in a unit on the arena but farther than this from the boss.
        float pullMaxYd = 0.f;
        bool teleport = false;                                  // a grip is a near teleport, not a jump
        bool gripBack = true;
        bool holdWhileVictimOff = true;
        bool switchWhenVictimOff = false;                       // turn to the top-threat unit on the arena instead
        bool evadeWhenBossOff = true;
        uint32 bossGraceMs = 0;                                 // the boss off his arena this long: the leash
        bool leashSkipAirborne = true;                          // no leash check while the boss jumps or falls
        // > 0: the boss also evades when nobody in combat with him has been on the arena this long (Scholomance's
        // "hold at the edge, evade after 10 s with no target inside", for an arena with no grips).
        uint32 evadeNoTargetInsideMs = 0;
        // With evadeNoTargetInsideMs: a wider zone that also counts as inside for that evade only (Venoxis's room
        // below his shelf, ZG BR-VJ); the grips, the hold and the switch keep the arena (the boss's own leash too,
        // unless bossLeashArena). Unset: the arena alone. `noTargetInsideZoneName` names it in the log lines.
        std::optional<Arena> noTargetInsideArena;
        std::string noTargetInsideZoneName = "arena";
        // evadeNoTargetInsideMs (the arena and the wider zone alike) counts only players and the units they control
        // (pets, guardians, charms, totems). Off: every unit in combat with him counts (every caller but the Stockade).
        bool insidePlayerSideOnly = false;
        // > 0: the boss evades (EVADE_REASON_NO_HOSTILES) when no living player-side unit has been on his threat list
        // this long, inside or out (Stormwind Stockade R-1-FW M-1: freed guards at 0 threat keep a wiped fight going).
        uint32 evadeNoPlayersMs = 0;
        // With evadeWhenBossOff: a wider zone the boss's own leash uses instead of the arena (Venoxis's shelf plus
        // the room below it, ZG ruling 1). Unset: the arena. The grips, the hold and the switch keep the arena.
        std::optional<Arena> bossLeashArena;
        uint32 gripSpell = 0;                                   // the look the boss casts on a gripped unit (0: none)
        float jumpSpeedXY = 25.f;
        float minJumpSpeedZ = 8.f;                              // a short grip still arcs
        float landYd = 8.f;                                     // default landing: this far from the boss toward it
        std::optional<Box2> landBox;                            // ... clamped into this box
        // Overrides the default landing: its x, y (the floor height is searched there, as for the default), or its
        // x, y, z as given with landingKeepsZ.
        std::function<Position(Creature const* boss, Unit const* unit)> landing;
        bool landingKeepsZ = false;
        std::string logPrefix = "dungeon-kit arena";            // "<prefix> grip pull units=.. gripped=..", ...
        std::string offArenaReason = "off-arena";               // "<prefix> grip <reason> unit=..": a grip back
        // Units this guard never grips (the pull, a grip back, Grip through Grippable); empty: none.
        // SkipEngagedWithOtherBoss builds the usual one.
        std::function<bool(Creature const* boss, Unit const* unit)> skipGrip;
        // Razorfen Downs KT-RFD (F67), the pause (Pause / Resume): while paused there are no grips (pull or back), no
        // switch, no boss leash and no nobody-inside evade; every grace starts over on Resume. pauseKeepsHold: the
        // boss still never chases a victim off the arena (he stays at the summit). pauseKeepsNoPlayers: the
        // evadeNoPlayersMs wipe check still runs. pauseMaxMs > 0: a safety that resumes the guard after that long.
        bool pauseKeepsHold = true;
        bool pauseKeepsNoPlayers = true;
        uint32 pauseMaxMs = 0;
    };

    // A skipGrip for an instance whose guarded bosses can overlap (SFK R2 S-2: Odo and the Deathsworn Captain): a
    // unit in combat with another live creature whose entry `isBossEntry` names is left to that boss, so two guards
    // never grip it back and forth.
    std::function<bool(Creature const*, Unit const*)> SkipEngagedWithOtherBoss(std::function<bool(uint32)> isBossEntry);

    // The generic leash (Scholomance's LeashOptions lifted into the kit, Stratholme WP-KT-1; the user's arena ruling
    // "stop at the edge, evade if dragged out", Stratholme handoff section 10): no grips at all; the boss never chases
    // a victim off his arena (switchToInside: he turns to the highest-threat unit on it; nobody there: he holds at the
    // edge); he evades when he has been off it himself for bossGraceMs (a charge or a knockback that ends outside does
    // not reset him at once), and when nobody in combat with him has been on it for noTargetInsideMs. A boss whose
    // lethal wall arms after a pull grip (KT-2) turns gripOnPull back on in the options this returns.
    struct LeashSpec
    {
        uint32 bossGraceMs = 2000;
        uint32 noTargetInsideMs = 10000;
        bool switchToInside = true;
        // ArenaGuardOptions::insidePlayerSideOnly and evadeNoPlayersMs (off by default: the old leash).
        bool playerSideOnly = false;
        uint32 noPlayersMs = 0;
    };

    // A player, or a unit a player controls (pet, guardian, charm, totem): who a fight is with (R-1-FW M-1).
    bool IsPlayerSide(Unit const* unit);
    // `boss` has a living player-side unit on his threat list (props excluded, as everywhere in the guard).
    bool HasPlayerSideInCombat(Creature const* boss);

    // `logPrefix` names the guard's log lines ("strat baron arena").
    ArenaGuardOptions LeashPreset(std::string const& logPrefix, LeashSpec const& spec = {});

    // The playtest pull rule (SFK and Stratholme, 2026-11-09): whoever is still off the arena, or farther than 50 yd
    // from the boss, 5 s after the pull is brought in, and every grip is a near teleport, not a jump. A boss that
    // seals his room at the pull (lethal walls) seals it once PullPending() turns false.
    uint32 constexpr kPlaytestPullGraceMs = 5000;
    float constexpr kPlaytestPullMaxYd = 50.f;
    void ApplyPlaytestPullRule(ArenaGuardOptions& o);

    // Pause reasons (ArenaGuard::Pause): bits; a script may use its own above these.
    uint32 constexpr kGuardPauseScript = 1u << 0;       // the default
    uint32 constexpr kGuardPauseClimb = 1u << 1;        // Razorfen Downs' Climb (The Long Cold's Cast Down)

    class ArenaGuard
    {
    public:
        ArenaGuard() = default;
        ArenaGuard(Arena arena, ArenaGuardOptions options);

        void Configure(Arena arena, ArenaGuardOptions options);

        // The pull (with gripOnPull): grip everyone in combat with `boss` who is off the arena now.
        void Engage(Creature* boss);

        // Every checkMs (call it every tick after UpdateVictim): grip back, hold the chase, leash. False when the boss
        // was off his arena and is now evading (stop the tick).
        bool Update(Creature* boss, uint32 diff);

        // Grip `unit` onto the arena now (no grace; `why` goes in the log: "pull", "off-arena", "test").
        void Grip(Creature* boss, Unit* unit, char const* why);

        // Forget every unit (Reset, JustDied, EnterEvadeMode). Also lifts every pause.
        void Reset();

        // F67: pause the guard for `reason` (a bit; several scripts may pause one guard) and resume it. Pause clears
        // the switch fixate the guard set; Resume starts every grace over (the grip tracker, the leash, the
        // nobody-inside and no-players timers). `boss` may be nullptr (no log line, no fixate change). Pause while
        // paused adds the bit only; the guard resumes when the last bit goes.
        void Pause(Creature* boss, uint32 reason = kGuardPauseScript, char const* why = "pause");
        void Resume(Creature* boss, uint32 reason = kGuardPauseScript, char const* why = "resume");
        bool Paused() const { return _pause.Paused(); }
        uint32 PauseReasons() const { return _pause.Reasons(); }
        // Razorfen Downs F-1a (user #56 C): hold only the nobody-inside evade for `reason` (a bit) while the guard
        // runs; Release starts its grace over. Reset and Configure lift every hold.
        void HoldNoTargetEvade(Creature* boss, uint32 reason = kGuardPauseScript, char const* why = "hold evade");
        void ReleaseNoTargetEvade(Creature* boss, uint32 reason = kGuardPauseScript, char const* why = "release evade");
        bool NoTargetEvadeHeld() const { return _pause.EvadeHeld(); }

        bool Contains(WorldObject const* o) const;
        bool BossInsideLeash(Creature const* boss) const;   // bossLeashArena when set, else the arena
        bool Grippable(Creature const* boss, Unit const* unit) const;
        bool Holding() const { return _holding; }
        // True from a deferred pull (pullGraceMs) until its grip has run.
        bool PullPending() const { return _pullLeftMs > 0; }
        ObjectGuid SwitchedTo() const { return _switchedTo; }
        Arena const& GetArena() const { return _arena; }
        ArenaGuardOptions const& Options() const { return _options; }

    private:
        // switchWhenVictimOff: fixate the top-threat unit on the arena while the top one is off it.
        void UpdateSwitch(Creature* boss);
        // The pull grip (Engage at once, or Update when pullGraceMs runs out).
        void PullGrip(Creature* boss);
        // Every grace over (Resume).
        void Restart();
        // The paused tick: the hold and the no-players evade only (by the options). False: evading.
        bool UpdatePaused(Creature* boss, uint32 elapsed);
        // The victim-off hold (Update's tail).
        void UpdateHold(Creature* boss);

        Arena _arena;
        ArenaGuardOptions _options;
        GripTracker _grip;
        LeashTimer _leash;
        uint32 _checkMs = 0;
        uint32 _emptyMs = 0;
        EmptyFightTimer _noPlayers;                             // evadeNoPlayersMs
        GuardPause _pause;                                      // F67
        uint32 _pullLeftMs = 0;                                 // pullGraceMs: the deferred pull grip's countdown
        bool _wideOnly = false;                                 // noTargetInsideArena: only the wider zone holds him
        bool _holding = false;
        ObjectGuid _switchedTo;                                 // the unit the guard fixated (switchWhenVictimOff)
    };

    struct ConfineOptions
    {
        uint32 graceMs = 500;
        uint32 cooldownMs = 2000;
        uint32 checkMs = 250;
        bool jump = true;                   // put back with a jump (JumpTo); false: NearTeleportTo
        float jumpSpeedXY = 20.f;
        float minJumpSpeedZ = 5.f;
        std::string logPrefix = "dungeon-kit confine";
    };

    class Confinement
    {
    public:
        explicit Confinement(ConfineOptions options = {});

        // Keep `unit` inside `cell`: off it for the grace, it is put back at `putBack`. A second call for the same
        // unit replaces its cell.
        void ConfineIn(Unit const* unit, Arena cell, Position const& putBack);
        // Keep every unit that is not confined out of `cell`: inside it for the grace, it is put out at `putOut`.
        // Returns the rule id for ReleaseKeepOut.
        uint32 KeepOut(Arena cell, Position const& putOut);

        void Release(ObjectGuid unit);
        void ReleaseKeepOut(uint32 id);
        void Clear();
        bool IsConfined(ObjectGuid unit) const;

        // Sweeps `owner`'s map (its players and their pets) every checkMs.
        void Update(WorldObject* owner, uint32 diff);

    private:
        struct Jail
        {
            ObjectGuid unit;
            Arena cell;
            Position putBack;
        };

        struct Fence
        {
            uint32 id = 0;
            Arena cell;
            Position putOut;
            GripTracker tracker;
        };

        // Returns the cooldown for the tracker (a jump: at least its flight time + 0.5 s).
        uint32 PutAt(Unit* unit, Position const& at, char const* why);

        ConfineOptions _options;
        std::vector<Jail> _jails;
        GripTracker _jailTracker;
        std::vector<Fence> _fences;
        uint32 _nextFence = 1;
        uint32 _checkMs = 0;
    };
}

#endif

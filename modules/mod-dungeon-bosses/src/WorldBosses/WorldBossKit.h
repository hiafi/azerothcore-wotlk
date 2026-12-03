/*
 * mod-dungeon-bosses, T1 world bosses: the open-world framework's engine glue (WP-WS0; HANDOFF section 3.2, the user
 * rulings of section 10: section 7 #1, #4, #6, #12, #13, #14, #28, #29 as recommended, the leash at the pull point with
 * no arena guard). There is no InstanceScript on a continent: per-fight state lives in the boss's AI (OpenWorldBossAI),
 * state other objects must reach lives in the live-fight registry here, and the respawn lives in the creature row.
 * The pure half is WorldBossKitLogic.h; the contract is WorldBossesRework.h; `.wbtest` is WorldBossesTestCommand.h.
 *
 *   OpenWorldBossAI          the base of both bosses (plain RegisterCreatureAI: no instance check). It owns the fight's
 *                        frame and calls the boss's hooks. Per fight: the raid count (KT-W DungeonKit::RaidCount,
 *                        growing only, health per player x clamped count, percent kept), the pull latch and the 50 yd
 *                        leash at the pull point (CORE-L LeashMechanics), the live-fight record, the scope feed (the
 *                        threat-list players into the mechanics registry each second, section 7 #6 A), the lockout
 *                        scan, the summons, the test knobs, the log lines (pull, count, evade with its reason, kill),
 *                        the distinct loot (KT-W AddDistinctLoot, 1 per 5 held players, section 7 #5 A) and the 3 day
 *                        respawn. Reset, evade and death undo all of it in one place (EndFight; section 3.5 rule 4).
 *   Lockout PlayerScript a player seen in a fight who dies and then releases gets the boss's mark (section 3.2 item 6,
 *                        section 7 #4 A); a battle resurrection before release escapes; the 1 s scan puts the effect
 *                        on a marked living player within 50 yd while the boss fights and takes the mark; a fight's
 *                        end strips its marks and effects from players on its map.
 *   Summon API           SummonBoss: the real entry with its rework AI, a 600 s lootable corpse, optional patrol, the
 *                        test knobs armed (section 7 #13 A, #14 A; `.wbtest spawn` and SIM-K)
 *   Ground helpers       FloorAt, OnBossGround, RingSpot, AnnulusSpot, FloorPosition: the ground rule of section 3.2.5
 *                        on the live map (rifts, shades, the Vacuum's ring, marker floors)
 *   Hazard filter        InFight (section 3.5 rule 27): only players and units already fighting the boss
 *   Helpers              SaveRespawn, StripPlayerAuras, NearestPullTarget
 *
 * A boss file:
 *
 *     struct boss_lord_kazzak_rework : public WorldBossKit::OpenWorldBossAI
 *     {
 *         explicit boss_lord_kazzak_rework(Creature* creature) : OpenWorldBossAI(creature, KazzakSpec()) { }
 *         void OnPull(Unit* who) override { ... }                  // timers, descriptor, texts
 *         void OnFightEnd(WorldBossKit::FightEnd why) override { ... }   // undo this boss's own state (RB-1)
 *         void UpdateFight(uint32 diff) override { ...; DoMeleeAttackIfReady(); }
 *     };
 *     void AddSC_boss_lord_kazzak_rework() { RegisterCreatureAI(boss_lord_kazzak_rework); }
 *
 * Threads: maps 0 and 1 update on different threads; the registry is behind one mutex. Every engine call here runs on
 * the boss's map thread (its AI, its map's player hooks, a command on that map) or the world thread between map
 * updates (SIM-K).
 */

#ifndef MOD_DUNGEON_BOSSES_WORLD_BOSS_KIT_H
#define MOD_DUNGEON_BOSSES_WORLD_BOSS_KIT_H

#include "Define.h"
#include "DungeonKitRaidCount.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "ScriptedCreature.h"
#include "WorldBossKitLogic.h"
#include "WorldBossesRework.h"
#include <optional>
#include <string>
#include <vector>

class ChatHandler;
class Creature;
class Map;
class Player;
class Unit;
class WorldObject;

namespace WorldBossKit
{
    using WorldBossesRework::WorldBossInfo;

    // What a boss hands the framework. `info` is never null.
    struct BossSpec
    {
        WorldBossInfo const* info = nullptr;
        // The graveyard lockout pair (section 3.2 item 6): the mark (dbc-tools `lockout_mark`: 15 min, death
        // persistent, ALLOW_DEAD_TARGET so it lands on a ghost, NO_IMMUNITIES, not dispellable) and the effect the scan
        // puts on (the boss as caster; NO_IMMUNITIES). 0 / 0: no lockout.
        uint32 lockoutMark = 0;
        uint32 lockoutEffect = 0;
        // The boss's distinct loot list (a reference_loot_template entry; L allocates it). 0: no list items added.
        uint32 lootListRef = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The base AI
    // ----------------------------------------------------------------------------------------------------------------
    class OpenWorldBossAI : public ScriptedAI
    {
    public:
        OpenWorldBossAI(Creature* creature, BossSpec const& spec);
        ~OpenWorldBossAI() override;

        // ---- engine hooks: final, the framework's order. A boss uses the hooks below instead. ----
        void Reset() final;                                     // ends an open fight (reset), then OnReset
        void JustEngagedWith(Unit* who) final;                  // StartFight, then OnPull
        void EnterEvadeMode(EvadeReason why = EVADE_REASON_OTHER) final;   // the evade line, EndFight, stock evade
        void JustDied(Unit* killer) final;                      // kill line, loot, respawn, EndFight(Kill)
        void UpdateAI(uint32 diff) final;                       // NoAssist, UpdateVictim, the 1 s beat, UpdateFight
        void JustSummoned(Creature* summon) final;              // Summons(), then OnSummoned
        void SummonedCreatureDespawn(Creature* summon) final;   // Summons(), then OnSummonDespawned
        void DoAction(int32 action) final;                      // ACTION_PULL, else OnAction

        // ---- test (`.wbtest`, SIM-K) ----
        // The test health scale (section 7 #14 A): 1..100 % of the normal per-player health (100 removes it). In a
        // fight it applies now (percent kept); out of one it is armed for the next pull. Cleared when the fight that
        // used it ends. False for a value out of range.
        bool SetTestHealthPct(uint32 pct);
        // A test floor on the held count (KT-W Hold::SetFloor; 0 removes it): applies now in a fight, else at the next
        // pull; cleared when that fight ends.
        void SetTestCountFloor(uint32 floor);
        // Pulls now as ACTION_PULL does: `who`, else the nearest living non-GM player within kPullSearchYd.
        void PullNow(Player* who = nullptr);
        // `.wbtest despawn` / a GM evade: the next evade or EndFightNow logs reason "gm".
        void MarkGmEnd() { _gmEnd = true; }
        // Ends an open fight now with `reason` (the GM despawn path; the caller unsummons after it).
        void EndFightNow(FightEnd reason);
        // `.wbtest force` (review R-1 M1): pull, count, health, clock and mech may act on this spawn row for `ms`
        // (0 closes the window). Knobs armed while idle lapse when the window ends. A summon needs no window.
        void AllowTestOnSpawnRow(uint32 ms);
        // True when `.wbtest` may act on this boss now: a summon, or a spawn row inside its force window.
        bool TestActionAllowed() const;
        // Milliseconds left in the force window (0: closed).
        uint32 TestForceLeftMs() const;
        // A summon despawns after `ms` alive and idle in a row (0: never; SummonOptions::idleDespawnMs).
        void SetIdleDespawn(uint32 ms) { _idle.limitMs = ms; _idle.Reset(); }
        IdleExpiry const& Idle() const { return _idle; }
        // `.wbtest clock <s>`: a boss with a fight clock overrides it (Kazzak's Doom Clock). False: no clock.
        virtual bool SetTestClock(uint32 /*secondsLeft*/) { return false; }
        // Extra `.wbtest state` lines (timers, handles, the boss's own state).
        virtual void PrintTestState(ChatHandler* /*handler*/) const { }

        // ---- framework state ----
        BossSpec const& Spec() const { return _spec; }
        WorldBossInfo const& Info() const { return *_spec.info; }
        bool InFight() const { return _inFight; }
        DungeonKit::RaidCount::Hold const& Count() const { return _count; }
        // 1 per k of the clamped held count, round half up, minimum 1 (re-read per cast; section 3.5 rule 35).
        uint32 Targets(uint32 perK) const { return _count.Targets(perK); }
        TestKnobs const& Knobs() const { return _knobs; }
        float TestHealthScale() const { return float(_knobs.healthPct) / 100.f; }
        // The pull point (the leash anchor); the boss's home position out of a fight.
        Position PullAnchor() const;
        // Milliseconds since the pull (0 out of a fight).
        uint32 FightMs() const;
        uint32 PullCount() const { return _pulls; }                  // fights started on this AI
        std::optional<FightEnd> LastEnd() const { return _lastEnd; }  // how the last fight ended (SIM-K)
        // The max health per player in force (the contract's, times the test scale).
        uint32 PerPlayerHealth() const;
        // An add's health at the test scale: `fullHealth` x the scale (adds and shades follow the boss's scale).
        void ApplyAddHealth(Creature* add, uint32 fullHealth) const;
        // The deaths of this fight so far (the kill line's `deaths=`).
        uint32 FightDeaths() const;

    protected:
        // ---- hooks for the boss ----
        virtual void OnReset() { }
        // After the frame is up: count and health set, anchor latched, leash on, record open, scope fed.
        virtual void OnPull(Unit* /*who*/) { }
        // Once per fight, first thing at its end (evade, wipe, leash, kill, reset, GM): undo the boss's own auras,
        // markers, handles, timers and texts (section 3.5 rule 4). The frame undoes its own after this.
        virtual void OnFightEnd(FightEnd /*why*/) { }
        // Each update in combat, after the beat. The default swings.
        virtual void UpdateFight(uint32 /*diff*/) { DoMeleeAttackIfReady(); }
        // Each update out of combat (UpdateVictim false).
        virtual void UpdateIdle(uint32 /*diff*/) { }
        // The 1 s beat in combat, after the count, the seen set, the scope and the lockout scan.
        virtual void OnBeat() { }
        // The held count grew (a late joiner, a test floor): health is already raised.
        virtual void OnHeldCountGrew() { }
        virtual void OnSummoned(Creature* /*summon*/) { }
        virtual void OnSummonDespawned(Creature* /*summon*/) { }
        virtual void OnAction(int32 /*action*/) { }
        // ACTION_PULL's attack on `who` (never null): the default attacks; Azuregos turns hostile first.
        virtual void PullTarget(Player* who);
        // Appended to the kill line (" clock_left=93").
        virtual std::string DeathDetail() const { return {}; }

        SummonList& Summons() { return _summons; }

    private:
        void StartFight(Unit* who);
        void EndFight(FightEnd reason);
        void Beat();
        void FeedFight();
        void ScanLockouts();
        bool AnyLivingSeen() const;
        // Each idle update: lapse a spawn row's stale knobs, expire an idle summon (true: it is despawning).
        bool UpdateTestIdle(uint32 diff);
        std::string FightLine() const;

        BossSpec _spec;
        uint32 _mapId = 0;
        ObjectGuid _guid;
        SummonList _summons;
        DungeonKit::RaidCount::Hold _count;
        TestKnobs _knobs;
        PullLatch _latch;
        bool _inFight = false;
        bool _gmEnd = false;
        uint32 _beatMs = 0;
        uint64 _fightStartMs = 0;
        uint32 _pulls = 0;
        std::optional<FightEnd> _lastEnd;
        IdleExpiry _idle;
        uint64 _testForcedUntilMs = 0;
    };

    // `c`'s AI as a world boss, nullptr when it is not one.
    OpenWorldBossAI* AIOf(Creature* c);
    OpenWorldBossAI const* AIOf(Creature const* c);

    // ----------------------------------------------------------------------------------------------------------------
    // Summon API (section 7 #13 A; `.wbtest spawn` and SIM-K's kill mode)
    // ----------------------------------------------------------------------------------------------------------------
    struct SummonOptions
    {
        bool patrol = false;            // walk the stock path (the boss's pathId, repeating) from where it stands
        uint32 healthPct = 100;         // the test health scale armed for the first pull (1..100)
        uint32 countFloor = 0;          // the test count floor armed for the first pull
        uint32 idleDespawnMs = 0;       // despawn after this long alive and idle (0: never; `.wbtest spawn` 15 min)
    };

    // Summons `boss`'s real entry (its rework AI, by the template's ScriptName) on `map` at `at` with no summoner,
    // TEMPSUMMON_CORPSE_TIMED_DESPAWN: the corpse stays lootable for kTestCorpseMs, nothing is saved (no respawn row),
    // the content gate never sees it. With `opt.patrol` the summon walks `boss.pathId` (summon it at PatrolStart).
    // Arms the test knobs and the idle despawn; logs "world-bosses <key> summon at=(x, y, z) patrol= health= floor=
    // idle=". nullptr when `map` is not boss.map, the entry has no rework AI, or the summon failed. Call on `map`'s
    // thread or the world thread.
    Creature* SummonBoss(Map* map, WorldBossInfo const& boss, Position const& at, SummonOptions const& opt = {});
    // The first node of the boss's stock path (waypoint_data via the waypoint manager), else the contract's pathStart.
    Position PatrolStart(WorldBossInfo const& boss);
    // The boss's open test spot (A2 / K2) with its floor z when `map` has ground there.
    Position TestSpot(WorldBossInfo const& boss, Map const* map = nullptr);

    // ----------------------------------------------------------------------------------------------------------------
    // Ground helpers (section 3.2.5; the pure rule in WorldBossKitLogic.h)
    // ----------------------------------------------------------------------------------------------------------------
    // The floor at (x, y) searching down from refZ + upYd (vmaps included). nullopt: no floor within upYd + downYd.
    std::optional<float> FloorAt(WorldObject const* ref, float x, float y, float refZ, float upYd = 8.f,
        float downYd = 60.f);
    // The boss can walk to (x, y, z) on his own ground: a complete path no longer than 2 x `straightYd` + 10 yd (a
    // spot down a cliff or across a pit needs a detour). True when the map has no navmesh (the other checks stand).
    bool OnBossGround(Creature const* boss, float x, float y, float z, float straightYd);
    // The ground rule's ring spot `radius` yd from `center` (default: the boss) at `bearing` (radians, frame bearing),
    // stepping 45 degrees out; nullopt when no bearing passes. The position's orientation faces the center.
    std::optional<Position> RingSpot(Creature const* boss, float radius, float bearing, GroundRule const& rule = {},
        Position const* center = nullptr, std::vector<std::pair<float, GroundVerdict>>* verdicts = nullptr);
    // A random spot minR..maxR yd from `center` (default: the boss) that passes the rule (the Vacuum's ring).
    std::optional<Position> AnnulusSpot(Creature const* boss, float minR, float maxR, GroundRule const& rule = {},
        Position const* center = nullptr, uint32 tries = 12);
    // (x, y) at the cell's own floor near refZ (markers and landings, section 3.2.5), else at refZ.
    Position FloorPosition(WorldObject const* ref, float x, float y, float refZ, float orientation = 0.f);

    // ----------------------------------------------------------------------------------------------------------------
    // Helpers
    // ----------------------------------------------------------------------------------------------------------------
    // Section 3.5 rule 27: `u` is alive and fighting `boss` (on his threat list, or in combat with him). Filter every
    // area hit with it so a raid's neighbors (gatherers, the Spirit of Azuregos, other mobs) are never touched.
    bool InFight(Creature const* boss, Unit const* u);
    // Ruling 51, section 7 #28 A: a real spawn's respawn set to exactly kRespawnSeconds and saved (summons skip).
    void SaveRespawn(Creature* boss);
    // Removes `spells` from every player within `radius` of `center` on `boss`'s map (a fight's auras at its reset;
    // never a zone or map sweep, section 3.7.1 notes).
    void StripPlayerAuras(Creature* boss, Position const& center, float radius, std::vector<uint32> const& spells);
    // The nearest living, non-GM player within `range` of `boss` (ACTION_PULL's default target).
    Player* NearestPullTarget(Creature* boss, float range = WorldBossesRework::kPullSearchYd);

    // The live-fight records as text (`.wbtest state`): one line per fight on every map.
    std::vector<std::string> DescribeFights();
    // The record of `boss`'s open fight, copied (nullopt: none).
    std::optional<FightRecord> FightOf(Creature const* boss);
}

#endif

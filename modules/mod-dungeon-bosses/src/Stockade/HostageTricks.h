/*
 * mod-dungeon-bosses, Stormwind Stockade: the hostage tricks contract (handoff section 3.2 item 10, s7 #8 A,
 * FACTS-FRAMEWORK F49). Each boss with hostages threatens them its own way, and the hard mode's four lieutenants
 * (D6H, Storm the Room HM5) repeat those four jobs on the rescued guards. One helper per trick, owner-parameterized,
 * so the Headsman runs Targorr's Execution code, the Bottle Man Dextren's raise and Gnaw, the Sapper Kam's keg and
 * spark and the Brute Hamhock's toss, instead of second copies that drift (s7 #8 A).
 *
 * Ownership: WP-S0 wrote these declarations and inert stubs so every file links before the boss WPs report. Each trick
 * is its boss WP's from now on, the .cpp and the numbers in its <Boss>Logic.h:
 *
 *   Execution   HostageTrickExecution.cpp   D1 Targorr     TG2 Headsman's Guard + TG3 Execution
 *   Gnaw        HostageTrickGnaw.cpp        D3 Dextren     DW1 a raised body that walks to a guard + DW2 Gnaw
 *   KegSpark    HostageTrickKegSpark.cpp    D4 Kam         KD1 a spark crawling to a keg beside a guard + KD2 blast
 *   GuardToss   HostageTrickToss.cpp        D5 Hamhock     HH1 a guard thrown to a gold circle to be caught
 *
 * A boss WP implements its trick first, before the rest of its fight (handoff 4.1 "Order"), so D6H never waits on a
 * whole fight. The declarations here stay shared: a change is a "Shared-file request" (D6H builds against them).
 *
 * Rules for every trick:
 * - owner: the unit whose hits, auras, registry shapes and texts they are (stored as a guid); every percent goes
 *   through RefFlatOn with the owner (rule 2); numbers only through the spec structs (the hard mode passes its own:
 *   the Headsman's flat 5,000 shield, the Raised Rioter's 3,750);
 * - the victim is any friendly unit the owner names: a bound hostage (Captured Stockade Guard 301520) in the boss's own
 *   fight, a Rescued Stockade Guard (301527) in the hard mode, a player for Targorr's heroic grip. Never found by
 *   distance (RB-3): the caller passes it. Hazard damage on a friendly unit goes through DealDamage(...,
 *   skipCombat=true) (rule 30): a guard's death never counts as a player death or fails the encounter;
 * - Update(diff) from the owner's tick; Clear() undoes everything (auras, summons, registry handles, markers, holds,
 *   latches), is safe twice and with the owner gone; the owner calls it from its reset, evade and death (RB-1). A
 *   hook that destroys a unit or an aura queues it to the owner's next Update (rule 41, RB-64);
 * - `onEnd(victim, outcome)` once per started trick: Saved (the group did the job), VictimDied (missed), Stopped (a
 *   Stop: the hard mode's Shield Bash perk, HM4, "stopped for that round"), Cleared (Clear() with the trick running).
 *   The boss in its own fight reports a dead hostage with StockadeRework::ReportHostageLost (rule 39);
 * - one INFO line per firing ("stockade-build <bossKey> <mechanic> ..."), aura amounts reasserted each second (rule
 *   25); bot shapes take `.Within(spec.within)` (rule 14); a random pick prefers an unmarked player (rule 46).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_HOSTAGE_TRICKS_H
#define MOD_DUNGEON_BOSSES_STOCKADE_HOSTAGE_TRICKS_H

#include "Define.h"
#include "DungeonKitMath.h"
#include "MechanicRegistry.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Unit;

namespace HostageTricks
{
    enum class Outcome : uint8
    {
        Saved,          // the group did the job (the shield broken and the channel kicked, the raised unit dead, the
                        // spark stamped, the guard caught)
        VictimDied,     // the job was missed: the victim is dead
        Stopped,        // Stop(): the round ends with the victim alive (HM4 Shield Bash)
        Cleared,        // Clear() while it ran (a reset, an evade, a death)
    };

    inline char const* OutcomeName(Outcome outcome)
    {
        switch (outcome)
        {
            case Outcome::Saved:
                return "saved";
            case Outcome::VictimDied:
                return "victim-died";
            case Outcome::Stopped:
                return "stopped";
            case Outcome::Cleared:
                return "cleared";
            default:
                return "?";
        }
    }

    using OutcomeFn = std::function<void(ObjectGuid victim, Outcome outcome)>;

    // What every trick's spec carries.
    struct CommonSpec
    {
        char const* bossKey = "stockade";                       // the log key ("targorr", "headsman", ...)
        std::optional<BossMechanics::SpotBounds> within;        // the bots' bounds (rule 14)
        OutcomeFn onEnd;                                        // once per started trick
    };

    // ---- D1: the Execution (TG2 Headsman's Guard + TG3 Execution; HM5 the Headsman) ----
    struct ExecutionSpec : CommonSpec
    {
        // The shield the owner raises before the channel: a flat absorb (the Headsman 5,000), or 0 with
        // `shieldPctOfOwnerHealth` (Targorr: normal the flat 740, D1 Q1 A; heroic 2% + 0.5% per earlier Execution: D1
        // computes and passes it).
        uint32 shieldAbsorb = 0;
        float shieldPctOfOwnerHealth = 0.f;
        bool interruptImmuneWhileShielded = true;               // ZG Thekal ShieldImmunities + HoldEntry::Interrupts
        uint32 channelMs = 5000;                                // the Shadow channel (the kick table: its own school)
        uint32 staggerMs = 3000;                                // a kick after the break (SetControlled, not an aura)
        bool runToVictim = true;                                // Targorr leaves the tank for it (1.4-1.5 s run)
        std::optional<uint8> startText;                         // the owner's creature_text groups
        std::optional<uint8> savedText;
        std::optional<uint8> killText;
    };

    class Execution
    {
    public:
        virtual ~Execution() = default;

        // Raise the shield and channel on `victim` (a guard, or a player on Targorr's heroic grip). False: refused (a
        // trick running, no victim, the owner held).
        virtual bool Start(Unit* victim) = 0;
        virtual bool Running() const = 0;
        virtual bool ShieldUp() const = 0;
        virtual ObjectGuid Victim() const = 0;
        // The owner's channel was interrupted (OnSpellFailed / a kick after the break): staggered, the victim lives.
        virtual void OnInterrupted() = 0;
        // HM4 Shield Bash: the round is stopped (Outcome::Stopped), shield or not.
        virtual void Stop(char const* why) = 0;
        virtual void Update(uint32 diff) = 0;
        virtual void Clear() = 0;
        virtual std::string Describe() const = 0;
    };

    // Never nullptr.
    std::unique_ptr<Execution> MakeExecution(Creature* owner, ExecutionSpec const& spec);

    // ---- D3: the raise and the Gnaw (DW1 / DW2; HM5 the Bottle Man and his Raised Rioter) ----
    struct GnawSpec : CommonSpec
    {
        uint32 raisedEntry = 0;             // Risen Inmate 301521 (heroic body by difficulty), Raised Rioter 301533
        uint32 raisedHealth = 0;            // 0: the template's (normal / heroic body); the Raised Rioter 3,750
        uint32 gnawMs = 8000;               // the Physical channel on its own unit (a kick or a stun restarts it)
        float walkSpeedYdPerS = 3.f;        // the Risen's walk (26.1 yd by path: 8.7 s, D3 digest)
        bool ignoreThreat = true;           // walks to its guard whatever the group does (rule 19)
        std::optional<uint8> raiseText;
    };

    class Gnaw
    {
    public:
        virtual ~Gnaw() = default;

        // A raised unit at `from` that walks to `victim` and Gnaws it (rule 43: the caller assigns a different victim
        // to each). nullptr: refused (no victim, a summon refused).
        virtual Creature* Raise(Position const& from, Unit* victim) = 0;
        // The raised units alive now, oldest first.
        virtual std::vector<ObjectGuid> Raised() const = 0;
        // HM4 Shield Bash on the raised unit's Gnaw: that round stopped (it walks back to its victim and starts again).
        virtual void Stop(ObjectGuid raised, char const* why) = 0;
        virtual void Update(uint32 diff) = 0;
        virtual void Clear() = 0;
        virtual std::string Describe() const = 0;
    };

    std::unique_ptr<Gnaw> MakeGnaw(Creature* owner, GnawSpec const& spec);

    // ---- D4: the keg and the spark (KD1 / KD2; HM5 the Sapper) ----
    struct KegSparkSpec : CommonSpec
    {
        uint32 kegEntry = 0;                // Powder Keg 301524 (D4's creature); 0: the keg already stands
        uint32 sparkEntry = 0;              // Powder Spark 301523
        uint32 sparkMs = 8000;              // start to keg (KT-S straight trail, F21)
        float stampPct = 15.f;              // the stamping player (Fire), heroic 20
        float singedStampPct = 60.f;        // the stamper already Singed (heroic)
        float blastRadiusYd = 8.f;
        float blastPct = 40.f;              // within the blast (60 heroic / hard mode) plus Weakened
        bool blastWeakened = true;
        float blastAllPct = 10.f;           // to everyone (25 heroic); 0 for the Sapper
        std::optional<uint8> lightText;
    };

    class KegSpark
    {
    public:
        virtual ~KegSpark() = default;

        // A spark from `sparkFrom` crawling to the keg at `kegAt` beside `victim` (the keg placed when kegEntry is
        // set).
        // False: refused (a spark of this helper still running for that keg, no victim).
        virtual bool Light(Unit* victim, Position const& kegAt, Position const& sparkFrom) = 0;
        virtual uint32 SparksRunning() const = 0;
        // HM4 Shield Bash: every running spark goes out (Outcome::Stopped).
        virtual void Stop(char const* why) = 0;
        virtual void Update(uint32 diff) = 0;
        virtual void Clear() = 0;
        virtual std::string Describe() const = 0;
    };

    std::unique_ptr<KegSpark> MakeKegSpark(Creature* owner, KegSparkSpec const& spec);

    // ---- D5: the toss (HH1; HM5 the Brute) ----
    struct GuardTossSpec : CommonSpec
    {
        uint32 scoopMs = 1500;              // the bar before the throw (InterruptFlags 0)
        uint32 flightMs = 3500;
        float circleRadiusYd = 3.f;         // a gold 1-body Soak (heroic eligibility: not Winded)
        float catchPct = 20.f;              // the catcher (25 heroic / hard mode)
        float missAllPct = 15.f;            // an empty circle: the guard dies and everyone takes it (30 heroic / HM)
        float landMinFromPlayersYd = 8.f;   // s7 #19 A: 8 to 18 yd from the nearest player
        float landMaxFromPlayersYd = 18.f;
        float landFallbackMinYd = 6.f;      // none fits: the floor point farthest from everyone (at least this)
        bool walkBackToPile = true;         // a caught hostage walks back (the hard mode's guard returns to his duel)
        bool runBackToPile = false;         // ... at run speed (Hamhock's heroic, R-1-B Q1 B: back for the next volley)
        std::optional<uint8> scoopText;
    };

    class GuardToss
    {
    public:
        virtual ~GuardToss() = default;

        // Scoop and throw `victim` (a creature) to a landing the helper picks on `spec.within`'s floor. False: refused
        // (a toss in flight, no victim, no landing even by the fallback).
        virtual bool Throw(Creature* victim) = 0;
        virtual bool InFlight() const = 0;
        // HM4 Shield Bash during the scoop: the throw is stopped (Outcome::Stopped); in flight it is too late (false).
        virtual bool Stop(char const* why) = 0;
        virtual void Update(uint32 diff) = 0;
        virtual void Clear() = 0;
        virtual std::string Describe() const = 0;
    };

    std::unique_ptr<GuardToss> MakeGuardToss(Creature* owner, GuardTossSpec const& spec);

    // The gold circles of `owner`'s live tosses (HostageTrickToss.cpp): Hamhock's bodies keep clear of them (HH2).
    // Keyed by the owner's map, instance and guid (R-1-B m-4: low guids repeat across instances of one map).
    std::vector<DungeonKit::Vec2> LiveTossLandings(Creature const* owner);
}

#endif

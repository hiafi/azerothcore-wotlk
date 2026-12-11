/*
 * mod-dungeon-bosses, Razorfen Kraul D8: Charlga Razorflank's hooks (engine side) for the hard mode package D8H (Our
 * New Allies, The Plagued Well; charlga_hard_mode.cpp; handoff section 3.2 item 7, section 3.7, s7 #7 A). The
 * Stockade BazilFight.h / Zul'Farrak PoolFight.h shape. WP-S0 wrote the stub, WP-D8 filled it (the registry functions
 * and the implementation live in boss_charlga_razorflank_rework.cpp); after D8 reports it is the orchestrator's. D8H
 * never edits boss_charlga_razorflank_rework.cpp: everything it needs is a hook or a fight call below. Pure rules and
 * numbers: CharlgaLogic.h (D8) and CharlgaHardModeLogic.h (D8H).
 *
 *   CharlgaFight      what D8 offers the package, valid from her pull to the encounter's end (passed to every hook;
 *                     Charlga's AI implements it). Find it from anywhere (an add's AI, `.dbtest kraul allies`) with
 *                     RazorfenKraulCharlga::FindCharlgaFight(map): nullptr between pulls.
 *   CharlgaHardMode   the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                         RazorfenKraulCharlga::RegisterCharlgaHardMode(
 *                             [](RazorfenKraulCharlga::CharlgaFight& fight)
 *                             { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7): the vial's SpellScript (D8H) arms the flag (DATA_HARD_MODE_ARM); the instance decides at her
 * pull that it is the hard mode (DATA_HARD_MODE_PULL, read by D8 in JustEngagedWith after BossAI's engage) and lights
 * the loot bit. With the pull armed D8 asks the factory for one object, sets her health to
 * RazorfenKraulRework::Health::kOurNewAllies (520,000), arms the LethalGuard and calls OnEngage; with none made the
 * pull is her plain heroic (the instance's loot bit stays lit: D8 logs `allies no-package`).
 *
 * The order of one hard mode tick (D8's UpdateAI, after NoAssist, UpdateVictim and the arena): the clock; while she is
 * fallen only OnUpdate and the fall's safety run; else her walk, the pools (rising, the held Soaks), the stains, the
 * burn, the park, OnHealthPct for every threshold crossed, OnUpdate, the pool wave (CastAllowed Pool), then the bars
 * (drink, Purity, Stir, Chain Bolt; each asks CastAllowed first) and her melee.
 *
 * The contract the handoff names (section 3.2 item 7), each a hook or a fight call below:
 *   stage             Stage() / SetStage(n): the encounter's stage number (D8's normal and heroic use 0; D8H's three
 *                     stages are 1 to 3, CharlgaHardModeLogic.h); OnStage fires on every change.
 *   numbers           Numbers(): D8's percents for this pull (CharlgaLogic.h CharlgaNumbers, NumbersFor(heroic)). The
 *                     package raises them in OnEngage (s3.7 "Numbers over heroic": the burn 3%, Chain Bolt and its
 *                     jumps 50%, Purity 70%, Stir 60%); D8 reads every hit from them.
 *   pools and stains  Pools() / Stains() and AddPool / AddStain / ClearPool / Drink (D8's blood pools and stains, the
 *                     package's tainted pools); OnPoolAdded / OnPoolCleared / OnStainAdded follow every change. D8's
 *                     own waves ask PoolsPerWave (how many) and PoolTainted (each one's taint, before it is added);
 *                     the spots come from PoolSpot (nullopt: D8's PickPoolSpot, the fight's CleanSpot, W23: one filter
 *                     per boss). A tainted pool's held Soak is human-only (BM-R1 F59: bots never claim or count it,
 *                     KeepOutIneligible, tag 833); with no human on the map it has none.
 *   the floor field   rule 85: one dealing PuddleField per boss, D8's. The package's floor hazards live in it too:
 *                     AddFloorPatch (Plague Bolt's patches; D8 deals each patch's tick, a stain over a patch) and
 *                     GrowStains (Festering Ground: every stain's radius, marker, tick, Touching and stalker grow).
 *                     Clean() is rebuilt from every pool and every live puddle at its current radius, so the park,
 *                     the pool picks and the package's own picks share one filter (rule 89, R-1-C m1).
 *   drinks            whoever drinks (a player by the dwell, Charlga by her drink, a package add by Drink), OnDrink
 *                     runs first: true means the package dealt the drink's effect (D8 skips Boar God's Blood, or
 *                     Swollen + Renew + the yell). D8 then leaves the heroic stain and clears the pool; a package
 *                     add's drink of a tainted pool leaves no stain (the spec names only the Abomination, S:1100;
 *                     R-1-C m3). BossSeeks lets the package keep her off a pool.
 *   casts             CastAllowed(cast) before each of D8's timed actions (a wave, Chain Bolt, Purity, Stir, her walk
 *                     to a pool): false skips it this tick (asked again next tick). OnChainBolt at the bolt's
 *                     landing: true means the package replaced its damage (Plague Bolt).
 *   the fall and rise s7 #7 A: one creature. D8 holds her at 1 health with DungeonKit::LethalGuard on a hard mode pull;
 *                     the first lethal hit makes her fall (her bars and walk end, she lies down, unattackable and not
 *                     selectable) and calls OnFall (the package starts the rise: the risen crone's display, its
 *                     health Health::kRisenCrone through Rise). Rise disarms the guard: her next death is the true
 *                     death, credit 443 and slot 4 DONE (the instance writes slot 9 DONE inside it). If the package
 *                     never calls Rise, D8 does after Tune::kFallSafetyMs (logged `rise-safety`). A pull without the
 *                     package never arms the guard.
 *   Swollen           SwollenCount(unit) / AddSwollen(unit, delta): Charlga's stacks (her the difficulty's cap; any
 *                     other unit, a package add, the plain aura with no cap). The gear's Jawbone reads the aura.
 *   Boar God's Blood  BloodStacks(player) / AddBlood(player, delta): a player's stacks (D8's record is the truth; the
 *                     aura follows it, rule 25).
 *
 * Units the package summons come from Summon (despawned by D8's cleanup, a RazorfenKraulKit::SummonSet: W15) and
 * registry handles go to Track (canceled with the fight). Registry owner: D8 (the boss) or a stalker (rule 31). Bot
 * shapes take `.Within(RazorfenKraulRework::FloorBounds(BOSS_CHARLGA))` (rule 14).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_FIGHT_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_FIGHT_H

#include "BossMechanics.h"
#include "CharlgaLogic.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;
class Unit;
class WorldObject;

namespace RazorfenKraulCharlga
{
    class CharlgaHardMode;

    // A pool or a stain of the fight: its id (D8's, rising, stable for its life; pools and stains share the count),
    // spot, radius and stalker (the pool itself, or the stain's stalker).
    struct Patch
    {
        uint32 id = 0;
        Position at;
        float radius = 0.f;
        ObjectGuid stalker;
        bool tainted = false;   // a package pool (D8H), not D8's blood pool
        bool standing = false;  // a pool that has risen (its held Soak is up); stains: always
    };

    // A package patch in D8's one field (AddFloorPatch).
    struct FloorPatch
    {
        float radius = 0.f;
        uint32 armMs = 0;
        uint32 lifeMs = 0;      // 0: the whole fight
        float pct = 0.f;
        uint32 spellId = 0;
        uint32 tag = 0;
        uint8 school = 0;
    };

    // D8's timed actions, as CastAllowed sees them.
    enum class CharlgaCast : uint8
    {
        Pool,       // a wave of pools
        ChainBolt,
        Purity,
        Stir,       // heroic
        Seek,       // her walk to a standing pool
    };

    // Who drank a pool (OnDrink).
    enum class Drinker : uint8
    {
        Player,     // held the pool's Soak for its dwell
        Boss,       // Charlga's drink landed
        Add,        // the package's Drink (a Risen Death's Head)
    };

    // D8's encounter, as the hard mode sees it (valid from her pull to the encounter's end).
    class CharlgaFight
    {
    public:
        virtual ~CharlgaFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was built at this pull
        virtual uint64 ClockMs() const = 0;             // since her pull
        // The players of the fight: on her threat list, alive, in the world, not game masters.
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- Stage and numbers ----
        virtual uint32 Stage() const = 0;
        virtual void SetStage(uint32 stage, char const* why) = 0;
        virtual CharlgaNumbers& Numbers() = 0;

        // ---- Pools and stains ----
        virtual std::vector<Patch> Pools() const = 0;
        virtual std::vector<Patch> Stains() const = 0;
        // A pool rising at `at` (its z is the floor's; it stands after Tune::kPoolRiseMs). 0: refused (the cap).
        virtual uint32 AddPool(Position const& at, float radius, bool tainted) = 0;
        virtual uint32 AddStain(Position const& at, float radius) = 0;                  // 0: refused (the cap)
        virtual bool ClearPool(uint32 id, char const* why) = 0;
        // `drinker` (a package add) drinks pool `id` (OnDrink with Drinker::Add, then the stain and the clear). False:
        // no such pool.
        virtual bool Drink(uint32 id, Unit* drinker) = 0;
        // D8's pool spot picker (the fight's CleanSpot, on the floor of her hall, rules 82, 88); nullopt: none.
        virtual std::optional<Position> PickPoolSpot(float radius) = 0;
        // The fight's one CleanSpot, rebuilt now from every pool and every live puddle of D8's field (stains at their
        // grown radius, the package's patches).
        virtual RazorfenKraulKit::CleanSpot& Clean() = 0;
        // A package patch in D8's field (rule 85): `pct` of the reference row (the tank row on the tank) with `spellId`
        // and `tag`, each tick to every player inside, no Weakened; a player in a stain as well takes the stain's
        // hit only. Its marker is the field's. Returns the puddle's id (0: refused).
        virtual uint32 AddFloorPatch(Position const& at, FloorPatch const& patch) = 0;
        // Every stain grows by `deltaYd`, at most `capYd` (its marker, tick, Touching, the CleanSpot and its stalker's
        // scale follow). Returns how many grew.
        virtual uint32 GrowStains(float deltaYd, float capYd) = 0;

        // ---- The fall and the rise (s7 #7 A) ----
        virtual bool Fallen() const = 0;                // the guard fired: she is held at 1 health
        // The rise: her health set to `maxHealth` and full, `displayId` worn (0: hers), the guard disarmed (her next
        // death is the true one), her fight resumed.
        virtual void Rise(uint32 maxHealth, uint32 displayId) = 0;

        // ---- Swollen and Boar God's Blood ----
        virtual uint32 SwollenCount(Unit const* unit) const = 0;
        virtual uint32 AddSwollen(Unit* unit, int32 delta) = 0;                         // the new count
        virtual uint32 BloodStacks(Player const* player) const = 0;
        virtual uint32 AddBlood(Player* player, int32 delta) = 0;                       // the new count

        // ---- Plumbing ----
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        virtual void RefreshDescriptors() = 0;
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // D8H's per-pull package. Every hook has a do-nothing default (the plain heroic fight).
    class CharlgaHardMode
    {
    public:
        virtual ~CharlgaHardMode() = default;

        // After D8's engage (health 520,000, the guard armed, D8's timers set): raise Numbers() here.
        virtual void OnEngage(CharlgaFight& /*fight*/) { }
        virtual void OnUpdate(CharlgaFight& /*fight*/, uint32 /*diff*/) { }
        // Health thresholds (percent, highest first) D8 reports once each through OnHealthPct.
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(CharlgaFight& /*fight*/, float /*pct*/) { }
        virtual void OnStage(CharlgaFight& /*fight*/, uint32 /*from*/, uint32 /*to*/) { }

        // D8's timed actions: false skips this one this tick (D8 asks again next tick).
        virtual bool CastAllowed(CharlgaFight& /*fight*/, CharlgaCast /*cast*/) { return true; }
        // D8's wave: how many pools rise (`d8Count`: 1, or 2 from 50%).
        virtual uint32 PoolsPerWave(CharlgaFight& /*fight*/, uint32 d8Count) { return d8Count; }
        // Each pool of D8's waves, before it is added: tainted? (`serial` counts D8's pools from 1.)
        virtual bool PoolTainted(CharlgaFight& /*fight*/, uint32 /*serial*/) { return false; }
        // The package's own pool spot (nullopt: D8's PickPoolSpot).
        virtual std::optional<Position> PoolSpot(CharlgaFight& /*fight*/, float /*radius*/) { return std::nullopt; }
        virtual void OnPoolAdded(CharlgaFight& /*fight*/, Patch const& /*pool*/) { }
        virtual void OnPoolCleared(CharlgaFight& /*fight*/, uint32 /*poolId*/, char const* /*why*/) { }
        virtual void OnStainAdded(CharlgaFight& /*fight*/, Patch const& /*stain*/) { }
        // She walks to standing pools nearest first; false keeps her off this one.
        virtual bool BossSeeks(CharlgaFight& /*fight*/, Patch const& /*pool*/) { return true; }
        // A pool is drunk (before D8's effect, the stain and the clear): true means the package dealt the effect.
        virtual bool OnDrink(CharlgaFight& /*fight*/, Patch const& /*pool*/, Drinker /*who*/, Unit* /*drinker*/)
        {
            return false;
        }
        // Chain Bolt landed on `target` with these jumps: true means the package replaced its damage.
        virtual bool OnChainBolt(CharlgaFight& /*fight*/, Unit* /*target*/, std::vector<Unit*> const& /*jumps*/)
        {
            return false;
        }

        // The guard fired (the first lethal hit): start the rise (Rise) now or later.
        virtual void OnFall(CharlgaFight& /*fight*/) { }
        // The encounter ends: her true death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(CharlgaFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D8's are already in `d`.
        virtual void DescribeExtra(CharlgaFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest kraul charlga state` (and the package's own `.dbtest kraul allies state`).
        virtual std::string Describe() const { return {}; }
    };

    using CharlgaHardModeFactory = std::function<std::unique_ptr<CharlgaHardMode>(CharlgaFight& fight)>;

    // D8H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterCharlgaHardMode(CharlgaHardModeFactory factory);
    // D8, at the hard mode pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<CharlgaHardMode> CreateCharlgaHardMode(CharlgaFight& fight);
    // A package is registered.
    bool CharlgaHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 47).
    CharlgaFight* FindCharlgaFight(Map* map);
}

#endif

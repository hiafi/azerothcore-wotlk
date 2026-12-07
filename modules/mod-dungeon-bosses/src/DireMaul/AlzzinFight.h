/*
 * mod-dungeon-bosses, Dire Maul D4: Alzzin the Wildshaper's hooks (engine side) for the hard mode package D4H (The
 * Nightmare Grove, alzzin_hard_mode.cpp; handoff section 3.2 item 10, section 3.5 D4 / D4H, section 3.7). The Uldaman
 * ArchaedasFight.h shape. Written by WP-S0 as a stub, finished by WP-D4 (implemented by boss_alzzin_rework.cpp, which
 * also holds the registry functions); after D4 reports it is the orchestrator's. D4H never edits boss_alzzin_rework.cpp
 * and shares only this file. Pure rules, ids and numbers: AlzzinLogic.h (the same namespace).
 *
 *   AlzzinFight        what D4 offers the package, valid from his pull to the encounter's end (passed to every hook;
 *                      Alzzin's AI implements it). Find it from anywhere (an add's AI, `.dbtest`) with
 *                      DireMaulAlzzin::FindAlzzinFight(map): nullptr between pulls.
 *   AlzzinHardMode     the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                          DireMaulAlzzin::RegisterAlzzinHardMode(
 *                              [](DireMaulAlzzin::AlzzinFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7, RB-24). At his pull D4 reads DireMaulRework::IsHardModePull(instance, SECTION_EAST) (the
 * instance's snapshot of heroic and the East flag at his IN_PROGRESS; the instance has already lit the loot bit and
 * writes slot 15 inside his DONE). True: the pull is The Nightmare Grove (Tier::HardMode) and D4 asks the registered
 * factory for one object. A pull armed with no object (no package, or the factory returned nullptr) still runs D4's
 * hard mode column (the HM numbers below) and still counts for the loot and the kill slot: D4 logs
 * "dire-maul-build alzzin hardmode-missing" so the playtest sees it.
 *
 * What D4 runs on every tier, the hard mode included, at the Build spec's N / H / HM values (AlzzinLogic.h Tune):
 *   AZ1 the shapes (satyr, wolf, tree, 20 s each), AZ2 the tendrils (forks and regrowth on H and HM: 30 s / 25 s),
 *   AZ3 the Shards (+10% / +10% / +25% for 20 s), AZ4 Wither along the Vine (50% / 70% / 80%), AZ5 Enervate, AZ6 Run
 *   the Vine (60% / 80% / 90%), AZ7 Mangle, AZ8 Take Root, AZ9 the Breach (at 50% / 50% / 65%; 2 / 3 / 3 imps per
 *   wave, planting in 6 / 4 / 4 s), AZ10 the Felvine Pulse (H 3%, HM 4% per tendril every 5 s), his health (220,000
 *   / 400,000 / 650,000), the Node (8,000 / 14,000 / 16,000) and the imp (2,500 / 4,500 / 5,000). The standing
 *   damage on a tendril is 5% / 25% / 30% per second.
 * The package adds AZ11 to AZ19 on top (Corruption, Fel Seep, the Gift, Turned, the Dream, Thorn Blades, Bonds, the
 * Meteor, the Heir's Lash and drain) and reaches D4's surfaces only through this object.
 *
 * Hook order:
 *   the pull          BossAI's engage (slot 3 IN_PROGRESS), the tier, his health, D4's encounter, the package made,
 *                     then OnEngage, then the descriptors (D4's, then DescribeExtra), then the pull yell (line 6 at an
 *                     armed pull, line 0 otherwise: the package never yells line 6), then the first tendril, then the
 *                     pull line ("dire-maul-build alzzin pull health=650000 heroic=1 hardmode=1").
 *   every tick        D4's clocks (the forms, the tendrils' growth, the casts, the run, the root, the Breach and its
 *                     imps, the standing ticks, the Pulse), then OnUpdate, then the health marks (D4's own 50% or 65%,
 *                     then the package's HealthThresholds, highest first, once per pull each).
 *   a form change     OnForm(form) after the new shape is on him and its emote is said, before the tendril it grows.
 *   a phase change    OnPhase(kPhaseBreach) once the wall fell and the first wave is out; OnPhase(kPhaseHeir) inside
 *                     BeginHeir, after the shape and the yell.
 *   a tendril         OnTendrilGrown(info) once its line is registered and its Node stands (after the 2 s growth);
 *                     OnTendrilCut(info, why) once it is gone: "node" (its Node killed by players) or the `why` given
 *                     to SeverTendril / SeverTendrilsOnLine. A severed tendril's Node dies (its Shard drops, as for a
 *                     kill) and its regrowth is scheduled on H and HM like any cut. The encounter's end calls no
 *                     OnTendrilCut (OnEnd covers it).
 *   a hazard          OnHazardHit(player, kind) once per player per hit D4 landed (after the damage): Hazard::
 *                     TendrilStand each 1 s a player stands on a tendril, Hazard::WitherPulse and Hazard::WolfRun once
 *                     per pulse or run lane that hit him. D4 never hits a charmed (Turned) player, nor reports one.
 *   the Pulse         OnFelvinePulse(tendrils) right after each heroic or hard mode Pulse (every 5 s), with the count
 *                     it hit for (0 included).
 *   a Shard           ShardAllowed(player) before a player takes one (false: refused, the Shard stays, logged once per
 *                     player and Shard); OnShardTaken(player) once he has the buff. ConfigureShard(shard, soak) inside
 *                     the bots' Soak(1) registering statement (D4H: `.Order` on its Corruption aura with capStacks 51).
 *   a random pick     Pickable(player): D4 asks it for every random pick of its own (a tendril's target, Enervate's
 *                     mana user); D4 already skips charmed players (a Turned player is never picked).
 *   the end           OnEnd(won) first in D4's cleanup (his death: won; a wipe or an evade: not), with the fight still
 *                     usable; then D4 clears its own handles, units, objects and auras. The package undoes everything
 *                     of its own in OnEnd (its Turned set's ReleaseAll included).
 *
 * Units the package summons come from Summon (despawned by D4's cleanup) and registry handles go to Track (canceled
 * with the fight). Registry owner for anything that must outlive a unit: a stalker the package summons (rule 31).
 * Bot shapes take `.Within(DireMaulAlzzin::AlzzinFloorBounds())` (rule 14). FightPlayers is his cavern (rule 39) and
 * includes Turned players; Tendrils() lists only grown tendrils (a tendril still growing is not one yet).
 *
 * Wings apart (ruling 12): nothing here reads West or North state; the package reads the East flag only through
 * HardMode().
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_FIGHT_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_FIGHT_H

#include "AlzzinLogic.h"
#include "BossMechanics.h"
#include "Define.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Creature;
class GameObject;
class InstanceScript;
class Map;
class Player;
class Unit;
class WorldObject;

namespace DireMaulAlzzin
{
    // The bots' hard bounds of his cavern (rule 14): the floor polygon with its z band, the six columns cut out.
    BossMechanics::SpotBounds AlzzinFloorBounds();

    // One grown tendril (AlzzinFight::Tendrils). A tendril runs from its Vine end `from` to its Node end `to` (the
    // wolf runs it in that order); a seed's tendril has its Node at the seed's spot and its `from` toward the Vine,
    // clipped at the first column or wall.
    struct TendrilInfo
    {
        uint32 id = 0;                      // the pull's own number, from 1, never reused within a pull
        TendrilSource source = TendrilSource::Grown;
        uint32 parent = 0;                  // Fork and Regrowth: the tendril it came from (0: none)
        Position from;
        Position to;
        ObjectGuid node;                    // the Felvine Node at `to`
        ObjectGuid stalker;                 // its line's owner, at `from` (its beam runs to the Node)
        uint64 grownAtMs = 0;               // ClockMs when it finished growing
        BossMechanics::MechanicHandle line; // its persistent registry line (3 yd wide)
    };

    // D4's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class AlzzinFight
    {
    public:
        virtual ~AlzzinFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // IsHardModePull at this pull (package made or not)
        virtual Tier FightTier() const = 0;             // Normal, Heroic or HardMode (AlzzinLogic.h)
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: alive, in the world, not game masters, inside his cavern (Turned included).
        virtual std::vector<Player*> FightPlayers() = 0;
        virtual Form CurrentForm() const = 0;
        virtual uint32 Phase() const = 0;               // kPhaseVine, kPhaseBreach or kPhaseHeir

        // ---- The Vine ----
        // The grown tendrils, oldest first.
        virtual std::vector<TendrilInfo> Tendrils() const = 0;
        // Their count (the number the Pulse and Lash read).
        virtual uint32 TendrilCount() const = 0;
        // `at` stands on a grown tendril (its 3 yd band, widened by `padYd` on each side).
        virtual bool OnTendril(Position const& at, float padYd = 0.f) const = 0;
        // Severs one tendril (AZ16 Thorn Blades): its Node dies and drops its Shard, OnTendrilCut follows with `why`.
        // False: no such grown tendril.
        virtual bool SeverTendril(uint32 id, char const* why) = 0;
        // Severs every grown tendril whose line crosses the segment a-b widened by `halfWidthYd`; returns how many.
        virtual uint32 SeverTendrilsOnLine(Position const& a, Position const& b, float halfWidthYd,
            char const* why) = 0;
        // The live Felvine Nodes, the Felvine Shards on the floor, the imps (Alzzin's Minions) alive.
        virtual std::vector<ObjectGuid> Nodes() const = 0;
        virtual std::vector<ObjectGuid> Shards() const = 0;
        virtual std::vector<ObjectGuid> Minions() const = 0;
        // The Breach is open (the wall fell).
        virtual bool BreachOpen() const = 0;
        // A floor spot `minYd` to `maxYd` from `center` (map plane) whose `clearYd` disc is on his floor, off the
        // columns and at least `tendrilPadYd` from every grown tendril's band (the Dream: a 6 yd disc clear of
        // tendrils within 30 yd of him). nullopt: none found (D4 tries 64 random spots, then a grid of the cavern).
        virtual std::optional<Position> PickClearSpot(Position const& center, float minYd, float maxYd, float clearYd,
            float tendrilPadYd) = 0;

        // ---- The Heir (AZ19, the package's phase 3 at 30%) ----
        // He takes the fourth shape (DISPLAY_HEIR, a 3 s change, yell line 8) and keeps it to the end: the form cycle
        // stops, the wolf's run and the tree's root stop (a root in progress ends, its heal with it), Wither along
        // the Vine comes every 10 s at the HM value; tendrils still grow every 20 s (forks and regrowth go on), the
        // Breach's waves and the Pulse go on. OnPhase(kPhaseHeir) follows. False: already the Heir, or not a hard
        // mode pull.
        virtual bool BeginHeir() = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D4's cleanup; never zoned into
        // combat. nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Alzzin as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group (the package's: kSayTurned); `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "dire-maul-build alzzin <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class AlzzinHardMode
    {
    public:
        virtual ~AlzzinHardMode() = default;

        virtual void OnEngage(AlzzinFight& /*fight*/) { }
        virtual void OnUpdate(AlzzinFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(AlzzinFight& /*fight*/, float /*pct*/) { }
        // A phase change of D4's (kPhaseBreach, kPhaseHeir).
        virtual void OnPhase(AlzzinFight& /*fight*/, uint32 /*phase*/) { }
        // A new shape (Satyr, Wolf, Tree; the Heir comes through OnPhase).
        virtual void OnForm(AlzzinFight& /*fight*/, Form /*form*/) { }
        virtual void OnTendrilGrown(AlzzinFight& /*fight*/, TendrilInfo const& /*tendril*/) { }
        virtual void OnTendrilCut(AlzzinFight& /*fight*/, TendrilInfo const& /*tendril*/, char const* /*why*/) { }
        // D4's avoidable hit landed on `player` (after the damage).
        virtual void OnHazardHit(AlzzinFight& /*fight*/, Player* /*player*/, Hazard /*kind*/) { }
        // A heroic or hard mode Felvine Pulse just hit for `tendrils`.
        virtual void OnFelvinePulse(AlzzinFight& /*fight*/, uint32 /*tendrils*/) { }
        // A player may take a Felvine Shard (false: refused).
        virtual bool ShardAllowed(AlzzinFight& /*fight*/, Player* /*player*/) { return true; }
        virtual void OnShardTaken(AlzzinFight& /*fight*/, Player* /*player*/) { }
        // Inside a Shard's bots Soak(1) registering statement (before its commit).
        virtual void ConfigureShard(AlzzinFight& /*fight*/, GameObject* /*shard*/,
            BossMechanics::MechanicRef& /*soak*/)
        {
        }
        // `player` may be one of D4's random picks (charmed players are already skipped).
        virtual bool Pickable(AlzzinFight& /*fight*/, Player* /*player*/) { return true; }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(AlzzinFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D4's are already in `d`.
        virtual void DescribeExtra(AlzzinFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest diremaul alzzin state`.
        virtual std::string Describe() const { return {}; }
    };

    using AlzzinHardModeFactory = std::function<std::unique_ptr<AlzzinHardMode>(AlzzinFight& fight)>;

    // D4H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order). Defined by D4.
    void RegisterAlzzinHardMode(AlzzinHardModeFactory factory);
    // D4, at an armed pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<AlzzinHardMode> CreateAlzzinHardMode(AlzzinFight& fight);
    bool AlzzinHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 429).
    AlzzinFight* FindAlzzinFight(Map* map);
}

#endif

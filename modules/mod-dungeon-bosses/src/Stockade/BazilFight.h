/*
 * mod-dungeon-bosses, Stormwind Stockade D6: Bazil Thredd's hooks (engine side) for the hard mode package D6H (Storm
 * the Room, bazil_hard_mode.cpp; handoff section 3.2 item 10, section 3.7). The Zul'Farrak PoolFight.h / Gnomeregan
 * ThermapluggFight.h / Uldaman ArchaedasFight.h shape. WP-S0 wrote the stub, WP-D6 filled it (the registry functions
 * live in boss_bazil_thredd_rework.cpp); after D6 reports it is the orchestrator's. D6H never edits
 * boss_bazil_thredd_rework.cpp and shares only this file. Pure rules and numbers: BazilLogic.h (the same namespace).
 *
 *   BazilFight        what D6 offers the package, valid from his pull to the encounter's end (passed to every hook;
 *                     Bazil's AI implements it). Find it from anywhere (a lieutenant's AI, Marzon, `.dbtest`) with
 *                     StockadeBazil::FindBazilFight(map): nullptr between pulls.
 *   BazilHardMode     the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                         StockadeBazil::RegisterBazilHardMode(
 *                             [](StockadeBazil::BazilFight& fight)
 *                             { return std::make_unique<X>(fight); });
 *
 * Arming (RB-24, section 3.7). At EVERY pull D6 sends DATA_HARD_MODE_VERDICT. On heroic with the armed flag
 * (DATA_HARD_MODE, the dialogue guard's gossip) D6 asks the registered factory for one object. With one made the pull
 * is Storm the Room: D6 sends kVerdictArmed (the instance lights the loot bit and writes slot 6 at the kill), sets his
 * health to StockadeRework::Health::kStormTheRoom (375,000) and runs Mode::HardMode. With none made (no package, a
 * normal or unarmed pull, a factory that returns nullptr) the verdict is kVerdictPlain.
 *
 * Where he fights (s10 #20): Bazil runs out of his chamber at the pull (34.3 yd, about 4.3 s, to the hall's center,
 * BazilLogic.h kHallFightSpot) and fights in Hamhock's hall on every difficulty; his leash is the hall
 * (StockadeRework::BazilArena). Every spot of the package (the stream's entry, the lieutenants', Marzon's, the
 * lanterns') is on the hall's floor (StockadeRework::BazilFloorBounds; BazilLogic.h OnHallFloor), and the rescued
 * guards stand at the door roster's spots on the hall side of his door (StockadeRework::kRosterSpots, the instance's
 * summons: StockadeRework::RescuedGuard(instance, bit)). The waves and the stream come in at
 * StockadeRework::kRioterEntry.
 *
 * Hook order (D6 as built):
 *   the pull          BossAI's engage (slot 3 IN_PROGRESS), the package made, the verdict, the health (hard mode:
 *                     375,000), the mode, D6's clocks armed, then OnEngage, then the thresholds (D6's 50% and
 *                     HealthThresholds, read once after OnEngage), then the descriptors (D6's, then DescribeExtra),
 *                     then the pull line ("stockade-build bazil pull health=375000 heroic=1 hardmode=1"), then the run
 *                     out (he walks out of his chamber; ClockMs runs from the pull).
 *   every tick        D6's state (smoke auras, clouds' life, rioters, marks, the Flurry, a dash), then OnUpdate, then
 *                     the health thresholds, then D6's next cast. Nothing is due during the run out but OnUpdate.
 *   his health        OnHealthPct(pct) once per threshold the package named in HealthThresholds, highest first (HM5
 *                     70, HM6 40, HM8 20), after D6's own 50% (the Last Rally, the normal Flurry and dashes).
 *   the Rally         ReplacesRally() true: D6 calls no wave (HM1's stream replaces it) but still shouts and Riles
 *                     every living rioter; OnRally follows the shout (every Rally, the Last Rally included).
 *   a rioter          OnRioterSummoned(rioter) for every Stockade Rioter Bazil summons: D6's waves and any 301526 the
 *                     package summons through Summon (D6 tracks it: Riled, the heroic ambush). The door's stopped
 *                     rioters (the roster's cosmetic stop) are not reported. RioterMayAmbush(rioter) is asked before a
 *                     rioter in a cloud vanishes (BT5: heroic and the hard mode; false for a rioter in a duel).
 *   smoke             OnCloudAdded(cloud) and OnCloudCleared(id, why) for every cloud (his bombs, a Flurry clear, a
 *                     torch through ClearCloud, the technical ceiling, the normal 25 s life). InCloud: inside a cloud.
 *                     InSmoke: SmokeAt's answer when the package gives one (Lights Out: true in the dark, false in a
 *                     lantern), else InCloud. D6 applies InSmoke to Choking (players) and Shrouded (him), the marks'
 *                     no-warning rule and the heroic ambushes; the clouds' damage ticks are D6's registry zones and
 *                     cover only the clouds (Lights Out's room-wide choke is the package's, which skips InCloud).
 *   a dash            DashTarget(): the package's spot for BT3 (Lights Out: out of the light), else the nearest cloud.
 *   the Flurry        OnFlurry(facing, coneDeg, radiusYd) as the blades start (after the 1.5 s wind-up), then
 *                     OnFlurryTick(facing, coneDeg, radiusYd) every 0.5 s of the 3 s (s7 #24 A: 90 degrees, 8 yd; HM8
 *                     darkens the lanterns it touches). The Flurry is a TankExempt frontal (BM-S protect list, Q4).
 *   marks             ExtraMarkTargets(count): marks past the fight's players this cast (HM9: past five) fall on these
 *                     guards (the package's choice). D6 marks each with a 4 yd 1-body Soak on the guard's spot, struck
 *                     in turn with the players' marks; OnGuardStruck(guard, soakedBy) at the strike: a soaker took 60%
 *                     (no Weakened) for him, or `soakedBy` is empty and the package kills the guard.
 *   the end           OnEnd(won) first in D6's cleanup (his death: won; a wipe or an evade: not), with the fight still
 *                     usable; the package undoes everything there (its HostageTricks helpers' Clear included). The
 *                     instance sends the rescued guards back to the door after a wipe.
 *
 * Units the package summons come from Summon (despawned by D6's cleanup; `zoneInCombat` false for stalkers, Marzon
 * and anything that must not join his threat list) and registry handles go to Track (canceled with the fight). Registry
 * owner: D6 (the boss) or a stalker (rule 31). Bot shapes take `.Within(StockadeRework::BazilFloorBounds())` (rule 14).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_BAZIL_FIGHT_H
#define MOD_DUNGEON_BOSSES_STOCKADE_BAZIL_FIGHT_H

#include "BazilLogic.h"
#include "BossMechanics.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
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

namespace StockadeBazil
{
    class BazilHardMode;

    // One smoke cloud of the fight (BT2): its id (D6's, stable for the cloud's life, rising: a higher id is younger),
    // its spot and radius.
    struct Cloud
    {
        uint32 id = 0;
        Position at;
        float radius = Tune::kCloudRadiusYd;
    };

    // D6's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class BazilFight
    {
    public:
        virtual ~BazilFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was built at this pull (the armed verdict)
        virtual Mode FightMode() const = 0;             // Normal, Heroic or HardMode (BazilLogic.h)
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: on his threat list, alive, in the world, not game masters.
        virtual std::vector<Player*> FightPlayers() = 0;
        // The committed rescued mask at the pull (StockadeRework::RescuedMask; a Bazil wipe never lowers it).
        virtual uint32 RescuedMask() const = 0;
        // The live Stockade Rioters D6 tracks (waves, the package's stream through Summon; not the door's stopped
        // ones), oldest first.
        virtual std::vector<ObjectGuid> Rioters() const = 0;

        // ---- Smoke (BT2, BT3, BT6) ----
        virtual std::vector<Cloud> Clouds() const = 0;
        virtual bool InCloud(Position const& at) const = 0;
        // InCloud, or the package's SmokeAt answer when it gives one (Lights Out).
        virtual bool InSmoke(Position const& at) const = 0;
        // A cloud cleared by the package (HM4 Dextren's Torch): its zone and look go, OnCloudCleared follows. False:
        // no such cloud.
        virtual bool ClearCloud(uint32 id, char const* why) = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D6's cleanup; with `zoneInCombat`
        // it joins the fight like his waves (BossAI::JustSummoned), else it stays out of combat (stalkers, Marzon).
        // A Stockade Rioter summoned here is tracked and reported (OnRioterSummoned). nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Bazil as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group (the hard mode's own: 14 to 17); `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "stockade-build bazil <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class BazilHardMode
    {
    public:
        virtual ~BazilHardMode() = default;

        virtual void OnEngage(BazilFight& /*fight*/) { }
        virtual void OnUpdate(BazilFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(BazilFight& /*fight*/, float /*pct*/) { }
        // HM1: the stream replaces the Rally's waves (his shout still Riles every living rioter).
        virtual bool ReplacesRally() const { return false; }
        virtual void OnRally(BazilFight& /*fight*/) { }
        virtual void OnRioterSummoned(BazilFight& /*fight*/, Creature* /*rioter*/) { }
        // BT5: may this rioter, standing in a cloud, vanish and ambush (false for one in a duel)?
        virtual bool RioterMayAmbush(BazilFight& /*fight*/, Creature* /*rioter*/) { return true; }
        virtual void OnCloudAdded(BazilFight& /*fight*/, Cloud const& /*cloud*/) { }
        virtual void OnCloudCleared(BazilFight& /*fight*/, uint32 /*cloudId*/, char const* /*why*/) { }
        // Lights Out: true = smoke here (the dark), false = clear air (a lantern), nullopt = the clouds decide.
        virtual std::optional<bool> SmokeAt(BazilFight const& /*fight*/, Position const& /*at*/) const
        {
            return std::nullopt;
        }
        // BT3: where his dash goes (HM8: out of the light); nullopt = the nearest cloud (none: no dash).
        virtual std::optional<Position> DashTarget(BazilFight& /*fight*/) { return std::nullopt; }
        // A Flurry's blades start: his facing (radians), the cone's angle (degrees) and radius (s7 #24 A: 90, 8 yd).
        virtual void OnFlurry(BazilFight& /*fight*/, float /*facing*/, float /*coneDeg*/, float /*radiusYd*/) { }
        // ... and every 0.5 s of its 3 s (his facing now).
        virtual void OnFlurryTick(BazilFight& /*fight*/, float /*facing*/, float /*coneDeg*/, float /*radiusYd*/) { }
        // HM9: `count` marks past the fight's players this cast; the guards they fall on (fewer: the rest dropped).
        virtual std::vector<ObjectGuid> ExtraMarkTargets(BazilFight& /*fight*/, uint32 /*count*/) { return {}; }
        // HM9: a guard's mark is struck: `soakedBy` took the 60% for him, or is empty (the package kills the guard).
        virtual void OnGuardStruck(BazilFight& /*fight*/, ObjectGuid /*guard*/, ObjectGuid /*soakedBy*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(BazilFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D6's are already in `d`.
        virtual void DescribeExtra(BazilFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest stockade bazil state` (and the package's own `state`).
        virtual std::string Describe() const { return {}; }
    };

    using BazilHardModeFactory = std::function<std::unique_ptr<BazilHardMode>(BazilFight& fight)>;

    // D6H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterBazilHardMode(BazilHardModeFactory factory);
    // D6, at the pull of the hard mode: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<BazilHardMode> CreateBazilHardMode(BazilFight& fight);
    // A package is registered (`.dbtest stockade bazil state`).
    bool BazilHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 34).
    BazilFight* FindBazilFight(Map* map);
}

#endif

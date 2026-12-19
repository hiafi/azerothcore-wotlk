/*
 * mod-dungeon-bosses, Sunken Temple D7: Atal'alarion's hooks (engine side) for the hard mode package D7H (The Wardens
 * Return; atalalarion_hard_mode.cpp; handoff section 3.2, section 3.7). The Maraudon TheradrasFight.h shape. WP-S0
 * wrote the stub; D7 owns the AtalalarionFight half (its implementation and the registry live in
 * boss_atalalarion_rework.cpp), D7H the WardensReturnPackage half (its hooks); after both report it is the
 * orchestrator's. D7H never edits boss_atalalarion_rework.cpp: everything it needs is a hook or a fight call below; a
 * missing one is a request in its report. Pure rules and numbers: AtalalarionLogic.h (D7) and WardensReturnLogic.h
 * (D7H).
 *
 *   AtalalarionFight  what D7 offers the package, valid from the pull to the encounter's end (passed to every hook; the
 *                boss's AI implements it). Find it from anywhere (an add's AI, `.dbtest sunk atalhm`) with
 *                AtalalarionRework::FindAtalalarionFight(map): nullptr between pulls.
 *   WardensReturnPackage  the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                  AtalalarionRework::RegisterWardensReturn(
 *                    [](AtalalarionRework::AtalalarionFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7, rule 145): the sixth statue lit in order on heroic (the instance's go_sunk_atalai_statue path;
 * human users only, out of combat, Atal'alarion neither fighting nor DONE) arms the saved flag. The instance decides at
 * the pull (slot SLOT_ATALALARION IN_PROGRESS) that it is the hard mode (DATA_ATAL_HM_PULL, read by D7 in
 * JustEngagedWith after BossAI's engage) and lights the loot bit; at the kill the instance writes SLOT_HM_ATALALARION
 * and clears the flag. With the pull armed D7 asks the factory for one object and calls OnEngage (D7H sets the health
 * there, SunkenTempleRework::Health::kAtalHardMode); with none made the pull is the plain heroic (D7 logs `atal atalhm
 * no-package`; the loot bit stays the instance's).
 *
 * Units the package summons come from Summon (despawned by D7's cleanup, a DungeonKit::SummonSet: W15) and registry
 * handles go to Track (canceled with the fight). Bot shapes take `.Within(SunkenTempleRework::FloorBounds(
 * SLOT_ATALALARION))` (rule 14).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ATALALARION_FIGHT_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ATALALARION_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "Position.h"
#include "SunkenTempleRework.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;
class Unit;

namespace DungeonKit
{
    class ArenaGuard;
}

namespace AtalalarionRework
{
    class WardensReturnPackage;

    // ----------------------------------------------------------------------------------------------------------------
    // D7's half: the fight
    // ----------------------------------------------------------------------------------------------------------------
    class AtalalarionFight
    {
    public:
        virtual ~AtalalarionFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was asked for at this pull
        virtual uint64 ClockMs() const = 0;             // since the pull
        // The arena guard (a package step that moves the group pauses it: ArenaGuard::Pause / Resume).
        virtual DungeonKit::ArenaGuard* Guard() = 0;

        // A unit for the package: despawned with D7's cleanup (MANUAL_DESPAWN unless `despawnMs`).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // "sunken-temple-build atal <mechanic> hp=<pct> t=<s> <detail>"
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
        // The players the fight acts on: on the threat list, alive, in the world, not a game master, the tank too.
        virtual std::vector<Player*> FightPlayers() = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // D7H's half: the package. Every hook has a do-nothing default (the plain heroic fight).
    // ----------------------------------------------------------------------------------------------------------------
    class WardensReturnPackage
    {
    public:
        virtual ~WardensReturnPackage() = default;

        // After D7's engage: health, the package's own timers.
        virtual void OnEngage(AtalalarionFight& /*fight*/) { }
        virtual void OnUpdate(AtalalarionFight& /*fight*/, uint32 /*diff*/) { }
        // The encounter ends: the boss's death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(AtalalarionFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data (bots never fight the hard mode; kept for the GM's group checks).
        virtual void DescribeExtra(AtalalarionFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest sunk atalhm state`.
        virtual std::string Describe() const { return {}; }
    };

    using WardensReturnFactory = std::function<std::unique_ptr<WardensReturnPackage>(AtalalarionFight& fight)>;

    // D7H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterWardensReturn(WardensReturnFactory factory);
    // D7, at the hard mode pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<WardensReturnPackage> CreateWardensReturn(AtalalarionFight& fight);
    // A package is registered.
    bool WardensReturnRegistered();
    // The fight on `map` (nullptr between pulls or off map 109).
    AtalalarionFight* FindAtalalarionFight(Map* map);
}

#endif

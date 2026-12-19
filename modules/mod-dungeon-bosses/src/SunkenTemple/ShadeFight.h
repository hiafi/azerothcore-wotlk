/*
 * mod-dungeon-bosses, Sunken Temple D6: the Shade of Eranikus's hooks (engine side) for the hard mode package D6H (Wake
 * the Dreamer; shade_of_eranikus_hard_mode.cpp; handoff section 3.2, section 3.7). The Maraudon TheradrasFight.h shape.
 * WP-S0 wrote the stub; D6 owns the ShadeFight half (its implementation and the registry live in
 * boss_shade_of_eranikus_rework.cpp), D6H the WakeTheDreamerPackage half (its hooks); after both report it is the
 * orchestrator's. D6H never edits boss_shade_of_eranikus_rework.cpp: everything it needs is a hook or a fight call
 * below; a missing one is a request in its report. Pure rules and numbers: ShadeOfEranikusLogic.h (D6) and
 * WakeTheDreamerLogic.h (D6H).
 *
 *   ShadeFight  what D6 offers the package, valid from the pull to the encounter's end (passed to every hook; the
 *                boss's AI implements it). Find it from anywhere (an add's AI, `.dbtest sunk shadehm`) with
 *                ShadeRework::FindShadeFight(map): nullptr between pulls.
 *   WakeTheDreamerPackage  the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                  ShadeRework::RegisterWakeTheDreamer(
 *                    [](ShadeRework::ShadeFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7, rule 145): the Essence Font (go_essence_font_wake.cpp, D6H; human users only, heroic, out of
 * combat) sends SetGuidData(DATA_SHADE_HM_TOGGLE, player); the instance re-checks ShadeHardModeCheck and toggles the
 * saved flag. The instance decides at the pull (slot SLOT_SHADE IN_PROGRESS) that it is the hard mode
 * (DATA_SHADE_HM_PULL, read by D6 in JustEngagedWith after BossAI's engage) and lights the loot bit; at the kill the
 * instance writes SLOT_HM_SHADE and clears the flag. With the pull armed D6 asks the factory for one object and calls
 * OnEngage (D6H sets the health there, SunkenTempleRework::Health::kShadeHardMode); with none made the pull is the
 * plain heroic (D6 logs `shade shadehm no-package`; the loot bit stays the instance's).
 *
 * Units the package summons come from Summon (despawned by D6's cleanup, a DungeonKit::SummonSet: W15) and registry
 * handles go to Track (canceled with the fight). Bot shapes take `.Within(SunkenTempleRework::FloorBounds(
 * SLOT_SHADE))` (rule 14).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_FIGHT_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_FIGHT_H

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

namespace ShadeRework
{
    class WakeTheDreamerPackage;

    // ----------------------------------------------------------------------------------------------------------------
    // D6's half: the fight
    // ----------------------------------------------------------------------------------------------------------------
    class ShadeFight
    {
    public:
        virtual ~ShadeFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was asked for at this pull
        virtual uint64 ClockMs() const = 0;             // since the pull
        // The arena guard (a package step that moves the group pauses it: ArenaGuard::Pause / Resume).
        virtual DungeonKit::ArenaGuard* Guard() = 0;

        // A unit for the package: despawned with D6's cleanup (MANUAL_DESPAWN unless `despawnMs`).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // "sunken-temple-build shade <mechanic> hp=<pct> t=<s> <detail>"
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
        // The players the fight acts on: on the threat list, alive, in the world, not a game master, the tank too.
        virtual std::vector<Player*> FightPlayers() = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // D6H's half: the package. Every hook has a do-nothing default (the plain heroic fight).
    // ----------------------------------------------------------------------------------------------------------------
    class WakeTheDreamerPackage
    {
    public:
        virtual ~WakeTheDreamerPackage() = default;

        // After D6's engage: health, the package's own timers.
        virtual void OnEngage(ShadeFight& /*fight*/) { }
        virtual void OnUpdate(ShadeFight& /*fight*/, uint32 /*diff*/) { }
        // The encounter ends: the boss's death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(ShadeFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data (bots never fight the hard mode; kept for the GM's group checks).
        virtual void DescribeExtra(ShadeFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest sunk shadehm state`.
        virtual std::string Describe() const { return {}; }
    };

    using WakeTheDreamerFactory = std::function<std::unique_ptr<WakeTheDreamerPackage>(ShadeFight& fight)>;

    // D6H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterWakeTheDreamer(WakeTheDreamerFactory factory);
    // D6, at the hard mode pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<WakeTheDreamerPackage> CreateWakeTheDreamer(ShadeFight& fight);
    // A package is registered.
    bool WakeTheDreamerRegistered();
    // The fight on `map` (nullptr between pulls or off map 109).
    ShadeFight* FindShadeFight(Map* map);
}

#endif

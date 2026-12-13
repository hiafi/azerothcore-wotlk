/*
 * mod-dungeon-bosses, Razorfen Downs D6: Amnennar's hooks (engine side) for the hard mode package D6H (The Long Cold;
 * amnennar_hard_mode.cpp; handoff section 3.2, section 3.7). The Razorfen Kraul CharlgaFight.h shape. WP-S0 wrote the
 * stub; D6 owns the AmnennarFight half (its implementation and the registry live in
 * boss_amnennar_the_coldbringer_rework.cpp), D6H the AmnennarHardMode half (its hooks); after both report it is the
 * orchestrator's. D6H never edits boss_amnennar_the_coldbringer_rework.cpp: everything it needs is a hook or a fight
 * call below; a missing one is a request in its report. Pure rules and numbers: AmnennarLogic.h (D6) and
 * TheLongColdLogic.h (D6H).
 *
 *   AmnennarFight    what D6 offers the package, valid from his pull to the encounter's end (passed to every hook;
 *                    Amnennar's AI implements it). Find it from anywhere (an add's AI, `.dbtest rfd longcold`) with
 *                    AmnennarRework::FindAmnennarFight(map): nullptr between pulls.
 *   AmnennarHardMode the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                        AmnennarRework::RegisterAmnennarHardMode(
 *                            [](AmnennarRework::AmnennarFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7, rule 120): the Coldbringer's Phylactery (go_coldbringers_phylactery.cpp, D6H; human users only)
 * sets DATA_LONG_COLD_ARMED; the instance decides at his pull that it is the hard mode (DATA_LONG_COLD_PULL, read by D6
 * in JustEngagedWith after BossAI's engage) and lights the loot bit. With the pull armed D6 asks the factory for one
 * object and calls OnEngage (D6H sets his health to RazorfenDownsRework::Health::kLongCold there); with none made the
 * pull is his plain heroic (D6 logs `amnennar longcold no-package`; the loot bit stays the instance's).
 *
 * Units the package summons come from Summon (despawned by D6's cleanup, a DungeonKit::SummonSet: W15) and registry
 * handles go to Track (canceled with the fight). Registry owner: D6 (the boss) or a stalker (rule 31). Bot shapes take
 * `.Within(RazorfenDownsRework::FloorBounds(SLOT_AMNENNAR))` (rule 14). The Cast Down climb pauses the arena guard
 * through Guard() (KT-RFD's ArenaGuard::Pause / Resume with kGuardPauseClimb; RazorfenDownsKit::Climb).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_AMNENNAR_FIGHT_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_AMNENNAR_FIGHT_H

#include "AmnennarLogic.h"
#include "BossMechanics.h"
#include "Define.h"
#include "Position.h"
#include "RazorfenDownsRework.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Map;

namespace DungeonKit
{
    class ArenaGuard;
}

namespace AmnennarRework
{
    class AmnennarHardMode;

    // ----------------------------------------------------------------------------------------------------------------
    // D6's half: the fight
    // ----------------------------------------------------------------------------------------------------------------
    class AmnennarFight
    {
    public:
        virtual ~AmnennarFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was asked for at this pull
        virtual uint64 ClockMs() const = 0;             // since his pull
        // His arena guard (the climb pauses it: ArenaGuard::Pause(kGuardPauseClimb) / Resume).
        virtual DungeonKit::ArenaGuard* Guard() = 0;

        // A unit for the package: despawned with D6's cleanup (MANUAL_DESPAWN unless `despawnMs`).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // "razorfen-downs-build amnennar <mechanic> hp=<pct> t=<s> <detail>"
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // D6H's half: the package. Every hook has a do-nothing default (the plain heroic fight).
    // ----------------------------------------------------------------------------------------------------------------
    class AmnennarHardMode
    {
    public:
        virtual ~AmnennarHardMode() = default;

        // After D6's engage: health, the package's own timers.
        virtual void OnEngage(AmnennarFight& /*fight*/) { }
        virtual void OnUpdate(AmnennarFight& /*fight*/, uint32 /*diff*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(AmnennarFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data (bots never fight the hard mode; kept for the GM's group checks).
        virtual void DescribeExtra(AmnennarFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest rfd longcold state`.
        virtual std::string Describe() const { return {}; }
    };

    using AmnennarHardModeFactory = std::function<std::unique_ptr<AmnennarHardMode>(AmnennarFight& fight)>;

    // D6H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterAmnennarHardMode(AmnennarHardModeFactory factory);
    // D6, at the hard mode pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<AmnennarHardMode> CreateAmnennarHardMode(AmnennarFight& fight);
    // A package is registered.
    bool AmnennarHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 129).
    AmnennarFight* FindAmnennarFight(Map* map);
}

#endif

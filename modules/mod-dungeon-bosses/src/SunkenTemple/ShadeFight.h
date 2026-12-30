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
 *
 * D6's hooks for the hard mode (D6-SHADEFIGHT-READY.txt; the spec's Hard mode, S:1419-1465, handoff D6H digest):
 *   the clouds   AddCloud (a stage 2 bed where an add died: count-1 on heroic, the coming Waking Nightmare's Soak
 *                covers it like any cloud), RemoveCloud (the Wanderer drinks one), Clouds (where they are),
 *                SetCloudRise (stage 2: none rise any more), SetCloudLifeMs (the hard mode's 20 s clouds)
 *   the sleeps   SetDreamerSleeps (stage 2: his own sleeps stop, no Dreamwalker), PutToSleep (Lull: a 2 s sleep as a
 *                cloud's, Restless after), IsAsleep, TimesSlept
 *   the clock    NextNightmareAtMs (the P4 BeatClock's beat: the hold until 15 s before it), NightmaresLanded
 *   the events   WakeTheDreamerPackage::OnDreamerSleeps (a brood wave with each sleep), OnNightmareCast,
 *                OnNightmareLanded (the sleepers), OnAddDied (every add of the fight: the stage 2 beds)
 * Every time is on the fight's clock (ClockMs, ms since the pull).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_FIGHT_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_SHADE_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "ObjectGuid.h"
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

        // ---- D6's hooks for the hard mode (D6-SHADEFIGHT-READY.txt) ----

        // A Deep Slumber cloud (5 yd) at `at`, armed after `armMs` (the marker shows at once), for `lifeMs`. On heroic
        // (the hard mode is heroic) one sleeper a cloud: it goes when its sleeper wakes. The next Waking Nightmare's
        // Soak covers it like any cloud alive past the landing (a stage 2 bed: AddCloud(pos, 15000, 0, "bed",
        // TAG_HM_BED)); a cloud raised during the Nightmare's bar gets its own count-1 Soak when it arms in time.
        // `soakTag` is the tag its Soak posts (0: D6's TAG_SH_NIGHTMARE_SOAK 1511). Returns its id (0: refused).
        virtual uint32 AddCloud(Position const& at, uint32 lifeMs, uint32 armMs, char const* why, uint32 soakTag = 0)
            = 0;
        // The cloud goes now (the Wanderer drinks it). Its sleeper, if any, sleeps on to the end of the 2 s.
        virtual void RemoveCloud(uint32 id, char const* why) = 0;
        struct CloudView
        {
            uint32 id = 0;
            Position at;                    // the center (z on the floor)
            float radius = 0.f;
            bool armed = false;
            ObjectGuid sleeper;             // heroic: the one who sleeps in it now (empty: free)
            uint64 expiresAtMs = 0;         // the fight's clock
        };
        virtual std::vector<CloudView> Clouds() const = 0;
        // false: no cloud rises any more (stage 2: "no clouds rise any more"); true again restores the timetable.
        virtual void SetCloudRise(bool on) = 0;
        // The life of the clouds he raises from now (the hard mode's 20 s; 0: his own, 30 s).
        virtual void SetCloudLifeMs(uint32 lifeMs) = 0;

        // false: his own sleeps stop (stage 2 "he no longer sleeps": no Dreamwalker, no heal); a sleep running ends.
        virtual void SetDreamerSleeps(bool on) = 0;
        // A 2 s sleep on `player` (Lull; never the longer one of a cloud entered during the Nightmare's bar): 90%
        // less damage taken, then Restless (heroic +5 s a sleep); counts as a sleep. False: dead, Restless, already
        // asleep, or immune.
        virtual bool PutToSleep(Player* player, char const* why) = 0;
        virtual bool IsAsleep(Player const* player) const = 0;
        virtual uint32 TimesSlept(Player const* player) const = 0;

        // The next Waking Nightmare's landing on the fight's clock (its cast starts 4 s before).
        virtual uint64 NextNightmareAtMs() const = 0;
        virtual uint32 NightmaresLanded() const = 0;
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
        // His k-th own sleep starts (0-based: 30, 75, 120 s; never once SetDreamerSleeps(false)): the brood waves.
        virtual void OnDreamerSleeps(ShadeFight& /*fight*/, uint32 /*k*/) { }
        // The k-th Waking Nightmare's 4 s cast starts (0-based); it lands at `landsAtMs` (the fight's clock).
        virtual void OnNightmareCast(ShadeFight& /*fight*/, uint32 /*k*/, uint64 /*landsAtMs*/) { }
        // The k-th Waking Nightmare landed; `sleepers` slept through it (the rest took the awake hit).
        virtual void OnNightmareLanded(ShadeFight& /*fight*/, uint32 /*k*/, std::vector<ObjectGuid> const& /*sleepers*/)
        {
        }
        // Any add of the fight died (his whelps, the personal Nightmares, a Dreamwalker, the package's own summons):
        // the stage 2 beds. Called from the boss's SummonedCreatureDies, before the corpse goes.
        virtual void OnAddDied(ShadeFight& /*fight*/, Creature* /*add*/, Unit* /*killer*/) { }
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

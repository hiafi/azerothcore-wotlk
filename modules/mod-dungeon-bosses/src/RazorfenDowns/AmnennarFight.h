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
 * object and calls OnEngage (D6H sets his health to TheLongCold::Tune::kHealth there); with none made the
 * pull is his plain heroic (D6 logs `amnennar longcold no-package`; the loot bit stays the instance's).
 *
 * Units the package summons come from Summon (despawned by D6's cleanup, a DungeonKit::SummonSet: W15) and registry
 * handles go to Track (canceled with the fight). Registry owner: D6 (the boss) or a stalker (rule 31). Bot shapes take
 * `.Within(RazorfenDownsRework::FloorBounds(SLOT_AMNENNAR))` (rule 14) at the summit; a ramp shape takes the ramp's
 * own bounds (D6H's). The Cast Down climb pauses the arena guard through Guard() (KT-RFD's ArenaGuard::Pause / Resume
 * with kGuardPauseClimb; RazorfenDownsKit::Climb).
 *
 * The Long Cold through D6's calls (WP-D6, 2026-12-13):
 *   - OnEngage: Numbers() is this pull's AmnennarNumbers (NumbersFor(heroic)); raise any value there or later and D6
 *     reads it at every firing: `Numbers().decayLifeMs = 0` makes every later Death and Decay last the fight (ruling
 *     27); `Numbers().maxLiveDecays` and `maxDriftingStorms` cap them (the oldest ends as a new one comes);
 *     AmnennarLogic.h NumbersAtLeast(Numbers(), NumbersFor(true)) and CapsAtLeastHeroic(Numbers()) are the "at least
 *     heroic" checks (section 3.7).
 *   - The climb (R-1-C M-1, the spec "he cannot see the ramp"): OnClimb(player) true keeps a player out of his summit
 *     kit (Blizzard marks, Shadow Bolt and the Volley, Frostbolt, Wrath, Death and Decay under his target waits);
 *     ClimbAura() is excluded from his summit shapes (storms, Death and Decay, the summit spectres' novas), which also
 *     keep the summit's height band (Amnennar::Tune::kSummitZToleranceYd).
 *   - Cast Down: Hold(true, "cast-down") as the climb lands the group (his casts, his melee and his movement stop; his
 *     cast timers stand still; every storm still chasing a mark lets go of it and drifts in the room for the fight;
 *     queued Ice Lances drop), Hold(false, "...") at the climb's onResume (he picks his victim back up; the timers run
 *     on from where they stood). The fight's own clock (ClockMs) and the heroic spectre trickle (one more every 20 s
 *     after 30%) keep running while held: "the summit keeps filling" (spec, hard mode 4). Death and Decay, the
 *     summit's storms and spectres stay. D6 lifts a hold at every exit (Reset, evade, death).
 *   - The ramp spectres' novas: SpectreNova(spectre, kind, radius, pct, tag, false, &rampBounds) from the package's own
 *     Roamers' onGlow returns the registered circle (the spectre's nova with D6's riders: Frozen, or Shadow Nova's
 *     Grave Rot at Numbers().graveRotPct; no Ice Lance with `lance` false: "No Ice Lance on the ramp");
 *     SpectreNovaLook(spectre, kind) from its onFire plays the burst; SpectreGlowSpell() is the glow look for its
 *     RoamSpec::glowSpell.
 *   - Say(group): his creature_text; D6H's Cast Down yells are groups Amnennar::kTextGroupHardModeFirst (10) to 19,
 *     written by D6H's own rev.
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
class Player;
class Unit;
class WorldObject;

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
        virtual uint64 ClockMs() const = 0;             // since his pull (keeps running through a Hold)
        // His arena guard (the climb pauses it: ArenaGuard::Pause(kGuardPauseClimb) / Resume).
        virtual DungeonKit::ArenaGuard* Guard() = 0;

        // A unit for the package: despawned with D6's cleanup (MANUAL_DESPAWN unless `despawnMs`).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // "razorfen-downs-build amnennar <mechanic> hp=<pct> t=<s> <detail>"
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;

        // ---- D6 (WP-D6, AmnennarLogic.h): the players, the numbers, the hold, the spectres ------------------------

        // The players of the fight: alive, not a GM, on his map (rule 93: the tank included).
        virtual std::vector<Player*> FightPlayers() = 0;
        // This pull's values (NumbersFor(heroic) at the pull). Raise any in OnEngage or later; D6 reads them each time.
        virtual Amnennar::AmnennarNumbers& Numbers() = 0;
        // The reference-row amount of `pct` on `target` (DungeonKit::RefFlatOn with him as owner; the tank row on the
        // tank), for a package hit of its own.
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group `group` (Amnennar::AmnennarTexts; 10-19 are the package's).
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // His stage by health (the summit's marks: 70, 55, 30).
        virtual Amnennar::Stage CurrentStage() const = 0;

        // The Cast Down hold: on, his casts, melee and movement stop (cast timers frozen; storms let go of their marks
        // and drift; queued Ice Lances drop); off, he takes his victim back and the timers run on. Not nested: the
        // last call wins. Logged `amnennar hold on|off why=<why>`.
        virtual void Hold(bool on, char const* why) = 0;
        virtual bool Held() const = 0;

        // The summit's spectres now (alive, roaming: frost and shadow; the package's own are not counted).
        virtual uint32 SpectreCount() const = 0;
        // The nova circle of a spectre the package owns (its Roamers' onGlow; the glow is the warning): `radiusYd`,
        // `pct` (non-tank and tank rows), Weakened, the kind's resolve copy and rider (Frost: Frozen 3 s; Shadow:
        // Grave Rot at Numbers().graveRotPct), `tag`; `lance`: Shatter's Ice Lance on each Frozen player (the summit
        // only). Bots: `.Within(*bounds)` when given (the ramp's), else the summit's FloorBounds. Returned for the
        // Roamers to keep (they cancel it); not tracked by D6.
        virtual BossMechanics::MechanicHandle SpectreNova(Creature* spectre, Amnennar::SpectreKind kind, float radiusYd,
            float pct, uint32 tag, bool lance, BossMechanics::SpotBounds const* bounds = nullptr) = 0;
        // The nova's burst look on the spectre (its Roamers' onFire).
        virtual void SpectreNovaLook(Creature* spectre, Amnennar::SpectreKind kind) = 0;
        // The 2 s glow look (RoamSpec::glowSpell).
        virtual uint32 SpectreGlowSpell() const = 0;

        // Rebuilds his boss data (Describe, then DescribeExtra) after a change the bots should see.
        virtual void RefreshDescriptors() = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // D6H's half: the package. Every hook has a do-nothing default (the plain heroic fight).
    // ----------------------------------------------------------------------------------------------------------------
    class AmnennarHardMode
    {
    public:
        virtual ~AmnennarHardMode() = default;

        // After D6's engage: health, the package's own timers, Numbers().
        virtual void OnEngage(AmnennarFight& /*fight*/) { }
        // Every tick of the fight, held or not (after D6's own update).
        virtual void OnUpdate(AmnennarFight& /*fight*/, uint32 /*diff*/) { }
        // R-1-C M-1: `player` was cast down and is not back at the summit; D6 never picks, places on or hits them with
        // his summit kit.
        virtual bool OnClimb(Player const* /*player*/) const { return false; }
        // The aura every climber carries (0: none): D6's summit shapes exclude its bearers (Eligibility::excludeAuras).
        virtual uint32 ClimbAura() const { return 0; }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here (D6 lifts the hold after).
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

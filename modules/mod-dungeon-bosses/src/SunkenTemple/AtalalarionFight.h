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
 * and clears the flag. With the pull armed D7 asks the factory for one object, puts the package's DescribeExtra into
 * the boss data (Mechanic::Describe, before anything else edits it) and calls OnEngage (D7H sets the health there,
 * SunkenTempleRework::Health::kAtalHardMode); with none made the pull is the plain heroic (D7 logs `atal atalhm
 * no-package`; the loot bit stays the instance's).
 *
 * The hard mode's chains (D7 2026-12-19): the package turns D7's own chains off in OnEngage (SetAutoChains(false):
 * no seal lights and no chain falls by the clock, nothing was lit yet) and drives them: LightSeal when a Defender
 * lands (the circle, the statue's glow and the bots' Park), DropChain when he dies (Bound or missed exactly as on
 * heroic: the roar or the lash and Unbound, Fury cleared by a bind, the statue spent, the seal dark), SetNextSeal for
 * the Slam's tank Spot. D7's 20 s cycle (the Tremor at 6 s, the Slam at 12 s, the bleed at 16 s), Fury and Unbound run
 * on as on heroic. ScaleHit gives the package rule 148's scale for its taken powers (DefenderPowers::SetPctScale).
 *
 * Units the package summons come from Summon (despawned by D7's cleanup, a DungeonKit::SummonSet: W15) and registry
 * handles go to Track (ended with the fight). Bot shapes take `.Within(SunkenTempleRework::FloorBounds(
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
class SpellInfo;
class Unit;

namespace DungeonKit
{
    class ArenaGuard;
}

namespace AtalalarionRework
{
    class WardensReturnPackage;

    // What a chain did (DropChain).
    enum class ChainResult : uint8
    {
        Refused,        // no such statue, a spent one (heroic), or no fight
        Bound,          // he stood in the seal: Bound 6 s and the roar
        Missed          // outside it: the lash and Unbound
    };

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

        // A unit for the package: despawned with D7's cleanup (MANUAL_DESPAWN unless `despawnMs`). `zoneInCombat`
        // false: the summon stays out of combat (BossAI::JustSummoned's zone call is skipped for it too; R-1 GC n1).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle ended with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // "sunken-temple-build atal <mechanic> hp=<pct> t=<s> <detail>"
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
        // The players the fight acts on: on the threat list, alive, in the world, not a game master, the tank too.
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- the chains (D7 2026-12-19) ----
        // Off: no seal lights and no chain falls by the clock (D7's heroic and normal chains); what D7 had lit goes
        // dark. The package calls it in OnEngage and drives the chains itself.
        virtual void SetAutoChains(bool on) = 0;
        virtual bool AutoChains() const = 0;
        // Lights `statue`'s seal (1 to 6): the circle (GO 301623), the statue's glow and the bots' Park (tag 1540,
        // tanks only; `parkMs` its warning, 0: until the chain or UnlightSeal). The boss emote names him. False: a
        // spent statue (heroic), a bad number, or no fight.
        virtual bool LightSeal(uint32 statue, char const* why, uint32 parkMs = 0) = 0;
        // The seal, its glow and its Park go (no chain).
        virtual void UnlightSeal(uint32 statue) = 0;
        virtual bool SealLit(uint32 statue) const = 0;
        // He stands in `statue`'s seal now (the chain's judge).
        virtual bool InSeal(uint32 statue) const = 0;
        // The chain falls into `statue`'s seal now: Bound (the roar, Fury cleared) or missed (the lash, one more
        // Unbound), the chain's look, the seal dark, the statue spent on heroic. Then OnChain on the package.
        virtual ChainResult DropChain(uint32 statue, char const* why) = 0;
        virtual bool StatueSpent(uint32 statue) const = 0;
        virtual uint32 ChainsFallen() const = 0;
        // The seal the Slam's tank Spot leans toward (0: none; D7's own chains set it as each seal lights).
        virtual void SetNextSeal(uint32 statue) = 0;
        virtual uint32 NextSeal() const = 0;

        // ---- his state ----
        virtual bool Bound() const = 0;                 // a chain holds him (6 s)
        virtual bool Stunned() const = 0;               // the bind's first 2 s (no melee, no bar starts)
        virtual uint64 MsSinceBind() const = 0;         // since the last bind (the pull before the first)
        virtual float FuryPct() const = 0;              // heroic: 2% a second since the last bind (0 on normal)
        virtual uint32 UnboundStacks() const = 0;
        // Rule 148: an avoidable hit's pct as his own Tremor and Slam take it (heroic: through Fury, then Unbound;
        // normal: unchanged). For DefenderPowers::SetPctScale.
        virtual float ScaleHit(float pct) const = 0;
        // The ms into his 20 s cycle (0 at the pull and at every 20 s; SunkenTempleKitLogic.h kTakenCycleMs).
        virtual uint32 CycleMs() const = 0;
        // creature_text 8580 group `group` (D7's 0-9; the package's 10 and up), `target` the %s / $n.
        virtual void Say(uint8 group, Unit* target = nullptr) = 0;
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

        // ---- D7 2026-12-19 ----
        // A chain fell (DropChain: D7's own or the package's): `bound` he was in the seal.
        virtual void OnChain(AtalalarionFight& /*fight*/, uint32 /*statue*/, bool /*bound*/) { }
        // The boss's own AI hooks, forwarded after D7's (DefenderPowers' bars, Shield Wall).
        virtual void OnSpellCast(AtalalarionFight& /*fight*/, SpellInfo const* /*spell*/) { }
        virtual void OnSpellFailed(AtalalarionFight& /*fight*/, SpellInfo const* /*spell*/) { }
        virtual void OnDamageTaken(AtalalarionFight& /*fight*/, Unit* /*attacker*/, uint32& /*damage*/) { }
        // One landed melee swing of his on `victim` (DamageDealt with DIRECT_DAMAGE: a hit, crit, glance or crush,
        // absorbed or not; a miss, dodge or parry never comes here; his victim only, never a split aura's share,
        // RF-1A MN-1). The taken Rending stacks its bleed per swing (R-1 GC M1, ruling #6 A).
        virtual void OnMeleeHit(AtalalarionFight& /*fight*/, Unit* /*victim*/) { }
        // A unit summoned through Summon died (a pit Defender, a ward).
        virtual void OnSummonDied(AtalalarionFight& /*fight*/, Creature* /*summon*/, Unit* /*killer*/) { }
        // While true D7 starts no bar and holds his melee (the package's own bar on him: DefenderPowers::Busy).
        virtual bool Busy(AtalalarionFight& /*fight*/) { return false; }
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

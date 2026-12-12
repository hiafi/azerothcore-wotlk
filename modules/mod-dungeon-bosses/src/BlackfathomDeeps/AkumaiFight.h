/*
 * mod-dungeon-bosses, Blackfathom Deeps D8: Aku'mai's hooks (engine side) for the hard mode package D8H (The Void;
 * akumai_hard_mode.cpp; handoff section 3.1, section 3.7). The Razorfen Kraul CharlgaFight.h shape. WP-S0 wrote the
 * stub; D8 owns the AkumaiFight half (its implementation and the registry live in boss_akumai_rework.cpp), D8H the
 * AkumaiHardMode half (its hooks); after both report it is the orchestrator's. D8H never edits boss_akumai_rework.cpp:
 * everything it needs is a hook or a fight call below; a missing one is a request in its report. Pure rules and
 * numbers: AkumaiLogic.h (D8) and TheVoidLogic.h (D8H).
 *
 *   AkumaiFight      what D8 offers the package, valid from her pull to the encounter's end (passed to every hook;
 *                    Aku'mai's AI implements it). Find it from anywhere (an add's AI, `.dbtest bfd void`) with
 *                    AkumaiRework::FindAkumaiFight(map): nullptr between pulls.
 *   AkumaiHardMode   the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                        AkumaiRework::RegisterAkumaiHardMode(
 *                            [](AkumaiRework::AkumaiFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7): the Twilight Reliquary (go_twilight_reliquary.cpp, D8H; human users only) sets
 * DATA_VOID_ARMED; the instance decides at her pull that it is the hard mode (DATA_VOID_PULL, read by D8 in
 * JustEngagedWith after BossAI's engage) and lights the loot bit. With the pull armed D8 asks the factory for one
 * object and calls OnEngage (D8H sets her health to BlackfathomDeepsRework::Health::kTheVoid there); with none made
 * the pull is her plain heroic (D8 logs `akumai void no-package`; the loot bit stays the instance's).
 *
 * Units the package summons come from Summon (despawned by D8's cleanup, a DungeonKit::SummonSet: W15) and registry
 * handles go to Track (canceled with the fight). Registry owner: D8 (the boss) or a stalker (rule 31). Bot shapes take
 * `.Within(BlackfathomDeepsRework::FloorBounds(SLOT_AKUMAI))` (rule 14).
 *
 * The Void through D8's calls (WP-D8): SetStackDef(Seep, ...) once (its aura, no tick, NPC_VOID_GLOBULE, its burst,
 * washAt 3 for every role), SetKit(<the Void kit>) at 50% (Shadow, Seep, puddlesStay), Numbers() for any value raised,
 * RefillPool at a Voidspawn's death, Say(TEXT_VOID_PULL / TEXT_DARK_PROTECTION). D8 does the rest by the def: a wash
 * takes Seep before Corrosion and raises a globule of each kind a stack (the Void Globule summoned by its entry, with
 * its washer's threat, its AI the package's), the heroic burst at 10 s adds the globule's own kind, and the Void
 * Globules rank over the Corrosive ones in the kill order (Tune::kVoidLadderTop).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_AKUMAI_FIGHT_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_AKUMAI_FIGHT_H

#include "AkumaiLogic.h"
#include "BlackfathomDeepsRework.h"
#include "BossMechanics.h"
#include "Define.h"
#include "Position.h"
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

namespace AkumaiRework
{
    class AkumaiHardMode;

    // ----------------------------------------------------------------------------------------------------------------
    // D8's half: the fight
    // ----------------------------------------------------------------------------------------------------------------
    class AkumaiFight
    {
    public:
        virtual ~AkumaiFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was asked for at this pull
        virtual uint64 ClockMs() const = 0;             // since her pull

        // A unit for the package: despawned with D8's cleanup (MANUAL_DESPAWN unless `despawnMs`).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // "blackfathom-deeps-build akumai <mechanic> hp=<pct> t=<s> <detail>"
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;

        // ---- D8 (WP-D8, AkumaiLogic.h): the fight's players, numbers, stacks, kit and pools ----------------------

        // The players of the fight: alive, not a GM, in combat with her (rule 93: the tank included).
        virtual std::vector<Player*> FightPlayers() = 0;
        // This pull's values (NumbersFor(heroic) at the pull). Raise any in OnEngage or later; read every time.
        virtual Akumai::AkumaiNumbers& Numbers() = 0;
        // The reference-row amount of `pct` on `target` (DungeonKit::RefFlatOn with her as owner; the tank row on the
        // tank), for a package hit of its own.
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // Her creature_text group `group` (Akumai::AkumaiTexts; 2 and 3 are the package's lines).
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;

        // The stacks. D8's ledger is the truth (rule 25), the kind's aura follows it; a kind whose def is unset
        // (Seep until SetStackDef) is never added. AddStacks returns the new count (the technical ceiling applies,
        // logged); a wash or the encounter's end clears them.
        virtual uint32 Stacks(Unit const* unit, Akumai::StackKind kind) const = 0;
        virtual uint32 AddStacks(Unit* unit, Akumai::StackKind kind, int32 delta) = 0;
        // A kind's rules (Corrosion is D8's CorrosionDef; Seep: set it in OnEngage). The pools' bot rule (ClaimAt) is
        // rebuilt from every set def at once: washAt / tankWashAt of each kind are terms of one BotCondition.
        virtual void SetStackDef(Akumai::StackKind kind, Akumai::StackDef const& def) = 0;
        virtual Akumai::StackDef const& StackDefOf(Akumai::StackKind kind) const = 0;
        // What her Blast, Bite, Cloud and Spit cast and add from now on (the Void kit at 50%); a running bar or a
        // registered shape keeps the kit it started with.
        virtual void SetKit(Akumai::KitSpells const& kit) = 0;
        virtual Akumai::KitSpells const& Kit() const = 0;

        // The four Cleansing Pools (index 0-3: BlackfathomDeepsRework::kAkumaiPools; their stalkers are D8's).
        virtual uint32 PoolCount() const = 0;
        virtual Position PoolSpot(uint32 index) const = 0;
        virtual uint32 WashesLeft(uint32 index) const = 0;      // 0 on normal (no limit) and when dark
        virtual bool PoolDark(uint32 index) const = 0;
        // Fills pool `index` to `washes` (a Voidspawn's death: 8); a dark pool glows again and the bots may claim it.
        virtual void RefillPool(uint32 index, uint32 washes, char const* why) = 0;

        // Rebuilds her boss data (Describe, DescribeExtra, the globules' kill order) after a phase change.
        virtual void RefreshDescriptors() = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // D8H's half: the package. Every hook has a do-nothing default (the plain heroic fight).
    // ----------------------------------------------------------------------------------------------------------------
    class AkumaiHardMode
    {
    public:
        virtual ~AkumaiHardMode() = default;

        // After D8's engage: health, the package's own timers.
        virtual void OnEngage(AkumaiFight& /*fight*/) { }
        virtual void OnUpdate(AkumaiFight& /*fight*/, uint32 /*diff*/) { }
        // The encounter ends: her death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(AkumaiFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data (bots never fight the hard mode; kept for the GM's group checks).
        virtual void DescribeExtra(AkumaiFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest bfd void state`.
        virtual std::string Describe() const { return {}; }
    };

    using AkumaiHardModeFactory = std::function<std::unique_ptr<AkumaiHardMode>(AkumaiFight& fight)>;

    // D8H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterAkumaiHardMode(AkumaiHardModeFactory factory);
    // D8, at the hard mode pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<AkumaiHardMode> CreateAkumaiHardMode(AkumaiFight& fight);
    // A package is registered.
    bool AkumaiHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 48).
    AkumaiFight* FindAkumaiFight(Map* map);
}

#endif

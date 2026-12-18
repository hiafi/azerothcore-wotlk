/*
 * mod-dungeon-bosses, Maraudon D9: Princess Theradras's hooks (engine side) for the hard mode package D9H (Mother of
 * the Centaur; theradras_hard_mode.cpp; handoff section 3.2, section 3.7). The Razorfen Downs AmnennarFight.h shape.
 * WP-S0 wrote the stub; D9 owns the TheradrasFight half (its implementation and the registry live in
 * boss_princess_theradras_rework.cpp), D9H the MotherOfTheCentaurPackage half (its hooks); after both report it is the
 * orchestrator's. D9H never edits boss_princess_theradras_rework.cpp: everything it needs is a hook or a fight call
 * below; a missing one is a request in its report. Pure rules and numbers: TheradrasLogic.h (D9) and
 * MotherOfTheCentaurLogic.h (D9H).
 *
 *   TheradrasFight             what D9 offers the package, valid from her pull to the encounter's end (passed to every
 *                              hook; Theradras's AI implements it). Find it from anywhere (an add's AI, `.dbtest mara
 *                              mother`) with TheradrasRework::FindTheradrasFight(map): nullptr between pulls.
 *   MotherOfTheCentaurPackage  the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                                TheradrasRework::RegisterMotherOfTheCentaur(
 *                                  [](TheradrasRework::TheradrasFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7, rule 127): Zaetar's Bound Spirit (npc_zaetar_bound_spirit.cpp, D9H; human users only, an Amulet
 * of Union) sends SetGuidData(DATA_HARD_MODE_ARM, player); the instance decides at her pull that it is the hard mode
 * (DATA_HARD_MODE_PULL, read by D9 in JustEngagedWith after BossAI's engage) and lights the loot bit. With the pull
 * armed D9 asks the factory for one object and calls OnEngage (D9H sets her health to MaraudonRework::Health::kMother
 * there); with none made the pull is her plain heroic (D9 logs `theradras mother no-package`; the loot bit stays the
 * instance's). The amulet taken at the kill is the instance's (never the package's).
 *
 * Units the package summons come from Summon (despawned by D9's cleanup, a DungeonKit::SummonSet: W15) and registry
 * handles go to Track (canceled with the fight). Registry owner: D9 (the boss) or a stalker (rule 31). Bot shapes take
 * `.Within(MaraudonRework::FloorBounds(SLOT_THERADRAS))` (rule 14); every random pick goes through the floor filter
 * (MaraudonShared.h FloorFilterFor(SLOT_THERADRAS, ...), rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_THERADRAS_FIGHT_H
#define MOD_DUNGEON_BOSSES_MARAUDON_THERADRAS_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "MaraudonRework.h"
#include "Position.h"
#include "TheradrasLogic.h"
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

namespace TheradrasRework
{
    class MotherOfTheCentaurPackage;

    // ----------------------------------------------------------------------------------------------------------------
    // D9's half: the fight
    // ----------------------------------------------------------------------------------------------------------------
    class TheradrasFight
    {
    public:
        virtual ~TheradrasFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was asked for at this pull
        virtual uint64 ClockMs() const = 0;             // since her pull
        // Her arena guard (a package step that moves the group pauses it: ArenaGuard::Pause / Resume).
        virtual DungeonKit::ArenaGuard* Guard() = 0;

        // A unit for the package: despawned with D9's cleanup (MANUAL_DESPAWN unless `despawnMs`).
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0, bool zoneInCombat = true) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // "maraudon-build theradras <mechanic> hp=<pct> t=<s> <detail>"
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;

        // D9 (2026-12-17): the fight calls the package uses.
        // The players the fight acts on: on her threat list, alive, in the world, not a game master, the tank too.
        virtual std::vector<Player*> FightPlayers() = 0;
        // This pull's numbers (TheradrasLogic.h Numbers; NumbersFor(heroic) at her engage, before OnEngage). Raise
        // them in OnEngage (pinColumn, cracking, griefClockMs ...); D9 reads them at every beat, so a later change
        // counts from the next beat. Keep NumbersAtLeast(Numbers(), NumbersFor(true)) (rule 136).
        virtual Theradras::Numbers& Numbers() = 0;
        // DungeonKit::RefFlatOn with her as the owner: `pct` % of the reference row of `target`'s role.
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // creature_text 12201 `group` (D9H's own lines are groups 10-19); `target` for a $n line.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // The bonds: cracks, broken, when (ClockMs at the break).
        virtual Theradras::Bonds const& BondStates() const = 0;
        virtual uint32 BrokenCount() const = 0;
        // Her Grief stacks now (the aura's count).
        virtual uint32 GriefStacks() const = 0;
        // The bond's pillar unit (302092-302094; a stump once broken), nullptr while it is not spawned.
        virtual Creature* BondUnit(Theradras::Bond bond) = 0;
        // Every standing bond breaks at once (D9H's Free): each one's power ends, Unbound starts (heroic), a Grief
        // stack each and the heroic clock (Numbers().griefClockMs > 0) starts. `why` goes to the log. No yell (the
        // package says its own line).
        virtual void ShatterAll(char const* why) = 0;
        // Describe (her Descriptor) again, with the package's DescribeExtra.
        virtual void RefreshDescriptors() = 0;
        // The platform's bot bounds (the dry floor round the Remains; TheradrasLogic.h PlatformPolygon): for every
        // bot shape the package registers (rule 14).
        virtual BossMechanics::SpotBounds Bounds() const = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // D9H's half: the package. Every hook has a do-nothing default (the plain heroic fight).
    // ----------------------------------------------------------------------------------------------------------------
    class MotherOfTheCentaurPackage
    {
    public:
        virtual ~MotherOfTheCentaurPackage() = default;

        // After D9's engage: health, the package's own timers.
        virtual void OnEngage(TheradrasFight& /*fight*/) { }
        virtual void OnUpdate(TheradrasFight& /*fight*/, uint32 /*diff*/) { }
        // The encounter ends: her death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(TheradrasFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data (bots never fight the hard mode; kept for the GM's group checks).
        virtual void DescribeExtra(TheradrasFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest mara mother state`.
        virtual std::string Describe() const { return {}; }
    };

    using MotherOfTheCentaurFactory = std::function<std::unique_ptr<MotherOfTheCentaurPackage>(TheradrasFight& fight)>;

    // D9H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterMotherOfTheCentaur(MotherOfTheCentaurFactory factory);
    // D9, at the hard mode pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<MotherOfTheCentaurPackage> CreateMotherOfTheCentaur(TheradrasFight& fight);
    // A package is registered.
    bool MotherOfTheCentaurRegistered();
    // The fight on `map` (nullptr between pulls or off map 349).
    TheradrasFight* FindTheradrasFight(Map* map);
}

#endif

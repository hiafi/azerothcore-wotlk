/*
 * mod-dungeon-bosses, Uldaman D9: Archaedas's hooks (engine side) for the hard mode package D9H (The Makers' Lights,
 * archaedas_hard_mode.cpp; handoff section 3.2 item 7, section 3.7). The Zul'Farrak PoolFight.h / Gnomeregan
 * ThermapluggFight.h shape. WP-S0 wrote this stub; WP-D9 owns it from now on (fills the interface as its fight needs
 * and implements the registry functions in boss_archaedas_rework.cpp); after D9 reports it is the orchestrator's. D9H
 * never edits boss_archaedas_rework.cpp and shares only this file. Pure rules and numbers: ArchaedasLogic.h (the same
 * namespace).
 *
 *   ArchaedasFight        what D9 offers the package, valid from his pull to the encounter's end (passed to every hook;
 *                         Archaedas's AI implements it). Find it from anywhere (a marcher's AI, `.dbtest`) with
 *                         UldamanArchaedas::FindArchaedasFight(map): nullptr between pulls.
 *   ArchaedasHardMode     the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                             UldamanArchaedas::RegisterArchaedasHardMode(
 *                                 [](UldamanArchaedas::ArchaedasFight& fight)
 *                                 { return std::make_unique<X>(fight); });
 *
 * Arming (RB-24, section 3.7). At his pull on heroic with the committed flag (DATA_HARD_MODE), D9 asks the registered
 * factory for one object. With one made the pull is The Makers' Lights: D9 sends DATA_HARD_MODE_VERDICT kVerdictArmed
 * (the instance lights the loot bit and writes slot 9 at the kill), sets his health to
 * UldamanRework::Health::kMakersLights (853,333) and runs Mode::HardMode (ArchaedasLogic.h: five marchers from the
 * pull, one more at every 20%, ruling 37). With none made (no package, a normal or unflagged pull, a factory that
 * returns nullptr) the verdict is kVerdictPlain.
 *
 * Hook order (TODO(WP-D9): confirm or change, then keep D9H's view of it here):
 *   the pull          BossAI's engage (slot 7 IN_PROGRESS), D9's encounter, the package made, the verdict, the
 *                     health, then OnEngage, then the descriptors (D9's, then DescribeExtra), then the pull line
 *                     ("uldaman-build archaedas pull health=853333 heroic=1 hardmode=1").
 *   every tick        D9's clocks (wakes, marchers, Guardians, Warders, Tremor, Hardening), then OnUpdate, then the
 *                     health thresholds.
 *   his health        OnHealthPct(pct) once per threshold the package named in HealthThresholds (read once, after
 *                     OnEngage), highest first (HM4's 25%).
 *   a marcher wakes   OnMarcherWoken(marcher) once D9 has set it walking (HM2 colors it); OnMarcherGone(guid, why).
 *   a player touches  OnMarcherTouched(marcher, player): true when the package consumed the touch (HM2's own-color
 *                     stop); D9 then returns the marcher to stone where it stands.
 *   the end           OnEnd(won) first in D9's cleanup (his death: won; a wipe or an evade: not), with the fight still
 *                     usable; the package undoes everything there (its MakersLights helpers' Clear included).
 *
 * Units the package summons come from Summon (despawned by D9's cleanup) and registry handles go to Track (canceled
 * with the fight). Registry owner: D9 (the boss) or a stalker (rule 31). Bot shapes take
 * `.Within(UldamanRework::ArchaedasFloorBounds())` (rule 14) and stay on his floor (rule 39).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_FIGHT_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ARCHAEDAS_FIGHT_H

#include "ArchaedasLogic.h"
#include "BossMechanics.h"
#include "Define.h"
#include "ObjectGuid.h"
#include "Position.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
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

namespace UldamanArchaedas
{
    class ArchaedasHardMode;

    // D9's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class ArchaedasFight
    {
    public:
        virtual ~ArchaedasFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // the package was built at this pull (the armed verdict)
        virtual Mode FightMode() const = 0;             // Normal, Heroic or HardMode (ArchaedasLogic.h)
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: on his threat list, alive, in the world, not game masters, on his floor.
        virtual std::vector<Player*> FightPlayers() = 0;
        // The walking marchers (statues D9 woke), in wake order.
        virtual std::vector<ObjectGuid> Marchers() const = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D9's cleanup. nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Archaedas as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group (the hard mode's own: 7 to 10, SP HM1 to HM4); `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "uldaman-build archaedas <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class ArchaedasHardMode
    {
    public:
        virtual ~ArchaedasHardMode() = default;

        virtual void OnEngage(ArchaedasFight& /*fight*/) { }
        virtual void OnUpdate(ArchaedasFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(ArchaedasFight& /*fight*/, float /*pct*/) { }
        virtual void OnMarcherWoken(ArchaedasFight& /*fight*/, Creature* /*marcher*/) { }
        virtual void OnMarcherGone(ArchaedasFight& /*fight*/, ObjectGuid /*marcher*/, char const* /*why*/) { }
        // A player reached a walking marcher: true when the package consumed it (D9 returns the marcher to stone).
        virtual bool OnMarcherTouched(ArchaedasFight& /*fight*/, Creature* /*marcher*/, Player* /*player*/)
        {
            return false;
        }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(ArchaedasFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D9's are already in `d`.
        virtual void DescribeExtra(ArchaedasFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest uldaman archaedas state` (and the package's own `state`).
        virtual std::string Describe() const { return {}; }
    };

    using ArchaedasHardModeFactory = std::function<std::unique_ptr<ArchaedasHardMode>(ArchaedasFight& fight)>;

    // D9H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order).
    void RegisterArchaedasHardMode(ArchaedasHardModeFactory factory);
    // D9, at the pull of the hard mode: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<ArchaedasHardMode> CreateArchaedasHardMode(ArchaedasFight& fight);
    // The fight on `map` (nullptr between pulls or off map 70).
    ArchaedasFight* FindArchaedasFight(Map* map);
}

#endif

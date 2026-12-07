/*
 * mod-dungeon-bosses, Dire Maul D9: Immol'thar's hooks (engine side) for the hard mode package D9H (Chain Him
 * Yourselves, immolthar_hard_mode.cpp; handoff section 3.2 item 10, section 3.5 D9 / D9H, section 3.7). The Uldaman
 * ArchaedasFight.h shape. Stub written by WP-S0 as the contract; D9 implements it in boss_immolthar_rework.cpp (the
 * registry functions included) and owns this file from then on (D9H never edits D9's .cpp and asks D9 or the
 * orchestrator for a change here).
 *
 *   ImmoltharFight     what D9 offers the package, valid from his pull to the encounter's end (Immol'thar's AI
 *                      implements it). Find it from anywhere with DireMaulImmolthar::FindImmoltharFight(map): nullptr
 *                      between pulls.
 *   ImmoltharHardMode  the package's per-pull object; the package registers a factory once, from its AddSC_.
 *
 * Arming (section 3.7): at his pull D9 reads DireMaulRework::IsHardModePull(instance, SECTION_WEST) (the instance's
 * snapshot: heroic and the flag at his IN_PROGRESS; the instance has already lit the loot bit). True: D9 asks the
 * registered factory for one object and the pull is Chain Him Yourselves; the instance writes slot 16 inside his DONE.
 * A pull without an object (no package registered) still counts as armed for the loot and the kill slot: D9 logs
 * "immolthar hardmode-missing" so the playtest sees it.
 *
 * D9's own surfaces the package uses (the handoff's names; D9 settles the details): the chains and their anchors, the
 * five Binding Pylons (lit, dark, shattered), the chain counts, the 18 Highborne Summoners (never despawned, s7 #9 A),
 * the Eyes. The Arcane Limiter itself is S0's (the instance spawns it; its use sets the flag): the package reads the
 * flag only through the pull snapshot.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_FIGHT_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;
class Unit;
class WorldObject;

namespace DireMaulImmolthar
{
    // D9's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class ImmoltharFight
    {
    public:
        virtual ~ImmoltharFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // IsHardModePull at this pull
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: alive, in the world, not game masters, inside his basin's floor bounds.
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- D9's surfaces (the handoff's names; D9 settles the details) ----
        // The five Binding Pylons (index 0 to 4) and their state (D9's numbering: lit, dark, shattered).
        virtual std::vector<ObjectGuid> Pylons() const = 0;
        virtual uint32 PylonState(uint32 index) const = 0;
        // The chains on him now (0 to 5) and their anchors.
        virtual uint32 ChainCount() const = 0;
        virtual std::vector<Position> ChainAnchors() const = 0;
        // The Highborne Summoners alive (stock 11466, never despawned) and the Eyes out.
        virtual std::vector<ObjectGuid> Summoners() const = 0;
        virtual std::vector<ObjectGuid> Eyes() const = 0;
        // Holds D9's own chain timers (true) until released (false); D9 releases it at the end.
        virtual void HoldChains(bool hold) = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D9's cleanup. nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Immolthar as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group; `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "dire-maul-build immolthar <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class ImmoltharHardMode
    {
    public:
        virtual ~ImmoltharHardMode() = default;

        virtual void OnEngage(ImmoltharFight& /*fight*/) { }
        virtual void OnUpdate(ImmoltharFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(ImmoltharFight& /*fight*/, float /*pct*/) { }
        // A chain snapped or was forged again (D9's index of the pylon; `forged` true when it came back).
        virtual void OnChain(ImmoltharFight& /*fight*/, uint32 /*pylon*/, bool /*forged*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(ImmoltharFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D9's are already in `d`.
        virtual void DescribeExtra(ImmoltharFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest diremaul immolthar state`.
        virtual std::string Describe() const { return {}; }
    };

    using ImmoltharHardModeFactory = std::function<std::unique_ptr<ImmoltharHardMode>(ImmoltharFight& fight)>;

    // D9H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order). Defined by D9.
    void RegisterImmoltharHardMode(ImmoltharHardModeFactory factory);
    // D9, at an armed pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<ImmoltharHardMode> CreateImmoltharHardMode(ImmoltharFight& fight);
    bool ImmoltharHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 429).
    ImmoltharFight* FindImmoltharFight(Map* map);
}

#endif

/*
 * mod-dungeon-bosses, Dire Maul D4: Alzzin the Wildshaper's hooks (engine side) for the hard mode package D4H (The
 * Nightmare Grove, alzzin_hard_mode.cpp; handoff section 3.2 item 10, section 3.5 D4 / D4H, section 3.7). The Uldaman
 * ArchaedasFight.h shape. Stub written by WP-S0 as the contract; D4 implements it in boss_alzzin_rework.cpp (the
 * registry functions included) and owns this file from then on (D4H never edits D4's .cpp and asks D4 or the
 * orchestrator for a change here).
 *
 *   AlzzinFight        what D4 offers the package, valid from his pull to the encounter's end (Alzzin's AI implements
 *                      it). Find it from anywhere with DireMaulAlzzin::FindAlzzinFight(map): nullptr between pulls.
 *   AlzzinHardMode     the package's per-pull object; the package registers a factory once, from its AddSC_.
 *
 * Arming (section 3.7): at his pull D4 reads DireMaulRework::IsHardModePull(instance, SECTION_EAST) (the instance's
 * snapshot: heroic and the East flag at his IN_PROGRESS; the instance has already lit the loot bit). True: D4 asks the
 * registered factory for one object and the pull is The Nightmare Grove; the instance writes slot 15 inside his DONE.
 * A pull without an object (no package registered) still counts as armed for the loot and the kill slot: D4 logs
 * "alzzin hardmode-missing" so the playtest sees it.
 *
 * D4's own surfaces the package uses (names are D4's to settle; these are the ones the handoff names): the tendrils
 * (persistent lines from one point, chained lane runs), the Felvine Nodes, the Felvine Shards (pick-ups), the Breach,
 * the lanes. Each is reached through the fight object, never by a unit lookup of the package's own.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_FIGHT_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_FIGHT_H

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

namespace DireMaulAlzzin
{
    // D4's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class AlzzinFight
    {
    public:
        virtual ~AlzzinFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // IsHardModePull at this pull
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: alive, in the world, not game masters, inside his cavern's floor bounds.
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- D4's surfaces (the handoff's names; D4 settles the details) ----
        // The live tendrils (persistent lines), each as its two ends.
        virtual std::vector<std::pair<Position, Position>> Tendrils() const = 0;
        // The live Felvine Nodes and the Felvine Shards on the floor.
        virtual std::vector<ObjectGuid> Nodes() const = 0;
        virtual std::vector<ObjectGuid> Shards() const = 0;
        // The Breach's center (nullopt: no Breach open).
        virtual std::optional<Position> Breach() const = 0;
        // Holds D4's own tendril and lane timers (true) until released (false); D4 releases it at the end.
        virtual void HoldLanes(bool hold) = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D4's cleanup. nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Alzzin as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group; `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "dire-maul-build alzzin <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class AlzzinHardMode
    {
    public:
        virtual ~AlzzinHardMode() = default;

        virtual void OnEngage(AlzzinFight& /*fight*/) { }
        virtual void OnUpdate(AlzzinFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(AlzzinFight& /*fight*/, float /*pct*/) { }
        // A phase change of D4's (its own numbering).
        virtual void OnPhase(AlzzinFight& /*fight*/, uint32 /*phase*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(AlzzinFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D4's are already in `d`.
        virtual void DescribeExtra(AlzzinFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest diremaul alzzin state`.
        virtual std::string Describe() const { return {}; }
    };

    using AlzzinHardModeFactory = std::function<std::unique_ptr<AlzzinHardMode>(AlzzinFight& fight)>;

    // D4H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order). Defined by D4.
    void RegisterAlzzinHardMode(AlzzinHardModeFactory factory);
    // D4, at an armed pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<AlzzinHardMode> CreateAlzzinHardMode(AlzzinFight& fight);
    bool AlzzinHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 429).
    AlzzinFight* FindAlzzinFight(Map* map);
}

#endif

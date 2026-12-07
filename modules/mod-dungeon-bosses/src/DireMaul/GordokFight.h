/*
 * mod-dungeon-bosses, Dire Maul D15: King Gordok's hooks (engine side) for the hard mode package D15H (Da Court,
 * gordok_hard_mode.cpp; handoff section 3.2 item 10, section 3.5 D15 / D15H, section 3.7). The Uldaman ArchaedasFight.h
 * shape. Stub written by WP-S0 as the contract; D15 implements it in boss_king_gordok_rework.cpp (the registry
 * functions included) and owns this file from then on (D15H never edits D15's .cpp and asks D15 or the orchestrator for
 * a change here).
 *
 *   GordokFight     what D15 offers the package, valid from his pull to the encounter's end (King Gordok's AI
 *                   implements it). Find it from anywhere with DireMaulGordok::FindGordokFight(map): nullptr
 *                   between pulls.
 *   GordokHardMode  the package's per-pull object; the package registers a factory once, from its AddSC_.
 *
 * Arming (section 3.7): at his pull D15 reads DireMaulRework::IsHardModePull(instance, SECTION_NORTH) (the instance's
 * snapshot: heroic and the flag at his IN_PROGRESS; the instance has already lit the loot bit). True: D15 asks the
 * registered factory for one object and the pull is Da Court; the instance writes slot 17 inside his DONE. A pull
 * without an object (no package registered) still counts as armed for the loot and the kill slot: D15 logs
 * "king_gordok hardmode-missing" so the playtest sees it.
 *
 * D15's own surfaces the package uses (the handoff's names; D15 settles the details): the King's moves (Triple Charge,
 * Aftershock, Royal Whirl and the rest of his kit), Cho'Rush as the judge (the Teamwork bar, his knock-out), the
 * challenge circle. The henchmen's moves come from HenchmanMoves.h (each henchman WP registers its own); the henchmen
 * at their throne spots are the instance's (DireMaulKit::ThroneSpot). Kromcrush's opt-in (five favors, heroic, the
 * confirm) is S0's: DireMaulKit::KromcrushOptInHello / Select, forwarded by D14's AI.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_FIGHT_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_FIGHT_H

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

namespace DireMaulGordok
{
    // D15's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class GordokFight
    {
    public:
        virtual ~GordokFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // IsHardModePull at this pull
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: alive, in the world, not game masters, inside his hall's floor bounds.
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- D15's surfaces (the handoff's names; D15 settles the details) ----
        // Cho'Rush, the judge (nullptr when he is not in the world).
        virtual Creature* ChoRush() = 0;
        // The challenge circle's center and radius on Da Court (836, 483), 35 yd.
        virtual Position CircleCenter() const = 0;
        virtual float CircleRadius() const = 0;
        // One of the King's own moves by D15's id; returns its running time in ms (0: refused).
        virtual uint32 KingMove(uint32 move, std::vector<ObjectGuid> const& targets) = 0;
        // Holds D15's own move timers (true) until released (false); D15 releases it at the end.
        virtual void HoldKing(bool hold) = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D15's cleanup. nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Gordok as the owner (rule 2).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group; `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "dire-maul-build king_gordok <mechanic> <detail>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class GordokHardMode
    {
    public:
        virtual ~GordokHardMode() = default;

        virtual void OnEngage(GordokFight& /*fight*/) { }
        virtual void OnUpdate(GordokFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(GordokFight& /*fight*/, float /*pct*/) { }
        // A round of the package's ends or a beat lands (the package's own numbering; D15 only relays).
        virtual void OnBeat(GordokFight& /*fight*/, uint32 /*round*/, uint32 /*beat*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(GordokFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D15's are already in `d`.
        virtual void DescribeExtra(GordokFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest diremaul king_gordok state`.
        virtual std::string Describe() const { return {}; }
    };

    using GordokHardModeFactory = std::function<std::unique_ptr<GordokHardMode>(GordokFight& fight)>;

    // D15H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order). Defined by D15.
    void RegisterGordokHardMode(GordokHardModeFactory factory);
    // D15, at an armed pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<GordokHardMode> CreateGordokHardMode(GordokFight& fight);
    bool GordokHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 429).
    GordokFight* FindGordokFight(Map* map);
}

#endif

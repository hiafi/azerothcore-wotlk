/*
 * mod-dungeon-bosses, the shared dungeon kit: the kill order book (Maraudon KT-MAR, HANDOFF section 3.4 and section
 * 3.11 P3; FF F23, F31). The pure rules are DungeonKitKillOrderLogic.h. Not included by DungeonKit.h: include this
 * header.
 *
 *   KillOrderBook  a set of units the bots kill in a re-ranked order: every `periodMs` each living unit is scored
 *                  (KillOrderScore: nearest the owner, a unit, a point or the group, the lowest health, or the WP's
 *                  own), ranked (RankKillOrder: top, top - 1, ... never under floor; the count gate; the cap) and
 *                  published as one TargetEntry::ForUnit(guid, priority, who) per unit in the owner's descriptor
 *                  (Mechanic::EditDescriptor), only when the list changed. Its entries are its own: it removes only the
 *                  guids it published, never the WP's other target entries.
 *
 * Users (HANDOFF section 3.4): Noxxion's Spawns (nearest him), Razorlash heroic (the nearest Hedgeroot while more
 * than 4 hedges live: rule.gateAbove 4, maxListed 1, NearGroup), Meshlok's Bog Pods, Rotgrip heroic's Young Rotjaws,
 * Landslide's Shardlings, the hard mode's living Khans.
 *
 *     DungeonKit::KillOrderBook _spawnOrder;              // the boss AI's member
 *     DungeonKit::KillOrderSpec spec;
 *     spec.rule.top = 5; spec.rule.floor = 1; spec.score = DungeonKit::KillOrderScore::NearOwner;
 *     spec.logDungeon = kLogDungeon; spec.logPrefix = "noxxion";
 *     _spawnOrder.Configure(spec);                        // at the pull
 *     _spawnOrder.Add(spawn->GetGUID());                  // each Spawn (a dead or despawned one drops out by itself)
 *     // UpdateAI: _spawnOrder.Update(me, diff);  Reset / JustDied / EnterEvadeMode: _spawnOrder.Clear(me);
 *
 * Engine order (M16): Update reads the units on the owner's map, ranks them, then edits the descriptor (one
 * EditDescriptor call, the book's own guids out, the new ranks in); nothing else runs inside it. Lambdas capture guids
 * only, never a Unit*.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_KILL_ORDER_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_KILL_ORDER_H

#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKitKillOrderLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <optional>
#include <string>
#include <vector>

class Creature;
class Unit;

namespace DungeonKit
{
    enum class KillOrderScore : uint8
    {
        NearOwner,      // 2D distance to the owner (the boss)
        NearUnit,       // 2D distance to spec.scoreUnit (the owner when it is gone)
        NearPoint,      // 2D distance to spec.scorePoint
        NearGroup,      // 2D distance to the centroid of the living players on the map (no GMs; none: the owner)
        LowestHealth,   // the lowest health percent first
        Custom,         // spec.custom (lower first)
    };

    struct KillOrderSpec
    {
        KillOrderRule rule;
        BossMechanics::Who who = BossMechanics::Who::Dps;  // tanks keep the boss unless an entry names them
        bool aoeOk = false;                                 // TargetEntry::AoeOk on every published entry
        KillOrderScore score = KillOrderScore::NearOwner;
        ObjectGuid scoreUnit;                               // NearUnit
        Position scorePoint;                                // NearPoint
        // Custom: the unit's score (lower first). Capture guids only.
        std::function<float(Unit* owner, Creature* unit)> custom;
        // Optional: a unit it returns false for is not listed now (and does not count for the gate). Capture guids
        // only.
        std::function<bool(Unit* owner, Creature* unit)> eligible;
        uint32 periodMs = 1000;                             // the re-rank period (the first one at once)
        std::string logDungeon = "kit";                     // LogMechanic("<logDungeon> <logPrefix> kill-order")
        std::string logPrefix = "kill-order";
    };

    class KillOrderBook
    {
    public:
        // The rules from now on (the next Update re-ranks at once).
        void Configure(KillOrderSpec spec);
        KillOrderSpec const& Spec() const { return _spec; }

        // The units the book ranks. A unit that dies or leaves the map is dropped at the next re-rank.
        void Add(ObjectGuid unit);
        void Remove(ObjectGuid unit);
        void SetUnits(std::vector<ObjectGuid> units);
        // The count the gate reads (Razorlash: the living hedges); nullopt: the valid units (the default).
        void SetGateCount(std::optional<uint32> count);

        // Every periodMs: re-rank and publish when the list changed.
        void Update(Unit* owner, uint32 diff);
        // Re-rank and publish now; `force` publishes even an unchanged list (after the WP rebuilt its descriptor).
        void Publish(Unit* owner, bool force = false);
        // Takes the book's entries out of the descriptor and forgets the units.
        void Clear(Unit* owner);

        std::vector<KillOrderRank> const& Listed() const { return _listed; }
        std::size_t Size() const { return _units.size(); }
        bool Contains(ObjectGuid unit) const;

    private:
        float Score(Unit* owner, Creature* unit, std::optional<Position> const& group) const;
        void Write(Unit* owner, std::vector<KillOrderRank> const& ranks);

        KillOrderSpec _spec;
        std::vector<ObjectGuid> _units;
        std::optional<uint32> _gateCount;
        std::vector<KillOrderRank> _listed;     // what the descriptor holds now
        uint32 _sinceMs = 0;
        bool _due = true;
    };
}

#endif

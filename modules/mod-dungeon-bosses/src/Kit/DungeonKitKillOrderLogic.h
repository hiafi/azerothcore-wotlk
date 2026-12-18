/*
 * mod-dungeon-bosses, the shared dungeon kit: the kill order book's pure rules (Maraudon KT-MAR, HANDOFF section 3.4
 * and section 3.11 P3; FF F23, F31). A kill order re-ranked by a score (the Spawn nearest Noxxion first, the nearest
 * Hedgeroot, the nearest Bog Pod) or gated by a count (Razorlash heroic: only while more than 4 hedges live). BM's
 * target pick breaks priority ties by the current target, health and key, never by distance
 * (MechanicDescriptor.h PickTarget), so the order is a priority per unit, re-published on a timer. No engine headers;
 * host-tested by tests/kit_kill_order_test.cpp. The engine half is DungeonKitKillOrder.h.
 *
 *   KillOrderUnit   one candidate: its guid, its score (lower first) and whether it may be listed now
 *   KillOrderRule   the priority band (top for the best, one less each, never under floor), the count gate, the cap
 *   RankKillOrder   the (guid, priority) list for the units now, best first
 *   KillOrderGateOpen  the count gate alone
 *   SameKillOrder   two lists are the same (the engine re-publishes only on a change)
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_KILL_ORDER_LOGIC_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_KILL_ORDER_LOGIC_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace DungeonKit
{
    struct KillOrderUnit
    {
        std::uint64_t guid = 0;     // raw ObjectGuid
        float score = 0.f;          // lower first (a distance: the nearest first)
        bool valid = true;          // false: dead, gone, out of the room: never listed, never counted
    };

    struct KillOrderRule
    {
        // The best unit gets `top`, the next top - 1, and so on, never under `floor` (the rest share it). The boss is
        // priority 0: a floor of 1 keeps every listed unit above him (BM TargetEntry: negative = below the boss).
        std::int8_t top = 5;
        std::int8_t floor = 1;
        // Listed only while the count (the gate count given, else the valid units) is MORE than this; 0: always.
        // Razorlash heroic: gateAbove 4 (cut while more than 4 hedges live).
        std::uint32_t gateAbove = 0;
        // At most this many listed, the best first (0: every valid unit). 1: only the best (the nearest root).
        std::uint32_t maxListed = 0;
    };

    struct KillOrderRank
    {
        std::uint64_t guid = 0;
        std::int8_t priority = 0;

        bool operator==(KillOrderRank const& o) const { return guid == o.guid && priority == o.priority; }
    };

    inline std::uint32_t ValidKillOrderUnits(std::vector<KillOrderUnit> const& units)
    {
        return static_cast<std::uint32_t>(std::count_if(units.begin(), units.end(),
            [](KillOrderUnit const& u) { return u.valid && u.guid; }));
    }

    // The gate: open while `count` is more than gateAbove (always open with gateAbove 0).
    inline bool KillOrderGateOpen(KillOrderRule const& rule, std::uint32_t count)
    {
        return !rule.gateAbove || count > rule.gateAbove;
    }

    // The ranks now: the valid units by score (ties by the lower guid), best first, with the band's priorities. Empty
    // when the gate is shut (`gateCount`: the count the gate reads; nullopt: the valid units).
    inline std::vector<KillOrderRank> RankKillOrder(std::vector<KillOrderUnit> const& units, KillOrderRule const& rule,
        std::optional<std::uint32_t> gateCount = std::nullopt)
    {
        std::vector<KillOrderRank> out;
        if (!KillOrderGateOpen(rule, gateCount ? *gateCount : ValidKillOrderUnits(units)))
            return out;

        std::vector<KillOrderUnit> live;
        live.reserve(units.size());
        for (KillOrderUnit const& u : units)
            if (u.valid && u.guid)
                live.push_back(u);
        std::sort(live.begin(), live.end(), [](KillOrderUnit const& a, KillOrderUnit const& b)
        {
            return a.score != b.score ? a.score < b.score : a.guid < b.guid;
        });
        std::int8_t const top = std::max(rule.top, rule.floor);
        for (std::size_t i = 0; i < live.size(); ++i)
        {
            if (rule.maxListed && i >= rule.maxListed)
                break;
            int const p = std::max<int>(int(top) - int(i), int(rule.floor));
            out.push_back({ live[i].guid, static_cast<std::int8_t>(p) });
        }
        return out;
    }

    inline bool SameKillOrder(std::vector<KillOrderRank> const& a, std::vector<KillOrderRank> const& b)
    {
        return a == b;
    }
}

#endif

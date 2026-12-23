/*
 * mod-dungeon-bosses, Molten Core: the pure rules of the trash frame (WP KT-MC; HANDOFF 3.13, section 10 #3 A and
 * #8 A): the pack table, a pull's health, when a pack is over. No engine header: tests/mcore_trash_test.cpp includes it
 * as it is.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_LOGIC_H

#include "DungeonKitRaidCount.h"
#include "MoltenCoreKitLogic.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace MoltenCoreKit
{
    constexpr std::uint32_t kTrashHealthPerPlayer = 45000;          // a pull, whatever its size
    constexpr std::uint32_t kTrashHealthPerPlayerHeroic = 56250;    // +25% (section 10 #3)
    constexpr std::uint32_t kTrashPulls = 33;

    constexpr std::uint32_t TrashPerPlayer(bool heroic)
    {
        return heroic ? kTrashHealthPerPlayerHeroic : kTrashHealthPerPlayer;
    }

    struct TrashRow
    {
        std::uint32_t pull = 0;         // 1 to 33 (the table of HANDOFF 3.13)
        std::uint32_t guid = 0;         // creature.guid
    };

    class TrashTable
    {
    public:
        // The rows it cannot use (a pull outside 1..33, a guid 0 or listed twice) are left out and returned.
        std::vector<TrashRow> Set(std::vector<TrashRow> const& rows)
        {
            std::vector<TrashRow> bad;
            _rows.clear();
            for (TrashRow const& r : rows)
            {
                if (!r.guid || !r.pull || r.pull > kTrashPulls || PullOf(r.guid))
                    bad.push_back(r);
                else
                    _rows.push_back(r);
            }
            return bad;
        }

        // 0: not in the table (a pack of its own).
        std::uint32_t PullOf(std::uint32_t guid) const
        {
            for (TrashRow const& r : _rows)
                if (r.guid == guid)
                    return r.pull;
            return 0;
        }

        std::vector<std::uint32_t> GuidsOf(std::uint32_t pull) const
        {
            std::vector<std::uint32_t> out;
            for (TrashRow const& r : _rows)
                if (r.pull == pull)
                    out.push_back(r.guid);
            return out;
        }

        std::size_t Size() const { return _rows.size(); }

    private:
        std::vector<TrashRow> _rows;
    };

    // The members' max health at the pull: per player x the clamped count, split by weight, at the test scale.
    inline std::vector<std::uint32_t> PackHealth(bool heroic, std::uint32_t held, std::uint32_t scalePct,
        std::vector<float> const& weights)
    {
        std::uint64_t const whole = std::uint64_t(TrashPerPlayer(heroic)) * DungeonKit::RaidCount::Clamp(held)
            * std::max<std::uint32_t>(1, scalePct) / 100;
        return SplitHealth(whole, weights);
    }

    enum class PackVerdict : std::uint8_t
    {
        Fighting,
        Killed,         // everyone who counts is down
        Evade,          // someone who counts is up and nobody fights any more
    };

    struct PackMember
    {
        bool up = false;            // alive, and not a body that waits for the others (a downed Core Hound)
        bool fighting = false;
    };

    // `graceOver`: the pull is a moment old, so every linked member had its tick to engage.
    inline PackVerdict JudgePack(std::vector<PackMember> const& members, bool graceOver)
    {
        bool up = false;
        bool fighting = false;
        for (PackMember const& m : members)
        {
            up = up || m.up;
            fighting = fighting || (m.up && m.fighting);
        }
        if (!up)
            return PackVerdict::Killed;
        return fighting || !graceOver ? PackVerdict::Fighting : PackVerdict::Evade;
    }
}

#endif

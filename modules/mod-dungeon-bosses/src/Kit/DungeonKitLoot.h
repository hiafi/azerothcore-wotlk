/*
 * mod-dungeon-bosses, the shared dungeon kit (T1 world bosses WP-KT-W, handoff section 3.2.7, F4; section 7 #5 A):
 * distinct loot. A raid boss adds `count` distinct items to its corpse at death, each drawn with equal chance from
 * its list: the rows of one reference_loot_template entry (the list reference). The pure picker (PickDistinct) is
 * host-testable; AddDistinctLoot (DungeonKitLoot.cpp) is the engine part.
 *
 * The count is the caller's: RaidCount Hold::Loot() = max(1, floor(held / 5)), unclamped. It is capped by the list:
 * a list of 6 items gives at most 6. Duplicate item ids in the list count once (equal chance per distinct item).
 *
 * The list:
 *   - its rows are read straight from reference_loot_template (Entry = listRef, Reference = 0, any Chance, GroupId,
 *     LootMode or QuestRequired): every distinct Item with an item template is one equal-chance entry. Rows that are
 *     references themselves (Reference != 0) are skipped. One synchronous world DB read per call (one per kill), so
 *     a `.reload` or a DB edit shows on the next kill.
 *   - the boss's lootid need not process it. But a reference_loot_template entry nothing references logs a boot
 *     error ("... isn't reference and not referenced from loot, and thus useless"); link it from the boss's lootid
 *     with a LootMode bit the boss never sets (the data WP's choice) to keep the boot clean.
 *
 * In JustDied (section 3.5 #1: the one allowed loot add, after the engine filled the corpse from the lootid):
 *
 *     void JustDied(Unit* killer) override
 *     {
 *         DungeonKit::DistinctLoot const added = DungeonKit::AddDistinctLoot(me, kListRef, _count.Loot());
 *         ...   // added.items, added.pool for the death line
 *     }
 *
 * The items join the corpse's loot as ordinary rows (count 1), so the tapping group's loot method (group loot, need
 * before greed, master loot, round robin, free for all) handles them like the lootid's own items; quality threshold
 * rolls start when the corpse is first opened (Player::SendLoot), after JustDied.
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LOOT_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_LOOT_H

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

class Creature;

namespace DungeonKit
{
    // The distinct item ids of `pool` in their first-seen order (0 dropped).
    inline std::vector<std::uint32_t> DistinctItems(std::vector<std::uint32_t> const& pool)
    {
        std::vector<std::uint32_t> out;
        out.reserve(pool.size());
        for (std::uint32_t item : pool)
            if (item && std::find(out.begin(), out.end(), item) == out.end())
                out.push_back(item);
        return out;
    }

    // min(count, distinct items) distinct items of `pool`, each distinct item with the same chance to be picked (a
    // partial Fisher-Yates shuffle). `rng(n)` returns a uniform integer in [0, n) for n >= 1. The picks come back in
    // draw order.
    template <class Rng>
    std::vector<std::uint32_t> PickDistinct(std::vector<std::uint32_t> const& pool, std::uint32_t count, Rng&& rng)
    {
        std::vector<std::uint32_t> items = DistinctItems(pool);
        std::size_t const n = std::min<std::size_t>(count, items.size());
        for (std::size_t i = 0; i < n; ++i)
        {
            std::size_t const left = items.size() - i;
            std::size_t const j = i + std::min<std::size_t>(static_cast<std::size_t>(rng(left)), left - 1);
            std::swap(items[i], items[j]);
        }
        items.resize(n);
        return items;
    }

    struct DistinctLoot
    {
        std::uint32_t asked = 0;                // the count passed in
        std::uint32_t pool = 0;                 // distinct usable items in the list
        std::vector<std::uint32_t> items;       // the items added to the corpse, in draw order
    };

    // --- Engine part (DungeonKitLoot.cpp; not for host tests) ---------------------------------------------------

    // Adds min(count, pool) distinct items of reference_loot_template entry `listRef` to `me`'s corpse loot, equal
    // chance, count 1 each. Call it from JustDied (the engine fills the corpse from the lootid before JustDied). Sets
    // the loot owner to the loot recipient when the lootid filled nothing, and the lootable flag when the corpse had
    // nothing else (a creature with a LootMode). Stops at the engine's per-corpse cap (MAX_NR_LOOT_ITEMS, 18 rows).
    // Logs one INFO line "kit loot entry=<entry> ref=<listRef> asked=<n> pool=<p> added=<a> items=[...]"
    // (module.dungeonbosses) and an ERROR when the list is empty. Nothing for null or count 0.
    DistinctLoot AddDistinctLoot(Creature* me, std::uint32_t listRef, std::uint32_t count);
}

#endif

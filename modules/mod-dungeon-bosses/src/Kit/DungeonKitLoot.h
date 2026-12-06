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
struct Position;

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

    enum class Draw : std::uint8_t
    {
        Distinct,   // min(count, distinct items) distinct items, equal chance each (the list items, the HM items)
        Repeat,     // `count` draws, each from every distinct item with equal chance, repeats allowed (mounts)
    };

    inline char const* DrawName(Draw d) { return d == Draw::Repeat ? "repeat" : "distinct"; }

    // The picks of one draw from `pool` (duplicates in the pool count once). `rng(n)` returns a uniform integer in
    // [0, n) for n >= 1.
    template <class Rng>
    std::vector<std::uint32_t> PickDraw(std::vector<std::uint32_t> const& pool, std::uint32_t count, Draw draw,
        Rng&& rng)
    {
        if (draw == Draw::Distinct)
            return PickDistinct(pool, count, rng);
        std::vector<std::uint32_t> const items = DistinctItems(pool);
        std::vector<std::uint32_t> out;
        if (items.empty())
            return out;
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i)
            out.push_back(items[std::min<std::size_t>(static_cast<std::size_t>(rng(items.size())), items.size() - 1)]);
        return out;
    }

    // The engine's rows per loot (MAX_NR_LOOT_ITEMS, LootMgr.h): a corpse or a chest holds at most 18 items.
    constexpr std::uint32_t kLootRowCap = 18;

    // How `rows` items split over chests of at most `cap` rows: each chest full but the last. 0 rows: no chest.
    inline std::vector<std::uint32_t> ChestRows(std::uint32_t rows, std::uint32_t cap = kLootRowCap)
    {
        std::vector<std::uint32_t> out;
        if (!cap)
            return out;
        while (rows)
        {
            std::uint32_t const n = std::min(rows, cap);
            out.push_back(n);
            rows -= n;
        }
        return out;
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

    // --- Raid loot (Zul'Gurub KT-R, section 3.2.1, section 7 #7 A) -----------------------------------------------
    //
    // AddLoot: `count` items drawn from a list onto `me`'s corpse, Distinct or Repeat (DungeonKitLoot.h Draw). The
    // list is a reference_loot_template entry (AddLoot(me, listRef, ...): read as AddDistinctLoot reads it) or a pool
    // of item ids (AddLootItems). Same corpse rules as AddDistinctLoot: call it from JustDied (the frame's OnKill), the
    // 18-row cap stops it (logged), the lootable flag is set when the corpse had nothing else. One INFO line "kit loot
    // entry= ref= draw= asked= pool= added= items=[...]". The count is the caller's: for a raid boss the frame's held
    // loot count, max(1, floor(held / 5)) unclamped (RaidBossAI::LootCount()), or a multiple of it.
    //
    // LootChest: a chest gameobject spawned at the kill whose loot is filled by script from `draws` (Hakkar's ladder:
    // the grab bag, the extra heroic items, the hard mode items Distinct, the mounts Repeat). Loot rights are stock:
    // the chest's recipient is the raid (GameObject::SetLootRecipient(Map*): the first non-GM player on the map and
    // that player's group; only that group's members may loot or even click it, the Molten Core cache's path), and
    // the group's loot method rolls the items when the chest is first opened (Player::SendLoot, the chest's GO_READY
    // branch). More than 18 rows spill into a second chest (and so on) 3 yd beside the first.
    //
    // The chest template's contract (gameobject_template, type 3 GAMEOBJECT_TYPE_CHEST; LootChest logs an ERROR for
    // each broken term and still spawns):
    //   data1 (lootId)          0: a non-zero lootId makes the first open clear the script's items and fill from
    //                           gameobject_loot_template instead
    //   data3 (consumable)      1: a non-consumable chest restocks (GO_ACTIVATED -> GO_READY) and the group would
    //                           roll the same items again
    //   data15 (groupLootRules) 1: group loot rules (rolls) and the "only the recipient group can click it" lock
    //   data0 (lockId)          a stock "open" lock (e.g. 57, as boss caches)
    // Lists the chest draws from must still be referenced by some loot table (the boot error of an unreferenced
    // reference_loot_template entry): link them from the boss's lootid at a LootMode bit the boss never sets (the
    // world bosses' 0x8000 pattern), as for AddDistinctLoot.

    struct LootDraw
    {
        std::uint32_t listRef = 0;              // a reference_loot_template entry, or
        std::vector<std::uint32_t> items;       // a pool of item ids (used when listRef is 0)
        std::uint32_t count = 0;
        Draw draw = Draw::Distinct;
        char const* label = "";                 // the log line's name for this draw ("hm", "mounts", ...)
    };

    struct RaidLoot
    {
        std::uint32_t asked = 0;                // items asked over every draw
        std::uint32_t added = 0;                // items that landed
        std::uint32_t refused = 0;              // asked, not added (an empty list, a short distinct list, the cap)
        std::vector<std::uint32_t> items;       // added, in draw order
        std::uint32_t chests = 0;               // LootChest: chests spawned
    };

    // --- Engine part (DungeonKitLoot.cpp) -------------------------------------------------------------------------

    RaidLoot AddLoot(Creature* me, std::uint32_t listRef, std::uint32_t count, Draw draw);
    RaidLoot AddLootItems(Creature* me, std::vector<std::uint32_t> const& pool, std::uint32_t count, Draw draw,
        char const* label = "");

    // Spawns `goEntry` at `me` (or `at`), facing as `me`, alive for `lifeSec` (GO_SUMMON_TIMED_DESPAWN: it outlives the
    // corpse), recipient = the raid on the map, loot = every draw in order (more chests beside it past 18 rows). Logs
    // "kit chest entry= go= chests= asked= added= items=[...]" plus one line per draw. Nothing (an ERROR) when the
    // template is missing or not a chest.
    RaidLoot LootChest(Creature* me, std::uint32_t goEntry, std::vector<LootDraw> const& draws,
        std::uint32_t lifeSec = 7200, Position const* at = nullptr);
}

#endif

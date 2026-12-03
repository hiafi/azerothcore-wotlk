/*
 * mod-dungeon-bosses, the shared dungeon kit: distinct loot's engine part (DungeonKitLoot.h, T1 world bosses WP-KT-W,
 * handoff section 3.2.7).
 */

#include "DungeonKitLoot.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "LootMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Random.h"
#include "SharedDefines.h"
#include "StringFormat.h"
#include <string>

namespace DungeonKit
{
    namespace
    {
        constexpr char const* kLog = "module.dungeonbosses";

        // The usable item rows of reference_loot_template entry `listRef` (item rows only, with an item template).
        std::vector<std::uint32_t> ReadList(std::uint32_t listRef)
        {
            std::vector<std::uint32_t> pool;
            QueryResult result = WorldDatabase.Query("SELECT Item FROM reference_loot_template WHERE Entry = {} "
                "AND Reference = 0 ORDER BY Item", listRef);
            if (!result)
                return pool;
            do
            {
                std::uint32_t const item = result->Fetch()[0].Get<uint32>();
                if (sObjectMgr->GetItemTemplate(item))
                    pool.push_back(item);
                else
                    LOG_ERROR(kLog, "kit loot ref={}: item {} has no item template, skipped", listRef, item);
            } while (result->NextRow());
            return pool;
        }
    }

    DistinctLoot AddDistinctLoot(Creature* me, std::uint32_t listRef, std::uint32_t count)
    {
        DistinctLoot out;
        out.asked = count;
        if (!me || !count)
            return out;

        std::vector<std::uint32_t> const pool = DistinctItems(ReadList(listRef));
        out.pool = static_cast<std::uint32_t>(pool.size());
        if (pool.empty())
        {
            LOG_ERROR(kLog, "kit loot entry={} ref={}: the list has no usable item, nothing added", me->GetEntry(),
                listRef);
            return out;
        }

        Loot& loot = me->loot;
        if (!loot.lootOwnerGUID)
            if (Player* owner = me->GetLootRecipient())
                loot.lootOwnerGUID = owner->GetGUID();

        std::vector<std::uint32_t> const picks = PickDistinct(pool, count, [](std::size_t n)
        {
            return static_cast<std::size_t>(urand(0, static_cast<uint32>(n - 1)));
        });
        for (std::uint32_t item : picks)
        {
            std::size_t const before = loot.items.size();
            if (before >= MAX_NR_LOOT_ITEMS)
            {
                LOG_ERROR(kLog, "kit loot entry={} ref={}: the corpse holds {} rows (the cap), {} of {} items not "
                    "added", me->GetEntry(), listRef, before, picks.size() - out.items.size(), picks.size());
                break;
            }
            loot.AddItem(LootStoreItem(item, 0, 100.f, false, LOOT_MODE_DEFAULT, 0, 1, 1));
            if (loot.items.size() > before)
                out.items.push_back(item);
        }

        // The engine set the lootable flag before JustDied from what the lootid gave; a corpse that had nothing else
        // becomes lootable now (a creature with a LootMode, as Unit::Kill does it).
        if (!out.items.empty() && me->GetLootMode() && !loot.isLooted() && !me->HasDynamicFlag(UNIT_DYNFLAG_LOOTABLE))
            me->SetDynamicFlag(UNIT_DYNFLAG_LOOTABLE);

        std::string list;
        for (std::size_t i = 0; i < out.items.size(); ++i)
            list += Acore::StringFormat("{}{}", i ? "," : "", out.items[i]);
        LOG_INFO(kLog, "kit loot entry={} ref={} asked={} pool={} added={} items=[{}]", me->GetEntry(), listRef,
            out.asked, out.pool, out.items.size(), list);
        return out;
    }
}

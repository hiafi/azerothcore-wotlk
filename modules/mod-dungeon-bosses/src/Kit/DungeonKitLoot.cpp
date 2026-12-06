/*
 * mod-dungeon-bosses, the shared dungeon kit: distinct loot's engine part (DungeonKitLoot.h, T1 world bosses WP-KT-W,
 * handoff section 3.2.7), and the raid loot (AddLoot, LootChest: Zul'Gurub KT-R, section 3.2.1, section 7 #7 A).
 */

#include "DungeonKitLoot.h"
#include "Creature.h"
#include "GameObject.h"
#include "Group.h"
#include "Map.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "LootMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "Random.h"
#include "SharedDefines.h"
#include "StringFormat.h"
#include <cmath>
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

    namespace
    {
        std::string ItemList(std::vector<std::uint32_t> const& items)
        {
            std::string list;
            for (std::size_t i = 0; i < items.size(); ++i)
                list += Acore::StringFormat("{}{}", i ? "," : "", items[i]);
            return list;
        }

        std::size_t RandomBelow(std::size_t n)
        {
            return static_cast<std::size_t>(urand(0, static_cast<uint32>(n - 1)));
        }

        // The draw's usable pool: the list's rows, or the given items that have an item template.
        std::vector<std::uint32_t> PoolOf(LootDraw const& d)
        {
            if (d.listRef)
                return DistinctItems(ReadList(d.listRef));
            std::vector<std::uint32_t> pool;
            for (std::uint32_t item : DistinctItems(d.items))
            {
                if (sObjectMgr->GetItemTemplate(item))
                    pool.push_back(item);
                else
                    LOG_ERROR(kLog, "kit loot {}: item {} has no item template, skipped", d.label, item);
            }
            return pool;
        }

        // Adds `item` (count 1) to `loot` when it has room. True when it landed.
        bool AddOne(Loot& loot, std::uint32_t item)
        {
            if (loot.items.size() >= MAX_NR_LOOT_ITEMS)
                return false;
            std::size_t const before = loot.items.size();
            loot.AddItem(LootStoreItem(item, 0, 100.f, false, LOOT_MODE_DEFAULT, 0, 1, 1));
            return loot.items.size() > before;
        }

        std::string DrawLine(LootDraw const& d, std::size_t pool, std::size_t picked, std::size_t added)
        {
            return Acore::StringFormat("label={} ref={} draw={} asked={} pool={} picked={} added={}",
                *d.label ? d.label : "-", d.listRef, DrawName(d.draw), d.count, pool, picked, added);
        }
    }

    RaidLoot AddLoot(Creature* me, std::uint32_t listRef, std::uint32_t count, Draw draw)
    {
        LootDraw d;
        d.listRef = listRef;
        d.count = count;
        d.draw = draw;
        d.label = "list";
        RaidLoot out;
        out.asked = count;
        if (!me || !count)
            return out;

        std::vector<std::uint32_t> const pool = PoolOf(d);
        if (pool.empty())
        {
            LOG_ERROR(kLog, "kit loot entry={} ref={}: the list has no usable item, nothing added", me->GetEntry(),
                listRef);
            out.refused = count;
            return out;
        }

        Loot& loot = me->loot;
        if (!loot.lootOwnerGUID)
            if (Player* owner = me->GetLootRecipient())
                loot.lootOwnerGUID = owner->GetGUID();

        std::vector<std::uint32_t> const picks = PickDraw(pool, count, draw, RandomBelow);
        for (std::uint32_t item : picks)
            if (AddOne(loot, item))
                out.items.push_back(item);
        out.added = static_cast<std::uint32_t>(out.items.size());
        out.refused = count - out.added;
        if (out.added < picks.size())
            LOG_ERROR(kLog, "kit loot entry={} ref={}: the corpse holds {} rows (the cap), {} of {} items not added",
                me->GetEntry(), listRef, loot.items.size(), picks.size() - out.added, picks.size());

        if (out.added && me->GetLootMode() && !loot.isLooted() && !me->HasDynamicFlag(UNIT_DYNFLAG_LOOTABLE))
            me->SetDynamicFlag(UNIT_DYNFLAG_LOOTABLE);

        LOG_INFO(kLog, "kit loot entry={} ref={} draw={} asked={} pool={} added={} items=[{}]", me->GetEntry(), listRef,
            DrawName(draw), count, pool.size(), out.added, ItemList(out.items));
        return out;
    }

    RaidLoot AddLootItems(Creature* me, std::vector<std::uint32_t> const& pool, std::uint32_t count, Draw draw,
        char const* label)
    {
        LootDraw d;
        d.items = pool;
        d.count = count;
        d.draw = draw;
        d.label = label ? label : "";
        RaidLoot out;
        out.asked = count;
        if (!me || !count)
            return out;

        std::vector<std::uint32_t> const usable = PoolOf(d);
        Loot& loot = me->loot;
        if (!loot.lootOwnerGUID)
            if (Player* owner = me->GetLootRecipient())
                loot.lootOwnerGUID = owner->GetGUID();

        std::vector<std::uint32_t> const picks = PickDraw(usable, count, draw, RandomBelow);
        for (std::uint32_t item : picks)
            if (AddOne(loot, item))
                out.items.push_back(item);
        out.added = static_cast<std::uint32_t>(out.items.size());
        out.refused = count - out.added;
        if (out.added && me->GetLootMode() && !loot.isLooted() && !me->HasDynamicFlag(UNIT_DYNFLAG_LOOTABLE))
            me->SetDynamicFlag(UNIT_DYNFLAG_LOOTABLE);

        LOG_INFO(kLog, "kit loot entry={} {} items=[{}]", me->GetEntry(), DrawLine(d, usable.size(), picks.size(),
            out.added), ItemList(out.items));
        return out;
    }

    namespace
    {
        // The chest template's terms (DungeonKitLoot.h). Logs each broken one; true when the entry is a chest at all.
        bool CheckChestTemplate(std::uint32_t goEntry)
        {
            GameObjectTemplate const* info = sObjectMgr->GetGameObjectTemplate(goEntry);
            if (!info)
            {
                LOG_ERROR(kLog, "kit chest entry={}: no gameobject_template row, no chest", goEntry);
                return false;
            }
            if (info->type != GAMEOBJECT_TYPE_CHEST)
            {
                LOG_ERROR(kLog, "kit chest entry={}: type {} is not a chest (3), no chest", goEntry, info->type);
                return false;
            }
            if (info->chest.lootId)
                LOG_ERROR(kLog, "kit chest entry={}: lootId {} is set; the first open would replace the script's "
                    "items with that table (set data1 = 0)", goEntry, info->chest.lootId);
            if (!info->chest.consumable)
                LOG_ERROR(kLog, "kit chest entry={}: not consumable; it would restock and roll the same items again "
                    "(set data3 = 1)", goEntry);
            if (!info->chest.groupLootRules)
                LOG_ERROR(kLog, "kit chest entry={}: no group loot rules; no rolls and no recipient lock (set data15 "
                    "= 1)", goEntry);
            return true;
        }

        GameObject* SpawnChest(Creature* me, std::uint32_t goEntry, Position const& at, std::uint32_t lifeSec)
        {
            float const o = at.GetOrientation();
            GameObject* go = me->SummonGameObject(goEntry, at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), o,
                0.f, 0.f, std::sin(o / 2.f), std::cos(o / 2.f), lifeSec, true, GO_SUMMON_TIMED_DESPAWN);
            if (!go)
                return nullptr;
            // Stock loot rights for an instance chest (Molten Core's cache): the raid on the map.
            go->SetLootRecipient(me->GetMap());
            Loot& loot = go->loot;
            loot.clear();
            loot.lootOwnerGUID = go->GetLootRecipientGUID();
            loot.sourceWorldObjectGUID = go->GetGUID();
            if (go->GetLootRecipientGroup())
                loot.roundRobinPlayer = loot.lootOwnerGUID;
            return go;
        }

        // Items under the group's threshold are round robin, not rolled (what Loot::FillLoot marks for a group).
        void MarkThreshold(GameObject* go)
        {
            Group const* group = go->GetLootRecipientGroup();
            if (!group)
                return;
            for (LootItem& item : go->loot.items)
                if (ItemTemplate const* proto = sObjectMgr->GetItemTemplate(item.itemid))
                    if (proto->Quality < uint32(group->GetLootThreshold()))
                        item.is_underthreshold = true;
        }
    }

    RaidLoot LootChest(Creature* me, std::uint32_t goEntry, std::vector<LootDraw> const& draws, std::uint32_t lifeSec,
        Position const* at)
    {
        RaidLoot out;
        for (LootDraw const& d : draws)
            out.asked += d.count;
        if (!me || !me->IsInWorld() || !CheckChestTemplate(goEntry))
        {
            out.refused = out.asked;
            return out;
        }

        // Every draw first, then the chests (rows of at most 18).
        std::vector<std::uint32_t> picks;
        for (LootDraw const& d : draws)
        {
            if (!d.count)
                continue;
            std::vector<std::uint32_t> const pool = PoolOf(d);
            if (pool.empty())
                LOG_ERROR(kLog, "kit chest entry={} draw {}: the list has no usable item", goEntry,
                    *d.label ? d.label : "-");
            std::vector<std::uint32_t> const drawn = PickDraw(pool, d.count, d.draw, RandomBelow);
            picks.insert(picks.end(), drawn.begin(), drawn.end());
            LOG_INFO(kLog, "kit chest entry={} {} items=[{}]", goEntry, DrawLine(d, pool.size(), drawn.size(),
                drawn.size()), ItemList(drawn));
        }
        if (picks.empty())
        {
            LOG_WARN(kLog, "kit chest entry={}: nothing drawn, no chest", goEntry);
            out.refused = out.asked;
            return out;
        }

        Position base = at ? *at : me->GetPosition();
        if (!at)
            base.SetOrientation(me->GetOrientation());
        std::vector<std::uint32_t> const rows = ChestRows(static_cast<std::uint32_t>(picks.size()));
        std::size_t next = 0;
        for (std::size_t c = 0; c < rows.size(); ++c)
        {
            // Spill chests stand 3 yd apart to the boss's right (a short row), on the same floor height.
            Position spot = base;
            if (c)
            {
                float const side = base.GetOrientation() - float(M_PI) / 2.f;
                spot.Relocate(base.GetPositionX() + 3.f * float(c) * std::cos(side),
                    base.GetPositionY() + 3.f * float(c) * std::sin(side), base.GetPositionZ());
                spot.SetOrientation(base.GetOrientation());
            }
            GameObject* go = SpawnChest(me, goEntry, spot, lifeSec);
            if (!go)
            {
                LOG_ERROR(kLog, "kit chest entry={}: the summon failed, {} items lost", goEntry, picks.size() - next);
                break;
            }
            ++out.chests;
            std::uint32_t const want = rows[c];
            for (std::uint32_t i = 0; i < want && next < picks.size(); ++i, ++next)
                if (AddOne(go->loot, picks[next]))
                    out.items.push_back(picks[next]);
            MarkThreshold(go);
            LOG_INFO(kLog, "kit chest entry={} go={} chest={}/{} rows={} recipient={} group={}", goEntry,
                go->GetGUID().ToString(), c + 1, rows.size(), go->loot.items.size(),
                go->GetLootRecipientGUID().ToString(), go->GetLootRecipientGroupGUID());
        }
        out.added = static_cast<std::uint32_t>(out.items.size());
        out.refused = out.asked - std::min(out.asked, out.added);
        LOG_INFO(kLog, "kit chest entry={} boss={} chests={} asked={} added={} items=[{}]", goEntry, me->GetEntry(),
            out.chests, out.asked, out.added, ItemList(out.items));
        return out;
    }
}

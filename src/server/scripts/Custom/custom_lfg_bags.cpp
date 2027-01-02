/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: the bags of the random dungeon queues (.agents/plans/lfg-satchels/lfg-satchels.PLAN.md). A bag is filled for
// the player's spec, level, professions and equipment when it is awarded, and stored like an opened bag. A bag that
// was mailed (full inventory) skips that hook and is filled when it is opened.
//
// Everything a bag can hold is world data (`lfg_bag*`, written by apps/dbc-tools/write_lfg_bags.py), read at startup
// and again on `.reload config`. The rules are in LfgBags.h. A bag the rules cannot fill keeps its
// `item_loot_template` rows; those rows must exist for every bag, as LoadStoredLoot needs them.
//
// Threads: bags are filled on map threads, which only read the data. It changes only while no map is updating
// (startup, `.reload config`).

#include "DatabaseEnv.h"
#include "Group.h"
#include "HeroMechanics.h"
#include "Item.h"
#include "LFGMgr.h"
#include "LfgBags.h"
#include "Log.h"
#include "LootItemStorage.h"
#include "LootMgr.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "PlayerScript.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "Timer.h"
#include "WorldScript.h"
#include <atomic>
#include <unordered_map>
#include <unordered_set>
#include <vector>

using namespace LfgBags;

static constexpr uint32 LFG_RANDOM_CLASSIC = 258;

struct BagData
{
    std::unordered_map<uint32, std::vector<BagRule>> Bags;    // by bag entry
    std::vector<SpecRule> Specs;
    Tables Contents;
    std::unordered_map<uint32, std::vector<GearItem>> Gear;   // by Finder dungeon
};

static BagData Data;
static std::atomic<bool> FailureLogged = false;

struct ServerRandom
{
    double Percent() { return rand_chance(); }
    uint32 Below(uint32 n) { return n ? urand(0, n - 1) : 0; }
};

static bool CheckItem(char const* table, uint32 item)
{
    if (sObjectMgr->GetItemTemplate(item))
        return true;

    LOG_ERROR("sql.sql", "Table `{}`: item {} does not exist, skipped.", table, item);
    return false;
}

static void LoadBags(BagData& data)
{
    QueryResult result = WorldDatabase.Query("SELECT `entry`, `min_level`, `max_level`, `guardian`, `flask_chance`, "
        "`enchant_chance`, `gem_chance`, `single_roll`, `meta_chance`, `bundles`, `bonus_chance`, `missive_weight`, "
        "`bonus_key`, `gear` FROM `lfg_bag` ORDER BY `entry`, `min_level`");
    if (!result)
        return;

    do
    {
        Field* fields = result->Fetch();
        uint32 const entry = fields[0].Get<uint32>();
        if (!CheckItem("lfg_bag", entry))
            continue;

        if (!LootTemplates_Item.HaveLootFor(entry))
        {
            LOG_ERROR("sql.sql", "Table `lfg_bag`: bag {} has no `item_loot_template` rows, so its contents could not "
                "be restored after a restart. Skipped.", entry);
            continue;
        }

        BagRule rule;
        rule.MinLevel = fields[1].Get<uint8>();
        rule.MaxLevel = fields[2].Get<uint8>();
        rule.Guardian = fields[3].Get<bool>();
        rule.FlaskChance = fields[4].Get<float>();
        rule.EnchantChance = fields[5].Get<float>();
        rule.GemChance = fields[6].Get<float>();
        rule.SingleRoll = fields[7].Get<bool>();
        rule.MetaChance = fields[8].Get<float>();
        rule.Bundles = fields[9].Get<uint8>();
        rule.BonusChance = fields[10].Get<float>();
        rule.MissiveWeight = fields[11].Get<float>();
        rule.BonusKey = fields[12].Get<uint32>();
        rule.Gear = fields[13].Get<bool>();
        data.Bags[entry].push_back(rule);
    } while (result->NextRow());
}

static void LoadSpecs(BagData& data)
{
    QueryResult result = WorldDatabase.Query("SELECT `spec`, `tank`, `class`, `is_default`, `battle`, `guardian`, "
        "`mana`, `healer`, `weapon_mask`, `shield`, `held_offhand` FROM `lfg_bag_spec` ORDER BY `spec`, `tank`");
    if (!result)
        return;

    do
    {
        Field* fields = result->Fetch();
        SpecRule rule;
        rule.Spec = fields[0].Get<uint32>();
        rule.Tank = fields[1].Get<bool>();
        rule.Class = fields[2].Get<uint8>();
        rule.Default = fields[3].Get<bool>();
        rule.Battle = fields[4].Get<uint8>();
        rule.Guardian = fields[5].Get<uint8>();
        rule.Mana = fields[6].Get<bool>();
        rule.Healer = fields[7].Get<bool>();
        rule.WeaponMask = fields[8].Get<uint32>();
        rule.Shield = fields[9].Get<bool>();
        rule.HeldOffhand = fields[10].Get<bool>();
        data.Specs.push_back(rule);
    } while (result->NextRow());

    result = WorldDatabase.Query("SELECT `spec`, `tank`, `stat`, `is_primary` FROM `lfg_bag_spec_stat`");
    if (!result)
        return;

    do
    {
        Field* fields = result->Fetch();
        for (SpecRule& rule : data.Specs)
            if (rule.Spec == fields[0].Get<uint32>() && rule.Tank == fields[1].Get<bool>())
                (fields[3].Get<bool>() ? rule.Primary : rule.Secondary) |= StatBit(fields[2].Get<uint8>());
    } while (result->NextRow());
}

static void LoadSupplies(BagData& data)
{
    QueryResult result = WorldDatabase.Query("SELECT `kind`, `key`, `choice`, `min_level`, `max_level`, `item`, "
        "`min_count`, `max_count`, `weight` FROM `lfg_bag_supply` ORDER BY `kind`, `key`, `min_level`, `choice`, "
        "`item`");
    if (!result)
        return;

    do
    {
        Field* fields = result->Fetch();
        Supply supply;
        supply.Kind = SupplyKind(fields[0].Get<uint8>());
        supply.Key = fields[1].Get<uint32>();
        supply.Choice = fields[2].Get<uint8>();
        supply.MinLevel = fields[3].Get<uint8>();
        supply.MaxLevel = fields[4].Get<uint8>();
        supply.Item = fields[5].Get<uint32>();
        supply.MinCount = fields[6].Get<uint8>();
        supply.MaxCount = fields[7].Get<uint8>();
        supply.Weight = fields[8].Get<float>();
        if (!CheckItem("lfg_bag_supply", supply.Item))
            continue;

        if (!supply.MinCount || supply.MaxCount < supply.MinCount)
        {
            LOG_ERROR("sql.sql", "Table `lfg_bag_supply`: item {} (kind {}, key {}) has a count of {} to {}, skipped.",
                supply.Item, uint32(supply.Kind), supply.Key, supply.MinCount, supply.MaxCount);
            continue;
        }

        data.Contents.Supplies.push_back(supply);
    } while (result->NextRow());
}

static void LoadStatItems(BagData& data)
{
    QueryResult result = WorldDatabase.Query("SELECT `item`, `kind`, `min_level`, `max_level`, `stat_1`, `stat_2`, "
        "`worn_class`, `worn_subclass_mask`, `worn_inventory_mask` FROM `lfg_bag_stat_item` ORDER BY `item`");
    if (!result)
        return;

    do
    {
        Field* fields = result->Fetch();
        StatItem item;
        item.Item = fields[0].Get<uint32>();
        item.Kind = StatItemKind(fields[1].Get<uint8>());
        item.MinLevel = fields[2].Get<uint8>();
        item.MaxLevel = fields[3].Get<uint8>();
        for (uint8 i = 4; i <= 5; ++i)
            if (uint32 const stat = fields[i].Get<uint8>())
                item.Stats |= StatBit(stat);

        item.WornClass = fields[6].Get<uint8>();
        item.WornSubClassMask = fields[7].Get<uint32>();
        item.WornInventoryMask = fields[8].Get<uint32>();
        if (CheckItem("lfg_bag_stat_item", item.Item))
            data.Contents.StatItems.push_back(item);
    } while (result->NextRow());
}

static uint32 LoadGear(BagData& data)
{
    // An item's stats are those of its itemization shapes.
    std::unordered_map<uint32, StatMask> shapes;
    if (QueryResult result = WorldDatabase.Query("SELECT `shape_id`, `stat_type` FROM `item_shape_stat`"))
    {
        do
        {
            Field* fields = result->Fetch();
            shapes[fields[0].Get<uint16>()] |= StatBit(fields[1].Get<uint8>());
        } while (result->NextRow());
    }

    QueryResult result = WorldDatabase.Query("SELECT g.`dungeon`, g.`item`, i.`primary_shape_id`, "
        "i.`secondary_shape_id` FROM `lfg_bag_gear` g LEFT JOIN `item_itemization` i ON i.`entry` = g.`item` "
        "ORDER BY g.`dungeon`, g.`item`");
    if (!result)
        return 0;

    uint32 count = 0;
    do
    {
        Field* fields = result->Fetch();
        uint32 const dungeon = fields[0].Get<uint32>();
        GearItem gear;
        gear.Item = fields[1].Get<uint32>();
        if (!CheckItem("lfg_bag_gear", gear.Item))
            continue;

        if (!sLFGMgr->GetLFGDungeon(dungeon))
        {
            LOG_ERROR("sql.sql", "Table `lfg_bag_gear`: dungeon {} (item {}) does not exist, skipped.", dungeon,
                gear.Item);
            continue;
        }

        if (fields[2].IsNull())
        {
            LOG_ERROR("sql.sql", "Table `lfg_bag_gear`: item {} has no `item_itemization` row, skipped.", gear.Item);
            continue;
        }

        ItemTemplate const* proto = sObjectMgr->GetItemTemplate(gear.Item);
        if (proto->Quality != ITEM_QUALITY_RARE)
        {
            LOG_ERROR("sql.sql", "Table `lfg_bag_gear`: item {} is not Rare, skipped.", gear.Item);
            continue;
        }

        gear.Class = proto->Class;
        gear.SubClass = proto->SubClass;
        gear.InventoryType = proto->InventoryType;
        gear.ItemLevel = proto->ItemLevel;
        gear.Stats = shapes[fields[2].Get<uint16>()] | shapes[fields[3].Get<uint16>()];
        data.Gear[dungeon].push_back(gear);
        ++count;
    } while (result->NextRow());

    return count;
}

static void LoadData()
{
    uint32 const oldMSTime = getMSTime();
    Data = BagData();
    FailureLogged = false;

    // Selecting from a missing table aborts the server, so look for them first.
    for (char const* table : { "lfg_bag", "lfg_bag_spec", "lfg_bag_spec_stat", "lfg_bag_supply", "lfg_bag_stat_item",
        "lfg_bag_gear" })
    {
        if (!WorldDatabase.Query("SHOW TABLES LIKE '{}'", table))
        {
            LOG_ERROR("server.loading", ">> Table `{}` is missing: random dungeon bags keep their default loot.",
                table);
            return;
        }
    }

    LoadBags(Data);
    LoadSpecs(Data);
    LoadSupplies(Data);
    LoadStatItems(Data);
    uint32 const gear = LoadGear(Data);

    LOG_INFO("server.loading", ">> Loaded {} random dungeon bags, {} specs, {} supplies, {} enchants and gems and {} "
        "gear pieces in {} ms", Data.Bags.size(), Data.Specs.size(), Data.Contents.Supplies.size(),
        Data.Contents.StatItems.size(), gear, GetMSTimeDiffToNow(oldMSTime));
}

// The group holds the one role the Finder gave the player. LFGMgr only has the roles they queued with, maybe several.
static bool IsQueuedAsTank(Player* player)
{
    uint8 roles = 0;
    if (Group const* group = player->GetGroup())
        for (Group::MemberSlot const& member : group->GetMemberSlots())
            if (member.guid == player->GetGUID())
                roles = member.roles;

    if (!roles)
        roles = sLFGMgr->GetRoles(player->GetGUID());

    return roles & lfg::PLAYER_ROLE_TANK;
}

static std::vector<Worn> GetEquipment(Player* player)
{
    std::vector<Worn> equipment;
    for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
    {
        if (Item const* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
        {
            ItemTemplate const* proto = item->GetTemplate();
            equipment.push_back({ slot, proto->Class, proto->SubClass, proto->InventoryType, proto->ItemLevel });
        }
    }

    return equipment;
}

// The heaviest armor the player can wear. A Hero can wear them all, so it gets the type of its chest piece.
static uint32 GetArmorSubClass(Player* player)
{
    if (Hero::IsHero(player))
        if (Item const* chest = player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_CHEST))
            return chest->GetTemplate()->SubClass;

    if (player->GetSkillValue(SKILL_PLATE_MAIL))
        return ITEM_SUBCLASS_ARMOR_PLATE;

    if (player->GetSkillValue(SKILL_MAIL))
        return ITEM_SUBCLASS_ARMOR_MAIL;

    if (player->GetSkillValue(SKILL_LEATHER))
        return ITEM_SUBCLASS_ARMOR_LEATHER;

    return ITEM_SUBCLASS_ARMOR_CLOTH;
}

// The boss loot of every Random Classic dungeon whose Finder levels hold the player's, without the pieces the player
// cannot use yet or owns.
static std::vector<GearItem> GetUsableGear(Player* player)
{
    std::vector<GearItem> usable;
    lfg::LFGDungeonData const* random = sLFGMgr->GetLFGDungeon(LFG_RANDOM_CLASSIC);
    if (!random)
        return usable;

    std::unordered_set<uint32> seen;
    for (auto const& [dungeonId, items] : Data.Gear)
    {
        lfg::LFGDungeonData const* dungeon = sLFGMgr->GetLFGDungeon(dungeonId);
        if (!dungeon || dungeon->group != random->group || dungeon->difficulty != DUNGEON_DIFFICULTY_NORMAL ||
            !InRange(dungeon->minlevel, dungeon->maxlevel, player->GetLevel()) ||
            sLFGMgr->IsDungeonDisabled(dungeon->map, dungeon->difficulty))
            continue;

        for (GearItem const& gear : items)
        {
            if (!seen.insert(gear.Item).second)
                continue;

            ItemTemplate const* proto = sObjectMgr->GetItemTemplate(gear.Item);
            uint32 const skill = proto->GetSkill();
            if (player->CanUseItem(proto) == EQUIP_ERR_OK && (!skill || player->GetSkillValue(skill)) &&
                !player->HasItemCount(gear.Item, 1, true))
                usable.push_back(gear);
        }
    }

    return usable;
}

// Rolls the contents. Empty when the data does not cover the player.
static std::vector<Stack> RollContents(Player* player, std::vector<BagRule> const& rules, uint32 bagEntry, bool tank)
{
    ServerRandom random;
    BagRule const* rule = FindRule(rules, player->GetLevel());
    uint32 const spec = Hero::IsHero(player) ? HeroSpec(Hero::Focus(player), random) : player->GetSpec();
    SpecRule const* specRule = FindSpec(Data.Specs, player->getClass(), spec, tank);
    if (!rule || !specRule)
        return {};

    Profile profile;
    profile.Level = player->GetLevel();
    profile.Spec = *specRule;
    profile.ArmorSubClass = GetArmorSubClass(player);
    profile.Equipment = GetEquipment(player);
    for (uint32 skill : CRAFTING_SKILLS)
        if (player->HasSkill(skill))
            profile.Professions.push_back(skill);

    bool gearMissing = false;
    std::vector<Stack> const stacks = RollBag(Data.Contents, *rule, profile,
        rule->Gear ? GetUsableGear(player) : std::vector<GearItem>(), random, gearMissing);
    if (gearMissing)
        LOG_DEBUG("entities.player.items", "Random dungeon bag {}: no gear piece fits {} (level {}, spec {}), a second "
            "crafting bundle instead.", bagEntry, player->GetGUID().ToString(), player->GetLevel(), spec);

    return LimitSlots(stacks, [](uint32 item) { return sObjectMgr->GetItemTemplate(item)->GetMaxStackSize(); });
}

// Fills a bag once. What was rolled is stored, so it is the same after a relog or a restart.
static void FillBag(Player* player, Item* bag, bool tank)
{
    auto const itr = Data.Bags.find(bag->GetEntry());
    if (itr == Data.Bags.end() || bag->m_lootGenerated)
        return;

    Loot& loot = bag->loot;
    loot.containerGUID = bag->GetGUID();
    if (sLootItemStorage->LoadStoredLoot(bag, player))
        return;

    std::vector<Stack> const stacks = RollContents(player, itr->second, bag->GetEntry(), tank);
    if (stacks.empty())
    {
        if (!FailureLogged.exchange(true))
            LOG_ERROR("entities.player.items", "Random dungeon bag {} could not be filled for {} (class {}, level {}): "
                "it keeps its default loot. Further failures are not logged.", bag->GetEntry(),
                player->GetGUID().ToString(), player->getClass(), player->GetLevel());

        return;
    }

    loot.clear();
    loot.lootOwnerGUID = player->GetGUID();
    for (Stack const& stack : stacks)
        loot.AddItem(LootStoreItem(stack.Item, 0, 100.0f, false, LOOT_MODE_DEFAULT, 0, stack.Count, stack.Count));

    sLootItemStorage->AddNewStoredLoot(&loot, player);

    // Opening the bag loads the stored loot. Until then it must not count as being looted: that bars it from the bank.
    loot.clear();
}

class Custom_LfgBagsPlayer : public PlayerScript
{
public:
    Custom_LfgBagsPlayer() : PlayerScript("Custom_LfgBagsPlayer",
        { PLAYERHOOK_ON_QUEST_REWARD_ITEM, PLAYERHOOK_ON_BEFORE_OPEN_ITEM }) { }

    void OnPlayerQuestRewardItem(Player* player, Item* item, uint32 /*count*/) override
    {
        if (item && Data.Bags.contains(item->GetEntry()))
            FillBag(player, item, IsQueuedAsTank(player));
    }

    // A mailed bag: the run is over, so there is no role.
    bool OnPlayerBeforeOpenItem(Player* player, Item* item) override
    {
        FillBag(player, item, false);
        return true;
    }
};

class Custom_LfgBagsWorld : public WorldScript
{
public:
    Custom_LfgBagsWorld() : WorldScript("Custom_LfgBagsWorld",
        { WORLDHOOK_ON_STARTUP, WORLDHOOK_ON_AFTER_CONFIG_LOAD }) { }

    void OnStartup() override
    {
        LoadData();
    }

    // The first config load comes before the item templates; OnStartup covers it.
    void OnAfterConfigLoad(bool reload) override
    {
        if (reload)
            LoadData();
    }
};

void AddSC_custom_lfg_bags()
{
    new Custom_LfgBagsPlayer();
    new Custom_LfgBagsWorld();
}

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

// Custom: random dungeon bags - pins the pure rules (LfgBags.h) on small hand-made tables: the level ranges, the
// chances, what fits a spec, the order of the gear choice and the loot window limit. The real tables are checked by
// apps/dbc-tools/lib/test_lfg_bags.py. The rules take plain values, so no Player is needed.

#include "LfgBags.h"
#include "gtest/gtest.h"
#include <algorithm>
#include <map>
#include <random>
#include <set>
#include <vector>

namespace
{
using namespace LfgBags;

constexpr uint32 HEALING = 1;
constexpr uint32 GREATER_HEALING = 2;
constexpr uint32 MANA = 3;
constexpr uint32 BATTLE = 4;
constexpr uint32 GUARDIAN = 5;
constexpr uint32 FLASK_STRENGTH = 6;
constexpr uint32 FLASK_TANK = 7;
constexpr uint32 BAR = 8;
constexpr uint32 CLOTH = 9;
constexpr uint32 DUST = 10;
constexpr uint32 ESSENCE = 11;
constexpr uint32 BONUS = 12;
constexpr uint32 MISSIVE_HASTE = 13;
constexpr uint32 MISSIVE_DODGE = 14;
constexpr uint32 LESSER_ENCHANT = 20;
constexpr uint32 GREATER_ENCHANT = 21;
constexpr uint32 GEM = 22;
constexpr uint32 META = 23;
constexpr uint32 GEAR = 30;

constexpr uint32 KEY_BATTLE = 1;
constexpr uint32 KEY_GUARDIAN = 2;
constexpr uint32 KEY_BONUS = 1;

// Gives the listed rolls, then repeats the last one.
struct FixedRandom
{
    std::vector<double> Percents;
    uint32 Index = 0;
    std::size_t Next = 0;

    double Percent()
    {
        double const roll = Percents[std::min(Next, Percents.size() - 1)];
        ++Next;
        return roll;
    }

    uint32 Below(uint32 n) { return std::min(Index, n - 1); }
};

struct SeededRandom
{
    std::mt19937 Engine{ 12345 };

    double Percent() { return std::uniform_real_distribution<double>(0.0, 100.0)(Engine); }
    uint32 Below(uint32 n) { return std::uniform_int_distribution<uint32>(0, n - 1)(Engine); }
};

StatMask StatsOf(std::initializer_list<uint32> stats)
{
    StatMask mask = 0;
    for (uint32 stat : stats)
        mask |= StatBit(stat);

    return mask;
}

SpecRule StrengthDamage()
{
    SpecRule spec;
    spec.Spec = 161;
    spec.Class = CLASS_WARRIOR;
    spec.Battle = KEY_BATTLE;
    spec.Guardian = KEY_GUARDIAN;
    spec.WeaponMask = 1 << ITEM_SUBCLASS_WEAPON_SWORD2;
    spec.Primary = StatsOf({ ITEM_MOD_STRENGTH });
    spec.Secondary = StatsOf({ ITEM_MOD_HASTE_RATING, ITEM_MOD_CRIT_RATING, ITEM_MOD_MASTERY_RATING });
    return spec;
}

SpecRule StrengthTank()
{
    SpecRule spec = StrengthDamage();
    spec.Spec = 163;
    spec.Tank = true;
    spec.WeaponMask = 1 << ITEM_SUBCLASS_WEAPON_SWORD;
    spec.Shield = true;
    spec.Secondary = StatsOf({ ITEM_MOD_BLOCK_RATING, ITEM_MOD_DODGE_RATING, ITEM_MOD_PARRY_RATING });
    return spec;
}

SpecRule Healer()
{
    SpecRule spec;
    spec.Spec = 201;
    spec.Class = CLASS_PRIEST;
    spec.Battle = KEY_BATTLE;
    spec.Guardian = KEY_GUARDIAN;
    spec.Mana = true;
    spec.Healer = true;
    spec.WeaponMask = (1 << ITEM_SUBCLASS_WEAPON_STAFF) | (1 << ITEM_SUBCLASS_WEAPON_WAND);
    spec.HeldOffhand = true;
    spec.Primary = StatsOf({ ITEM_MOD_INTELLECT, ITEM_MOD_SPIRIT });
    spec.Secondary = StatsOf({ ITEM_MOD_MASTERY_RATING, ITEM_MOD_HASTE_RATING, ITEM_MOD_CRIT_RATING });
    return spec;
}

Profile MakeProfile(SpecRule const& spec, uint32 level)
{
    Profile profile;
    profile.Level = level;
    profile.Spec = spec;
    profile.ArmorSubClass = spec.Class == CLASS_PRIEST ? ITEM_SUBCLASS_ARMOR_CLOTH : ITEM_SUBCLASS_ARMOR_PLATE;
    profile.Professions = { SKILL_BLACKSMITHING };
    return profile;
}

Supply MakeSupply(SupplyKind kind, uint32 key, uint32 item, uint32 minLevel = 1, uint32 maxLevel = 80)
{
    Supply supply;
    supply.Kind = kind;
    supply.Key = key;
    supply.Item = item;
    supply.MinLevel = minLevel;
    supply.MaxLevel = maxLevel;
    return supply;
}

StatItem MakeStatItem(uint32 item, StatItemKind kind, StatMask stats, uint32 minLevel = 60, uint32 maxLevel = 80)
{
    StatItem statItem;
    statItem.Item = item;
    statItem.Kind = kind;
    statItem.Stats = stats;
    statItem.MinLevel = minLevel;
    statItem.MaxLevel = maxLevel;
    return statItem;
}

Tables MakeTables()
{
    Tables tables;
    tables.Supplies = {
        MakeSupply(SupplyKind::HealingPotion, 0, HEALING, 12, 20),
        MakeSupply(SupplyKind::HealingPotion, 0, GREATER_HEALING, 21, 80),
        MakeSupply(SupplyKind::ManaPotion, 0, MANA, 14, 80),
        MakeSupply(SupplyKind::BattleElixir, KEY_BATTLE, BATTLE),
        MakeSupply(SupplyKind::GuardianElixir, KEY_GUARDIAN, GUARDIAN),
        MakeSupply(SupplyKind::Flask, ITEM_MOD_STRENGTH, FLASK_STRENGTH, 50, 80),
        MakeSupply(SupplyKind::Flask, ITEM_MOD_STAMINA, FLASK_TANK, 50, 80),
        MakeSupply(SupplyKind::Bundle, SKILL_BLACKSMITHING, BAR),
        MakeSupply(SupplyKind::Bundle, SKILL_TAILORING, CLOTH),
        MakeSupply(SupplyKind::Bundle, SKILL_ENCHANTING, DUST),
        MakeSupply(SupplyKind::Bundle, SKILL_ENCHANTING, ESSENCE),
        MakeSupply(SupplyKind::Missive, ITEM_MOD_HASTE_RATING, MISSIVE_HASTE),
        MakeSupply(SupplyKind::Missive, ITEM_MOD_DODGE_RATING, MISSIVE_DODGE),
        MakeSupply(SupplyKind::Bonus, KEY_BONUS, BONUS)
    };
    for (Supply& supply : tables.Supplies)
    {
        if (supply.Item == BAR)
        {
            supply.MinCount = 8;
            supply.MaxCount = 10;
        }
        else if (supply.Item == BONUS)
            supply.Weight = 50.0f;
    }

    tables.StatItems = {
        MakeStatItem(LESSER_ENCHANT, StatItemKind::Enchant, StatsOf({ ITEM_MOD_STRENGTH }), 1, 59),
        MakeStatItem(GREATER_ENCHANT, StatItemKind::Enchant, StatsOf({ ITEM_MOD_STRENGTH })),
        MakeStatItem(GEM, StatItemKind::Gem, StatsOf({ ITEM_MOD_STRENGTH })),
        MakeStatItem(META, StatItemKind::MetaGem, 0)
    };
    return tables;
}

BagRule FirstRun60()
{
    BagRule rule;
    rule.MinLevel = 60;
    rule.MaxLevel = 80;
    rule.Guardian = true;
    rule.EnchantChance = 50.0f;
    rule.GemChance = 50.0f;
    rule.BonusChance = 10.0f;
    rule.MissiveWeight = 50.0f;
    rule.BonusKey = KEY_BONUS;
    rule.Gear = true;
    return rule;
}

BagRule Repeat60()
{
    BagRule rule;
    rule.MinLevel = 60;
    rule.MaxLevel = 80;
    rule.EnchantChance = 12.5f;
    rule.GemChance = 12.5f;
    rule.SingleRoll = true;
    return rule;
}

BagRule HeroicFirst()
{
    BagRule rule;
    rule.MinLevel = 1;
    rule.MaxLevel = 80;
    rule.Guardian = true;
    rule.FlaskChance = 15.0f;
    rule.EnchantChance = 100.0f;
    rule.GemChance = 100.0f;
    rule.MetaChance = 5.0f;
    rule.Bundles = 2;
    rule.BonusChance = 10.0f;
    rule.MissiveWeight = 50.0f;
    rule.BonusKey = KEY_BONUS;
    return rule;
}

GearItem MakeArmor(uint32 item, uint32 inventoryType, uint32 subClass, StatMask stats, uint32 itemLevel = 50)
{
    return { item, ITEM_CLASS_ARMOR, subClass, inventoryType, itemLevel, stats };
}

GearItem MakeWeapon(uint32 item, uint32 inventoryType, uint32 subClass, StatMask stats, uint32 itemLevel = 50)
{
    return { item, ITEM_CLASS_WEAPON, subClass, inventoryType, itemLevel, stats };
}

uint32 CountOf(std::vector<Stack> const& stacks, uint32 item)
{
    for (Stack const& stack : stacks)
        if (stack.Item == item)
            return stack.Count;

    return 0;
}

// The share of the bags, in percent, that hold each item.
std::map<uint32, double> Shares(BagRule const& rule, Profile const& profile)
{
    constexpr uint32 BAGS = 40000;
    Tables const tables = MakeTables();
    std::vector<GearItem> const gear = { MakeArmor(GEAR, INVTYPE_FINGER, 0, 0) };
    SeededRandom rng;
    std::map<uint32, double> shares;
    for (uint32 i = 0; i < BAGS; ++i)
    {
        bool missing = false;
        for (Stack const& stack : RollBag(tables, rule, profile, gear, rng, missing))
            shares[stack.Item] += 100.0 / BAGS;
    }

    return shares;
}
}

TEST(LfgBagsTest, RulesFollowTheLevel)
{
    BagRule low;
    low.MinLevel = 1;
    low.MaxLevel = 59;
    std::vector<BagRule> const rules = { low, FirstRun60() };
    EXPECT_EQ(FindRule(rules, 15), &rules[0]);
    EXPECT_EQ(FindRule(rules, 59), &rules[0]);
    EXPECT_EQ(FindRule(rules, 60), &rules[1]);
    EXPECT_EQ(FindRule(rules, 81), nullptr);
}

TEST(LfgBagsTest, SpecRowFollowsTheRole)
{
    SpecRule cat;
    cat.Spec = 281;
    cat.Class = CLASS_DRUID;
    SpecRule bear = cat;
    bear.Tank = true;
    SpecRule balance = cat;
    balance.Spec = 283;
    balance.Default = true;
    SpecRule protection = StrengthTank();
    // Either order of the rows.
    for (std::vector<SpecRule> const& specs : { std::vector<SpecRule>{ cat, bear, balance, protection },
        std::vector<SpecRule>{ protection, balance, bear, cat } })
    {
        EXPECT_FALSE(FindSpec(specs, CLASS_DRUID, 281, false)->Tank);
        EXPECT_TRUE(FindSpec(specs, CLASS_DRUID, 281, true)->Tank);

        // One row: the same in any role.
        EXPECT_EQ(FindSpec(specs, CLASS_WARRIOR, 163, false)->Spec, 163u);
        EXPECT_EQ(FindSpec(specs, CLASS_DRUID, 283, true)->Spec, 283u);

        // No talents: the class's default.
        EXPECT_EQ(FindSpec(specs, CLASS_DRUID, 0, true)->Spec, 283u);

        EXPECT_EQ(FindSpec(specs, CLASS_WARRIOR, 281, false), nullptr);
        EXPECT_EQ(FindSpec(specs, CLASS_MAGE, 0, false), nullptr);
    }
}

TEST(LfgBagsTest, HeroSpecIsItsFocus)
{
    FixedRandom rng{ { 0.0 } };
    EXPECT_EQ(HeroSpec(Hero::StatFocus::Strength, rng), 1u);
    EXPECT_EQ(HeroSpec(Hero::StatFocus::Agility, rng), 2u);
    EXPECT_EQ(HeroSpec(Hero::StatFocus::Intellect, rng), 3u);
    EXPECT_EQ(HeroSpec(Hero::StatFocus::Spirit, rng), 4u);

    std::map<uint32, uint32> hybrid;
    SeededRandom seeded;
    for (uint32 i = 0; i < 10000; ++i)
        ++hybrid[HeroSpec(Hero::StatFocus::Hybrid, seeded)];

    EXPECT_EQ(hybrid.size(), 2u);
    EXPECT_NEAR(hybrid[2], 5000, 250);
    EXPECT_NEAR(hybrid[3], 5000, 250);
}

TEST(LfgBagsTest, PickStatTakesEveryStatOfTheMask)
{
    StatMask const mask = StatsOf({ ITEM_MOD_STRENGTH, ITEM_MOD_MASTERY_RATING, ITEM_MOD_HASTE_RATING });
    std::set<uint32> seen;
    for (uint32 i = 0; i < 3; ++i)
    {
        FixedRandom rng{ { 0.0 }, i };
        seen.insert(PickStat(mask, rng));
    }

    EXPECT_EQ(seen, (std::set<uint32>{ ITEM_MOD_STRENGTH, ITEM_MOD_MASTERY_RATING, ITEM_MOD_HASTE_RATING }));
    FixedRandom rng{ { 0.0 } };
    EXPECT_EQ(PickStat(0, rng), 0u);
}

TEST(LfgBagsTest, PickWeightedEdges)
{
    auto const pick = [](std::vector<float> const& weights, double roll)
    {
        FixedRandom rng{ { roll } };
        return PickWeighted(weights, rng);
    };

    EXPECT_EQ(pick({ 70.0f, 30.0f }, 0.0), 0u);
    EXPECT_EQ(pick({ 70.0f, 30.0f }, 69.9), 0u);
    EXPECT_EQ(pick({ 70.0f, 30.0f }, 70.1), 1u);
    EXPECT_EQ(pick({ 70.0f, 30.0f }, 99.999999), 1u);
    EXPECT_EQ(pick({ 0.0f, 1.0f, 0.0f }, 0.0), 1u);
    EXPECT_EQ(pick({ 0.0f, 1.0f, 0.0f }, 99.999999), 1u);
    EXPECT_EQ(pick({}, 50.0), 0u);
    EXPECT_EQ(pick({ 0.0f, 0.0f }, 50.0), 2u);
}

TEST(LfgBagsTest, PotionsByLevelAndMana)
{
    std::vector<Supply> const supplies = MakeTables().Supplies;
    auto const potions = [&supplies](SpecRule const& spec, uint32 level, uint32 index)
    {
        Contents bag;
        FixedRandom rng{ { 0.0 }, index };
        AddPotions(bag, supplies, MakeProfile(spec, level), rng);
        return bag.GetStacks();
    };

    EXPECT_EQ(potions(StrengthDamage(), 20, 0), (std::vector<Stack>{ { HEALING, 3 } }));
    EXPECT_EQ(potions(StrengthDamage(), 21, 99), (std::vector<Stack>{ { GREATER_HEALING, 5 } }));
    EXPECT_EQ(potions(Healer(), 15, 0), (std::vector<Stack>{ { HEALING, 2 }, { MANA, 1 } }));
    EXPECT_EQ(potions(Healer(), 60, 99), (std::vector<Stack>{ { GREATER_HEALING, 2 }, { MANA, 3 } }));
    EXPECT_EQ(potions(Healer(), 13, 0), (std::vector<Stack>{ { HEALING, 2 } }));
    EXPECT_TRUE(potions(StrengthDamage(), 11, 0).empty());
}

TEST(LfgBagsTest, FlaskReplacesBothElixirs)
{
    std::vector<Supply> const supplies = MakeTables().Supplies;
    auto const elixirs = [&supplies](BagRule const& rule, SpecRule const& spec, uint32 level, double roll)
    {
        Contents bag;
        FixedRandom rng{ { roll } };
        AddElixirs(bag, supplies, rule, MakeProfile(spec, level), rng);
        return bag.GetStacks();
    };

    std::vector<Stack> const both = { { BATTLE, 1 }, { GUARDIAN, 1 } };
    EXPECT_EQ(elixirs(HeroicFirst(), StrengthDamage(), 60, 14.9), (std::vector<Stack>{ { FLASK_STRENGTH, 1 } }));
    EXPECT_EQ(elixirs(HeroicFirst(), StrengthTank(), 60, 14.9), (std::vector<Stack>{ { FLASK_TANK, 1 } }));
    EXPECT_EQ(elixirs(HeroicFirst(), StrengthDamage(), 60, 15.0), both);
    EXPECT_EQ(elixirs(HeroicFirst(), StrengthDamage(), 49, 0.0), both);   // no flask at that level
    EXPECT_EQ(elixirs(FirstRun60(), StrengthDamage(), 60, 0.0), both);
    EXPECT_EQ(elixirs(Repeat60(), StrengthDamage(), 60, 0.0), (std::vector<Stack>{ { BATTLE, 1 } }));
}

TEST(LfgBagsTest, BundleFollowsTheProfessions)
{
    std::vector<Supply> const supplies = MakeTables().Supplies;
    auto const bundle = [&supplies](std::vector<uint32> const& professions, uint32 index)
    {
        Contents bag;
        Profile profile = MakeProfile(StrengthDamage(), 30);
        profile.Professions = professions;
        FixedRandom rng{ { 0.0 }, index };
        AddBundle(bag, supplies, profile, rng);
        return bag.GetStacks();
    };

    EXPECT_EQ(bundle({ SKILL_BLACKSMITHING }, 0), (std::vector<Stack>{ { BAR, 8 } }));
    EXPECT_EQ(bundle({ SKILL_BLACKSMITHING, SKILL_TAILORING }, 1), (std::vector<Stack>{ { CLOTH, 1 } }));
    EXPECT_EQ(bundle({}, 1), (std::vector<Stack>{ { CLOTH, 1 } }));

    // The rows of one choice come together.
    EXPECT_EQ(bundle({ SKILL_ENCHANTING }, 0), (std::vector<Stack>{ { DUST, 1 }, { ESSENCE, 1 } }));
}

TEST(LfgBagsTest, StatItemsFitTheSpec)
{
    auto const fits = [](StatMask stats, SpecRule const& spec, StatItemKind kind = StatItemKind::Gem)
    {
        return StatItemFits(MakeStatItem(1, kind, stats), kind, MakeProfile(spec, 60));
    };

    EXPECT_TRUE(fits(StatsOf({ ITEM_MOD_STRENGTH }), StrengthDamage()));
    EXPECT_TRUE(fits(StatsOf({ ITEM_MOD_STRENGTH, ITEM_MOD_CRIT_RATING }), StrengthDamage()));
    EXPECT_FALSE(fits(StatsOf({ ITEM_MOD_STRENGTH, ITEM_MOD_DODGE_RATING }), StrengthDamage()));
    EXPECT_TRUE(fits(StatsOf({ ITEM_MOD_STRENGTH, ITEM_MOD_DODGE_RATING }), StrengthTank()));
    EXPECT_FALSE(fits(StatsOf({ ITEM_MOD_AGILITY }), StrengthDamage()));
    EXPECT_FALSE(fits(StatsOf({ ITEM_MOD_VERSATILITY_RATING }), StrengthDamage()));

    // Either primary of a healer, and mana regeneration on gems only.
    EXPECT_TRUE(fits(StatsOf({ ITEM_MOD_SPIRIT }), Healer()));
    EXPECT_TRUE(fits(StatsOf({ ITEM_MOD_INTELLECT, ITEM_MOD_MANA_REGENERATION }), Healer()));
    EXPECT_FALSE(fits(StatsOf({ ITEM_MOD_MANA_REGENERATION }), Healer(), StatItemKind::Enchant));
    EXPECT_FALSE(fits(StatsOf({ ITEM_MOD_STRENGTH, ITEM_MOD_MANA_REGENERATION }), StrengthDamage()));

    // Kind and level.
    StatItem const gem = MakeStatItem(1, StatItemKind::Gem, 0);
    EXPECT_FALSE(StatItemFits(gem, StatItemKind::MetaGem, MakeProfile(StrengthDamage(), 60)));
    EXPECT_FALSE(StatItemFits(gem, StatItemKind::Gem, MakeProfile(StrengthDamage(), 59)));
}

TEST(LfgBagsTest, WeaponEnchantsNeedTheWeapon)
{
    StatItem enchant = MakeStatItem(1, StatItemKind::Enchant, StatsOf({ ITEM_MOD_STRENGTH }));
    enchant.WornClass = ITEM_CLASS_WEAPON;
    enchant.WornSubClassMask = 1 << ITEM_SUBCLASS_WEAPON_SWORD2;
    Profile profile = MakeProfile(StrengthDamage(), 60);
    EXPECT_FALSE(StatItemFits(enchant, StatItemKind::Enchant, profile));

    profile.Equipment = { { EQUIPMENT_SLOT_MAINHAND, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD, INVTYPE_WEAPON,
        50 } };
    EXPECT_FALSE(StatItemFits(enchant, StatItemKind::Enchant, profile));

    // The same subclass number of another class.
    profile.Equipment = { { EQUIPMENT_SLOT_CHEST, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_WEAPON_SWORD2, INVTYPE_CHEST, 50 } };
    EXPECT_FALSE(StatItemFits(enchant, StatItemKind::Enchant, profile));

    profile.Equipment = { { EQUIPMENT_SLOT_MAINHAND, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD2, INVTYPE_2HWEAPON,
        50 } };
    EXPECT_TRUE(StatItemFits(enchant, StatItemKind::Enchant, profile));

    enchant.WornInventoryMask = 1 << INVTYPE_SHIELD;
    EXPECT_FALSE(StatItemFits(enchant, StatItemKind::Enchant, profile));
}

TEST(LfgBagsTest, EnchantAndGemRolls)
{
    std::vector<StatItem> const items = MakeTables().StatItems;
    auto const roll = [&items](BagRule const& rule, uint32 level, std::vector<double> const& percents)
    {
        Contents bag;
        FixedRandom rng{ percents };
        AddEnchantAndGem(bag, items, rule, MakeProfile(StrengthDamage(), level), rng);
        return bag.GetStacks();
    };

    // First run at 60: two independent rolls.
    EXPECT_EQ(roll(FirstRun60(), 60, { 49.9, 49.9 }), (std::vector<Stack>{ { GREATER_ENCHANT, 1 }, { GEM, 1 } }));
    EXPECT_EQ(roll(FirstRun60(), 60, { 50.0, 49.9 }), (std::vector<Stack>{ { GEM, 1 } }));
    EXPECT_TRUE(roll(FirstRun60(), 60, { 50.0, 50.0 }).empty());

    // A repeat run at 60: one roll, never both.
    EXPECT_EQ(roll(Repeat60(), 60, { 12.4, 99.0 }), (std::vector<Stack>{ { GREATER_ENCHANT, 1 } }));
    EXPECT_EQ(roll(Repeat60(), 60, { 12.5, 99.0 }), (std::vector<Stack>{ { GEM, 1 } }));
    EXPECT_EQ(roll(Repeat60(), 60, { 24.9, 99.0 }), (std::vector<Stack>{ { GEM, 1 } }));
    EXPECT_TRUE(roll(Repeat60(), 60, { 25.0, 0.0 }).empty());

    // Heroic: both, 5% of the gems are meta gems.
    EXPECT_EQ(roll(HeroicFirst(), 60, { 0.0, 0.0, 4.9 }), (std::vector<Stack>{ { GREATER_ENCHANT, 1 }, { META, 1 } }));
    EXPECT_EQ(roll(HeroicFirst(), 60, { 0.0, 0.0, 5.0 }), (std::vector<Stack>{ { GREATER_ENCHANT, 1 }, { GEM, 1 } }));

    BagRule low;
    low.EnchantChance = 100.0f;
    EXPECT_EQ(roll(low, 59, { 99.9, 0.0 }), (std::vector<Stack>{ { LESSER_ENCHANT, 1 } }));
}

TEST(LfgBagsTest, GearFitsTheSpec)
{
    Profile const damage = MakeProfile(StrengthDamage(), 60);
    Profile const tank = MakeProfile(StrengthTank(), 60);
    Profile const healer = MakeProfile(Healer(), 60);
    StatMask const strength = StatsOf({ ITEM_MOD_STRENGTH });
    StatMask const spirit = StatsOf({ ITEM_MOD_SPIRIT, ITEM_MOD_HASTE_RATING });

    // The armor type and the primary stat.
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_CHEST, ITEM_SUBCLASS_ARMOR_PLATE, strength), damage));
    EXPECT_FALSE(GearFits(MakeArmor(1, INVTYPE_CHEST, ITEM_SUBCLASS_ARMOR_MAIL, strength), damage));
    EXPECT_FALSE(GearFits(MakeArmor(1, INVTYPE_CHEST, ITEM_SUBCLASS_ARMOR_PLATE, spirit), damage));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_ROBE, ITEM_SUBCLASS_ARMOR_CLOTH, spirit), healer));

    // Cloaks are cloth, jewelry has no type; without a primary stat they fit everyone.
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_CLOAK, ITEM_SUBCLASS_ARMOR_CLOTH, strength), damage));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_FINGER, 0, StatsOf({ ITEM_MOD_HASTE_RATING })), damage));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_FINGER, 0, StatsOf({ ITEM_MOD_HASTE_RATING })), healer));
    EXPECT_FALSE(GearFits(MakeArmor(1, INVTYPE_FINGER, 0, spirit), damage));

    // Mana regeneration is no use to a Strength spec.
    EXPECT_FALSE(GearFits(MakeArmor(1, INVTYPE_TRINKET, 0, StatsOf({ ITEM_MOD_MANA_REGENERATION })), damage));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_TRINKET, 0, StatsOf({ ITEM_MOD_MANA_REGENERATION })), healer));

    // Tank stats are for tanks, who also take pieces without.
    StatMask const dodge = StatsOf({ ITEM_MOD_STRENGTH, ITEM_MOD_DODGE_RATING });
    EXPECT_FALSE(GearFits(MakeArmor(1, INVTYPE_HEAD, ITEM_SUBCLASS_ARMOR_PLATE, dodge), damage));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_HEAD, ITEM_SUBCLASS_ARMOR_PLATE, dodge), tank));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_HEAD, ITEM_SUBCLASS_ARMOR_PLATE, strength), tank));

    // Weapons, shields and held items.
    EXPECT_TRUE(GearFits(MakeWeapon(1, INVTYPE_2HWEAPON, ITEM_SUBCLASS_WEAPON_SWORD2, strength), damage));
    EXPECT_FALSE(GearFits(MakeWeapon(1, INVTYPE_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD, strength), damage));
    EXPECT_TRUE(GearFits(MakeWeapon(1, INVTYPE_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD, strength), tank));
    EXPECT_FALSE(GearFits(MakeWeapon(1, INVTYPE_2HWEAPON, ITEM_SUBCLASS_WEAPON_STAFF, strength), healer));
    EXPECT_TRUE(GearFits(MakeWeapon(1, INVTYPE_RANGEDRIGHT, ITEM_SUBCLASS_WEAPON_WAND, 0), healer));
    EXPECT_FALSE(GearFits(MakeWeapon(1, INVTYPE_RANGED, ITEM_SUBCLASS_WEAPON_BOW, 0), damage));
    EXPECT_FALSE(GearFits(MakeArmor(1, INVTYPE_SHIELD, ITEM_SUBCLASS_ARMOR_SHIELD, 0), damage));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_SHIELD, ITEM_SUBCLASS_ARMOR_SHIELD, 0), tank));
    EXPECT_FALSE(GearFits(MakeArmor(1, INVTYPE_HOLDABLE, 0, 0), tank));
    EXPECT_TRUE(GearFits(MakeArmor(1, INVTYPE_HOLDABLE, 0, spirit), healer));
}

TEST(LfgBagsTest, WornItemLevelOfTheSlotsAPieceCanTake)
{
    std::vector<Worn> equipment = {
        { EQUIPMENT_SLOT_FINGER1, ITEM_CLASS_ARMOR, 0, INVTYPE_FINGER, 40 },
        { EQUIPMENT_SLOT_FINGER2, ITEM_CLASS_ARMOR, 0, INVTYPE_FINGER, 30 },
        { EQUIPMENT_SLOT_TRINKET1, ITEM_CLASS_ARMOR, 0, INVTYPE_TRINKET, 40 },
        { EQUIPMENT_SLOT_MAINHAND, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD2, INVTYPE_2HWEAPON, 50 }
    };
    EXPECT_EQ(WornItemLevel(INVTYPE_FINGER, equipment), 30u);
    EXPECT_EQ(WornItemLevel(INVTYPE_TRINKET, equipment), 0u);      // one slot is empty
    EXPECT_EQ(WornItemLevel(INVTYPE_HEAD, equipment), 0u);
    EXPECT_EQ(WornItemLevel(INVTYPE_2HWEAPON, equipment), 50u);
    EXPECT_EQ(WornItemLevel(INVTYPE_SHIELD, equipment), 50u);      // it would replace the two-hander

    equipment.back() = { EQUIPMENT_SLOT_MAINHAND, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD, INVTYPE_WEAPON, 50 };
    EXPECT_EQ(WornItemLevel(INVTYPE_SHIELD, equipment), 0u);
    EXPECT_EQ(WornItemLevel(INVTYPE_WEAPON, equipment), 50u);
    equipment.push_back({ EQUIPMENT_SLOT_OFFHAND, ITEM_CLASS_WEAPON, ITEM_SUBCLASS_WEAPON_SWORD, INVTYPE_WEAPON, 45 });
    EXPECT_EQ(WornItemLevel(INVTYPE_WEAPON, equipment), 45u);      // dual wield: the weaker one
    equipment.back() = { EQUIPMENT_SLOT_OFFHAND, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_SHIELD, INVTYPE_SHIELD, 20 };
    EXPECT_EQ(WornItemLevel(INVTYPE_WEAPON, equipment), 50u);
}

TEST(LfgBagsTest, GearChoiceOrder)
{
    auto const picks = [](std::vector<GearItem> const& usable, Profile const& profile)
    {
        std::set<uint32> out;
        for (uint32 i = 0; i < usable.size(); ++i)
        {
            FixedRandom rng{ { 0.0 }, i };
            out.insert(PickGear(usable, profile, rng));
        }

        return out;
    };

    StatMask const strength = StatsOf({ ITEM_MOD_STRENGTH });
    StatMask const dodge = StatsOf({ ITEM_MOD_STRENGTH, ITEM_MOD_DODGE_RATING });
    std::vector<GearItem> const usable = {
        MakeArmor(1, INVTYPE_HEAD, ITEM_SUBCLASS_ARMOR_PLATE, strength, 40),
        MakeArmor(2, INVTYPE_CHEST, ITEM_SUBCLASS_ARMOR_PLATE, strength, 40),
        MakeArmor(3, INVTYPE_HEAD, ITEM_SUBCLASS_ARMOR_PLATE, dodge, 30),
        MakeArmor(4, INVTYPE_FEET, ITEM_SUBCLASS_ARMOR_PLATE, dodge, 40),
        MakeArmor(5, INVTYPE_HEAD, ITEM_SUBCLASS_ARMOR_CLOTH, strength, 99)
    };

    Profile profile = MakeProfile(StrengthDamage(), 60);
    EXPECT_EQ(picks(usable, profile), (std::set<uint32>{ 1, 2 }));

    // An upgrade goes first; with none left, any piece that fits. An equal item level is no upgrade.
    profile.Equipment = { { EQUIPMENT_SLOT_HEAD, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_PLATE, INVTYPE_HEAD, 40 } };
    EXPECT_EQ(picks(usable, profile), (std::set<uint32>{ 2 }));
    profile.Equipment.push_back({ EQUIPMENT_SLOT_CHEST, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_PLATE, INVTYPE_CHEST,
        60 });
    EXPECT_EQ(picks(usable, profile), (std::set<uint32>{ 1, 2 }));

    // A tank stat comes before an upgrade.
    profile.Spec = StrengthTank();
    EXPECT_EQ(picks(usable, profile), (std::set<uint32>{ 4 }));
    profile.Equipment.push_back({ EQUIPMENT_SLOT_FEET, ITEM_CLASS_ARMOR, ITEM_SUBCLASS_ARMOR_PLATE, INVTYPE_FEET, 60 });
    EXPECT_EQ(picks(usable, profile), (std::set<uint32>{ 3, 4 }));

    // No piece with a tank stat: the others.
    EXPECT_EQ(picks({ usable[0], usable[1] }, profile), (std::set<uint32>{ 1, 2 }));

    FixedRandom rng{ { 0.0 } };
    EXPECT_EQ(PickGear({}, profile, rng), 0u);
    EXPECT_EQ(PickGear({ usable[4] }, profile, rng), 0u);
}

TEST(LfgBagsTest, NoFittingGearGivesASecondBundle)
{
    Tables const tables = MakeTables();
    Profile const profile = MakeProfile(StrengthDamage(), 60);
    bool missing = false;
    FixedRandom rng{ { 99.0 } };
    std::vector<Stack> stacks = RollBag(tables, FirstRun60(), profile, {}, rng, missing);
    EXPECT_TRUE(missing);
    EXPECT_EQ(CountOf(stacks, BAR), 16u);

    stacks = RollBag(tables, FirstRun60(), profile, { MakeArmor(GEAR, INVTYPE_FINGER, 0, 0) }, rng, missing);
    EXPECT_FALSE(missing);
    EXPECT_EQ(CountOf(stacks, GEAR), 1u);
    EXPECT_EQ(CountOf(stacks, BAR), 8u);

    // A bag without a gear piece misses nothing.
    stacks = RollBag(tables, Repeat60(), profile, {}, rng, missing);
    EXPECT_FALSE(missing);
    EXPECT_EQ(CountOf(stacks, BAR), 8u);
}

TEST(LfgBagsTest, FirstRunShares)
{
    std::map<uint32, double> shares = Shares(FirstRun60(), MakeProfile(StrengthDamage(), 60));
    for (uint32 item : { GREATER_HEALING, BATTLE, GUARDIAN, BAR, GEAR })
        EXPECT_NEAR(shares[item], 100.0, 0.001) << item;

    EXPECT_NEAR(shares[GREATER_ENCHANT], 50.0, 1.0);
    EXPECT_NEAR(shares[GEM], 50.0, 1.0);
    EXPECT_EQ(shares[FLASK_STRENGTH], 0.0);
    EXPECT_EQ(shares[META], 0.0);
    EXPECT_EQ(shares[MANA], 0.0);

    // 10%, half a Missive for one of three secondaries; only Haste has one in these tables.
    EXPECT_NEAR(shares[BONUS], 5.0, 0.5);
    EXPECT_NEAR(shares[MISSIVE_HASTE], 5.0 / 3.0, 0.3);
    EXPECT_EQ(shares[MISSIVE_DODGE], 0.0);
}

TEST(LfgBagsTest, RepeatRunShares)
{
    std::map<uint32, double> shares = Shares(Repeat60(), MakeProfile(StrengthDamage(), 60));
    for (uint32 item : { GREATER_HEALING, BATTLE, BAR })
        EXPECT_NEAR(shares[item], 100.0, 0.001) << item;

    EXPECT_NEAR(shares[GREATER_ENCHANT], 12.5, 0.8);
    EXPECT_NEAR(shares[GEM], 12.5, 0.8);
    for (uint32 item : { GUARDIAN, GEAR, BONUS, MISSIVE_HASTE, META })
        EXPECT_EQ(shares[item], 0.0) << item;
}

TEST(LfgBagsTest, HeroicShares)
{
    std::map<uint32, double> shares = Shares(HeroicFirst(), MakeProfile(StrengthTank(), 60));
    for (uint32 item : { GREATER_HEALING, BAR, GREATER_ENCHANT })
        EXPECT_NEAR(shares[item], 100.0, 0.001) << item;

    EXPECT_NEAR(shares[FLASK_TANK], 15.0, 0.8);
    EXPECT_NEAR(shares[BATTLE], 85.0, 0.8);
    EXPECT_NEAR(shares[GUARDIAN], 85.0, 0.8);
    EXPECT_NEAR(shares[META], 5.0, 0.5);
    EXPECT_NEAR(shares[GEM], 95.0, 0.5);
    EXPECT_NEAR(shares[MISSIVE_DODGE], 5.0 / 3.0, 0.3);
    EXPECT_EQ(shares[GEAR], 0.0);
}

TEST(LfgBagsTest, HeroicHasTwoBundles)
{
    bool missing = false;
    FixedRandom rng{ { 99.0 } };
    std::vector<Stack> const stacks = RollBag(MakeTables(), HeroicFirst(), MakeProfile(StrengthDamage(), 60), {}, rng,
        missing);
    EXPECT_FALSE(missing);
    EXPECT_EQ(CountOf(stacks, BAR), 16u);
}

TEST(LfgBagsTest, LootWindowLimit)
{
    auto const stackOf20 = [](uint32) { return 20u; };
    std::vector<Stack> const small = { { 1, 1 }, { 2, 40 } };
    EXPECT_EQ(LimitSlots(small, stackOf20), small);

    // 1 + 2 + 13 slots: the rest is dropped.
    EXPECT_EQ(LimitSlots({ { 1, 1 }, { 2, 40 }, { 3, 500 }, { 4, 1 } }, stackOf20),
        (std::vector<Stack>{ { 1, 1 }, { 2, 40 }, { 3, 260 } }));

    // A stack size of 0 counts as 1.
    EXPECT_EQ(LimitSlots({ { 1, 20 } }, [](uint32) { return 0u; }), (std::vector<Stack>{ { 1, 16 } }));
}

TEST(LfgBagsTest, ContentsMergeTheSameItem)
{
    Contents bag;
    bag.Add(1, 2);
    bag.Add(0, 5);
    bag.Add(2, 0);
    bag.Add(1, 3);
    EXPECT_EQ(bag.GetStacks(), (std::vector<Stack>{ { 1, 5 } }));
}

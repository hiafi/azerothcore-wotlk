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

#ifndef _LFG_BAGS_H
#define _LFG_BAGS_H

#include "Define.h"
#include "HeroMechanics.h"
#include "ItemTemplate.h"
#include "Player.h"
#include "SharedDefines.h"
#include <algorithm>
#include <array>
#include <bit>
#include <vector>

/**
 * Custom: the rules of the random dungeon bags (custom_lfg_bags.cpp). They take plain values and a random source, so
 * they can be unit tested. What is in the bags is world data (`lfg_bag*`, apps/dbc-tools/write_lfg_bags.py).
 *
 * A random source `Rng` has `double Percent()`, in [0, 100), and `uint32 Below(uint32 n)`, in [0, n).
 */
namespace LfgBags
{
    // A set of ItemModType stats.
    using StatMask = uint64;

    constexpr StatMask StatBit(uint32 stat) { return stat < 64 ? StatMask(1) << stat : 0; }

    inline constexpr StatMask PRIMARY_STATS = StatBit(ITEM_MOD_AGILITY) | StatBit(ITEM_MOD_STRENGTH) |
        StatBit(ITEM_MOD_INTELLECT) | StatBit(ITEM_MOD_SPIRIT);
    inline constexpr StatMask CASTER_STATS = StatBit(ITEM_MOD_INTELLECT) | StatBit(ITEM_MOD_SPIRIT);
    inline constexpr StatMask TANK_STATS = StatBit(ITEM_MOD_DEFENSE_SKILL_RATING) | StatBit(ITEM_MOD_DODGE_RATING) |
        StatBit(ITEM_MOD_PARRY_RATING) | StatBit(ITEM_MOD_BLOCK_RATING);

    // The client's loot window.
    inline constexpr uint32 MAX_BAG_SLOTS = 16;

    inline constexpr uint32 MIN_POTIONS = 3;         // healing potions of a player without mana
    inline constexpr uint32 MAX_POTIONS = 5;
    inline constexpr uint32 MANA_USER_HEALING = 2;   // a mana user's healing potions, and 1 to 3 mana potions
    inline constexpr uint32 MAX_MANA_POTIONS = 3;

    // `lfg_bag_supply`.`kind`, and what its `key` means.
    enum class SupplyKind : uint8
    {
        HealingPotion  = 1, // 0
        ManaPotion     = 2, // 0
        BattleElixir   = 3, // SpecRule::Battle
        GuardianElixir = 4, // SpecRule::Guardian
        Flask          = 5, // the primary stat, Stamina for tanks
        Bundle         = 6, // the profession's skill line
        Missive        = 7, // the stat
        Bonus          = 8  // BagRule::BonusKey
    };

    // The bundles a player without a crafting profession draws from, one per row of the bundle table (Blacksmithing and
    // Engineering share one).
    inline constexpr std::array<uint32, 7> ANY_BUNDLE = { SKILL_BLACKSMITHING, SKILL_TAILORING, SKILL_LEATHERWORKING,
        SKILL_ALCHEMY, SKILL_JEWELCRAFTING, SKILL_ENCHANTING, SKILL_INSCRIPTION };
    inline constexpr std::array<uint32, 8> CRAFTING_SKILLS = { SKILL_BLACKSMITHING, SKILL_ENGINEERING, SKILL_TAILORING,
        SKILL_LEATHERWORKING, SKILL_ALCHEMY, SKILL_JEWELCRAFTING, SKILL_ENCHANTING, SKILL_INSCRIPTION };

    // One row of `lfg_bag_supply`. Of the rows with the kind and key whose range holds the level, one `Choice` is
    // rolled by weight; all its rows are given.
    struct Supply
    {
        SupplyKind Kind = SupplyKind::HealingPotion;
        uint32 Key = 0;
        uint32 Choice = 0;
        uint32 MinLevel = 0;
        uint32 MaxLevel = 0;
        uint32 Item = 0;
        uint32 MinCount = 1;
        uint32 MaxCount = 1;
        float Weight = 1.0f; // of the choice, read from its first row
    };

    // `lfg_bag_stat_item`.`kind`
    enum class StatItemKind : uint8
    {
        Enchant = 1,
        Gem     = 2,
        MetaGem = 3
    };

    // One row of `lfg_bag_stat_item`.
    struct StatItem
    {
        uint32 Item = 0;
        StatItemKind Kind = StatItemKind::Enchant;
        uint32 MinLevel = 0;
        uint32 MaxLevel = 0;
        StatMask Stats = 0;
        uint32 WornClass = 0;         // 0: fits everyone; else one worn item must match the three
        uint32 WornSubClassMask = 0;
        uint32 WornInventoryMask = 0; // 0: any
    };

    // One row of `lfg_bag`. Chances in percent.
    struct BagRule
    {
        uint32 MinLevel = 0;
        uint32 MaxLevel = 0;
        bool Guardian = false;
        float FlaskChance = 0.0f;   // a flask instead of both elixirs
        float EnchantChance = 0.0f;
        float GemChance = 0.0f;
        bool SingleRoll = false;    // the enchant and the gem share one roll, so never both
        float MetaChance = 0.0f;    // of a gem to be a meta gem
        uint32 Bundles = 1;
        float BonusChance = 0.0f;
        float MissiveWeight = 0.0f; // next to the weights of the Bonus rows
        uint32 BonusKey = 0;
        bool Gear = false;
    };

    // One row of `lfg_bag_spec` with its `lfg_bag_spec_stat` rows.
    struct SpecRule
    {
        uint32 Spec = 0;            // TalentTab id, or a Hero's stat focus
        bool Tank = false;
        uint32 Class = 0;
        bool Default = false;       // of its class, while no talent point is spent
        uint32 Battle = 0;
        uint32 Guardian = 0;
        bool Mana = false;
        bool Healer = false;
        uint32 WeaponMask = 0;      // weapon subclasses
        bool Shield = false;
        bool HeldOffhand = false;
        StatMask Primary = 0;
        StatMask Secondary = 0;
    };

    // One equipped item.
    struct Worn
    {
        uint32 Slot = 0;            // EquipmentSlots
        uint32 Class = 0;
        uint32 SubClass = 0;
        uint32 InventoryType = 0;
        uint32 ItemLevel = 0;
    };

    struct Profile
    {
        uint32 Level = 0;
        SpecRule Spec;
        uint32 ArmorSubClass = 0;
        std::vector<uint32> Professions;
        std::vector<Worn> Equipment;
    };

    // A piece the player can use now and does not own.
    struct GearItem
    {
        uint32 Item = 0;
        uint32 Class = 0;
        uint32 SubClass = 0;
        uint32 InventoryType = 0;
        uint32 ItemLevel = 0;
        StatMask Stats = 0;
    };

    struct Stack
    {
        uint32 Item = 0;
        uint32 Count = 0;

        bool operator==(Stack const&) const = default;
    };

    struct Tables
    {
        std::vector<Supply> Supplies;
        std::vector<StatItem> StatItems;
    };

    constexpr bool InRange(uint32 minLevel, uint32 maxLevel, uint32 level)
    {
        return level >= minLevel && level <= maxLevel;
    }

    inline BagRule const* FindRule(std::vector<BagRule> const& rules, uint32 level)
    {
        auto itr = std::find_if(rules.begin(), rules.end(), [level](BagRule const& rule)
        {
            return InRange(rule.MinLevel, rule.MaxLevel, level);
        });
        return itr != rules.end() ? &*itr : nullptr;
    }

    // The row of the spec in the role the Finder gave. A spec with one row has it in any role.
    inline SpecRule const* FindSpec(std::vector<SpecRule> const& specs, uint32 classId, uint32 spec, bool tank)
    {
        SpecRule const* found = nullptr;
        for (SpecRule const& rule : specs)
        {
            if (rule.Class != classId)
                continue;

            if (spec ? rule.Spec == spec && (rule.Tank == tank || !found) : rule.Default)
                found = &rule;
        }

        return found;
    }

    // A Hero's stand-in spec: its stat focus, for Hybrid Agility or Intellect with even odds.
    template <typename Rng>
    uint32 HeroSpec(Hero::StatFocus focus, Rng& rng)
    {
        if (focus == Hero::StatFocus::Hybrid)
            focus = rng.Below(2) ? Hero::StatFocus::Intellect : Hero::StatFocus::Agility;

        return Hero::FocusId(focus);
    }

    // One of the stats in the mask with even odds, 0 for an empty mask.
    template <typename Rng>
    uint32 PickStat(StatMask mask, Rng& rng)
    {
        if (!mask)
            return 0;

        for (uint32 skip = rng.Below(std::popcount(mask)); skip; --skip)
            mask &= mask - 1;

        return std::countr_zero(mask);
    }

    // The index of one of the weights, or their number when there is none to pick.
    template <typename Rng>
    std::size_t PickWeighted(std::vector<float> const& weights, Rng& rng)
    {
        float total = 0.0f;
        for (float weight : weights)
            total += weight;

        if (total <= 0.0f)
            return weights.size();

        double roll = rng.Percent() * total / 100.0;
        std::size_t last = weights.size();
        for (std::size_t i = 0; i < weights.size(); ++i)
        {
            if (weights[i] <= 0.0f)
                continue;

            last = i;
            if (roll < weights[i])
                break;

            roll -= weights[i];
        }

        return last;
    }

    // The bag being put together.
    class Contents
    {
    public:
        void Add(uint32 item, uint32 count)
        {
            if (!item || !count)
                return;

            auto itr = std::find_if(_stacks.begin(), _stacks.end(), [item](Stack const& stack)
            {
                return stack.Item == item;
            });
            if (itr != _stacks.end())
                itr->Count += count;
            else
                _stacks.push_back({ item, count });
        }

        [[nodiscard]] std::vector<Stack> const& GetStacks() const { return _stacks; }

    private:
        std::vector<Stack> _stacks;
    };

    template <typename Rng>
    bool AddSupply(Contents& bag, std::vector<Supply> const& supplies, SupplyKind kind, uint32 key, uint32 level,
        Rng& rng)
    {
        std::vector<Supply const*> rows;
        std::vector<uint32> choices;
        std::vector<float> weights;
        for (Supply const& supply : supplies)
        {
            if (supply.Kind != kind || supply.Key != key || !InRange(supply.MinLevel, supply.MaxLevel, level))
                continue;

            rows.push_back(&supply);
            if (std::find(choices.begin(), choices.end(), supply.Choice) == choices.end())
            {
                choices.push_back(supply.Choice);
                weights.push_back(supply.Weight);
            }
        }

        std::size_t const index = PickWeighted(weights, rng);
        if (index >= choices.size())
            return false;

        for (Supply const* supply : rows)
            if (supply->Choice == choices[index])
                bag.Add(supply->Item, supply->MinCount + rng.Below(supply->MaxCount - supply->MinCount + 1));

        return true;
    }

    template <typename Rng>
    void AddPotions(Contents& bag, std::vector<Supply> const& supplies, Profile const& profile, Rng& rng)
    {
        // The rows say which potion; how many depends on the player.
        auto const addPotion = [&](SupplyKind kind, uint32 count)
        {
            for (Supply const& supply : supplies)
            {
                if (supply.Kind == kind && InRange(supply.MinLevel, supply.MaxLevel, profile.Level))
                {
                    bag.Add(supply.Item, count);
                    return;
                }
            }
        };

        if (profile.Spec.Mana)
        {
            addPotion(SupplyKind::HealingPotion, MANA_USER_HEALING);
            addPotion(SupplyKind::ManaPotion, 1 + rng.Below(MAX_MANA_POTIONS));
        }
        else
            addPotion(SupplyKind::HealingPotion, MIN_POTIONS + rng.Below(MAX_POTIONS - MIN_POTIONS + 1));
    }

    template <typename Rng>
    void AddElixirs(Contents& bag, std::vector<Supply> const& supplies, BagRule const& rule, Profile const& profile,
        Rng& rng)
    {
        if (rng.Percent() < rule.FlaskChance)
        {
            uint32 const stat = profile.Spec.Tank ? uint32(ITEM_MOD_STAMINA) : PickStat(profile.Spec.Primary, rng);
            if (AddSupply(bag, supplies, SupplyKind::Flask, stat, profile.Level, rng))
                return;
        }

        AddSupply(bag, supplies, SupplyKind::BattleElixir, profile.Spec.Battle, profile.Level, rng);
        if (rule.Guardian)
            AddSupply(bag, supplies, SupplyKind::GuardianElixir, profile.Spec.Guardian, profile.Level, rng);
    }

    template <typename Rng>
    void AddBundle(Contents& bag, std::vector<Supply> const& supplies, Profile const& profile, Rng& rng)
    {
        uint32 const skill = profile.Professions.empty() ? ANY_BUNDLE[rng.Below(ANY_BUNDLE.size())]
                                                         : profile.Professions[rng.Below(profile.Professions.size())];
        AddSupply(bag, supplies, SupplyKind::Bundle, skill, profile.Level, rng);
    }

    template <typename Rng>
    void AddBonus(Contents& bag, std::vector<Supply> const& supplies, BagRule const& rule, Profile const& profile,
        Rng& rng)
    {
        float others = 0.0f;
        for (Supply const& supply : supplies)
            if (supply.Kind == SupplyKind::Bonus && supply.Key == rule.BonusKey &&
                InRange(supply.MinLevel, supply.MaxLevel, profile.Level))
                others += supply.Weight;

        if (PickWeighted({ rule.MissiveWeight, others }, rng) == 0)
            AddSupply(bag, supplies, SupplyKind::Missive, PickStat(profile.Spec.Secondary, rng), profile.Level, rng);
        else
            AddSupply(bag, supplies, SupplyKind::Bonus, rule.BonusKey, profile.Level, rng);
    }

    inline bool WearsFitting(StatItem const& item, std::vector<Worn> const& equipment)
    {
        if (!item.WornClass)
            return true;

        return std::any_of(equipment.begin(), equipment.end(), [&item](Worn const& worn)
        {
            return worn.Class == item.WornClass && (item.WornSubClassMask & (1 << worn.SubClass)) &&
                (!item.WornInventoryMask || (item.WornInventoryMask & (1 << worn.InventoryType)));
        });
    }

    // Every stat of the item must be one the spec uses. Mana regeneration counts for healers, on gems only.
    inline bool StatItemFits(StatItem const& item, StatItemKind kind, Profile const& profile)
    {
        if (item.Kind != kind || !InRange(item.MinLevel, item.MaxLevel, profile.Level))
            return false;

        StatMask wanted = profile.Spec.Primary | profile.Spec.Secondary;
        if (kind == StatItemKind::Gem && profile.Spec.Healer)
            wanted |= StatBit(ITEM_MOD_MANA_REGENERATION);

        return !(item.Stats & ~wanted) && WearsFitting(item, profile.Equipment);
    }

    template <typename Rng>
    bool AddStatItem(Contents& bag, std::vector<StatItem> const& items, StatItemKind kind, Profile const& profile,
        Rng& rng)
    {
        std::vector<uint32> fitting;
        for (StatItem const& item : items)
            if (StatItemFits(item, kind, profile))
                fitting.push_back(item.Item);

        if (fitting.empty())
            return false;

        bag.Add(fitting[rng.Below(fitting.size())], 1);
        return true;
    }

    template <typename Rng>
    void AddEnchantAndGem(Contents& bag, std::vector<StatItem> const& items, BagRule const& rule,
        Profile const& profile, Rng& rng)
    {
        double const first = rng.Percent();
        bool const enchant = first < rule.EnchantChance;
        bool const gem = rule.SingleRoll ? !enchant && first < rule.EnchantChance + rule.GemChance
                                         : rng.Percent() < rule.GemChance;
        if (enchant)
            AddStatItem(bag, items, StatItemKind::Enchant, profile, rng);

        if (gem)
            AddStatItem(bag, items, rng.Percent() < rule.MetaChance ? StatItemKind::MetaGem : StatItemKind::Gem,
                profile, rng);
    }

    constexpr bool IsArmorTypeSlot(uint32 inventoryType)
    {
        switch (inventoryType)
        {
            case INVTYPE_HEAD:
            case INVTYPE_SHOULDERS:
            case INVTYPE_CHEST:
            case INVTYPE_ROBE:
            case INVTYPE_WAIST:
            case INVTYPE_LEGS:
            case INVTYPE_FEET:
            case INVTYPE_WRISTS:
            case INVTYPE_HANDS:
                return true;
            default:
                return false;
        }
    }

    // The item's type: weapons, shields and off-hand items the spec uses, the armor type, and always cloaks, jewelry,
    // trinkets and relics (only a class that can use a relic gets here with one).
    inline bool GearTypeFits(GearItem const& gear, Profile const& profile)
    {
        if (gear.Class == ITEM_CLASS_WEAPON)
            return profile.Spec.WeaponMask & (1 << gear.SubClass);

        if (gear.Class != ITEM_CLASS_ARMOR)
            return false;

        if (IsArmorTypeSlot(gear.InventoryType))
            return gear.SubClass == profile.ArmorSubClass;

        switch (gear.InventoryType)
        {
            case INVTYPE_SHIELD:
                return profile.Spec.Shield;
            case INVTYPE_HOLDABLE:
                return profile.Spec.HeldOffhand;
            case INVTYPE_CLOAK:
            case INVTYPE_NECK:
            case INVTYPE_FINGER:
            case INVTYPE_TRINKET:
            case INVTYPE_RELIC:
                return true;
            default:
                return false;
        }
    }

    inline bool GearFits(GearItem const& gear, Profile const& profile)
    {
        StatMask const primary = gear.Stats & PRIMARY_STATS;
        if (primary && !(primary & profile.Spec.Primary))
            return false;

        if ((gear.Stats & TANK_STATS) && !profile.Spec.Tank)
            return false;

        // Mana regeneration is for the Intellect and Spirit specs.
        if ((gear.Stats & StatBit(ITEM_MOD_MANA_REGENERATION)) && !(profile.Spec.Primary & CASTER_STATS))
            return false;

        return GearTypeFits(gear, profile);
    }

    // The item level the piece competes with: the weakest item of the slots it can take, 0 for an empty one.
    inline uint32 WornItemLevel(uint32 inventoryType, std::vector<Worn> const& equipment)
    {
        auto const find = [&equipment](uint32 slot) -> Worn const*
        {
            auto itr = std::find_if(equipment.begin(), equipment.end(), [slot](Worn const& worn)
            {
                return worn.Slot == slot;
            });
            return itr != equipment.end() ? &*itr : nullptr;
        };
        auto const level = [&find](uint32 slot)
        {
            Worn const* worn = find(slot);
            return worn ? worn->ItemLevel : 0;
        };

        switch (inventoryType)
        {
            case INVTYPE_HEAD:      return level(EQUIPMENT_SLOT_HEAD);
            case INVTYPE_NECK:      return level(EQUIPMENT_SLOT_NECK);
            case INVTYPE_SHOULDERS: return level(EQUIPMENT_SLOT_SHOULDERS);
            case INVTYPE_CHEST:
            case INVTYPE_ROBE:      return level(EQUIPMENT_SLOT_CHEST);
            case INVTYPE_WAIST:     return level(EQUIPMENT_SLOT_WAIST);
            case INVTYPE_LEGS:      return level(EQUIPMENT_SLOT_LEGS);
            case INVTYPE_FEET:      return level(EQUIPMENT_SLOT_FEET);
            case INVTYPE_WRISTS:    return level(EQUIPMENT_SLOT_WRISTS);
            case INVTYPE_HANDS:     return level(EQUIPMENT_SLOT_HANDS);
            case INVTYPE_CLOAK:     return level(EQUIPMENT_SLOT_BACK);
            case INVTYPE_FINGER:    return std::min(level(EQUIPMENT_SLOT_FINGER1), level(EQUIPMENT_SLOT_FINGER2));
            case INVTYPE_TRINKET:   return std::min(level(EQUIPMENT_SLOT_TRINKET1), level(EQUIPMENT_SLOT_TRINKET2));
            case INVTYPE_RANGED:
            case INVTYPE_RANGEDRIGHT:
            case INVTYPE_THROWN:
            case INVTYPE_RELIC:     return level(EQUIPMENT_SLOT_RANGED);
            case INVTYPE_WEAPON:
            {
                // A dual wielder replaces the weaker one.
                Worn const* offhand = find(EQUIPMENT_SLOT_OFFHAND);
                uint32 const mainhand = level(EQUIPMENT_SLOT_MAINHAND);
                return offhand && offhand->Class == ITEM_CLASS_WEAPON ? std::min(mainhand, offhand->ItemLevel)
                                                                      : mainhand;
            }
            case INVTYPE_WEAPONOFFHAND:
            case INVTYPE_SHIELD:
            case INVTYPE_HOLDABLE:
            {
                // A two-hander leaves the off hand empty, but it is what the piece would replace.
                Worn const* mainhand = find(EQUIPMENT_SLOT_MAINHAND);
                if (mainhand && mainhand->InventoryType == INVTYPE_2HWEAPON && !find(EQUIPMENT_SLOT_OFFHAND))
                    return mainhand->ItemLevel;

                return level(EQUIPMENT_SLOT_OFFHAND);
            }
            default:                return level(EQUIPMENT_SLOT_MAINHAND);
        }
    }

    // One of the fitting pieces, 0 when none fits. A tank takes a piece with a tank stat while there is one, and a
    // piece better than the worn one goes before the others; random among the rest.
    template <typename Rng>
    uint32 PickGear(std::vector<GearItem> const& usable, Profile const& profile, Rng& rng)
    {
        std::vector<GearItem const*> pool;
        for (GearItem const& gear : usable)
            if (GearFits(gear, profile))
                pool.push_back(&gear);

        auto const prefer = [&pool](auto const& better)
        {
            if (std::any_of(pool.begin(), pool.end(), better))
                std::erase_if(pool, [&better](GearItem const* gear) { return !better(gear); });
        };

        if (profile.Spec.Tank)
            prefer([](GearItem const* gear) { return (gear->Stats & TANK_STATS) != 0; });

        prefer([&profile](GearItem const* gear)
        {
            return gear->ItemLevel > WornItemLevel(gear->InventoryType, profile.Equipment);
        });

        return pool.empty() ? 0 : pool[rng.Below(pool.size())]->Item;
    }

    // Everything in one bag, the pieces a full loot window must keep first. Empty when the data gives nothing.
    // `gearMissing` is set when a bag that has a gear piece got a second bundle instead.
    template <typename Rng>
    std::vector<Stack> RollBag(Tables const& tables, BagRule const& rule, Profile const& profile,
        std::vector<GearItem> const& usableGear, Rng& rng, bool& gearMissing)
    {
        Contents bag;
        uint32 const gear = rule.Gear ? PickGear(usableGear, profile, rng) : 0;
        gearMissing = rule.Gear && !gear;
        bag.Add(gear, 1);
        AddEnchantAndGem(bag, tables.StatItems, rule, profile, rng);
        AddElixirs(bag, tables.Supplies, rule, profile, rng);
        AddPotions(bag, tables.Supplies, profile, rng);
        for (uint32 i = 0; i < rule.Bundles + (gearMissing ? 1 : 0); ++i)
            AddBundle(bag, tables.Supplies, profile, rng);

        if (rng.Percent() < rule.BonusChance)
            AddBonus(bag, tables.Supplies, rule, profile, rng);

        return bag.GetStacks();
    }

    // Drops what would not fit the loot window. `maxStack(item)` is the item's stack size.
    template <typename MaxStack>
    std::vector<Stack> LimitSlots(std::vector<Stack> stacks, MaxStack const& maxStack)
    {
        uint32 free = MAX_BAG_SLOTS;
        for (Stack& stack : stacks)
        {
            uint32 const size = std::max<uint32>(maxStack(stack.Item), 1);
            stack.Count = std::min(stack.Count, free * size);
            free -= (stack.Count + size - 1) / size;
        }

        std::erase_if(stacks, [](Stack const& stack) { return !stack.Count; });
        return stacks;
    }
}

#endif

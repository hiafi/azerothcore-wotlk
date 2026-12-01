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

#ifndef AC_ITEM_BUDGET_H
#define AC_ITEM_BUDGET_H

#include "ItemTemplate.h"
#include <vector>

// Shape-based itemization system. See docs/itemization-phase-2.md (schema, pipeline, shape
// catalog, validation) and docs/archive/itemization-changes.md (server hooks, load order, debug
// commands, client patching -- still the source of truth for anything phase-2 doesn't cover,
// e.g. off-budget Stamina/Armor and weapon DPS, both unchanged by this rewrite).
//
// Items assigned in `item_itemization` store no literal stats of their own in the materialized
// ItemTemplate -- their stat line is computed from item level, slot, quality, a primary shape,
// a secondary shape, and a primary/secondary budget split, then overwritten into
// ItemTemplate::ItemStat[]/StatsCount (Damage[] for weapons, Block for shields) once, at
// startup. Everything downstream (item query packets, tooltips, the auction house, loot
// windows) reads the materialized result and has no idea this system exists.
namespace ItemBudget
{
    // Called once from ObjectMgr::LoadItemTemplates(), after the main load loop and the
    // _itemTemplateStoreFast rebuild. Loads the reference tables and itemization data,
    // validates it (logs and skips what it can't resolve), and overwrites every assigned
    // item's stats in place.
    void LoadAndApply(ItemTemplateContainer& itemTemplateStore);

    // One resolved stat allocation, for the `.item budget` debug command.
    struct AllocationDetail
    {
        uint32 StatType = 0;
        bool IsPrimary = false; // true if this rank came from the primary shape, not item_stat_cost.is_primary
        uint32 Alloc = 0;       // ten-thousandths, from the shape's distribution
        uint32 BudgetCurve = 0; // item_stat_cost.budget_curve: 1 = secondary curve, 0 = primary curve
        bool Scaled = false;    // a secondary-side rank with BudgetCurve 1: RawValue includes SecondaryRatio
        float RawValue = 0.0f;  // before rounding
        int32 RoundedValue = 0;
    };

    // Full breakdown of one item's resolved budget. Recomputed on demand from the same
    // resident reference data the startup pass used -- nothing here is cached from
    // materialization time.
    struct Breakdown
    {
        bool Found = false;
        bool Assigned = false; // false if the entry has no item_itemization row
        uint32 Entry = 0;
        uint32 PrimaryShapeId = 0;
        uint32 SecondaryShapeId = 0;
        uint32 PrimaryShare = 0; // ten-thousandths
        uint32 ItemLevel = 0;
        uint32 Quality = 0;
        uint32 InventoryType = 0;
        bool IsWeapon = false;

        float SlotMult = 0.0f;
        float QualityMult = 0.0f;
        float BudgetMult = 0.0f;     // author-set base, from item_itemization
        uint32 SocketCount = 0;
        float SocketBudgetCost = 0.0f; // SocketCount * GemValueCurve(ilvl) -- see §7.5
        uint32 SocketBonusValue = 0;    // TODO: always 0 today, see docs/itemization-phase-2.md §12 item 11
        bool IsSetPiece = false;
        float SetDiscount = 1.0f;
        int32 Budget = 0;            // curve(ilvl) * SlotMult * QualityMult * BudgetMult * SetDiscount, minus socket costs

        float PrimaryBudget = 0.0f;
        float SecondaryBudget = 0.0f; // the secondary side's budget on the primary curve, before SecondaryRatio

        // Level 60 secondary stat curve: item_budget_curve's two values at this ilvl and their ratio
        // r = CurveSecondaryBudget / CurveBudget. Each secondary-side stat with item_stat_cost.budget_curve 1 gets its
        // exact value times r, and those stats are rounded again over the item's new exact total; the random suffix
        // factor is sized from SecondaryBudget x r.
        uint32 CurveBudget = 0;
        uint32 CurveSecondaryBudget = 0;
        double SecondaryRatio = 1.0;

        int32 StaminaDelta = 0;
        int32 BaselineStamina = 0;
        int32 FinalStamina = 0;

        // Armor: off-budget like Stamina, never funded from the item's budget -- see
        // docs/archive/itemization-changes.md §9.3a. HasArmorCurve is false for items whose class/subclass
        // has no item_armor_curve entry (non-armor-class items, shields, rings/necks/trinkets)
        // -- Armor is left untouched for those, same as any unassigned item.
        bool HasArmorCurve = false;
        uint32 ArmorClass = 0;
        int32 ArmorDelta = 0;
        int32 BaselineArmor = 0;
        int32 FinalArmor = 0;

        // Block Value: off-budget like Armor, shields only -- see docs/itemization-phase-2.md
        // §7.4. HasBlockValueCurve is false for anything that isn't a shield with a matching
        // item_block_value_curve(ilvl, quality) row.
        bool HasBlockValueCurve = false;
        int32 BlockValueDelta = 0;
        int32 BaselineBlockValue = 0;
        int32 FinalBlockValue = 0;

        float DpsDelta = 0.0f;
        float BaselineDps = 0.0f;
        float FinalDps = 0.0f;
        float DmgMin = 0.0f;
        float DmgMax = 0.0f;

        // Weapon scaling WS0c: item_itemization.spell_power_per_dps (k_sp x the weapon's multiplier, written by
        // apps/dbc-tools/lib/weapon_spell_power.py). Above 0 on a weapon with a DPS curve entry: Spell Power leaves
        // the shape allocation (each side spreads the dropped share over its other stats; a Spell Power-only primary
        // hands its whole budget to the secondary side) and WeaponSpellPower = lround(SpellPowerPerDps * FinalDps)
        // is materialized as an off-budget ITEM_MOD_SPELL_POWER line after Stamina.
        float SpellPowerPerDps = 0.0f;
        bool SpellPowerStripped = false;
        bool SpellPowerBudgetToSecondary = false;
        int32 WeaponSpellPower = 0;

        int32 EffectiveBudget = 0;   // Budget minus the cost of every applicable delta, before the primary/secondary split

        // Crafting rework C4 (A1): secondary_shape_id 0 on an item with a random suffix pool means "the suffix carries
        // the secondaries". The secondary budget is left unspent here and becomes the item's suffix factor:
        // 2 * round(SecondaryBudget x SuffixRatio / 2), so each half of a 5000/5000 suffix pair is half the scaled
        // secondary budget, rounded. SuffixRatio is SecondaryRatio when every stat of the item's suffix pool rides the
        // secondary curve, else 1 (a pool with MP5, a primary or any other flag-0 stat keeps today's factor).
        bool SuffixSecondaries = false;
        double SuffixRatio = 1.0;
        uint32 SuffixFactor = 0;

        std::vector<AllocationDetail> Allocations; // primary-side ranks followed by secondary-side ranks
        int32 RoundingRemainderPoints = 0; // how many points largest-remainder distributed, over the merged list

        // Bitmask, bit i = Spells[i] (spellid_(i+1) in item_template) gets cleared at
        // materialization time -- its effect has been folded into a plain stat above instead.
        // See docs/archive/itemization-changes.md §9.8's "absorbing" an on-equip spell into the stat block.
        uint32 AbsorbedSpellSlots = 0;
    };

    // Read-only recompute for the debug command. Does not require the item to have already
    // been materialized this session.
    Breakdown ComputeBreakdown(uint32 entry);

    // Crafting rework C4 (A1): the random suffix factor of an item whose suffix carries its secondaries (see
    // Breakdown::SuffixFactor), computed once at startup. 0 for every other item: GenerateEnchSuffixFactor
    // (ItemEnchantmentMgr.cpp) then sizes the suffix from RandPropPoints as stock does.
    uint32 GetSuffixFactor(uint32 entry);

    // Custom: gear-scaling GS5 S8 - the off-budget weapon Spell Power line (Breakdown::WeaponSpellPower) this entry
    // was materialized with, 0 for every other item. Read by the hybrid spell power conversions (SpellPotency).
    int32 GetWeaponSpellPower(uint32 entry);

    // Custom: gear-scaling GS5 S9 (user ruling "main-hand only") - true for the weapon Spell Power line itself: stat
    // index statIndex of a weapon materialized with one (the line is always written last, after Stamina; a weapon
    // with that line carries no other Spell Power). Player::_ApplyItemBonuses applies nothing for it in the off hand.
    bool IsWeaponSpellPowerLine(ItemTemplate const* proto, uint8 statIndex);

    // Custom: gear-scaling GS2 D - item_weapon_dps_curve at (item level, quality, hand type), 0 when the row is
    // missing, and the hand type of an inventory type (two-hand, ranged, thrown and relic are single slot). Read by
    // SpellPotency's attack power weapon factor.
    float GetWeaponDpsCurve(uint32 itemLevel, uint32 quality, bool singleSlot);
    bool IsSingleSlotWeaponType(uint32 inventoryType);
}

#endif

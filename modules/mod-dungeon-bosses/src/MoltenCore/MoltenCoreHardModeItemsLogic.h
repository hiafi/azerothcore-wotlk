/*
 * mod-dungeon-bosses, Molten Core: the hard mode item effects of the Molten Core gear stage (HM, HANDOFF sections 20
 * and 22). The ids mirror apps/dbc-tools/source/items/molten_core_hard_mode_effects.py (the `molten_core_items`
 * reservation, hard mode slice 224680-224759). The scripts are hard_mode_items.cpp; the engine glue
 * MoltenCoreItemsEngine.h and the rules shared with the list items MoltenCoreItemsCommon.h (both FX's). The raid build
 * adds its own files to this folder: every name here carries the item, never a boss mechanic's, and the namespace is
 * MoltenCoreHardModeItems.
 *
 * Pure: no engine headers, so the host test (tests/molten_core_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, stacks,
 * radii, target caps, potencies, ratings and the thresholds (the Signet's 60 sec, the Bracers' and the Ember's 35%,
 * read from the auras' amounts). Only the hit, helpful and cooldown rules, the once-per-cast roll, the health checks,
 * the tide's pick and the ward's spell power part are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_HARD_MODE_ITEMS_LOGIC_H

#include "MoltenCoreItemsCommon.h"
#include <cstddef>
#include <cstdint>

namespace MoltenCoreHardModeItems
{
    using namespace MoltenCoreItemsCommon;

    // The spells the hard mode effects file declares (224713-224759 spare).
    IdSlice constexpr kSpellsHardModeDeclared{ 224680, 224712 };

    enum MoltenCoreHardModeItemSpells : std::uint32_t
    {
        // Ragnaros
        SPELL_SPLITTING_BLOW                = 224680,   // Equip (spell_mc_item_hm_enemy_hit)
        SPELL_SPLITTING_BLOW_STRIKE         = 224681,   // the split (spell_mc_item_hm_area_payout)
        SPELL_LIVING_METEOR                 = 224682,   // Equip (spell_mc_item_hm_enemy_hit)
        SPELL_LIVING_METEOR_IMPACT          = 224683,   // the meteor (spell_mc_item_hm_area_payout)
        SPELL_BRAND_OF_THE_SEVEN_RUNES      = 224684,   // Use (spell_mc_item_brand_of_the_seven_runes)
        SPELL_BURNING_RUNE                  = 224685,   // the Intellect rune, 7 stacks (pure data)
        SPELL_HEART_OF_THE_LIVING_FLAME     = 224686,   // Use (spell_mc_item_heart_of_the_living_flame)
        SPELL_LIVING_FLAME                  = 224687,   // the heal after 3 sec (pure data)
        SPELL_COOLED_MAGMA_HEART            = 224688,   // Use (pure data)
        SPELL_LAVA_SHIELD                   = 224689,   // the absorb (pure data)
        SPELL_LAVA_BURN                     = 224690,   // the burn (pure data)
        // Hydraxian Waterlords
        SPELL_MANTLE_OF_THE_SEVEN_BRANDS    = 224691,   // Equip (pure data)
        SPELL_SEARING_BRAND                 = 224692,   // the damage over time (pure data)
        SPELL_PURGING_FLAME_SIGNET          = 224693,   // Equip (spell_mc_item_purging_flame_signet)
        SPELL_PURGING_FLAME                 = 224694,   // the Proc Chance raise (pure data)
        SPELL_TIDECARVER                    = 224695,   // Equip, dodged or parried (pure data)
        SPELL_CARVING_TIDE                  = 224696,   // the armed tide, one charge (pure data)
        SPELL_TIDESPLASH                    = 224697,   // the splash (pure data)
        SPELL_FROZEN_EMBER                  = 224698,   // Equip, critical hits (pure data)
        SPELL_FROZEN_EMBER_SHARD            = 224699,   // the frost (pure data)
        SPELL_WATERLORDS_SCEPTER            = 224700,   // Equip (pure data)
        SPELL_WATER_BOLT                    = 224701,   // the bolt (pure data)
        SPELL_MANTLE_OF_THE_RISING_TIDE     = 224702,   // Equip (spell_mc_item_mantle_of_the_rising_tide)
        SPELL_RISING_TIDE                   = 224703,   // the heal (pure data)
        SPELL_PEARL_OF_QUENCHED_EMBERS      = 224704,   // Equip, Fire damage taken (pure data)
        SPELL_QUENCHED_EMBER                = 224705,   // the Fire shield (spell_mc_item_one_hit_shield)
        SPELL_BRACERS_OF_THE_SEVEN_EMBERS   = 224706,   // Equip (spell_mc_item_bracers_of_the_seven_embers)
        SPELL_SEVEN_EMBERS                  = 224707,   // the Dodge raise (pure data)
        SPELL_EMBERS_SPENT                  = 224708,   // the 60 sec lockout (pure data)
        SPELL_WRATH_OF_THE_FIRELORD         = 224709,   // Equip (spell_mc_item_hm_enemy_hit)
        SPELL_WRATH_OF_RAGNAROS             = 224710,   // the burst (spell_mc_item_hm_area_payout)
        SPELL_CAUTERIZING_EMBER             = 224711,   // Equip (spell_mc_item_cauterizing_ember)
        SPELL_CAUTERIZE                     = 224712,   // the shield (spell_mc_item_cauterize)
    };

    constexpr bool IsDeclared(std::uint32_t spellId)
    {
        return kSpellsHardModeDeclared.Contains(spellId);
    }

    // The tide's reach around the healed ally (the tooltip's "within 10 yd of it"; a pick radius, not spell data).
    float constexpr kRisingTideRadius = 10.0f;

    // ----------------------------------------------------------------------------------------------------------------
    // Splitting Blow, Living Meteor and Wrath of the Firelord: the proc check (DoCheckProc; the data's flags keep the
    // landed hits, the engine checks the internal cooldown before it and rolls the chance after it). The wearer's own
    // hit (never an item's spell), on an enemy a payout may reach; the filters first, then the cast's one roll: a
    // cleave or an area spell rolls for its first enemy that passes.
    constexpr bool EnemyHitRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast,
        PayoutTarget const& victim)
    {
        if (!WearersOwnCast(cast) || !PayoutReaches(victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Brand of the Seven Runes: "each spell you cast lights a rune". The data's cast-phase row reaches the check once
    // per cast; the wearer's own cast (never an item's: the Use itself, a potion), once per cast (the stamp also keeps
    // a second event of the same cast from lighting two).
    constexpr bool RuneLights(CastStamp& lit, CastStamp const& now, ProcCast const& cast)
    {
        if (!WearersOwnCast(cast))
            return false;

        return TakeRoll(lit, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heart of the Living Flame, Mantle of the Rising Tide and Cauterizing Ember: "your heals". A helpful spell of the
    // wearer's own (never an item's, never a self-only spell) on a living friendly unit, and that unit an ally the
    // payout may reach (the wearer or a player of its group or raid, never hostile or charmed); the filters first, then
    // the cast's one roll (a Chain Heal rolls for its first ally that passes).
    constexpr bool HealRolls(CastStamp& rolled, CastStamp const& now, HelpfulCast const& helpful,
        AllyTarget const& ally)
    {
        if (!IsHelpfulCast(helpful) || !AllyReaches(ally))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Purging Flame Signet (Q18 A): "an ability with a cooldown of 1 min or longer". The cast spell's base cooldown is
    // the larger of its RecoveryTime and CategoryRecoveryTime as the SpellInfo holds them (before Cooldown Haste and
    // talents); it qualifies at the threshold (the aura's amount, 60 sec) or more. A spell with no cooldown never does.
    // The raise's own limit, at most once every 60 sec, is the proc row's internal cooldown (data): the engine starts
    // it after this check passed, so only a qualifying cast spends it.
    constexpr std::uint32_t BaseCooldownMs(std::uint32_t recoveryMs, std::uint32_t categoryRecoveryMs)
    {
        return recoveryMs > categoryRecoveryMs ? recoveryMs : categoryRecoveryMs;
    }

    constexpr bool LongCooldown(std::uint32_t baseCooldownMs, std::int32_t thresholdSec)
    {
        if (thresholdSec <= 0 || baseCooldownMs == 0)
            return false;

        return static_cast<std::uint64_t>(baseCooldownMs) >= static_cast<std::uint64_t>(thresholdSec) * 1000;
    }

    // The wearer's own cast (never an item's: a Use, a potion, an engineering device), once per cast, of a spell whose
    // base cooldown qualifies.
    constexpr bool SignetFires(CastStamp& rolled, CastStamp const& now, ProcCast const& cast, std::uint32_t recoveryMs,
        std::uint32_t categoryRecoveryMs, std::int32_t thresholdSec)
    {
        if (!WearersOwnCast(cast) || !LongCooldown(BaseCooldownMs(recoveryMs, categoryRecoveryMs), thresholdSec))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The engine's Unit::HealthBelowPct: health under the share of maximum health, the share rounded down.
    constexpr bool HealthUnderPct(std::uint32_t health, std::uint32_t maxHealth, std::int32_t pct)
    {
        if (pct <= 0)
            return false;

        return static_cast<std::uint64_t>(health)
            < static_cast<std::uint64_t>(maxHealth) * static_cast<std::uint64_t>(pct) / 100;
    }

    // Bracers of the Seven Embers: a hit that leaves the wearer alive below the threshold (effect 1's amount, 35) while
    // Embers Spent is not up. A wearer already below it when the lockout ends is caught by the next hit; a killing blow
    // never fires it; the hit that fires it gets no Dodge (the proc runs after the damage).
    struct BelowThreshold
    {
        bool wearerAlive = false;
        bool belowThreshold = false;
        bool lockedOut = false;
    };

    constexpr bool EmbersFire(BelowThreshold const& state)
    {
        return state.wearerAlive && state.belowThreshold && !state.lockedOut;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cauterizing Ember: "healing a target below 35% health". The proc runs after the heal landed, so the ally's
    // health before it is its health less the heal's effective part (the overheal never counted).
    constexpr std::uint32_t HealthBeforeHeal(std::uint32_t health, std::uint32_t effectiveHeal)
    {
        return effectiveHeal >= health ? 0 : health - effectiveHeal;
    }

    // The helpful and ally rules, the ally below the threshold (effect 2's amount) before the heal; then the cast's one
    // roll.
    constexpr bool CauterizeRolls(CastStamp& rolled, CastStamp const& now, HelpfulCast const& helpful,
        AllyTarget const& ally, std::uint32_t healthBefore, std::uint32_t maxHealth, std::int32_t thresholdPct)
    {
        if (!IsHelpfulCast(helpful) || !AllyReaches(ally) || !HealthUnderPct(healthBefore, maxHealth, thresholdPct))
            return false;

        return TakeRoll(rolled, now);
    }

    // The shield's absorb: the data's amount (the potency base line) plus the generated spell power coefficient
    // (EffectBonusMultiplier) times the wearer's healing power. SCHOOL_ABSORB gets no spell power from the engine, so
    // the script adds it (the Sunken Temple Jailer's Ward). A negative healing power adds nothing.
    constexpr std::int32_t WardAbsorb(std::int32_t baseAmount, float coefficient, std::int32_t healingPower)
    {
        if (healingPower <= 0 || coefficient <= 0.0f)
            return baseAmount;

        return baseAmount + static_cast<std::int32_t>(coefficient * static_cast<float>(healingPower));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Mantle of the Rising Tide: after the data's heal on the healed ally, the same heal on "the lowest ally within 10
    // yd of it": a group or raid member the payout may reach (the wearer included), not the healed ally itself,
    // injured, within the radius of the healed ally and in its sight; the lowest health percent wins (ties keep the
    // order found).
    struct TideCandidate
    {
        AllyTarget ally;
        bool isHealed = false;          // the ally the wearer's heal landed on
        bool inRange = false;           // within kRisingTideRadius of the healed ally
        bool inSight = false;           // seen from the healed ally
        std::uint32_t health = 0;
        std::uint32_t maxHealth = 0;
    };

    constexpr bool TideHolds(TideCandidate const& candidate)
    {
        return AllyReaches(candidate.ally) && !candidate.isHealed && candidate.inRange && candidate.inSight
            && candidate.maxHealth > 0 && candidate.health < candidate.maxHealth;
    }

    // a's health percent is lower than b's (cross-multiplied, no rounding).
    constexpr bool LowerHealthPct(TideCandidate const& a, TideCandidate const& b)
    {
        return static_cast<std::uint64_t>(a.health) * b.maxHealth < static_cast<std::uint64_t>(b.health) * a.maxHealth;
    }

    // The index of the tide's second ally, or `count` when none holds.
    constexpr std::size_t PickTide(TideCandidate const* candidates, std::size_t count)
    {
        std::size_t best = count;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (!TideHolds(candidates[i]))
                continue;

            if (best == count || LowerHealthPct(candidates[i], candidates[best]))
                best = i;
        }
        return best;
    }
}

#endif

/*
 * mod-dungeon-bosses, Blackfathom Deeps: the hard mode item effects of the Blackfathom Deeps gear stage (BFDG-HM,
 * HANDOFF section 4.3): Aku'mai's Void-touched Fang, Cloak of Dark Protection and Vial of Clean Water. The ids mirror
 * apps/dbc-tools/source/items/blackfathom_deeps_hard_mode_effects.py (the `blackfathom_deeps_items` reservation, hard
 * mode slice 218800-218829; no creature, 301371 stays spare). The engine glue is blackfathom_deeps_hard_mode_items.cpp;
 * the rules shared with the list effects (the once-per-cast stamp, the item-cast check, the payout and ally filters)
 * are BlackfathomDeepsItemsCommon.h. The dungeon build adds its own files to this folder: every name here carries the
 * item, never a boss mechanic's name (Aku'mai's Shadow Seep, Dark Protection and Cleansing Pools are other things), and
 * the namespace is BlackfathomDeepsHardModeItems.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/blackfathom_deeps_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the Fang's chance and internal cooldown, Shadow
 * Seep's percent, stacks and duration, the Cloak's threshold (its Equip's effect 1 amount), the absorb and the lockout,
 * the Vial's cooldown, the pool's radius, tick and duration, the heal. Only the Fang's cast rule and roll, the Seep's
 * stack rule, the Cloak's wrap rule, the pool's ally rule and the one-wash pick are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_HARD_MODE_ITEMS_LOGIC_H

#include "BlackfathomDeepsItemsCommon.h"
#include <cstddef>
#include <cstdint>

namespace BlackfathomDeepsHardModeItems
{
    using namespace BlackfathomDeepsItemsCommon;

    // The spells the hard mode effects file declares (218808-218829 spare).
    IdSlice constexpr kSpellsHardModeDeclared{ 218800, 218807 };

    enum BlackfathomDeepsHardModeItemSpells : std::uint32_t
    {
        // Aku'mai, The Void
        SPELL_VOID_TOUCHED_FANG         = 218800,   // Void-touched Fang, Equip: the proc aura
                                                    // (spell_bfd_item_void_touched_fang)
        SPELL_SHADOW_SEEP               = 218801,   // the debuff: +1% damage from the wearer's spells a stack, up to 3
                                                    // (a percent: every tier)
        SPELL_CLOAK_OF_DARK_PROTECTION  = 218802,   // Cloak of Dark Protection, Equip: DUMMY, TAKEN_DAMAGE proc
                                                    // (spell_bfd_item_cloak_of_dark_protection)
        SPELL_DARK_PROTECTION           = 218803,   // the absorb (scaled per tier: cast the tier's copy)
        SPELL_DARKNESS_SPENT            = 218804,   // the wearer's 2 min lockout (one spell for every tier)
        SPELL_CLEAN_WATER               = 218805,   // Vial of Clean Water, Use: the marker and the pool trigger (data)
        SPELL_CLEANSING_POOL            = 218806,   // the pool (spell_bfd_item_cleansing_pool)
        SPELL_CLEANSING_POOL_TICK       = 218807,   // the tick: heal and one wash (spell_bfd_item_cleansing_pool_wash)
    };

    // A declared hard mode spell or one of its tier copies: the declared spell it stands for, else 0.
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        return BaseOfIn(kSpellsHardModeDeclared, spellId);
    }

    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // Every id of `baseId`'s family across the tiers (the base and each copy of it), for "any tier" checks. At most
    // `cap` ids are written; the count is returned.
    constexpr std::size_t TierIdsOf(std::uint32_t baseId, std::uint32_t* out, std::size_t cap)
    {
        std::size_t n = 0;
        if (n < cap)
            out[n++] = baseId;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.base == baseId && n < cap)
                out[n++] = copy.copy;

        return n;
    }

    // The hard mode ladder has four tiers (71 / 81 / 91 / 101): the base and three copies.
    std::size_t constexpr kMaxTiers = 4;

    // ----------------------------------------------------------------------------------------------------------------
    // Void-touched Fang: the proc check (DoCheckProc, before the engine's chance roll and internal cooldown). The
    // wearer's own damaging spell (never an item's), on an enemy a payout may reach; the filters first, then the cast's
    // one roll (RKG-R m2), so a refused target never spends it and a later target of the same cast that passes still
    // rolls.
    constexpr bool FangRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast, PayoutTarget const& victim)
    {
        if (!WearersOwnCast(cast) || !PayoutReaches(victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // Shadow Seep's stack rule (the engine's own stacking, Aura::ModStackAmount): each proc by the same wearer adds a
    // stack up to the cap and refreshes the duration; at the cap a proc only refreshes. Its damage share is the
    // aura's amount times the stacks, the same on every tier.
    constexpr std::uint8_t SeepStacksAfterProc(std::uint8_t stacks, std::uint8_t cap)
    {
        std::uint8_t const limit = cap == 0 ? 1 : cap;
        return stacks >= limit ? limit : static_cast<std::uint8_t>(stacks + 1);
    }

    constexpr std::int32_t SeepDamagePct(std::uint8_t stacks, std::int32_t pctPerStack)
    {
        return static_cast<std::int32_t>(stacks) * pctPerStack;
    }

    // The damage a spell of the wearer deals to the Seeped target, in percent of its unmodified hit, with another
    // MOD_DAMAGE_FROM_CASTER aura of the same wearer on it (the Haunted set's Soul Rend 205703, 5%): the engine
    // multiplies every such aura (Unit::SpellDamageBonusTaken, GetTotalAuraMultiplier), never adds them. Rounded down.
    constexpr std::int32_t FromCasterTotalPct(std::int32_t seepPct, std::int32_t otherPct)
    {
        return (100 + seepPct) * (100 + otherPct) / 100;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Cloak of Dark Protection: what the wrap check reads, after the hit has landed (the engine runs TAKEN_DAMAGE procs
    // after the damage).
    struct CloakState
    {
        bool wearerAlive = false;
        bool belowThreshold = false;    // the wearer's health below the Equip's threshold percent after the hit
        bool spent = false;             // Darkness Spent (the lockout) is up
    };

    // The engine's Unit::HealthBelowPct: health under the share of maximum health, the share rounded down.
    constexpr bool HealthUnderPct(std::uint32_t health, std::uint32_t maxHealth, std::int32_t pct)
    {
        if (pct <= 0)
            return false;

        return static_cast<std::uint64_t>(health)
            < static_cast<std::uint64_t>(maxHealth) * static_cast<std::uint64_t>(pct) / 100;
    }

    // The cloak wraps when a hit leaves the wearer alive below the threshold and the lockout is not up. A wearer who
    // was already below the threshold is wrapped too (the lockout, not the crossing, limits it to once every 2 min); a
    // killing blow never wraps it; the hit that wraps it is not absorbed (the proc runs after the damage).
    constexpr bool CloakWraps(CloakState const& state)
    {
        return state.wearerAlive && state.belowThreshold && !state.spent;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Vial of Clean Water: the pool's ally rule is the shared AreaAllyHolds (the wearer or a player of its group or
    // raid, alive, never hostile, never charmed, in sight of the pool). Each tick washes one harmful Magic, Poison or
    // Disease aura off the ally (G13 A: one a tick, whatever the wearer's class; a Curse stays).
    std::uint32_t constexpr kDispelMagic = 1;       // DispelType (SharedDefines.h)
    std::uint32_t constexpr kDispelCurse = 2;
    std::uint32_t constexpr kDispelDisease = 3;
    std::uint32_t constexpr kDispelPoison = 4;

    struct WashCandidate
    {
        bool harmful = false;           // a negative aura application on the ally
        std::uint32_t dispelType = 0;
        bool passive = false;           // never dispelled (SpellInfo::CanDispelAura)
        bool noImmunities = false;      // NO_IMMUNITIES: no dispel removes it (SpellInfo::CanDispelAura)
        bool banish = false;            // Banish: only Mass Dispel removes it (Unit::GetDispellableAuraList)
    };

    constexpr bool Washable(WashCandidate const& aura)
    {
        if (!aura.harmful || aura.passive || aura.noImmunities || aura.banish)
            return false;

        return aura.dispelType == kDispelMagic || aura.dispelType == kDispelPoison
            || aura.dispelType == kDispelDisease;
    }

    constexpr std::size_t WashableCount(WashCandidate const* auras, std::size_t count)
    {
        std::size_t n = 0;
        for (std::size_t i = 0; i < count; ++i)
            if (Washable(auras[i]))
                ++n;

        return n;
    }

    // The one wash: the `roll`-th washable aura (`roll` drawn uniformly from 0 to WashableCount - 1, as a dispel picks
    // among the eligible auras), as its index in `auras`; `count` when nothing is washable. A roll past the end wraps.
    constexpr std::size_t PickWash(WashCandidate const* auras, std::size_t count, std::size_t roll)
    {
        std::size_t const washable = WashableCount(auras, count);
        if (washable == 0)
            return count;

        std::size_t skip = roll % washable;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (!Washable(auras[i]))
                continue;

            if (skip == 0)
                return i;

            --skip;
        }
        return count;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Vial's Use and the bots (G14 A): mod-playerbots' UseTrinketAction::UseTrinket presses a positive Use only
    // when one of its effects is SPELL_EFFECT_APPLY_AURA. SpellInfo::_IsPositiveEffect: never with AURA_IS_DEBUFF; an
    // effect aimed at an enemy target is negative; a TRIGGER_SPELL effect is as positive as the spell it triggers.
    std::uint32_t constexpr kEffectApplyAura = 6;   // SpellEffects (SharedDefines.h)
    std::uint32_t constexpr kEffectTriggerSpell = 64;

    struct UseEffect
    {
        std::uint32_t effect = 0;       // 0: no effect in this slot
        bool enemyTarget = false;       // an implicit target from _IsPositiveTarget's negative list
        bool triggeredPositive = true;  // for TRIGGER_SPELL: the triggered spell reads positive
    };

    constexpr bool UseIsPositive(bool auraIsDebuff, UseEffect const* effects, std::size_t count)
    {
        if (auraIsDebuff)
            return false;

        for (std::size_t i = 0; i < count; ++i)
        {
            if (effects[i].effect == 0)
                continue;

            if (effects[i].enemyTarget)
                return false;

            if (effects[i].effect == kEffectTriggerSpell && !effects[i].triggeredPositive)
                return false;
        }
        return true;
    }

    constexpr bool BotsPressUse(bool auraIsDebuff, UseEffect const* effects, std::size_t count)
    {
        if (!UseIsPositive(auraIsDebuff, effects, count))
            return false;

        for (std::size_t i = 0; i < count; ++i)
            if (effects[i].effect == kEffectApplyAura)
                return true;

        return false;
    }
}

#endif

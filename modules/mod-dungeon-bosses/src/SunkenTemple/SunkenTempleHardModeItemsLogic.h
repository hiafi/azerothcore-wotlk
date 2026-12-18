/*
 * mod-dungeon-bosses, Sunken Temple: the hard mode item effects of the Sunken Temple gear stage (STG-HM, HANDOFF
 * section 4.3): the Shade of Eranikus, Wake the Dreamer's The Dreamer's Lid, Waking Nightmare and Shroud of the Green
 * Flight, and Atal'alarion, The Wardens Return's Seal of the First Chain, Band of the Banished, Jailer's Torc and
 * Bloodletter's Fetish. The ids mirror apps/dbc-tools/source/items/sunken_temple_hard_mode_effects.py (the
 * `sunken_temple_items` reservation, hard mode slice 223140-223179) and source/npcs/sunken_temple/hard_mode_items.py
 * (creature 301386). The engine glue is sunken_temple_hard_mode_items.cpp with STG-FX's SunkenTempleItemsEngine.h;
 * the rules shared with the list effects (the once-per-cast stamp, the item-cast check, the payout and ally filters,
 * "your helpful spells", the deferred payout's place, the helper's clock) are SunkenTempleItemsCommon.h. The dungeon
 * build adds its own files to this folder: every name here carries the item, never a boss mechanic's name (the
 * Shade's Waking Nightmare, the brood's Nightmare Whelps, Atal'alarion's Unbound and the Chain of the Atal'ai are other
 * things), and the namespace is SunkenTempleHardModeItems.
 *
 * Pure but for the generated copy table (ItemSpellCopies.h, itself pure): no engine headers, so the host test
 * (tests/sunken_temple_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the chances and internal cooldowns, the potencies,
 * the Lid's cut and raise, the threshold (the Shroud's and the Band's effect 1 amount), the cuts, the Seal's step (the
 * First Chain's amount) and its stack cap (CumulativeAura), the durations. Only the filters, the threshold check, the
 * step arithmetic, the ward's spell power and the Lid's wake are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_HARD_MODE_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include "SunkenTempleItemsCommon.h"
#include <cstdint>

namespace SunkenTempleHardModeItems
{
    using namespace SunkenTempleItemsCommon;

    // The spells the hard mode effects file declares (223159-223179 spare).
    IdSlice constexpr kSpellsHardModeDeclared{ 223140, 223158 };

    enum SunkenTempleHardModeItemSpells : std::uint32_t
    {
        // The Shade of Eranikus, Wake the Dreamer (hard mode)
        SPELL_THE_DREAMERS_LID              = 223140,   // The Dreamer's Lid, Use: the sleep and the cut
                                                        // (spell_sunk_item_the_dreamers_lid)
        SPELL_WIDE_AWAKE                    = 223141,   // the raise on waking (pure data)
        SPELL_WAKING_NIGHTMARE              = 223142,   // Waking Nightmare, Equip: PROC_TRIGGER_SPELL naming the clock
                                                        // (spell_sunk_item_waking_nightmare)
        SPELL_WAKING_NIGHTMARE_WHELP        = 223143,   // the whelp's clock on the wearer, a PERIODIC_DUMMY
                                                        // (spell_sunk_item_waking_nightmare_whelp)
        SPELL_NIGHTMARE_BOLT                = 223144,   // a bolt, the wearer's (pure data)
        SPELL_NIGHTMARE_BOLT_LOOK           = 223145,   // the bolt's look, cast by the whelp (pure data, one spell)
        SPELL_SHROUD_OF_THE_GREEN_FLIGHT    = 223146,   // Shroud of the Green Flight, Equip: the threshold
                                                        // (spell_sunk_item_shroud_of_the_green_flight)
        SPELL_FADE_INTO_THE_DREAM           = 223147,   // the Shroud's cut (pure data)
        SPELL_DREAM_SPENT                   = 223148,   // the Shroud's lockout (pure data)
        // Atal'alarion, The Wardens Return (hard mode)
        SPELL_SEAL_OF_THE_FIRST_CHAIN       = 223149,   // Seal of the First Chain, Equip: PROC_TRIGGER_SPELL -> the
                                                        // lash (spell_sunk_item_seal_of_the_first_chain)
        SPELL_LASH_OF_THE_FIRST_CHAIN       = 223150,   // the lash, raised by the steps
                                                        // (spell_sunk_item_lash_of_the_first_chain)
        SPELL_FIRST_CHAIN                   = 223151,   // the steps on the wearer (pure data)
        SPELL_BAND_OF_THE_BANISHED          = 223152,   // Band of the Banished, Equip: the threshold
                                                        // (spell_sunk_item_band_of_the_banished)
        SPELL_UNBOUND                       = 223153,   // the Band's cut (pure data)
        SPELL_BOUND_AGAIN                   = 223154,   // the Band's lockout (pure data)
        SPELL_JAILERS_TORC                  = 223155,   // Jailer's Torc, Equip: PROC_TRIGGER_SPELL -> the ward
                                                        // (spell_sunk_item_jailers_torc)
        SPELL_JAILERS_WARD                  = 223156,   // the ward's absorb (spell_sunk_item_jailers_ward)
        SPELL_BLOODLETTERS_FETISH           = 223157,   // Bloodletter's Fetish, Equip: PROC_TRIGGER_SPELL -> the bleed
                                                        // (spell_sunk_item_bloodletters_fetish)
        SPELL_BLOODLETTING                  = 223158,   // the bleed (pure data)
    };

    enum SunkenTempleHardModeItemCreatures : std::uint32_t
    {
        NPC_NIGHTMARE_WHELP                 = 301386,   // Waking Nightmare's whelp, look only (no script of its own)
    };

    constexpr bool IsDeclared(std::uint32_t spellId)
    {
        return kSpellsHardModeDeclared.Contains(spellId);
    }

    // A declared spell or one of its tier copies (the generated table). The Seal's lash is a direct melee class hit:
    // haunted_set_bonuses.cpp skips it with this check so it never consumes the Haunting Mark (INT's line).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        if (IsDeclared(spellId))
            return true;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return IsDeclared(copy.base);

        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Waking Nightmare and Seal of the First Chain: the proc check (DoCheckProc; the data's flags keep landed damaging
    // spells, and for the Seal landed swings and abilities too; the engine checks the internal cooldown before it and
    // rolls the chance after it). The wearer's own cast (never an item's), on an enemy a payout may reach; the filters
    // first, then the cast's one roll (RKG-R m2): an area spell or a cleave rolls for its first enemy that passes.
    // Blizzard's ticks are triggered casts and never reach it (the rows take no triggered spells).
    constexpr bool EnemyHitRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast,
        PayoutTarget const& victim)
    {
        if (!WearersOwnCast(cast) || !PayoutReaches(victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Dreamer's Lid: the sleep's end raises the wearer only when the sleep ran its 2 sec out (not at a death, a
    // dispel or a logout), the wearer alive and still on the map and instance it slept in. The raise is cast from the
    // wearer's event queue, never inside the removal (build LESSONS K1).
    constexpr bool LidRaises(bool expired, bool wearerAlive, bool stillThere)
    {
        return expired && wearerAlive && stillThere;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Shroud of the Green Flight and Band of the Banished (one rule, each with its own cut and lockout, G20 A).

    // The engine's Unit::HealthBelowPct: health under the share of maximum health, the share rounded down.
    constexpr bool HealthUnderPct(std::uint32_t health, std::uint32_t maxHealth, std::int32_t pct)
    {
        if (pct <= 0)
            return false;

        return static_cast<std::uint64_t>(health)
            < static_cast<std::uint64_t>(maxHealth) * static_cast<std::uint64_t>(pct) / 100;
    }

    struct BelowAThird
    {
        bool wearerAlive = false;
        bool belowThreshold = false;    // below effect 1's amount (33%) after the hit
        bool lockedOut = false;         // the item's own lockout is up
    };

    // A hit that leaves the wearer alive below the threshold, the item's own lockout not up. A wearer already below
    // the threshold is caught by the next hit (the lockout, not the crossing, limits it to once every 2 min); a killing
    // blow never fires it; the hit that fires it is not cut (the proc runs after the damage).
    constexpr bool BelowAThirdFires(BelowAThird const& state)
    {
        return state.wearerAlive && state.belowThreshold && !state.lockedOut;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Seal of the First Chain (G19 A): the lash's share of its data damage, in percent, from the wearer's First Chain
    // stacks at the lash's cast: 100% with none, then the step (the First Chain's amount, 50) for each stack, at most
    // `maxStacks` (its CumulativeAura, 3): 100 / 150 / 200 / 250%.
    constexpr std::int32_t SealBonusPct(std::int32_t stacks, std::int32_t stepPct, std::int32_t maxStacks)
    {
        if (stacks <= 0 || stepPct <= 0)
            return 100;

        std::int32_t const counted = stacks < maxStacks ? stacks : maxStacks;
        return 100 + stepPct * counted;
    }

    constexpr std::int32_t LashDamage(std::int32_t hitDamage, std::int32_t pct)
    {
        if (hitDamage <= 0 || pct <= 100)
            return hitDamage;

        return static_cast<std::int32_t>(static_cast<std::int64_t>(hitDamage) * pct / 100);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Jailer's Torc (G8 A): the proc check (DoCheckProc, after the data's internal cooldown, before its chance). A
    // helpful spell of the wearer's own (never an item's, never a self-only spell) on a living friendly unit, and that
    // unit an ally the ward may reach (the wearer or a player of its group or raid, never hostile or charmed); the
    // filters first, then the cast's one roll (a Chain Heal rolls for its first ally that passes).
    constexpr bool WardRolls(CastStamp& rolled, CastStamp const& now, HelpfulCast const& helpful,
        AllyTarget const& ally)
    {
        if (!IsHelpfulCast(helpful) || !AllyReaches(ally))
            return false;

        return TakeRoll(rolled, now);
    }

    // The ward's absorb: the data's amount (the potency base line, scaled per tier) plus the generated spell power
    // coefficient (EffectBonusMultiplier) times the wearer's healing power. SCHOOL_ABSORB gets no spell power from the
    // engine, so the script adds it, as Power Word: Shield does (the Razorfen Downs Rime Coat's CoatAbsorb). A negative
    // healing power adds nothing.
    constexpr std::int32_t WardAbsorb(std::int32_t baseAmount, float coefficient, std::int32_t healingPower)
    {
        if (healingPower <= 0 || coefficient <= 0.0f)
            return baseAmount;

        return baseAmount + static_cast<std::int32_t>(coefficient * static_cast<float>(healingPower));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bloodletter's Fetish (G18 A): a landed critical direct hit of the wearer's own attack or damaging spell (the
    // data's flags and its critical hit mask; the script checks the crit again), on an enemy a payout may reach; the
    // filters first, then the cast's one check (100%: a cleave that crits several enemies bleeds its first that
    // passes). A later crit, after the data's internal cooldown, casts the bleed again and refreshes it (no stacks).
    std::uint32_t constexpr kProcHitCritical = 0x2;     // PROC_HIT_CRITICAL (SpellMgr.h)

    constexpr bool IsCriticalHit(std::uint32_t hitMask)
    {
        return (hitMask & kProcHitCritical) != 0;
    }

    constexpr bool FetishRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast,
        PayoutTarget const& victim, std::uint32_t hitMask)
    {
        if (!IsCriticalHit(hitMask))
            return false;

        return EnemyHitRolls(rolled, now, cast, victim);
    }
}

#endif

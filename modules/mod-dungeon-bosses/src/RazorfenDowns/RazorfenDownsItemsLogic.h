/*
 * mod-dungeon-bosses, Razorfen Downs: the list item effects of the Razorfen Downs gear stage (RFDG-FX, HANDOFF section
 * 4.1): Cinder of the Quenched Idol (The Idol), Second Helping and Glutton's Cleaver (Glutton), Hand of the Coldbringer
 * and Coldrage Dagger (Amnennar the Coldbringer). The ids mirror apps/dbc-tools/source/items/razorfen_downs_effects.py
 * (the `razorfen_downs_items` reservation, list effect slice 218860-218889; no creature). The engine glue is
 * razorfen_downs_items.cpp with RazorfenDownsItemsEngine.h; the rules shared with the hard mode items are
 * RazorfenDownsItemsCommon.h. The dungeon build adds its own files to this folder: every name here carries the item,
 * never a boss mechanic's name (Amnennar's Shatter is another thing), and the namespace is RazorfenDownsItems.
 *
 * Pure: no engine headers, so the host test (tests/razorfen_downs_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, charges, durations,
 * potencies, the slow, Second Helping's threshold (its Equip's DUMMY amount). Only the hit rule, the once-per-cast
 * roll (and charge), the payout filter and the meal's below-half check are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_ITEMS_LOGIC_H

#include "RazorfenDownsItemsCommon.h"
#include <cstdint>

namespace RazorfenDownsItems
{
    using namespace RazorfenDownsItemsCommon;

    // The spells the list effects file declares (218871-218889 spare).
    IdSlice constexpr kSpellsListDeclared{ 218860, 218870 };

    enum RazorfenDownsItemSpells : std::uint32_t
    {
        // The Idol (Plaguemaw the Rotting)
        SPELL_CINDER_OF_THE_QUENCHED_IDOL   = 218860,   // Cinder of the Quenched Idol, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_rfd_item_cinder_of_the_quenched_idol, the hit proc)
        SPELL_CINDER_GOUT_OF_FLAME          = 218861,   // the gout (pure data)
        // Glutton
        SPELL_SECOND_HELPING                = 218862,   // Second Helping, Equip: DUMMY with a TAKEN proc
                                                        // (spell_rfd_item_second_helping)
        SPELL_SECOND_HELPING_MEAL           = 218863,   // the meal, a heal over time on the wearer (pure data)
        SPELL_SECOND_HELPING_FULL           = 218864,   // Full, the 2 min lockout (pure data)
        SPELL_GLUTTONS_CLEAVER              = 218867,   // Glutton's Cleaver, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_rfd_item_gluttons_cleaver, the hit proc)
        SPELL_CLEAVER_REND                  = 218868,   // the bleed (pure data)
        // Amnennar the Coldbringer
        SPELL_HAND_OF_THE_COLDBRINGER       = 218865,   // Hand of the Coldbringer, Use: a 3-charge PROC_TRIGGER_SPELL
                                                        // buff (spell_rfd_item_hand_of_the_coldbringer, the hit proc)
        SPELL_HAND_SHATTER                  = 218866,   // the Shatter (pure data)
        SPELL_COLDRAGE_DAGGER               = 218869,   // Coldrage Dagger, Equip: PROC_TRIGGER_SPELL
                                                        // (spell_rfd_item_coldrage_dagger, the hit proc)
        SPELL_COLDRAGE_FROSTBOLT            = 218870,   // the bolt and its slow (pure data)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The hit procs (one script class, registered under four names): Cinder of the Quenched Idol ("your melee and
    // ranged hits"), Glutton's Cleaver and Coldrage Dagger ("your melee hits": the proc row keeps melee only), and the
    // Hand of the Coldbringer's buff ("your damaging spells or attacks"). The proc row already keeps landed hits that
    // deal damage (an auto attack has no spell, so it is never an item's; a damage over time's application with no
    // hit never reaches the check: U12 A). The rule: the wearer's own hit (never an item's spell), on an enemy a
    // payout may reach; the filters first, then the cast's one roll (a cleave, a Multi-Shot or an Arcane Explosion
    // rolls for its first enemy that passes; each auto attack is its own attempt). For the Hand a true return is a
    // proc at 100%, so the engine spends one charge: one charge per cast. A channeled area spell whose ticks are
    // triggered casts (Blizzard's 42208) never reaches the check: triggered hits do not proc.
    constexpr bool HitCounts(ProcCast const& cast, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && PayoutReaches(victim);
    }

    constexpr bool HitProcRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast,
                                PayoutTarget const& victim)
    {
        if (!HitCounts(cast, victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Second Helping (G9 A, the Ringside Bell / Cloak of Dark Protection shape at 50%): any hit taken that leaves the
    // wearer alive below the threshold (the Equip's DUMMY amount, 50), while Full (the lockout) is not up, feeds it. A
    // wearer who was already below half is fed too (the lockout, not the crossing, limits it to once every 2 min); a
    // killing blow never feeds it; the proc runs after the damage, so the hit itself is not healed.
    struct MealState
    {
        bool wearerAlive = false;
        bool belowThreshold = false;    // HealthUnderPct of the wearer after the hit, at the Equip's threshold
        bool full = false;              // Full (the lockout) is up
    };

    constexpr bool MealServes(MealState const& state)
    {
        return state.wearerAlive && state.belowThreshold && !state.full;
    }
}

#endif

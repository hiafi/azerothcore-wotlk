/*
 * mod-dungeon-bosses, Razorfen Downs: the hard mode item effects of the Razorfen Downs gear stage (RFDG-HM, HANDOFF
 * section 4.3): Amnennar the Coldbringer's Longclimb Greaves, Rimeblade of the Coldbringer and Shroud of the Frost
 * Spectre (The Long Cold). The ids mirror apps/dbc-tools/source/items/razorfen_downs_hard_mode_effects.py (the
 * `razorfen_downs_items` reservation, hard mode slice 218890-218914; no creature, 301376 stays spare). The engine glue
 * is razorfen_downs_hard_mode_items.cpp with the shared RazorfenDownsItemsEngine.h; the rules shared with the list
 * effects (the once-per-cast stamp, the item-cast check, the payout, area and ally filters, "your helpful spells") are
 * RazorfenDownsItemsCommon.h. The dungeon build adds its own files to this folder: every name here carries the item,
 * never a boss mechanic's name (the spectres' Frost Nova, Amnennar's Frozen and Deepening Cold are other things), and
 * the namespace is RazorfenDownsHardModeItems.
 *
 * Pure: no engine headers, so the host test (tests/razorfen_downs_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the Greaves's cut (its Equip's effect 1 amount), the
 * Rimeblade's internal cooldown, the nova's damage, radius and cap, the Shroud's chance and cooldown, the coat's
 * absorb and duration. Only the slow cut and its bookkeeping, the Rimeblade's crit rule and splash filter, the Shroud's
 * helpful-spell and ally rule and the coat's spell power part are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_HARD_MODE_ITEMS_LOGIC_H

#include "RazorfenDownsItemsCommon.h"
#include <cstdint>

namespace RazorfenDownsHardModeItems
{
    using namespace RazorfenDownsItemsCommon;

    // The spells the hard mode effects file declares (218895-218914 spare).
    IdSlice constexpr kSpellsHardModeDeclared{ 218890, 218894 };

    enum RazorfenDownsHardModeItemSpells : std::uint32_t
    {
        // Amnennar the Coldbringer, The Long Cold
        SPELL_LONGCLIMB_GREAVES         = 218890,   // Longclimb Greaves, Equip: PERIODIC_DUMMY, amount = the cut
                                                    // (spell_rfd_item_longclimb_greaves; one spell for every tier)
        SPELL_RIMEBLADE_OF_THE_COLDBRINGER = 218891, // Rimeblade, Equip: PROC_TRIGGER_SPELL -> the nova
                                                    // (spell_rfd_item_rimeblade_of_the_coldbringer)
        SPELL_RIMEBLADE_FROST_NOVA      = 218892,   // the nova: the struck enemy and half to up to 5 others
                                                    // (spell_rfd_item_rimeblade_nova)
        SPELL_SHROUD_OF_THE_FROST_SPECTRE = 218893, // Shroud, Equip: PROC_TRIGGER_SPELL -> the coat
                                                    // (spell_rfd_item_shroud_of_the_frost_spectre)
        SPELL_RIME_COAT                 = 218894,   // the coat: an absorb on spell power (spell_rfd_item_rime_coat)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Longclimb Greaves (G2 A, user 2026-12-12): every movement slow on the wearer is `cutPct` weaker. The engine moves
    // a unit at its strongest SPELL_AURA_MOD_DECREASE_SPEED amount (Unit::UpdateSpeed), so the script rescales each
    // such effect's amount (AuraEffect::ChangeAmount reruns UpdateSpeed) and keeps a record per effect to tell its own
    // cut from an engine recalculation.

    // A slow aura effect the Greaves may cut: a negative SPELL_AURA_MOD_DECREASE_SPEED amount (a positive amount is no
    // slow; GetMaxNegativeAuraModifier skips it), on an aura the wearer owns alone (a unit aura the wearer owns, not an
    // area aura). A dynamic object's ground zone or another unit's area aura shares one amount with every unit it
    // reaches: cutting it would weaken it for all of them, so it is left alone (STAGE-RFDG-HM report, HM-Q1).
    struct SlowEffect
    {
        bool decreaseSpeed = false;     // SPELL_AURA_MOD_DECREASE_SPEED
        std::int32_t amount = 0;
        bool unitAura = false;          // Aura::GetType() == UNIT_AURA_TYPE
        bool ownedByWearer = false;     // Aura::GetOwner() == the wearer
        bool area = false;              // Aura::IsArea(): applied to the units around its owner
    };

    constexpr bool GreavesCut(SlowEffect const& slow)
    {
        return slow.decreaseSpeed && slow.amount < 0 && slow.unitAura && slow.ownedByWearer && !slow.area;
    }

    // The cut amount: a slow `cutPct` weaker, rounded toward no slow (a 50% slow at 30% becomes 35%, a 3% stack total
    // of 30% becomes 21%, a 3% slow 2%). A positive amount (no slow) and a cut outside 1-100 leave it as it is.
    constexpr std::int32_t CutSlowAmount(std::int32_t amount, std::int32_t cutPct)
    {
        if (amount >= 0 || cutPct <= 0)
            return amount;

        std::int32_t const keep = cutPct >= 100 ? 0 : 100 - cutPct;
        return static_cast<std::int32_t>(static_cast<std::int64_t>(amount) * keep / 100);
    }

    // What the script last did to one slow effect (the aura's caster, spell and effect index key it in the script).
    struct SlowRecord
    {
        bool valid = false;
        std::int32_t uncut = 0;         // the engine's amount before the cut
        std::int32_t written = 0;       // the cut amount the script wrote
        std::uint8_t stacks = 0;        // the aura's stack count when it wrote it
    };

    constexpr SlowRecord RecordCut(std::int32_t uncut, std::int32_t written, std::uint8_t stacks)
    {
        return SlowRecord{ true, uncut, written, stacks };
    }

    // How an effect's amount reads against its record:
    //   Held    the script's cut is still in place (same stacks, the amount it wrote);
    //   Scaled  the stack count changed while the caster was gone: Aura::SetStackAmount then scales the current amount
    //           by new / old stacks instead of recalculating it, so the cut is still in it (the record follows);
    //   Fresh   the engine recalculated it (a new aura, a stack added or taken, a refresh, a dispel of one stack), or
    //           there is no record: the amount is uncut and the script cuts it.
    enum class SlowSeen : std::uint8_t
    {
        Fresh,
        Held,
        Scaled,
    };

    // The engine's casterless rescale (Aura::SetStackAmount): the amount times the new stacks over the old.
    constexpr std::int32_t ScaledByStacks(std::int32_t amount, std::uint8_t stacks, std::uint8_t oldStacks)
    {
        if (oldStacks == 0)
            return amount;

        return static_cast<std::int32_t>(static_cast<std::int64_t>(amount) * stacks / oldStacks);
    }

    constexpr SlowSeen ReadSlow(SlowRecord const& record, std::int32_t amount, std::uint8_t stacks, bool casterPresent)
    {
        if (!record.valid)
            return SlowSeen::Fresh;

        if (stacks == record.stacks && amount == record.written)
            return SlowSeen::Held;

        if (!casterPresent && stacks != record.stacks && record.stacks != 0
            && amount == ScaledByStacks(record.written, stacks, record.stacks))
            return SlowSeen::Scaled;

        return SlowSeen::Fresh;
    }

    // A Scaled record follows the engine's rescale: both amounts by new / old stacks.
    constexpr SlowRecord Rescaled(SlowRecord const& record, std::int32_t amount, std::uint8_t stacks)
    {
        return RecordCut(ScaledByStacks(record.uncut, stacks, record.stacks), amount, stacks);
    }

    // The amount an effect goes back to when the Greaves come off: the uncut amount for a cut still in place (rescaled
    // for a casterless stack change), else the amount as it is (the engine has already recalculated it uncut).
    constexpr std::int32_t RestoredAmount(SlowRecord const& record, SlowSeen seen, std::int32_t amount,
        std::uint8_t stacks)
    {
        switch (seen)
        {
            case SlowSeen::Held:
                return record.uncut;
            case SlowSeen::Scaled:
                return ScaledByStacks(record.uncut, stacks, record.stacks);
            case SlowSeen::Fresh:
            default:
                return amount;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rimeblade of the Coldbringer (G12 A): the proc check (DoCheckProc; the data's flags keep landed damaging spells,
    // no periodic tick, no wand shot; its hit mask keeps crits only; then its 6 sec internal cooldown). The wearer's
    // own spell (never an item's) whose direct hit crit, on an enemy a payout may reach; the filters first, then the
    // cast's one check (RKG-R m2): an area spell that crits on several enemies sets off one nova, on its first enemy
    // that passes. A channeled area spell whose ticks are triggered casts (Blizzard's 42208) sets off none.
    constexpr bool RimebladeSetsOff(CastStamp& rolled, CastStamp const& now, ProcCast const& cast, bool critical,
        PayoutTarget const& victim)
    {
        if (!WearersOwnCast(cast) || !critical || !PayoutReaches(victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // The nova's half to the others: an enemy the area rule keeps (the payout rule and in sight of the struck enemy:
    // the spell ignores line of sight, so the engine's own check from the wearer is skipped), never the struck enemy
    // itself (it takes the full nova from effect 1). At most the spell's MaxTargets (5), the nearest first.
    constexpr bool NovaSplashHolds(PayoutTarget const& enemy, bool isStruckEnemy, bool inSightOfStruckEnemy)
    {
        return !isStruckEnemy && AreaEnemyHolds(enemy, inSightOfStruckEnemy);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Shroud of the Frost Spectre (G4 A, G13 A): the proc check (DoCheckProc, before the data's 25% and 10 sec internal
    // cooldown). A helpful spell of the wearer's own (never an item's, never a self-only spell) on a living friendly
    // unit, and that unit an ally the coat may reach (the wearer or a player of its group or raid, alive, never hostile
    // or charmed); the filters first, then the cast's one roll (a Chain Heal rolls for its first such ally).
    constexpr bool ShroudRolls(CastStamp& rolled, CastStamp const& now, HelpfulCast const& helpful,
        AllyTarget const& ally)
    {
        if (!IsHelpfulCast(helpful) || !AllyReaches(ally))
            return false;

        return TakeRoll(rolled, now);
    }

    // The coat's absorb: the data's amount (the potency base line, scaled per tier) plus the generated spell power
    // coefficient (EffectBonusMultiplier) times the wearer's healing power. SCHOOL_ABSORB gets no spell power from the
    // engine (.agents/docs/systems/potency.md), so the script adds it, as Power Word: Shield does. A negative healing
    // power adds nothing.
    constexpr std::int32_t CoatAbsorb(std::int32_t baseAmount, float coefficient, std::int32_t healingPower)
    {
        if (healingPower <= 0 || coefficient <= 0.0f)
            return baseAmount;

        return baseAmount + static_cast<std::int32_t>(coefficient * static_cast<float>(healingPower));
    }
}

#endif

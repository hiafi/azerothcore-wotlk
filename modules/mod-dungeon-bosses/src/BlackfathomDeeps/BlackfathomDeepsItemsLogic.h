/*
 * mod-dungeon-bosses, Blackfathom Deeps: the list item effects of the Blackfathom Deeps gear stage (BFDG-FX, HANDOFF
 * section 4.1): Geyser Stone (Ghamoo-ra), Darkwater Talwar (Lady Sarevess), Puffer Bladder (Gelihast), Twilight
 * Dreamstone (Twilight Lord Kelris), Bite of Serra'kis (Old Serra'kis), Strike of the Hydra and Fang of Aku'mai
 * (Aku'mai). The ids mirror apps/dbc-tools/source/items/blackfathom_deeps_effects.py (the `blackfathom_deeps_items`
 * reservation, list effect slice 218760-218799; no creature). The engine glue is blackfathom_deeps_items.cpp; the
 * rules shared with the hard mode items are BlackfathomDeepsItemsCommon.h. The dungeon build adds its own files to
 * this folder: every name here carries the item, never a boss mechanic's name (Kelris's Lucid and Aku'mai's Corrosion
 * are other things), and the namespace is BlackfathomDeepsItems.
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/blackfathom_deeps_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: chances, internal cooldowns, durations, potencies,
 * radii, target caps, the stacks, the rating, the Puffer's fuse (its Use's DUMMY amount). Only the helpful and melee
 * cast rules, the once-per-cast roll, the payout and ally filters, the geyser's most-injured order, the fuse's landing
 * spot and timing are script rules.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_ITEMS_LOGIC_H

#include "BlackfathomDeepsItemsCommon.h"
#include <array>
#include <cstddef>
#include <cstdint>

namespace BlackfathomDeepsItems
{
    using namespace BlackfathomDeepsItemsCommon;

    // The spells the list effects file declares (218773-218799 spare).
    IdSlice constexpr kSpellsListDeclared{ 218760, 218772 };

    enum BlackfathomDeepsItemSpells : std::uint32_t
    {
        // Ghamoo-ra
        SPELL_GEYSER_STONE              = 218760,   // Geyser Stone, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_bfd_item_geyser_stone)
        SPELL_GEYSER                    = 218761,   // the area heal at the target's spot (spell_bfd_item_geyser)
        // Lady Sarevess
        SPELL_DARKWATER_TALWAR          = 218762,   // Darkwater Talwar, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_bfd_item_darkwater_talwar, the melee proc script)
        SPELL_DARKWATER_SHADOW_BOLT     = 218763,   // the bolt (pure data)
        // Gelihast
        SPELL_THROW_PUFFERFISH          = 218764,   // Puffer Bladder, Use (spell_bfd_item_puffer_bladder)
        SPELL_PUFFERFISH_BURST          = 218765,   // the burst at the spot (spell_bfd_item_pufferfish_burst)
        // Twilight Lord Kelris
        SPELL_LUCID                     = 218766,   // Twilight Dreamstone, Use: Crit rating (pure data)
        // Old Serra'kis
        SPELL_BITE_OF_SERRAKIS          = 218767,   // Bite of Serra'kis, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_bfd_item_bite_of_serrakis, the melee proc script)
        SPELL_SERRAKIS_POISON           = 218768,   // the poison (pure data)
        // Aku'mai
        SPELL_STRIKE_OF_THE_HYDRA       = 218769,   // Strike of the Hydra, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_bfd_item_strike_of_the_hydra, the melee proc script)
        SPELL_HYDRA_CORROSIVE_POISON    = 218770,   // the poison (pure data)
        SPELL_FANG_OF_AKUMAI            = 218771,   // Fang of Aku'mai, Equip: PROC_TRIGGER_SPELL
                                                    // (spell_bfd_item_fang_of_akumai, the melee proc script)
        SPELL_CORRODE                   = 218772,   // the stacking poison (pure data)
    };

    // The declared spell `spellId` copies (itself when declared here), else 0.
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        return BaseOfIn(kSpellsListDeclared, spellId);
    }

    // Every list effect spell, a base id or one of its tier copies (a Haunting Mark style skip asks it).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        return BaseOf(spellId) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // "Your helpful spells" (Systems.md section 5, user 2026-12-09; G4 A; the healer trinkets' rule, copied): a landed
    // positive spell the wearer itself cast (never an item's), the wearer alive, on a living friendly unit (the wearer
    // included), and not a self-only spell. The proc flags already keep landed positive magic and none class casts;
    // periodic ticks and triggered spells never reach the check (no TRIGGERED_CAN_PROC).

    // Self-only: every present effect's implicit targets are none or TARGET_UNIT_CASTER (a seal, a form, a mount,
    // tracking, a self-only buff). One effect that can take another unit makes the spell count, also when it is cast
    // on the wearer (a Flash Heal on yourself counts).
    std::uint32_t constexpr kTargetNone = 0;            // SharedDefines.h Targets
    std::uint32_t constexpr kTargetUnitCaster = 1;      // TARGET_UNIT_CASTER
    std::size_t constexpr kMaxSpellEffects = 3;

    struct EffectTargets
    {
        bool present = false;
        std::uint32_t targetA = kTargetNone;
        std::uint32_t targetB = kTargetNone;
    };

    constexpr bool IsCasterOnlyTarget(std::uint32_t target)
    {
        return target == kTargetNone || target == kTargetUnitCaster;
    }

    constexpr bool IsSelfOnlySpell(std::array<EffectTargets, kMaxSpellEffects> const& effects)
    {
        bool any = false;
        for (EffectTargets const& effect : effects)
        {
            if (!effect.present)
                continue;

            any = true;
            if (!IsCasterOnlyTarget(effect.targetA) || !IsCasterOnlyTarget(effect.targetB))
                return false;
        }
        return any;
    }

    struct HelpfulCast
    {
        ProcCast cast;                  // the wearer's own cast, never an item's
        bool selfOnlySpell = false;     // IsSelfOnlySpell of the cast spell
        bool targetExists = false;
        bool targetAlive = false;
        bool targetFriendly = false;    // the wearer itself, or a unit friendly to it
    };

    constexpr bool IsHelpfulCast(HelpfulCast const& helpful)
    {
        return WearersOwnCast(helpful.cast) && !helpful.selfOnlySpell && helpful.targetExists && helpful.targetAlive
            && helpful.targetFriendly;
    }

    // Geyser Stone's proc check (DoCheckProc, before the engine's chance roll): the helpful rule first, then the
    // cast's one roll (a Chain Heal rolls for its first ally that passes).
    constexpr bool GeyserStoneRolls(CastStamp& rolled, CastStamp const& now, HelpfulCast const& helpful)
    {
        if (!IsHelpfulCast(helpful))
            return false;

        return TakeRoll(rolled, now);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Geyser's area (OnObjectAreaTargetSelect): the allies AllyReaches keeps (the engine's own area check already
    // holds the radius and the sight from the spot), then the most injured first, at most the spell's MaxTargets (5,
    // sized for 3). The engine trims to MaxAffectedTargets after the filter, so the 5 kept all heal.
    constexpr bool GeyserHolds(AllyTarget const& ally)
    {
        return AllyReaches(ally);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The melee procs (Darkwater Talwar, Bite of Serra'kis, Strike of the Hydra, Fang of Aku'mai; one script class):
    // the wearer's own landed melee swing or ability (the data keeps landed melee hits with damage; an auto attack has
    // no spell, so it is never an item's) on an enemy a payout may reach; the filters first, then the cast's one roll
    // (a cleave or a Whirlwind poisons one enemy; each auto attack is its own attempt).
    constexpr bool MeleeProcCounts(ProcCast const& cast, PayoutTarget const& victim)
    {
        return WearersOwnCast(cast) && PayoutReaches(victim);
    }

    constexpr bool MeleeProcRolls(CastStamp& rolled, CastStamp const& now, ProcCast const& cast,
                                  PayoutTarget const& victim)
    {
        if (!MeleeProcCounts(cast, victim))
            return false;

        return TakeRoll(rolled, now);
    }

    // Corrode (pure data, the engine's stack rule; written here for the host test): CumulativeAura 3, so a proc by the
    // same wearer adds one stack up to the cap and refreshes the whole duration; each tick deals the stack amount
    // times the stacks (AuraEffect::CalculateAmount multiplies a periodic damage amount by the stack count).
    constexpr std::uint8_t CorrodeStacksAfterProc(std::uint8_t stacks, std::uint8_t cap)
    {
        std::uint8_t const limit = cap == 0 ? 1 : cap;
        return stacks >= limit ? limit : static_cast<std::uint8_t>(stacks + 1);
    }

    constexpr std::int32_t CorrodeTick(std::int32_t perStack, std::uint8_t stacks)
    {
        return perStack * static_cast<std::int32_t>(stacks);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Puffer Bladder

    // G8 A: the Use needs the wearer's hostile target alive, attackable, in combat, not under a breakable crowd
    // control and not on a player's side (the spell's own range, 30 yd, checks the distance); a target a payout may
    // not reach refuses the Use (the cooldown is not spent). A Nature-immune target refuses it too: the burst is
    // Nature, so a lone immune target would take the throw and the 2 min cooldown for nothing (BFDG-R N7).
    constexpr bool PufferAccepts(PayoutTarget const& target, bool natureImmune)
    {
        return PayoutReaches(target) && !natureImmune;
    }

    // Where the burst goes off: the target's position when the fish lands (the Use's hit), kept by value (it never
    // follows the target; the target's death or departure after the landing changes nothing).
    struct PufferSpot
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // The fuse: the Use's DUMMY amount in seconds (2, the doc), never under one update; the doc's 2 sec when the
    // amount is missing.
    std::int32_t constexpr kPufferFuseFallbackSec = 2;
    std::uint32_t constexpr kPufferFuseMinMs = 100;

    constexpr std::uint32_t PufferFuseMs(std::int32_t amountSec)
    {
        std::int32_t const sec = amountSec > 0 ? amountSec : kPufferFuseFallbackSec;
        std::uint32_t const ms = static_cast<std::uint32_t>(sec) * 1000u;
        return ms < kPufferFuseMinMs ? kPufferFuseMinMs : ms;
    }

    // At the fuse's end (the wearer's event queue): the wearer is still in the world, alive and on the map instance it
    // threw from; else nothing bursts.
    struct FuseStart
    {
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
    };

    struct FuseEnd
    {
        bool wearerInWorld = false;
        bool wearerAlive = false;
        std::uint32_t wearerMapId = 0;
        std::uint32_t wearerInstanceId = 0;
    };

    constexpr bool PufferBursts(FuseStart const& start, FuseEnd const& now)
    {
        return now.wearerInWorld && now.wearerAlive && now.wearerMapId == start.mapId
            && now.wearerInstanceId == start.instanceId;
    }

    // The burst's area (OnObjectAreaTargetSelect): enemies a payout may reach that the spot can see (the spell ignores
    // line of sight, so the engine's own check from the wearer is skipped); the engine then keeps MaxTargets (5) of
    // them at random.
    constexpr bool PufferBurstHolds(PayoutTarget const& enemy, bool inSightOfSpot)
    {
        return AreaEnemyHolds(enemy, inSightOfSpot);
    }
}

#endif

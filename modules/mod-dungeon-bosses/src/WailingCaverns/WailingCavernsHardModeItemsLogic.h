/*
 * mod-dungeon-bosses, Wailing Caverns: the hard mode item effects (the Wailing Caverns gear stage, WCG-HM, HANDOFF
 * section 4.3): Mutanus the Devourer's Fragment of Nightmare, The Devourer's Maw and Waking Light. The ids mirror
 * apps/dbc-tools/source/items/wailing_caverns_hard_mode_effects.py (the `wailing_caverns_items` reservation: spells
 * 218560-218659, of which the hard mode items take 218605-218634; creatures 301360-301364, none used here). The engine
 * glue is wailing_caverns_hard_mode_items.cpp. The dungeon build adds its own files to this folder: every name here
 * carries the item, never a boss mechanic's name (the build's Fragment of Nightmare creature and Fed buff are other
 * things with the same names).
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host test
 * (tests/wailing_caverns_hard_mode_items_test.cpp) includes it.
 *
 * Every number a tooltip shows lives in the spell data, not here: the fragment's wait and circle, the burst's damage,
 * the Devour heal, Fed's percent, duration and stack cap, Waking Light's dispel. Only the once-per-cast stamp, the
 * payout and burst rules, the fragment's fuse and Fed's stacking rule are script logic.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_HARD_MODE_ITEMS_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_HARD_MODE_ITEMS_LOGIC_H

#include "ItemSpellCopies.h"
#include <cstddef>
#include <cstdint>

namespace WailingCavernsHardModeItems
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `wailing_caverns_items` (the Wailing Caverns gear stage); the copies of the scaled effects
    // mint from the `item_spell_copy` block, never from here.
    IdSlice constexpr kSpellsWailingCavernsItems{ 218560, 218659 };
    IdSlice constexpr kSpellsHardMode{ 218605, 218634 };
    IdSlice constexpr kCreaturesWailingCavernsItems{ 301360, 301364 };

    // The spells the hard mode effects file declares (218612-218634 spare).
    IdSlice constexpr kDeclaredSpells{ 218605, 218611 };

    enum WailingCavernsHardModeItemSpells : std::uint32_t
    {
        // Mutanus the Devourer, Wake Him All at Once
        SPELL_FRAGMENT_OF_NIGHTMARE     = 218605,   // Fragment of Nightmare, Equip: the proc aura
                                                    // (spell_wc_item_fragment_of_nightmare)
        SPELL_FRAGMENT_LOOK             = 218606,   // the torn fragment's ground look; its duration is the wait
                                                    // (spell_wc_item_fragment_of_nightmare_look)
        SPELL_NIGHTMARE_BURST           = 218607,   // the burst at the spot (potency, scaled per tier;
                                                    // spell_wc_item_nightmare_burst)
        SPELL_DEVOURERS_MAW             = 218608,   // The Devourer's Maw, Equip: the proc aura
                                                    // (spell_wc_item_devourers_maw)
        SPELL_DEVOUR                    = 218609,   // the heal on the wearer (potency, scaled per tier)
        SPELL_FED                       = 218610,   // +2% damage done a stack, up to 3 (a percent: every tier)
        SPELL_WAKING_LIGHT              = 218611,   // Waking Light, Use: the dispel (pure data, one spell for every
                                                    // tier)
    };

    // Every spell the hard mode effects file declares.
    constexpr bool IsDeclared(std::uint32_t spellId)
    {
        return kDeclaredSpells.Contains(spellId);
    }

    // A declared spell or one of its tier copies (the generated table).
    constexpr bool IsItemSpell(std::uint32_t spellId)
    {
        if (IsDeclared(spellId))
            return true;
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return IsDeclared(copy.base);
        return false;
    }

    // The declared spell a base id or a tier copy stands for (itself when it is no copy).
    constexpr std::uint32_t BaseOf(std::uint32_t spellId)
    {
        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return copy.base;
        return spellId;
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
    // One roll per cast (Systems.md section 5): every target a cast reaches raises its own proc event; the first one
    // rolls, the others are refused. A cast is known by its Spell object, spell id and cast count (Spell::m_cast_count)
    // and its moment: a delayed (traveling) spell's launch moment (Spell::GetDelayStart, the same for every target it
    // reaches later), else the game time of the update the immediate spell hits in. An event without a spell (an auto
    // attack) has a null `spell`: every swing is its own attempt. The scripts record the stamp in DoCheckProc, which
    // the engine runs before the chance roll and the internal cooldown's start (the Zul'Gurub CastStamp).
    struct CastStamp
    {
        void const* spell = nullptr;
        std::uint32_t spellId = 0;
        std::uint8_t castCount = 0;
        std::uint64_t moment = 0;
    };

    constexpr std::uint64_t CastMoment(std::uint64_t delayStart, std::uint64_t nowMs)
    {
        return delayStart != 0 ? delayStart : nowMs;
    }

    constexpr bool SameCast(CastStamp const& last, CastStamp const& now)
    {
        return now.spell != nullptr && last.spell == now.spell && last.spellId == now.spellId
            && last.castCount == now.castCount && last.moment == now.moment;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The enemy a damage payout lands on (the fragment's target at the proc, each enemy the burst reaches): alive,
    // attackable by the wearer, already in combat (a bonus never pulls), not under a crowd control that damage breaks,
    // never a player or a unit a player controls (a PvE hard mode item: nothing in duels or battlegrounds).
    struct PayoutTarget
    {
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
        bool playerSide = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.alive && victim.attackable && victim.inCombat && !victim.breakableCrowdControl
            && !victim.playerSide;
    }

    // The burst picker: an enemy inside the burst's circle (the engine's area search) is hit when it passes the payout
    // rule and sees the spot. The burst ignores the wearer's line of sight (the wearer may be far away, or dead), so
    // the spot's sight is the only one that counts (Stockade m1).
    constexpr bool BurstHits(PayoutTarget const& enemy, bool inSightOfSpot)
    {
        return PayoutReaches(enemy) && inSightOfSpot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fragment's fuse: the spot is the target's position at the proc, kept by value (it never follows the target).
    // When the wait ends, the wearer bursts it at that spot if the wearer is still in the world on the map instance the
    // fragment was torn in. The target's death or departure and the wearer's death change nothing (the burst is
    // castable while dead: the Thandol Blast precedent); a wearer gone from the world or on another map never bursts.
    struct FragmentSpot
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct FragmentFuse
    {
        FragmentSpot spot;
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
    };

    struct FuseEnd
    {
        bool wearerInWorld = false;
        std::uint32_t wearerMapId = 0;
        std::uint32_t wearerInstanceId = 0;
        bool wearerAlive = false;       // for the log only: a dead wearer still bursts
    };

    constexpr bool FragmentBursts(FragmentFuse const& fuse, FuseEnd const& end)
    {
        return end.wearerInWorld && end.wearerMapId == fuse.mapId && end.wearerInstanceId == fuse.instanceId;
    }

    // The fuse's wait: the look's duration (the spell data's number), or the doc's 3 sec when the look has none.
    std::int32_t constexpr kFragmentFallbackWaitMs = 3000;

    constexpr std::int32_t FragmentWaitMs(std::int32_t lookDurationMs)
    {
        return lookDurationMs > 0 ? lookDurationMs : kFragmentFallbackWaitMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Devourer's Maw: a landed melee hit rolls once per cast, from a living wearer, never on a player side victim.
    struct DevourRoll
    {
        bool hasVictim = false;
        bool victimIsWearer = false;
        bool wearerAlive = false;
        bool victimPlayerSide = false;
    };

    constexpr bool DevourMayRoll(DevourRoll const& roll)
    {
        return roll.hasVictim && !roll.victimIsWearer && roll.wearerAlive && !roll.victimPlayerSide;
    }

    // Fed's stacking (the engine's Aura::ModStackAmount for a stacking aura recast by the same caster): each Devour
    // adds one stack up to the cap (the spell's CumulativeAura) and refreshes the duration, at the cap too. A cap of 0
    // reads as an aura that does not stack (one stack).
    constexpr std::uint8_t FedStacksAfterDevour(std::uint8_t stacks, std::uint8_t cap)
    {
        std::uint8_t const limit = cap == 0 ? 1 : cap;
        return stacks >= limit ? limit : static_cast<std::uint8_t>(stacks + 1);
    }

    constexpr bool FedRefreshesOnDevour(std::uint8_t /*stacks*/, std::uint8_t /*cap*/)
    {
        return true;
    }

    // Fed's damage done in percent for `stacks` stacks of `perStackPct` (the aura's amount times its stacks).
    constexpr std::int32_t FedDamagePct(std::uint8_t stacks, std::int32_t perStackPct)
    {
        return static_cast<std::int32_t>(stacks) * perStackPct;
    }
}

#endif

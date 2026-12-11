/*
 * mod-dungeon-bosses, Blackfathom Deeps: the pure rules every item effect of the Blackfathom Deeps gear stage shares
 * (BFDG-FX writes it, HANDOFF section 4.1; the list effects BlackfathomDeepsItemsLogic.h and the hard mode effects
 * BlackfathomDeepsHardModeItemsLogic.h both include it, so neither copies these rules: RKG-R nit 4). The namespace is
 * BlackfathomDeepsItemsCommon; every name here is an item rule, never a boss mechanic's (the dungeon build adds its
 * own files to this folder later).
 *
 *   - IdSlice and BaseOfIn: an id range, and the declared spell a tier copy stands for (the generated table).
 *   - CastStamp, CastMoment, SameCast, TakeRoll: one roll per cast (Systems.md section 5).
 *   - ProcCast, WearersOwnCast: the wearer's own cast, never an item's (RKG-R nit 10: a Use, a grenade).
 *   - PayoutTarget, PayoutReaches, AreaEnemyHolds: the enemy a damage payout may reach (in combat, no breakable crowd
 *     control, never player side), and an area payout's check with the sight from its spot (Stockade m1).
 *   - AllyTarget, AllyReaches, AreaAllyHolds, MoreInjured: the ally an area heal may reach (the wearer or a player of
 *     its group or raid, alive, never hostile, never mind-controlled) and the most injured first.
 *   - CappedCount: an area payout's target cap (AoE trinkets: 5, sized for 3).
 *
 * Pure: no engine headers (the generated ItemSpellCopies.h is pure too), so the host tests include it.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_ITEMS_COMMON_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_ITEMS_COMMON_H

#include "ItemSpellCopies.h"
#include <cstddef>
#include <cstdint>

namespace BlackfathomDeepsItemsCommon
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `blackfathom_deeps_items` (the Blackfathom Deeps gear stage): the list effects take
    // 218760-218799 (BFDG-FX), the hard mode effects 218800-218829 (BFDG-HM), 218830-218859 spare; creatures
    // 301370-301374. The copies of the scaled effects mint from the item spell copy pools, never from here. The build's
    // `blackfathom_deeps` reservation starts at spell 221000.
    IdSlice constexpr kSpellsBlackfathomDeepsItems{ 218760, 218859 };
    IdSlice constexpr kSpellsListEffects{ 218760, 218799 };
    IdSlice constexpr kSpellsHardModeEffects{ 218800, 218829 };
    IdSlice constexpr kCreaturesBlackfathomDeepsItems{ 301370, 301374 };

    // The declared spell `spellId` stands for when `declared` holds the declared ids: itself when declared there, the
    // base of a tier copy whose base is declared there, else 0 (the generated table, lib/item_spell_copies.py).
    constexpr std::uint32_t BaseOfIn(IdSlice declared, std::uint32_t spellId)
    {
        if (declared.Contains(spellId))
            return spellId;

        for (ItemSpellCopies::Copy const& copy : ItemSpellCopies::kCopies)
            if (copy.copy == spellId)
                return declared.Contains(copy.base) ? copy.base : 0;

        return 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Stockade, Dire Maul, Wailing Caverns and Razorfen Kraul items'
    // CastStamp). An area spell or ability reaches a proc check once per target it hits, all with the same Spell
    // object; the object's address, id and cast count group the hits, and `moment` (a delayed spell's launch moment,
    // else the game time of the update the spell hits in) pins the cast in time against address reuse. An event
    // without a spell (an auto attack) has a null `spell`: every one is its own attempt.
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

    // The cast's one roll: true the first time a cast reaches it (the stamp is recorded), false for the cast's later
    // targets. Called last in DoCheckProc, after every filter (RKG-R m2: filters first, then the roll), so a target the
    // filters refuse never spends the cast's roll and a later target of the same cast that passes still rolls. The
    // engine's chance roll and internal cooldown come after DoCheckProc.
    constexpr bool TakeRoll(CastStamp& rolled, CastStamp const& now)
    {
        if (SameCast(rolled, now))
            return false;

        rolled = now;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Who cast what: the wearer's own spell or swing (not another unit's), the wearer alive, never an item's spell (a
    // Use, a potion, a grenade: Spell::m_CastItem set). An auto attack has no spell and is never an item's.
    struct ProcCast
    {
        bool actorIsWearer = false;
        bool wearerAlive = false;
        bool fromItem = false;
    };

    constexpr bool WearersOwnCast(ProcCast const& cast)
    {
        return cast.actorIsWearer && cast.wearerAlive && !cast.fromItem;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The enemy a damage payout reaches: it exists on the wearer's map and is not the wearer, alive, attackable by the
    // wearer, already in combat (a bonus never pulls), not under a crowd control that damage breaks, never a player or
    // a unit a player controls (a pet, a guardian, a charmed unit: PvE items, nothing in duels or battlegrounds).
    struct PayoutTarget
    {
        bool exists = false;
        bool alive = false;
        bool attackable = false;
        bool inCombat = false;
        bool breakableCrowdControl = false;
        bool playerSide = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.exists && victim.alive && victim.attackable && victim.inCombat && !victim.breakableCrowdControl
            && !victim.playerSide;
    }

    // An area damage payout cast at a spot (the spell ignores line of sight, so the engine's own check from the
    // caster is skipped): an enemy the payout rule keeps and that the spot can see (Stockade m1).
    constexpr bool AreaEnemyHolds(PayoutTarget const& enemy, bool inSightOfSpot)
    {
        return PayoutReaches(enemy) && inSightOfSpot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The ally an area heal reaches (HANDOFF 4: "the wearer's group or raid members only, wearer included, alive,
    // never a hostile or a mind-controlled unit"): the wearer itself, or a player in the wearer's group or raid
    // (Player::IsInSameRaidWith); never a pet or a guardian (no group member), never a unit hostile to the wearer,
    // never one under a charm (a mind-controlled player).
    struct AllyTarget
    {
        bool exists = false;
        bool alive = false;
        bool isWearer = false;
        bool player = false;
        bool groupMember = false;   // in the wearer's group or raid
        bool hostile = false;       // hostile to the wearer
        bool charmed = false;       // under another unit's control
    };

    constexpr bool AllyReaches(AllyTarget const& ally)
    {
        if (!ally.exists || !ally.alive || ally.hostile || ally.charmed)
            return false;

        return ally.isWearer || (ally.player && ally.groupMember);
    }

    // An area heal's check: an ally the rule keeps and that the spot can see.
    constexpr bool AreaAllyHolds(AllyTarget const& ally, bool inSightOfSpot)
    {
        return AllyReaches(ally) && inSightOfSpot;
    }

    // The most injured first (an area heal's cap keeps the lowest health shares): true when `lhsPct` comes before
    // `rhsPct`. A strict weak order (std::sort's contract): equal shares keep no order.
    constexpr bool MoreInjured(float lhsPct, float rhsPct)
    {
        return lhsPct < rhsPct;
    }

    // An area payout's cap: how many of `found` targets it keeps (AoE trinkets: 5, sized for 3; the Ramstein's ruling).
    // A cap of 0 is no cap (SpellInfo::MaxAffectedTargets 0: every target).
    constexpr std::size_t CappedCount(std::size_t found, std::size_t cap)
    {
        return cap == 0 || found < cap ? found : cap;
    }
}

#endif

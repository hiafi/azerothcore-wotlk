/*
 * mod-dungeon-bosses, Molten Core: the pure rules every item effect of the Molten Core gear stage shares (FX writes it,
 * HANDOFF section 14.4; the list effects MoltenCoreListItemsLogic.h and the hard mode effects
 * MoltenCoreHardModeItemsLogic.h both include it, so neither copies these rules). The namespace is
 * MoltenCoreItemsCommon; every name here is an item rule, never a boss mechanic's (the raid build adds its own files to
 * this folder later). The engine glue that fills these structs from a live event is MoltenCoreItemsEngine.h (one glue
 * header for both .cpp files, BFDG-R N3).
 *
 *   - IdSlice: the gear's id ranges.
 *   - CastStamp, CastMoment, SameCast, TakeRoll: one roll per cast (Systems.md section 5).
 *   - ProcCast, WearersOwnCast: the wearer's own cast, never an item's (a Use, a potion, a grenade).
 *   - PayoutTarget, PayoutReaches, AreaEnemyHolds: the enemy a damage payout may reach (engaged with the wearer or its
 *     group, no breakable crowd control, never player side, G24), and an area payout's check with the sight from its
 *     spot.
 *   - AllyTarget, AllyReaches: the ally a helpful payout may reach (the wearer or a player of its group or raid, alive,
 *     never hostile, never mind-controlled).
 *   - EffectTargets, IsSelfOnlySpell, HelpfulCast, IsHelpfulCast: "your helpful spells" (Systems.md section 5).
 *   - Place, StillOn: a deferred or periodic payout still belongs where it was set (the same map and instance, the
 *     unit in world).
 *   - AreaCandidate, AreaHolds, PickArea: an area or jump payout's targets, capped per proc (G24): the primary first,
 *     then the nearest that hold.
 *   - UnderWearerCap: a payout that persists is capped per wearer (up to 40 wearers in a raid).
 *
 * Pure: no engine headers, so the host tests include it.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_ITEMS_COMMON_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_ITEMS_COMMON_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace MoltenCoreItemsCommon
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `molten_core_items` (the Molten Core gear stage): the list effects take 224600-224679 (FX),
    // the hard mode effects 224680-224759 (HM), 224760-224799 spare (the orchestrator's); creatures 302240-302241 (FX),
    // 302242-302246 (HM), 302247-302249 spare. The copies of the scaled effects mint from the item spell copy pools
    // (item_copies_3 from 223208), never from here. The raid build's planned `molten_core` reservation starts at spell
    // 224800 and creature 302250.
    IdSlice constexpr kSpellsMoltenCoreItems{ 224600, 224799 };
    IdSlice constexpr kSpellsListEffects{ 224600, 224679 };
    IdSlice constexpr kSpellsHardModeEffects{ 224680, 224759 };
    IdSlice constexpr kSpellsSpare{ 224760, 224799 };
    IdSlice constexpr kCreaturesMoltenCoreItems{ 302240, 302249 };
    IdSlice constexpr kCreaturesListEffects{ 302240, 302241 };
    IdSlice constexpr kCreaturesHardModeEffects{ 302242, 302246 };

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Sunken Temple items' CastStamp). An area spell reaches a proc check
    // once per target it hits, all with the same Spell object; the object's address, id and cast count group the hits,
    // and `moment` (a delayed spell's launch moment, else the game time of the update the spell hits in) pins the cast
    // in time against address reuse. An event without a spell (an auto attack) has a null `spell`: every one is its
    // own attempt.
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
    // targets. Called last in DoCheckProc, after every filter, so a target the filters refuse never spends the cast's
    // roll and a later target of the same cast that passes still rolls. The engine's proc order
    // (Aura::GetProcEffectMask): the charges and the internal cooldown are checked before DoCheckProc, and only the
    // chance roll comes after it.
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
    // The enemy a damage or crowd control payout reaches (G24): it exists on the wearer's map and is not the wearer,
    // alive, attackable by the wearer, engaged with the wearer or the wearer's group (a bonus never pulls: for a player
    // wearer Engagement::IsEngagedWithOwnerOrGroup), not under a crowd control that damage breaks, never a player or a
    // unit a player controls (a pet, a guardian, a charmed unit).
    struct PayoutTarget
    {
        bool exists = false;
        bool alive = false;
        bool attackable = false;
        bool engaged = false;
        bool breakableCrowdControl = false;
        bool playerSide = false;
    };

    constexpr bool PayoutReaches(PayoutTarget const& victim)
    {
        return victim.exists && victim.alive && victim.attackable && victim.engaged && !victim.breakableCrowdControl
            && !victim.playerSide;
    }

    // An area payout around a spot (the spell ignores line of sight, so the engine's own check from the caster is
    // skipped): an enemy the payout rule keeps and that the spot can see.
    constexpr bool AreaEnemyHolds(PayoutTarget const& enemy, bool inSightOfSpot)
    {
        return PayoutReaches(enemy) && inSightOfSpot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The ally a helpful payout reaches: the wearer itself, or a player in the wearer's group or raid
    // (Player::IsInSameRaidWith); never a pet or a guardian, never a unit hostile to the wearer, never one under a
    // charm (a mind-controlled player).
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

    // ----------------------------------------------------------------------------------------------------------------
    // "Your helpful spells" (Systems.md section 5): a landed positive spell the wearer itself cast (never an item's),
    // the wearer alive, on a living friendly unit (the wearer included), and not a self-only spell. The proc flags
    // already keep landed positive magic and none class casts; periodic ticks and triggered spells never reach the
    // check (no TRIGGERED_CAN_PROC).

    // Self-only: every present effect's implicit targets are none or TARGET_UNIT_CASTER (a seal, a form, a mount, a
    // self-only buff). One effect that can take another unit makes the spell count, also when it is cast on the wearer.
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

    // ----------------------------------------------------------------------------------------------------------------
    // A deferred or periodic payout runs from the wearer's own aura tick or event queue, never inside the engine
    // callback that set it (build LESSONS K1). When it fires it still belongs where it was set: the wearer in world, on
    // the same map and instance.
    struct Place
    {
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
    };

    constexpr bool StillOn(bool inWorld, Place const& set, Place const& now)
    {
        return inWorld && set.mapId == now.mapId && set.instanceId == now.instanceId;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // An area or jump payout's targets (G24: Earthshaker's stun, Thunderstrike's Chain Lightning; HM's Splitting Blow,
    // Living Meteor and Wrath of the Firelord). A candidate holds if a payout may reach it and the spot can see it
    // (the spot is the primary's place for a payout around it). The primary (the enemy the proc hit) comes first when
    // it holds; then the nearest that hold, until the cap. Ties keep the order found. At most kMaxAreaPick are picked.
    std::size_t constexpr kMaxAreaPick = 16;

    struct AreaCandidate
    {
        PayoutTarget state;
        bool primary = false;           // the enemy the proc hit
        bool inSight = false;           // seen from the payout's spot
        float distanceSq = 0.0f;        // from the payout's spot
    };

    constexpr bool AreaHolds(AreaCandidate const& candidate)
    {
        return AreaEnemyHolds(candidate.state, candidate.inSight);
    }

    // Fills `picked` with the indices kept, in the order kept; returns how many (at most `cap` and kMaxAreaPick).
    constexpr std::size_t PickArea(AreaCandidate const* candidates, std::size_t count, std::size_t cap,
                                   std::array<std::size_t, kMaxAreaPick>& picked)
    {
        std::size_t const limit = cap < kMaxAreaPick ? cap : kMaxAreaPick;
        std::size_t kept = 0;
        for (std::size_t i = 0; i < count && kept < limit; ++i)
        {
            if (candidates[i].primary && AreaHolds(candidates[i]))
            {
                picked[kept++] = i;
                break;
            }
        }

        while (kept < limit)
        {
            std::size_t best = count;
            for (std::size_t i = 0; i < count; ++i)
            {
                if (candidates[i].primary || !AreaHolds(candidates[i]))
                    continue;

                bool taken = false;
                for (std::size_t k = 0; k < kept; ++k)
                    if (picked[k] == i)
                        taken = true;

                if (taken)
                    continue;

                if (best == count || candidates[i].distanceSq < candidates[best].distanceSq)
                    best = i;
            }

            if (best == count)
                break;

            picked[kept++] = best;
        }
        return kept;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A payout that persists (a flame on a target, a meteor on the ground) is capped per wearer: a new one only while
    // the wearer's live ones are under the cap (with up to 40 wearers, a raid-wide cap would let one wearer starve the
    // rest).
    constexpr bool UnderWearerCap(std::uint32_t live, std::uint32_t cap)
    {
        return live < cap;
    }
}

#endif

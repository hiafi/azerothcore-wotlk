/*
 * mod-dungeon-bosses, Maraudon: the pure rules every item effect of the Maraudon gear stage shares (MARG-FX writes
 * it, HANDOFF section 4.1; the list effects MaraudonItemsLogic.h and the hard mode effects
 * MaraudonHardModeItemsLogic.h both include it, so neither copies these rules: RKG-R nit 4). The namespace is
 * MaraudonItemsCommon; every name here is an item rule, never a boss mechanic's (the dungeon build adds its own files
 * to this folder later). The engine glue that fills these structs from a live event is MaraudonItemsEngine.h (one
 * glue header for both .cpp files, BFDG-R N3).
 *
 *   - IdSlice: the gear's id ranges.
 *   - CastStamp, CastMoment, SameCast, TakeRoll: one roll per cast (Systems.md section 5).
 *   - ProcCast, WearersOwnCast: the wearer's own cast, never an item's (RKG-R nit 10: a Use, a grenade).
 *   - PayoutTarget, PayoutReaches, AreaEnemyHolds: the enemy a damage payout may reach (in combat, no breakable crowd
 *     control, never player side), and an area payout's check with the sight from its spot (Stockade m1).
 *   - AllyTarget, AllyReaches: the ally a helpful payout may reach (the wearer or a player of its group or raid, alive,
 *     never hostile, never mind-controlled).
 *   - EffectTargets, IsSelfOnlySpell, HelpfulCast, IsHelpfulCast: "your helpful spells" (Systems.md section 5).
 *   - DodgedOrParried: a taken hit's result (the proc hit mask) was a dodge or a parry.
 *   - Place, StillOn: a deferred payout still belongs where it was set (the same map and instance, the unit in world).
 *   - CappedCount: an area payout's target cap (AoE effects: 5, sized for 3).
 *
 * Pure: no engine headers, so the host tests include it.
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_ITEMS_COMMON_H
#define MOD_DUNGEON_BOSSES_MARAUDON_ITEMS_COMMON_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace MaraudonItemsCommon
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `maraudon_items` (the Maraudon gear stage): the list effects take 218940-218969 (MARG-FX),
    // the hard mode effects 218970-218989 (MARG-HM), 218990-218999 spare; creatures 301380 (FX: the Dud Detonator's
    // mine), 301381-301382 (HM), 301383-301384 spare. The copies of the scaled effects mint from the item spell copy
    // pools, never from here. The build's planned `maraudon` reservation starts at spell 222300.
    IdSlice constexpr kSpellsMaraudonItems{ 218940, 218999 };
    IdSlice constexpr kSpellsListEffects{ 218940, 218969 };
    IdSlice constexpr kSpellsHardModeEffects{ 218970, 218989 };
    IdSlice constexpr kCreaturesMaraudonItems{ 301380, 301384 };
    IdSlice constexpr kCreaturesListEffects{ 301380, 301380 };
    IdSlice constexpr kCreaturesHardModeEffects{ 301381, 301382 };

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Stockade, Dire Maul, Wailing Caverns, Razorfen Kraul, Blackfathom
    // Deeps and Razorfen Downs items' CastStamp). An area spell or ability reaches a proc check once per target it
    // hits, all with the same Spell object; the object's address, id and cast count group the hits, and `moment` (a
    // delayed spell's launch moment, else the game time of the update the spell hits in) pins the cast in time against
    // address reuse. An event without a spell (an auto attack) has a null `spell`: every one is its own attempt.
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
    // engine checks the internal cooldown and charges before DoCheckProc and rolls its chance after it.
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

    // An area damage payout around a spot (the spell ignores line of sight, so the engine's own check from the caster
    // is skipped): an enemy the payout rule keeps and that the spot can see (Stockade m1).
    constexpr bool AreaEnemyHolds(PayoutTarget const& enemy, bool inSightOfSpot)
    {
        return PayoutReaches(enemy) && inSightOfSpot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The ally a helpful payout reaches (HANDOFF 4: "group or raid members, alive, never hostile or charmed"): the
    // wearer itself, or a player in the wearer's group or raid (Player::IsInSameRaidWith); never a pet or a guardian
    // (no group member), never a unit hostile to the wearer, never one under a charm (a mind-controlled player).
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
    // "Your helpful spells" (Systems.md section 5, user 2026-12-09; the healer trinkets' rule): a landed positive spell
    // the wearer itself cast (never an item's), the wearer alive, on a living friendly unit (the wearer included), and
    // not a self-only spell. The proc flags already keep landed positive magic and none class casts; periodic ticks
    // and triggered spells never reach the check (no TRIGGERED_CAN_PROC).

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

    // ----------------------------------------------------------------------------------------------------------------
    // A taken hit's result (ProcEventInfo::GetHitMask, SpellMgr.h ProcFlagsHit): a dodge or a parry. A TAKEN proc row
    // with this hit mask already keeps only those; the scripts ask again so a row edited later cannot widen it.
    std::uint32_t constexpr kProcHitDodge = 0x00000010;    // PROC_HIT_DODGE
    std::uint32_t constexpr kProcHitParry = 0x00000020;    // PROC_HIT_PARRY

    constexpr bool DodgedOrParried(std::uint32_t hitMask)
    {
        return (hitMask & (kProcHitDodge | kProcHitParry)) != 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A deferred payout (a mine's fuse, a burst at an aura's end) runs from the wearer's own event queue, never inside
    // the engine callback that set it (build LESSONS K1). When it fires it still belongs where it was set: the wearer
    // in world, on the same map and instance (a wearer who left the instance, teleported or logged out sets off
    // nothing elsewhere).
    struct Place
    {
        std::uint32_t mapId = 0;
        std::uint32_t instanceId = 0;
    };

    constexpr bool StillOn(bool inWorld, Place const& set, Place const& now)
    {
        return inWorld && set.mapId == now.mapId && set.instanceId == now.instanceId;
    }

    // An area payout's cap: how many of `found` targets it keeps (AoE effects: 5, sized for 3; the Ramstein's ruling).
    // A cap of 0 is no cap (SpellInfo::MaxAffectedTargets 0: every target).
    constexpr std::size_t CappedCount(std::size_t found, std::size_t cap)
    {
        return cap == 0 || found < cap ? found : cap;
    }
}

#endif

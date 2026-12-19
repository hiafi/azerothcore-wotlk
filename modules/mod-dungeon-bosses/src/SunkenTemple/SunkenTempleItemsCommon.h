/*
 * mod-dungeon-bosses, Sunken Temple: the pure rules every item effect of the Sunken Temple gear stage shares (STG-FX
 * writes it, HANDOFF section 4.1; the list effects SunkenTempleItemsLogic.h and the hard mode effects
 * SunkenTempleHardModeItemsLogic.h both include it, so neither copies these rules: RKG-R nit 4). The namespace is
 * SunkenTempleItemsCommon; every name here is an item rule, never a boss mechanic's (the dungeon build adds its own
 * files to this folder later). The engine glue that fills these structs from a live event is
 * SunkenTempleItemsEngine.h (one glue header for both .cpp files, BFDG-R N3).
 *
 *   - IdSlice: the gear's id ranges.
 *   - CastStamp, CastMoment, SameCast, TakeRoll: one roll per cast (Systems.md section 5).
 *   - ProcCast, WearersOwnCast: the wearer's own cast, never an item's (RKG-R nit 10: a Use, a grenade).
 *   - PayoutTarget, PayoutReaches, AreaEnemyHolds: the enemy a damage payout may reach (in combat, no breakable crowd
 *     control, never player side), and an area payout's check with the sight from its spot (Stockade m1).
 *   - AllyTarget, AllyReaches: the ally a helpful payout may reach (the wearer or a player of its group or raid, alive,
 *     never hostile, never mind-controlled).
 *   - EffectTargets, IsSelfOnlySpell, HelpfulCast, IsHelpfulCast: "your helpful spells" (Systems.md section 5).
 *   - Place, StillOn: a deferred or periodic payout still belongs where it was set (the same map and instance, the
 *     unit in world).
 *   - JumpCandidate, JumpHolds, PickJump: a payout that jumps once to the nearest other enemy (the Vial's).
 *   - HelperPick, PickHelperTarget, HelperStrike, HelperStrikes, HelperLifeMs, HelperStrikeCount: the helper's attack
 *     clock (a look-only helper whose payout is the wearer's spell: Dragon's Call's whelp, and HM's Waking Nightmare).
 *
 * Pure: no engine headers, so the host tests include it.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ITEMS_COMMON_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ITEMS_COMMON_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace SunkenTempleItemsCommon
{
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    // ids.yaml reservation `sunken_temple_items` (the Sunken Temple gear stage): the list effects take 223100-223139
    // (STG-FX), the hard mode effects 223140-223179 (STG-HM), 223180-223199 spare; creatures 301385 (FX: Dragon's
    // Call's whelp), 301386 (HM: Waking Nightmare's whelp), 301387-301389 spare. The copies of the scaled effects mint
    // from the item spell copy pools (item_copies_2, then item_copies_3 from 223200), never from here. The build's
    // planned `sunken_temple` reservation starts at spell 223600.
    IdSlice constexpr kSpellsSunkenTempleItems{ 223100, 223199 };
    IdSlice constexpr kSpellsListEffects{ 223100, 223139 };
    IdSlice constexpr kSpellsHardModeEffects{ 223140, 223179 };
    IdSlice constexpr kCreaturesSunkenTempleItems{ 301385, 301389 };
    IdSlice constexpr kCreaturesListEffects{ 301385, 301385 };
    IdSlice constexpr kCreaturesHardModeEffects{ 301386, 301386 };

    // ----------------------------------------------------------------------------------------------------------------
    // One roll per cast (Systems.md section 5; the Stockade, Dire Maul, Wailing Caverns, Razorfen Kraul, Blackfathom
    // Deeps, Razorfen Downs and Maraudon items' CastStamp). An area spell or ability reaches a proc check once per
    // target it hits, all with the same Spell object; the object's address, id and cast count group the hits, and
    // `moment` (a delayed spell's launch moment, else the game time of the update the spell hits in) pins the cast in
    // time against address reuse. An event without a spell (an auto attack) has a null `spell`: every one is its own
    // attempt.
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
    // engine's proc order (Aura::GetProcEffectMask): the charges and the internal cooldown (IsProcOnCooldown) are
    // checked before DoCheckProc, and only the chance roll comes after it.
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
    // A deferred or periodic payout (a whelp's breath, a burst at an aura's end) runs from the wearer's own aura tick
    // or event queue, never inside the engine callback that set it (build LESSONS K1). When it fires it still belongs
    // where it was set: the wearer in world, on the same map and instance (a wearer who left the instance, teleported
    // or logged out sets off nothing elsewhere).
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
    // A payout that jumps once (Vial of Corrupted Blood, G9 A): from the enemy hit to one other enemy within the
    // jump's radius. A candidate holds if it is not the enemy hit, a payout may reach it (in combat, no breakable crowd
    // control, never player side) and the enemy hit can see it (the jump starts there); the nearest that holds is the
    // one. The jump is cast by the proc's script, never by the payout itself, so a jump never jumps again.
    struct JumpCandidate
    {
        PayoutTarget state;
        bool isEnemyHit = false;        // the unit the payout first landed on
        bool inSightOfEnemyHit = false;
        float distanceSq = 0.0f;        // from the enemy hit
    };

    constexpr bool JumpHolds(JumpCandidate const& candidate)
    {
        return !candidate.isEnemyHit && PayoutReaches(candidate.state) && candidate.inSightOfEnemyHit;
    }

    // The index of the nearest candidate that holds, else `count` (no jump). Ties keep the first found.
    constexpr std::size_t PickJump(JumpCandidate const* candidates, std::size_t count)
    {
        std::size_t best = count;
        for (std::size_t i = 0; i < count; ++i)
        {
            if (!JumpHolds(candidates[i]))
                continue;

            if (best == count || candidates[i].distanceSq < candidates[best].distanceSq)
                best = i;
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The helper's attack clock (Dragon's Call's whelp, G13 A; HM's Waking Nightmare whelp, G14 A): a look-only helper
    // summoned beside the wearer for the clock aura's duration; each tick of the aura (a PERIODIC_DUMMY) is one strike.
    // The strike's target is found again each tick: the wearer's selection first (a caster's target), else the unit
    // the wearer attacks (a melee's victim), each only if a payout may reach it; none, no strike that tick (the target
    // died, left combat or went under a breakable crowd control: the helper stops on it at once). A strike lands only
    // while the wearer is still where the helper was called (StillOn), the helper is there, and the helper can see the
    // target; the payout is then the wearer's own spell, and the helper shows the look. One helper per wearer: a new
    // call dismisses every helper of that entry the wearer summoned before (the engine glue).
    enum class HelperPick : std::uint8_t
    {
        None,
        Selection,
        Victim,
    };

    constexpr HelperPick PickHelperTarget(PayoutTarget const& selection, PayoutTarget const& victim)
    {
        if (PayoutReaches(selection))
            return HelperPick::Selection;

        if (PayoutReaches(victim))
            return HelperPick::Victim;

        return HelperPick::None;
    }

    struct HelperStrike
    {
        bool wearerStillThere = false;  // StillOn for the wearer against the call's Place
        bool helperPresent = false;     // the helper found again by its guid, alive, in world
        bool helperSeesTarget = false;  // line of sight from the helper to the picked target
        HelperPick pick = HelperPick::None;
    };

    constexpr bool HelperStrikes(HelperStrike const& strike)
    {
        return strike.wearerStillThere && strike.helperPresent && strike.pick != HelperPick::None
            && strike.helperSeesTarget;
    }

    // The helper stays a little past the clock's last tick so its last look plays, then despawns on its own (a timed
    // summon). A missing or negative duration still gives it the tail.
    std::uint32_t constexpr kHelperTailMs = 1000;

    constexpr std::uint32_t HelperLifeMs(std::int32_t clockDurationMs)
    {
        return (clockDurationMs > 0 ? static_cast<std::uint32_t>(clockDurationMs) : 0) + kHelperTailMs;
    }

    // The strikes a full clock gives (a tick every `amplitudeMs` for `durationMs`: 10 sec at 2 sec is 5).
    constexpr std::uint32_t HelperStrikeCount(std::int32_t durationMs, std::int32_t amplitudeMs)
    {
        return durationMs > 0 && amplitudeMs > 0 ? static_cast<std::uint32_t>(durationMs / amplitudeMs) : 0;
    }
}

#endif

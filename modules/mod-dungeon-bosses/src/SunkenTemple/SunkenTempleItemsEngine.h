/*
 * mod-dungeon-bosses, Sunken Temple: the engine glue every item effect script of the Sunken Temple gear stage shares
 * (STG-FX writes it, HANDOFF section 4: "one engine glue header", BFDG-R N3). It fills the pure structs of
 * SunkenTempleItemsCommon.h from a live proc event, spell or unit; both sunken_temple_items.cpp (the list effects) and
 * sunken_temple_hard_mode_items.cpp (the hard mode effects) include it, so neither keeps its own copy. Inline functions
 * in the SunkenTempleItemsEngine namespace: one definition across the module, no clash with another dungeon's
 * file-static helpers of the same names.
 *
 *   NowMs           the game time in milliseconds.
 *   TierSpell       the spell `baseId` in the tier of the spell or aura `spellInfo` (ItemSpellCopies::Resolve).
 *   StampOf         the cast's CastStamp (an event without a spell gets an empty stamp).
 *   PlayerSide      a player, or a unit a player controls.
 *   StateOf         the PayoutTarget of `victim` for `wearer`.
 *   AllyOf          the AllyTarget of `unit` for `wearer`.
 *   CastOf          the ProcCast of a proc event for `wearer`.
 *   SelfOnly        IsSelfOnlySpell of a SpellInfo.
 *   HelpfulOf       the HelpfulCast of a proc event for `wearer`.
 *   PlaceOf         the Place (map and instance) of a unit.
 *   StillThere      StillOn for a unit against the Place a deferred or periodic payout was set in.
 *   JumpTarget      the one other enemy a jumping payout reaches from the enemy hit (PickJump), else null.
 *   DismissHelpers  every helper of an entry the wearer summoned fades (DespawnOrUnsummon, deferred by the engine).
 *   SummonHelper    one look-only helper beside the wearer that follows it (the old ones dismissed first).
 *   HelperTarget    the wearer's current target for a helper's strike (PickHelperTarget), else null.
 *   StrikeWithHelper  one tick of a helper's clock: the helper shows its look and the wearer casts the payout.
 *
 * Not pure (engine headers): only the module's .cpp files include it, never a host test.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ITEMS_ENGINE_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ITEMS_ENGINE_H

#include "Cell.h"
#include "CellImpl.h"
#include "Creature.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "ItemSpellCopies.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Position.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SunkenTempleItemsCommon.h"
#include "TemporarySummon.h"
#include "Unit.h"
#include <array>
#include <list>
#include <vector>

namespace SunkenTempleItemsEngine
{
    using namespace SunkenTempleItemsCommon;

    // A helper appears this far beside the wearer (GetFirstCollisionPosition: never inside a wall) and follows it at
    // this distance and angle; DismissHelpers looks this far for the wearer's old helpers (a helper follows its wearer,
    // so it is always near).
    float constexpr kHelperSpawnDistance = 2.0f;
    float constexpr kHelperFollowDistance = 2.0f;
    float constexpr kHelperFollowAngle = 1.5707964f;   // pi / 2: at the wearer's left
    float constexpr kHelperSearchRange = 100.0f;

    inline uint64 NowMs()
    {
        return static_cast<uint64>(GameTime::GetGameTimeMS().count());
    }

    // The spell `baseId` for the tier of the spell or aura `spellInfo` (itself a declared spell or a tier copy): a
    // scaled effect's copies run the same scripts, so a script never casts a family spell by its base id.
    inline uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
    {
        return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
    }

    // The cast's stamp (an event without a spell gets an empty stamp: every one is its own attempt).
    inline CastStamp StampOf(Spell const* spell)
    {
        if (!spell)
            return CastStamp{};

        return CastStamp{ spell, spell->GetSpellInfo()->Id, spell->m_cast_count,
            CastMoment(spell->GetDelayStart(), NowMs()) };
    }

    // A player, or any unit a player controls (a pet, a guardian, a charmed unit).
    inline bool PlayerSide(Unit const* unit)
    {
        return unit->IsPlayer() || unit->IsControlledByPlayer();
    }

    inline PayoutTarget StateOf(Unit* wearer, Unit* victim)
    {
        PayoutTarget state;
        if (!victim || !victim->IsInWorld() || victim->GetMap() != wearer->GetMap() || victim == wearer)
            return state;

        state.exists = true;
        state.alive = victim->IsAlive();
        state.attackable = wearer->IsValidAttackTarget(victim);
        state.inCombat = victim->IsInCombat();
        state.breakableCrowdControl = victim->HasBreakableByDamageCrowdControlAura(wearer);
        state.playerSide = PlayerSide(victim);
        return state;
    }

    inline AllyTarget AllyOf(Unit* wearer, Unit* unit)
    {
        AllyTarget ally;
        if (!unit || !unit->IsInWorld() || unit->GetMap() != wearer->GetMap())
            return ally;

        Player const* wearerPlayer = wearer->ToPlayer();
        Player const* player = unit->ToPlayer();
        ally.exists = true;
        ally.alive = unit->IsAlive();
        ally.isWearer = unit == wearer;
        ally.player = player != nullptr;
        ally.groupMember = wearerPlayer && player && wearerPlayer->IsInSameRaidWith(player);
        ally.hostile = wearer->IsHostileTo(unit);
        ally.charmed = unit->IsCharmed();
        return ally;
    }

    // The wearer's own cast (or swing), never an item's (a Use, a potion, a grenade).
    inline ProcCast CastOf(Unit* wearer, ProcEventInfo& eventInfo)
    {
        Spell const* spell = eventInfo.GetProcSpell();
        ProcCast cast;
        cast.actorIsWearer = eventInfo.GetActor() == wearer;
        cast.wearerAlive = wearer->IsAlive();
        cast.fromItem = spell && spell->m_CastItem;
        return cast;
    }

    // The spell lands on its caster only: every effect's implicit targets are none or TARGET_UNIT_CASTER.
    inline bool SelfOnly(SpellInfo const* spellInfo)
    {
        std::array<EffectTargets, kMaxSpellEffects> effects{};
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS && i < kMaxSpellEffects; ++i)
        {
            SpellEffectInfo const& effect = spellInfo->Effects[i];
            effects[i].present = effect.IsEffect();
            effects[i].targetA = effect.TargetA.GetTarget();
            effects[i].targetB = effect.TargetB.GetTarget();
        }
        return IsSelfOnlySpell(effects);
    }

    // The helpful rule's inputs: who cast, what, from what, on whom.
    inline HelpfulCast HelpfulOf(Unit* wearer, ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* target = eventInfo.GetActionTarget();
        HelpfulCast helpful;
        helpful.cast = CastOf(wearer, eventInfo);
        helpful.selfOnlySpell = !spellInfo || SelfOnly(spellInfo);
        helpful.targetExists = target && target->IsInWorld();
        helpful.targetAlive = helpful.targetExists && target->IsAlive();
        helpful.targetFriendly = helpful.targetExists && (target == wearer || wearer->IsFriendlyTo(target));
        return helpful;
    }

    inline Place PlaceOf(Unit const* unit)
    {
        return Place{ unit->GetMapId(), unit->GetInstanceId() };
    }

    // A deferred or periodic payout fires only for a wearer still in world, on the map and instance it was set in.
    inline bool StillThere(Unit const* wearer, Place const& set)
    {
        return StillOn(wearer->IsInWorld(), set, PlaceOf(wearer));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // A payout that jumps once: the enemies within `radius` of the enemy hit (unfriendly to the wearer, alive), each
    // judged by the jump rule (not the enemy hit, a payout may reach it, the enemy hit can see it); the nearest wins
    // (PickJump). Null when none holds.
    inline Unit* JumpTarget(Unit* wearer, Unit* enemyHit, float radius)
    {
        if (!enemyHit || !enemyHit->IsInWorld() || radius <= 0.0f)
            return nullptr;

        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(enemyHit, wearer, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(enemyHit, nearby, check);
        Cell::VisitObjects(enemyHit, searcher, radius);

        std::vector<Unit*> units(nearby.begin(), nearby.end());
        std::vector<JumpCandidate> candidates;
        candidates.reserve(units.size());
        for (Unit* unit : units)
        {
            JumpCandidate candidate;
            candidate.state = StateOf(wearer, unit);
            candidate.isEnemyHit = unit == enemyHit;
            candidate.inSightOfEnemyHit = unit == enemyHit || enemyHit->IsWithinLOSInMap(unit);
            candidate.distanceSq = enemyHit->GetExactDistSq(unit);
            candidates.push_back(candidate);
        }

        std::size_t const picked = PickJump(candidates.data(), candidates.size());
        return picked < units.size() ? units[picked] : nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The helper engine (Dragon's Call's whelp; HM's Waking Nightmare whelp). A helper is a look: a timed summon of
    // `entry`, passive, following its wearer; it deals nothing. Its strikes are the wearer's own spell, cast from the
    // tick of the clock aura on the wearer (never inside an aura removal: build LESSONS K1).

    // Every helper of `entry` the wearer summoned fades (one helper per wearer). DespawnOrUnsummon is deferred by the
    // engine to the helper's next update, so this never removes a unit inside the caller's own callback.
    inline void DismissHelpers(Unit* wearer, uint32 entry)
    {
        std::list<Creature*> helpers;
        wearer->GetCreatureListWithEntryInGrid(helpers, entry, kHelperSearchRange);
        for (Creature* helper : helpers)
        {
            TempSummon* summon = helper->ToTempSummon();
            if (summon && summon->GetSummonerGUID() == wearer->GetGUID())
                summon->DespawnOrUnsummon();
        }
    }

    // A new helper beside the wearer, alive for `lifeMs` (HelperLifeMs of the clock's duration), passive, following
    // the wearer; the wearer's older helpers of that entry are dismissed first. Its guid, or an empty one.
    inline ObjectGuid SummonHelper(Unit* wearer, uint32 entry, uint32 lifeMs)
    {
        DismissHelpers(wearer, entry);
        Position const spot = wearer->GetFirstCollisionPosition(kHelperSpawnDistance, kHelperFollowAngle);
        TempSummon* helper = wearer->SummonCreature(entry, spot, TEMPSUMMON_TIMED_DESPAWN, lifeMs);
        if (!helper)
            return ObjectGuid::Empty;

        helper->SetReactState(REACT_PASSIVE);
        helper->GetMotionMaster()->MoveFollow(wearer, kHelperFollowDistance, kHelperFollowAngle);
        return helper->GetGUID();
    }

    // The wearer's current target: its selection (a player's), else the unit it attacks; each only if a payout may
    // reach it (PickHelperTarget). Null when neither does.
    inline Unit* HelperTarget(Unit* wearer, HelperPick& pick)
    {
        Player* player = wearer->ToPlayer();
        Unit* selection = player ? player->GetSelectedUnit() : nullptr;
        Unit* victim = wearer->GetVictim();
        pick = PickHelperTarget(StateOf(wearer, selection), StateOf(wearer, victim));
        if (pick == HelperPick::Selection)
            return selection;

        if (pick == HelperPick::Victim)
            return victim;

        return nullptr;
    }

    // One tick of a helper's clock (an OnEffectPeriodic handler): the wearer still where the helper was called, the
    // helper found again, the wearer's current target found again and seen by the helper (HelperStrikes); then the
    // helper faces the target and shows `lookId` and the wearer casts `payoutId` (the tier's) at it, triggered by the
    // clock's effect. True when it struck.
    inline bool StrikeWithHelper(Unit* wearer, ObjectGuid helperGuid, Place const& place, uint32 lookId,
                                 uint32 payoutId, AuraEffect const* clock)
    {
        HelperStrike strike;
        strike.wearerStillThere = StillThere(wearer, place);
        Creature* helper = strike.wearerStillThere ? ObjectAccessor::GetCreature(*wearer, helperGuid) : nullptr;
        strike.helperPresent = helper && helper->IsInWorld() && helper->IsAlive();
        Unit* target = strike.helperPresent ? HelperTarget(wearer, strike.pick) : nullptr;
        strike.helperSeesTarget = target && helper->IsWithinLOSInMap(target);
        if (!HelperStrikes(strike))
            return false;

        helper->SetFacingToObject(target);
        helper->CastSpell(target, lookId, true);
        wearer->CastSpell(target, payoutId, true, nullptr, clock);
        return true;
    }
}

#endif

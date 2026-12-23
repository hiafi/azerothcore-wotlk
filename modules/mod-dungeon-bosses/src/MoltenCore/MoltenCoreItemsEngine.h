/*
 * mod-dungeon-bosses, Molten Core: the engine glue every item effect script of the Molten Core gear stage shares (FX
 * writes it, HANDOFF section 14.4: "one engine glue header", BFDG-R N3). It fills the pure structs of
 * MoltenCoreItemsCommon.h from a live proc event, spell or unit; both list_items.cpp (the list effects) and
 * hard_mode_items.cpp (the hard mode effects) include it, so neither keeps its own copy. Inline functions in the
 * MoltenCoreItemsEngine namespace: one definition across the module, no clash with another dungeon's file-static
 * helpers of the same names.
 *
 *   NowMs           the game time in milliseconds.
 *   TierSpell       the spell `baseId` in the tier of the spell or aura `spellInfo` (ItemSpellCopies::Resolve).
 *   StampOf         the cast's CastStamp (an event without a spell gets an empty stamp).
 *   PlayerSide      a player, or a unit a player controls.
 *   Engaged         in combat with the wearer or its group (Engagement::IsEngagedWithOwnerOrGroup for a player).
 *   StateOf         the PayoutTarget of `victim` for `wearer`.
 *   AllyOf          the AllyTarget of `unit` for `wearer`.
 *   CastOf          the ProcCast of a proc event for `wearer`.
 *   SelfOnly        IsSelfOnlySpell of a SpellInfo.
 *   HelpfulOf       the HelpfulCast of a proc event for `wearer`.
 *   PlaceOf         the Place (map and instance) of a unit.
 *   StillThere      StillOn for a unit against the Place a deferred or periodic payout was set in.
 *   FilterArea      an area or chain target list (OnObjectAreaTargetSelect) cut to what PickArea keeps.
 *   EnemiesNear     the enemies around a spot that PickArea keeps, for a script that casts per target.
 *
 * Not pure (engine headers): only the module's .cpp files include it, never a host test.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_ITEMS_ENGINE_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_ITEMS_ENGINE_H

#include "Cell.h"
#include "CellImpl.h"
#include "EngagementMechanics.h"
#include "GameTime.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "ItemSpellCopies.h"
#include "MoltenCoreItemsCommon.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Unit.h"
#include <array>
#include <list>
#include <vector>

namespace MoltenCoreItemsEngine
{
    using namespace MoltenCoreItemsCommon;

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

    // In combat with the wearer or its group: for a player wearer Engagement::IsEngagedWithOwnerOrGroup (a unit its
    // pet or totem hit counts); a wearer that is no player (a mind-controlled bot is still a player) falls back to the
    // victim fighting the wearer itself.
    inline bool Engaged(Unit* wearer, Unit* victim)
    {
        if (Player const* player = wearer->ToPlayer())
            return Engagement::IsEngagedWithOwnerOrGroup(victim, player);

        return victim->IsInCombatWith(wearer);
    }

    inline PayoutTarget StateOf(Unit* wearer, Unit* victim)
    {
        PayoutTarget state;
        if (!victim || !victim->IsInWorld() || victim->GetMap() != wearer->GetMap() || victim == wearer)
            return state;

        state.exists = true;
        state.alive = victim->IsAlive();
        state.attackable = wearer->IsValidAttackTarget(victim);
        state.engaged = Engaged(wearer, victim);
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
    // Area and jump payouts (G24). The candidates' order is the order found; PickArea keeps the primary (when it holds)
    // and the nearest that hold, `cap` in all. Sight and distance are measured from `spot` (the primary for a payout
    // around the enemy hit, the caster's target position for a ground payout).

    inline AreaCandidate CandidateOf(Unit* wearer, WorldObject const* spot, Unit* unit, Unit const* primary)
    {
        AreaCandidate candidate;
        candidate.state = StateOf(wearer, unit);
        candidate.primary = unit == primary;
        candidate.inSight = candidate.primary || spot->IsWithinLOSInMap(unit);
        candidate.distanceSq = spot->GetExactDistSq(unit);
        return candidate;
    }

    // An OnObjectAreaTargetSelect list (an area or a chain): every object that is no unit, and every unit PickArea
    // does not keep, is removed; the kept ones stay in the list's own order.
    inline void FilterArea(Unit* wearer, WorldObject const* spot, std::list<WorldObject*>& targets, Unit const* primary,
                           uint32 cap)
    {
        if (!spot)
        {
            targets.clear();
            return;
        }

        std::vector<WorldObject*> objects;
        std::vector<AreaCandidate> candidates;
        for (WorldObject* object : targets)
        {
            Unit* unit = object ? object->ToUnit() : nullptr;
            if (!unit)
                continue;

            objects.push_back(object);
            candidates.push_back(CandidateOf(wearer, spot, unit, primary));
        }

        std::array<std::size_t, kMaxAreaPick> picked{};
        std::size_t const kept = PickArea(candidates.data(), candidates.size(), cap, picked);
        std::vector<WorldObject*> keep;
        for (std::size_t i = 0; i < kept; ++i)
            keep.push_back(objects[picked[i]]);

        targets.remove_if([&keep](WorldObject* object)
        {
            for (WorldObject* kept : keep)
                if (kept == object)
                    return false;

            return true;
        });
    }

    // The enemies within `radius` of `center` (unfriendly to the wearer, alive) that PickArea keeps, the primary first,
    // `cap` in all: for a script that casts its payout on each.
    inline std::vector<Unit*> EnemiesNear(Unit* wearer, WorldObject* center, float radius, Unit const* primary,
                                          uint32 cap)
    {
        std::vector<Unit*> result;
        if (!center || !center->IsInWorld() || radius <= 0.0f)
            return result;

        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(center, wearer, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(center, nearby, check);
        Cell::VisitObjects(center, searcher, radius);

        std::vector<Unit*> units(nearby.begin(), nearby.end());
        std::vector<AreaCandidate> candidates;
        candidates.reserve(units.size());
        for (Unit* unit : units)
            candidates.push_back(CandidateOf(wearer, center, unit, primary));

        std::array<std::size_t, kMaxAreaPick> picked{};
        std::size_t const kept = PickArea(candidates.data(), candidates.size(), cap, picked);
        for (std::size_t i = 0; i < kept; ++i)
            result.push_back(units[picked[i]]);

        return result;
    }
}

#endif

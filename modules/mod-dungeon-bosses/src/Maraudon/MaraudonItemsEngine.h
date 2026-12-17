/*
 * mod-dungeon-bosses, Maraudon: the engine glue every item effect script of the Maraudon gear stage shares (MARG-FX
 * writes it, HANDOFF section 4: "one engine glue header", BFDG-R N3). It fills the pure structs of
 * MaraudonItemsCommon.h from a live proc event, spell or unit; both maraudon_items.cpp (the list effects) and
 * maraudon_hard_mode_items.cpp (the hard mode effects) include it, so neither keeps its own copy. Inline functions in
 * the MaraudonItemsEngine namespace: one definition across the module, no clash with another dungeon's file-static
 * helpers of the same names.
 *
 *   NowMs         the game time in milliseconds.
 *   TierSpell     the spell `baseId` in the tier of the spell or aura `spellInfo` (ItemSpellCopies::Resolve).
 *   StampOf       the cast's CastStamp (an event without a spell gets an empty stamp).
 *   PlayerSide    a player, or a unit a player controls.
 *   StateOf       the PayoutTarget of `victim` for `wearer`.
 *   AllyOf        the AllyTarget of `unit` for `wearer`.
 *   CastOf        the ProcCast of a proc event for `wearer`.
 *   SelfOnly      IsSelfOnlySpell of a SpellInfo.
 *   HelpfulOf     the HelpfulCast of a proc event for `wearer`.
 *   PlaceOf       the Place (map and instance) of a unit.
 *   StillThere    StillOn for a unit against the Place a deferred payout was set in.
 *   KeepNearest   an area spell's targets cut to the nearest `cap` to a spot (CappedCount).
 *
 * Not pure (engine headers): only the module's .cpp files include it, never a host test.
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_ITEMS_ENGINE_H
#define MOD_DUNGEON_BOSSES_MARAUDON_ITEMS_ENGINE_H

#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "MaraudonItemsCommon.h"
#include "Player.h"
#include "Position.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Unit.h"
#include <array>
#include <list>

namespace MaraudonItemsEngine
{
    using namespace MaraudonItemsCommon;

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

    // A deferred payout fires only for a wearer still in world, on the map and instance it was set in.
    inline bool StillThere(Unit const* wearer, Place const& set)
    {
        return StillOn(wearer->IsInWorld(), set, PlaceOf(wearer));
    }

    // An area spell's kept targets cut to the nearest `cap` to `spot` (cap 0: every one).
    inline void KeepNearest(std::list<WorldObject*>& targets, Position const& spot, std::size_t cap)
    {
        targets.sort([&spot](WorldObject const* lhs, WorldObject const* rhs)
        {
            return lhs->GetExactDistSq(&spot) < rhs->GetExactDistSq(&spot);
        });
        targets.resize(CappedCount(targets.size(), cap));
    }
}

#endif

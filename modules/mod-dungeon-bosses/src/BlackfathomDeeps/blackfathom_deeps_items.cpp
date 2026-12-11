/*
 * mod-dungeon-bosses, Blackfathom Deeps: the list item effects of the Blackfathom Deeps gear stage (BFDG-FX, HANDOFF
 * section 4.1; designer text: docs/dungeons/blackfathom-deeps-rework.md ## Loot, ruling 58). The spells are
 * apps/dbc-tools/source/items/blackfathom_deeps_effects.py; every damage and heal number is potency, so nothing here
 * sizes a hit. Every effect is scale="budget": its tier copies run the same scripts, so a script never casts a family
 * spell by its base id (ItemSpellCopies::Resolve, the generated ItemSpellCopies.h, gives the tier's copy). Ids are
 * mirrored in BlackfathomDeepsItemsLogic.h; the shared rules are BlackfathomDeepsItemsCommon.h.
 *
 *   spell_bfd_item_geyser_stone          218760 Geyser Stone (Equip, PROC_TRIGGER_SPELL). The wearer's own landed
 *                                        helpful spell (not self-only) on a living friendly unit, one roll per cast;
 *                                        the data triggers the tier's 218761 at that unit.
 *   spell_bfd_item_geyser                218761 the geyser: the wearer and players of its group or raid, alive, never
 *                                        hostile or charmed; the most injured first, at most MaxTargets (5).
 *   spell_bfd_item_darkwater_talwar      218762, 218767, 218769, 218771: the melee procs (one class,
 *   spell_bfd_item_bite_of_serrakis      spell_bfd_item_melee_proc, registered under each item's name). The wearer's
 *   spell_bfd_item_strike_of_the_hydra   own landed melee hit on an enemy a payout may reach, one roll per cast; the
 *   spell_bfd_item_fang_of_akumai        data triggers the tier's payout (218763, 218768, 218770, 218772).
 *   spell_bfd_item_puffer_bladder        218764 Throw Pufferfish (Puffer Bladder's Use). Refused on a target a payout
 *                                        may not reach; where the fish lands, the wearer's event queue casts the
 *                                        tier's 218765 at that spot after the fuse (the Use's DUMMY amount, 2 sec).
 *   spell_bfd_item_pufferfish_burst      218765 the burst: enemies a payout may reach that the spot can see.
 * Lucid (218766, Twilight Dreamstone) is pure data.
 *
 * Nothing is cast inside an aura or spell callback but the burst's own queued event: the fuse waits on the wearer's
 * event queue (killed with the wearer when it leaves the world), which rechecks the map instance. Every payout logs
 * one DEBUG line, "bfd-items <effect> ...", in module.dungeonbosses.
 */

#include "BlackfathomDeepsItemsLogic.h"
#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <array>
#include <list>

using namespace BlackfathomDeepsItems;

static constexpr char const* kLog = "module.dungeonbosses";

static uint64 NowMs()
{
    return static_cast<uint64>(GameTime::GetGameTimeMS().count());
}

// The spell `baseId` for the tier of the spell or aura `spellInfo` (itself a declared spell or a copy).
static uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
{
    return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
}

// The cast's stamp (an event without a spell gets an empty stamp: every one is its own attempt).
static CastStamp StampOf(Spell const* spell)
{
    if (!spell)
        return CastStamp{};

    return CastStamp{ spell, spell->GetSpellInfo()->Id, spell->m_cast_count,
        CastMoment(spell->GetDelayStart(), NowMs()) };
}

// A player, or any unit a player controls (a pet, a guardian, a charmed unit).
static bool PlayerSide(Unit const* unit)
{
    return unit->IsPlayer() || unit->IsControlledByPlayer();
}

static PayoutTarget StateOf(Unit* wearer, Unit* victim)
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

static AllyTarget AllyOf(Unit* wearer, Unit* unit)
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

static ProcCast CastOf(Unit* wearer, ProcEventInfo& eventInfo)
{
    Spell const* spell = eventInfo.GetProcSpell();
    ProcCast cast;
    cast.actorIsWearer = eventInfo.GetActor() == wearer;
    cast.wearerAlive = wearer->IsAlive();
    cast.fromItem = spell && spell->m_CastItem;
    return cast;
}

// The spell lands on its caster only: every effect's implicit targets are none or TARGET_UNIT_CASTER.
static bool SelfOnly(SpellInfo const* spellInfo)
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
static HelpfulCast HelpfulOf(Unit* wearer, ProcEventInfo& eventInfo)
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

// =====================================================================================================================
// Ghamoo-ra: Geyser Stone

// 218760 Geyser Stone (and its tier copies): the wearer's own landed helpful spell may burst a geyser under the unit it
// landed on. The helpful rule first, then one roll per cast (GeyserStoneRolls). The data rolls the chance and the
// internal cooldown and triggers the tier's 218761 at that unit.
class spell_bfd_item_geyser_stone : public AuraScript
{
    PrepareAuraScript(spell_bfd_item_geyser_stone);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return GeyserStoneRolls(_rolled, StampOf(eventInfo.GetProcSpell()), HelpfulOf(GetTarget(), eventInfo));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_bfd_item_geyser_stone::CheckProc);
    }

    CastStamp _rolled;
};

// 218761 Geyser (and its tier copies): the area keeps the wearer and the players of its group or raid, alive, never
// hostile or charmed (the engine already holds the radius and the sight from the spot), then the most injured first,
// at most the spell's MaxTargets.
class spell_bfd_item_geyser : public SpellScript
{
    PrepareSpellScript(spell_bfd_item_geyser);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        if (!wearer)
        {
            targets.clear();
            return;
        }

        targets.remove_if([wearer](WorldObject* object)
        {
            return !GeyserHolds(AllyOf(wearer, object->ToUnit()));
        });
        targets.sort([](WorldObject const* lhs, WorldObject const* rhs)
        {
            return MoreInjured(lhs->ToUnit()->GetHealthPct(), rhs->ToUnit()->GetHealthPct());
        });
        targets.resize(CappedCount(targets.size(), GetSpellInfo()->MaxAffectedTargets));
        LOG_DEBUG(kLog, "bfd-items geyser {} heals {} allies", wearer->GetGUID().ToString(), targets.size());
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_bfd_item_geyser::FilterTargets, EFFECT_0,
            TARGET_UNIT_DEST_AREA_ALLY);
    }
};

// =====================================================================================================================
// Lady Sarevess, Old Serra'kis, Aku'mai: the melee procs

// 218762 Darkwater Talwar, 218767 Bite of Serra'kis, 218769 Strike of the Hydra, 218771 Fang of Aku'mai (and their
// tier copies): the wearer's own landed melee swing or ability may land the item's payout on the enemy hit. The payout
// rule first, then one roll per cast (MeleeProcRolls: a cleave or a Whirlwind rolls for its first enemy that passes).
// The data rolls the chance and the internal cooldown and triggers the tier's payout.
class spell_bfd_item_melee_proc : public AuraScript
{
    PrepareAuraScript(spell_bfd_item_melee_proc);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return MeleeProcRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_bfd_item_melee_proc::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Gelihast: Puffer Bladder

// 218764 Throw Pufferfish (Puffer Bladder's Use, and its tier copies): refused on a target a payout may not reach (not
// in combat, under a breakable crowd control, on a player's side) or that is immune to Nature damage. When the fish
// lands (the Use's hit, after its flight), the spot is the target's position then; the wearer's event queue casts the
// tier's 218765 there after the fuse, if the wearer is still alive in the world on the map instance it threw from.
class spell_bfd_item_puffer_bladder : public SpellScript
{
    PrepareSpellScript(spell_bfd_item_puffer_bladder);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ TierSpell(spellInfo, SPELL_PUFFERFISH_BURST) });
    }

    SpellCastResult CheckTarget()
    {
        Unit* wearer = GetCaster();
        Unit* target = GetExplTargetUnit();
        bool const natureImmune = target && target->IsImmunedToDamageOrSchool(SPELL_SCHOOL_MASK_NATURE);
        if (!wearer || !PufferAccepts(StateOf(wearer, target), natureImmune))
            return SPELL_FAILED_BAD_TARGETS;

        return SPELL_CAST_OK;
    }

    void HandleLanding(SpellEffIndex effIndex)
    {
        Unit* wearer = GetCaster();
        Unit* target = GetHitUnit();
        if (!wearer || !target)
            return;

        uint32 const burst = TierSpell(GetSpellInfo(), SPELL_PUFFERFISH_BURST);
        uint32 const fuseMs = PufferFuseMs(GetSpellInfo()->Effects[effIndex].CalcValue());
        PufferSpot const spot{ target->GetPositionX(), target->GetPositionY(), target->GetPositionZ() };
        FuseStart const start{ wearer->GetMapId(), wearer->GetInstanceId() };
        wearer->m_Events.AddEventAtOffset([wearer, burst, spot, start]()
        {
            FuseEnd now;
            now.wearerInWorld = wearer->IsInWorld();
            now.wearerAlive = wearer->IsAlive();
            now.wearerMapId = wearer->GetMapId();
            now.wearerInstanceId = wearer->GetInstanceId();
            if (!PufferBursts(start, now))
                return;

            wearer->CastSpell(spot.x, spot.y, spot.z, burst, true);
            LOG_DEBUG(kLog, "bfd-items pufferfish {} burst at ({:.1f}, {:.1f}, {:.1f})", wearer->GetGUID().ToString(),
                spot.x, spot.y, spot.z);
        }, Milliseconds(fuseMs));
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_bfd_item_puffer_bladder::CheckTarget);
        OnEffectHitTarget += SpellEffectFn(spell_bfd_item_puffer_bladder::HandleLanding, EFFECT_0, SPELL_EFFECT_DUMMY);
    }
};

// 218765 Pufferfish Burst (and its tier copies): the area keeps enemies a payout may reach that the spot can see (the
// spell ignores line of sight, so the engine skips its own check from the wearer); the engine then keeps MaxTargets
// of them at random.
class spell_bfd_item_pufferfish_burst : public SpellScript
{
    PrepareSpellScript(spell_bfd_item_pufferfish_burst);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* wearer = GetCaster();
        WorldLocation const* spot = GetExplTargetDest();
        if (!wearer || !spot)
        {
            targets.clear();
            return;
        }

        targets.remove_if([wearer, spot](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !PufferBurstHolds(StateOf(wearer, unit),
                unit->IsWithinLOS(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ()));
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_bfd_item_pufferfish_burst::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

void AddSC_blackfathom_deeps_items()
{
    RegisterSpellScript(spell_bfd_item_geyser_stone);
    RegisterSpellScript(spell_bfd_item_geyser);
    RegisterSpellScriptWithArgs(spell_bfd_item_melee_proc, "spell_bfd_item_darkwater_talwar");
    RegisterSpellScriptWithArgs(spell_bfd_item_melee_proc, "spell_bfd_item_bite_of_serrakis");
    RegisterSpellScriptWithArgs(spell_bfd_item_melee_proc, "spell_bfd_item_strike_of_the_hydra");
    RegisterSpellScriptWithArgs(spell_bfd_item_melee_proc, "spell_bfd_item_fang_of_akumai");
    RegisterSpellScript(spell_bfd_item_puffer_bladder);
    RegisterSpellScript(spell_bfd_item_pufferfish_burst);
}

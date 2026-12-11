/*
 * mod-dungeon-bosses, Blackfathom Deeps: the hard mode item effects of the Blackfathom Deeps gear stage (BFDG-HM,
 * HANDOFF section 4.3; designer text: docs/dungeons/blackfathom-deeps-rework.md ## Loot, "Hard mode: Aku'mai, The
 * Void", ruling 58). The spells are apps/dbc-tools/source/items/blackfathom_deeps_hard_mode_effects.py; every heal and
 * absorb number is potency, so nothing here sizes one. The Cloak (scale="budget") carries its own copies on every tier
 * above 71, bound to the same script, so it never casts its absorb by the base id: ItemSpellCopies::Resolve (the
 * generated ItemSpellCopies.h) gives the copy in the tier of the aura it runs for. The Vial's copies reach their own
 * pool and tick through the spell data (the copies remap the trigger spells). Ids are mirrored in
 * BlackfathomDeepsHardModeItemsLogic.h; the shared rules are BlackfathomDeepsItemsCommon.h.
 *
 *   spell_bfd_item_void_touched_fang         218800 Void-touched Fang (Equip). The wearer's own damaging spell (not
 *                                            an item's) on an enemy a payout may reach, one roll per cast; a proc
 *                                            casts Shadow Seep 218801 on the target (one spell for every tier).
 *   spell_bfd_item_cloak_of_dark_protection  218802 Cloak of Dark Protection (Equip, DUMMY with a TAKEN_DAMAGE proc). A
 *                                            hit that leaves the wearer alive below the threshold (effect 1's amount)
 *                                            while Darkness Spent (218804) is not up wraps it: the wearer gets the
 *                                            lockout and casts the tier's 218803 (Dark Protection) on itself.
 *   spell_bfd_item_cleansing_pool            218806 the pool: the wearer and players of its group or raid, alive,
 *                                            never hostile or charmed, in sight of the pool.
 *   spell_bfd_item_cleansing_pool_wash       218807 the pool's tick: one harmful Magic, Poison or Disease aura off the
 *                                            ally, one stack, picked at random among the washable ones.
 * Shadow Seep (218801), Dark Protection (218803), Darkness Spent (218804) and the Use, Clean Water (218805), are pure
 * data.
 *
 * Nothing is cast inside an aura removal: the Fang and the Cloak cast from their proc handlers (the Jawbone's and the
 * Ringside Bell's shape), the pool's ticks are the engine's own periodic trigger, and the wash removes the aura from
 * its spell effect handler, as a dispel does. Every payout logs one DEBUG line, "bfd-hm-items <effect> ...", in
 * module.dungeonbosses.
 */

#include "BlackfathomDeepsHardModeItemsLogic.h"
#include "DynamicObject.h"
#include "GameTime.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "Player.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <vector>

using namespace BlackfathomDeepsHardModeItems;

static constexpr char const* kLog = "module.dungeonbosses";

static uint64 NowMs()
{
    return static_cast<uint64>(GameTime::GetGameTimeMS().count());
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

// The wearer's own cast (or swing), never an item's (a Use, a potion, a grenade).
static ProcCast CastOf(Unit* wearer, ProcEventInfo& eventInfo)
{
    Spell const* spell = eventInfo.GetProcSpell();
    ProcCast cast;
    cast.actorIsWearer = eventInfo.GetActor() == wearer;
    cast.wearerAlive = wearer->IsAlive();
    cast.fromItem = spell && spell->m_CastItem;
    return cast;
}

// =====================================================================================================================
// Aku'mai, The Void: Void-touched Fang

// 218800 Void-touched Fang: a landed damaging spell of the wearer's own may leave Shadow Seep on the target. Only an
// enemy alive, attackable, in combat, not under a breakable crowd control and never player side; then one roll per
// cast (FangRolls: the filters first, so a refused target never spends the cast's roll). The Seep's stacking and
// refresh are the engine's (CumulativeAura 3).
class spell_bfd_item_void_touched_fang : public AuraScript
{
    PrepareAuraScript(spell_bfd_item_void_touched_fang);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_SHADOW_SEEP });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return FangRolls(_rolled, StampOf(eventInfo.GetProcSpell()), CastOf(wearer, eventInfo),
            StateOf(wearer, eventInfo.GetActionTarget()));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        if (!victim)
            return;

        wearer->CastSpell(victim, SPELL_SHADOW_SEEP, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "bfd-hm-items void-touched fang {} seeped {}", wearer->GetGUID().ToString(),
            victim->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_bfd_item_void_touched_fang::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_bfd_item_void_touched_fang::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Aku'mai, The Void: Cloak of Dark Protection

// 218802 (and its tier copies), on the wearer: any damage taken (a boss's triggered spell too: TRIGGERED_CAN_PROC)
// that leaves the wearer alive below the threshold, with no Darkness Spent up, wraps it. The wearer gets the lockout
// first, then casts its tier's absorb on itself. The DUMMY's default proc does nothing useful, so it is prevented.
class spell_bfd_item_cloak_of_dark_protection : public AuraScript
{
    PrepareAuraScript(spell_bfd_item_cloak_of_dark_protection);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ ItemSpellCopies::Resolve(spellInfo->Id, SPELL_DARK_PROTECTION),
            SPELL_DARKNESS_SPENT });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* wearer = GetTarget();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        if (!threshold)
            return false;

        CloakState state;
        state.wearerAlive = wearer->IsAlive();
        state.belowThreshold = HealthUnderPct(wearer->GetHealth(), wearer->GetMaxHealth(), threshold->GetAmount());
        state.spent = wearer->HasAura(SPELL_DARKNESS_SPENT);
        return CloakWraps(state);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_DARKNESS_SPENT, true);
        wearer->CastSpell(wearer, ItemSpellCopies::Resolve(GetSpellInfo()->Id, SPELL_DARK_PROTECTION), true, nullptr,
            aurEff);
        LOG_DEBUG(kLog, "bfd-hm-items cloak of dark protection wrapped {}", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_bfd_item_cloak_of_dark_protection::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_bfd_item_cloak_of_dark_protection::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// =====================================================================================================================
// Aku'mai, The Void: Vial of Clean Water

// 218806 Cleansing Pool (and its tier copies): the dynobject admits units friendly to the wearer; this keeps the
// wearer and players of its group or raid, alive, never hostile or charmed, in sight of the pool (the tick ignores
// line of sight, so the engine's own check from the wearer is skipped and made here from the pool). Rerun at every
// target update: a unit that stops passing loses the aura.
class spell_bfd_item_cleansing_pool : public AuraScript
{
    PrepareAuraScript(spell_bfd_item_cleansing_pool);

    bool CheckAreaTarget(Unit* target)
    {
        Unit* wearer = GetCaster();
        DynamicObject* pool = GetDynobjOwner();
        if (!wearer || !pool || !target)
            return false;

        return AreaAllyHolds(AllyOf(wearer, target), pool->IsWithinLOSInMap(target));
    }

    void Register() override
    {
        DoCheckAreaTarget += AuraCheckAreaTargetFn(spell_bfd_item_cleansing_pool::CheckAreaTarget);
    }
};

// 218807 Cleansing Pool, the tick (and its tier copies), effect 2: one harmful Magic, Poison or Disease aura off the
// ally, whatever the wearer's class (G13 A). The candidates are the ally's visible auras (the auras a dispel sees);
// the pick is uniform among the washable ones (PickWash), and the wash takes one stack or charge, as a dispel's count
// of 1 does.
class spell_bfd_item_cleansing_pool_wash : public SpellScript
{
    PrepareSpellScript(spell_bfd_item_cleansing_pool_wash);

    void HandleWash(SpellEffIndex /*effIndex*/)
    {
        Unit* wearer = GetCaster();
        Unit* ally = GetHitUnit();
        if (!wearer || !ally)
            return;

        std::vector<Aura*> auras;
        std::vector<WashCandidate> candidates;
        for (auto const& visible : *ally->GetVisibleAuras())
        {
            AuraApplication const* application = visible.second;
            Aura* aura = application->GetBase();
            SpellInfo const* info = aura->GetSpellInfo();
            WashCandidate candidate;
            candidate.harmful = !application->IsPositive();
            candidate.dispelType = info->Dispel;
            candidate.passive = aura->IsPassive();
            candidate.noImmunities = info->HasAttribute(SPELL_ATTR0_NO_IMMUNITIES);
            candidate.banish = info->Mechanic == MECHANIC_BANISH;
            auras.push_back(aura);
            candidates.push_back(candidate);
        }

        std::size_t const washable = WashableCount(candidates.data(), candidates.size());
        if (washable == 0)
            return;

        std::size_t const pick = PickWash(candidates.data(), candidates.size(), urand(0, washable - 1));
        if (pick >= auras.size())
            return;

        Aura const* washed = auras[pick];
        uint32 const washedId = washed->GetId();
        ally->RemoveAurasDueToSpellByDispel(washedId, GetSpellInfo()->Id, washed->GetCasterGUID(), wearer, 1);
        LOG_DEBUG(kLog, "bfd-hm-items cleansing pool {} washed {} off {}", wearer->GetGUID().ToString(), washedId,
            ally->GetGUID().ToString());
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_bfd_item_cleansing_pool_wash::HandleWash, EFFECT_1,
            SPELL_EFFECT_SCRIPT_EFFECT);
    }
};

void AddSC_blackfathom_deeps_hard_mode_items()
{
    RegisterSpellScript(spell_bfd_item_void_touched_fang);
    RegisterSpellScript(spell_bfd_item_cloak_of_dark_protection);
    RegisterSpellScript(spell_bfd_item_cleansing_pool);
    RegisterSpellScript(spell_bfd_item_cleansing_pool_wash);
}

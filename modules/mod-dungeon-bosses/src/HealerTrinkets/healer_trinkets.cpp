/*
 * mod-dungeon-bosses: the healer trinket effects (healer trinket effects stage 1, 2026-12-09; user pick A for all
 * four). The spells are apps/dbc-tools/source/items/{ragefire_chasm,blackrock_depths,scarlet_monastery}_effects.py and
 * zul_farrak_effects.py; every heal is potency, so nothing here sizes a heal. A scaled effect casts its tier's copy
 * (ItemSpellCopies::Resolve, the generated ItemSpellCopies.h). Ids are mirrored in HealerTrinketsLogic.h.
 *
 *   spell_rfc_item_shard_of_the_blood_filled_orb  213508 Shard of the Blood Filled Orb (Equip, PROC_TRIGGER_SPELL).
 *                                                 One roll per helpful cast; the data rolls 15% with a 40 sec
 *                                                 internal cooldown and triggers the tier's 213509 on the wearer.
 *   spell_brd_item_undying_ember                  206854 Undying Ember (Equip, PROC_TRIGGER_SPELL). Every helpful
 *                                                 cast (one per cast) leaves the tier's 206855 on its target, none
 *                                                 while the wearer is Burnt Out (206857).
 *   spell_brd_item_smoldering_ember               206855 Smoldering Ember (the ember, TAKEN_DAMAGE, 1 charge). The
 *                                                 first hit that leaves the ally alive below the threshold bursts it:
 *                                                 the ally casts the tier's 206856 on itself for the wearer, and the
 *                                                 wearer gets Burnt Out.
 *   spell_sm_item_whitemanes_vigil                212024 Whitemane's Vigil (Use, SCHOOL_ABSORB). Absorbs the first
 *                                                 blow that would kill, ends, and the ally casts the tier's 212025 on
 *                                                 itself for the wearer (Guardian Spirit's shape).
 *   spell_zf_item_martyrs_reliquary               213809 Martyr's Reliquary (Use). The spell takes the health cost
 *                                                 (effect 2's percent, never below 1 health); the aura spends a
 *                                                 charge only on the wearer's own helpful cast, one per cast.
 * Orb's Quickening (213509), Ember's Rebirth (206856), Burnt Out (206857) and Vigil's Mercy (212025) are pure data.
 *
 * Every payout logs one DEBUG line, "healer-trinkets <effect> ...", in module.dungeonbosses.
 */

#include "GameTime.h"
#include "HealerTrinketsLogic.h"
#include "ItemSpellCopies.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace HealerTrinkets;

static constexpr char const* kLog = "module.dungeonbosses";

// The spell `baseId` for the tier of the spell or aura `spellInfo` (itself a declared spell or a copy).
static uint32 TierSpell(SpellInfo const* spellInfo, uint32 baseId)
{
    return ItemSpellCopies::Resolve(spellInfo->Id, baseId);
}

// True the first time a cast reaches the proc check, false for its later targets (an event without a spell is always
// a first time). Called from DoCheckProc, before the engine's roll.
static bool FirstRollOfCast(CastStamp& rolled, Spell const* spell)
{
    if (!spell)
        return true;

    CastStamp const now{ spell, spell->GetSpellInfo()->Id, spell->m_cast_count,
        CastMoment(spell->GetDelayStart(), static_cast<uint64>(GameTime::GetGameTimeMS().count())) };
    if (SameCast(rolled, now))
        return false;

    rolled = now;
    return true;
}

// The helpful rule's inputs: who cast, from what, on whom.
static HelpfulCast HelpfulOf(Unit* wearer, ProcEventInfo& eventInfo)
{
    Spell const* spell = eventInfo.GetProcSpell();
    Unit* target = eventInfo.GetActionTarget();
    HelpfulCast cast;
    cast.actorIsWearer = eventInfo.GetActor() == wearer;
    cast.wearerAlive = wearer->IsAlive();
    cast.fromItem = spell && spell->m_CastItem;
    cast.targetExists = target && target->IsInWorld();
    cast.targetAlive = cast.targetExists && target->IsAlive();
    cast.targetFriendly = cast.targetExists && (target == wearer || wearer->IsFriendlyTo(target));
    return cast;
}

// =====================================================================================================================
// Ragefire Chasm: Shard of the Blood Filled Orb

// 213508 (and its tier copies): the wearer's own landed helpful spell may grant the haste buff. One roll per cast; the
// data rolls the chance and the internal cooldown and triggers the tier's 213509 on the wearer.
class spell_rfc_item_shard_of_the_blood_filled_orb : public AuraScript
{
    PrepareAuraScript(spell_rfc_item_shard_of_the_blood_filled_orb);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!IsHelpfulCast(HelpfulOf(GetTarget(), eventInfo)))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_rfc_item_shard_of_the_blood_filled_orb::CheckProc);
    }

    CastStamp _rolled;
};

// =====================================================================================================================
// Blackrock Depths: Undying Ember

// 206854 (and its tier copies): every helpful cast of the wearer's (one per cast) leaves the tier's ember on its
// target; the data triggers it at 100%. None while the wearer is Burnt Out.
class spell_brd_item_undying_ember : public AuraScript
{
    PrepareAuraScript(spell_brd_item_undying_ember);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BURNT_OUT });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!EmberPlaced(HelpfulOf(wearer, eventInfo), wearer->HasAura(SPELL_BURNT_OUT)))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_brd_item_undying_ember::CheckProc);
    }

    CastStamp _rolled;
};

// 206855 (and its tier copies), on the ally: a hit (any source, a triggered one too: TRIGGERED_CAN_PROC) that leaves
// the ally alive below the threshold (effect 1's amount) bursts the ember while the wearer is on the map, alive and not
// Burnt Out. The ally casts the tier's heal on itself with the wearer as its original caster (no range or sight to
// check; the wearer's healing bonuses apply), then the wearer gets Burnt Out. The data's one charge ends the ember.
class spell_brd_item_smoldering_ember : public AuraScript
{
    PrepareAuraScript(spell_brd_item_smoldering_ember);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_EMBERS_REBIRTH, SPELL_BURNT_OUT });
    }

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* ally = GetTarget();
        Unit* wearer = GetCaster();
        AuraEffect const* threshold = GetEffect(EFFECT_0);
        if (!threshold)
            return false;

        EmberState state;
        state.allyAlive = ally->IsAlive();
        state.belowThreshold = ally->HealthBelowPct(threshold->GetAmount());
        state.wearerFound = wearer != nullptr;
        state.wearerAlive = wearer && wearer->IsAlive();
        state.wearerBurntOut = wearer && wearer->HasAura(SPELL_BURNT_OUT);
        return EmberBursts(state);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* ally = GetTarget();
        Unit* wearer = GetCaster();
        if (!wearer)
            return;

        ally->CastSpell(ally, TierSpell(GetSpellInfo(), SPELL_EMBERS_REBIRTH), true, nullptr, aurEff,
            wearer->GetGUID());
        wearer->CastSpell(wearer, SPELL_BURNT_OUT, true);
        LOG_DEBUG(kLog, "healer-trinkets ember {} burst on {}", wearer->GetGUID().ToString(),
            ally->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_brd_item_smoldering_ember::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_brd_item_smoldering_ember::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// =====================================================================================================================
// Scarlet Monastery: Whitemane's Vigil Candle

// 212024 (and its tier copies), on the ally: an unlimited absorb that takes only a blow that would kill. That blow is
// absorbed whole, the vigil ends (before the heal, so nothing else reads it), and the ally casts the tier's heal on
// itself with the wearer as its original caster. Absorbing only the lethal part would let the heal, which lands before
// the hit, overheal and leave the ally at 1 health. A player off the map's bounds dies anyway.
class spell_sm_item_whitemanes_vigil : public AuraScript
{
    PrepareAuraScript(spell_sm_item_whitemanes_vigil);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_VIGILS_MERCY });
    }

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        amount = -1;
    }

    void Absorb(AuraEffect* /*aurEff*/, DamageInfo& dmgInfo, uint32& absorbAmount)
    {
        Unit* ally = GetTarget();
        Player const* player = ally->ToPlayer();
        bool const outOfBounds = player && player->HasPlayerFlag(PLAYER_FLAGS_IS_OUT_OF_BOUNDS);
        if (!VigilSaves(dmgInfo.GetDamage(), ally->GetHealth(), outOfBounds))
        {
            absorbAmount = 0;
            return;
        }

        uint32 const mercy = TierSpell(GetSpellInfo(), SPELL_VIGILS_MERCY);
        ObjectGuid const wearerGuid = GetCasterGUID();
        absorbAmount = dmgInfo.GetDamage();
        Remove(AURA_REMOVE_BY_ENEMY_SPELL);
        ally->CastSpell(ally, mercy, true, nullptr, nullptr, wearerGuid);
        LOG_DEBUG(kLog, "healer-trinkets vigil {} saved {}", wearerGuid.ToString(), ally->GetGUID().ToString());
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_sm_item_whitemanes_vigil::CalculateAmount, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB);
        OnEffectAbsorb += AuraEffectAbsorbFn(spell_sm_item_whitemanes_vigil::Absorb, EFFECT_0);
    }
};

// =====================================================================================================================
// Zul'Farrak: Martyr's Reliquary

// 213809, the Use: effect 2 (DUMMY) takes its percent of the wearer's maximum health, never below 1 health. No combat
// log line (Life Tap's shape), so nothing procs on it and no damage is credited.
class spell_zf_item_martyrs_reliquary : public SpellScript
{
    PrepareSpellScript(spell_zf_item_martyrs_reliquary);

    void HandleCost(SpellEffIndex /*effIndex*/)
    {
        Unit* wearer = GetCaster();
        if (!wearer || !wearer->IsAlive())
            return;

        uint32 const cost = ReliquaryCost(wearer->GetMaxHealth(), wearer->GetHealth(), GetEffectValue());
        if (cost)
            wearer->ModifyHealth(-int32(cost));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_zf_item_martyrs_reliquary::HandleCost, EFFECT_1, SPELL_EFFECT_DUMMY);
    }
};

// 213809, the aura: healing done +30% for 3 charges. A charge goes only on the wearer's own helpful cast, one per cast
// (an area heal spends one, not one per target); the data's charges end the aura.
class spell_zf_item_martyrs_reliquary_aura : public AuraScript
{
    PrepareAuraScript(spell_zf_item_martyrs_reliquary_aura);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (!IsHelpfulCast(HelpfulOf(GetTarget(), eventInfo)))
            return false;

        return FirstRollOfCast(_rolled, eventInfo.GetProcSpell());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_zf_item_martyrs_reliquary_aura::CheckProc);
    }

    CastStamp _rolled;
};

void AddSC_healer_trinkets()
{
    RegisterSpellScript(spell_rfc_item_shard_of_the_blood_filled_orb);
    RegisterSpellScript(spell_brd_item_undying_ember);
    RegisterSpellScript(spell_brd_item_smoldering_ember);
    RegisterSpellScript(spell_sm_item_whitemanes_vigil);
    RegisterSpellAndAuraScriptPair(spell_zf_item_martyrs_reliquary, spell_zf_item_martyrs_reliquary_aura);
}

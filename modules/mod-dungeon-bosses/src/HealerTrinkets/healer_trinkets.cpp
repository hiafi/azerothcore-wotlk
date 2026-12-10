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
 *   spell_sm_item_whitemanes_vigil                212024 Whitemane's Vigil (Use, SCHOOL_ABSORB). Absorbs the lethal
 *                                                 part of the first blow that would kill (the ally is left at 1
 *                                                 health), ends, and on the ally's next update the ally casts the
 *                                                 tier's 212025 on itself for the wearer.
 *   spell_zf_item_martyrs_reliquary               213809 Martyr's Reliquary (Use). The spell takes the health cost
 *                                                 (effect 2's percent, never below 1 health); the aura spends a
 *                                                 charge only on the wearer's own helpful cast, one per cast.
 * Orb's Quickening (213509), Ember's Rebirth (206856), Burnt Out (206857) and Vigil's Mercy (212025) are pure data.
 *
 * "Helpful spells" leave out self-only spells (every effect lands on the caster only: seals, forms, mounts, crafts).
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
#include <array>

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
    Spell const* spell = eventInfo.GetProcSpell();
    SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
    Unit* target = eventInfo.GetActionTarget();
    HelpfulCast cast;
    cast.actorIsWearer = eventInfo.GetActor() == wearer;
    cast.wearerAlive = wearer->IsAlive();
    cast.fromItem = spell && spell->m_CastItem;
    cast.selfOnlySpell = !spellInfo || SelfOnly(spellInfo);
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

// What the ally's other absorbs can still take of a blow of `school`: the other SCHOOL_ABSORB effects with an amount
// left (an unlimited one, -1, is another cheat death and is not counted) and Mana Shield (its amount, not capped by
// the mana it would drain: an estimate). The vigil may be asked before them (AbsorbAuraOrderPred ranks few absorbs).
static uint64 OtherAbsorbs(Unit const* ally, AuraEffect const* vigil, SpellSchoolMask school)
{
    uint64 total = 0;
    for (AuraType type : { SPELL_AURA_SCHOOL_ABSORB, SPELL_AURA_MANA_SHIELD })
        for (AuraEffect const* absorb : ally->GetAuraEffectsByType(type))
            if (absorb != vigil && absorb->GetAmount() > 0 && (absorb->GetMiscValue() & school))
                total += uint64(absorb->GetAmount());

    return total;
}

// 212024 (and its tier copies), on the ally: an unlimited absorb that takes only the lethal part of a blow (user
// decision 2026-12-09): the ally is left at 1 health, the vigil ends, and on the ally's next update (after the blow
// has landed, so the heal cannot overheal into it) the ally casts the tier's heal on itself with the wearer as its
// original caster. A blow the ally's other absorbs would stop does not spend it (review finding 1). A player off the
// map's bounds dies anyway.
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

    void Absorb(AuraEffect* aurEff, DamageInfo& dmgInfo, uint32& absorbAmount)
    {
        Unit* ally = GetTarget();
        Player const* player = ally->ToPlayer();
        bool const outOfBounds = player && player->HasPlayerFlag(PLAYER_FLAGS_IS_OUT_OF_BOUNDS);
        absorbAmount = VigilAbsorb(dmgInfo.GetDamage(), OtherAbsorbs(ally, aurEff, dmgInfo.GetSchoolMask()),
            ally->GetHealth(), outOfBounds);
        if (!absorbAmount)
            return;

        uint32 const mercy = TierSpell(GetSpellInfo(), SPELL_VIGILS_MERCY);
        ObjectGuid const wearerGuid = GetCasterGUID();
        Remove(AURA_REMOVE_BY_ENEMY_SPELL);
        // The ally's own event queue: it goes with the ally, so the pointer is valid when it runs.
        ally->m_Events.AddEventAtOffset([ally, mercy, wearerGuid]()
        {
            if (!ally->IsInWorld() || !ally->IsAlive())
                return;

            ally->CastSpell(ally, mercy, true, nullptr, nullptr, wearerGuid);
        }, Milliseconds(0));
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

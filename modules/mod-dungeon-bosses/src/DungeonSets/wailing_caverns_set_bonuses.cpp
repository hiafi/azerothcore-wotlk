/*
 * mod-dungeon-bosses, dungeon sets: Embrace of the Viper, stock ItemSet 162 restated for the Wailing Caverns gear
 * (docs/dungeons/wailing-caverns-rework.md ## Loot, "The set", ruling 65). The spells are
 * apps/dbc-tools/source/items/wailing_caverns_sets.py; every number a tooltip shows lives in the spell data, the ids
 * and the haste rule in WailingCavernsSetLogic.h.
 *
 *   spell_wc_set_vipers_bite      218590: one landed melee or ranged hit per cast: the poison 218591 at the hit's
 *                                 target. The engine rolls the chance after CheckProc, with Proc Chance applied
 *                                 (Aura::CalcProcChance: a set bonus carries no item).
 *   spell_wc_set_vipers_bite_dot  218591: when the Bite is applied or reapplied to a target (never on a tick), a
 *                                 wearer with the 5 piece marker 218592 gains the haste 218593 for the Bite's full
 *                                 duration (user ruling 2026-12-08, G2 B amended). Deferred one update, so the Bite's
 *                                 final duration is known and nothing casts inside the aura handler.
 *
 * Payouts carry SPELL_ATTR3_SUPPRESS_CASTER_PROCS, so the Bite's application feeds no proc.
 *
 * Every effect logs one DEBUG line, "wc-set <effect> ...", in module.dungeonbosses.
 */

#include "WailingCavernsSetLogic.h"
#include "GameTime.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraDefines.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace WailingCavernsSet;

static_assert(kProcDoneMeleeAutoAttack == PROC_FLAG_DONE_MELEE_AUTO_ATTACK &&
    kProcDoneSpellMeleeDmgClass == PROC_FLAG_DONE_SPELL_MELEE_DMG_CLASS &&
    kProcDoneRangedAutoAttack == PROC_FLAG_DONE_RANGED_AUTO_ATTACK &&
    kProcDoneSpellRangedDmgClass == PROC_FLAG_DONE_SPELL_RANGED_DMG_CLASS &&
    kProcDonePeriodic == PROC_FLAG_DONE_PERIODIC, "WailingCavernsSetLogic.h proc flags drifted from SpellMgr.h");
static_assert(kHandleReal == AURA_EFFECT_HANDLE_REAL && kHandleSendForClient == AURA_EFFECT_HANDLE_SEND_FOR_CLIENT &&
    kHandleChangeAmount == AURA_EFFECT_HANDLE_CHANGE_AMOUNT && kHandleReapply == AURA_EFFECT_HANDLE_REAPPLY &&
    kHandleStat == AURA_EFFECT_HANDLE_STAT && kHandleSkill == AURA_EFFECT_HANDLE_SKILL &&
    kEmbraceHandleMask == AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK,
    "WailingCavernsSetLogic.h handle modes drifted from SpellAuraDefines.h");

static constexpr char const* kLog = "module.dungeonbosses";

// The engine side of WailingCavernsSet::CastGuard (the Dire Maul set scripts' shape): one per aura script instance.
class WailingCavernsCastGuard
{
public:
    bool First(ProcEventInfo& eventInfo)
    {
        CastEvent event;
        Spell const* spell = eventInfo.GetProcSpell();
        event.periodic = (eventInfo.GetTypeMask() & PROC_FLAG_DONE_PERIODIC) != 0;
        if (spell)
        {
            event.spellKey = reinterpret_cast<std::uintptr_t>(spell);
            event.spellId = spell->GetSpellInfo() ? spell->GetSpellInfo()->Id : 0;
            Unit const* castTarget = spell->m_targets.GetUnitTarget();
            event.castTarget = castTarget ? castTarget->GetGUID().GetRawValue() : 0;
        }
        Unit const* actionTarget = eventInfo.GetActionTarget();
        event.actionTarget = actionTarget ? actionTarget->GetGUID().GetRawValue() : 0;
        event.timeMs = int64(GameTime::GetGameTimeMS().count());
        return _guard.First(event);
    }

private:
    CastGuard _guard;
};

// 218590 Viper's Bite: one landed melee or ranged hit per cast may envenom its target.
class spell_wc_set_vipers_bite : public AuraScript
{
    PrepareAuraScript(spell_wc_set_vipers_bite);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_VIPERS_BITE_DOT });
    }

    static bool Biteable(Unit* wearer, Unit* target)
    {
        return target && target != wearer && target->IsAlive() && wearer->IsValidAttackTarget(target);
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!wearer->IsAlive() || eventInfo.GetActor() != wearer || !eventInfo.GetDamageInfo() ||
            !Biteable(wearer, eventInfo.GetActionTarget()))
            return false;

        return _guard.First(eventInfo);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        if (!Biteable(wearer, target))
            return;

        wearer->CastSpell(target, SPELL_VIPERS_BITE_DOT, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "wc-set vipers bite {} envenomed {}", wearer->GetGUID().ToString(),
            target->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_wc_set_vipers_bite::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_wc_set_vipers_bite::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    WailingCavernsCastGuard _guard;
};

// The 5 piece haste for the wearer's Bite on `targetGuid`: the Bite's full duration, never shortening an earlier
// Bite's buff. Runs one update after the Bite landed (the Spell sets a refreshed Bite's final duration after the
// reapply handler), from the wearer's own event queue.
static void GrantEmbraceOfTheViper(ObjectGuid wearerGuid, ObjectGuid targetGuid)
{
    Player* wearer = ObjectAccessor::FindPlayer(wearerGuid);
    if (!wearer || !wearer->IsInWorld() || !wearer->IsAlive() || !wearer->HasAura(SPELL_EMBRACE_OF_THE_VIPER))
        return;

    Unit* target = ObjectAccessor::GetUnit(*wearer, targetGuid);
    Aura const* bite = target ? target->GetAura(SPELL_VIPERS_BITE_DOT, wearerGuid) : nullptr;
    if (!bite)
        return;

    Aura const* earlier = wearer->GetAura(SPELL_EMBRACE_OF_THE_VIPER_HASTE, wearerGuid);
    std::int32_t const duration = EmbraceDurationMs(bite->GetMaxDuration(), earlier ? earlier->GetDuration() : 0);
    if (!duration)
        return;

    wearer->CastSpell(wearer, SPELL_EMBRACE_OF_THE_VIPER_HASTE, true);
    Aura* haste = wearer->GetAura(SPELL_EMBRACE_OF_THE_VIPER_HASTE, wearerGuid);
    if (!haste)
        return;

    haste->SetMaxDuration(duration);
    haste->SetDuration(duration);
    LOG_DEBUG(kLog, "wc-set embrace of the viper {} haste for {} ms (bite on {})", wearerGuid.ToString(), duration,
        targetGuid.ToString());
}

// 218591 Viper's Bite (the poison): its application or reapplication grants Embrace of the Viper to a 5 piece wearer.
// Registered for AURA_EFFECT_HANDLE_REAL and AURA_EFFECT_HANDLE_REAPPLY only (kEmbraceHandleMask): a new Bite, or the
// same wearer's new Bite refreshing the old one (Aura::SetStackAmount reapplies the effect). The periodic ticks call no
// apply handler, so they never give or extend the haste.
class spell_wc_set_vipers_bite_dot : public AuraScript
{
    PrepareAuraScript(spell_wc_set_vipers_bite_dot);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_EMBRACE_OF_THE_VIPER, SPELL_EMBRACE_OF_THE_VIPER_HASTE });
    }

    void AfterApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes mode)
    {
        Unit* wearer = GetCaster();
        if (!GrantsEmbrace(mode) || !wearer || !wearer->IsPlayer() || !wearer->HasAura(SPELL_EMBRACE_OF_THE_VIPER))
            return;

        ObjectGuid const wearerGuid = wearer->GetGUID();
        ObjectGuid const targetGuid = GetTarget()->GetGUID();
        wearer->m_Events.AddEventAtOffset([wearerGuid, targetGuid]()
        {
            GrantEmbraceOfTheViper(wearerGuid, targetGuid);
        }, Milliseconds(0));
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_wc_set_vipers_bite_dot::AfterApply, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

void AddSC_wailing_caverns_set_bonuses()
{
    RegisterSpellScript(spell_wc_set_vipers_bite);
    RegisterSpellScript(spell_wc_set_vipers_bite_dot);
}

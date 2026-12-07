/*
 * mod-dungeon-bosses, dungeon sets: the Dire Maul jewelry sets (docs/dungeons/dire-maul-rework.md ## Loot, "Jewelry
 * sets", rulings 117 and 123). The spells are apps/dbc-tools/source/items/dire_maul_sets.py; every number a tooltip
 * shows lives in the spell data, the script numbers in DireMaulSetLogic.h.
 *
 *   spell_dmaul_set_eye_of_the_demon         217070: the hit that takes the wearer from 35% health or more to below
 *                                            35%, not while Closed Eye (217072) is on: the shield 217071, then the
 *                                            lockout 217072 once the shield landed.
 *   spell_dmaul_set_eye_of_the_demon_shield  217071: absorbs 10% of the wearer's maximum health.
 *   spell_dmaul_set_emerald_tempest          217075: the wearer's heal on a player (the wearer included, no pets)
 *                                            below 35% before it landed: 217076 (2% of maximum mana) on the wearer.
 *   spell_dmaul_set_elder_magus_guile        217080: one spell critical strike per cast: 217081 on the wearer.
 *   spell_dmaul_set_vigor_of_the_ogre_king   217085: one landed melee or ranged hit per cast: 217086 (melee) or
 *                                            217087 (ranged) at the hit's target.
 *
 * The two chance bonuses (217080, 217085) are rolled by the engine after CheckProc, with Proc Chance applied
 * (Aura::CalcProcChance: a set bonus carries no item); the two health lines are 100% rows. Payouts carry
 * SPELL_ATTR3_SUPPRESS_CASTER_PROCS, so none feeds another proc.
 *
 * Every effect logs one DEBUG line, "dmaul-set <effect> ...", in module.dungeonbosses.
 */

#include "DireMaulSetLogic.h"
#include "GameTime.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace DireMaulSet;

namespace
{
    constexpr char const* kLog = "module.dungeonbosses";

    // The engine side of DireMaulSet::CastGuard: one per aura script instance.
    class OncePerCastGuard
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
}

// 217070 Eye of the Demon: the 35% crossing, then the shield and the visible lockout.
class spell_dmaul_set_eye_of_the_demon : public AuraScript
{
    PrepareAuraScript(spell_dmaul_set_eye_of_the_demon);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_EYE_OF_THE_DEMON_SHIELD, SPELL_CLOSED_EYE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        if (!wearer->IsAlive() || !damage)
            return false;
        return EyeShieldPasses(wearer->GetHealth(), damage->GetDamage(), wearer->GetMaxHealth(),
            wearer->HasAura(SPELL_CLOSED_EYE));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_EYE_OF_THE_DEMON_SHIELD, true, nullptr, aurEff);
        // The lockout is written only once the shield is on (HANDOFF section 4: a remembered state only after the
        // aura landed).
        if (!wearer->HasAura(SPELL_EYE_OF_THE_DEMON_SHIELD))
            return;
        wearer->CastSpell(wearer, SPELL_CLOSED_EYE, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-set eye of the demon {} shielded at {}/{}", wearer->GetGUID().ToString(),
            wearer->GetHealth(), wearer->GetMaxHealth());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_set_eye_of_the_demon::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_set_eye_of_the_demon::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 217071 Eye of the Demon's shield: absorbs 10% of the wearer's maximum health.
class spell_dmaul_set_eye_of_the_demon_shield : public AuraScript
{
    PrepareAuraScript(spell_dmaul_set_eye_of_the_demon_shield);

    void CalcAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        if (Unit* owner = GetUnitOwner())
            amount = int32(PctOf(owner->GetMaxHealth(), kEyeShieldHealthPct));
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_dmaul_set_eye_of_the_demon_shield::CalcAmount, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB);
    }
};

// 217075 Emerald Tempest: the wearer's heal on a player below 35% before it landed restores the wearer's mana.
class spell_dmaul_set_emerald_tempest : public AuraScript
{
    PrepareAuraScript(spell_dmaul_set_emerald_tempest);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_EMERALD_TEMPEST_MANA });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        HealInfo const* heal = eventInfo.GetHealInfo();
        Unit* healed = heal ? heal->GetTarget() : nullptr;
        if (!wearer->IsAlive() || !healed || !healed->IsAlive())
            return false;
        return TempestPasses(eventInfo.GetActor() == wearer, healed->IsPlayer(),
            wearer->GetMaxPower(POWER_MANA) > 0, healed->GetHealth(), heal->GetEffectiveHeal(),
            healed->GetMaxHealth());
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_EMERALD_TEMPEST_MANA, true, nullptr, aurEff);
        HealInfo const* heal = eventInfo.GetHealInfo();
        LOG_DEBUG(kLog, "dmaul-set emerald tempest {} healed {}", wearer->GetGUID().ToString(),
            heal && heal->GetTarget() ? heal->GetTarget()->GetGUID().ToString() : "?");
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_set_emerald_tempest::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_set_emerald_tempest::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 217080 Elder Magus's Guile: one spell critical strike per cast may give the haste buff (the engine rolls).
class spell_dmaul_set_elder_magus_guile : public AuraScript
{
    PrepareAuraScript(spell_dmaul_set_elder_magus_guile);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_ELDER_MAGUS_GUILE_HASTE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        return wearer->IsAlive() && eventInfo.GetActor() == wearer && _guard.First(eventInfo);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        wearer->CastSpell(wearer, SPELL_ELDER_MAGUS_GUILE_HASTE, true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-set elder magus's guile {} hasted", wearer->GetGUID().ToString());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_set_elder_magus_guile::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_set_elder_magus_guile::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }

    OncePerCastGuard _guard;
};

// 217085 Vigor of the Ogre King: one landed melee or ranged hit per cast may strike its target again.
class spell_dmaul_set_vigor_of_the_ogre_king : public AuraScript
{
    PrepareAuraScript(spell_dmaul_set_vigor_of_the_ogre_king);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_VIGOR_STRIKE, SPELL_VIGOR_STRIKE_RANGED });
    }

    static bool Strikeable(Unit* wearer, Unit* target)
    {
        return target && target != wearer && target->IsAlive() && wearer->IsValidAttackTarget(target);
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* wearer = GetTarget();
        if (!wearer->IsAlive() || eventInfo.GetActor() != wearer || !eventInfo.GetDamageInfo() ||
            !Strikeable(wearer, eventInfo.GetActionTarget()))
            return false;
        return _guard.First(eventInfo);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* wearer = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        if (!damage || !Strikeable(wearer, target))
            return;
        bool const ranged = damage->GetAttackType() == RANGED_ATTACK;
        wearer->CastSpell(target, VigorStrikeFor(ranged), true, nullptr, aurEff);
        LOG_DEBUG(kLog, "dmaul-set vigor of the ogre king {} struck {} again ({})", wearer->GetGUID().ToString(),
            target->GetGUID().ToString(), ranged ? "ranged" : "melee");
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_dmaul_set_vigor_of_the_ogre_king::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_dmaul_set_vigor_of_the_ogre_king::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }

    OncePerCastGuard _guard;
};

void AddSC_dire_maul_set_bonuses()
{
    RegisterSpellScript(spell_dmaul_set_eye_of_the_demon);
    RegisterSpellScript(spell_dmaul_set_eye_of_the_demon_shield);
    RegisterSpellScript(spell_dmaul_set_emerald_tempest);
    RegisterSpellScript(spell_dmaul_set_elder_magus_guile);
    RegisterSpellScript(spell_dmaul_set_vigor_of_the_ogre_king);
}

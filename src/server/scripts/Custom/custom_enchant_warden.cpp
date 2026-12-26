/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

// Custom: classless enchants W1, Warden of Demonreach: the scripts (EnchantWarden.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantWarden.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226440 - the enchant aura: coming on removes a Heating Up or Hot Streak the player holds (slot, login); going off
// takes the empower buffs away.
class spell_enchant_warden_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_warden_aura);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::Warden::StripHotStreak(GetTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::Warden::RemoveEmpowers(GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_enchant_warden_aura::HandleApply, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_warden_aura::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 226441, 226442 - Arctis and Fuego: the cast empowers the other bolt; the bolt's own empower is used up when it lands
// (or misses), after its modifiers have raised the hit, the crit and, at the cast, the cost.
class spell_enchant_warden_bolt : public SpellScript
{
    PrepareSpellScript(spell_enchant_warden_bolt);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Warden::SPELL_EMPOWERED_ARCTIS,
            MysticEnchants::Warden::SPELL_EMPOWERED_FUEGO });
    }

    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        if (uint32 empower = MysticEnchants::Warden::EmpowerGrantedBy(GetSpellInfo()->Id))
            if (IsClauseActive(caster, ENCHANT_WARDEN, MysticEnchants::Warden::CLAUSE_BOLTS))
                caster->CastSpell(caster, empower, true);
    }

    // A miss, resist or reflect never reaches AfterHit with this target; the empower is used up all the same.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        if (missInfo != SPELL_MISS_NONE)
            UseEmpower();
    }

    void HandleAfterHit()
    {
        UseEmpower();
    }

    void UseEmpower()
    {
        if (uint32 empower = MysticEnchants::Warden::EmpowerOf(GetSpellInfo()->Id))
            GetCaster()->RemoveAurasDueToSpell(empower);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_enchant_warden_bolt::HandleAfterCast);
        BeforeHit += BeforeSpellHitFn(spell_enchant_warden_bolt::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_enchant_warden_bolt::HandleAfterHit);
    }
};

// The DoT of an empowered bolt: the damage modifier reaches direct damage only, so the buff's EFFECT_0 percent is
// added here. The DoT is made while the bolt hits, before AfterHit uses the buff up.
class spell_enchant_warden_bolt_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_warden_bolt_aura);

    void CalcDot(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        Unit* caster = GetCaster();
        uint32 const empower = MysticEnchants::Warden::EmpowerOf(GetId());
        if (!caster || !empower)
            return;

        if (AuraEffect const* buff = caster->GetAuraEffect(empower, EFFECT_0))
        {
            amount = MysticEnchants::Warden::RaisedDot(amount, buff->GetAmount());
            canBeRecalculated = false;  // a later recalculation would lose the bonus with the buff gone
        }
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_enchant_warden_bolt_aura::CalcDot, EFFECT_1,
            SPELL_AURA_PERIODIC_DAMAGE);
    }
};

// Points each empower buff's spell modifiers at its own bolt. By data they sit on a mage class bit no spell holds,
// and the bolts have family 0, so without this they reach nothing; returning false makes the modifier apply.
class WardenEmpowerScope : public GlobalScript
{
public:
    WardenEmpowerScope() : GlobalScript("WardenEmpowerScope", { GLOBALHOOK_ON_IS_AFFECTED_BY_SPELL_MOD_CHECK }) { }

    bool OnIsAffectedBySpellModCheck(SpellInfo const* affectSpell, SpellInfo const* checkSpell,
                                     SpellModifier const* /*mod*/) override
    {
        return !(affectSpell && checkSpell && MysticEnchants::Warden::EmpowerReaches(affectSpell->Id, checkSpell->Id));
    }
};

void AddSC_custom_enchant_warden()
{
    RegisterSpellScript(spell_enchant_warden_aura);
    RegisterSpellAndAuraScriptPair(spell_enchant_warden_bolt, spell_enchant_warden_bolt_aura);
    new WardenEmpowerScope();
}

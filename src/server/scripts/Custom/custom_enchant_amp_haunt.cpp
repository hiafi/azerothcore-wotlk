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

// Custom: classless enchants W1, Gathering Dread: the scripts (EnchantAmpHaunt.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpHaunt.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <algorithm>

using namespace MysticEnchants;
using namespace MysticEnchants::AmpHaunt;

namespace
{
    bool OwnsHaunt(Unit* caster)
    {
        Unit::AuraList const& auras = caster->GetSingleCastAuras();
        return std::any_of(auras.begin(), auras.end(), [](Aura const* aura)
        {
            return aura->GetId() == SPELL_HAUNT;
        });
    }
}

// 226940 - Gathering Dread, the slotted enchant. Its spell_proc row fires on each periodic damage tick of the player's;
// a tick on the target of its Haunt goes into the store. Its removal (unslot, build swap, logout) takes the store.
class spell_enchant_amp_haunt_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_amp_haunt_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_AMP_HAUNT_STORE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* caster = GetTarget();
        Unit* victim = eventInfo.GetActionTarget();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        if (!victim || victim == caster || !damage || !IsClauseActive(caster, ENCHANT_AMP_HAUNT, CLAUSE))
            return false;

        return Stores(victim->IsAlive(), victim->HasAura(SPELL_HAUNT, caster->GetGUID()), damage->GetDamage());
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        Unit* caster = GetTarget();
        Aura* store = caster->GetAura(SPELL_AMP_HAUNT_STORE);
        if (!store)
            store = caster->AddAura(SPELL_AMP_HAUNT_STORE, caster);

        if (AuraEffect* effect = store ? store->GetEffect(EFFECT_0) : nullptr)
            effect->ChangeAmount(AddToStore(effect->GetAmount(), eventInfo.GetDamageInfo()->GetDamage()));
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_AMP_HAUNT_STORE);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_enchant_amp_haunt_aura::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_enchant_amp_haunt_aura::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_amp_haunt_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 48181 - Haunt, the cast: a store the caster holds while it owns no Haunt is left over from one that ended out of
// its reach (another map), and is dropped before the new Haunt starts storing.
class spell_enchant_amp_haunt : public SpellScript
{
    PrepareSpellScript(spell_enchant_amp_haunt);

    void HandleBeforeHit(SpellMissInfo /*missInfo*/)
    {
        Unit* caster = GetCaster();
        if (caster && caster->HasAura(SPELL_AMP_HAUNT_STORE) && !OwnsHaunt(caster))
            caster->RemoveAurasDueToSpell(SPELL_AMP_HAUNT_STORE);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_enchant_amp_haunt::HandleBeforeHit);
    }
};

// 48181 - Haunt, the debuff: when it ends the store is released on the target, unless the target died. A recast on
// the same target is a reapply and releases too; the new Haunt starts an empty store.
class spell_enchant_amp_haunt_debuff : public AuraScript
{
    PrepareAuraScript(spell_enchant_amp_haunt_debuff);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_AMP_HAUNT_STORE, SPELL_AMP_HAUNT_RELEASE });
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes mode)
    {
        Unit* caster = GetCaster();
        Unit* target = GetTarget();
        if (!caster)
            return;

        AuraEffect const* store = caster->GetAuraEffect(SPELL_AMP_HAUNT_STORE, EFFECT_0);
        if (!store)
            return;

        int32 const damage = ReleaseDamage(store->GetAmount());
        caster->RemoveAurasDueToSpell(SPELL_AMP_HAUNT_STORE);

        bool const reapplied = (mode & AURA_EFFECT_HANDLE_REAPPLY) != 0;
        bool const died = GetTargetApplication()->GetRemoveMode() == AURA_REMOVE_BY_DEATH;
        if (!Releases(reapplied, died) || damage <= 0 || !target->IsAlive() || !target->IsInWorld() ||
            target->IsDuringRemoveFromWorld() || !caster->IsAlive() || !caster->IsInWorld() ||
            caster->IsDuringRemoveFromWorld() || !IsClauseActive(caster, ENCHANT_AMP_HAUNT, CLAUSE))
            return;

        caster->CastCustomSpell(SPELL_AMP_HAUNT_RELEASE, SPELLVALUE_BASE_POINT0, damage, target, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_amp_haunt_debuff::HandleRemove, EFFECT_1,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

// 226942 - Gathering Dread, the release: the hit is the cast value, after the caster and target modifiers. CANT_CRIT
// and NO_CAST_LOG (no partial resist) keep it there; absorbs still apply.
class spell_enchant_amp_haunt_release : public SpellScript
{
    PrepareSpellScript(spell_enchant_amp_haunt_release);

    void HandleDamage(SpellEffIndex /*effIndex*/)
    {
        SetHitDamage(std::max(0, GetSpellValue()->EffectBasePoints[EFFECT_0]));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_enchant_amp_haunt_release::HandleDamage, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

void AddSC_custom_enchant_amp_haunt()
{
    RegisterSpellScript(spell_enchant_amp_haunt_aura);
    RegisterSpellAndAuraScriptPair(spell_enchant_amp_haunt, spell_enchant_amp_haunt_debuff);
    RegisterSpellScript(spell_enchant_amp_haunt_release);
}

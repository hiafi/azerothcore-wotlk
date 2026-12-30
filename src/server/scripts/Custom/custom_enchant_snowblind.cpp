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

// Custom: classless enchants W1, Snowblind: the scripts (EnchantSnowblind.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantSnowblind.h"
#include "EngagementMechanics.h"
#include "GameTime.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <list>

using namespace MysticEnchants;
using namespace MysticEnchants::Snowblind;

// 226460 - Snowblind, the slotted enchant. Its spell_proc row is every Frostbolt and Cone of Cold hit (Mage class
// bits, phase HIT): each enemy hit gets the caster's prism, and a new hit refreshes it.
class spell_custom_snowblind_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_snowblind_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_ICE_PRISM });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* target = eventInfo.GetActionTarget();
        return spellInfo && target && target != GetTarget() && target->IsAlive() &&
            PlacesPrism(OriginalOf(spellInfo->Id)) && IsClauseActive(GetTarget(), ENCHANT_SNOWBLIND, CLAUSE_PRISM);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(eventInfo.GetActionTarget(), SPELL_ICE_PRISM, true);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        ForgetLostPrisms(GetTarget()->GetGUID().GetRawValue());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_snowblind_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_snowblind_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_snowblind_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226462 - Ice Prism. A death removes it before the killing hit's proc runs, so the death is remembered for that proc
// (spell_custom_snowblind_shatter): a crit that kills still shatters, where the enemy died.
class spell_custom_snowblind_prism : public AuraScript
{
    PrepareAuraScript(spell_custom_snowblind_prism);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* caster = GetCaster();
        if (!caster || GetTargetApplication()->GetRemoveMode() != AURA_REMOVE_BY_DEATH ||
            !IsClauseActive(caster, ENCHANT_SNOWBLIND, CLAUSE_SHATTER))
            return;

        RememberLostPrism(caster->GetGUID().GetRawValue(), GetTarget()->GetGUID().GetRawValue(),
            uint32(GameTime::GetGameTimeMS().count()));
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_snowblind_prism::HandleRemove, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226461 - Snowblind, clause 2. Its spell_proc row is every direct Holy critical strike (family 0, phase HIT, one proc
// per enemy crit); damage over time is periodic and never reaches it. A crit of one of the six spells on an enemy with
// the caster's prism removes the prism and shatters it there; a crit that killed the enemy finds its prism remembered
// instead (spell_custom_snowblind_prism). A prism shatters once: a second hit of the same cast (Penance's next bolt)
// finds no prism, the remembered one is used up, and the shatter itself is Frost and suppresses the caster's procs.
class spell_custom_snowblind_shatter : public AuraScript
{
    PrepareAuraScript(spell_custom_snowblind_shatter);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_ICE_PRISM, SPELL_ICE_PRISM_SHATTER });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* target = eventInfo.GetActionTarget();
        Unit* caster = GetTarget();
        return spellInfo && target && target != caster &&
            Shatters(spellInfo->Id, OriginalOf(spellInfo->Id), IsTaughtSpell(spellInfo->Id)) &&
            IsClauseActive(caster, ENCHANT_SNOWBLIND, CLAUSE_SHATTER) && HasPrism(caster, target, false);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        if (target->IsAlive())
            target->RemoveAurasDueToSpell(SPELL_ICE_PRISM, caster->GetGUID());
        else if (!HasPrism(caster, target, true))
            return;

        // At the enemy's place, so a dead one still shatters there.
        SpellCastTargets targets;
        targets.SetDst(*target);
        caster->CastSpell(targets, sSpellMgr->AssertSpellInfo(SPELL_ICE_PRISM_SHATTER), nullptr, TRIGGERED_FULL_MASK);
    }

    // A living enemy holds the prism; a dead one lost it to this hit's kill (`take` uses that up).
    static bool HasPrism(Unit* caster, Unit* target, bool take)
    {
        if (target->IsAlive())
            return target->HasAura(SPELL_ICE_PRISM, caster->GetGUID());

        return FindLostPrism(caster->GetGUID().GetRawValue(), target->GetGUID().GetRawValue(),
            uint32(GameTime::GetGameTimeMS().count()), take);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_snowblind_shatter::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_snowblind_shatter::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 226463 - Ice Prism, the shatter, cast at the prism's enemy's place: only splash targets (Engagement) around it (the
// prism's own enemy always is one, while it lives).
class spell_custom_snowblind_shatter_damage : public SpellScript
{
    PrepareSpellScript(spell_custom_snowblind_shatter_damage);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        WorldLocation const* dest = GetExplTargetDest();
        if (!caster || !dest)
        {
            targets.clear();
            return;
        }

        Engagement::KeepSplashTargetsAt(targets, caster, *dest);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_snowblind_shatter_damage::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

void AddSC_custom_enchant_snowblind()
{
    RegisterSpellScript(spell_custom_snowblind_enchant);
    RegisterSpellScript(spell_custom_snowblind_prism);
    RegisterSpellScript(spell_custom_snowblind_shatter);
    RegisterSpellScript(spell_custom_snowblind_shatter_damage);
}

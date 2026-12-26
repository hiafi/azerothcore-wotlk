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

// Custom: classless enchants W2, Prophet of Wrath: the scripts (EnchantProphetOfWrath.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "DeathKnightMechanics.h"
#include "EnchantAmpLavaLash.h"
#include "EnchantProphetOfWrath.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"

// 226660 - Prophet of Wrath, the slotted enchant (clause 1). Its spell_proc row fires once per finished harmful spell
// cast (phase CAST, hit or miss). Smite or Holy Fire, or a spell that counts as one, takes EFFECT_0 seconds off Divine
// Illumination's cooldown, after the GCD of the cast (a cooldown change re-sends the cooldown and would wipe the
// client's GCD sweep).
class spell_custom_prophet_of_wrath_cut : public AuraScript
{
    PrepareAuraScript(spell_custom_prophet_of_wrath_cut);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo &&
            MysticEnchants::ProphetOfWrath::CutsIllumination(MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_PROPHET_OF_WRATH,
                MysticEnchants::ProphetOfWrath::CLAUSE_CUT);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        int32 const cutS = aurEff->GetAmount();
        if (cutS <= 0)
            return;

        MysticEnchants::AmpLavaLash::CutCooldownPastGcd(GetTarget()->ToPlayer(), eventInfo.GetSpellInfo(),
            MysticEnchants::ProphetOfWrath::SPELL_DIVINE_ILLUMINATION, uint32(cutS) * IN_MILLISECONDS,
            MysticEnchants::ENCHANT_PROPHET_OF_WRATH, MysticEnchants::ProphetOfWrath::CLAUSE_CUT);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_prophet_of_wrath_cut::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_prophet_of_wrath_cut::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 226661 - Prophet of Wrath, clause 2's hidden aura: slotted while Divine Illumination is up, the window opens;
// unslotted, it closes.
class spell_custom_prophet_of_wrath_window_clause : public AuraScript
{
    PrepareAuraScript(spell_custom_prophet_of_wrath_window_clause);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ProphetOfWrath::OpenWindow(GetTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ProphetOfWrath::CloseWindow(GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_prophet_of_wrath_window_clause::HandleApply, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_prophet_of_wrath_window_clause::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226662 - Prophet of Wrath, the window buff. Each second it ends itself once the window is no longer open (the clause
// went off without an unslot, a respec for one). Divine Illumination's own removal takes it off at once.
class spell_custom_prophet_of_wrath_window : public AuraScript
{
    PrepareAuraScript(spell_custom_prophet_of_wrath_window);

    void HandlePeriodic(AuraEffect const* /*aurEff*/)
    {
        if (!MysticEnchants::ProphetOfWrath::IsWindowOpen(GetTarget()))
            Remove();
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_prophet_of_wrath_window::HandlePeriodic, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 31842 - Divine Illumination: with clause 2 active the window opens with it and closes with it. The Paladin T10 holy
// 2P buff 71166 (Aura::HandleAuraSpecificMods) is left alone: it keeps its own 15 sec.
class spell_custom_prophet_of_wrath_illumination : public AuraScript
{
    PrepareAuraScript(spell_custom_prophet_of_wrath_illumination);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ProphetOfWrath::OpenWindow(GetTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ProphetOfWrath::CloseWindow(GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_prophet_of_wrath_illumination::HandleApply, EFFECT_0,
            SPELL_AURA_MOD_POWER_COST_SCHOOL_PCT, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_prophet_of_wrath_illumination::HandleRemove, EFFECT_0,
            SPELL_AURA_MOD_POWER_COST_SCHOOL_PCT, AURA_EFFECT_HANDLE_REAL);
    }
};

// 30451, 7268, 226322 - Arcane Blast, Arcane Missile and Shadow Missile in the window. At the cast the school becomes
// its own plus Holy (crit roll, resist, absorb and the log follow it; DeathKnight::SetCastSchool, OnCast only). The
// core reads percent damage auras by the Spell.dbc school, so the hit adds the Holy-only ones by hand (decision 2: both
// schools' bonuses count); OnHit runs before the crit multiplier, so a crit doubles the whole. Each hit lengthens
// Divine Illumination.
class spell_custom_prophet_of_wrath_arcane : public SpellScript
{
    PrepareSpellScript(spell_custom_prophet_of_wrath_arcane);

    bool _window = false;
    bool _hit = false;

    void HandleCast()
    {
        Unit* caster = GetCaster();
        if (!MysticEnchants::ProphetOfWrath::IsWindowOpen(caster))
            return;

        _window = true;
        // The buff is not saved while Divine Illumination is: after a relog the first window cast puts it back.
        MysticEnchants::ProphetOfWrath::OpenWindow(caster);
        DeathKnight::SetCastSchool(GetSpell(),
            SpellSchoolMask(MysticEnchants::ProphetOfWrath::WindowSchool(GetSpellInfo()->GetSchoolMask())));
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleOnHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_window || !_hit || !caster || !target || caster == target)
            return;

        int32 const damage = GetHitDamage();
        if (damage > 0)
            SetHitDamage(int32(float(damage) *
                MysticEnchants::ProphetOfWrath::AddedSchoolMultiplier(caster, target, GetSpellInfo())));

        MysticEnchants::ProphetOfWrath::ExtendIllumination(caster);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_prophet_of_wrath_arcane::HandleCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_prophet_of_wrath_arcane::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_prophet_of_wrath_arcane::HandleOnHit);
    }
};

void AddSC_custom_enchant_prophet_of_wrath()
{
    RegisterSpellScript(spell_custom_prophet_of_wrath_cut);
    RegisterSpellScript(spell_custom_prophet_of_wrath_window_clause);
    RegisterSpellScript(spell_custom_prophet_of_wrath_window);
    RegisterSpellScript(spell_custom_prophet_of_wrath_illumination);
    RegisterSpellScript(spell_custom_prophet_of_wrath_arcane);
}

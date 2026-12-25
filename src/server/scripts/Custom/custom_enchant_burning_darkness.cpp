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

// Custom: classless enchants W1, Burning Darkness: the scripts (EnchantBurningDarkness.h). Every effect is gated by
// MysticEnchants::IsClauseActive. Clause 1 (Shadowflame +6 s) is data only; Conflagrate's spend is one line in
// spell_warl_conflagrate (SpendConflagrateStacks).

#include "EnchantBurningDarkness.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace MysticEnchants;
using namespace MysticEnchants::BurningDarkness;

namespace
{
    bool HasPyroclasm(Unit const* caster)
    {
        return caster->HasAura(SPELL_PYROCLASM_R1) || caster->HasAura(SPELL_PYROCLASM_R2) ||
            caster->HasAura(SPELL_PYROCLASM_R3);
    }

    // The bonus while Pyroclasm is on `caster`, for a hit or tick of `spellId`.
    float PyroclasmBonus(Unit const* caster, uint32 spellId)
    {
        if (!caster || !GainsPyroclasmBonus(OriginalOf(spellId)) || !HasPyroclasm(caster) ||
            !IsClauseActive(caster, ENCHANT_BURNING_DARKNESS, CLAUSE_PYROCLASM_BONUS))
            return 1.0f;
        return PyroclasmMultiplier(true);
    }
}

// 226560 - Burning Darkness, the slotted enchant. Its spell_proc row is every periodic crit; Corruption's and Unstable
// Affliction's (Nightfall's extra tick included) add a stack for the next Shadowburn and one for the next Conflagrate,
// each under its own clause. Its removal (unslot, build swap, logout) takes the stacks away and takes the 5 sec back
// from a Pyroclasm it lengthened.
class spell_enchant_burning_darkness_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_burning_darkness_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_BURNING_DARKNESS_SHADOWBURN, SPELL_BURNING_DARKNESS_CONFLAGRATE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && AddsStacks(OriginalOf(spellInfo->Id));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        if (IsClauseActive(caster, ENCHANT_BURNING_DARKNESS, CLAUSE_SHADOWBURN))
            caster->CastSpell(caster, SPELL_BURNING_DARKNESS_SHADOWBURN, true);
        if (IsClauseActive(caster, ENCHANT_BURNING_DARKNESS, CLAUSE_CONFLAGRATE))
            caster->CastSpell(caster, SPELL_BURNING_DARKNESS_CONFLAGRATE, true);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Unit* target = GetTarget();
        target->RemoveAurasDueToSpell(SPELL_BURNING_DARKNESS_SHADOWBURN);
        target->RemoveAurasDueToSpell(SPELL_BURNING_DARKNESS_CONFLAGRATE);

        for (uint32 spellId : { SPELL_PYROCLASM_R1, SPELL_PYROCLASM_R2, SPELL_PYROCLASM_R3 })
        {
            Aura* pyroclasm = target->GetAura(spellId, target->GetGUID());
            if (!pyroclasm)
                continue;

            int32 const base = pyroclasm->GetSpellInfo()->GetMaxDuration();
            int32 const trimmed = TrimmedDuration(base, pyroclasm->GetMaxDuration(), pyroclasm->GetDuration());
            if (trimmed == 0)
                pyroclasm->Remove();
            else if (trimmed > 0)
            {
                pyroclasm->SetMaxDuration(base);
                pyroclasm->SetDuration(trimmed);
            }
        }
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_enchant_burning_darkness_aura::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_enchant_burning_darkness_aura::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_burning_darkness_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 686 - Shadow Bolt: 10% more while Pyroclasm is on the caster. Relative, so the other Shadow Bolt scripts' bonuses
// multiply with it in any order.
class spell_enchant_burning_darkness_shadow_bolt : public SpellScript
{
    PrepareSpellScript(spell_enchant_burning_darkness_shadow_bolt);

    void HandleDamage(SpellEffIndex /*effIndex*/)
    {
        float const multiplier = PyroclasmBonus(GetCaster(), GetSpellInfo()->Id);
        if (multiplier != 1.0f)
            SetHitDamage(int32(float(GetHitDamage()) * multiplier));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_enchant_burning_darkness_shadow_bolt::HandleDamage, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// 17877 - Shadowburn, the cast (EFFECT_1 is its damage): the hit spends the stacks for it. A miss keeps them.
class spell_enchant_burning_darkness_shadowburn : public SpellScript
{
    PrepareSpellScript(spell_enchant_burning_darkness_shadowburn);

    void HandleDamage(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        if (!caster || !IsClauseActive(caster, ENCHANT_BURNING_DARKNESS, CLAUSE_SHADOWBURN))
            return;

        Aura* stacks = caster->GetAura(SPELL_BURNING_DARKNESS_SHADOWBURN);
        if (!stacks)
            return;

        SetHitDamage(int32(float(GetHitDamage()) * StackMultiplier(stacks->GetStackAmount())));
        stacks->Remove();
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_enchant_burning_darkness_shadowburn::HandleDamage, EFFECT_1,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// Unstable Affliction's ticks: 10% more while Pyroclasm is on the caster, read at each tick (the aura's own amount was
// fixed when it was cast).
class EnchantBurningDarknessUnit : public UnitScript
{
public:
    EnchantBurningDarknessUnit() : UnitScript("EnchantBurningDarknessUnit", true,
        { UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK }) { }

    void ModifyPeriodicDamageAurasTick(Unit* /*target*/, Unit* attacker, uint32& damage,
                                       SpellInfo const* spellInfo) override
    {
        if (!spellInfo || OriginalOf(spellInfo->Id) != SPELL_UNSTABLE_AFFLICTION)
            return;

        float const multiplier = PyroclasmBonus(attacker, spellInfo->Id);
        if (multiplier != 1.0f)
            damage = uint32(float(damage) * multiplier);
    }
};

// Pyroclasm's buffs have class set 0 and no class bit, so no duration modifier reaches them (CENSUS-W1-A item 4): the
// 5 sec go on here, at the buff's creation and at each refresh. OnCalcMaxDuration runs before SPELLMOD_DURATION.
class EnchantBurningDarknessAllSpell : public AllSpellScript
{
public:
    EnchantBurningDarknessAllSpell() : AllSpellScript("EnchantBurningDarknessAllSpell",
        { ALLSPELLHOOK_ON_CALC_MAX_DURATION }) { }

    void OnCalcMaxDuration(Aura const* aura, int32& maxDuration) override
    {
        if (!aura || !IsPyroclasmBuff(aura->GetId()) || maxDuration <= 0)
            return;

        Unit* caster = aura->GetCaster();
        if (!caster || aura->GetOwner() != caster ||
            !IsClauseActive(caster, ENCHANT_BURNING_DARKNESS, CLAUSE_PYROCLASM))
            return;

        maxDuration += PYROCLASM_EXTRA_MS;
    }
};

void AddSC_custom_enchant_burning_darkness()
{
    RegisterSpellScript(spell_enchant_burning_darkness_aura);
    RegisterSpellScript(spell_enchant_burning_darkness_shadow_bolt);
    RegisterSpellScript(spell_enchant_burning_darkness_shadowburn);
    new EnchantBurningDarknessUnit();
    new EnchantBurningDarknessAllSpell();
}

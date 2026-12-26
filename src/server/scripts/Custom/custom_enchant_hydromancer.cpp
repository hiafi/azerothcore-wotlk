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

// Custom: classless enchants W3, Hydromancer: the scripts (EnchantHydromancer.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "DynamicObject.h"
#include "EnchantHydromancer.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

namespace
{
    // A taught spell is cast only while its clause is usable (Water Bolt needs Frostbolt; Water Nova nothing).
    SpellCastResult CheckHydromancerClause(Unit* caster, uint32 spellId)
    {
        uint8 const clause = MysticEnchants::Hydromancer::ClauseOfTaught(spellId);
        return clause && MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_HYDROMANCER, clause)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    // Clause 3: Douses `target` for the caster (refreshes the caster's own Douse; one per caster).
    void Douse(Unit* caster, Unit* target, AuraEffect const* triggeredBy = nullptr)
    {
        if (!caster || !target || target == caster || !target->IsAlive() ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_HYDROMANCER,
                MysticEnchants::Hydromancer::CLAUSE_DOUSE))
            return;

        caster->CastSpell(target, MysticEnchants::Hydromancer::SPELL_DOUSE, TRIGGERED_FULL_MASK, nullptr, triggeredBy);
    }
}

// 226761 - Water Bolt: Frostbolt as a bolt of water (counts as Frostbolt). Frostbolt's id-bound scripts are bound
// beside this one (spell_mage_frostbolt_icicles, spell_enchant_frost_bomb_wave). Its hit Douses the target.
class spell_custom_hydromancer_water_bolt : public SpellScript
{
    PrepareSpellScript(spell_custom_hydromancer_water_bolt);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Hydromancer::SPELL_DOUSE });
    }

    SpellCastResult HandleCheckCast()
    {
        return CheckHydromancerClause(GetCaster(), GetSpellInfo()->Id);
    }

    void HandleAfterHit()
    {
        Douse(GetCaster(), GetHitUnit());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_hydromancer_water_bolt::HandleCheckCast);
        AfterHit += SpellHitFn(spell_custom_hydromancer_water_bolt::HandleAfterHit);
    }
};

// 226762 - Water Nova, the cast: EFFECT_0 hits the target and the enemies within 8 yards of it; each one hit is Doused.
// EFFECT_2's aura lands on the caster, who is not Doused.
class spell_custom_hydromancer_water_nova : public SpellScript
{
    PrepareSpellScript(spell_custom_hydromancer_water_nova);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Hydromancer::SPELL_DOUSE });
    }

    SpellCastResult HandleCheckCast()
    {
        return CheckHydromancerClause(GetCaster(), GetSpellInfo()->Id);
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (caster && target && target != caster && caster->IsValidAttackTarget(target))
            Douse(caster, target);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_hydromancer_water_nova::HandleCheckCast);
        AfterHit += SpellHitFn(spell_custom_hydromancer_water_nova::HandleAfterHit);
    }
};

// 226762 - Water Nova, the pool: EFFECT_1 is the pool (the caster's dynamic object of this spell), EFFECT_2 a 1 s
// periodic dummy on the caster. Each pulse Douses every enemy inside the pool that the caster can attack and the pool
// can see, as spell_sha_earthquake picks its tick's targets. The pool goes with the aura.
class spell_custom_hydromancer_water_nova_pool : public AuraScript
{
    PrepareAuraScript(spell_custom_hydromancer_water_nova_pool);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Hydromancer::SPELL_DOUSE });
    }

    void HandlePeriodic(AuraEffect const* aurEff)
    {
        Unit* caster = GetCaster();
        if (!caster || !caster->IsAlive() || !MysticEnchants::IsClauseActive(caster,
            MysticEnchants::ENCHANT_HYDROMANCER, MysticEnchants::Hydromancer::CLAUSE_DOUSE))
            return;

        DynamicObject* pool = caster->GetDynObject(GetId());
        SpellInfo const* douseInfo = sSpellMgr->GetSpellInfo(MysticEnchants::Hydromancer::SPELL_DOUSE);
        if (!pool || !douseInfo)
            return;

        float const radius = pool->GetRadius();
        std::list<Unit*> inside;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(pool, caster, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(pool, inside, check);
        Cell::VisitObjects(pool, searcher, radius);

        for (Unit* enemy : inside)
            if (caster->IsValidAttackTarget(enemy, douseInfo) && pool->IsWithinLOSInMap(enemy))
                Douse(caster, enemy, aurEff);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Unit* caster = GetCaster())
            caster->RemoveDynObject(GetId());
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_hydromancer_water_nova_pool::HandlePeriodic, EFFECT_2,
            SPELL_AURA_PERIODIC_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_hydromancer_water_nova_pool::HandleRemove, EFFECT_2,
            SPELL_AURA_PERIODIC_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226760 - Hydromancer, clause 3. Its spell_proc row is every direct Nature hit of the holder that is not triggered
// (family 0, phase HIT, AttributesMask 0). A Lightning Bolt or Chain Lightning hit (OriginalOf: a taught twin counts)
// on an enemy with the holder's Douse uses the Douse up and Electrocutes it. Chain Lightning does so on every Doused
// enemy it hits. Lightning Overload's copies and the Forked Bolt copy are triggered and never get here.
class spell_custom_hydromancer_electrocute : public AuraScript
{
    PrepareAuraScript(spell_custom_hydromancer_electrocute);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::Hydromancer::SPELL_DOUSE,
            MysticEnchants::Hydromancer::SPELL_ELECTROCUTE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        Unit* target = eventInfo.GetActionTarget();
        if (!spellInfo || !spell || eventInfo.GetActor() != owner || !target || target == owner || !target->IsAlive())
            return false;

        uint32 const original = MysticEnchants::OriginalOf(spellInfo->GetFirstRankSpell()->Id);
        return MysticEnchants::Hydromancer::SpendsDouse(original, spell->IsTriggered()) &&
            target->HasAura(MysticEnchants::Hydromancer::SPELL_DOUSE, owner->GetGUID()) &&
            MysticEnchants::IsClauseActive(owner, MysticEnchants::ENCHANT_HYDROMANCER,
                MysticEnchants::Hydromancer::CLAUSE_DOUSE);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* owner = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        target->RemoveAurasDueToSpell(MysticEnchants::Hydromancer::SPELL_DOUSE, owner->GetGUID());
        owner->CastSpell(target, MysticEnchants::Hydromancer::SPELL_ELECTROCUTE, TRIGGERED_FULL_MASK, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_hydromancer_electrocute::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_hydromancer_electrocute::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_hydromancer()
{
    RegisterSpellScript(spell_custom_hydromancer_water_bolt);
    RegisterSpellScript(spell_custom_hydromancer_water_nova);
    RegisterSpellScript(spell_custom_hydromancer_water_nova_pool);
    RegisterSpellScript(spell_custom_hydromancer_electrocute);
}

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

// Custom: classless enchants P1, Disciple of Arugal: the scripts (EnchantArugal.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantArugal.h"
#include "MysticEnchants.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226323 - clause 2: a hard-cast Shadow Bolt rolls the Missile Barrage talent's own chance, the one Arcane Blast gets
// (Proc Chance and the Evoker's bonus included). Bolts cast by triggers do not roll.
class spell_custom_arugal_barrage : public AuraScript
{
    PrepareAuraScript(spell_custom_arugal_barrage);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ Arugal::SPELL_MISSILE_BARRAGE, SPELL_MISSILE_BARRAGE_R1 });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        if (!spellInfo || spellInfo->Id != Arugal::SPELL_SHADOW_BOLT || eventInfo.GetActor() != owner ||
            (spell && spell->IsTriggered()) ||
            !IsClauseActive(owner, ENCHANT_ARUGAL, Arugal::CLAUSE_MISSILE_BARRAGE))
            return false;

        Aura const* talent = owner->GetAuraOfRankedSpell(SPELL_MISSILE_BARRAGE_R1);
        SpellProcEntry const* entry = talent ? sSpellMgr->GetSpellProcEntry(talent->GetId()) : nullptr;
        return entry && roll_chance_f(talent->CalcProcChance(*entry, eventInfo));
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(GetTarget(), Arugal::SPELL_MISSILE_BARRAGE, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_arugal_barrage::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_arugal_barrage::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 686, 226322 - Shadow Bolt and Shadow Missile: a Taint per hit.
class spell_custom_arugal_taint : public SpellScript
{
    PrepareSpellScript(spell_custom_arugal_taint);

    bool _hit = false;

    // A reflected spell reaches AfterHit too, with the caster as its target.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_hit)
            Arugal::AddTaint(GetCaster(), GetHitUnit());
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_arugal_taint::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_arugal_taint::HandleAfterHit);
    }
};

// Unstable Affliction, Bane of Agony and Bane of Doom: a tick spends a Taint and deals more.
class ArugalTaintUnitScript : public UnitScript
{
public:
    ArugalTaintUnitScript() :
        UnitScript("ArugalTaintUnitScript", true, { UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK }) { }

    void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage,
                                       SpellInfo const* spellInfo) override
    {
        if (spellInfo)
            Arugal::OnPeriodicTick(target, attacker, spellInfo->Id, damage);
    }
};

void AddSC_custom_enchant_arugal()
{
    RegisterSpellScript(spell_custom_arugal_barrage);
    RegisterSpellScript(spell_custom_arugal_taint);
    new ArugalTaintUnitScript();
}

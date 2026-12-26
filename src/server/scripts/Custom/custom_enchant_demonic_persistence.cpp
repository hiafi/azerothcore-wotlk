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

// Custom: classless enchants W3, Demonic Persistence: the scripts (EnchantDemonicPersistence.h). Every effect is gated
// by MysticEnchants::IsClauseActive.

#include "EnchantDemonicPersistence.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"
#include "UnitScript.h"

// 226860 - the enchant aura and the sacrifice's proc (family-0 row: every direct spell hit, no triggered spells): an
// Incinerate or Mind Blast hit sacrifices the weakest Wild Imp. Its removal takes the stacks from the demon.
class spell_custom_demonic_persistence_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_demonic_persistence_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::DemonicPersistence::SPELL_DEMONIC_SACRIFICE,
            MysticEnchants::DemonicPersistence::SPELL_DEMONIC_PERSISTENCE_BUFF });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        Unit* target = eventInfo.GetActionTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (eventInfo.GetActor() != owner || !spellInfo || !target || target == owner || !target->IsAlive() ||
            !owner->IsValidAttackTarget(target))
            return false;

        return MysticEnchants::DemonicPersistence::IsSacrificeTrigger(MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::DemonicPersistence::CanSacrifice(owner->ToPlayer());
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::DemonicPersistence::Sacrifice(GetTarget()->ToPlayer(), eventInfo.GetActionTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::DemonicPersistence::OnRemove(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_demonic_persistence_aura::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_demonic_persistence_aura::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_demonic_persistence_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// A Wild Imp's critical spell hit (no SpellScript can read a crit; the Fel Cruelty precedent in
// spell_warlock_demonology.cpp): clause 1's cut of Hand of Gul'dan.
class custom_enchant_demonic_persistence_imp_crit : public UnitScript
{
public:
    custom_enchant_demonic_persistence_imp_crit()
        : UnitScript("custom_enchant_demonic_persistence_imp_crit", true, { UNITHOOK_ON_SPELL_DAMAGE_TAKEN_FINAL })
    {
    }

    void OnSpellDamageTakenFinal(Unit* /*target*/, Unit* attacker, int32 /*damage*/, SpellInfo const* spellInfo,
        bool isCrit) override
    {
        if (isCrit && spellInfo && attacker && !attacker->IsPlayer())
            MysticEnchants::DemonicPersistence::OnImpSpellCrit(attacker);
    }
};

void AddSC_custom_enchant_demonic_persistence()
{
    RegisterSpellScript(spell_custom_demonic_persistence_aura);
    new custom_enchant_demonic_persistence_imp_crit();
}

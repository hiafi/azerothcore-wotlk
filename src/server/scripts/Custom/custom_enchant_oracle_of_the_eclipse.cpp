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

// Custom: classless enchants W9, Oracle of the Eclipse: the scripts (EnchantOracleOfTheEclipse.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantOracleOfTheEclipse.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227920 - Oracle of the Eclipse, the slotted enchant. Its spell_proc row is every beneficial magic cast (the CAST phase:
// once per cast, after every check, before the heal lands); a Holy Light or Healing Wave opens its side. Its removal (an
// unslot, a build swap, the logout) takes the open side away.
class spell_custom_oracle_of_the_eclipse : public AuraScript
{
    PrepareAuraScript(spell_custom_oracle_of_the_eclipse);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::OracleOfTheEclipse::SPELL_LUNAR_ORACLE,
            MysticEnchants::OracleOfTheEclipse::SPELL_SOLAR_ORACLE });
    }

    // The row refuses triggered casts, unless the triggered spell is marked as one that procs: refuse those here.
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        return eventInfo.GetActor() == GetTarget() && GetTarget()->IsPlayer() && spellInfo && spell &&
            !spell->IsTriggered() &&
            MysticEnchants::OracleOfTheEclipse::SideOf(MysticEnchants::OriginalOf(spellInfo->Id)).has_value();
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::OracleOfTheEclipse::TryEnter(GetTarget()->ToPlayer(), eventInfo.GetSpellInfo()->Id);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::OracleOfTheEclipse::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_oracle_of_the_eclipse::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_oracle_of_the_eclipse::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_oracle_of_the_eclipse::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_oracle_of_the_eclipse()
{
    RegisterSpellScript(spell_custom_oracle_of_the_eclipse);
}

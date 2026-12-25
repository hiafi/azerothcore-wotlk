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

// Custom: classless enchants W1, Quickening Frost: the scripts (EnchantAmpFrostbolt.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpFrostbolt.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226920 - Quickening Frost, the slotted enchant. Its spell_proc row fires once per cast (phase CAST) that crit at
// least one target. That phase comes after the cast time was read, so the buff never speeds the Frostbolt that crit;
// the next Frostbolt spends its charge when it is cast (Player::RemoveSpellMods), and a canceled cast gives it back.
// A Frostbolt that spent the buff and crit too must leave a fresh buff: its CAST procs run before RemoveSpellMods, so a
// refresh of the same Aura would lose its new charge there. HandleProc removes the old buff first, so the grant is a
// new Aura that is not in this spell's m_appliedMods.
class spell_custom_amp_frostbolt_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_frostbolt_enchant);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo &&
            AmpFrostbolt::GrantsBuff(OriginalOf(spellInfo->Id), (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0) &&
            IsClauseActive(GetTarget(), ENCHANT_AMP_FROSTBOLT, AmpFrostbolt::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        GetTarget()->RemoveAurasDueToSpell(AmpFrostbolt::SPELL_AMP_FROSTBOLT_BUFF);
        GetTarget()->CastSpell(GetTarget(), AmpFrostbolt::SPELL_AMP_FROSTBOLT_BUFF, true);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(AmpFrostbolt::SPELL_AMP_FROSTBOLT_BUFF);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_frostbolt_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_frostbolt_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_amp_frostbolt_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_amp_frostbolt()
{
    RegisterSpellScript(spell_custom_amp_frostbolt_enchant);
}

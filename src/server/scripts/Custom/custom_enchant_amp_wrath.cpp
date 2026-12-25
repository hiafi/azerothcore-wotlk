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

// Custom: classless enchants W1, Swarming Wrath: the scripts (EnchantAmpWrath.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpWrath.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace MysticEnchants;
using namespace MysticEnchants::AmpWrath;

namespace
{
    // The caster's Insect Swarm on the target, its Swarming Rot copy, or Plague and its copy (one at most: they share a
    // spell group, exclusive per caster).
    Aura* SwarmOf(Unit* target, Unit const* caster)
    {
        for (AuraEffect* effect : target->GetAuraEffectsByType(SPELL_AURA_PERIODIC_DAMAGE))
        {
            if (effect->GetCasterGUID() != caster->GetGUID())
                continue;

            uint32 const original = OriginalOf(effect->GetId());
            if (original == SPELL_INSECT_SWARM || original == SPELL_INSECT_SWARM_COPY)
                return effect->GetBase();
        }
        return nullptr;
    }
}

// 226950 - Swarming Wrath, the slotted enchant. Its spell_proc row fires at the hit of a Nature direct damage crit.
class spell_enchant_amp_wrath_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_amp_wrath_aura);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* victim = eventInfo.GetActionTarget();
        return spellInfo && victim && victim != GetTarget() && OriginalOf(spellInfo->Id) == SPELL_WRATH &&
            IsClauseActive(GetTarget(), ENCHANT_AMP_WRATH, CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();

        Unit* caster = GetTarget();
        Aura* swarm = SwarmOf(eventInfo.GetActionTarget(), caster);
        if (!swarm || swarm->IsRemoved())
            return;

        int32 const extend = ExtensionMs(swarm->GetMaxDuration(), swarm->CalcMaxDuration(caster));
        if (extend <= 0)
            return;

        swarm->SetMaxDuration(swarm->GetMaxDuration() + extend);
        swarm->SetDuration(swarm->GetDuration() + extend);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_enchant_amp_wrath_aura::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_enchant_amp_wrath_aura::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_amp_wrath()
{
    RegisterSpellScript(spell_enchant_amp_wrath_aura);
}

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

// Custom: classless enchants W1, Molten Lash: the scripts (EnchantAmpLavaLash.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpLavaLash.h"
#include "EnchantLavaSweep.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"

using namespace MysticEnchants;

// 226960 - Molten Lash, the slotted enchant. Its spell_proc row fires once per melee ability cast (phase CAST, after
// the cooldown started) that crit. Lava Lash and Ice Lash (which counts as it) each cut their own cooldown by EFFECT_0
// seconds, beside Volcanic Eruption's reset. Lava Lash and Lava Sweep share one cooldown: a crit of either cuts both.
class spell_custom_amp_lava_lash_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_lava_lash_enchant);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo &&
            AmpLavaLash::CutsCooldown(OriginalOf(spellInfo->Id), (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0) &&
            IsClauseActive(GetTarget(), ENCHANT_AMP_LAVA_LASH, AmpLavaLash::CLAUSE);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        int32 const cutS = aurEff->GetAmount();
        if (cutS <= 0)
            return;

        AmpLavaLash::CutCooldownPastGcd(GetTarget()->ToPlayer(), spellInfo, spellInfo->Id,
            uint32(cutS) * IN_MILLISECONDS, ENCHANT_AMP_LAVA_LASH, AmpLavaLash::CLAUSE);
        // W6: Lava Sweep and Lava Lash share one cooldown
        MysticEnchants::LavaSweep::OnLashCooldownCut(GetTarget()->ToPlayer(), spellInfo,
            uint32(cutS) * IN_MILLISECONDS);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_lava_lash_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_lava_lash_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_amp_lava_lash()
{
    RegisterSpellScript(spell_custom_amp_lava_lash_enchant);
}

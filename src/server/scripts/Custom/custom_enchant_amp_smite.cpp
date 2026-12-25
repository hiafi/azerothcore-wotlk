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

// Custom: classless enchants W1, Stoked Fire: the scripts (EnchantAmpSmite.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpLavaLash.h"
#include "EnchantAmpSmite.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"

using namespace MysticEnchants;

// 226970 - Stoked Fire, the slotted enchant. Its spell_proc row fires once per finished harmful spell cast (phase CAST,
// hit or miss). Smite, or a spell that counts as it, takes EFFECT_0 seconds off Holy Fire's cooldown, beside Kindled
// Faith's reset (which comes at the hit, after this; a reset leaves nothing to cut).
class spell_custom_amp_smite_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_smite_enchant);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && AmpSmite::CutsHolyFire(OriginalOf(spellInfo->Id)) &&
            IsClauseActive(GetTarget(), ENCHANT_AMP_SMITE, AmpSmite::CLAUSE);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        int32 const cutS = aurEff->GetAmount();
        if (cutS <= 0)
            return;

        AmpLavaLash::CutCooldownPastGcd(GetTarget()->ToPlayer(), eventInfo.GetSpellInfo(), AmpSmite::SPELL_HOLY_FIRE,
            uint32(cutS) * IN_MILLISECONDS, ENCHANT_AMP_SMITE, AmpSmite::CLAUSE);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_smite_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_smite_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_amp_smite()
{
    RegisterSpellScript(spell_custom_amp_smite_enchant);
}

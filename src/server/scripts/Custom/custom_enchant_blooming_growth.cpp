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

// Custom: classless enchants W9, Blooming Growth: the scripts (EnchantBloomingGrowth.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "DruidMechanics.h"
#include "EnchantBloomingGrowth.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 228020 - Blooming Growth, the slotted enchant. Its spell_proc row is every landed Swiftmend and Regrowth. Its removal
// (an unslot, a build swap, the logout) takes the critical Regrowth away.
class spell_custom_blooming_growth : public AuraScript
{
    PrepareAuraScript(spell_custom_blooming_growth);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::BloomingGrowth::SPELL_BLOOMING_GROWTH_CRIT });
    }

    static uint8 ClauseOf(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo)
            return 0;

        uint32 const original = MysticEnchants::OriginalOf(spellInfo->Id);
        return MysticEnchants::BloomingGrowth::ClauseFor(original == Druid::SPELL_SWIFTMEND,
            original == Druid::SPELL_REGROWTH, eventInfo.GetHitMask() & PROC_HIT_CRITICAL);
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        uint8 const clause = ClauseOf(eventInfo);
        return clause && eventInfo.GetActor() == GetTarget() && eventInfo.GetActionTarget() &&
            GetTarget()->IsPlayer() && MysticEnchants::IsClauseActive(GetTarget(),
                MysticEnchants::ENCHANT_BLOOMING_GROWTH, clause);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Player* player = GetTarget()->ToPlayer();
        if (ClauseOf(eventInfo) == MysticEnchants::BloomingGrowth::CLAUSE_SWIFTMEND)
            MysticEnchants::BloomingGrowth::OnSwiftmend(player);
        else
            MysticEnchants::BloomingGrowth::SpreadRegrowth(player, eventInfo.GetActionTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::BloomingGrowth::SPELL_BLOOMING_GROWTH_CRIT);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_blooming_growth::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_blooming_growth::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_blooming_growth::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_blooming_growth()
{
    RegisterSpellScript(spell_custom_blooming_growth);
}

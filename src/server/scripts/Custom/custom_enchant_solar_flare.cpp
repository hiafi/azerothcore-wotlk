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

// Custom: classless enchants W2, Solar Flare: the scripts (EnchantSolarFlare.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantHotStreak.h"
#include "EnchantSolarFlare.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 226700 - Solar Flare, the slotted enchant. Its spell_proc row is every direct Wrath hit (druid class bit, phase HIT):
// each counts toward Hot Streak through the shared entry point, crit or not, so a Wrath that does not crit clears
// Heating Up as the talent's rule says. A tick is never a direct hit, and a triggered copy of Wrath never reaches the
// row.
class spell_custom_solar_flare_wrath : public AuraScript
{
    PrepareAuraScript(spell_custom_solar_flare_wrath);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || eventInfo.GetActor() != owner)
            return false;

        uint32 const original = MysticEnchants::OriginalOf(spellInfo->GetFirstRankSpell()->Id);
        return original == MysticEnchants::SolarFlare::SPELL_WRATH &&
            MysticEnchants::IsClauseActive(owner, MysticEnchants::ENCHANT_SOLAR_FLARE,
                MysticEnchants::SolarFlare::CLAUSE_HOT_STREAK);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::HotStreak::CountHit(GetTarget(), (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_solar_flare_wrath::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_solar_flare_wrath::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_solar_flare()
{
    RegisterSpellScript(spell_custom_solar_flare_wrath);
}

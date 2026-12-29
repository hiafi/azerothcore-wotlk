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

// Custom: classless enchants W9, Mending Tide: the scripts (EnchantMendingTide.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantMendingTide.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 228040 - Mending Tide, the slotted enchant. Its spell_proc row is the player's own Riptide landing, never a triggered
// copy. Its removal (an unslot, a build swap, the logout) takes Mending Tides and its Keep Riptide buff away.
class spell_custom_mending_tide : public AuraScript
{
    PrepareAuraScript(spell_custom_mending_tide);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::MendingTide::SPELL_MENDING_TIDES,
            MysticEnchants::MendingTide::SPELL_KEEP_RIPTIDE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return eventInfo.GetActor() == GetTarget() && eventInfo.GetActionTarget() && spellInfo &&
            MysticEnchants::OriginalOf(spellInfo->Id) == MysticEnchants::MendingTide::SPELL_RIPTIDE;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::MendingTide::OnRiptide(GetTarget(), eventInfo.GetActionTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::MendingTide::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_mending_tide::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_mending_tide::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_mending_tide::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 228041 - Mending Tides, on the ally: a wave every 2 sec, cast by the shaman.
class spell_custom_mending_tides : public AuraScript
{
    PrepareAuraScript(spell_custom_mending_tides);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::MendingTide::SPELL_MENDING_TIDES_HEAL,
            MysticEnchants::MendingTide::SPELL_MENDING_CHAINS });
    }

    void HandlePeriodic(AuraEffect const* /*aurEff*/)
    {
        PreventDefaultAction();
        Unit* shaman = GetCaster();
        if (!shaman || !MysticEnchants::MendingTide::Wave(shaman, GetTarget()))
            Remove();
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_mending_tides::HandlePeriodic, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

void AddSC_custom_enchant_mending_tide()
{
    RegisterSpellScript(spell_custom_mending_tide);
    RegisterSpellScript(spell_custom_mending_tides);
}

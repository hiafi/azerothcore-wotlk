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

// Custom: classless enchants W9, Low Tide: the scripts (EnchantLowTide.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantLowTide.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 228000 - Low Tide, the slotted enchant. Its spell_proc row is a critical of the player's Healing Wave or Riptide, a
// hit or a tick, no triggered cast. The critical chance itself is MysticEnchants::LowTide::ApplyCritTaken.
class spell_custom_low_tide : public AuraScript
{
    PrepareAuraScript(spell_custom_low_tide);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::LowTide::SPELL_RIPTIDE });
    }

    static MysticEnchants::LowTide::CritEffect EffectOf(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo ? MysticEnchants::LowTide::EffectOf(MysticEnchants::OriginalOf(spellInfo->Id),
            eventInfo.GetTypeMask() & PROC_FLAG_DONE_PERIODIC) : MysticEnchants::LowTide::CritEffect::None;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        if (eventInfo.GetActor() != GetTarget() || !GetTarget()->IsPlayer() || !eventInfo.GetActionTarget())
            return false;

        switch (EffectOf(eventInfo))
        {
            case MysticEnchants::LowTide::CritEffect::Spread:
                return MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_LOW_TIDE,
                    MysticEnchants::LowTide::CLAUSE_SPREAD);
            case MysticEnchants::LowTide::CritEffect::Extend:
                return MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_LOW_TIDE,
                    MysticEnchants::LowTide::CLAUSE_EXTENSION);
            default:
                return false;
        }
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Player* player = GetTarget()->ToPlayer();
        if (EffectOf(eventInfo) == MysticEnchants::LowTide::CritEffect::Spread)
            MysticEnchants::LowTide::SpreadRiptide(player, eventInfo.GetActionTarget());
        else
            MysticEnchants::LowTide::ExtendRiptide(player, eventInfo.GetActionTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_low_tide::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_low_tide::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_low_tide()
{
    RegisterSpellScript(spell_custom_low_tide);
}

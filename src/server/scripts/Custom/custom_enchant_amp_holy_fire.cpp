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
// Custom: classless enchants W2, Sacred Embers: the scripts (EnchantAmpHolyFire.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpHolyFire.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227000 - Sacred Embers, the slotted enchant. Its spell_proc row is every damage-over-time tick the player deals
// (family 0, DONE_PERIODIC, 5%, scaled by Proc Chance). A tick of Holy Fire, or of a spell that counts as it, resets
// that spell's own cooldown, beside Kindled Faith's reset and Stoked Fire's cut; Epiphany of Light rolls on the same
// ticks on its own.
// Triggered casts: a periodic tick carries no Spell (GetProcSpell is null), so whether the Holy Fire was cast or
// triggered cannot be told here. No triggered Holy Fire exists today (no proc, script or twin casts 14914 or its
// twin); one added later would reset the cooldown from its ticks too and must be excluded here, e.g. by a caster-
// scoped marker aura its cast applies.
class spell_custom_amp_holy_fire_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_holy_fire_enchant);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && GetTarget()->IsPlayer() &&
            MysticEnchants::AmpHolyFire::Resets(MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_AMP_HOLY_FIRE,
                MysticEnchants::AmpHolyFire::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::AmpHolyFire::ResetPastGcd(GetTarget()->ToPlayer(), eventInfo.GetSpellInfo()->Id);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_holy_fire_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_holy_fire_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_amp_holy_fire()
{
    RegisterSpellScript(spell_custom_amp_holy_fire_enchant);
}

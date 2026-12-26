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

// Custom: classless enchants W3, Purging Fire: the scripts (EnchantAmpExorcism.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAmpExorcism.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227020 - Purging Fire, the slotted enchant. Its spell_proc row fires once per harmful cast (phase CAST; triggered
// casts never proc). Holy Fire, or a spell that counts as it, grants the buff 227021 (the next Exorcism is instant);
// Exorcism, or a spell that counts as it, removes it. The CAST phase comes after the cast time was read, so the
// Exorcism that removes the buff was already instant by it. The buff has no charges: with Art of War also up only the
// first -100% modifier applies (Player::ApplySpellMod), so a charge spend could leave this buff up after an instant
// Exorcism; the removal here always takes it. Holy Ascension's Exorcism buff is another id and is not touched.
class spell_custom_amp_exorcism_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_exorcism_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::AmpExorcism::SPELL_AMP_EXORCISM_BUFF });
    }

    static MysticEnchants::AmpExorcism::CastEffect EffectOf(SpellInfo const* spellInfo)
    {
        return spellInfo ? MysticEnchants::AmpExorcism::OnCast(MysticEnchants::OriginalOf(spellInfo->Id))
                         : MysticEnchants::AmpExorcism::CastEffect::None;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        switch (EffectOf(eventInfo.GetSpellInfo()))
        {
            case MysticEnchants::AmpExorcism::CastEffect::Grant:
                return MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_AMP_EXORCISM,
                                                      MysticEnchants::AmpExorcism::CLAUSE);
            case MysticEnchants::AmpExorcism::CastEffect::Spend:
                // Always: no buff outlives the Exorcism that follows it, clause or not.
                return GetTarget()->HasAura(MysticEnchants::AmpExorcism::SPELL_AMP_EXORCISM_BUFF);
            default:
                return false;
        }
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* player = GetTarget();
        // Removed first either way: a grant gives a fresh 15 s buff.
        player->RemoveAurasDueToSpell(MysticEnchants::AmpExorcism::SPELL_AMP_EXORCISM_BUFF);
        if (EffectOf(eventInfo.GetSpellInfo()) == MysticEnchants::AmpExorcism::CastEffect::Grant)
            player->CastSpell(player, MysticEnchants::AmpExorcism::SPELL_AMP_EXORCISM_BUFF, true);
    }

    // Unslot (or the enchant aura going for any reason): the buff goes with it.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::AmpExorcism::SPELL_AMP_EXORCISM_BUFF);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_exorcism_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_exorcism_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_amp_exorcism_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_amp_exorcism()
{
    RegisterSpellScript(spell_custom_amp_exorcism_enchant);
}

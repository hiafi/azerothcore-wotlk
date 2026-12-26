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

// Custom: classless enchants W3, Surging Echoes: the scripts (EnchantEchoingLight.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantEchoingLight.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ShamanMechanics.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"

// 226840 - Surging Echoes, the slotted enchant. Its spell_proc row is every critical harmful spell hit, triggered casts
// included (family 0, phase HIT, PROC_ATTR_TRIGGERED_CAN_PROC); only a Lightning Overload copy's crit passes the check
// (clause 1), and it rolls the player's own Surge of Light chance (OnOverloadCrit).
class spell_custom_echoing_light_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_echoing_light_enchant);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == GetTarget() && GetTarget()->IsPlayer() &&
            MysticEnchants::EchoingLight::RollsSurge(Shaman::IsOverloadCopy(spellInfo->Id),
                (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_ECHOING_LIGHT,
                MysticEnchants::EchoingLight::CLAUSE_SURGE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::EchoingLight::OnOverloadCrit(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_echoing_light_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_echoing_light_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 585 - Smite (a third binding, beside spell_pri_holy_word_engine and spell_pri_surge_of_light_consume): a Smite cast
// with Surge of Light grants 2 Echo. The buff is read at BeforeCast as the consume reads it, so the order of the two
// AfterCasts does not matter.
class spell_custom_echoing_light_smite : public SpellScript
{
    PrepareSpellScript(spell_custom_echoing_light_smite);

    void RecordSurge()
    {
        Unit* caster = GetCaster();
        _hadSurge = caster && caster->HasAura(MysticEnchants::EchoingLight::SPELL_SURGE_OF_LIGHT);
    }

    void GrantEcho()
    {
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !MysticEnchants::EchoingLight::GrantsEcho(_hadSurge, GetSpell()->IsTriggered()) ||
            !MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_ECHOING_LIGHT,
                MysticEnchants::EchoingLight::CLAUSE_ECHO))
            return;

        Shaman::AddEcho(player, MysticEnchants::EchoingLight::ECHO_PER_SURGE_SMITE);
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_custom_echoing_light_smite::RecordSurge);
        AfterCast += SpellCastFn(spell_custom_echoing_light_smite::GrantEcho);
    }

private:
    bool _hadSurge = false;
};

void AddSC_custom_enchant_echoing_light()
{
    RegisterSpellScript(spell_custom_echoing_light_enchant);
    RegisterSpellScript(spell_custom_echoing_light_smite);
}

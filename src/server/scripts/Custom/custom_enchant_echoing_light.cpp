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
// MysticEnchants::IsClauseActive. Clause 1 has no script here: the Lightning Overload script calls
// MysticEnchants::EchoingLight::OnOverloadCopy.

#include "EnchantEchoingLight.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "ShamanMechanics.h"
#include "Spell.h"
#include "SpellScript.h"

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
    RegisterSpellScript(spell_custom_echoing_light_smite);
}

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

// Custom: classless enchants W6, the shared magic hit off a melee strike (EnchantStrikeHit.h): the helpers' script.
// Bound to every helper spell by mystic_enchants_kit.strike_hit. A helper is only ever cast by
// MysticEnchants::StrikeHit::Cast, which the enchants call behind their own clause checks.

#include "EnchantStrikeHit.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// Every StrikeHit helper. Its crit is the strike's (EFFECT_2's value), set before the hit is computed (the crit bonus
// is applied after OnHit, from this entry's crit); OnHit multiplies the hit by EFFECT_1's value, a percent.
class spell_custom_enchant_strike_hit : public SpellScript
{
    PrepareSpellScript(spell_custom_enchant_strike_hit);

    void HandleBeforeHit(SpellMissInfo /*missInfo*/)
    {
        Unit const* target = GetHitUnit();
        if (!target)
            return;

        for (TargetInfo& info : *GetSpell()->GetUniqueTargetInfo())
            if (info.targetGUID == target->GetGUID())
                info.crit = GetSpellValue()->EffectBasePoints[EFFECT_2] != 0;
    }

    void HandleHit()
    {
        SetHitDamage(MysticEnchants::StrikeHit::Scale(GetHitDamage(), GetSpellValue()->EffectBasePoints[EFFECT_1]));
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_enchant_strike_hit::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_enchant_strike_hit::HandleHit);
    }
};

void AddSC_custom_enchant_strike_hit()
{
    RegisterSpellScript(spell_custom_enchant_strike_hit);
}

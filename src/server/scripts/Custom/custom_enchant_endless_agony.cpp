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

// Custom: classless enchants W2, Endless Agony: the scripts (EnchantEndlessAgony.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantEndlessAgony.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 58381 - Mind Flay's damage tick: each tick that hits adds a stack of Endless Agony to the target, per caster. A
// second binding (Twilight Paragon adds another); Madness hangs on the channel 15407 and is not touched.
class spell_custom_endless_agony_builder : public SpellScript
{
    PrepareSpellScript(spell_custom_endless_agony_builder);

    bool _hit = false;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::EndlessAgony::SPELL_ENDLESS_AGONY_STACK });
    }

    // A reflected spell reaches AfterHit too, with the caster as its target.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_hit && MysticEnchants::EndlessAgony::BuildsStack(MysticEnchants::OriginalOf(GetSpellInfo()->Id)))
            MysticEnchants::EndlessAgony::AddStack(GetCaster(), GetHitUnit());
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_endless_agony_builder::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_endless_agony_builder::HandleAfterHit);
    }
};

void AddSC_custom_enchant_endless_agony()
{
    RegisterSpellScript(spell_custom_endless_agony_builder);
}

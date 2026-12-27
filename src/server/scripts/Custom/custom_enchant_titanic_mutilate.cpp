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

// Custom: classless enchants W4, Titanic Mutilate: the scripts (EnchantTitanicMutilate.h). Every effect is gated by
// MysticEnchants::IsClauseActive. The twin's Mutilate behavior comes from the stock scripts bound beside these
// (spell_rog_mutilate_rework on 227171, spell_rog_dual_strike_hand on 227172) and from MysticEnchants::OriginalOf at
// the rogue code's exact-id sites.

#include "EnchantBleeds.h"
#include "EnchantTitanicMutilate.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227171 - Titanic Mutilate: cast only while its clause is usable (Mutilate known).
class spell_custom_titanic_mutilate : public SpellScript
{
    PrepareSpellScript(spell_custom_titanic_mutilate);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_TITANIC_MUTILATE,
            MysticEnchants::TitanicMutilate::CLAUSE_TITANIC_MUTILATE) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_titanic_mutilate::HandleCheckCast);
    }
};

// 227172 - Titanic Mutilate's strike: 20% more against a target with any bleed of the caster's (decision 3 A, by
// mechanic). Same hook as spell_rog_dual_strike_hand's rescale; both multiply the hit, so their order does not matter.
class spell_custom_titanic_mutilate_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_titanic_mutilate_strike);

    void HandleBleedBonus(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!target || !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_TITANIC_MUTILATE,
                MysticEnchants::TitanicMutilate::CLAUSE_TITANIC_MUTILATE))
            return;

        SetHitDamage(MysticEnchants::TitanicMutilate::StrikeDamage(GetHitDamage(),
            MysticEnchants::Bleeds::HasOwn(target, caster->GetGUID())));
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_custom_titanic_mutilate_strike::HandleBleedBonus, EFFECT_0,
            SPELL_EFFECT_WEAPON_PERCENT_DAMAGE);
    }
};

void AddSC_custom_enchant_titanic_mutilate()
{
    RegisterSpellScript(spell_custom_titanic_mutilate);
    RegisterSpellScript(spell_custom_titanic_mutilate_strike);
}

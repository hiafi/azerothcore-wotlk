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

// Custom: classless enchants P1, Disciple of Arugal (EnchantArugal.h).

#include "EnchantArugal.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "Unit.h"

namespace MysticEnchants::Arugal
{
    Aura* GetMissilesChannel(Unit const* caster)
    {
        Aura* arcane = caster->GetAuraOfRankedSpell(SPELL_ARCANE_MISSILES, caster->GetGUID());
        Aura* shadow = caster->GetAura(SPELL_SHADOW_MISSILES, caster->GetGUID());
        if (!arcane || !shadow)
            return arcane ? arcane : shadow;

        return shadow->GetDuration() > arcane->GetDuration() ? shadow : arcane;
    }

    void AddTaint(Unit* caster, Unit* target)
    {
        if (!caster || !target || !target->IsAlive() || !IsClauseActive(caster, ENCHANT_ARUGAL, CLAUSE_TAINT))
            return;

        caster->AddAura(SPELL_TAINT, target);
    }

    void OnPeriodicTick(Unit* target, Unit* attacker, uint32 spellId, uint32& damage)
    {
        if (!SpendsTaint(spellId) || !damage || !target || !attacker)
            return;

        Aura* taint = target->GetAura(SPELL_TAINT, attacker->GetGUID());
        if (!taint || !IsClauseActive(attacker, ENCHANT_ARUGAL, CLAUSE_TAINT))
            return;

        AuraEffect const* bonus = attacker->GetAuraEffect(SPELL_ARUGAL_AURA, EFFECT_0);
        if (!bonus)
            return;

        damage = TaintedTickDamage(damage, bonus->GetAmount());
        taint->ModStackAmount(-1);
    }
}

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

// Custom: classless enchants W2, Twilight Paragon: the hook functions called from other files
// (EnchantTwilightParagon.h).

#include "EnchantTwilightParagon.h"
#include "MysticEnchants.h"
#include "SpellAuras.h"
#include "SpellDefines.h"
#include "Unit.h"

namespace MysticEnchants::TwilightParagon
{
    void AddLight(Unit* caster)
    {
        if (!caster || !caster->IsPlayer() || !IsClauseActive(caster, ENCHANT_TWILIGHT_PARAGON, CLAUSE_LIGHT))
            return;

        // AddAura on the buff already there adds a stack (CumulativeAura 10) and refreshes its duration.
        caster->AddAura(SPELL_PARAGON_OF_LIGHT, caster);
    }

    void SpendLight(Unit* caster, Unit* target)
    {
        if (!caster || !target || caster == target || !IsClauseActive(caster, ENCHANT_TWILIGHT_PARAGON, CLAUSE_LIGHT))
            return;

        Aura* light = caster->GetAura(SPELL_PARAGON_OF_LIGHT);
        if (!light)
            return;

        uint8 const stacks = light->GetStackAmount();
        light->Remove();

        // The stacks ride in effect 2's value (DieSides 0, so it arrives as passed); its script multiplies the hit.
        if (target->IsAlive())
            caster->CastCustomSpell(SPELL_TWILIGHT_EXORCISM, SPELLVALUE_BASE_POINT1, stacks, target, true);

        if (!IsClauseActive(caster, ENCHANT_TWILIGHT_PARAGON, CLAUSE_DARKNESS))
            return;

        Aura* darkness = caster->GetAura(SPELL_PARAGON_OF_DARKNESS);
        uint32 const remaining = darkness ? uint32(std::max(darkness->GetDuration(), 0)) : 0;
        if (!darkness)
            darkness = caster->AddAura(SPELL_PARAGON_OF_DARKNESS, caster);

        if (!darkness)
            return;

        int32 const duration = int32(DarknessDurationMs(stacks, remaining));
        darkness->SetMaxDuration(duration);
        darkness->SetDuration(duration);
    }

    void OnDarknessTick(Unit* caster, Unit* target, uint32 tickSpellId)
    {
        uint32 const hit = DarknessHitOf(tickSpellId);
        if (!hit || !caster || !target || caster == target || !target->IsAlive() ||
            !caster->HasAura(SPELL_PARAGON_OF_DARKNESS) ||
            !IsClauseActive(caster, ENCHANT_TWILIGHT_PARAGON, CLAUSE_DARKNESS))
            return;

        caster->CastSpell(target, hit, true);
    }

    void Clear(Unit* unit)
    {
        unit->RemoveAurasDueToSpell(SPELL_PARAGON_OF_LIGHT);
        unit->RemoveAurasDueToSpell(SPELL_PARAGON_OF_DARKNESS);
    }
}

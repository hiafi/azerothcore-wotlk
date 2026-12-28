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

// Custom: classless enchants W6, Elemental Assassin: the hook functions called from other files
// (EnchantElementalAssassin.h).

#include "EnchantElementalAssassin.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"

namespace MysticEnchants::ElementalAssassin
{
    bool TakeEmpower(Player* player, uint32 original, bool triggered, int32& damagePct, int32& extraSec)
    {
        damagePct = 0;
        extraSec = 0;
        if (!player || !CountsAsShockCast(original, triggered))
            return false;

        Aura* buff = player->GetAura(SPELL_ELEMENTAL_ASSASSIN_BUFF);
        if (!buff || !IsClauseActive(player, ENCHANT_ELEMENTAL_ASSASSIN, CLAUSE_ASSASSIN))
            return false;

        AuraEffect const* damage = buff->GetEffect(EFFECT_0);
        AuraEffect const* extra = buff->GetEffect(EFFECT_1);
        damagePct = damage ? damage->GetAmount() : 0;
        extraSec = extra ? extra->GetAmount() : 0;
        buff->Remove();
        return true;
    }

    void GrantBlade(Player* player, uint32 original, bool triggered)
    {
        if (!player || !CountsAsShockCast(original, triggered) ||
            !IsClauseActive(player, ENCHANT_ELEMENTAL_ASSASSIN, CLAUSE_BLADES))
            return;

        // A recast refreshes the blade; its Backstab half has no duration of its own and lives with it.
        player->CastSpell(player, BladeOf(original), TRIGGERED_FULL_MASK);
    }

    void OnBackstabHit(Player* player, bool triggered)
    {
        if (!player || triggered || !IsClauseActive(player, ENCHANT_ELEMENTAL_ASSASSIN, CLAUSE_ASSASSIN))
            return;

        // A dummy without charges: a recast only refreshes it.
        player->CastSpell(player, SPELL_ELEMENTAL_ASSASSIN_BUFF, TRIGGERED_FULL_MASK);
    }

    void OnBladeChanged(Unit* unit, uint32 blade, bool apply)
    {
        uint32 const half = BackstabHalfOf(blade);
        if (!unit || !half)
            return;

        if (!apply)
            unit->RemoveAurasDueToSpell(half);
        else if (!unit->HasAura(half))
            unit->CastSpell(unit, half, TRIGGERED_FULL_MASK);
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        for (uint32 blade : { SPELL_BLADE_NATURE, SPELL_BLADE_FIRE, SPELL_BLADE_FROST })
        {
            unit->RemoveAurasDueToSpell(blade);
            unit->RemoveAurasDueToSpell(BackstabHalfOf(blade));
        }

        unit->RemoveAurasDueToSpell(SPELL_ELEMENTAL_ASSASSIN_BUFF);
    }
}

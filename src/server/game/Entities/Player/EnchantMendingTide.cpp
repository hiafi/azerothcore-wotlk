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

// Custom: classless enchants W9, Mending Tide: the hook functions called from other files (EnchantMendingTide.h).

#include "EnchantMendingTide.h"
#include "EnchantAllyHeal.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "Unit.h"

namespace MysticEnchants::MendingTide
{
    void OnRiptide(Unit* player, Unit* target)
    {
        if (IsClauseActive(player, ENCHANT_MENDING_TIDE, CLAUSE_TIDES))
            player->CastSpell(target, SPELL_MENDING_TIDES, TRIGGERED_FULL_MASK);

        // One that is up already stays as it is, whoever granted it.
        if (IsClauseActive(player, ENCHANT_MENDING_TIDE, CLAUSE_KEEP_RIPTIDE) && !player->HasAura(SPELL_KEEP_RIPTIDE))
            if (Aura* keep = player->AddAura(SPELL_KEEP_RIPTIDE, player))
                if (AuraEffect* mark = keep->GetEffect(EFFECT_0))
                    mark->SetAmount(KEEP_RIPTIDE_MARK);
    }

    static void HealAlly(Unit* shaman, Unit* ally, bool withChains)
    {
        // The shaman casts both, not the holder: Mending Chains counts for its caster's Chain Heal only.
        if (shaman->CastSpell(ally, SPELL_MENDING_TIDES_HEAL, TRIGGERED_FULL_MASK) == SPELL_CAST_OK && withChains)
            shaman->CastSpell(ally, SPELL_MENDING_CHAINS, TRIGGERED_FULL_MASK);
    }

    bool Wave(Unit* shaman, Unit* holder)
    {
        if (!shaman->IsAlive() || !IsClauseActive(shaman, ENCHANT_MENDING_TIDE, CLAUSE_TIDES))
            return false;

        bool const withChains = IsClauseActive(shaman, ENCHANT_MENDING_TIDE, CLAUSE_CHAINS);
        HealAlly(shaman, holder, withChains);
        for (Unit* ally : AllyHeal::Pick(shaman, holder, TIDES_RANGE, TIDES_ALLIES, SPELL_MENDING_TIDES_HEAL, true,
            { .unit = holder }))
            HealAlly(shaman, ally, withChains);

        return true;
    }

    void Clear(Unit* player)
    {
        // LIMIT_N: at most one, in the caster's list wherever its ally is.
        for (Aura* aura : player->GetSingleCastAuras())
            if (aura->GetId() == SPELL_MENDING_TIDES)
            {
                aura->Remove();
                break;
            }

        AuraEffect const* keep = player->GetAuraEffect(SPELL_KEEP_RIPTIDE, EFFECT_0);
        if (keep && IsOwnKeepRiptide(keep->GetAmount()))
            player->RemoveAurasDueToSpell(SPELL_KEEP_RIPTIDE);
    }
}

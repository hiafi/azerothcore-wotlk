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

// Custom: classless enchants W6, Molten Earth: the hook functions called from other files (EnchantMoltenEarth.h).

#include "EnchantMoltenEarth.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"

namespace MysticEnchants::MoltenEarth
{
    int32 SuperHotPct(Unit const* caster)
    {
        if (!caster || !IsClauseActive(caster, ENCHANT_MOLTEN_EARTH, CLAUSE_SUPER_HOT))
            return 0;

        AuraEffect const* superHot = caster->GetAuraEffect(SPELL_SUPER_HOT, EFFECT_0, caster->GetGUID());
        return superHot ? std::max(superHot->GetAmount(), 0) : 0;
    }

    void SpendSuperHot(Player* player)
    {
        if (player)
            player->RemoveAurasDueToSpell(SPELL_SUPER_HOT, player->GetGUID());
    }

    void GrantSuperHeated(Player* player)
    {
        if (!player)
            return;

        player->RemoveAurasDueToSpell(SPELL_SUPER_HEATED, player->GetGUID());
        player->RemoveAurasDueToSpell(SPELL_SUPER_HEATED_SHAMAN, player->GetGUID());
        player->CastSpell(player, SPELL_SUPER_HEATED, true);
        player->CastSpell(player, SPELL_SUPER_HEATED_SHAMAN, true);
    }

    void LeavePatch(Player* player, Unit* target)
    {
        if (player && target && target != player && target->IsAlive() &&
            IsClauseActive(player, ENCHANT_MOLTEN_EARTH, CLAUSE_PATCH))
            player->CastSpell(target, SPELL_MOLTEN_EARTH_PATCH, true);
    }

    void OnEnchantRemoved(Unit* unit)
    {
        if (!unit)
            return;

        for (uint32 spellId : { SPELL_SUPER_HOT, SPELL_SUPER_HEATED, SPELL_SUPER_HEATED_SHAMAN })
            unit->RemoveAurasDueToSpell(spellId, unit->GetGUID());
    }

    void OnSuperHeatedRemoved(Unit* unit, uint32 removedSpellId)
    {
        if (uint32 const partner = unit ? SuperHeatedPartner(removedSpellId) : 0)
            unit->RemoveAurasDueToSpell(partner, unit->GetGUID());
    }
}

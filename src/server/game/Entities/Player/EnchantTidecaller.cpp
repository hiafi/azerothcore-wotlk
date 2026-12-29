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

// Custom: classless enchants W9, Tidecaller: the hook functions called from other files (EnchantTidecaller.h).

#include "EnchantTidecaller.h"
#include "HealMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ShamanMechanics.h"
#include "SpellAuraEffects.h"

namespace MysticEnchants::Tidecaller
{
    void GrantBoon(Player* player, Unit* ally)
    {
        if (player && ally)
            player->AddAura(SPELL_TIDECALLERS_BOON, ally);
    }

    void GrantGift(Player* player)
    {
        if (player)
            player->AddAura(SPELL_TIDECALLERS_GIFT, player);
    }

    void ModifyTick(Unit const* target, Unit const* healer, uint32& heal, SpellInfo const* spellInfo)
    {
        if (!target || !healer || !healer->IsPlayer() || !Heal::IsNaturePeriodicHeal(spellInfo))
            return;

        ObjectGuid const guid = healer->GetGUID();
        AuraEffect const* boon = target->GetAuraEffect(SPELL_TIDECALLERS_BOON, EFFECT_0, guid);
        AuraEffect const* gift = healer->GetAuraEffect(SPELL_TIDECALLERS_GIFT, EFFECT_0, guid);
        if (!boon && !gift)
            return;

        // The amount already counts the stacks.
        int32 const boonPct = boon && IsClauseActive(healer, ENCHANT_TIDECALLER, CLAUSE_BOON) ? boon->GetAmount() : 0;
        int32 const giftPct = gift && IsClauseActive(healer, ENCHANT_TIDECALLER, CLAUSE_GIFT) ? gift->GetAmount() : 0;
        heal = RaisedTick(heal, boonPct, giftPct);
    }

    void ClearTidalWaves(Player* player)
    {
        if (!player || player->HasAura(ShamanData::SPELL_TIDAL_WAVES) ||
            player->HasAura(ShamanData::SPELL_TIDAL_WAVES_51563) ||
            player->HasAura(ShamanData::SPELL_TIDAL_WAVES_51564))
            return;

        player->RemoveAurasDueToSpell(ShamanData::SPELL_TIDAL_WAVES_BUFF);
    }
}

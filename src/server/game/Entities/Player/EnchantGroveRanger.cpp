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

// Custom: classless enchants W8, Grove Ranger: the hook functions called from other files (EnchantGroveRanger.h).

#include "EnchantGroveRanger.h"
#include "DataMap.h"
#include "EnchantAllyHeal.h"
#include "GameTime.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellMgr.h"

namespace MysticEnchants::GroveRanger
{
    static constexpr char const* BLOOMING_KEY = "MysticEnchants.GroveRanger.BloomingShot";

    // The last Blooming Shot. Lives as long as the Player object (a logout clears it).
    struct BloomingData : public DataMap::Base
    {
        bool castBefore = false;
        uint32 lastCastMs = 0;
    };

    int32 OnBloomingShotCast(Player* player)
    {
        BloomingData* data = player->CustomData.GetDefault<BloomingData>(BLOOMING_KEY);
        uint32 const now = uint32(GameTime::GetGameTimeMS().count());
        bool const bonus = IsBloomingBonus(data->castBefore, data->lastCastMs, now);
        data->castBefore = true;
        data->lastCastMs = now;

        AuraEffect const* percent = player->GetAuraEffect(SPELL_GROVE_RANGER_AURA, EFFECT_2);
        return bonus && percent ? percent->GetAmount() : 0;
    }

    void OnStingTick(Unit* player, Unit* target, uint32 damage, int32 healPct, int32 medicinePct)
    {
        std::vector<Unit*> const allies = AllyHeal::HealFromDamage(player, target, damage,
            {
                .heal = SPELL_MEDICINAL_STING_HEAL,
                .pct = healPct,
                .allies = STING_ALLIES,
            });

        uint32 const total = GroveMedicineTotal(damage, medicinePct);
        for (Unit* ally : allies)
            AllyHeal::HealOverTime(player, ally, SPELL_GROVE_MEDICINE, total, AllyHeal::HotMode::Replace);
    }

    void RemoveSting(Unit* player)
    {
        // LIMIT_N: at most one, in the caster's list wherever its target is.
        for (Aura* aura : player->GetSingleCastAuras())
        {
            if (aura->GetId() == SPELL_MEDICINAL_STING)
            {
                aura->Remove();
                return;
            }
        }
    }

    void OnSpellsChanged(Player* player, uint32 spellId)
    {
        uint32 const first = sSpellMgr->GetFirstSpellInChain(spellId);
        if (first != SPELL_HEALING_TOUCH && first != SPELL_REGROWTH)
            return;

        for (uint32 powerId : { SPELL_RANGED_POWER, SPELL_HEALING_POWER })
            if (Aura* power = player->GetAura(powerId))
                power->RecalculateAmountOfEffects();
    }
}

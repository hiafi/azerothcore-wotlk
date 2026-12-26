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

// Custom: classless enchants W2, Solar Flare: the hook functions called from other files (EnchantSolarFlare.h).

#include "EnchantSolarFlare.h"
#include "DruidMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"

namespace MysticEnchants::SolarFlare
{
    void ApplySolarFire(Player* player, SpellInfo const* spellProto, float& doneTotalMod)
    {
        SpellSchoolMask const schoolMask = spellProto->GetSchoolMask();
        bool const fire = (schoolMask & SPELL_SCHOOL_MASK_FIRE) != 0;
        bool const nature = (schoolMask & SPELL_SCHOOL_MASK_NATURE) != 0;
        if (!fire || nature)
            return;

        // The cheap tests first: this runs for every spell of every player.
        AuraEffect const* solar = player->GetAuraEffect(Druid::SPELL_ECLIPSE_SOLAR, EFFECT_0);
        AuraEffect const* alignment = player->GetAuraEffect(Druid::SPELL_CELESTIAL_ALIGNMENT, EFFECT_0);
        if ((!solar && !alignment) || !IsClauseActive(player, ENCHANT_SOLAR_FLARE, CLAUSE_SOLAR_FIRE))
            return;

        // The Eclipse Mastery share, as Druid::ApplyDoneDamagePctMods reads it: 3/3 Eclipse only.
        float mastery = 0.0f;
        if (AuraEffect const* eclipseMastery = player->GetAuraEffect(Druid::SPELL_ECLIPSE_R3, EFFECT_2))
            mastery = CalculatePct(player->GetMasteryPercentage(), eclipseMastery->GetAmount());

        float const pct = SolarFirePct(fire, nature, solar ? float(solar->GetAmount()) : 0.0f,
                                       alignment ? float(alignment->GetAmount()) : 0.0f, mastery);
        if (pct != 0.0f)
            AddPct(doneTotalMod, pct);
    }
}

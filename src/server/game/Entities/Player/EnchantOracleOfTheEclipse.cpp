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

// Custom: classless enchants W9, Oracle of the Eclipse: the world side (EnchantOracleOfTheEclipse.h). The limits live in
// the player's CustomData under their own key, apart from the druid's Eclipse; a logout clears them, as it does those.

#include "EnchantOracleOfTheEclipse.h"
#include "DataMap.h"
#include "EnchantNatureHeal.h"
#include "GameTime.h"
#include "MysticEnchants.h"
#include "PaladinMechanics.h"
#include "Player.h"
#include "ShamanMechanics.h"

namespace MysticEnchants::OracleOfTheEclipse
{
    namespace
    {
        constexpr char const* LIMITS_KEY = "MysticEnchants.OracleOfTheEclipse.Limits";

        struct LimitsData : public DataMap::Base
        {
            Eclipse::Limits limits;
        };
    }

    bool TryEnter(Player* player, uint32 spellId)
    {
        std::optional<Eclipse::Side> const side = SideOf(OriginalOf(spellId));
        if (!player || !side || !IsClauseActive(player, ENCHANT_ORACLE_OF_THE_ECLIPSE, CLAUSE_ORACLE))
            return false;

        uint32 const now = uint32(GameTime::GetGameTimeMS().count());
        LimitsData* data = player->CustomData.GetDefault<LimitsData>(LIMITS_KEY);
        if (!Eclipse::CanEnter(data->limits, *side, player->HasAura(SPELL_SOLAR_ORACLE),
                player->HasAura(SPELL_LUNAR_ORACLE), now))
            return false;

        player->CastSpell(player, SideSpell(*side), true);
        data->limits = Eclipse::AfterEntering(data->limits, *side, now);

        // The opening cast spends none of this: Healing Wave has no use for Light's Grace, Holy Light none for Tidal
        // Waves. So each side feeds the other spell.
        if (*side == Eclipse::Side::Lunar)
            Shaman::GrantTidalWaves(player, TIDAL_WAVES_CHARGES);
        else
            NatureHeal::GrantLightsGrace(player);

        return true;
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        // Only with the side still open: later charges are the player's own (Riptide, the talents).
        if (unit->HasAura(SPELL_LUNAR_ORACLE))
            unit->RemoveAurasDueToSpell(ShamanData::SPELL_TIDAL_WAVES_BUFF);

        if (unit->HasAura(SPELL_SOLAR_ORACLE))
        {
            unit->RemoveAurasDueToSpell(PaladinData::SPELL_LIGHT_S_GRACE_FLASH_R3);
            unit->RemoveAurasDueToSpell(PaladinData::SPELL_LIGHT_S_GRACE_HOLY_LIGHT_R3);
        }

        unit->RemoveAurasDueToSpell(SPELL_LUNAR_ORACLE);
        unit->RemoveAurasDueToSpell(SPELL_SOLAR_ORACLE);
    }
}

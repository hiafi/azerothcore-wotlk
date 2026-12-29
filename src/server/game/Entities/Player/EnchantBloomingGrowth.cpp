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

// Custom: classless enchants W9, Blooming Growth: the hook functions called from other files (EnchantBloomingGrowth.h).

#include "EnchantBloomingGrowth.h"
#include "DruidMechanics.h"
#include "EnchantAllyHeal.h"
#include "EnchantNatureHeal.h"
#include "Player.h"
#include <algorithm>
#include <limits>
#include <vector>

namespace MysticEnchants::BloomingGrowth
{
    void OnSwiftmend(Player* player)
    {
        if (!player)
            return;

        player->CastSpell(player, SPELL_BLOOMING_GROWTH_CRIT, true);
        NatureHeal::GrantNaturesGrace(player);
    }

    void SpreadRegrowth(Player* player, Unit* healed)
    {
        // Everyone injured in range, the lowest health first: an ally that keeps its longer Regrowth gives its place to
        // the next one.
        std::vector<Unit*> allies = AllyHeal::Pick(player, healed, SPREAD_RANGE, std::numeric_limits<uint32>::max(),
            Druid::SPELL_REGROWTH, true, { .unit = healed });
        std::stable_partition(allies.begin(), allies.end(), [player](Unit const* ally)
        {
            return !ally->HasAura(Druid::SPELL_REGROWTH, player->GetGUID());
        });

        uint32 spread = 0;
        for (Unit* ally : allies)
        {
            if (NatureHeal::ApplyHot(player, ally, Druid::SPELL_REGROWTH, NatureHeal::RunningHot::NeverShorten))
                ++spread;

            if (spread >= SPREAD_ALLIES)
                break;
        }
    }
}

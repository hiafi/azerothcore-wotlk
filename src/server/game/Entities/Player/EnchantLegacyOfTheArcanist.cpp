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

// Custom: classless enchants W3, Legacy of the Arcanist: the hook functions called from other files
// (EnchantLegacyOfTheArcanist.h).

#include "EnchantLegacyOfTheArcanist.h"
#include "DataMap.h"
#include "GameTime.h"
#include "MysticEnchants.h"
#include "Player.h"

namespace MysticEnchants::LegacyOfTheArcanist
{
    namespace
    {
        constexpr char const* LIMITS_KEY = "MysticEnchants.LegacyOfTheArcanist.Limits";

        // The last call per school. Lives as long as the Player object (a logout clears it); an unslot keeps it,
        // which only ever delays the next Meteor.
        struct LimitsData : public DataMap::Base
        {
            std::array<bool, SCHOOL_COUNT> calledBefore = {};
            std::array<uint32, SCHOOL_COUNT> lastCallMs = {};
        };

        uint32 Now()
        {
            return uint32(GameTime::GetGameTimeMS().count());
        }

        bool Ready(LimitsData const* data, std::size_t index, uint32 now)
        {
            return !data || CanCall(data->calledBefore[index], data->lastCallMs[index], now);
        }
    }

    bool CanCallAny(Player const* player, uint32 spellId, uint32 schoolMask)
    {
        if (!player || IsOwnSpell(spellId) ||
            !IsClauseActive(player, ENCHANT_LEGACY_OF_THE_ARCANIST, CLAUSE_METEORS))
            return false;

        LimitsData const* data = player->CustomData.Get<LimitsData>(LIMITS_KEY);
        uint32 const now = Now();
        for (std::size_t i = 0; i < SCHOOL_COUNT; ++i)
            if (HasSchool(schoolMask, i) && Ready(data, i, now))
                return true;

        return false;
    }

    void Call(Player* player, Unit* target, uint32 spellId, uint32 schoolMask)
    {
        if (!target || !CanCallAny(player, spellId, schoolMask))
            return;

        LimitsData* data = player->CustomData.GetDefault<LimitsData>(LIMITS_KEY);
        uint32 const now = Now();
        for (std::size_t i = 0; i < SCHOOL_COUNT; ++i)
        {
            if (!HasSchool(schoolMask, i) || !Ready(data, i, now))
                continue;

            // The limit starts first, so nothing the Meteor sets off can call the same school again.
            data->calledBefore[i] = true;
            data->lastCallMs[i] = now;
            player->CastSpell(target, METEORS[i], true);
        }
    }
}

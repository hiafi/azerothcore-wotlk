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

// Custom: classless enchants W6, the shared "your Stormstrike landed" hook: the world side (EnchantStormstrike.h). The
// strikes of the cast in flight are kept in the shaman's CustomData (its map thread only), opened by the first strike
// and closed by OnLanded.

#include "EnchantStormstrike.h"
#include "DataMap.h"
#include "GameTime.h"
#include "Player.h"
#include "SpellInfo.h"
#include "Unit.h"
#include <vector>

namespace MysticEnchants::Stormstrike
{
    namespace
    {
        constexpr char const* STRIKES_KEY = "MysticEnchants.Stormstrike.Strikes";
        // The strikes resolve inside the cast that lands (launch, then the primary's hit hooks): anything older
        // belongs to a cast that never reached its AfterHit.
        constexpr uint32 STALE_MS = 1000;

        struct StrikesData : public DataMap::Base
        {
            ObjectGuid target;
            uint32 openedMs = 0;
            Strike mainHand;
            Strike offHand;
        };

        // Filled at startup by the enchants' AddSC_ functions, read only afterwards (the map threads never write).
        std::vector<Listener>& Listeners()
        {
            static std::vector<Listener> listeners;
            return listeners;
        }

        bool AnyListener(Player const* player)
        {
            for (Listener const& listener : Listeners())
                if (player->HasAura(listener.enchantAura))
                    return true;
            return false;
        }

        uint32 NowMs()
        {
            return uint32(GameTime::GetGameTimeMS().count());
        }
    }

    void Register(Listener const& listener)
    {
        if (listener.enchantAura && listener.onLanded)
            Listeners().push_back(listener);
    }

    void OnStrikeDamage(Unit* target, Unit* attacker, int32 damage, SpellInfo const* spellInfo, bool crit)
    {
        if (Listeners().empty() || !spellInfo || !target || !attacker || !attacker->IsPlayer())
            return;

        Hand const hand = HandOf(spellInfo->Id);
        if (hand == Hand::None)
            return;

        Player* shaman = attacker->ToPlayer();
        if (!AnyListener(shaman))
            return;

        StrikesData* data = shaman->CustomData.GetDefault<StrikesData>(STRIKES_KEY);
        uint32 const now = NowMs();
        if (data->target != target->GetGUID() || now - data->openedMs > STALE_MS)
        {
            *data = StrikesData();
            data->target = target->GetGUID();
            data->openedMs = now;
        }

        Strike& strike = hand == Hand::Main ? data->mainHand : data->offHand;
        strike.hit = true;
        strike.crit = strike.crit || crit;
        strike.damage += damage > 0 ? uint32(damage) : 0;
    }

    void OnLanded(Player* shaman, Unit* target, uint32 landed)
    {
        if (Listeners().empty() || !shaman || !target)
            return;

        Landed info;
        info.shaman = shaman;
        info.target = target;
        info.landed = landed;
        if (StrikesData* data = shaman->CustomData.Get<StrikesData>(STRIKES_KEY))
        {
            if (data->target == target->GetGUID() && NowMs() - data->openedMs <= STALE_MS)
            {
                info.mainHand = data->mainHand;
                info.offHand = data->offHand;
            }

            *data = StrikesData();
        }

        if (!info.FiresListeners())     // a fully missed Stormstrike fires no listener
            return;

        for (Listener const& listener : Listeners())
            if (shaman->HasAura(listener.enchantAura))
                listener.onLanded(info);
    }
}

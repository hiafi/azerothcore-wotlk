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

// Custom: classless enchants W10, the Shadow: the world side (EnchantShadowClone.h).

#include "EnchantShadowClone.h"
#include "DataMap.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "TemporarySummon.h"

namespace MysticEnchants::ShadowClone
{
    // Stock: Mirror Image's look and weapon copies, which Akaari's Echo uses too.
    static constexpr uint32 SPELL_CLONE_ME = 45204;
    static constexpr uint32 SPELL_COPY_WEAPON = 41054;
    static constexpr uint32 SPELL_COPY_OFF_HAND = 45205;

    static constexpr char const* SHADOW_KEY = "MysticEnchants.ShadowClone.Shadow";

    struct ShadowGuid : public DataMap::Base
    {
        ObjectGuid guid;
    };

    // The player's Shadow, on the player's map only.
    static Creature* FindShadow(Player* player)
    {
        ShadowGuid const* shadow = player->CustomData.Get<ShadowGuid>(SHADOW_KEY);
        return shadow ? ObjectAccessor::GetCreature(*player, shadow->guid) : nullptr;
    }

    // The event sits in the clone's own list and dies with it, so it may hold the clone.
    static void Watch(TempSummon* clone, ObjectGuid playerGuid, uint32 whileAura)
    {
        clone->m_Events.AddEventAtOffset([clone, playerGuid, whileAura]()
        {
            Player const* player = ObjectAccessor::GetPlayer(*clone, playerGuid);
            if (Stays(player != nullptr, player && player->IsAlive(), player && player->HasAura(whileAura)))
                Watch(clone, playerGuid, whileAura);
            else
                clone->UnSummon();
        }, WATCH_INTERVAL);
    }

    bool Summon(Player* player, Position const& position, uint32 whileAura, Milliseconds lifetime)
    {
        Dismiss(player);

        TempSummon* clone = player->SummonCreature(NPC_SHADOW, position, TEMPSUMMON_TIMED_DESPAWN,
            uint32(lifetime.count()));
        if (!clone)
            return false;

        clone->SetFaction(player->GetFaction());
        clone->SetReactState(REACT_PASSIVE);
        player->CastSpell(clone, SPELL_CLONE_ME, true);
        player->AddAura(SPELL_COPY_WEAPON, clone);
        player->AddAura(SPELL_COPY_OFF_HAND, clone);
        clone->SetSheath(SHEATH_STATE_MELEE);
        player->AddAura(SPELL_SHADOW_TINT, clone);

        player->CustomData.GetDefault<ShadowGuid>(SHADOW_KEY)->guid = clone->GetGUID();
        Watch(clone, player->GetGUID(), whileAura);
        return true;
    }

    void Dismiss(Player* player)
    {
        if (Creature* shadow = FindShadow(player))
            shadow->DespawnOrUnsummon();

        player->CustomData.Erase(SHADOW_KEY);
    }

    bool Throw(Player* player, Unit* target)
    {
        Creature* shadow = FindShadow(player);
        if (!shadow || !target || !target->IsInMap(shadow))
            return false;

        shadow->SetFacingToObject(target);
        return shadow->CastSpell(target, SPELL_SHADOW_THROW,
            TriggerCastFlags(TRIGGERED_FULL_MASK | TRIGGERED_DONT_ENTER_COMBAT)) == SPELL_CAST_OK;
    }
}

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

// Custom: classless enchants W6, Stormborn: the hook functions called from other files (EnchantStormborn.h).

#include "EnchantStormborn.h"
#include "DataMap.h"
#include "EnchantStormstrike.h"
#include "GameTime.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellHistory.h"

namespace MysticEnchants::Stormborn
{
    namespace
    {
        constexpr char const* SHIELD_CUT_KEY = "MysticEnchants.Stormborn.ShieldCut";

        // The last Lightning Shield cut. Lives as long as the Player object (a logout clears it); an unslot keeps
        // it, which only ever delays the next cut.
        struct ShieldCutData : public DataMap::Base
        {
            bool cutBefore = false;
            uint32 lastCutMs = 0;
        };

        uint32 Now()
        {
            return uint32(GameTime::GetGameTimeMS().count());
        }

        // Shamanistic Rage's running cooldown, shorter by `ms` (nothing when it is ready).
        void CutRage(Player* player, int32 ms)
        {
            if (player->GetSpellHistory()->HasCooldown(SPELL_SHAMANISTIC_RAGE))
                player->GetSpellHistory()->ModifyCooldown(SPELL_SHAMANISTIC_RAGE, -ms);
        }
    }

    void OnStormstrikeLanded(Stormstrike::Landed const& landed)
    {
        Player* player = landed.shaman;
        if (!player || !player->IsAlive() || !player->HasAura(SPELL_SHAMANISTIC_RAGE, player->GetGUID()) ||
            !IsClauseActive(player, ENCHANT_STORMBORN, CLAUSE_CONE))
            return;

        // The cone is the caster's (TARGET_UNIT_CONE_ENEMY_104 in front of the shaman); the struck target may have
        // died to the strikes, so it is not the cast's target.
        player->CastSpell(player, SPELL_RAGING_GALE, true);
    }

    void OnRageApplied(Player* player, Aura const* rage)
    {
        if (!player || !rage || !player->IsAlive() || !IsClauseActive(player, ENCHANT_STORMBORN, CLAUSE_HASTE))
            return;

        // Put up fresh, so a recast never stacks on an old one.
        player->RemoveAurasDueToSpell(SPELL_STORMBORN_HASTE);
        if (Aura* buff = player->AddAura(SPELL_STORMBORN_HASTE, player))
        {
            if (rage->GetDuration() > 0)
            {
                buff->SetMaxDuration(rage->GetDuration());
                buff->SetDuration(rage->GetDuration());
            }
        }
    }

    void OnRageRemoved(Player* player)
    {
        if (player)
            player->RemoveAurasDueToSpell(SPELL_STORMBORN_HASTE);
    }

    void OnLightningShieldHit(Player* player)
    {
        if (!player || !player->IsAlive() || !IsClauseActive(player, ENCHANT_STORMBORN, CLAUSE_SHIELD_CUT))
            return;

        uint32 const now = Now();
        ShieldCutData* data = player->CustomData.GetDefault<ShieldCutData>(SHIELD_CUT_KEY);
        if (!ShieldCutReady(data->cutBefore, data->lastCutMs, now) ||
            !player->GetSpellHistory()->HasCooldown(SPELL_SHAMANISTIC_RAGE))
            return;

        data->cutBefore = true;
        data->lastCutMs = now;
        CutRage(player, SHIELD_CUT_MS);
    }

    void OnMaelstromCast(Player* player, uint8 stacks)
    {
        if (!player || !MaelstromCastCuts(stacks) || !IsClauseActive(player, ENCHANT_STORMBORN, CLAUSE_MAELSTROM_CUT))
            return;

        CutRage(player, MAELSTROM_CUT_MS);
    }

    uint8 MaelstromStacks(Player const* player)
    {
        Aura const* maelstrom = player ? player->GetAura(SPELL_MAELSTROM_WEAPON_BUFF, player->GetGUID()) : nullptr;
        return maelstrom ? maelstrom->GetStackAmount() : 0;
    }

    uint8 MaelstromStacksForDamage(Player const* player)
    {
        if (!IsClauseActive(player, ENCHANT_STORMBORN, CLAUSE_MAELSTROM_DAMAGE))
            return 0;

        return MaelstromStacks(player);
    }
}

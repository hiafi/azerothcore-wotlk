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

// Custom: classless enchants W2, Verdant Convergence: the player side (EnchantVerdantConvergence.h). The state is in
// the player's CustomData, used on its map thread only.

#include "EnchantVerdantConvergence.h"
#include "CooldownMechanics.h"
#include "DataMap.h"
#include "EnchantFrozenChaos.h"
#include "GameTime.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <optional>
#include <string>

namespace MysticEnchants::VerdantConvergence
{
    static std::string const STATE_KEY = "MysticEnchants.VerdantConvergence";

    struct State : public DataMap::Base
    {
        // Sunburst's cooldown set aside while Dawn is up (Frozen Chaos's rule: it runs on meanwhile).
        FrozenChaos::HeldCooldown Held;
        // The end of the cooldown Sunburst's last cast started: only that entry is set aside, never a lockout.
        std::optional<SpellHistory::Clock::time_point> OwnEnd;
    };

    // The server's cooldown of Sunburst as it is now, sent to the client.
    static void SendCooldown(Player* player)
    {
        SpellHistory* history = player->GetSpellHistory();
        if (history->GetRemainingCooldown(SPELL_SUNBURST))
            history->ResendCooldown(SPELL_SUNBURST);
        else
            player->SendClearCooldown(SPELL_SUNBURST, player);
    }

    // As Frozen Chaos: the client drops its global cooldown sweep with the cooldown record of the spell that started
    // it, so the packet waits for the end of the global cooldown, at least one update. The event dies with the player.
    static void SendCooldownAfterGlobal(Player* player, Milliseconds delay = 1ms)
    {
        player->m_Events.AddEventAtOffset([player]()
        {
            uint32 const global = player->GetSpellHistory()->GetRemainingGlobalCooldown(
                sSpellMgr->AssertSpellInfo(SPELL_SUNBURST));
            if (global)
                SendCooldownAfterGlobal(player, Milliseconds(global));
            else
                SendCooldown(player);
        }, delay);
    }

    void GrantDawn(Player* player, uint8 count)
    {
        if (!count)
            return;

        // Never a recast of a Dawn that is up: its charges are set in place.
        if (Aura* dawn = player->GetAura(SPELL_DAWN))
        {
            dawn->SetCharges(DawnChargesAfter(dawn->GetCharges(), count));
            dawn->RefreshDuration();
            return;
        }

        player->CastSpell(player, SPELL_DAWN, true);
        if (Aura* dawn = player->GetAura(SPELL_DAWN))
            dawn->SetCharges(DawnChargesAfter(0, count));
    }

    void HoldCooldown(Player* player)
    {
        State* state = player->CustomData.Get<State>(STATE_KEY);
        if (!state || !state->OwnEnd)
            return;

        SpellHistory::CooldownStorageType const& cooldowns = player->GetSpellHistory()->GetSpellCooldowns();
        auto const itr = cooldowns.find(SPELL_SUNBURST);
        if (itr == cooldowns.end() || itr->second.CooldownEnd <= GameTime::GetSystemTime() ||
            itr->second.CooldownEnd != *state->OwnEnd)
            return;

        state->Held.Hold(itr->second.CooldownEnd);
        CooldownMechanics::ResetSpellCooldown(player, SPELL_SUNBURST);
    }

    void RestoreCooldown(Player* player)
    {
        State* state = player->CustomData.Get<State>(STATE_KEY);
        std::optional<FrozenChaos::HeldCooldown::TimePoint> const end =
            state ? state->Held.Release(GameTime::GetSystemTime()) : std::nullopt;
        if (!end)
            return;

        SpellHistory* history = player->GetSpellHistory();
        // A lockout may have put a longer entry there meanwhile.
        auto const itr = history->GetSpellCooldowns().find(SPELL_SUNBURST);
        if (itr != history->GetSpellCooldowns().end() && itr->second.CooldownEnd >= *end)
            return;

        history->AddCooldown(SPELL_SUNBURST, 0, *end, 0, *end);
        state->OwnEnd = *end;
        SendCooldownAfterGlobal(player);
    }

    void OnSunburstCast(Player* player)
    {
        SpellHistory::CooldownStorageType const& cooldowns = player->GetSpellHistory()->GetSpellCooldowns();
        auto const itr = cooldowns.find(SPELL_SUNBURST);
        if (itr != cooldowns.end() && itr->second.CooldownEnd > GameTime::GetSystemTime())
        {
            player->CustomData.GetDefault<State>(STATE_KEY)->OwnEnd = itr->second.CooldownEnd;
            return;
        }

        // A Dawn cast: the server started no cooldown, the client may have.
        SendCooldownAfterGlobal(player);
    }
}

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

// Custom: classless enchants P1, Frozen Chaos: the player side and the hook functions called from other files
// (EnchantFrozenChaos.h). The state is in the player's CustomData, used on its map thread only.

#include "EnchantFrozenChaos.h"
#include "CooldownMechanics.h"
#include "DataMap.h"
#include "GameTime.h"
#include "Player.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <string>

namespace MysticEnchants::FrozenChaos
{
    static std::string const STATE_KEY = "custom.enchant.frozen_chaos";

    struct State : public DataMap::Base
    {
        HeldCooldown Held;
    };

    static State* FindState(Player* player)
    {
        return player->CustomData.Get<State>(STATE_KEY);
    }

    // The server's cooldown of Chaos Bolt as it is now, sent to the client.
    static void SendCooldown(Player* player)
    {
        SpellHistory* history = player->GetSpellHistory();
        if (history->GetRemainingCooldown(SPELL_CHAOS_BOLT))
            history->ResendCooldown(SPELL_CHAOS_BOLT);
        else
            player->SendClearCooldown(SPELL_CHAOS_BOLT, player);
    }

    // The client drops its global cooldown sweep with the cooldown record of the spell that started it, so after a
    // Chaos Bolt the packet waits for the end of the global cooldown. Always at least one update later: an instant cast
    // starts its global cooldown after AfterCast.
    static void SendCooldownAfterGlobal(Player* player, Milliseconds delay = 1ms)
    {
        player->m_Events.AddEventAtOffset([player]()
        {
            uint32 const global = player->GetSpellHistory()->GetRemainingGlobalCooldown(
                sSpellMgr->AssertSpellInfo(SPELL_CHAOS_BOLT));
            if (global)
                SendCooldownAfterGlobal(player, Milliseconds(global));
            else
                SendCooldown(player);
        }, delay);
    }

    static bool IsCastingChaosBolt(Player const* player)
    {
        Spell const* spell = player->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        return spell && spell->GetSpellInfo()->Id == SPELL_CHAOS_BOLT && spell->getState() == SPELL_STATE_PREPARING;
    }

    // Puts a held cooldown back on the server only.
    static bool PutBack(Player* player)
    {
        State* state = FindState(player);
        std::optional<HeldCooldown::TimePoint> const end =
            state ? state->Held.Release(GameTime::GetSystemTime()) : std::nullopt;
        if (!end)
            return false;

        SpellHistory* history = player->GetSpellHistory();
        // An interrupt's lockout may have put a longer entry there meanwhile.
        auto const itr = history->GetSpellCooldowns().find(SPELL_CHAOS_BOLT);
        if (itr != history->GetSpellCooldowns().end() && itr->second.CooldownEnd >= *end)
            return false;

        history->AddCooldown(SPELL_CHAOS_BOLT, 0, *end, sSpellMgr->AssertSpellInfo(SPELL_CHAOS_BOLT)->GetCategory(),
            *end);
        return true;
    }

    bool HasCharge(Player const* player)
    {
        return player->HasAura(SPELL_FROZEN_CHAOS_CHARGE);
    }

    void OnFirstCharge(Player* player)
    {
        SpellHistory::CooldownStorageType const& cooldowns = player->GetSpellHistory()->GetSpellCooldowns();
        auto const itr = cooldowns.find(SPELL_CHAOS_BOLT);
        // An entry without a category is an interrupt's lockout, not the spell's cooldown: a charge does not lift it.
        if (itr == cooldowns.end() || !itr->second.CategoryId || itr->second.CooldownEnd <= GameTime::GetSystemTime())
            return;

        player->CustomData.GetDefault<State>(STATE_KEY)->Held.Hold(itr->second.CooldownEnd);
        CooldownMechanics::ResetSpellCooldown(player, SPELL_CHAOS_BOLT);
    }

    void OnChargesGone(Player* player)
    {
        State const* state = FindState(player);
        if (!state || !state->Held.IsHeld())
            return;

        if (!IsCastingChaosBolt(player))
        {
            RestoreCooldown(player);
            return;
        }

        // The cast may end in many ways (done, moved, interrupted, a failed last check), so look again until it has.
        player->m_Events.AddEventAtOffset([player]()
        {
            if (!HasCharge(player))
                OnChargesGone(player);
        }, 100ms);
    }

    bool RestoreCooldown(Player* player)
    {
        if (!PutBack(player))
            return false;

        SendCooldown(player);
        return true;
    }

    void OnFreeBoltCast(Player* player)
    {
        player->GetSpellHistory()->ResetCooldown(SPELL_CHAOS_BOLT);

        Aura* charges = player->GetAura(SPELL_FROZEN_CHAOS_CHARGE);
        // With the last charge the held cooldown comes back here, so that OnChargesGone finds nothing left to send
        // during the global cooldown.
        if (!charges || charges->GetStackAmount() <= 1)
            PutBack(player);

        if (charges)
            charges->ModStackAmount(-1);

        SendCooldownAfterGlobal(player);
    }

    void ReduceHeldCooldown(Player* player, uint32 ms)
    {
        if (State* state = FindState(player))
            state->Held.Reduce(Milliseconds(ms));
    }
}

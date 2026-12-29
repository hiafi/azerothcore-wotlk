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

// Custom: classless enchants W7, the shared "you blocked" hook (EnchantBlockHook.h): the script of every aura
// mystic_enchants_kit.block_hook was given. Its spell_proc row lets blocks through, once per second.

#include "EnchantBlockHook.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuras.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

class spell_custom_enchant_block_hook : public AuraScript
{
    PrepareAuraScript(spell_custom_enchant_block_hook);

    // False keeps the row's cooldown free: a block while the clause is off costs nothing.
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        MysticEnchants::BlockHook::Listener const* listener = MysticEnchants::BlockHook::Find(GetId());
        Player const* blocker = GetTarget()->ToPlayer();
        Unit const* attacker = eventInfo.GetActor();
        return listener && blocker && attacker && attacker != blocker && attacker->IsAlive() &&
            eventInfo.GetDamageInfo() && listener->isActive(blocker);
    }

    void HandleProc(ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        MysticEnchants::BlockHook::Blocked blocked;
        blocked.blocker = GetTarget()->ToPlayer();
        blocked.attacker = eventInfo.GetActor();
        blocked.amount = damage->GetBlock();
        blocked.full = (eventInfo.GetHitMask() & PROC_HIT_FULL_BLOCK) != 0;
        blocked.spell = eventInfo.GetSpellInfo();
        MysticEnchants::BlockHook::Find(GetId())->onBlock(blocked);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_enchant_block_hook::CheckProc);
        OnProc += AuraProcFn(spell_custom_enchant_block_hook::HandleProc);
    }
};

void AddSC_custom_enchant_block_hook()
{
    RegisterSpellScript(spell_custom_enchant_block_hook);
}

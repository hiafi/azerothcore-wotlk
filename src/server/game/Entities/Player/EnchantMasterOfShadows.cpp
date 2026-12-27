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

// Custom: classless enchants W4, Master of Shadows: the hook functions called from other files
// (EnchantMasterOfShadows.h).

#include "EnchantMasterOfShadows.h"
#include "MysticEnchants.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellDefines.h"

namespace MysticEnchants::MasterOfShadows
{
    int32 SinisterStrikePct(Player* player)
    {
        // Only the permanent modifiers: the last argument makes ApplySpellMod skip a modifier whose aura uses charges
        // (Cold Blood), which Shadow Strike would otherwise read on every trigger without spending it.
        float modified = float(NO_MODIFIER_PCT);
        player->ApplySpellMod(SPELL_SINISTER_STRIKE, SPELLMOD_DAMAGE, modified, nullptr, true);
        return ModifierPct(modified);
    }

    void CastShadowStrike(Player* player, Unit* target, bool crit, int32 pct)
    {
        if (!player || !target || target == player || !target->IsAlive())
            return;

        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT1, pct);
        values.AddSpellMod(SPELLVALUE_BASE_POINT2, crit ? 1 : 0);
        player->CastCustomSpell(SPELL_SHADOW_STRIKE, values, target, TRIGGERED_FULL_MASK);
    }

    // Five Apprentice stacks, from a finisher that is not triggered: the stacks go and Master of Shadows comes fresh
    // (the old one removed first, so its full duration again).
    static void TrySpend(Player* player, bool triggered)
    {
        Aura* stacks = player->GetAura(SPELL_APPRENTICE_OF_SHADOWS);
        if (!stacks || !Spends(stacks->GetStackAmount(), triggered) ||
            !IsClauseActive(player, ENCHANT_MASTER_OF_SHADOWS, CLAUSE_MASTER))
            return;

        stacks->Remove();
        player->RemoveAurasDueToSpell(SPELL_MASTER_OF_SHADOWS_BUFF);
        player->CastSpell(player, SPELL_MASTER_OF_SHADOWS_BUFF, TRIGGERED_FULL_MASK);
    }

    void OnStrikeHit(Player* player, Unit* target, Role role, bool crit, bool triggered)
    {
        if (!player || !target || target == player || role == Role::NONE)
            return;

        if (IsClauseActive(player, ENCHANT_MASTER_OF_SHADOWS, CLAUSE_SHADOW_STRIKE))
            CastShadowStrike(player, target, crit, SinisterStrikePct(player));

        if (GainsApprentice(role, crit))
        {
            if (IsClauseActive(player, ENCHANT_MASTER_OF_SHADOWS, CLAUSE_MASTER))
                player->CastSpell(player, SPELL_APPRENTICE_OF_SHADOWS, TRIGGERED_FULL_MASK);
        }
        else if (role == Role::EVISCERATE)
            TrySpend(player, triggered);
    }

    void OnRuptureHit(Player* player, bool triggered)
    {
        if (player)
            TrySpend(player, triggered);
    }

    void OnBleedApplied(Player* player, Unit* target)
    {
        if (!player || !target || target == player ||
            !IsClauseActive(player, ENCHANT_MASTER_OF_SHADOWS, CLAUSE_SHADOW_STRIKE))
            return;

        // Read now, inside the Garrote or Rupture cast; cast at the player's next update, outside the aura's apply
        // handler (a Shadow Strike that kills would remove that aura in the middle of its own application). The event
        // lives on the player's own m_Events, so it dies with the player and never outlives the pointer.
        int32 const pct = SinisterStrikePct(player);
        ObjectGuid const targetGuid = target->GetGUID();
        player->m_Events.AddEventAtOffset([player, targetGuid, pct]()
        {
            if (!player->IsAlive() || !IsClauseActive(player, ENCHANT_MASTER_OF_SHADOWS, CLAUSE_SHADOW_STRIKE))
                return;

            Unit* victim = ObjectAccessor::GetUnit(*player, targetGuid);
            if (victim && victim->IsInWorld() && victim->IsInMap(player) && player->IsValidAttackTarget(victim))
                CastShadowStrike(player, victim, false, pct);
        }, Milliseconds(0));
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_APPRENTICE_OF_SHADOWS);
        unit->RemoveAurasDueToSpell(SPELL_MASTER_OF_SHADOWS_BUFF);
    }
}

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

// Custom: classless enchants W5, Flashpoint Operative: the hook functions called from other files
// (EnchantFlashpointOperative.h).

#include "EnchantFlashpointOperative.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellDefines.h"

namespace MysticEnchants::FlashpointOperative
{
    void OnTriggerCast(Player* player, Unit* target, uint32 original, bool triggered)
    {
        if (!player || !target || target == player || !FiresBurstShot(original, triggered) || !target->IsAlive() ||
            !player->IsValidAttackTarget(target) ||
            !IsClauseActive(player, ENCHANT_FLASHPOINT_OPERATIVE, CLAUSE_BURST_SHOT))
            return;

        player->CastSpell(target, SPELL_BURST_SHOT, TRIGGERED_FULL_MASK);
    }

    void OnBurstShotHit(Player* player)
    {
        if (player && player->IsAlive() && IsClauseActive(player, ENCHANT_FLASHPOINT_OPERATIVE, CLAUSE_POWDER_BURN))
            player->CastSpell(player, SPELL_POWDER_BURN, TRIGGERED_FULL_MASK);
    }

    uint8 OnPyroblastCast(Player* player, uint32 original, bool triggered)
    {
        if (!player)
            return 0;

        Aura* stacks = player->GetAura(SPELL_POWDER_BURN);
        uint8 const count = stacks ? stacks->GetStackAmount() : 0;
        if (!SpendsPowderBurn(original, triggered, count) ||
            !IsClauseActive(player, ENCHANT_FLASHPOINT_OPERATIVE, CLAUSE_POWDER_BURN))
            return 0;

        // Spent at the cast: a stack gained while this Pyroblast flies is for the next one, and a second Pyroblast
        // cannot spend these again. The buff comes fresh: the old halves go first (the hunter half's removal takes the
        // mage half), so a recast while it is up gives the full duration and never removes the new one.
        stacks->Remove();
        player->RemoveAurasDueToSpell(SPELL_FLASHPOINT_HUNTER);
        player->RemoveAurasDueToSpell(SPELL_FLASHPOINT_MAGE);
        player->CastSpell(player, SPELL_FLASHPOINT_HUNTER, TRIGGERED_FULL_MASK);
        player->CastSpell(player, SPELL_FLASHPOINT_MAGE, TRIGGERED_FULL_MASK);
        return count;
    }

    void OnBuffRemoved(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_FLASHPOINT_MAGE);
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_POWDER_BURN);
        unit->RemoveAurasDueToSpell(SPELL_FLASHPOINT_HUNTER);
        unit->RemoveAurasDueToSpell(SPELL_FLASHPOINT_MAGE);
    }
}

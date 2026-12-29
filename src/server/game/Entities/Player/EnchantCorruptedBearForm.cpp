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

// Custom: classless enchants W7, Corrupted Bear Form: the hook functions called from other files
// (EnchantCorruptedBearForm.h).

#include "EnchantCorruptedBearForm.h"
#include "EnchantBearGate.h"
#include "EnchantStrikeHit.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "SpellDefines.h"

namespace MysticEnchants::CorruptedBearForm
{
    bool IsStrikeActive(Player const* player)
    {
        return IsClauseActive(player, ENCHANT_CORRUPTED_BEAR_FORM, CLAUSE_STRIKE);
    }

    bool StrikesNow(Unit const* unit)
    {
        return BearGate::InTankBear(unit) && IsClauseActive(unit, ENCHANT_CORRUPTED_BEAR_FORM, CLAUSE_STRIKE);
    }

    void OnSwing(Player* player, Unit* target, bool crit)
    {
        if (StrikesNow(player))
            StrikeHit::Cast(player, target, SPELL_CORRUPTED_STRIKE, crit);
    }

    void OnAbilityHit(Player* player, Spell* ability, Unit* target, bool landed)
    {
        if (!player || !target || target == player || !landed || !BearGate::InTankBear(player))
            return;

        if (StrikesNow(player))
            StrikeHit::CastFromStrike(player, ability, target, landed, SPELL_CORRUPTED_STRIKE);

        // The Corrupted Strike may have killed it.
        if (!target->IsAlive() || !IsClauseActive(player, ENCHANT_CORRUPTED_BEAR_FORM, CLAUSE_CORRUPTION) ||
            !Rogue::RollProcChance(player, CORRUPTION_CHANCE_PCT))
            return;

        // The player's real Corruption, so its talents, its script and Nightfall see it. The triggered cast skips the
        // form check and the mana cost. A new roll on a target that has it refreshes it and keeps the tick timer:
        // rolls the player does not choose must not push the ticks back.
        player->CastSpell(target, SPELL_CORRUPTION,
            TriggerCastFlags(TRIGGERED_FULL_MASK | TRIGGERED_NO_PERIODIC_RESET));
    }
}

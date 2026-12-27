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

// Custom: classless enchants W4, Fury of the Titans: the hook functions called from other files
// (EnchantFuryOfTheTitans.h).

#include "EnchantFuryOfTheTitans.h"
#include "EnchantWarriorPoints.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WarriorMechanics.h"

namespace MysticEnchants::FuryOfTheTitans
{
    namespace
    {
        // The unit the spent stack's point lands on: the cast's own enemy target, else the player's melee victim
        // (Whirlwind, Thunder Clap). None: no point.
        Unit* PointTarget(Player* player, Spell const* spell)
        {
            Unit* target = spell->m_targets.GetUnitTarget();
            if (target && target != player && target->IsAlive())
                return target;

            return player->GetVictim();
        }
    }

    void OnWarriorCast(Player* player, Spell const* spell)
    {
        if (!player || !spell)
            return;

        // Every warrior-family cast in the world gets here: a player with neither aura stops at two lookups.
        bool const hasMomentum = player->HasAura(SPELL_TITANIC_MOMENTUM);
        if (!hasMomentum && !player->HasAura(SPELL_TITANIC_MOMENTUM_PRESS))
            return;

        // Only another direct ability ends the press (Titanic Strike included: it never deals the 15%), so a shout,
        // a stance or Recklessness pressed during Rampage's strikes leaves them their 15%.
        SpellInfo const* spellInfo = spell->GetSpellInfo();
        bool const triggered = spell->IsTriggered();
        if (!EndsPress(spellInfo->SpellFamilyName, triggered, Warrior::IsStrikeCast(spellInfo)))
            return;

        player->RemoveAurasDueToSpell(SPELL_TITANIC_MOMENTUM_PRESS);

        if (!hasMomentum || !SpendsStack(spellInfo->SpellFamilyName, triggered, true, spellInfo->Id))
            return;

        Aura* momentum = player->GetAura(SPELL_TITANIC_MOMENTUM);
        if (!momentum)
            return;

        if (!IsClauseActive(player, ENCHANT_FURY_OF_THE_TITANS, CLAUSE_TITANIC_STRIKE))
        {
            player->RemoveAura(momentum);
            return;
        }

        // One stack per ability (the last removes the buff): 1 point and the press's 15%. On a Heroic Strike, Mortal
        // Strike or Slam this is the cast's only point: its hit sees the press and skips the builder point.
        momentum->ModStackAmount(-1);
        WarriorPoints::AwardPoints(player, PointTarget(player, spell), 1);

        if (Aura* press = player->AddAura(SPELL_TITANIC_MOMENTUM_PRESS, player))
            if (AuraEffect* effect = press->GetEffect(EFFECT_0))
                effect->SetAmount(int32(spellInfo->Id));
    }

    void ModifyPressHit(Unit* attacker, int32& damage, SpellInfo const* spellInfo)
    {
        // Every spell hit in the world: the family first, then the player and the press.
        if (damage <= 0 || !attacker || !spellInfo || spellInfo->SpellFamilyName != SPELLFAMILY_WARRIOR)
            return;

        Player* player = attacker->ToPlayer();
        if (!player)
            return;

        AuraEffect const* press = player->GetAuraEffect(SPELL_TITANIC_MOMENTUM_PRESS, EFFECT_0);
        if (!press)
            return;

        SpellInfo const* pressInfo = sSpellMgr->GetSpellInfo(uint32(press->GetAmount()));
        if (!pressInfo || !IsPressHit(spellInfo->SpellFamilyName, spellInfo->Id, spellInfo->SpellFamilyFlags[0],
                spellInfo->SpellFamilyFlags[1], spellInfo->SpellFamilyFlags[2], pressInfo->Id,
                pressInfo->SpellFamilyFlags[0], pressInfo->SpellFamilyFlags[1], pressInfo->SpellFamilyFlags[2]))
            return;

        if (!IsClauseActive(player, ENCHANT_FURY_OF_THE_TITANS, CLAUSE_TITANIC_STRIKE))
            return;

        damage = MomentumAmount(damage);
    }

    bool StackPaidHit(Player* player, uint32 hitId)
    {
        if (!player)
            return false;

        AuraEffect const* press = player->GetAuraEffect(SPELL_TITANIC_MOMENTUM_PRESS, EFFECT_0);
        return press && IsStackPaidHit(uint32(press->GetAmount()), hitId);
    }

    void GrantMomentum(Player* player)
    {
        if (!player)
            return;

        // Removed first: a fresh buff at 3, never a refresh that a spend in the same press could take.
        player->RemoveAurasDueToSpell(SPELL_TITANIC_MOMENTUM);
        if (Aura* momentum = player->AddAura(SPELL_TITANIC_MOMENTUM, player))
            momentum->ModStackAmount(int32(MOMENTUM_STACKS) - 1);
    }

    void OnEnchantRemoved(Unit* player)
    {
        if (!player)
            return;

        player->RemoveAurasDueToSpell(SPELL_TITANIC_MOMENTUM);
        player->RemoveAurasDueToSpell(SPELL_TITANIC_MOMENTUM_PRESS);
    }
}

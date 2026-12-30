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

// Custom: classless enchants W10, Champion of Justice: the hook functions called from other files
// (EnchantChampionOfJustice.h).

#include "EnchantChampionOfJustice.h"
#include "EnchantAllyHeal.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellDefines.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace MysticEnchants::ChampionOfJustice
{
    static Aura* FindBond(Unit* player)
    {
        // LIMIT_N: at most one, in the caster's list wherever its ally is, the player itself included.
        for (Aura* aura : player->GetSingleCastAuras())
            if (aura->GetId() == SPELL_CRUSADERS_BOND)
                return aura;

        return nullptr;
    }

    void OnCrusaderStrikeHit(Player* player, uint32 spellId, bool triggered)
    {
        if (player && player->IsAlive() && GrantsJustice(spellId, triggered) &&
            IsClauseActive(player, ENCHANT_CHAMPION_OF_JUSTICE, CLAUSE_CRUSADERS_JUSTICE))
            player->CastSpell(player, SPELL_JUSTICE, true);
    }

    void SpendJustice(Player* player)
    {
        if (Aura* charges = player ? player->GetAura(SPELL_JUSTICE) : nullptr)
            charges->ModStackAmount(-1);
    }

    StrikeRefusal CheckStrike(Player* player, Unit* target)
    {
        SpellInfo const* strike = sSpellMgr->GetSpellInfo(SPELL_CRUSADERS_JUSTICE_STRIKE);
        if (!player || !target || !strike)
            return StrikeRefusal::BadTarget;

        return CheckStrike(player->IsValidAttackTarget(target), player->IsWithinMeleeRange(target),
            player->isInFront(target) || player->IsWithinBoundaryRadius(target),
            player->HasItemFitToSpellRequirements(strike));
    }

    void Strike(Player* player, Unit* target, int32 manaCost)
    {
        if (!player || !target)
            return;

        // As the client does for Crusader Strike; it cannot for a button that also takes allies.
        player->Attack(target, true);
        player->CastCustomSpell(SPELL_CRUSADERS_JUSTICE_STRIKE, SPELLVALUE_BASE_POINT2, manaCost, target,
            TRIGGERED_FULL_MASK);
    }

    void HealAndBond(Player* player, Unit* ally)
    {
        if (!player || !ally)
            return;

        player->CastSpell(ally, SPELL_CRUSADERS_JUSTICE_HEAL, TRIGGERED_FULL_MASK);
        player->CastSpell(ally, SPELL_CRUSADERS_BOND, TRIGGERED_FULL_MASK);
    }

    void OnStrikeLanded(Player* player, uint32 damage, int32 manaCost)
    {
        if (!player || !player->IsAlive())
            return;

        if (manaCost > 0)
        {
            // Not EnergizeBySpell: it makes threat.
            player->ModifyPower(POWER_MANA, manaCost, false);
            player->SendEnergizeSpellLog(player, SPELL_CRUSADERS_JUSTICE, manaCost, POWER_MANA);
        }

        Aura const* bond = FindBond(player);
        Unit* ally = bond ? bond->GetUnitOwner() : nullptr;
        if (ally && AllyHeal::NeedsHealing(ally->GetHealth(), ally->GetMaxHealth()) &&
            player->IsWithinDistInMap(ally, BOND_HEAL_RANGE) &&
            AllyHeal::CanHeal(player, ally, SPELL_CRUSADERS_BOND_HEAL))
            AllyHeal::Heal(player, ally, SPELL_CRUSADERS_BOND_HEAL, BondHeal(damage));
    }

    void OnDivineStormHit(Player* player)
    {
        SpellInfo const* amount = sSpellMgr->GetSpellInfo(SPELL_DIVINE_JUSTICE_AMOUNT);
        if (!player || !amount || !IsClauseActive(player, ENCHANT_CHAMPION_OF_JUSTICE, CLAUSE_DIVINE_JUSTICE))
            return;

        for (Unit* ally : AllyHeal::Pick(player, player, DIVINE_JUSTICE_RANGE, DIVINE_JUSTICE_ALLIES,
            SPELL_DIVINE_JUSTICE))
        {
            int32 const base = amount->Effects[EFFECT_0].CalcValue(player);
            uint32 const perTick = player->SpellHealingBonusDone(ally, amount, uint32(base > 0 ? base : 0), HEAL,
                EFFECT_0);
            AllyHeal::HealOverTime(player, ally, SPELL_DIVINE_JUSTICE, DivineJusticeTotal(int32(perTick)),
                AllyHeal::HotMode::Replace);
        }
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_JUSTICE);
        if (Aura* bond = FindBond(unit))
            bond->Remove();
    }
}

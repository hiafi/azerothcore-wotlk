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

// Custom: classless enchants W6, White Walker: the hook functions called from other files (EnchantWhiteWalker.h).

#include "EnchantWhiteWalker.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "SharedDefines.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

namespace MysticEnchants::WhiteWalker
{
    namespace
    {
        // The unit launching an Ice Lance on this thread (a map's update thread): set only around the synchronous
        // CastSpell, so nothing else ever reads it as set.
        thread_local Unit const* t_launching = nullptr;

        struct LaunchScope
        {
            explicit LaunchScope(Unit const* unit) : _previous(t_launching) { t_launching = unit; }
            ~LaunchScope() { t_launching = _previous; }
            LaunchScope(LaunchScope const&) = delete;
            LaunchScope& operator=(LaunchScope const&) = delete;

        private:
            Unit const* _previous;
        };
    }

    SpellCastResult CheckSliceAndIce(Unit const* caster)
    {
        Player const* player = caster ? caster->ToPlayer() : nullptr;
        if (!player || !IsClauseActive(player, ENCHANT_WHITE_WALKER, CLAUSE_SLICE))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        Item const* mainHand = player->GetWeaponForAttack(BASE_ATTACK, true);
        bool const twoHanded = mainHand && mainHand->GetTemplate()->InventoryType == INVTYPE_2HWEAPON;
        bool const offHand = player->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND) != nullptr;
        return HoldsOneTwoHander(twoHanded, offHand) ? SPELL_CAST_OK : SPELL_FAILED_EQUIPPED_ITEM_CLASS;
    }

    void OnStrikeHit(Player* player, Unit* target, uint32 spellId, bool crit, bool triggered, uint8 points)
    {
        if (!player || !target || target == player || !player->HasAura(SPELL_SLICE_AND_ICE))
            return;

        StrikeResult const result = OnStrike(OriginalOf(spellId), crit, triggered, points, true,
            IsClauseActive(player, ENCHANT_WHITE_WALKER, CLAUSE_LANCE),
            IsClauseActive(player, ENCHANT_WHITE_WALKER, CLAUSE_FINGERS));

        if (result.launchesLance && target->IsAlive() && target->IsInWorld())
        {
            LaunchScope const scope(player);
            player->CastSpell(target, SPELL_ICE_LANCE, true);
        }

        if (result.fingersChancePct > 0.0f && Rogue::RollProcChance(player, result.fingersChancePct))
            player->CastSpell(player, SPELL_FINGERS_OF_FROST, true);
    }

    bool IsLaunchingIceLance(Unit const* unit)
    {
        return unit && t_launching == unit;
    }

    Unit const* EnterLaunchedHit(Unit const* unit)
    {
        Unit const* previous = t_launching;
        t_launching = unit;
        return previous;
    }

    void LeaveLaunchedHit(Unit const* previous)
    {
        t_launching = previous;
    }

    uint32 SliceAndDiceIdFor(Unit const* rogue)
    {
        return SliceAndDiceIdFor(rogue && rogue->HasAura(SPELL_SLICE_AND_ICE, rogue->GetGUID()));
    }

    void Clear(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_SLICE_AND_ICE, unit->GetGUID());
    }
}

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

// Custom: classless enchants W6, Lava Sweep: the hook functions called from other files (EnchantLavaSweep.h).

#include "EnchantLavaSweep.h"
#include "CooldownMechanics.h"
#include "EnchantAmpLavaLash.h"
#include "Item.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "WorldPacket.h"

namespace MysticEnchants::LavaSweep
{
    bool IsActive(Unit const* caster)
    {
        return caster && IsClauseActive(caster, ENCHANT_LAVA_SWEEP, CLAUSE);
    }

    uint32 SharedSibling(Player const* player, uint32 spellId)
    {
        uint32 const sibling = SiblingOf(spellId);
        return sibling && IsActive(player) && player->HasSpell(sibling) ? sibling : 0;
    }

    bool HasOneHander(Player const* player)
    {
        Item const* weapon = player ? player->GetWeaponForAttack(BASE_ATTACK, true) : nullptr;
        return weapon && weapon->GetTemplate()->InventoryType != INVTYPE_2HWEAPON;
    }

    void MirrorCooldown(Player* player, uint32 sibling, int32 cooldownMs)
    {
        SpellInfo const* siblingInfo = sibling ? sSpellMgr->GetSpellInfo(sibling) : nullptr;
        if (!siblingInfo || !MirrorsCooldown(player->GetSpellHistory()->GetRemainingCooldown(siblingInfo), cooldownMs))
            return;

        player->GetSpellHistory()->AddCooldown(sibling, 0, Milliseconds(cooldownMs));
        WorldPacket data;
        player->BuildCooldownPacket(data, SPELL_COOLDOWN_FLAG_NONE, sibling, uint32(cooldownMs));
        player->SendDirectMessage(&data);
    }

    void OnCooldownStarted(Player* player, SpellInfo const* spellInfo, uint32 itemId, int32 cooldownMs)
    {
        if (!player || !spellInfo || itemId)
            return;

        MirrorCooldown(player, SharedSibling(player, spellInfo->Id), cooldownMs);
    }

    void OnLavaLashReset(Player* player)
    {
        if (SharedSibling(player, SPELL_LAVA_LASH))
            CooldownMechanics::ResetSpellCooldown(player, SPELL_LAVA_SWEEP);
    }

    void OnLashCooldownCut(Player* player, SpellInfo const* castSpell, uint32 cutMs)
    {
        if (uint32 const sibling = castSpell ? SharedSibling(player, castSpell->Id) : 0)
            AmpLavaLash::CutCooldownPastGcd(player, castSpell, sibling, cutMs, ENCHANT_AMP_LAVA_LASH,
                AmpLavaLash::CLAUSE);
    }
}

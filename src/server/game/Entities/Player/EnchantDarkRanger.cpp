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

// Custom: classless enchants W5, Dark Ranger: the hook functions called from other files (EnchantDarkRanger.h).

#include "EnchantDarkRanger.h"
#include "Item.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"

namespace MysticEnchants::DarkRanger
{
    SpellCastResult CheckTaughtCast(Unit* caster, SpellInfo const* spellInfo)
    {
        Player* player = caster ? caster->ToPlayer() : nullptr;
        uint8 const clause = spellInfo ? ClauseOfTaught(spellInfo->Id) : 0;
        if (!player || !clause || !IsClauseActive(player, ENCHANT_DARK_RANGER, clause))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        Item const* weapon = player->GetWeaponForAttack(RANGED_ATTACK, true);
        if (!weapon || !weapon->IsFitToSpellRequirements(spellInfo))
            return SPELL_FAILED_EQUIPPED_ITEM_CLASS;

        if (clause == CLAUSE_ARTILLERY)
        {
            Aura const* shells = player->GetAura(SPELL_SHADOW_SHELLS);
            if (!CanLaunch(shells ? shells->GetStackAmount() : 0))
                return SPELL_FAILED_CASTER_AURASTATE;
        }

        return SPELL_CAST_OK;
    }

    void OnSpellCast(Player* player, Spell const* spell)
    {
        if (!player || !spell)
            return;

        SpellInfo const* spellInfo = spell->GetSpellInfo();
        bool const hunterShot = IsHunterShot(spellInfo->SpellFamilyName, spellInfo->SpellFamilyFlags[0],
            spellInfo->SpellFamilyFlags[1], spellInfo->SpellFamilyFlags[2]);
        uint32 const original = OriginalOf(spellInfo->GetFirstRankSpell()->Id);
        if (!GrantsShell(hunterShot, spellInfo->Id, original, spell->IsTriggered()) ||
            !IsClauseActive(player, ENCHANT_DARK_RANGER, CLAUSE_ARTILLERY))
            return;

        player->CastSpell(player, SPELL_SHADOW_SHELLS, TRIGGERED_FULL_MASK);
    }

    void OnArtilleryCast(Unit* caster)
    {
        if (!caster)
            return;

        caster->RemoveAurasDueToSpell(SPELL_SHADOW_SHELLS);
        if (uint32 const mana = ManaRestore(caster->GetCreateMana()))
            caster->EnergizeBySpell(caster, SPELL_SHADOW_ARTILLERY, mana, POWER_MANA);
    }

    void Clear(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_SHADOW_SHELLS);
    }
}

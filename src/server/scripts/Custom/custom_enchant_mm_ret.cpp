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

// Custom: classless enchants W5, Marked for Judgement: the scripts (EnchantMmRet.h). Every effect is gated by
// MysticEnchants::IsClauseActive. Clause 1 (Aimed Shot's spent marks give seal stacks) is one call from
// spell_hun_aimed_shot_mm (spell_hunter_marksmanship.cpp), so it has no script here.

#include "EnchantMmRet.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"

// Clause 2: Judgement as a favored action for every Marksmanship mark. A cast hook, not an entry in the hunter's
// IsFavoredAction: that list is only read for hunter-family casts (Hunter::OnHunterSpellCast returns for family 10),
// so an entry there would never see Judgement. The body stops at one hash lookup for any other spell.
class custom_enchant_mm_ret_judgement : public PlayerScript
{
public:
    custom_enchant_mm_ret_judgement()
        : PlayerScript("custom_enchant_mm_ret_judgement", { PLAYERHOOK_ON_SPELL_CAST })
    {
    }

    void OnPlayerSpellCast(Player* player, Spell* spell, bool /*skipCheck*/) override
    {
        MysticEnchants::MmRet::OnPlayerSpellCast(player, spell);
    }
};

void AddSC_custom_enchant_mm_ret()
{
    new custom_enchant_mm_ret_judgement();
}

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

// Custom: classless enchants W6, Spell Shredder: the hook functions called from other files (EnchantSpellShredder.h).

#include "EnchantSpellShredder.h"
#include "EnchantStrikeHit.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace MysticEnchants::SpellShredder
{
    Element GrantedBy(Unit const* caster, uint32 spellId, bool triggered)
    {
        if (!caster || !caster->IsPlayer() || triggered)
            return Element::None;

        SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
        if (!spellInfo)
            return Element::None;

        Element const element = ElementOf(OriginalOf(spellInfo->GetFirstRankSpell()->Id), triggered);
        if (element == Element::None || !IsClauseActive(caster, ENCHANT_SPELL_SHREDDER, CLAUSE_SHREDDER))
            return Element::None;

        return element;
    }

    void GrantShredder(Unit* caster, Element element)
    {
        uint32 const buff = BuffOf(element);
        if (!caster || !buff)
            return;

        // Fresh: 20 sec from this cast.
        caster->RemoveAurasDueToSpell(buff);
        caster->CastSpell(caster, buff, true);
    }

    void OnMortalStrikeHit(Player* player, Unit* target, bool crit)
    {
        if (!player || !target || !IsClauseActive(player, ENCHANT_SPELL_SHREDDER, CLAUSE_SHREDDER))
            return;

        for (Element const element : ELEMENTS)
            if (player->HasAura(BuffOf(element)))
                StrikeHit::Cast(player, target, HitOf(element), crit);
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        for (Element const element : ELEMENTS)
            unit->RemoveAurasDueToSpell(BuffOf(element));
    }
}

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

// Custom: classless enchants W6, Knight of the Eclipse: the hook functions called from other files
// (EnchantKnightOfTheEclipse.h).

#include "EnchantKnightOfTheEclipse.h"
#include "GameTime.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

namespace MysticEnchants::KnightOfTheEclipse
{
    bool CanCastStrike(Unit const* caster)
    {
        return IsClauseActive(caster, ENCHANT_KNIGHT_OF_THE_ECLIPSE, CLAUSE_STRIKE);
    }

    void OnStrikeHit(Player* player)
    {
        if (!player)
            return;

        // The trigger first, so the hit that enters an Eclipse also gives its Knight (default 8).
        if (IsClauseActive(player, ENCHANT_KNIGHT_OF_THE_ECLIPSE, CLAUSE_ECLIPSE))
            if (std::optional<Eclipse::Side> side = ChooseSide(Eclipse::GetLimits(player),
                    uint32(GameTime::GetGameTimeMS().count())))
                Eclipse::TryTrigger(player, *side);

        if (!IsClauseActive(player, ENCHANT_KNIGHT_OF_THE_ECLIPSE, CLAUSE_KNIGHT))
            return;

        if (uint32 const knight = KnightDuring(player->HasAura(Eclipse::SPELL_ECLIPSE_SOLAR),
                player->HasAura(Eclipse::SPELL_ECLIPSE_LUNAR)))
            player->CastSpell(player, knight, true);
    }

    float SpendKnight(Player* player, uint32 spellId)
    {
        uint32 const knight = KnightSpentBy(OriginalOf(spellId));
        if (!player || !knight || !IsClauseActive(player, ENCHANT_KNIGHT_OF_THE_ECLIPSE, CLAUSE_KNIGHT))
            return 1.0f;

        Aura* aura = player->GetAura(knight);
        if (!aura)
            return 1.0f;

        int32 const pct = aura->GetSpellInfo()->Effects[EFFECT_0].CalcValue();
        float const factor = KnightMultiplier(aura->GetStackAmount(), pct);
        aura->Remove();
        return factor;
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_SOLAR_KNIGHT);
        unit->RemoveAurasDueToSpell(SPELL_LUNAR_KNIGHT);
    }
}

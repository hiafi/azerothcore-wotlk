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

// Custom: classless enchants W6, the shared magic hit off a melee strike: the world side (EnchantStrikeHit.h).

#include "EnchantStrikeHit.h"
#include "Player.h"
#include "Spell.h"
#include "SpellDefines.h"

namespace MysticEnchants::StrikeHit
{
    bool StrikeCrit(Spell* strike, Unit const* target)
    {
        if (!strike || !target)
            return false;

        for (TargetInfo const& info : *strike->GetUniqueTargetInfo())
            if (info.targetGUID == target->GetGUID())
                return info.crit;

        return false;
    }

    void Cast(Player* caster, Unit* target, uint32 helperSpellId, bool crit, int32 pct)
    {
        if (!caster || !target || target == caster || !target->IsAlive() || !helperSpellId)
            return;

        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT1, pct);
        values.AddSpellMod(SPELLVALUE_BASE_POINT2, crit ? 1 : 0);
        caster->CastCustomSpell(helperSpellId, values, target, TRIGGERED_FULL_MASK);
    }

    void CastFromStrike(Player* caster, Spell* strike, Unit* target, bool landed, uint32 helperSpellId, int32 pct)
    {
        if (landed)
            Cast(caster, target, helperSpellId, StrikeCrit(strike, target), pct);
    }
}

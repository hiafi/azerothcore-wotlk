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

// Custom: classless enchants W1, the one way into Hot Streak (EnchantHotStreak.h).

#include "EnchantHotStreak.h"
#include "EnchantWarden.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "Unit.h"

namespace MysticEnchants::HotStreak
{
    bool GainBlocked(Unit const* mage)
    {
        return IsClauseActive(mage, ENCHANT_WARDEN, Warden::CLAUSE_NO_HOT_STREAK);
    }

    void Advance(Unit* mage, bool crit, AuraEffect const* talent)
    {
        if (!mage)
            return;

        switch (NextStep(crit, mage->HasAura(SPELL_HEATING_UP), GainBlocked(mage)))
        {
            case Step::None:
                break;
            case Step::Reset:
                mage->RemoveAurasDueToSpell(SPELL_HEATING_UP);
                break;
            case Step::HeatUp:
                // 10 sec, so an unconverted first crit expires
                mage->CastSpell(mage, SPELL_HEATING_UP, true, nullptr, talent);
                break;
            case Step::Ignite:
                mage->RemoveAurasDueToSpell(SPELL_HEATING_UP);
                mage->CastSpell(mage, SPELL_HOT_STREAK_PROC, true, nullptr, talent);
                break;
        }
    }

    bool CountHit(Unit* caster, bool crit)
    {
        if (!caster)
            return false;

        for (uint32 rank : { SPELL_HOT_STREAK_R3, SPELL_HOT_STREAK_R2, SPELL_HOT_STREAK_R1 })
        {
            if (AuraEffect const* talent = caster->GetAuraEffect(rank, EFFECT_0))
            {
                Advance(caster, crit, talent);
                return true;
            }
        }
        return false;
    }
}

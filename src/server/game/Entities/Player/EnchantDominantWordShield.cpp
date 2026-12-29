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

// Custom: classless enchants W8, Dominant Word: Shield: the hook functions called from other files
// (EnchantDominantWordShield.h).

#include "EnchantDominantWordShield.h"
#include "EnchantAmpLavaLash.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellMgr.h"

namespace MysticEnchants::DominantWordShield
{
    // A number of the enchant's aura, 0 without it.
    static int32 Number(Unit const* caster, uint8 effect)
    {
        AuraEffect const* number = caster->GetAuraEffect(SPELL_DOMINANT_WORD_SHIELD_AURA, effect);
        return number ? number->GetAmount() : 0;
    }

    bool Applies(Unit const* caster, Unit const* target, uint32 spellId)
    {
        return IsShieldSpell(spellId) && caster && target &&
            IsClauseActive(caster, ENCHANT_DOMINANT_WORD_SHIELD, CLAUSE_SHIELD) &&
            target->HealthBelowPct(Number(caster, EFFECT_1));
    }

    int32 Absorb(Unit const* caster, Unit const* target, uint32 spellId, int32 amount)
    {
        return Applies(caster, target, spellId) ? Raised(amount, Number(caster, EFFECT_0)) : amount;
    }

    int32 RaptureMana(Unit const* caster, int32 mana)
    {
        return IsClauseActive(caster, ENCHANT_DOMINANT_WORD_SHIELD, CLAUSE_RAPTURE) ?
            Raised(mana, Number(caster, EFFECT_2)) : mana;
    }

    void CutCooldown(Player* priest)
    {
        // An instant spell starts its GCD only after AfterCast (Spell::prepare), and a cooldown sent again during the
        // GCD wipes the client's sweep (bug log CDH-GCD-FIX). So one update later, when the GCD runs, the shared cut
        // waits for its end. The event dies with the player.
        priest->m_Events.AddEventAtOffset([priest]()
        {
            AmpLavaLash::CutCooldownPastGcd(priest, sSpellMgr->GetSpellInfo(SPELL_POWER_WORD_SHIELD),
                SPELL_POWER_WORD_SHIELD, COOLDOWN_CUT_MS, ENCHANT_DOMINANT_WORD_SHIELD, CLAUSE_SHIELD);
        }, 1ms);
    }
}

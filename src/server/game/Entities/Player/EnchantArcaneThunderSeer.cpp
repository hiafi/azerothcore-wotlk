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

// Custom: classless enchants W3, Arcane Thunder Seer: the hook functions called from other files
// (EnchantArcaneThunderSeer.h).

#include "EnchantArcaneThunderSeer.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::ArcaneThunderSeer
{
    void ApplyDamageDone(Unit const* caster, SpellInfo const* spellInfo, DamageEffectType damageType,
        float& doneTotalMod)
    {
        if (damageType != SPELL_DIRECT_DAMAGE || !caster || !spellInfo || !caster->IsPlayer())
            return;

        // Only an enchant holder ever has the buff, so the common path stops at this lookup.
        Aura const* thunder = caster->GetAura(SPELL_ARCANE_THUNDER, caster->GetGUID());
        if (!thunder || thunder->IsRemoved() || !SpendsThunder(OriginalOf(spellInfo->Id)) ||
            !IsClauseActive(caster, ENCHANT_ARCANE_THUNDER_SEER, CLAUSE_THUNDER))
            return;

        doneTotalMod *= DamageMultiplier(thunder->GetStackAmount(),
            thunder->GetSpellInfo()->Effects[EFFECT_0].CalcValue());
    }

    int32 ChannelKeptPctOf(Unit const* caster, SpellInfo const* spellInfo)
    {
        if (!caster || !spellInfo || !caster->IsPlayer() || !spellInfo->IsChanneled())
            return FULL_CHANNEL_PCT;

        Aura const* seer = caster->GetAura(SPELL_THUNDER_SEER, caster->GetGUID());
        if (!seer || seer->IsRemoved() || !IsSeerChannel(OriginalOf(spellInfo->Id)) ||
            !IsClauseActive(caster, ENCHANT_ARCANE_THUNDER_SEER, CLAUSE_SEER))
            return FULL_CHANNEL_PCT;

        return ChannelKeptPct(seer->GetStackAmount(), seer->GetSpellInfo()->Effects[EFFECT_0].CalcValue());
    }

    int32 CutChannel(Unit const* caster, SpellInfo const* spellInfo, int32 value)
    {
        if (value <= 0)
            return value;

        return CutMs(value, ChannelKeptPctOf(caster, spellInfo));
    }
}

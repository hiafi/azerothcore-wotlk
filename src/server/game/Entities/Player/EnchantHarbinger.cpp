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

// Custom: classless enchants P1, Harbinger of Pestilence: the hook functions called from other files
// (EnchantHarbinger.h).

#include "EnchantHarbinger.h"
#include "MysticEnchants.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

namespace MysticEnchants::Harbinger
{
    bool HasPlague(Unit const* target, ObjectGuid caster)
    {
        return target->HasAura(SPELL_PLAGUE, caster) || target->HasAura(SPELL_PLAGUE_COPY, caster);
    }

    bool PlagueSpreads(Unit const* caster, uint32 spellId)
    {
        return spellId == SPELL_PLAGUE && IsClauseActive(caster, ENCHANT_HARBINGER, CLAUSE_PLAGUE);
    }

    std::optional<float> BetterDonePct(Unit* caster, Unit* victim, SpellInfo const* spellInfo,
                                       DamageEffectType damagetype)
    {
        if (!IsPlagueDamage(spellInfo->Id))
            return std::nullopt;

        Probes const probes = ProbesOf(spellInfo->Id);
        SpellInfo const* nature = sSpellMgr->GetSpellInfo(probes.nature);
        SpellInfo const* shadow = sSpellMgr->GetSpellInfo(probes.shadow);
        if (!nature || !shadow)
            return std::nullopt;

        return std::max(caster->SpellPctDamageModsDone(victim, nature, damagetype),
            caster->SpellPctDamageModsDone(victim, shadow, damagetype));
    }

    float BetterTakenPct(Unit const* victim)
    {
        return std::max(victim->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN,
            SPELL_SCHOOL_MASK_NATURE), victim->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN,
            SPELL_SCHOOL_MASK_SHADOW));
    }
}

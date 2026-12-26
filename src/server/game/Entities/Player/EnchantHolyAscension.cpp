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

// Custom: classless enchants W3, Holy Ascension: the hook functions called from other files (EnchantHolyAscension.h).

#include "EnchantHolyAscension.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::HolyAscension
{
    // The caster whose real Holy Shock damage cast is running on this thread (SetRealShock), or null.
    static thread_local Unit const* realShockCaster = nullptr;

    void Grant(Unit* caster)
    {
        if (!caster || !caster->IsPlayer())
            return;

        int32 const exorcism = PartAmount(IsClauseActive(caster, ENCHANT_HOLY_ASCENSION, CLAUSE_EXORCISM),
            EXORCISM_BONUS_PCT);
        int32 const holyShock = PartAmount(IsClauseActive(caster, ENCHANT_HOLY_ASCENSION, CLAUSE_HOLY_SHOCK),
            HOLY_SHOCK_PART);
        if (IsUsedUp(exorcism, holyShock))
            return;

        // Fresh: both parts come back, whatever the old buff had left.
        caster->RemoveAurasDueToSpell(SPELL_HOLY_ASCENSION_BUFF);
        Aura* buff = caster->AddAura(SPELL_HOLY_ASCENSION_BUFF, caster);
        if (!buff)
            return;

        if (AuraEffect* effect = buff->GetEffect(PART_EXORCISM))
            effect->SetAmount(exorcism);
        if (AuraEffect* effect = buff->GetEffect(PART_HOLY_SHOCK))
            effect->SetAmount(holyShock);
    }

    int32 PartOf(Unit const* caster, uint8 part)
    {
        Aura const* buff = caster ? caster->GetAura(SPELL_HOLY_ASCENSION_BUFF) : nullptr;
        AuraEffect const* effect = buff && !buff->IsRemoved() ? buff->GetEffect(part) : nullptr;
        return effect ? std::max(effect->GetAmount(), 0) : 0;
    }

    void SpendPart(Unit* caster, uint8 part)
    {
        Aura* buff = caster ? caster->GetAura(SPELL_HOLY_ASCENSION_BUFF) : nullptr;
        AuraEffect* spent = buff ? buff->GetEffect(part) : nullptr;
        if (!spent || spent->GetAmount() <= 0)
            return;

        spent->SetAmount(0);
        if (IsUsedUp(PartOf(caster, PART_EXORCISM), PartOf(caster, PART_HOLY_SHOCK)))
            buff->Remove();

        if (!IsClauseActive(caster, ENCHANT_HOLY_ASCENSION, CLAUSE_LIGHT))
            return;

        // Fresh: the full duration again (it does not stack).
        caster->RemoveAurasDueToSpell(SPELL_LIGHT_OF_THE_ASCENDED);
        caster->AddAura(SPELL_LIGHT_OF_THE_ASCENDED, caster);
    }

    void ApplyCritChance(Unit const* caster, SpellInfo const* spellInfo, float& critChance)
    {
        if (!spellInfo || !caster || OriginalOf(spellInfo->Id) != SPELL_HOLY_SHOCK_DAMAGE)
            return;

        if (ForcesCrit(SPELL_HOLY_SHOCK_DAMAGE, realShockCaster == caster, PartOf(caster, PART_HOLY_SHOCK),
                       IsClauseActive(caster, ENCHANT_HOLY_ASCENSION, CLAUSE_HOLY_SHOCK)))
            critChance = GUARANTEED_CRIT_CHANCE;
    }

    void SetRealShock(Unit const* caster)
    {
        realShockCaster = caster;
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_HOLY_ASCENSION_BUFF);
        unit->RemoveAurasDueToSpell(SPELL_LIGHT_OF_THE_ASCENDED);
    }
}

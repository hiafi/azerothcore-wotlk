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

// Custom: classless enchants W3, the twins in Lightning Overload and Conflagrate (EnchantTwins.h).

#include "EnchantTwins.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

namespace MysticEnchants::Twins
{
    namespace
    {
        float DamageCoefficient(uint32 spellId)
        {
            SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId);
            if (!spellInfo)
                return 0.0f;

            for (SpellEffectInfo const& effect : spellInfo->Effects)
                if (effect.Effect == SPELL_EFFECT_SCHOOL_DAMAGE)
                    return effect.BonusMultiplier;

            return 0.0f;
        }
    }

    float CopyScaleOf(uint32 parentId)
    {
        uint32 const original = OriginalOf(parentId);
        if (!parentId || original == parentId)
            return 1.0f;

        return CopyScale(DamageCoefficient(parentId), DamageCoefficient(original));
    }

    SpellCastResult CastOverloadCopy(Player* player, Unit* target, uint32 copy, uint32 parentId)
    {
        if (OriginalOf(parentId) == parentId)
            return player->CastSpell(target, copy, true);

        return player->CastCustomSpell(copy, SPELLVALUE_BASE_POINT1, int32(parentId), target, true);
    }

    AuraEffect* FindDot(Unit const* target, uint32 original, ObjectGuid casterGuid)
    {
        if (!target)
            return nullptr;

        if (AuraEffect* own = target->GetAuraEffect(original, EFFECT_0, casterGuid))
            return own;

        for (AuraEffect* effect : target->GetAuraEffectsByType(SPELL_AURA_PERIODIC_DAMAGE))
            if (effect->GetCasterGUID() == casterGuid && effect->GetId() != original &&
                OriginalOf(effect->GetId()) == original)
                return effect;

        return nullptr;
    }

    uint32 OwnAuraIdCountingAs(Unit const* target, ObjectGuid casterGuid, uint32 original)
    {
        if (!target || target->HasAura(original, casterGuid))
            return original;

        AuraEffect const* twin = FindDot(target, original, casterGuid);
        return twin ? twin->GetId() : original;
    }
}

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

// Custom: classless enchants W1, Lingering Chaos: the hook functions called from other files (EnchantAmpChaosBolt.h).

#include "EnchantAmpChaosBolt.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "Unit.h"
#include "WarlockMechanics.h"

namespace MysticEnchants::AmpChaosBolt
{
    namespace
    {
        AuraEffect* BurnOf(Unit const* caster, Unit const* target)
        {
            return target->GetAuraEffect(Warlock::SPELL_CHAOTIC_BURN, EFFECT_0, caster->GetGUID());
        }
    }

    int32 BurnLeft(Unit const* caster, Unit const* target)
    {
        if (!caster || !target || !IsClauseActive(caster, ENCHANT_AMP_CHAOS_BOLT, CLAUSE))
            return 0;

        AuraEffect const* burn = BurnOf(caster, target);
        if (!burn)
            return 0;

        return Leftover(burn->GetAmount(), TicksLeft(burn->GetBase()->GetMaxDuration(), burn->GetAmplitude(),
            burn->GetTickNumber()));
    }

    void OnBurnCast(Unit const* caster, Unit* target, int32 stockPerTick, int32 leftover)
    {
        if (!caster || !target || !IsClauseActive(caster, ENCHANT_AMP_CHAOS_BOLT, CLAUSE))
            return;

        AuraEffect* burn = BurnOf(caster, target);
        if (!burn)
            return;

        float const ticks = TicksLeft(burn->GetBase()->GetMaxDuration(), burn->GetAmplitude(), burn->GetTickNumber());
        burn->ChangeAmount(RolledPerTick(BoostedPerTick(stockPerTick), leftover, ticks));
    }
}

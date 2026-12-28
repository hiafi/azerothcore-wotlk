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

// Custom: classless enchants W5, Locust Ranger: the hook functions called from other files (EnchantLocustRanger.h).

#include "EnchantLocustRanger.h"
#include "HunterMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "Unit.h"

namespace MysticEnchants::LocustRanger
{
    namespace
    {
        template <std::size_t N>
        int32 SumRanks(Unit const* unit, std::array<CopiedTalent, N> const& table)
        {
            int32 sum = 0;
            for (CopiedTalent const& talent : table)
                for (uint32 rank : talent.ranks)
                    if (AuraEffect const* effect = unit->GetAuraEffect(rank, talent.effect))
                    {
                        sum += effect->GetAmount();
                        break;  // one rank of a talent at a time
                    }
            return sum;
        }
    }

    bool LocustShotActive(Unit const* unit)
    {
        return IsClauseActive(unit, ENCHANT_LOCUST_RANGER, CLAUSE_LOCUST_SHOT);
    }

    int32 CopiedAmount(Unit const* unit, uint8 effect)
    {
        if (!unit)
            return 0;

        switch (effect)
        {
            case 0:
                return SumRanks(unit, COPY_DAMAGE);
            case 1:
                return SumRanks(unit, COPY_CRIT);
            case 2:
                return SumRanks(unit, COPY_PUSHBACK);
            default:
                return 0;
        }
    }

    void RefreshCopies(Unit* unit)
    {
        if (!unit)
            return;

        // Each effect's amount is recomputed by spell_custom_locust_shot_talents; a moved amount re-sends the mod.
        if (Aura* copies = unit->GetAura(SPELL_LOCUST_SHOT_TALENTS))
            copies->RecalculateAmountOfEffects();
    }

    void OnLocustShotHit(Player* player, Unit* target)
    {
        if (!player || !target || target == player)
            return;

        bool const active = IsClauseActive(player, ENCHANT_LOCUST_RANGER, CLAUSE_CHIMERA_CUT);
        bool const sting = active && target->HasAura(SPELL_SERPENT_STING, player->GetGUID());
        if (uint32 const cut = ChimeraCutMs(active, sting))
            Hunter::ReduceSpellCooldown(player, SPELL_CHIMERA_SHOT, cut);
    }
}

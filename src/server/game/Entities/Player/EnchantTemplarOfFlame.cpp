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

// Custom: classless enchants W6, Templar of Flame: the hook functions called from other files
// (EnchantTemplarOfFlame.h).

#include "EnchantTemplarOfFlame.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "PaladinMechanics.h"
#include "Player.h"
#include "SharedDefines.h"
#include <algorithm>
#include <list>

namespace MysticEnchants::TemplarOfFlame
{
    SpellCastResult CheckSealCast(Unit const* caster)
    {
        Player const* player = caster ? caster->ToPlayer() : nullptr;
        if (!player || !IsClauseActive(player, ENCHANT_TEMPLAR_OF_FLAME, CLAUSE_SEAL))
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        return SPELL_CAST_OK;
    }

    void Clear(Unit* target)
    {
        if (!target)
            return;

        // The seal first: removed by default mode, it casts no Primed (Paladin::OnSealRemoved: expiry only)
        target->RemoveAurasDueToSpell(SPELL_SEAL_OF_FERVOR);
        target->RemoveAurasDueToSpell(SPELL_PRIMED_FERVOR);
    }

    void OnFervorUnleashed(Player* player, std::vector<Unit*> const& targets, Unit* /*mainTarget*/, uint8 stacks,
        bool aoe)
    {
        if (!player || targets.empty() || !IsClauseActive(player, ENCHANT_TEMPLAR_OF_FLAME, CLAUSE_SPREAD))
            return;

        // Every target this unleash burned (spell_pal_judgement_dispatch cast the burn on each living one) spreads
        // when it stands in the caster's own Flamestrike; each enemy takes at most one burn per unleash.
        std::vector<Unit*> burned(targets.begin(), targets.end());
        std::vector<Unit*> sources;
        for (Unit* target : targets)
            if (SpreadsFrom(target->IsAlive(), target->HasAura(SPELL_FLAMESTRIKE, player->GetGUID())))
                sources.push_back(target);

        for (Unit* source : sources)
        {
            std::list<Unit*> nearby;
            Acore::AnyUnfriendlyUnitInObjectRangeCheck check(source, player, SPREAD_RADIUS);
            Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(source, nearby, check);
            Cell::VisitObjects(source, searcher, SPREAD_RADIUS);

            for (Unit* unit : nearby)
            {
                if (!source->IsInWorld() || !player->IsInWorld())
                    return;

                bool const alreadyBurned = std::find(burned.begin(), burned.end(), unit) != burned.end();
                if (!TakesSpread(unit->IsAlive(), unit != player && player->IsValidAttackTarget(unit),
                    unit->HasAura(SPELL_FLAMESTRIKE), alreadyBurned, source->GetDistance(unit)))
                    continue;

                // The same burn as the unleash's (its script reads this context): a fresh cast on the new target,
                // so its own damage-taken modifiers apply and the source's do not.
                burned.push_back(unit);
                Paladin::UnleashContextScope scope(player, Paladin::SealType::Fervor, stacks, aoe, false);
                player->CastSpell(unit, SPELL_FERVOR_BURN, TRIGGERED_FULL_MASK);
            }
        }
    }
}

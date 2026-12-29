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

// Custom: classless enchants W9, Seed of Life: the hook functions called from other files (EnchantSeedOfLife.h).

#include "EnchantSeedOfLife.h"
#include "CellImpl.h"
#include "DruidMechanics.h"
#include "EnchantAmpLavaLash.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <vector>

namespace MysticEnchants::SeedOfLife
{
    // A number on the enchant's own aura.
    static int32 AuraNumber(Unit const* druid, SpellEffIndex effect)
    {
        AuraEffect const* number = druid->GetAuraEffect(SPELL_SEED_OF_LIFE_AURA, effect);
        return number ? number->GetAmount() : 0;
    }

    bool IsBloomCarrier(Unit const* druid, Unit const* target)
    {
        // The seed first: nobody without the enchant has one, so that lookup is all this costs everyone else.
        return druid && target && target->HasAura(SPELL_SEED_OF_LIFE_HOT, druid->GetGUID()) &&
            IsClauseActive(druid, ENCHANT_SEED_OF_LIFE, CLAUSE_BLOOM);
    }

    uint8 SeedsForBloom(Unit const* druid, Unit const* target)
    {
        if (!IsBloomCarrier(druid, target))
            return 0;

        Aura const* seeds = target->GetAura(SPELL_SEED_OF_LIFE_HOT, druid->GetGUID());
        return seeds ? seeds->GetStackAmount() : 0;
    }

    int32 RaiseBloom(Unit const* druid, int32 heal, uint8 seeds)
    {
        return BloomHeal(heal, seeds, AuraNumber(druid, EFFECT_0));
    }

    void SpendSeeds(Unit* druid, Unit* target, uint8 seeds)
    {
        target->RemoveAurasDueToSpell(SPELL_SEED_OF_LIFE_HOT, druid->GetGUID());

        // Several orbs may land inside one global cooldown. Each cut waits for its end on its own, and all of them
        // count: a cut only moves the end of the cooldown closer, which the next one accepts (IsSameCooldown).
        AmpLavaLash::CutCooldownPastGcd(druid->ToPlayer(), sSpellMgr->GetSpellInfo(Druid::SPELL_BLOOM),
            Druid::SPELL_BLOOM, CooldownCutMs(seeds, AuraNumber(druid, EFFECT_1)), ENCHANT_SEED_OF_LIFE, CLAUSE_BLOOM);
    }

    void RemoveSeeds(Unit* druid)
    {
        druid->RemoveAurasDueToSpell(SPELL_SEED_OF_LIFE_HOT, druid->GetGUID());
        if (!druid->IsInWorld())
            return;

        std::vector<Unit*> units;
        Acore::AnyUnitInObjectRangeCheck check(druid, CLEAR_RANGE);
        Acore::UnitListSearcher<Acore::AnyUnitInObjectRangeCheck> searcher(druid, units, check);
        Cell::VisitObjects(druid, searcher, CLEAR_RANGE);
        for (Unit* unit : units)
            unit->RemoveAurasDueToSpell(SPELL_SEED_OF_LIFE_HOT, druid->GetGUID());
    }

    Unit* HarmonyCaster(SpellInfo const* spellInfo, Unit* caster, Unit* originalCaster)
    {
        return spellInfo->Id == Druid::SPELL_BLOOM_JUMP && originalCaster && originalCaster != caster &&
            IsClauseActive(originalCaster, ENCHANT_SEED_OF_LIFE, CLAUSE_BLOOM) ? originalCaster : caster;
    }
}

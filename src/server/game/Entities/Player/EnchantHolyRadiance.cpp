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

// Custom: classless enchants W8, Holy Radiance: the hook functions called from other files (EnchantHolyRadiance.h).

#include "EnchantHolyRadiance.h"
#include "CellImpl.h"
#include "DataMap.h"
#include "EnchantAllyHeal.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "ObjectAccessor.h"
#include "ObjectGuid.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"
#include <vector>

namespace MysticEnchants::HolyRadiance
{
    static constexpr char const* RENEWS_KEY = "MysticEnchants.HolyRadiance.Renews";

    // Who the priest's Renew was put on while the enchant is on. An entry may be stale; the walk checks the aura.
    struct RenewTargets : public DataMap::Base
    {
        GuidUnorderedSet guids;
    };

    void TrackRenew(Unit* caster, Unit* target)
    {
        if (caster && target && caster->HasAura(SPELL_HOLY_RADIANCE_AURA))
            caster->CustomData.GetDefault<RenewTargets>(RENEWS_KEY)->guids.insert(target->GetGUID());
    }

    void SeedRenews(Unit* priest)
    {
        GuidUnorderedSet& guids = priest->CustomData.GetDefault<RenewTargets>(RENEWS_KEY)->guids;
        guids.clear();
        if (priest->HasAura(SPELL_RENEW, priest->GetGUID()))
            guids.insert(priest->GetGUID());

        if (!priest->IsInWorld())
            return;

        std::vector<Unit*> units;
        Acore::AnyUnitInObjectRangeCheck check(priest, SEED_RANGE);
        Acore::UnitListSearcher<Acore::AnyUnitInObjectRangeCheck> searcher(priest, units, check);
        Cell::VisitObjects(priest, searcher, SEED_RANGE);
        for (Unit const* unit : units)
            if (unit->HasAura(SPELL_RENEW, priest->GetGUID()))
                guids.insert(unit->GetGUID());
    }

    void ForgetRenews(Unit* priest)
    {
        priest->CustomData.Erase(RENEWS_KEY);
    }

    void HealRenewed(Unit* priest, Unit const* healed, uint32 amount)
    {
        RenewTargets* targets = priest->CustomData.Get<RenewTargets>(RENEWS_KEY);
        if (!targets || !amount || !priest->IsAlive())
            return;

        // Collected first: a heal may run scripts, which must not find the list half walked.
        std::vector<Unit*> allies;
        for (auto itr = targets->guids.begin(); itr != targets->guids.end();)
        {
            Unit* ally = ObjectAccessor::GetUnit(*priest, *itr);
            // Gone, dead (death takes Renew off) or run out. The next Renew lists it again.
            if (!ally || !ally->HasAura(SPELL_RENEW, priest->GetGUID()))
            {
                itr = targets->guids.erase(itr);
                continue;
            }

            // Out of range: skipped, but still listed for the next heal.
            if (ally != healed && AllyHeal::NeedsHealing(ally->GetHealth(), ally->GetMaxHealth()) &&
                priest->IsWithinDistInMap(ally, HEAL_RANGE) &&
                AllyHeal::CanHeal(priest, ally, SPELL_HOLY_RADIANCE_HEAL))
                allies.push_back(ally);

            ++itr;
        }

        for (Unit* ally : allies)
            AllyHeal::Heal(priest, ally, SPELL_HOLY_RADIANCE_HEAL, amount);
    }

    void ConsumeRenew(Unit* priest, Unit* ally)
    {
        AuraEffect const* renew = ally->GetAuraEffect(SPELL_RENEW, EFFECT_0, priest->GetGUID());
        SpellInfo const* healSpell = sSpellMgr->GetSpellInfo(SPELL_HOLY_RADIANCE_HEAL);
        if (!renew || !healSpell)
            return;

        uint32 const rest = RenewRest(renew->GetAmount(), renew->GetBase()->GetMaxDuration(), renew->GetAmplitude(),
            renew->GetTickNumber());
        if (!rest)
            return;

        // The ticks would have had the healing-taken modifiers of Renew, Grace's among them, which the helper's own row
        // (family 0) does not get. AllyHeal::Heal applies the row's, so only the difference goes in here.
        uint32 const asRenew = ally->SpellHealingBonusTaken(priest, renew->GetSpellInfo(), rest, DOT);
        uint32 const asRow = ally->SpellHealingBonusTaken(priest, healSpell, rest, HEAL);
        uint32 const amount = asRow ? uint32(uint64(rest) * asRenew / asRow) : 0;

        ally->RemoveAurasDueToSpell(SPELL_RENEW, priest->GetGUID());
        AllyHeal::Heal(priest, ally, SPELL_HOLY_RADIANCE_HEAL, amount);
    }
}

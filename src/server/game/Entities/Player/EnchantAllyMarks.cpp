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

// Custom: classless enchants W10, marks on allies: the world side (EnchantAllyMarks.h).

#include "EnchantAllyMarks.h"
#include "DataMap.h"
#include "EnchantAllyHeal.h"
#include "GameTime.h"
#include "ObjectAccessor.h"
#include "SpellAuras.h"
#include "Unit.h"
#include <unordered_map>

namespace MysticEnchants::AllyMarks
{
    static constexpr char const* MARKED_KEY = "MysticEnchants.AllyMarks.Marked";
    static constexpr char const* FREEZE_KEY = "MysticEnchants.AllyMarks.Freeze";

    struct MarkedAllies : public DataMap::Base
    {
        std::unordered_map<uint32, GuidUnorderedSet> bySpell;
    };

    struct Freeze : public DataMap::Base
    {
        uint32 markSpellId = 0;
        int32 lead = 0;
        int64 lastTick = 0;
        // The allies whose mark has its lead, with the time it was put on: a refresh starts it over without the lead.
        std::unordered_map<ObjectGuid, int64> leads;
    };

    void Track(Unit* caster, Unit* ally, uint32 markSpellId)
    {
        caster->CustomData.GetDefault<MarkedAllies>(MARKED_KEY)->bySpell[markSpellId].insert(ally->GetGUID());
    }

    void Untrack(Unit* caster, Unit* ally, uint32 markSpellId)
    {
        MarkedAllies* marked = caster->CustomData.Get<MarkedAllies>(MARKED_KEY);
        if (!marked)
            return;

        auto const itr = marked->bySpell.find(markSpellId);
        if (itr != marked->bySpell.end())
            itr->second.erase(ally->GetGUID());
    }

    // The caster's marks of one spell on the units of its map. A unit found without the mark leaves the list: it lost
    // it while caster and unit were on different maps, where the script does not find the caster. One not found stays,
    // it may come back.
    static std::vector<Aura*> MarksOf(Unit* caster, uint32 markSpellId)
    {
        std::vector<Aura*> marks;
        MarkedAllies* marked = caster->CustomData.Get<MarkedAllies>(MARKED_KEY);
        if (!marked || !caster->IsInWorld())
            return marks;

        auto const list = marked->bySpell.find(markSpellId);
        if (list == marked->bySpell.end())
            return marks;

        GuidUnorderedSet& guids = list->second;
        for (auto itr = guids.begin(); itr != guids.end();)
        {
            Unit* ally = ObjectAccessor::GetUnit(*caster, *itr);
            Aura* mark = ally ? ally->GetAura(markSpellId, caster->GetGUID()) : nullptr;
            if (mark)
                marks.push_back(mark);

            if (ally && !mark)
                itr = guids.erase(itr);
            else
                ++itr;
        }

        return marks;
    }

    std::vector<Unit*> Marked(Unit* caster, std::initializer_list<uint32> marks, float range, uint32 healSpellId)
    {
        std::vector<Unit*> allies;
        for (uint32 const markSpellId : marks)
        {
            for (Aura const* mark : MarksOf(caster, markSpellId))
            {
                Unit* ally = mark->GetUnitOwner();
                if (ally->IsAlive() && caster->IsWithinDistInMap(ally, range) &&
                    std::find(allies.begin(), allies.end(), ally) == allies.end() &&
                    AllyHeal::CanHeal(caster, ally, healSpellId))
                    allies.push_back(ally);
            }
        }

        return allies;
    }

    static int64 Now()
    {
        return GameTime::GetGameTimeMS().count();
    }

    // Whether `mark` still has the lead it was given.
    static bool HasLead(Freeze const& freeze, Aura const* mark)
    {
        auto const itr = freeze.leads.find(mark->GetUnitOwner()->GetGUID());
        return itr != freeze.leads.end() && itr->second == mark->GetRefreshTime().count();
    }

    static bool RunsDown(Aura const* mark)
    {
        return mark->GetDuration() > 0 && !mark->IsPermanent();
    }

    void BeginFreeze(Unit* caster, uint32 markSpellId, int32 intervalMs)
    {
        EndFreeze(caster);

        Freeze* freeze = caster->CustomData.GetDefault<Freeze>(FREEZE_KEY);
        freeze->markSpellId = markSpellId;
        freeze->lead = LeadFor(intervalMs);
        freeze->lastTick = Now();
        HoldFreeze(caster);
    }

    void HoldFreeze(Unit* caster)
    {
        Freeze* freeze = caster->CustomData.Get<Freeze>(FREEZE_KEY);
        if (!freeze)
            return;

        int64 const now = Now();
        for (Aura* mark : MarksOf(caster, freeze->markSpellId))
        {
            if (!RunsDown(mark))
                continue;

            int64 const appliedAt = mark->GetRefreshTime().count();
            int32 gives = LostSince(now, freeze->lastTick, appliedAt);
            if (!HasLead(*freeze, mark))
            {
                freeze->leads[mark->GetUnitOwner()->GetGUID()] = appliedAt;
                gives += freeze->lead;
            }

            if (gives)
                mark->SetDuration(mark->GetDuration() + gives);
        }

        freeze->lastTick = now;
    }

    void EndFreeze(Unit* caster)
    {
        Freeze const* freeze = caster->CustomData.Get<Freeze>(FREEZE_KEY);
        if (!freeze)
            return;

        int64 const now = Now();
        for (Aura* mark : MarksOf(caster, freeze->markSpellId))
            if (RunsDown(mark))
                mark->SetDuration(AfterFreeze(mark->GetDuration(),
                    LostSince(now, freeze->lastTick, mark->GetRefreshTime().count()),
                    HasLead(*freeze, mark) ? freeze->lead : 0));

        caster->CustomData.Erase(FREEZE_KEY);
    }
}

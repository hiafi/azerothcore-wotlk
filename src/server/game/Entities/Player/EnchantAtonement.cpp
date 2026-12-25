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

// Custom: classless enchants P1, Atonement: the hook functions called from other files (EnchantAtonement.h).

#include "EnchantAtonement.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "Random.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include <vector>

namespace MysticEnchants::Atonement
{
    // The Grace talent of the caster, the highest rank.
    static Aura const* GraceTalent(Unit const* caster)
    {
        for (uint32 rank : { SPELL_GRACE_R3, SPELL_GRACE_R2, SPELL_GRACE_R1 })
            if (Aura const* talent = caster->GetAura(rank))
                return talent;

        return nullptr;
    }

    bool LiftsGraceLimit(Unit const* caster, Aura const* aura)
    {
        return IsGraceBuff(aura->GetId()) && IsClauseActive(caster, ENCHANT_ATONEMENT, CLAUSE_GRACE);
    }

    void RollGrace(Unit* caster, Unit* target)
    {
        if (!caster || !target || !target->IsAlive() || !IsClauseActive(caster, ENCHANT_ATONEMENT, CLAUSE_GRACE))
            return;

        Aura const* talent = GraceTalent(caster);
        SpellProcEntry const* proc = talent ? sSpellMgr->GetSpellProcEntry(talent->GetId()) : nullptr;
        if (!proc)
            return;

        // The roll of Aura::CalcProcChance.
        float chance = proc->Chance;
        if (Player* player = caster->GetSpellModOwner())
        {
            player->ApplySpellMod(talent->GetId(), SPELLMOD_CHANCE_OF_SUCCESS, chance);
            chance *= 1.0f + player->GetProcChancePercentage() / 100.0f;
        }

        if (roll_chance_f(chance))
            caster->CastSpell(target, talent->GetSpellInfo()->Effects[EFFECT_0].TriggerSpell, true);
    }

    void HealGraced(Unit* caster, uint32 damage, int32 percent, uint32 fullAllies)
    {
        Player* priest = caster ? caster->ToPlayer() : nullptr;
        SpellInfo const* healSpell = sSpellMgr->GetSpellInfo(SPELL_ATONEMENT_HEAL);
        if (!priest || !priest->IsAlive() || !healSpell)
            return;

        // Every Grace of the priest is registered here, so no group is scanned.
        std::vector<Unit*> allies;
        for (Aura const* aura : priest->GetSingleCastAuras())
        {
            if (!IsGraceBuff(aura->GetId()))
                continue;

            // Grace is on whoever the priest healed: a group member, a pet, a friendly NPC or another player.
            Unit* ally = aura->GetUnitOwner();
            if (!ally || !ally->IsAlive() || !priest->IsWithinDistInMap(ally, HEAL_RANGE) ||
                !priest->IsFriendlyTo(ally))
                continue;

            // Two ranks of Grace can meet on one ally after a talent change.
            if (std::find(allies.begin(), allies.end(), ally) == allies.end())
                allies.push_back(ally);
        }

        uint32 const share = HealPerAlly(damage, percent, fullAllies, uint32(allies.size()));
        if (!share)
            return;

        // Not a cast: HealBySpell raises no proc event and never crits, so nothing can answer this heal (no Grace, no
        // Divine Aegis, no Penance shield). The damage already holds the priest's own modifiers.
        for (Unit* ally : allies)
        {
            uint32 const heal = ally->SpellHealingBonusTaken(priest, healSpell, share, HEAL);
            HealInfo healInfo(priest, ally, heal, healSpell, healSpell->GetSchoolMask());
            int32 const gain = priest->HealBySpell(healInfo);
            ally->GetThreatMgr().ForwardThreatForAssistingMe(priest, float(gain) * 0.5f, healSpell);
        }
    }

    void TrimGraces(Unit* caster)
    {
        std::vector<Aura*> graces;
        std::vector<int32> durations;
        for (Aura* aura : caster->GetSingleCastAuras())
        {
            if (!IsGraceBuff(aura->GetId()))
                continue;

            graces.push_back(aura);
            durations.push_back(aura->GetDuration());
        }

        if (graces.size() < 2)
            return;

        std::size_t const kept = KeptGrace(durations);
        for (std::size_t i = 0; i < graces.size(); ++i)
            if (i != kept && !graces[i]->IsRemoved())
                graces[i]->Remove();
    }
}

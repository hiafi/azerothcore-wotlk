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

// Custom: classless enchants W8, the shared heal-from-damage helper: the world side (EnchantAllyHeal.h).

#include "EnchantAllyHeal.h"
#include "CellImpl.h"
#include "Creature.h"
#include "EnchantAtonement.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "ThreatManager.h"
#include "Unit.h"

namespace MysticEnchants::AllyHeal
{
    // Never worth a heal, though friendly.
    static bool IsBystander(Unit const* unit)
    {
        Creature const* creature = unit->ToCreature();
        return creature && (creature->IsTotem() || creature->IsTrigger() || creature->IsCritter() ||
            creature->GetCreatureType() == CREATURE_TYPE_NON_COMBAT_PET);
    }

    bool CanHeal(Unit* caster, Unit* ally, uint32 healSpellId)
    {
        SpellInfo const* healSpell = sSpellMgr->GetSpellInfo(healSpellId);
        if (!caster || !ally || !healSpell)
            return false;

        if (ally != caster && (IsBystander(ally) || !caster->IsFriendlyTo(ally) || !caster->IsValidAssistTarget(ally)))
            return false;

        return !ally->IsImmunedToSpell(healSpell, caster);
    }

    // The cheap tests first: a damage over time tick asks this of every unit in the cells around, and most are at full
    // health.
    struct InjuredAllyCheck
    {
        Unit* caster;
        WorldObject const* center;
        float range;
        uint32 healSpellId;
        bool withCaster;
        Without without;

        bool operator()(Unit* unit) const
        {
            return NeedsHealing(unit->GetHealth(), unit->GetMaxHealth()) && unit->IsAlive() &&
                (withCaster || unit != caster) && center->IsWithinDistInMap(unit, range) &&
                StaysIn(unit == without.unit, without.aura != 0,
                    without.aura && unit->HasAura(without.aura, caster->GetGUID())) &&
                CanHeal(caster, unit, healSpellId);
        }
    };

    std::vector<Unit*> Pick(Unit* caster, WorldObject const* center, float range, uint32 count, uint32 healSpellId,
        bool withCaster, Without const& without)
    {
        std::vector<Unit*> allies;
        if (!caster || !caster->IsAlive() || !center || !count || !caster->IsInMap(center))
            return allies;

        InjuredAllyCheck check{ caster, center, range, healSpellId, withCaster, without };
        Acore::UnitListSearcher<InjuredAllyCheck> searcher(caster, allies, check);
        Cell::VisitObjects(center, searcher, range);
        KeepMostInjured(allies, count, [](Unit const* ally) { return ally->GetHealthPct(); });
        return allies;
    }

    // One heal or one tick: `type` HEAL or DOT, which also reads the healing-over-time-taken modifiers.
    static int32 Land(Unit* caster, Unit* ally, uint32 spellId, uint32 amount, DamageEffectType type)
    {
        SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId);
        if (!caster || !ally || !ally->IsAlive() || !spell || !amount)
            return 0;

        uint32 const heal = ally->SpellHealingBonusTaken(caster, spell, amount, type);
        HealInfo healInfo(caster, ally, heal, spell, spell->GetSchoolMask());
        int32 const gain = caster->HealBySpell(healInfo);
        // HealBySpell adds no threat by itself.
        ally->GetThreatMgr().ForwardThreatForAssistingMe(caster, float(gain) * THREAT_PER_HEAL, spell);
        return gain;
    }

    int32 Heal(Unit* caster, Unit* ally, uint32 healSpellId, uint32 amount)
    {
        return Land(caster, ally, healSpellId, amount, HEAL);
    }

    void Tick(Unit* caster, Unit* ally, uint32 hotSpellId, int32 amount)
    {
        Land(caster, ally, hotSpellId, uint32(std::max(amount, 0)), DOT);
    }

    bool HealOverTime(Unit* caster, Unit* ally, uint32 hotSpellId, uint32 total, HotMode mode)
    {
        SpellInfo const* hot = sSpellMgr->GetSpellInfo(hotSpellId);
        if (!caster || !ally || !ally->IsAlive() || !hot || !total || !hot->Effects[EFFECT_0].Amplitude)
            return false;

        uint32 unpaid = 0;
        int32 nextTick = 0;
        if (AuraEffect const* running = ally->GetAuraEffect(hotSpellId, EFFECT_0, caster->GetGUID()))
        {
            unpaid = Unpaid(running->GetAmount(), running->GetTotalTicks(), running->GetTickNumber());
            nextTick = running->GetPeriodicTimer();
        }

        int32 const ticks = hot->GetMaxDuration() / int32(hot->Effects[EFFECT_0].Amplitude);
        int32 const perTick = PerTick(total, unpaid, mode, ticks);
        if (!perTick)
            return false;

        caster->CastCustomSpell(hotSpellId, SPELLVALUE_BASE_POINT0, perTick, ally, true);
        AuraEffect* applied = ally->GetAuraEffect(hotSpellId, EFFECT_0, caster->GetGUID());
        // A refresh starts the tick clock again, so damage every second would put the first tick off for good.
        if (applied && nextTick > 0)
            applied->SetPeriodicTimer(nextTick);

        return applied != nullptr;
    }

    std::vector<Unit*> HealFromDamage(Unit* caster, WorldObject const* center, uint32 damage, Share const& share)
    {
        uint32 const full = share.fullAllies ? share.fullAllies : share.allies;
        if (!Atonement::HealPerAlly(damage, share.pct, full, 1))
            return {};

        std::vector<Unit*> const allies = Pick(caster, center, share.range, share.allies, share.heal, share.withCaster);
        uint32 const each = Atonement::HealPerAlly(damage, share.pct, full, uint32(allies.size()));
        for (Unit* ally : allies)
        {
            int32 const bonusPct = share.bonus ? share.bonus(caster, ally) : 0;
            uint32 const amount = AmountFor(each, bonusPct, ally->GetMaxHealth(), share.maxHealthPct);
            if (share.overTime)
                HealOverTime(caster, ally, share.heal, amount, share.hotMode);
            else
                Heal(caster, ally, share.heal, amount);
        }

        return allies;
    }
}

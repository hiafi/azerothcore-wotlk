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
// Custom: classless enchants W2, Spreading Flame: the scripts (EnchantAmpPyroblast.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "EnchantAmpPyroblast.h"
#include "EngagementMechanics.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <list>
#include <vector>

// 226990 - Spreading Flame, the slotted enchant. Its spell_proc row is every landed harmful spell hit (family 0, phase
// HIT). That proc comes after the hit's OnHit scripts (Spell::DoAllEffectOnTarget), so the burn the Pyroblast just put
// on its target already holds its final snapshot (spell_mage_pyroblast's Hot Streak Mastery, Hot Hands' share). The
// same aura goes on the 2 nearest other splash targets (Engagement) within 8 yd, with that per-tick amount.
class spell_custom_amp_pyroblast_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_pyroblast_enchant);

    // The burn the hit just put on `target`. Null when it did not land (immune, resisted) or the hit killed the
    // target (the burn went with it, so nothing spreads).
    static Aura const* FindBurn(Unit* caster, Unit* target, uint32 spellId)
    {
        return target->IsAlive() ? target->GetAura(spellId, caster->GetGUID()) : nullptr;
    }

    static AuraEffect const* PeriodicDamageOf(Aura const* aura)
    {
        for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
            if (AuraEffect const* effect = aura->GetEffect(i))
                if (effect->GetAuraType() == SPELL_AURA_PERIODIC_DAMAGE)
                    return effect;
        return nullptr;
    }

    // The nearest living enemies within 8 yd of `target`, not `target`, splash targets (Engagement), attackable, in
    // line of sight of `target`, and not held by a crowd control that damage breaks; up to 2.
    static std::vector<Unit*> FindSpreadTargets(Unit* caster, Unit* target)
    {
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, MysticEnchants::AmpPyroblast::SPREAD_RADIUS);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, MysticEnchants::AmpPyroblast::SPREAD_RADIUS);

        std::vector<Unit*> found;
        for (Unit* unit : nearby)
            if (unit != target && unit != caster && unit->IsAlive() &&
                Engagement::IsSplashTarget(unit, caster, target) && caster->IsValidAttackTarget(unit) &&
                !unit->HasBreakableByDamageCrowdControlAura() && target->IsWithinLOSInMap(unit))
                found.push_back(unit);

        std::sort(found.begin(), found.end(), [target](Unit const* a, Unit const* b)
        {
            return target->GetExactDistSq(a) < target->GetExactDistSq(b);
        });
        found.resize(MysticEnchants::AmpPyroblast::SpreadCount(found.size()));
        return found;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* target = eventInfo.GetActionTarget();
        return spellInfo && target && target != GetTarget() &&
            MysticEnchants::AmpPyroblast::Spreads(MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_AMP_PYROBLAST,
                MysticEnchants::AmpPyroblast::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        uint32 const spellId = eventInfo.GetSpellInfo()->Id;

        Aura const* burn = FindBurn(caster, target, spellId);
        AuraEffect const* dot = burn ? PeriodicDamageOf(burn) : nullptr;
        if (!dot)
            return;

        uint8 const effIndex = dot->GetEffIndex();
        int32 const amount = dot->GetAmount();
        for (Unit* unit : FindSpreadTargets(caster, target))
            if (Aura* spread = caster->AddAura(spellId, unit))
            {
                if (AuraEffect* effect = spread->GetEffect(effIndex))
                    effect->ChangeAmount(amount);

                // AddAura alone does not start the fight
                Engagement::StartFight(caster, unit);
            }
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_pyroblast_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_pyroblast_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_amp_pyroblast()
{
    RegisterSpellScript(spell_custom_amp_pyroblast_enchant);
}

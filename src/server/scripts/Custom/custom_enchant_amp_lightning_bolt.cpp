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

// Custom: classless enchants W3, Forked Bolt: the scripts (EnchantAmpLightningBolt.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "DataMap.h"
#include "EnchantAmpLightningBolt.h"
#include "EngagementMechanics.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <list>

namespace
{
    // The bolt's hit the fork copies: written by the bolt's OnHit, read by the enchant's proc in the same hit
    // (Spell::DoAllEffectOnTarget runs the OnHit hooks before the hit's procs), then cleared.
    constexpr char const* BOLT_HIT_KEY = "MysticEnchants.AmpLightningBolt.BoltHit";

    struct BoltHitData : public DataMap::Base
    {
        ObjectGuid target;
        int32 forkDamage = 0;   // AmpLightningBolt::ForkDamage of the hit
    };
}

// 403 - Lightning Bolt, and every taught spell that counts as it (Energy Bolt): a second binding beside the bolt's own
// scripts. With the clause active, a non-triggered bolt notes in OnHit (done and taken bonuses in, before the crit)
// the fork's share of its hit. The Lightning Overload copies are other ids and are not bound.
class spell_custom_amp_lightning_bolt_bolt : public SpellScript
{
    PrepareSpellScript(spell_custom_amp_lightning_bolt_bolt);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!target || GetSpell()->IsTriggered() ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_AMP_LIGHTNING_BOLT,
                                            MysticEnchants::AmpLightningBolt::CLAUSE))
            return;

        // The bolt target's taken modifiers come out; the fork applies its own target's (spell_custom_..._fork).
        float const taken =
            float(target->SpellDamageBonusTaken(caster, GetSpellInfo(), 10000, SPELL_DIRECT_DAMAGE)) / 10000.0f;
        BoltHitData* data = caster->CustomData.GetDefault<BoltHitData>(BOLT_HIT_KEY);
        data->target = target->GetGUID();
        data->forkDamage = MysticEnchants::AmpLightningBolt::ForkDamage(GetHitDamage(), taken);
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_amp_lightning_bolt_bolt::HandleHit);
    }
};

// 227010 - Forked Bolt, the slotted enchant. Its spell_proc row is every landed harmful spell hit (family 0, phase
// HIT); Lightning Bolt, or a spell that counts as it, forks the copy 227011 to the nearest other enemy within 8 yd of
// its target that is a splash target (Engagement). A triggered cast never procs.
class spell_custom_amp_lightning_bolt_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_lightning_bolt_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::AmpLightningBolt::SPELL_FORK });
    }

    // The nearest living enemy within 8 yd of `target`, not `target`, a splash target (Engagement), attackable, in
    // line of sight of `target`, and not held by a crowd control that damage breaks. Null when there is none.
    static Unit* FindForkTarget(Unit* caster, Unit* target)
    {
        float const radius = MysticEnchants::AmpLightningBolt::FORK_RADIUS;
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, radius);

        Unit* best = nullptr;
        float bestDist = 0.0f;
        for (Unit* unit : nearby)
        {
            if (unit == target || unit == caster || !unit->IsAlive() ||
                !Engagement::IsSplashTarget(unit, caster, target) ||
                !caster->IsValidAttackTarget(unit) || unit->HasBreakableByDamageCrowdControlAura() ||
                !target->IsWithinLOSInMap(unit))
                continue;

            float const dist = target->GetExactDist(unit);
            if (!best || dist < bestDist)
            {
                best = unit;
                bestDist = dist;
            }
        }
        return best;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* target = eventInfo.GetActionTarget();
        return spellInfo && target && target != GetTarget() &&
            MysticEnchants::AmpLightningBolt::Forks(MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_AMP_LIGHTNING_BOLT,
                MysticEnchants::AmpLightningBolt::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        Unit* boltTarget = eventInfo.GetActionTarget();

        // The bolt's share, noted by spell_custom_amp_lightning_bolt_bolt for this very hit; taken either way, so a
        // stale value never reaches a later bolt.
        int32 forkDamage = 0;
        if (BoltHitData* data = caster->CustomData.Get<BoltHitData>(BOLT_HIT_KEY))
        {
            if (data->target == boltTarget->GetGUID())
                forkDamage = data->forkDamage;
            caster->CustomData.Erase(BOLT_HIT_KEY);
        }

        // The share rides in effect 2's value (the fork has no effect 2); 0 falls back to the fork's own potency (a
        // spell that counts as Lightning Bolt but is not bound to the bolt script).
        if (Unit* forkTarget = FindForkTarget(caster, boltTarget))
        {
            // The spell carries NO_THREAT, so it does not start the fight
            Engagement::StartFight(caster, forkTarget);
            caster->CastCustomSpell(MysticEnchants::AmpLightningBolt::SPELL_FORK, SPELLVALUE_BASE_POINT1, forkDamage,
                                    forkTarget, true);
        }
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_lightning_bolt_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_lightning_bolt_enchant::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 227011 - Forked Bolt, the copy. Family 0, so no Lightning Bolt class-mask modifier or proc row reaches it; its damage
// is the bolt's share passed in effect 2's value (30% of the bolt's hit before crit: the bolt's done modifiers in, its
// target's taken modifiers out), times this target's own taken modifiers. OnHit comes after the done and taken bonuses
// and before the crit multiplier, so the fork rolls its own crit.
class spell_custom_amp_lightning_bolt_fork : public SpellScript
{
    PrepareSpellScript(spell_custom_amp_lightning_bolt_fork);

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* victim = GetHitUnit();
        int32 const passed = GetSpellValue()->EffectBasePoints[EFFECT_1];
        if (!caster || !victim || passed <= 0)
            return;

        SetHitDamage(int32(victim->SpellDamageBonusTaken(caster, GetSpellInfo(), uint32(passed),
            SPELL_DIRECT_DAMAGE)));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_amp_lightning_bolt_fork::HandleHit);
    }
};

void AddSC_custom_enchant_amp_lightning_bolt()
{
    RegisterSpellScript(spell_custom_amp_lightning_bolt_bolt);
    RegisterSpellScript(spell_custom_amp_lightning_bolt_enchant);
    RegisterSpellScript(spell_custom_amp_lightning_bolt_fork);
}

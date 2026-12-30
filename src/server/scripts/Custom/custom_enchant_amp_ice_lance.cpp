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
// Custom: classless enchants W2, Splintering Ice: the scripts (EnchantAmpIceLance.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "DataMap.h"
#include "EnchantAmpIceLance.h"
#include "EngagementMechanics.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MageMechanics.h"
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
    // The Lance's hit the splinter copies: written by Ice Lance's OnHit, read by the enchant's proc in the same hit
    // (Spell::DoAllEffectOnTarget runs the OnHit hooks before the hit's procs), then cleared.
    constexpr char const* LANCE_HIT_KEY = "MysticEnchants.AmpIceLance.LanceHit";

    struct LanceHitData : public DataMap::Base
    {
        ObjectGuid target;
        int32 splinterDamage = 0;   // AmpIceLance::SplinterDamage of the hit
    };

    constexpr uint32 ICON_ICE_LANCE_TRIPLE = 186;   // MageMechanics.cpp: the Ice Lance frozen multiplier's key
}

// 30455 - Ice Lance, a second binding beside spell_mage_ice_lance. With the clause active it notes, at launch, the
// frozen multiplier Mage::ApplyDoneDamagePctMods is about to give the Lance (the same rule, read just before the
// default damage handler runs), and in OnHit (done and taken bonuses in, before the crit) the splinter's share of the
// hit without that multiplier.
class spell_custom_amp_ice_lance_lance : public SpellScript
{
    PrepareSpellScript(spell_custom_amp_ice_lance_lance);

    float _frozenFactor = 0.0f;     // 0: the clause is off, nothing is noted

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleLaunchTarget(SpellEffIndex /*effIndex*/)
    {
        _frozenFactor = 0.0f;
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!target || !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_AMP_ICE_LANCE,
                                                       MysticEnchants::AmpIceLance::CLAUSE))
            return;

        _frozenFactor = 1.0f;
        if (GetSpellInfo()->SpellIconID == ICON_ICE_LANCE_TRIPLE)
        {
            Unit const* owner = caster->GetOwner() ? caster->GetOwner() : caster;
            _frozenFactor = MysticEnchants::AmpIceLance::FrozenMultiplier(Mage::IsFrozenTarget(caster, target),
                owner->HasAura(MysticEnchants::AmpIceLance::SPELL_GLYPH_OF_ICE_LANCE),
                target->GetLevel() > owner->GetLevel());
        }
    }

    void HandleHit()
    {
        Unit* target = GetHitUnit();
        if (_frozenFactor <= 0.0f || !target)
            return;

        // The Lance target's taken modifiers come out; the splinter applies its own target's (W3 review L2).
        float const taken =
            float(target->SpellDamageBonusTaken(GetCaster(), GetSpellInfo(), 10000, SPELL_DIRECT_DAMAGE)) / 10000.0f;
        LanceHitData* data = GetCaster()->CustomData.GetDefault<LanceHitData>(LANCE_HIT_KEY);
        data->target = target->GetGUID();
        data->splinterDamage = MysticEnchants::AmpIceLance::SplinterDamage(GetHitDamage(), _frozenFactor, taken);
    }

    void Register() override
    {
        OnEffectLaunchTarget += SpellEffectFn(spell_custom_amp_ice_lance_lance::HandleLaunchTarget, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
        OnHit += SpellHitFn(spell_custom_amp_ice_lance_lance::HandleHit);
    }
};

// 226980 - Splintering Ice, the slotted enchant. Its spell_proc row is every landed harmful spell hit (family 0,
// phase HIT); Ice Lance, or a spell that counts as it, launches the splinter 226981 at the nearest other enemy within
// 8 yd of its target that is a splash target (Engagement). A triggered cast never procs.
class spell_custom_amp_ice_lance_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_ice_lance_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::AmpIceLance::SPELL_SPLINTER });
    }

    // The nearest living enemy within 8 yd of `target`, not `target`, a splash target (Engagement), attackable, in
    // line of sight of `target`, and not held by a crowd control that damage breaks. Null when there is none.
    static Unit* FindSplinterTarget(Unit* caster, Unit* target)
    {
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, MysticEnchants::AmpIceLance::SPLINTER_RADIUS);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, MysticEnchants::AmpIceLance::SPLINTER_RADIUS);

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
            MysticEnchants::AmpIceLance::Splinters(MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_AMP_ICE_LANCE,
                MysticEnchants::AmpIceLance::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        Unit* lanceTarget = eventInfo.GetActionTarget();

        // The Lance's share, noted by spell_custom_amp_ice_lance_lance for this very hit; taken either way, so a stale
        // value never reaches a later Lance.
        int32 splinterDamage = 0;
        if (LanceHitData* data = caster->CustomData.Get<LanceHitData>(LANCE_HIT_KEY))
        {
            if (data->target == lanceTarget->GetGUID())
                splinterDamage = data->splinterDamage;
            caster->CustomData.Erase(LANCE_HIT_KEY);
        }

        // The share rides in effect 2's value (the splinter has no effect 2); 0 falls back to the splinter's own
        // potency (a spell that counts as Ice Lance without the Lance's script).
        if (Unit* splinterTarget = FindSplinterTarget(caster, lanceTarget))
        {
            // The spell carries NO_THREAT, so it does not start the fight
            Engagement::StartFight(caster, splinterTarget);
            caster->CastCustomSpell(MysticEnchants::AmpIceLance::SPELL_SPLINTER, SPELLVALUE_BASE_POINT1,
                                    splinterDamage, splinterTarget, true);
        }
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_ice_lance_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_ice_lance_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 226981 - Splintering Ice, the copy. Family 0, so the Mage case of the done-damage mods (Ice Lance's icon-186 triple,
// Frostbite Mastery, Ice Shards) never runs for it; its damage is the Lance's share passed in effect 2's value (50% of
// the Lance's hit before crit, without the Lance's own triple or its target's taken modifiers), and this applies its
// own target's taken modifiers and the triple itself, on its own target only. OnHit comes after the done and taken
// bonuses and before the crit multiplier, as for Ice Lance's own triple.
class spell_custom_amp_ice_lance_splinter : public SpellScript
{
    PrepareSpellScript(spell_custom_amp_ice_lance_splinter);

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* victim = GetHitUnit();
        int32 const passed = GetSpellValue()->EffectBasePoints[EFFECT_1];
        if (!caster || !victim)
            return;

        // A passed share has no taken modifiers in it: this target's own come in here.
        int32 const damage = passed > 0 ? int32(victim->SpellDamageBonusTaken(caster, GetSpellInfo(), uint32(passed),
            SPELL_DIRECT_DAMAGE)) : GetHitDamage();
        if (damage <= 0)
            return;

        Unit const* owner = caster->GetOwner() ? caster->GetOwner() : caster;
        bool const frozen = victim->HasAuraState(AURA_STATE_FROZEN) ||
            victim->HasAura(MysticEnchants::AmpIceLance::SPELL_SHATTERING_COLD, caster->GetGUID());
        float const factor = MysticEnchants::AmpIceLance::FrozenMultiplier(frozen,
            owner->HasAura(MysticEnchants::AmpIceLance::SPELL_GLYPH_OF_ICE_LANCE),
            victim->GetLevel() > owner->GetLevel());
        if (passed > 0 || factor != 1.0f)
            SetHitDamage(int32(damage * factor));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_amp_ice_lance_splinter::HandleHit);
    }
};

void AddSC_custom_enchant_amp_ice_lance()
{
    RegisterSpellScript(spell_custom_amp_ice_lance_lance);
    RegisterSpellScript(spell_custom_amp_ice_lance_enchant);
    RegisterSpellScript(spell_custom_amp_ice_lance_splinter);
}

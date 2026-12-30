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

// Custom: classless enchants W4, Blood and Guts: the scripts (EnchantBloodAndGuts.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "EnchantBloodAndGuts.h"
#include "EngagementMechanics.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <algorithm>
#include <list>
#include <vector>

// 227051 - Disembowel: a rogue finisher and bleed, cast only while the clause is usable. Potency is one combo point's
// worth; the tick is multiplied by the points spent. The core takes the points in the cast's finish phase, after the
// aura, so the calculation still reads them on the caster (Rip, Elemental Immolation).
class spell_custom_disembowel : public SpellScript
{
    PrepareSpellScript(spell_custom_disembowel);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_BLOOD_AND_GUTS,
                                              MysticEnchants::BloodAndGuts::CLAUSE)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_disembowel::HandleCheckCast);
    }
};

class spell_custom_disembowel_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_disembowel_aura);

    // Runs after the caster's done bonuses (AuraEffect::CalculateAmount), so the multiply covers attack power and done
    // mods. Never recalculated later: a recalculation would read no points (Rip's rule).
    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;

        Unit* caster = GetCaster();
        amount = MysticEnchants::BloodAndGuts::TickAmount(amount, caster ? caster->GetComboPoints() : 0);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_disembowel_aura::CalculateAmount, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
    }
};

// 20647 - Execute's damage (spell_warr_execute_fury casts it at the Execute's target, triggered, with its own base),
// a binding beside Dragon Warrior's. A landed hit on a target with the caster's Disembowel (clause active) spends
// the Disembowel, grants Remorseless Attacks if the caster knows the talent, and sends 50% of the hit to up to 5 other
// enemies within 8 yd. OnHit holds the hit after the done and taken bonuses, before armor and the crit: the main
// target's taken modifiers are divided out there, and each splash target applies its own (Holy Ascension's wave).
// A character without the enchant never gets past the clause check.
class spell_custom_blood_and_guts_execute : public SpellScript
{
    PrepareSpellScript(spell_custom_blood_and_guts_execute);

    bool _landed = false;
    bool _spend = false;
    int32 _splash = 0;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::BloodAndGuts::SPELL_BLOOD_AND_GUTS_DISEMBOWEL,
            MysticEnchants::BloodAndGuts::SPELL_BLOOD_AND_GUTS_SPLASH });
    }

    // The nearest living enemies within 8 yd of `target`, not `target`, splash targets (Engagement), attackable, in
    // line of sight of `target`, and not held by a crowd control that damage breaks; up to 5.
    static std::vector<Unit*> FindSplashTargets(Unit* caster, Unit* target)
    {
        float const radius = MysticEnchants::BloodAndGuts::SPLASH_RADIUS;
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, radius);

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
        found.resize(MysticEnchants::BloodAndGuts::SplashCount(uint32(found.size())));
        return found;
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
        _spend = false;
    }

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_landed || !target || target == caster || GetHitDamage() <= 0 ||
            !target->GetAura(MysticEnchants::BloodAndGuts::SPELL_BLOOD_AND_GUTS_DISEMBOWEL, caster->GetGUID()) ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_BLOOD_AND_GUTS,
                                            MysticEnchants::BloodAndGuts::CLAUSE))
            return;

        float const taken =
            float(target->SpellDamageBonusTaken(caster, GetSpellInfo(), 10000, SPELL_DIRECT_DAMAGE)) / 10000.0f;
        _splash = MysticEnchants::BloodAndGuts::SplashValue(GetHitDamage(), taken);
        _spend = true;
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_spend || !target)
            return;

        _spend = false;

        // An Execute that killed the target took the Disembowel away by death already, and the stock bleed-death
        // hook (rogue_hooks.cpp, IsRogueBleed) granted Remorseless Attacks then. Otherwise grant it here through the
        // same function (it reads only the bleed's caster and the talent ranks) and spend the Disembowel.
        if (Aura* disembowel = target->GetAura(MysticEnchants::BloodAndGuts::SPELL_BLOOD_AND_GUTS_DISEMBOWEL,
                                               caster->GetGUID()))
        {
            Rogue::OnBleedVictimDied(target, disembowel);
            disembowel->Remove();
        }

        // The share rides in EFFECT_0's value (DieSides 0, so it arrives as passed).
        if (_splash <= 0)
            return;

        for (Unit* enemy : FindSplashTargets(caster, target))
            caster->CastCustomSpell(MysticEnchants::BloodAndGuts::SPELL_BLOOD_AND_GUTS_SPLASH, SPELLVALUE_BASE_POINT0,
                _splash, enemy, true);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_blood_and_guts_execute::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_blood_and_guts_execute::HandleHit);
        AfterHit += SpellHitFn(spell_custom_blood_and_guts_execute::HandleAfterHit);
    }
};

// 227052 - Blood and Guts, the splash: the hit is the Execute's share passed in EFFECT_0's value, times this target's
// own taken modifiers. OnHit comes after the done and taken bonuses and before armor and the crit, so armor and the
// splash's own melee crit roll apply on each target.
class spell_custom_blood_and_guts_splash : public SpellScript
{
    PrepareSpellScript(spell_custom_blood_and_guts_splash);

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* victim = GetHitUnit();
        int32 const passed = GetSpellValue()->EffectBasePoints[EFFECT_0];
        if (!caster || !victim || passed <= 0)
            return;

        SetHitDamage(int32(victim->SpellDamageBonusTaken(caster, GetSpellInfo(), uint32(passed),
            SPELL_DIRECT_DAMAGE)));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_blood_and_guts_splash::HandleHit);
    }
};

void AddSC_custom_enchant_blood_and_guts()
{
    RegisterSpellAndAuraScriptPair(spell_custom_disembowel, spell_custom_disembowel_aura);
    RegisterSpellScript(spell_custom_blood_and_guts_execute);
    RegisterSpellScript(spell_custom_blood_and_guts_splash);
}

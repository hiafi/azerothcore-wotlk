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

// Custom: classless enchants W3, Holy Ascension: the scripts (EnchantHolyAscension.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "EnchantHolyAscension.h"
#include "EngagementMechanics.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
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

// 226820 - Holy Ascension, the slotted enchant. Its spell_proc row is every finished Holy spell cast (family 0, phase
// CAST; triggered casts never proc): a Holy Fire, or a spell that counts as it, puts up a fresh Holy Ascension. The
// removal of the enchant takes Holy Ascension and Light of the Ascended away (an unslot, a build swap, the logout).
class spell_custom_holy_ascension_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_holy_ascension_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::HolyAscension::SPELL_HOLY_ASCENSION_BUFF,
            MysticEnchants::HolyAscension::SPELL_LIGHT_OF_THE_ASCENDED });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == GetTarget() && GetTarget()->IsPlayer() &&
            MysticEnchants::HolyAscension::Grants(MysticEnchants::OriginalOf(spellInfo->Id));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::HolyAscension::Grant(GetTarget());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::HolyAscension::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_holy_ascension_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_holy_ascension_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_holy_ascension_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 879 - Exorcism, a second binding beside spell_pal_exorcism_radiant and spell_pal_seal_builder. A landed,
// non-triggered Exorcism while the Exorcism part of Holy Ascension is up (clause 1) deals 30% more (BeforeHit: the
// launch already holds the done and taken bonuses, and the crit comes after OnHit, so the crit and Exorcism's sure
// crit on Demons and Undead multiply it), then spends the part and sends the wave: 50% of the raised hit, without its
// target's taken modifiers, at up to 5 other enemies within 8 yd of the target. Raising in BeforeHit, before every
// OnHit, means Radiant Exorcism's cleave (it reads the hit in its OnHit) always copies the raised hit, whatever the
// order of the script bindings.
class spell_custom_holy_ascension_exorcism : public SpellScript
{
    PrepareSpellScript(spell_custom_holy_ascension_exorcism);

    bool _spend = false;
    int32 _wave = 0;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::HolyAscension::SPELL_ASCENDED_WAVE });
    }

    // The nearest living enemies within 8 yd of `target`, not `target`, splash targets (Engagement), attackable, in
    // line of sight of `target`, and not held by a crowd control that damage breaks; up to 5.
    static std::vector<Unit*> FindWaveTargets(Unit* caster, Unit* target)
    {
        float const radius = MysticEnchants::HolyAscension::WAVE_RADIUS;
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
        found.resize(MysticEnchants::HolyAscension::WaveCount(found.size()));
        return found;
    }

    // A reflected spell reaches the hit hooks too, with the caster as its target: it is not SPELL_MISS_NONE here.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        _spend = false;
        if (missInfo != SPELL_MISS_NONE || !target || target == caster || GetSpell()->IsTriggered())
            return;

        int32 const pct = MysticEnchants::HolyAscension::PartOf(caster,
            MysticEnchants::HolyAscension::PART_EXORCISM);
        if (pct <= 0 || !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_HOLY_ASCENSION,
                                                        MysticEnchants::HolyAscension::CLAUSE_EXORCISM))
            return;

        int32 const raised = MysticEnchants::HolyAscension::Raised(GetHitDamage(), pct);
        SetHitDamage(raised);
        float const taken =
            float(target->SpellDamageBonusTaken(caster, GetSpellInfo(), 10000, SPELL_DIRECT_DAMAGE)) / 10000.0f;
        _wave = MysticEnchants::HolyAscension::WaveDamage(raised, taken);
        _spend = true;
    }

    // The hit can still fail after BeforeHit (an immunity found by the effects): its damage is then 0, nothing spent.
    void HandleHit()
    {
        if (_spend && GetHitDamage() <= 0)
            _spend = false;
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_spend || !target)
            return;

        _spend = false;
        MysticEnchants::HolyAscension::SpendPart(caster, MysticEnchants::HolyAscension::PART_EXORCISM);

        // The share rides in effect 2's value (DieSides 0, so it arrives as passed); 0 would fall back to the wave's
        // own potency, so a hit of 0 sends nothing.
        if (_wave <= 0)
            return;

        for (Unit* enemy : FindWaveTargets(caster, target))
        {
            // The spell carries NO_THREAT, so it does not start the fight
            Engagement::StartFight(caster, enemy);
            caster->CastCustomSpell(MysticEnchants::HolyAscension::SPELL_ASCENDED_WAVE, SPELLVALUE_BASE_POINT1,
                _wave, enemy, true);
        }
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_holy_ascension_exorcism::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_holy_ascension_exorcism::HandleHit);
        AfterHit += SpellHitFn(spell_custom_holy_ascension_exorcism::HandleAfterHit);
    }
};

// 226822 - Ascended Wave: the hit is the Exorcism's share passed in effect 2's value, times this target's own taken
// modifiers. OnHit comes after the done and taken bonuses and before the crit, so the wave crits on its own roll
// (family 0 and category 0: never Exorcism's sure crit on Demons and Undead).
class spell_custom_holy_ascension_wave : public SpellScript
{
    PrepareSpellScript(spell_custom_holy_ascension_wave);

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* victim = GetHitUnit();
        int32 const passed = GetSpellValue()->EffectBasePoints[EFFECT_1];
        if (!caster || !victim || passed <= 0)
            return;

        uint32 const taken = victim->SpellDamageBonusTaken(caster, GetSpellInfo(), uint32(passed),
            SPELL_DIRECT_DAMAGE);
        SetHitDamage(int32(taken));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_holy_ascension_wave::HandleHit);
    }
};

// 25912 - Holy Shock's damage (20473 casts it at an enemy, triggered), a second binding beside
// spell_pal_holy_shock_hit. Its sure crit is rolled at launch (Unit::SpellDoneCritChance, HolyAscension::
// ApplyCritChance), which runs between OnCast and AfterCast (Spell::_cast has no return between them): OnCast marks
// the cast as a real Holy Shock's when the player's own Holy Shock 20473 is the cast in progress, AfterCast unmarks
// it. Divine Toll's Shocks are other spells that only borrow 25912's SpellInfo for their crit roll
// (Paladin::RollShockCrit), so they never see the sure crit and never spend it. A landed real hit then spends the Holy
// Shock part (clause 2). The heal 25914 is not touched.
class spell_custom_holy_ascension_holy_shock : public SpellScript
{
    PrepareSpellScript(spell_custom_holy_ascension_holy_shock);

    bool _hit = false;
    bool _real = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    // The player's own Holy Shock (not triggered, so it holds the generic cast slot) is the cast casting this one.
    void HandleOnCast()
    {
        Unit* caster = GetCaster();
        Spell const* parent = caster->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        SpellInfo const* parentInfo = parent ? parent->GetSpellInfo() : nullptr;
        _real = parentInfo && !parent->IsTriggered() &&
            parentInfo->GetFirstRankSpell()->Id == MysticEnchants::HolyAscension::SPELL_HOLY_SHOCK;
        if (_real)
            MysticEnchants::HolyAscension::SetRealShock(caster);
    }

    void HandleAfterCast()
    {
        if (_real)
            MysticEnchants::HolyAscension::SetRealShock(nullptr);
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_real || !_hit || !target || target == caster ||
            MysticEnchants::HolyAscension::PartOf(caster, MysticEnchants::HolyAscension::PART_HOLY_SHOCK) <= 0 ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_HOLY_ASCENSION,
                                            MysticEnchants::HolyAscension::CLAUSE_HOLY_SHOCK))
            return;

        MysticEnchants::HolyAscension::SpendPart(caster, MysticEnchants::HolyAscension::PART_HOLY_SHOCK);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_holy_ascension_holy_shock::HandleOnCast);
        AfterCast += SpellCastFn(spell_custom_holy_ascension_holy_shock::HandleAfterCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_holy_ascension_holy_shock::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_holy_ascension_holy_shock::HandleAfterHit);
    }
};

// 585 - Smite, a second binding beside spell_pri_holy_word_engine and spell_pri_surge_of_light_consume. A landed,
// non-triggered Smite with Light of the Ascended up (clause 3) deals 40% more (OnHit: before the crit) and spends it.
class spell_custom_holy_ascension_smite : public SpellScript
{
    PrepareSpellScript(spell_custom_holy_ascension_smite);

    bool _hit = false;
    bool _spend = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        _spend = false;
        if (!_hit || !target || target == caster || GetSpell()->IsTriggered() ||
            !caster->HasAura(MysticEnchants::HolyAscension::SPELL_LIGHT_OF_THE_ASCENDED) ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_HOLY_ASCENSION,
                                            MysticEnchants::HolyAscension::CLAUSE_LIGHT))
            return;

        SetHitDamage(MysticEnchants::HolyAscension::Raised(GetHitDamage(),
            MysticEnchants::HolyAscension::LIGHT_BONUS_PCT));
        _spend = true;
    }

    void HandleAfterHit()
    {
        if (!_spend)
            return;

        _spend = false;
        GetCaster()->RemoveAurasDueToSpell(MysticEnchants::HolyAscension::SPELL_LIGHT_OF_THE_ASCENDED);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_holy_ascension_smite::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_holy_ascension_smite::HandleHit);
        AfterHit += SpellHitFn(spell_custom_holy_ascension_smite::HandleAfterHit);
    }
};

void AddSC_custom_enchant_holy_ascension()
{
    RegisterSpellScript(spell_custom_holy_ascension_enchant);
    RegisterSpellScript(spell_custom_holy_ascension_exorcism);
    RegisterSpellScript(spell_custom_holy_ascension_wave);
    RegisterSpellScript(spell_custom_holy_ascension_holy_shock);
    RegisterSpellScript(spell_custom_holy_ascension_smite);
}

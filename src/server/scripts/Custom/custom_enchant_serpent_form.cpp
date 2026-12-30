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

// Custom: classless enchants W11, Serpent Form: the scripts (EnchantSerpentForm.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantFormGate.h"
#include "EnchantSerpentForm.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 228260 - Serpent Form, the slotted enchant (beside spell_custom_enchant_form_gate): Poisonous Strikes. Its spell_proc
// row is the player's landed melee auto attacks only: a miss, dodge or parry never fires it, and an ability is a spell,
// which the row does not see.
class spell_custom_serpent_form_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_serpent_form_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::SerpentForm::SPELL_POISONOUS_STRIKE });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        return eventInfo.GetActor() == owner && owner->IsPlayer() && !eventInfo.GetSpellInfo() && target &&
            target != owner && target->IsAlive() && MysticEnchants::SerpentForm::StrikesNow(owner);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(eventInfo.GetActionTarget(), MysticEnchants::SerpentForm::SPELL_POISONOUS_STRIKE, true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_serpent_form_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_serpent_form_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 228263 - Serpent Strike, 228264 - Puncture, 228265 - Serpent Venom, 228266 - Venomous Fury (beside the scripts of the
// cat abilities they count as): cast only while the clause is usable. The form itself is the row's CasterAuraSpell.
class spell_custom_serpent_form_ability : public SpellScript
{
    PrepareSpellScript(spell_custom_serpent_form_ability);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_SERPENT_FORM,
                                              MysticEnchants::SerpentForm::CLAUSE_FORM)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_serpent_form_ability::HandleCheckCast);
    }
};

// 228266 - Venomous Fury (beside spell_dru_ferocious_bite and spell_dru_primal_precision): a landed hit bursts the
// player's own Deadly Poison on the target and sends half of itself to the others in front. OnHit holds the hit after
// the done and taken bonuses, before the crit: what belongs to the main target alone is divided out there. A finisher
// that misses, or meets an immune target, does neither.
class spell_custom_serpent_form_fury : public SpellScript
{
    PrepareSpellScript(spell_custom_serpent_form_fury);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::SerpentForm::SPELL_VENOMOUS_FURY_SPLASH,
            MysticEnchants::SerpentForm::SPELL_VENOMOUS_FURY_BURST, RogueData::SPELL_DEADLY_POISON });
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
        _neutralHit = 0.0f;
    }

    void HandleHit()
    {
        Unit* target = GetHitUnit();
        if (!_landed || !target)
            return;

        float const taken = float(target->SpellDamageBonusTaken(GetCaster(), GetSpellInfo(), 10000,
            SPELL_DIRECT_DAMAGE)) / 10000.0f;
        _neutralHit = MysticEnchants::SerpentForm::NeutralHit(GetHitDamage(), taken,
            MysticEnchants::SerpentForm::TargetDoneMultiplier(GetCaster()->ToPlayer(), target, GetSpellInfo()));
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (!_landed || !target)
            return;

        _landed = false;
        if (target->IsAlive())
            MysticEnchants::SerpentForm::BurstDeadlyPoison(player, target);

        MysticEnchants::SerpentForm::Splash(player, target, GetSpellInfo(), _neutralHit);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_serpent_form_fury::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_serpent_form_fury::HandleHit);
        AfterHit += SpellHitFn(spell_custom_serpent_form_fury::HandleAfterHit);
    }

    bool _landed = false;
    float _neutralHit = 0.0f;
};

// 228267 - Venomous Fury on another target: the passed value times this target's own taken modifiers, read as Venomous
// Fury itself. The splash's own hit and crit rolls apply.
class spell_custom_serpent_form_splash : public SpellScript
{
    PrepareSpellScript(spell_custom_serpent_form_splash);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::SerpentForm::SPELL_VENOMOUS_FURY });
    }

    void HandleHit()
    {
        Unit* victim = GetHitUnit();
        int32 const passed = GetSpellValue()->EffectBasePoints[EFFECT_0];
        if (victim && passed > 0)
            SetHitDamage(int32(victim->SpellDamageBonusTaken(GetCaster(),
                sSpellMgr->AssertSpellInfo(MysticEnchants::SerpentForm::SPELL_VENOMOUS_FURY), uint32(passed),
                SPELL_DIRECT_DAMAGE)));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_serpent_form_splash::HandleHit);
    }
};

// 228268 - Venomous Fury, the Deadly Poison burst: the passed value times the target's taken modifiers and the rogue's
// health clause (Executioner), which the poison's own ticks read live and which this row, of no family, does not get.
class spell_custom_serpent_form_burst : public SpellScript
{
    PrepareSpellScript(spell_custom_serpent_form_burst);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ RogueData::SPELL_DEADLY_POISON });
    }

    void HandleHit()
    {
        Unit* victim = GetHitUnit();
        int32 const passed = GetSpellValue()->EffectBasePoints[EFFECT_0];
        if (!victim || passed <= 0)
            return;

        SpellInfo const* poison = sSpellMgr->AssertSpellInfo(RogueData::SPELL_DEADLY_POISON);
        SetHitDamage(int32(float(victim->SpellDamageBonusTaken(GetCaster(), poison, uint32(passed), DOT)) *
            Rogue::GetHealthClauseMultiplier(GetCaster(), victim, poison)));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_serpent_form_burst::HandleHit);
    }
};

void AddSC_custom_enchant_serpent_form()
{
    MysticEnchants::FormGate::Register({ MysticEnchants::SerpentForm::SPELL_SERPENT_FORM_AURA,
        &MysticEnchants::SerpentForm::IsFormActive, MysticEnchants::SerpentForm::SPELL_SERPENT_FORM });
    RegisterSpellScript(spell_custom_serpent_form_enchant);
    RegisterSpellScript(spell_custom_serpent_form_ability);
    RegisterSpellScript(spell_custom_serpent_form_fury);
    RegisterSpellScript(spell_custom_serpent_form_splash);
    RegisterSpellScript(spell_custom_serpent_form_burst);
}

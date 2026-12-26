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

// Custom: classless enchants W2, Twilight Paragon: the scripts (EnchantTwilightParagon.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantTwilightParagon.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 226680 - Twilight Paragon, the slotted enchant: Paragon of Light and Paragon of Darkness go with it. It is taken off
// by an unslot, a build swap and the logout.
class spell_custom_twilight_paragon_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_twilight_paragon_aura);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::TwilightParagon::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_twilight_paragon_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226681 - clause 1: a direct Holy hit of the owner's Smite, Holy Fire or Penance bolt adds a stack of Paragon of
// Light; one of Exorcism spends them. The row is family 0 (Exorcism is a Paladin spell); the ids are checked here.
class spell_custom_twilight_paragon_engine : public AuraScript
{
    PrepareAuraScript(spell_custom_twilight_paragon_engine);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::TwilightParagon::SPELL_PARAGON_OF_LIGHT,
            MysticEnchants::TwilightParagon::SPELL_PARAGON_OF_DARKNESS,
            MysticEnchants::TwilightParagon::SPELL_TWILIGHT_EXORCISM });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        return spellInfo && eventInfo.GetActor() == GetUnitOwner() && eventInfo.GetActionTarget() &&
               MysticEnchants::TwilightParagon::Counts(MysticEnchants::OriginalOf(spellInfo->Id),
                                                       spell && spell->IsTriggered());
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        if (MysticEnchants::TwilightParagon::SpendsLight(MysticEnchants::OriginalOf(eventInfo.GetSpellInfo()->Id)))
            MysticEnchants::TwilightParagon::SpendLight(caster, eventInfo.GetActionTarget());
        else
            MysticEnchants::TwilightParagon::AddLight(caster);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_twilight_paragon_engine::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_twilight_paragon_engine::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 226684 - Twilight Exorcism: the hit is multiplied by the stacks spent, passed in effect 2's value. OnHit runs after
// the done and taken bonuses and before the crit, so the crit multiplies the whole of it.
class spell_custom_twilight_paragon_exorcism : public SpellScript
{
    PrepareSpellScript(spell_custom_twilight_paragon_exorcism);

    void HandleHit()
    {
        uint8 const stacks = MysticEnchants::TwilightParagon::SpentStacks(GetSpellValue()->EffectBasePoints[EFFECT_1]);
        SetHitDamage(GetHitDamage() * stacks);
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_twilight_paragon_exorcism::HandleHit);
    }
};

// 58381 - Mind Flay's damage tick, 49821 - Mind Sear's: during Paragon of Darkness each enemy a tick hits takes the
// extra Shadow + Holy hit (clause 2). Mind Flay's tick hits only the channel target; Mind Sear never hits it
// (spell_pri_mind_sear), so each enemy its tick hits counts. Second bindings beside the stock scripts.
class spell_custom_twilight_paragon_darkness : public SpellScript
{
    PrepareSpellScript(spell_custom_twilight_paragon_darkness);

    bool _hit = false;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::TwilightParagon::SPELL_TWILIGHT_FLAY,
            MysticEnchants::TwilightParagon::SPELL_TWILIGHT_SEAR });
    }

    // A reflected spell reaches AfterHit too, with the caster as its target.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_hit)
            MysticEnchants::TwilightParagon::OnDarknessTick(GetCaster(), GetHitUnit(),
                                                            MysticEnchants::OriginalOf(GetSpellInfo()->Id));
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_twilight_paragon_darkness::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_twilight_paragon_darkness::HandleAfterHit);
    }
};

void AddSC_custom_enchant_twilight_paragon()
{
    RegisterSpellScript(spell_custom_twilight_paragon_aura);
    RegisterSpellScript(spell_custom_twilight_paragon_engine);
    RegisterSpellScript(spell_custom_twilight_paragon_exorcism);
    RegisterSpellScript(spell_custom_twilight_paragon_darkness);
}

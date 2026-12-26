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

// Custom: classless enchants W3, Arcane Thunder Seer: the scripts (EnchantArcaneThunderSeer.h). Every effect is gated
// by MysticEnchants::IsClauseActive.

#include "EnchantArcaneThunderSeer.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 226740 - Arcane Thunder Seer, the slotted enchant: Arcane Thunder and Thunder Seer go with it. It is taken off by an
// unslot, a build swap and the logout; death takes the buffs off by itself.
class spell_custom_arcane_thunder_seer_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_arcane_thunder_seer_aura);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::ArcaneThunderSeer::SPELL_ARCANE_THUNDER);
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::ArcaneThunderSeer::SPELL_THUNDER_SEER);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_arcane_thunder_seer_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 7268, 226322 - Arcane Missile and Shadow Missile (Disciple of Arugal): each hit of the player's own missile on an
// enemy adds a stack of Arcane Thunder (clause 1). The missiles are triggered by the channel, so no proc row sees them.
class spell_custom_arcane_thunder_seer_missile : public SpellScript
{
    PrepareSpellScript(spell_custom_arcane_thunder_seer_missile);

    bool _hit = false;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ArcaneThunderSeer::SPELL_ARCANE_THUNDER });
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_hit || !caster || !target || caster == target || !caster->IsPlayer() ||
            !MysticEnchants::ArcaneThunderSeer::BuildsThunder(MysticEnchants::OriginalOf(GetSpellInfo()->Id)) ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_ARCANE_THUNDER_SEER,
                MysticEnchants::ArcaneThunderSeer::CLAUSE_THUNDER))
            return;

        // A cast on the buff already there adds a stack (up to 5) and refreshes it.
        caster->CastSpell(caster, MysticEnchants::ArcaneThunderSeer::SPELL_ARCANE_THUNDER, true);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_arcane_thunder_seer_missile::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_arcane_thunder_seer_missile::HandleAfterHit);
    }
};

// 226741 - Arcane Thunder: its spell_proc row fires once per finished harmful spell cast (phase CAST, not triggered).
// A cast that is or counts as Lightning Bolt or Chain Lightning spends every stack; its damage already took them at the
// launch (Unit::SpellPctDamageModsDone, before the CAST phase). A Lightning Bolt that spends them adds a stack of
// Thunder Seer (clause 2). The buff is spent even with clause 1 off: the bonus was not given then, and the buff must
// not outlive its clause.
class spell_custom_arcane_thunder_seer_spend : public AuraScript
{
    PrepareAuraScript(spell_custom_arcane_thunder_seer_spend);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ArcaneThunderSeer::SPELL_THUNDER_SEER });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo &&
            MysticEnchants::ArcaneThunderSeer::SpendsThunder(MysticEnchants::OriginalOf(spellInfo->Id));
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* target = GetTarget();
        bool const thunderActive = MysticEnchants::IsClauseActive(target,
            MysticEnchants::ENCHANT_ARCANE_THUNDER_SEER, MysticEnchants::ArcaneThunderSeer::CLAUSE_THUNDER);
        bool const grantsSeer = thunderActive &&
            MysticEnchants::ArcaneThunderSeer::GrantsSeer(MysticEnchants::OriginalOf(eventInfo.GetSpellInfo()->Id)) &&
            MysticEnchants::IsClauseActive(target, MysticEnchants::ENCHANT_ARCANE_THUNDER_SEER,
                MysticEnchants::ArcaneThunderSeer::CLAUSE_SEER);

        Remove();

        // A cast on the buff already there adds a stack (up to 3) and refreshes it.
        if (grantsSeer)
            target->CastSpell(target, MysticEnchants::ArcaneThunderSeer::SPELL_THUNDER_SEER, true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_arcane_thunder_seer_spend::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_arcane_thunder_seer_spend::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 5143, 226321 - Arcane Missiles and Shadow Missiles (Disciple of Arugal): the channel's length and missile interval
// took the Thunder Seer cut inside the cast (MysticEnchants::ArcaneThunderSeer::CutChannel, three core sites); the
// cast spends the buff by the same test. Missile Barrage is spent by its own proc row, so both go with one channel.
class spell_custom_arcane_thunder_seer_channel : public SpellScript
{
    PrepareSpellScript(spell_custom_arcane_thunder_seer_channel);

    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        if (!caster || MysticEnchants::ArcaneThunderSeer::ChannelKeptPctOf(caster, GetSpellInfo()) >=
            MysticEnchants::ArcaneThunderSeer::FULL_CHANNEL_PCT)
            return;

        caster->RemoveAurasDueToSpell(MysticEnchants::ArcaneThunderSeer::SPELL_THUNDER_SEER);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_custom_arcane_thunder_seer_channel::HandleAfterCast);
    }
};

void AddSC_custom_enchant_arcane_thunder_seer()
{
    RegisterSpellScript(spell_custom_arcane_thunder_seer_aura);
    RegisterSpellScript(spell_custom_arcane_thunder_seer_missile);
    RegisterSpellScript(spell_custom_arcane_thunder_seer_spend);
    RegisterSpellScript(spell_custom_arcane_thunder_seer_channel);
}

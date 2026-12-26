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

// Custom: classless enchants W2, Astral Bomber: the scripts (EnchantAstralBomber.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAstralBomber.h"
#include "EnchantEclipse.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

namespace
{
    // A taught spell is cast only while its clause is usable (Astral Flare needs Starfire, Astral Plasma Starsurge).
    SpellCastResult CheckAstralBomberClause(Unit* caster, uint32 spellId)
    {
        uint8 const clause = MysticEnchants::AstralBomber::ClauseOfTaught(spellId);
        return clause && MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_ASTRAL_BOMBER, clause)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }
}

// 226601 - Astral Flare: Starfire as Fire and Arcane. Its hit casts its own cleave, as Starfire's hit casts 200337
// (spell_dru_starfire_cleave); the cleave counts as 200337, not as Starfire, so it never triggers Eclipse.
class spell_custom_astral_flare : public SpellScript
{
    PrepareSpellScript(spell_custom_astral_flare);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::AstralBomber::SPELL_ASTRAL_FLARE_CLEAVE });
    }

    SpellCastResult HandleCheckCast()
    {
        return CheckAstralBomberClause(GetCaster(), GetSpellInfo()->Id);
    }

    void HandleAfterHit()
    {
        if (Unit* target = GetHitUnit())
            GetCaster()->CastSpell(target, MysticEnchants::AstralBomber::SPELL_ASTRAL_FLARE_CLEAVE,
                TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_astral_flare::HandleCheckCast);
        AfterHit += SpellHitFn(spell_custom_astral_flare::HandleAfterHit);
    }
};

// 226602 - Astral Plasma: Starsurge as Fire and Arcane, its own cooldown. spell_dru_starsurge is bound beside this one
// for the Starweaver and Moonfury capstones.
class spell_custom_astral_plasma : public SpellScript
{
    PrepareSpellScript(spell_custom_astral_plasma);

    SpellCastResult HandleCheckCast()
    {
        return CheckAstralBomberClause(GetCaster(), GetSpellInfo()->Id);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_astral_plasma::HandleCheckCast);
    }
};

// 226604 - Astral Bomber, clause 3. Its spell_proc row is every direct Fire hit (family 0, phase HIT): a Fireball or
// Fire Blast hit enters Lunar Eclipse on the Eclipse talent's rules (MysticEnchants::Eclipse::TryTrigger: the talent,
// one side at a time, each side once per 30 s, Balance of Power). A Fireball tick is periodic and never reaches it.
class spell_custom_astral_bomber_lunar : public AuraScript
{
    PrepareAuraScript(spell_custom_astral_bomber_lunar);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        if (!spellInfo || eventInfo.GetActor() != owner)
            return false;

        uint32 const original = MysticEnchants::OriginalOf(spellInfo->GetFirstRankSpell()->Id);
        return MysticEnchants::AstralBomber::EntersLunar(original) &&
            MysticEnchants::IsClauseActive(owner, MysticEnchants::ENCHANT_ASTRAL_BOMBER,
                MysticEnchants::AstralBomber::CLAUSE_LUNAR);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::Eclipse::TryTrigger(GetTarget(), MysticEnchants::Eclipse::Side::Lunar);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_astral_bomber_lunar::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_astral_bomber_lunar::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

void AddSC_custom_enchant_astral_bomber()
{
    RegisterSpellScript(spell_custom_astral_flare);
    RegisterSpellScript(spell_custom_astral_plasma);
    RegisterSpellScript(spell_custom_astral_bomber_lunar);
}

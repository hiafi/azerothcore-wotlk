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

// Custom: classless enchants W2, Winter Solstice: the scripts (EnchantWinterSolstice.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantWinterSolstice.h"
#include "EngagementMechanics.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <list>

namespace
{
    // The spell a direct hit counts as: a taught twin (Astral Plasma) counts as its original.
    MysticEnchants::WinterSolstice::HitRole RoleOfHit(SpellInfo const* spellInfo)
    {
        return MysticEnchants::WinterSolstice::RoleOf(MysticEnchants::OriginalOf(spellInfo->GetFirstRankSpell()->Id));
    }

    // A Fingers of Frost gain of `earned` charges, capped at 2. The cast of 74396 is the gain every other source makes
    // (Fingers of Death and anything else that watches it reacts) and sets the charges to 2; fewer earned charges are
    // then set back to what was held plus what was earned. The talent is the clause's requirement.
    void GainFingersOfFrost(Unit* caster, uint8 earned)
    {
        using namespace MysticEnchants::WinterSolstice;
        if (!earned)
            return;

        Aura const* held = caster->GetAura(SPELL_FINGERS_OF_FROST_CHARGES);
        uint8 const after = ChargesAfterGain(held ? held->GetCharges() : 0, earned);
        caster->CastSpell(caster, SPELL_FINGERS_OF_FROST_CHARGES, true);
        if (Aura* fingers = caster->GetAura(SPELL_FINGERS_OF_FROST_CHARGES))
            if (fingers->GetCharges() > after)
                fingers->SetCharges(after);
    }
}

// 226640 - Winter Solstice, the slotted enchant. Its spell_proc row is every direct spell hit (family 0, phase HIT, no
// triggered cast): a Frostbolt or Ice Lance hit adds a stack of Winter Sky; a Starsurge hit on a living enemy spends
// every stack for a Comet and, with the Fingers of Frost talent (clause 2), one Fingers of Frost charge per two stacks.
// Its removal (an unslot, a build swap, the logout) takes Winter Sky away.
class spell_custom_winter_solstice_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_winter_solstice_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::WinterSolstice::SPELL_WINTER_SKY,
            MysticEnchants::WinterSolstice::SPELL_COMET,
            MysticEnchants::WinterSolstice::SPELL_FINGERS_OF_FROST_CHARGES });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        using namespace MysticEnchants::WinterSolstice;
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* target = eventInfo.GetActionTarget();
        Unit* caster = GetTarget();
        if (!spellInfo || !target || target == caster)
            return false;

        switch (RoleOfHit(spellInfo))
        {
            case HitRole::Builder:
                break;
            case HitRole::Spender:
                // A Starsurge that killed its target keeps the stacks for the next one.
                if (!target->IsAlive() || !caster->HasAura(SPELL_WINTER_SKY))
                    return false;
                break;
            default:
                return false;
        }

        return MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_WINTER_SOLSTICE, CLAUSE_COMET);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        using namespace MysticEnchants::WinterSolstice;
        PreventDefaultAction();
        Unit* caster = GetTarget();
        if (RoleOfHit(eventInfo.GetSpellInfo()) == HitRole::Builder)
        {
            caster->CastSpell(caster, SPELL_WINTER_SKY, true);
            return;
        }

        Aura* sky = caster->GetAura(SPELL_WINTER_SKY);
        if (!sky)
            return;

        uint8 const stacks = StacksSpent(sky->GetStackAmount());
        sky->Remove();
        if (!stacks)
            return;

        caster->CastCustomSpell(SPELL_COMET, SPELLVALUE_BASE_POINT2, stacks, eventInfo.GetActionTarget(),
            TRIGGERED_FULL_MASK);
        if (MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_WINTER_SOLSTICE, CLAUSE_FINGERS))
            GainFingersOfFrost(caster, ChargesEarned(stacks));
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::WinterSolstice::SPELL_WINTER_SKY);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_winter_solstice_aura::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_winter_solstice_aura::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_winter_solstice_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226642 - Comet: EFFECT_0 hits Starsurge's target, EFFECT_1 the other splash targets (Engagement) within 8 yards of
// it; both are one stack's damage times the stacks spent (EFFECT_2's cast value).
class spell_custom_winter_solstice_comet : public SpellScript
{
    PrepareSpellScript(spell_custom_winter_solstice_comet);

    void FilterSplash(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        Unit* main = GetExplTargetUnit();
        targets.remove_if([caster, main](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || unit == main || !Engagement::IsSplashTarget(unit, caster, main);
        });
    }

    void HandleDamage(SpellEffIndex /*effIndex*/)
    {
        SetHitDamage(MysticEnchants::WinterSolstice::CometDamage(GetHitDamage(),
            GetSpellValue()->EffectBasePoints[EFFECT_2]));
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_winter_solstice_comet::FilterSplash,
            EFFECT_1, TARGET_UNIT_DEST_AREA_ENEMY);
        OnEffectHitTarget += SpellEffectFn(spell_custom_winter_solstice_comet::HandleDamage, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
        OnEffectHitTarget += SpellEffectFn(spell_custom_winter_solstice_comet::HandleDamage, EFFECT_1,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

void AddSC_custom_enchant_winter_solstice()
{
    RegisterSpellScript(spell_custom_winter_solstice_aura);
    RegisterSpellScript(spell_custom_winter_solstice_comet);
}

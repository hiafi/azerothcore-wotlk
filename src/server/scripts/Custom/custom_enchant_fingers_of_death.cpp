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

// Custom: classless enchants W1, Fingers of Death: the scripts (EnchantFingersOfDeath.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantFingersOfDeath.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace MysticEnchants;
using namespace MysticEnchants::FingersOfDeath;

namespace
{
    // Sets the charges to 2 for the full 15 s. It runs for every gain and refresh of Fingers of Frost, twice for one
    // on the talent's path (74396 and 44544 both fire), so it only ever sets, never adds.
    void GrantCharges(Unit* unit)
    {
        if (!IsClauseActive(unit, ENCHANT_FINGERS_OF_DEATH, CLAUSE_LANCE))
            return;

        Aura* charges = unit->GetAura(SPELL_FINGERS_OF_DEATH_CHARGES);
        if (!charges)
            charges = unit->AddAura(SPELL_FINGERS_OF_DEATH_CHARGES, unit);

        if (!charges)
            return;

        charges->SetStackAmount(GRANTED_CHARGES);
        charges->RefreshDuration();
        charges->SetNeedClientUpdateForTargets();
    }
}

// 226480 - Fingers of Death, the slotted enchant: the charges and Hungering Touch go with it. It is taken off by an
// unslot, a build swap and the logout.
class spell_custom_fingers_of_death_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_fingers_of_death_aura);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_FINGERS_OF_DEATH_CHARGES);
        GetTarget()->RemoveAurasDueToSpell(SPELL_HUNGERING_TOUCH);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_fingers_of_death_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 74396 - Fingers of Frost, the charges: every gain (a new aura) and every refresh (a cast on the aura already there:
// the talent's 12% roll, Blizzard, Frozen Orb, Improved Cone of Cold, Water Elemental, Ice Lash's refill) is an apply
// or a reapply. Its own script (spell_mage_fingers_of_frost) stays as it is.
class spell_custom_fingers_of_death_grant : public AuraScript
{
    PrepareAuraScript(spell_custom_fingers_of_death_grant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_FINGERS_OF_DEATH_CHARGES });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GrantCharges(GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_fingers_of_death_grant::HandleApply, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

// 44544 - Fingers of Frost, the talent's proc: when 74396 is already there it sets its charges and duration directly
// (Aura::HandleAuraSpecificMods), which runs no hook on 74396, so the grant hooks this aura's apply and reapply too.
class spell_custom_fingers_of_death_grant_talent : public AuraScript
{
    PrepareAuraScript(spell_custom_fingers_of_death_grant_talent);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_FINGERS_OF_DEATH_CHARGES });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GrantCharges(GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_fingers_of_death_grant_talent::HandleApply, EFFECT_0,
            SPELL_AURA_ABILITY_IGNORE_AURASTATE, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

// 30455 - Ice Lance: a cast with a charge spends one and launches a Shadow Lance at the target, and with Vampiric Touch
// (clause 2) adds a stack of Hungering Touch. Fingers of Frost is spent or kept by the cast itself (its proc row);
// nothing here reads or changes it.
class spell_custom_fingers_of_death_ice_lance : public SpellScript
{
    PrepareSpellScript(spell_custom_fingers_of_death_ice_lance);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_FINGERS_OF_DEATH_CHARGES, SPELL_SHADOW_LANCE, SPELL_HUNGERING_TOUCH });
    }

    void HandleAfterCast()
    {
        Unit* caster = GetCaster();
        Unit* target = GetExplTargetUnit();
        if (GetSpell()->IsTriggered() || !target || OriginalOf(GetSpellInfo()->Id) != SPELL_ICE_LANCE ||
            !IsClauseActive(caster, ENCHANT_FINGERS_OF_DEATH, CLAUSE_LANCE))
            return;

        Aura* charges = caster->GetAura(SPELL_FINGERS_OF_DEATH_CHARGES);
        if (!charges)
            return;

        if (uint8 const left = ChargesAfterSpend(charges->GetStackAmount()))
        {
            charges->SetStackAmount(left);
            charges->SetNeedClientUpdateForTargets();
        }
        else
            charges->Remove();

        caster->CastSpell(target, SPELL_SHADOW_LANCE, true);
        if (IsClauseActive(caster, ENCHANT_FINGERS_OF_DEATH, CLAUSE_VAMPIRIC_TOUCH))
            caster->CastSpell(caster, SPELL_HUNGERING_TOUCH, true);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_custom_fingers_of_death_ice_lance::HandleAfterCast);
    }
};

// 34914 - Vampiric Touch: Hungering Touch's modifier was read when the damage over time went on (it is applied at
// once, before AfterCast), so every tick of this Vampiric Touch keeps it. The cast takes the buff away.
class spell_custom_fingers_of_death_vampiric_touch : public SpellScript
{
    PrepareSpellScript(spell_custom_fingers_of_death_vampiric_touch);

    void HandleAfterCast()
    {
        GetCaster()->RemoveAurasDueToSpell(SPELL_HUNGERING_TOUCH);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_custom_fingers_of_death_vampiric_touch::HandleAfterCast);
    }
};

void AddSC_custom_enchant_fingers_of_death()
{
    RegisterSpellScript(spell_custom_fingers_of_death_aura);
    RegisterSpellScript(spell_custom_fingers_of_death_grant);
    RegisterSpellScript(spell_custom_fingers_of_death_grant_talent);
    RegisterSpellScript(spell_custom_fingers_of_death_ice_lance);
    RegisterSpellScript(spell_custom_fingers_of_death_vampiric_touch);
}

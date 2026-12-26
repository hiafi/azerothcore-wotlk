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

// Custom: classless enchants W2, Prophet of Wrath: the hook functions called from other files
// (EnchantProphetOfWrath.h).

#include "EnchantProphetOfWrath.h"
#include "MysticEnchants.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::ProphetOfWrath
{
    static Aura* IlluminationOf(Unit* unit)
    {
        Aura* illumination = unit->GetAura(SPELL_DIVINE_ILLUMINATION, unit->GetGUID());
        return illumination && !illumination->IsRemoved() ? illumination : nullptr;
    }

    bool IsWindowOpen(Unit const* unit)
    {
        return unit && unit->IsPlayer() && unit->HasAura(SPELL_DIVINE_ILLUMINATION, unit->GetGUID()) &&
            IsClauseActive(unit, ENCHANT_PROPHET_OF_WRATH, CLAUSE_WINDOW);
    }

    void OpenWindow(Unit* unit)
    {
        if (!IsWindowOpen(unit))
            return;

        Aura const* illumination = IlluminationOf(unit);
        if (!illumination)
            return;

        Aura* window = unit->GetAura(SPELL_PROPHET_OF_WRATH_WINDOW, unit->GetGUID());
        if (!window)
            window = unit->AddAura(SPELL_PROPHET_OF_WRATH_WINDOW, unit);

        if (!window)
            return;

        // The buff keeps Divine Illumination's time, lengthened or not.
        window->SetMaxDuration(illumination->GetMaxDuration());
        window->SetDuration(illumination->GetDuration());
    }

    void CloseWindow(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_PROPHET_OF_WRATH_WINDOW);
    }

    void ExtendIllumination(Unit* unit)
    {
        if (!IsWindowOpen(unit))
            return;

        Aura* illumination = IlluminationOf(unit);
        if (!illumination)
            return;

        int32 const extend = ExtensionMs(illumination->GetMaxDuration(), illumination->CalcMaxDuration(unit));
        if (extend <= 0)
            return;

        illumination->SetMaxDuration(illumination->GetMaxDuration() + extend);
        illumination->SetDuration(illumination->GetDuration() + extend);
        OpenWindow(unit);
    }

    float AddedSchoolMultiplier(Unit const* caster, Unit const* victim, SpellInfo const* spellInfo)
    {
        if (!caster || !victim || !spellInfo)
            return 1.0f;

        uint32 const own = spellInfo->GetSchoolMask();
        // As Unit::SpellPctDamageModsDone: no weapon-bound aura, and the spell's own attribute 6 rules.
        float const done = caster->GetTotalAuraMultiplier(SPELL_AURA_MOD_DAMAGE_PERCENT_DONE,
            [caster, spellInfo, own](AuraEffect const* aurEff)
            {
                return IsAddedSchoolBonus(uint32(aurEff->GetMiscValue()), own) &&
                    aurEff->GetSpellInfo()->EquippedItemClass == -1 &&
                    spellInfo->ValidateAttribute6SpellDamageMods(caster, aurEff, false);
            });
        float const taken = victim->GetTotalAuraMultiplier(SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN,
            [own](AuraEffect const* aurEff)
            {
                return IsAddedSchoolBonus(uint32(aurEff->GetMiscValue()), own);
            });
        return done * taken;
    }

    float CritDamageBonusPct(Unit const* caster, SpellInfo const* spellInfo)
    {
        if (!caster || !spellInfo || !caster->IsPlayer() ||
            (spellInfo->GetSchoolMask() & (SCHOOL_MASK_ARCANE | SCHOOL_MASK_HOLY)))
            return 0.0f;

        if (!NeedsCritDamageHook(OriginalOf(spellInfo->Id), spellInfo->GetSchoolMask()))
            return 0.0f;

        AuraEffect const* window = caster->GetAuraEffect(SPELL_PROPHET_OF_WRATH_WINDOW, EFFECT_0);
        return window ? float(window->GetAmount()) : 0.0f;
    }
}

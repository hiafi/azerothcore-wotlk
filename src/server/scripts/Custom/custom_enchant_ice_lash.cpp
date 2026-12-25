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

// Custom: classless enchants P1, Ice Lash: the scripts (EnchantIceLash.h). Every effect is gated by
// MysticEnchants::IsClauseActive. The guaranteed crit is IceLash::ApplyCritChance in Unit::SpellDoneCritChance.

#include "EnchantIceLash.h"
#include "Generated/ShamanData.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "ShamanMechanics.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226361 - Ice Lash. The charges are refilled at the cast, whether or not it hits: nothing was spent.
class spell_custom_ice_lash : public SpellScript
{
    PrepareSpellScript(spell_custom_ice_lash);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ IceLash::SPELL_ICE_LASH_AURA, IceLash::SPELL_FINGERS_OF_FROST });
    }

    void HandleOnCast()
    {
        _refill = IceLash::HasFingersOfFrost(GetCaster());
    }

    void HandleHit()
    {
        Unit* caster = GetCaster();
        if (!IsClauseActive(caster, ENCHANT_ICE_LASH, IceLash::CLAUSE_ICE_LASH))
            return;

        if (AuraEffect const* bonus = caster->GetAuraEffect(IceLash::SPELL_ICE_LASH_AURA, EFFECT_0))
            SetHitDamage(IceLash::HitDamage(GetHitDamage(),
                Shaman::GetActiveImbue(caster) == ShamanData::SPELL_FROSTBRAND_WEAPON, bonus->GetAmount()));
    }

    // A new cast of the buff puts it back to its full charges and duration.
    void HandleAfterCast()
    {
        if (_refill)
            GetCaster()->CastSpell(GetCaster(), IceLash::SPELL_FINGERS_OF_FROST, true);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_ice_lash::HandleOnCast);
        OnHit += SpellHitFn(spell_custom_ice_lash::HandleHit);
        AfterCast += SpellCastFn(spell_custom_ice_lash::HandleAfterCast);
    }

    bool _refill = false;
};

void AddSC_custom_enchant_ice_lash()
{
    RegisterSpellScript(spell_custom_ice_lash);
}

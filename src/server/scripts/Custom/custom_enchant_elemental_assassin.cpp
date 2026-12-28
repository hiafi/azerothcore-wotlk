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

// Custom: classless enchants W6, Elemental Assassin: the scripts (EnchantElementalAssassin.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantElementalAssassin.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellScript.h"

// 227370 - Elemental Assassin, the slotted enchant. Its blades and buff do not outlive it.
class spell_custom_elemental_assassin_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_elemental_assassin_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ElementalAssassin::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_elemental_assassin_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227371-227373 - Elemental Blade. One aura cannot mask two families, so each blade (Stormstrike, family 11) puts on
// its Backstab half (family 8) with itself and takes it off with itself: expiry, death, cancel, the enchant's removal.
// A refresh is not a REAL apply, and the half has no duration, so it stays exactly as long as the blade.
class spell_custom_elemental_blade : public AuraScript
{
    PrepareAuraScript(spell_custom_elemental_blade);

    bool Validate(SpellInfo const* spellInfo) override
    {
        return ValidateSpellInfo({ MysticEnchants::ElementalAssassin::BackstabHalfOf(spellInfo->Id) });
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ElementalAssassin::OnBladeChanged(GetTarget(), GetId(), true);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ElementalAssassin::OnBladeChanged(GetTarget(), GetId(), false);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_elemental_blade::HandleApply, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_elemental_blade::HandleRemove, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

// 8042 Earth Shock, 8050 Flame Shock, 8056 Frost Shock (and any twin, by OriginalOf): a binding beside the stock
// scripts. The player's own cast (never a triggered copy) spends Elemental Assassin before its effects, so its direct
// hit is raised (OnHit, after the done and taken bonuses, before the crit) and its aura on the target lasts longer
// (AfterHit); once cast it grants the shock's Elemental Blade.
class spell_custom_elemental_assassin_shock : public SpellScript
{
    PrepareSpellScript(spell_custom_elemental_assassin_shock);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ElementalAssassin::SPELL_BLADE_NATURE,
            MysticEnchants::ElementalAssassin::SPELL_BLADE_FIRE, MysticEnchants::ElementalAssassin::SPELL_BLADE_FROST,
            MysticEnchants::ElementalAssassin::SPELL_ELEMENTAL_ASSASSIN_BUFF });
    }

    void HandleBeforeCast()
    {
        _empowered = MysticEnchants::ElementalAssassin::TakeEmpower(GetCaster()->ToPlayer(),
            MysticEnchants::OriginalOf(GetSpellInfo()->Id), GetSpell()->IsTriggered(), _damagePct, _extraSec);
    }

    void HandleAfterCast()
    {
        MysticEnchants::ElementalAssassin::GrantBlade(GetCaster()->ToPlayer(),
            MysticEnchants::OriginalOf(GetSpellInfo()->Id), GetSpell()->IsTriggered());
    }

    void HandleHit()
    {
        if (_empowered && GetHitDamage() > 0)
            SetHitDamage(MysticEnchants::ElementalAssassin::EmpoweredHit(GetHitDamage(), _damagePct));
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_empowered || !caster || !target || target == caster)
            return;

        Aura* aura = GetHitAura();
        if (!aura)
            aura = target->GetAura(GetSpellInfo()->Id, caster->GetGUID());
        if (!aura || aura->GetCasterGUID() != caster->GetGUID())
            return;

        int32 const duration = MysticEnchants::ElementalAssassin::ExtendedDuration(aura->GetDuration(), _extraSec);
        if (duration == aura->GetDuration())
            return;

        if (duration > aura->GetMaxDuration())
            aura->SetMaxDuration(duration);
        aura->SetDuration(duration);
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_custom_elemental_assassin_shock::HandleBeforeCast);
        AfterCast += SpellCastFn(spell_custom_elemental_assassin_shock::HandleAfterCast);
        OnHit += SpellHitFn(spell_custom_elemental_assassin_shock::HandleHit);
        AfterHit += SpellHitFn(spell_custom_elemental_assassin_shock::HandleAfterHit);
    }

    bool _empowered = false;
    int32 _damagePct = 0;
    int32 _extraSec = 0;
};

// 53 - Backstab (and any twin, by OriginalOf): a binding beside spell_rog_backstab_subtlety. A landed Backstab on an
// enemy (AfterHit runs only for a unit that was hit) grants Elemental Assassin.
class spell_custom_elemental_assassin_backstab : public SpellScript
{
    PrepareSpellScript(spell_custom_elemental_assassin_backstab);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ElementalAssassin::SPELL_ELEMENTAL_ASSASSIN_BUFF });
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (player && target && target != player &&
            MysticEnchants::OriginalOf(GetSpellInfo()->Id) == MysticEnchants::ElementalAssassin::SPELL_BACKSTAB)
            MysticEnchants::ElementalAssassin::OnBackstabHit(player, GetSpell()->IsTriggered());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_elemental_assassin_backstab::HandleAfterHit);
    }
};

void AddSC_custom_enchant_elemental_assassin()
{
    RegisterSpellScript(spell_custom_elemental_assassin_enchant);
    RegisterSpellScript(spell_custom_elemental_blade);
    RegisterSpellScript(spell_custom_elemental_assassin_shock);
    RegisterSpellScript(spell_custom_elemental_assassin_backstab);
}

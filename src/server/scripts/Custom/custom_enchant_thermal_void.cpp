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

// Custom: classless enchants W11, Thermal Void: the scripts (EnchantThermalVoid.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "AllSpellScript.h"
#include "EnchantThermalVoid.h"
#include "EngagementMechanics.h"
#include "Player.h"
#include "PlayerScript.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <list>

// 228320 - Thermal Void, the slotted enchant. The armor, the storm and Clad in Frost do not outlive it.
class spell_custom_thermal_void : public AuraScript
{
    PrepareAuraScript(spell_custom_thermal_void);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ThermalVoid::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_thermal_void::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 228321 - the cloth's extra armor. ThermalVoid::Sync puts it on, changes it and takes it off.
class spell_custom_thermal_void_armor : public AuraScript
{
    PrepareAuraScript(spell_custom_thermal_void_armor);

    void CalculateAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        amount = MysticEnchants::ThermalVoid::WantedClothArmor(GetUnitOwner()->ToPlayer());
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_thermal_void_armor::CalculateAmount, EFFECT_0,
            SPELL_AURA_MOD_RESISTANCE_EXCLUSIVE);
    }
};

// 228322 - Snowstorm: each second the hit around the player.
class spell_custom_thermal_void_snowstorm : public AuraScript
{
    PrepareAuraScript(spell_custom_thermal_void_snowstorm);

    void HandleTick(AuraEffect const* /*aurEff*/)
    {
        PreventDefaultAction();

        // What it needs is gone: ThermalVoid::Sync ends it on this update.
        Unit* target = GetTarget();
        if (MysticEnchants::ThermalVoid::IsReady(target, MysticEnchants::ThermalVoid::CLAUSE_STORM))
            target->CastSpell(target, MysticEnchants::ThermalVoid::SPELL_SNOWSTORM_HIT, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_thermal_void_snowstorm::HandleTick, EFFECT_0,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 228323 - Snowstorm's damage: only enemies in combat with the player or the group, so it never pulls a pack standing
// nearby.
class spell_custom_thermal_void_snowstorm_hit : public SpellScript
{
    PrepareSpellScript(spell_custom_thermal_void_snowstorm_hit);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Player* player = GetCaster()->ToPlayer();
        targets.remove_if([player](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !Engagement::IsEngagedWithOwnerOrGroup(unit, player);
        });
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(
            spell_custom_thermal_void_snowstorm_hit::FilterTargets, EFFECT_0, TARGET_UNIT_SRC_AREA_ENEMY);
    }
};

// 228325 - Frost Blast, beside Frost Shock's scripts. A miss, a resist or an immune target gives nothing.
class spell_custom_thermal_void_frost_blast : public SpellScript
{
    PrepareSpellScript(spell_custom_thermal_void_frost_blast);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::ThermalVoid::IsReady(GetCaster(),
            MysticEnchants::ThermalVoid::CLAUSE_FROST_BLAST) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_landed && GetHitUnit() && !GetSpell()->IsTriggered())
            MysticEnchants::ThermalVoid::OnFrostBlastHit(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_thermal_void_frost_blast::HandleCheckCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_thermal_void_frost_blast::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_thermal_void_frost_blast::HandleAfterHit);
    }

    bool _landed = false;
};

// 11426 - Ice Barrier: a binding beside spell_mage_ice_barrier (whose CheckCast allows the recast) and
// spell_mage_ice_barrier_aura. A recast refreshes the aura with a fresh amount; the larger of the two stays.
class spell_custom_thermal_void_ice_barrier : public SpellScript
{
    PrepareSpellScript(spell_custom_thermal_void_ice_barrier);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    AuraEffect* GetBarrier()
    {
        return GetCaster()->GetAuraEffect(MysticEnchants::ThermalVoid::SPELL_ICE_BARRIER, EFFECT_0,
            GetCaster()->GetGUID());
    }

    void HandleBeforeHit(SpellMissInfo /*missInfo*/)
    {
        AuraEffect const* barrier = GetBarrier();
        _left = MysticEnchants::ThermalVoid::MayRecastBarrier(GetCaster(), barrier) ? barrier->GetAmount() : 0;
    }

    void HandleAfterHit()
    {
        AuraEffect* barrier = _left > 0 ? GetBarrier() : nullptr;
        if (!barrier)
            return;

        int32 const amount = MysticEnchants::ThermalVoid::BarrierAfterRecast(_left, barrier->GetAmount());
        if (amount != barrier->GetAmount())
            barrier->ChangeAmount(amount);
    }

    void HandleAfterCast()
    {
        if (!GetSpell()->IsTriggered())
            MysticEnchants::ThermalVoid::OnBarrierCast(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_thermal_void_ice_barrier::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_thermal_void_ice_barrier::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_thermal_void_ice_barrier::HandleAfterCast);
    }

    int32 _left = 0;
};

// Clad in Frost: once per cast, after it succeeded (Spell::_cast). A channel counts once, its ticks are triggered.
class custom_enchant_thermal_void_cast : public AllSpellScript
{
public:
    custom_enchant_thermal_void_cast()
        : AllSpellScript("custom_enchant_thermal_void_cast", { ALLSPELLHOOK_ON_CAST })
    {
    }

    void OnSpellCast(Spell* spell, Unit* caster, SpellInfo const* /*spellInfo*/, bool /*skipCheck*/) override
    {
        if (Player* player = caster ? caster->ToPlayer() : nullptr)
            MysticEnchants::ThermalVoid::OnSpellCast(player, spell);
    }
};

// No hook tells about a broken, repaired, swapped or destroyed item, so the state is compared on every update.
class custom_enchant_thermal_void_player : public PlayerScript
{
public:
    custom_enchant_thermal_void_player()
        : PlayerScript("custom_enchant_thermal_void_player", { PLAYERHOOK_ON_AFTER_UPDATE })
    {
    }

    void OnPlayerAfterUpdate(Player* player, uint32 /*diff*/) override
    {
        MysticEnchants::ThermalVoid::Sync(player);
    }
};

void AddSC_custom_enchant_thermal_void()
{
    RegisterSpellScript(spell_custom_thermal_void);
    RegisterSpellScript(spell_custom_thermal_void_armor);
    RegisterSpellScript(spell_custom_thermal_void_snowstorm);
    RegisterSpellScript(spell_custom_thermal_void_snowstorm_hit);
    RegisterSpellScript(spell_custom_thermal_void_frost_blast);
    RegisterSpellScript(spell_custom_thermal_void_ice_barrier);
    new custom_enchant_thermal_void_cast();
    new custom_enchant_thermal_void_player();
}

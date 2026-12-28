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

// Custom: classless enchants W6, Stormborn: the scripts (EnchantStormborn.h). Every effect is gated by
// MysticEnchants::IsClauseActive (inside the EnchantStormborn.cpp functions). Clause 3 listens to the shared
// Stormstrike hook; the others are second bindings beside the stock scripts.

#include "EnchantStormborn.h"
#include "EnchantStormstrike.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "WorldSession.h"
#include <list>

// 227490 - Stormborn, the slotted enchant: the haste buff goes with it (an unslot, a build swap, the logout).
class spell_custom_stormborn_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_stormborn_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::Stormborn::SPELL_STORMBORN_HASTE);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_stormborn_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 30823 Shamanistic Rage: a second binding beside spell_sha_enh_shamanistic_rage and spell_sha_shamanistic_rage.
// Clause 2: the haste buff 227492 for the rage's time left, removed with the rage. A login aura reload grants nothing
// (the enchant aura is not back yet, and the buff is never saved).
class spell_custom_stormborn_rage : public AuraScript
{
    PrepareAuraScript(spell_custom_stormborn_rage);

    bool Load() override
    {
        return GetOwner() && GetOwner()->IsPlayer();
    }

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (!player || !player->IsInWorld() || player->GetSession()->PlayerLoading())
            return;

        MysticEnchants::Stormborn::OnRageApplied(player, GetAura());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::Stormborn::OnRageRemoved(GetTarget()->ToPlayer());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_stormborn_rage::HandleApply, EFFECT_0, SPELL_AURA_ANY,
            AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_stormborn_rage::HandleRemove, EFFECT_0, SPELL_AURA_ANY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 227493 - Raging Gale: only enemies in combat with the shaman (the Stormstrike target always is), as the Ascendance
// cleave; past 5 targets each takes 5/N of its hit. Each target rolls its own hit and crit (a magic spell).
class spell_custom_stormborn_gale : public SpellScript
{
    PrepareSpellScript(spell_custom_stormborn_gale);

    uint32 _targets = 0;

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        targets.remove_if([caster](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !caster || !unit->IsInCombatWith(caster);
        });
        _targets = uint32(targets.size());
    }

    void HandleHit()
    {
        using namespace MysticEnchants::Stormborn;
        SetHitDamage(ScalePct(GetHitDamage(), ConeTargetPct(_targets)));
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_stormborn_gale::FilterTargets,
            EFFECT_0, TARGET_UNIT_CONE_ENEMY_104);
        OnHit += SpellHitFn(spell_custom_stormborn_gale::HandleHit);
    }
};

// 26364 Lightning Shield orb: a second binding beside spell_sha_enh_storm_orb. Both orb paths cast it (the shield's
// own proc and Static Shock's); the arc 202445 and the Chain Lightning orb 202446 are other ids. Clause 4: a landed
// orb cuts Shamanistic Rage by 5 sec, at most once every 5 sec.
class spell_custom_stormborn_orb : public SpellScript
{
    PrepareSpellScript(spell_custom_stormborn_orb);

    bool _hit = false;

    bool Load() override
    {
        return GetCaster() && GetCaster()->IsPlayer();
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_hit && GetHitUnit() && GetHitUnit() != GetCaster())
            MysticEnchants::Stormborn::OnLightningShieldHit(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_stormborn_orb::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_stormborn_orb::HandleAfterHit);
    }
};

// 403 Lightning Bolt, 421 Chain Lightning, 226781 Energy Bolt (counts as Lightning Bolt): second bindings. Maelstrom
// Weapon 53817 is spent at the cast (its CAST-phase row drops every stack at once), so the stacks are read in
// BeforeCast, as Thundering Surge does. Triggered casts (Lightning Overload's copies are other ids anyway) read none.
// Clause 5: after the cast, 3 or more stacks cut Shamanistic Rage by 3 sec. Clause 6: each target's hit is 10% higher
// per stack.
class spell_custom_stormborn_bolt : public SpellScript
{
    PrepareSpellScript(spell_custom_stormborn_bolt);

    uint8 _stacks = 0;
    uint8 _damageStacks = 0;

    bool Load() override
    {
        return GetCaster() && GetCaster()->IsPlayer();
    }

    void HandleBeforeCast()
    {
        _stacks = 0;
        _damageStacks = 0;
        Player* player = GetCaster()->ToPlayer();
        if (!player || GetSpell()->IsTriggered())
            return;

        _stacks = MysticEnchants::Stormborn::MaelstromStacks(player);
        if (_stacks)
            _damageStacks = MysticEnchants::Stormborn::MaelstromStacksForDamage(player);
    }

    void HandleOnHit()
    {
        if (_damageStacks)
            SetHitDamage(MysticEnchants::Stormborn::MaelstromBoosted(GetHitDamage(), _damageStacks));
    }

    void HandleAfterCast()
    {
        if (_stacks)
            MysticEnchants::Stormborn::OnMaelstromCast(GetCaster()->ToPlayer(), _stacks);
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_custom_stormborn_bolt::HandleBeforeCast);
        OnHit += SpellHitFn(spell_custom_stormborn_bolt::HandleOnHit);
        AfterCast += SpellCastFn(spell_custom_stormborn_bolt::HandleAfterCast);
    }
};

void AddSC_custom_enchant_stormborn()
{
    RegisterSpellScript(spell_custom_stormborn_enchant);
    RegisterSpellScript(spell_custom_stormborn_rage);
    RegisterSpellScript(spell_custom_stormborn_gale);
    RegisterSpellScript(spell_custom_stormborn_orb);
    RegisterSpellScript(spell_custom_stormborn_bolt);

    MysticEnchants::Stormstrike::Listener listener;
    listener.enchantAura = MysticEnchants::Stormborn::SPELL_STORMBORN_AURA;
    listener.onLanded = &MysticEnchants::Stormborn::OnStormstrikeLanded;
    MysticEnchants::Stormstrike::Register(listener);
}

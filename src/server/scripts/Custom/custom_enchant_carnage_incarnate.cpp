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

// Custom: classless enchants W7, Carnage Incarnate: the scripts (EnchantCarnageIncarnate.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantBearGate.h"
#include "EnchantCarnageIncarnate.h"
#include "EngagementMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <list>

// 227761 - Rend (Carnage): refused while the player does not know Swipe (Bear). Beside spell_warr_rend_arms.
class spell_custom_carnage_incarnate_rend : public SpellScript
{
    PrepareSpellScript(spell_custom_carnage_incarnate_rend);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_CARNAGE_INCARNATE,
                                              MysticEnchants::CarnageIncarnate::CLAUSE_REND)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_carnage_incarnate_rend::HandleCheckCast);
    }
};

// 204403 - the Overpower charge a Taste for Blood proc gives. Its other sources cannot happen in form 8 (Mortal Strike
// is refused in a form, a parry needs a weapon; CENSUS-W7-D 8.1). REAPPLY is needed: a bear never spends the charges,
// so they stay at 5, and only a reapply is seen there.
class spell_custom_carnage_incarnate_taste : public AuraScript
{
    PrepareAuraScript(spell_custom_carnage_incarnate_taste);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        Player* player = GetTarget()->ToPlayer();
        if (player && MysticEnchants::CarnageIncarnate::IsActiveInForm(player,
            MysticEnchants::CarnageIncarnate::CLAUSE_SWIPE))
            MysticEnchants::CarnageIncarnate::Empower(player);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_carnage_incarnate_taste::HandleApply, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

// 779 and the old ranks - Swipe (Bear). Whether this Swipe is empowered is decided at its cast start. The buff stays on
// through the hits, whose threat reads it, and goes in AfterCast, also when nothing was hit. The core hits each enemy
// once per cast, so the landed hits are the enemies. A hit absorbed whole counts; a miss, dodge, parry or
// immune does not.
class spell_custom_carnage_incarnate_swipe : public SpellScript
{
    PrepareSpellScript(spell_custom_carnage_incarnate_swipe);

    bool _empowered = false;
    bool _landed = false;
    uint32 _hits = 0;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleBeforeCast()
    {
        _empowered = !GetSpell()->IsTriggered() &&
            GetCaster()->HasAura(MysticEnchants::CarnageIncarnate::SPELL_EMPOWERED_SWIPE) &&
            MysticEnchants::CarnageIncarnate::IsActiveInForm(GetCaster(),
                MysticEnchants::CarnageIncarnate::CLAUSE_SWIPE);
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        if (_empowered && _landed && GetHitUnit())
            ++_hits;
    }

    void HandleAfterCast()
    {
        if (!_empowered)
            return;

        GetCaster()->RemoveAurasDueToSpell(MysticEnchants::CarnageIncarnate::SPELL_EMPOWERED_SWIPE);
        MysticEnchants::CarnageIncarnate::OnEmpoweredSwipe(GetCaster()->ToPlayer(), _hits);
    }

    void Register() override
    {
        BeforeCast += SpellCastFn(spell_custom_carnage_incarnate_swipe::HandleBeforeCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_carnage_incarnate_swipe::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_carnage_incarnate_swipe::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_carnage_incarnate_swipe::HandleAfterCast);
    }
};

// 227764 - Carnage Incarnate: each second the heal and the damage. It ends itself when the clause does (a talent
// reset); the form is the gate's.
class spell_custom_carnage_incarnate_state : public AuraScript
{
    PrepareAuraScript(spell_custom_carnage_incarnate_state);

    void HandleTick(AuraEffect const* aurEff)
    {
        PreventDefaultAction();

        Player* player = GetTarget()->ToPlayer();
        if (!player || !MysticEnchants::CarnageIncarnate::IsActiveInForm(player,
            MysticEnchants::CarnageIncarnate::CLAUSE_STATE))
        {
            Remove();
            return;
        }

        MysticEnchants::CarnageIncarnate::OnTick(player, aurEff->GetAmount());
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_custom_carnage_incarnate_state::HandleTick, EFFECT_1,
            SPELL_AURA_PERIODIC_DUMMY);
    }
};

// 227765 - Carnage Incarnate, the damage each second: only enemies in combat with the player or the group, so it never
// pulls a pack standing nearby.
class spell_custom_carnage_incarnate_pulse : public SpellScript
{
    PrepareSpellScript(spell_custom_carnage_incarnate_pulse);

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
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_carnage_incarnate_pulse::FilterTargets,
            EFFECT_0, TARGET_UNIT_SRC_AREA_ENEMY);
    }
};

void AddSC_custom_enchant_carnage_incarnate()
{
    RegisterSpellScript(spell_custom_carnage_incarnate_rend);
    RegisterSpellScript(spell_custom_carnage_incarnate_taste);
    RegisterSpellScript(spell_custom_carnage_incarnate_swipe);
    RegisterSpellScript(spell_custom_carnage_incarnate_state);
    RegisterSpellScript(spell_custom_carnage_incarnate_pulse);

    MysticEnchants::BearGate::Register({
        .enchantAura = MysticEnchants::CarnageIncarnate::SPELL_CARNAGE_INCARNATE_AURA,
        .isActive = [](Player const* player)
        {
            return MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_CARNAGE_INCARNATE,
                MysticEnchants::CarnageIncarnate::CLAUSE_SWIPE);
        },
        .onClose = &MysticEnchants::CarnageIncarnate::OnGateClosed,
    });
}

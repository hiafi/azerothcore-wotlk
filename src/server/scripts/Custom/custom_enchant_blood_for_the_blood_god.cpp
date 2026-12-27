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

// Custom: classless enchants W4, Blood for the Blood God: the scripts (EnchantBloodForTheBloodGod.h). Every effect is
// gated by MysticEnchants::IsClauseActive.

#include "EnchantBleeds.h"
#include "EnchantBloodForTheBloodGod.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <list>

namespace
{
    bool BatheInBloodActive(Unit const* unit)
    {
        return MysticEnchants::IsClauseActive(unit, MysticEnchants::ENCHANT_BLOOD_FOR_THE_BLOOD_GOD,
            MysticEnchants::BloodForTheBloodGod::CLAUSE_BATHE_IN_BLOOD);
    }

    // `bleeds` stacks of Bathe in Blood, up to 30. A gain below 30 refreshes the duration (Aura::ModStackAmount); at 30
    // nothing is added and nothing refreshes.
    void GainBatheInBlood(Player* player, uint32 bleeds)
    {
        using namespace MysticEnchants::BloodForTheBloodGod;

        Aura* aura = player->GetAura(SPELL_BATHE_IN_BLOOD, player->GetGUID());
        uint8 const current = aura ? aura->GetStackAmount() : 0;
        if (!GainRefreshes(current, bleeds))
            return;

        uint8 const after = StacksAfterGain(current, bleeds);
        if (!aura)
        {
            player->CastSpell(player, SPELL_BATHE_IN_BLOOD, TRIGGERED_FULL_MASK);
            aura = player->GetAura(SPELL_BATHE_IN_BLOOD, player->GetGUID());
            if (!aura || after <= aura->GetStackAmount())
                return;

            aura->ModStackAmount(int32(after) - int32(aura->GetStackAmount()));
            return;
        }

        aura->ModStackAmount(int32(after) - int32(current));
    }
}

// 227150 - Blood for the Blood God, the slotted enchant: Bathe in Blood goes with it. It is taken off by an unslot, a
// build swap and the logout; the stacks are never saved and fall off on death.
class spell_enchant_blood_for_the_blood_god_enchant : public AuraScript
{
    PrepareAuraScript(spell_enchant_blood_for_the_blood_god_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::BloodForTheBloodGod::SPELL_BATHE_IN_BLOOD);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_blood_for_the_blood_god_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 2098 Eviscerate, 32645 Envenom, 26679 Deadly Throw (twins through OriginalOf): a landed finisher on its target rolls
// 20% per combo point spent (Proc Chance applies) for one Bathe in Blood per bleed of the caster's on that target.
// Both counts are taken in BeforeHit, before the hit can kill the target (its bleeds fall off with it) and before the
// core takes the points in the cast's finish phase (Spell::_handle_finish_phase, after every hit; Deadly Throw's
// missile at its impact). The roll is in AfterHit, so a miss, dodge, parry or immune gives nothing. Each finisher's
// self effects (Eviscerate's and Deadly Throw's energy, Envenom's buff) hit the caster: skipped. Bound beside the stock
// scripts (Eviscerate's two, Envenom's, Deadly Throw's) and beside Master of Shadows' Eviscerate binding: separate.
class spell_enchant_bathe_in_blood : public SpellScript
{
    PrepareSpellScript(spell_enchant_bathe_in_blood);

    ObjectGuid _target;
    uint8 _points = 0;
    uint32 _bleeds = 0;

    bool Load() override
    {
        return MysticEnchants::BloodForTheBloodGod::GivesBatheInBlood(MysticEnchants::OriginalOf(GetSpellInfo()->Id));
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (missInfo != SPELL_MISS_NONE || !caster || !target || target == caster || !_target.IsEmpty() ||
            GetSpell()->IsTriggered() || target != GetExplTargetUnit() || !caster->IsPlayer() ||
            !BatheInBloodActive(caster))
            return;

        _target = target->GetGUID();
        _points = caster->GetComboPoints();
        _bleeds = MysticEnchants::Bleeds::CountOwn(target, caster->GetGUID());
    }

    void HandleAfterHit()
    {
        Unit* target = GetHitUnit();
        Player* player = GetCaster() ? GetCaster()->ToPlayer() : nullptr;
        if (!player || !target || _target.IsEmpty() || target->GetGUID() != _target || !_bleeds || !_points)
            return;

        if (!BatheInBloodActive(player) ||
            !Rogue::RollProcChance(player, MysticEnchants::BloodForTheBloodGod::GainChancePct(_points)))
            return;

        GainBatheInBlood(player, _bleeds);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_enchant_bathe_in_blood::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_enchant_bathe_in_blood::HandleAfterHit);
    }
};

// 51662 - Hunger for Blood: a cast by the player consumes every Bathe in Blood for Favour of the Soulflayer, the stacks
// spent passed in its EFFECT_1. A SpellScript beside the stock AuraScript (spell_rog_hunger_for_blood); Hunger for
// Blood itself is unchanged. Triggered casts spend nothing.
class spell_enchant_blood_for_the_blood_god_spend : public SpellScript
{
    PrepareSpellScript(spell_enchant_blood_for_the_blood_god_spend);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::BloodForTheBloodGod::SPELL_BATHE_IN_BLOOD,
            MysticEnchants::BloodForTheBloodGod::SPELL_FAVOUR_OF_THE_SOULFLAYER });
    }

    void HandleAfterCast()
    {
        using namespace MysticEnchants::BloodForTheBloodGod;

        Unit* caster = GetCaster();
        if (!caster || !caster->IsPlayer() || GetSpell()->IsTriggered() || !BatheInBloodActive(caster))
            return;

        Aura* bathe = caster->GetAura(SPELL_BATHE_IN_BLOOD, caster->GetGUID());
        if (!bathe)
            return;

        int32 const stacks = bathe->GetStackAmount();
        bathe->Remove();

        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT1, stacks);
        caster->CastCustomSpell(SPELL_FAVOUR_OF_THE_SOULFLAYER, values, caster, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        AfterCast += SpellCastFn(spell_enchant_blood_for_the_blood_god_spend::HandleAfterCast);
    }
};

// 227152 - Favour of the Soulflayer: only enemies in combat with the caster, so it never pulls a pack standing nearby.
// Its potency is one stack's worth; OnHit (after the done and taken bonuses, before the crit and armor, which apply to
// the whole hit) multiplies it by the stacks spent.
class spell_enchant_favour_of_the_soulflayer : public SpellScript
{
    PrepareSpellScript(spell_enchant_favour_of_the_soulflayer);

    int32 _stacks = 0;

    bool Load() override
    {
        _stacks = GetSpellValue()->EffectBasePoints[EFFECT_1];
        return true;
    }

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        targets.remove_if([caster](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !caster || !unit->IsInCombatWith(caster);
        });
    }

    void HandleHit()
    {
        if (int32 const damage = GetHitDamage())
            SetHitDamage(MysticEnchants::BloodForTheBloodGod::FavourDamage(damage, _stacks));
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_enchant_favour_of_the_soulflayer::FilterTargets,
            EFFECT_0, TARGET_UNIT_SRC_AREA_ENEMY);
        OnHit += SpellHitFn(spell_enchant_favour_of_the_soulflayer::HandleHit);
    }
};

void AddSC_custom_enchant_blood_for_the_blood_god()
{
    RegisterSpellScript(spell_enchant_blood_for_the_blood_god_enchant);
    RegisterSpellScript(spell_enchant_bathe_in_blood);
    RegisterSpellScript(spell_enchant_blood_for_the_blood_god_spend);
    RegisterSpellScript(spell_enchant_favour_of_the_soulflayer);
}

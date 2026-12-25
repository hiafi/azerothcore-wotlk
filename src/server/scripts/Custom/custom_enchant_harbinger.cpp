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

// Custom: classless enchants P1, Harbinger of Pestilence: the scripts (EnchantHarbinger.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantHarbinger.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include "WarlockMechanics.h"
#include <cstddef>
#include <list>

using namespace MysticEnchants;
using namespace MysticEnchants::Harbinger;

// 226340 - Harbinger of Pestilence, the slotted enchant: the stacks go with it. It is taken off by an unslot, a build
// swap and the logout.
class spell_enchant_harbinger_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_harbinger_aura);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_HARBINGER_STACK);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_harbinger_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 5176 - Wrath: each cast grants a stack.
class spell_enchant_harbinger_wrath : public SpellScript
{
    PrepareSpellScript(spell_enchant_harbinger_wrath);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_HARBINGER_STACK });
    }

    void HandleOnCast()
    {
        Unit* caster = GetCaster();
        if (!GetSpell()->IsTriggered() && IsClauseActive(caster, ENCHANT_HARBINGER, CLAUSE_WRATH))
            caster->CastSpell(caster, SPELL_HARBINGER_STACK, true);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_enchant_harbinger_wrath::HandleOnCast);
    }
};

// 48181 - Haunt: the stacks held at the cast set off the burst when it hits; they are kept, and the cast then grants
// its own. A Haunt that misses still grants its stack.
class spell_enchant_harbinger_haunt : public SpellScript
{
    PrepareSpellScript(spell_enchant_harbinger_haunt);

    uint8 _stacks = 0;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_HARBINGER_STACK, SPELL_BILE_BURST, SPELL_BILE_SWARM });
    }

    void HandleOnCast()
    {
        Unit* caster = GetCaster();
        if (GetSpell()->IsTriggered() || !IsClauseActive(caster, ENCHANT_HARBINGER, CLAUSE_HAUNT))
            return;

        if (Aura const* stack = caster->GetAura(SPELL_HARBINGER_STACK))
            _stacks = stack->GetStackAmount();

        caster->CastSpell(caster, SPELL_HARBINGER_STACK, true);
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        // A reflected Haunt hits the caster. The enchant may be off since the cast.
        if (!_stacks || !target || target == caster || !IsClauseActive(caster, ENCHANT_HARBINGER, CLAUSE_HAUNT))
            return;

        if (target->IsAlive())
            caster->CastSpell(target, SPELL_BILE_SWARM, true);

        // At the target's place, so a target Haunt killed still bursts on the enemies near it.
        SpellCastTargets targets;
        targets.SetDst(*target);
        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT1, _stacks);
        values.AddSpellMod(SPELLVALUE_BASE_POINT2, target->IsAlive() ? 1 : 0);
        caster->CastSpell(targets, sSpellMgr->AssertSpellInfo(SPELL_BILE_BURST), &values, TRIGGERED_FULL_MASK);
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_enchant_harbinger_haunt::HandleOnCast);
        AfterHit += SpellHitFn(spell_enchant_harbinger_haunt::HandleAfterHit);
    }
};

// 226344 - the burst: Haunt's target and the 5 nearest enemies, only ones in combat with the caster.
class spell_enchant_harbinger_burst : public SpellScript
{
    PrepareSpellScript(spell_enchant_harbinger_burst);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        WorldLocation const* dest = GetExplTargetDest();
        if (!dest)
            return;

        targets.remove_if([caster](WorldObject* object)
        {
            Unit* unit = object->ToUnit();
            return !unit || !unit->IsInCombatWith(caster);
        });

        // Haunt's target stands on the destination, so it is the first; a dead one is not in the list.
        targets.sort([dest](WorldObject const* a, WorldObject const* b)
        {
            return a->GetExactDistSq(*dest) < b->GetExactDistSq(*dest);
        });
        std::size_t const limit = BurstTargets(GetSpellValue()->EffectBasePoints[EFFECT_2] > 0);
        if (targets.size() > limit)
            targets.resize(limit);
    }

    void HandleDamage(SpellEffIndex /*effIndex*/)
    {
        SetHitDamage(BurstDamage(GetHitDamage(), GetSpellValue()->EffectBasePoints[EFFECT_1]));
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_enchant_harbinger_burst::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
        OnEffectHitTarget += SpellEffectFn(spell_enchant_harbinger_burst::HandleDamage, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

// Haunt's bonus is a Warlock class mask, so it never reaches Plague (Druid) or the swarm (no class): their ticks read
// the live amount of the caster's Haunt, and of Soulburn: Haunt, here.
class EnchantHarbingerUnit : public UnitScript
{
public:
    EnchantHarbingerUnit() : UnitScript("EnchantHarbingerUnit", true,
        { UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK }) { }

    void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage,
                                       SpellInfo const* spellInfo) override
    {
        if (!target || !attacker || !spellInfo || !IsPlagueDamage(spellInfo->Id))
            return;

        AuraEffect const* haunt = target->GetAuraEffect(Warlock::SPELL_HAUNT, EFFECT_2, attacker->GetGUID());
        AuraEffect const* soulburn = target->GetAuraEffect(Warlock::SPELL_SOULBURN_HAUNT_DEBUFF, EFFECT_0,
            attacker->GetGUID());
        if (haunt || soulburn)
            damage = uint32(float(damage) * HauntMultiplier(haunt ? haunt->GetAmount() : 0,
                soulburn ? soulburn->GetAmount() : 0));
    }
};

void AddSC_custom_enchant_harbinger()
{
    RegisterSpellScript(spell_enchant_harbinger_aura);
    RegisterSpellScript(spell_enchant_harbinger_wrath);
    RegisterSpellScript(spell_enchant_harbinger_haunt);
    RegisterSpellScript(spell_enchant_harbinger_burst);
    new EnchantHarbingerUnit();
}

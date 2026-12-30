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

// Custom: classless enchants W1, Frost Bomb: the scripts (EnchantFrostBomb.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantFrostBomb.h"
#include "EngagementMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <list>

using namespace MysticEnchants;
using namespace MysticEnchants::FrostBomb;

namespace
{
    // The explosion at the bomb's place, so a bomb whose target died still hits the enemies near it. `made` is the
    // Water Elemental cuts the bomb's waves already made.
    void Explode(Unit* caster, Unit* target, int32 made)
    {
        SpellCastTargets targets;
        targets.SetDst(*target);
        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT1, CutsLeft(made));
        caster->CastSpell(targets, sSpellMgr->AssertSpellInfo(SPELL_FROST_BOMB_BLAST), &values, TRIGGERED_FULL_MASK);
    }

    // What one enemy hit by a wave or the explosion gives: a haste stack, and a Water Elemental cut while `cutsLeft`
    // is above 0 and the summon is cooling down. Returns whether a cut was made.
    bool Reward(Unit* caster, int32 cutsLeft)
    {
        if (IsClauseActive(caster, ENCHANT_FROST_BOMB, CLAUSE_HASTE))
            caster->CastSpell(caster, SPELL_FROST_BOMB_HASTE, true);

        Player* player = caster->ToPlayer();
        if (cutsLeft <= 0 || !player || !IsClauseActive(caster, ENCHANT_FROST_BOMB, CLAUSE_WATER_ELEMENTAL) ||
            !player->GetSpellHistory()->HasCooldown(SPELL_SUMMON_WATER_ELEMENTAL))
            return false;

        player->GetSpellHistory()->ModifyCooldown(SPELL_SUMMON_WATER_ELEMENTAL, -WATER_ELEMENTAL_CUT_MS);
        return true;
    }
}

// 226540 - Frost Bomb, the slotted enchant: the haste stacks go with it. It is taken off by an unslot, a build swap and
// the logout. A bomb already on an enemy stays, but sends no wave and does not explode (every step asks the clause).
class spell_enchant_frost_bomb_enchant : public AuraScript
{
    PrepareAuraScript(spell_enchant_frost_bomb_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_FROST_BOMB_HASTE);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_frost_bomb_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226541 - Frost Bomb, the cast: one bomb per caster on a target. A recast that lands explodes the old bomb first, then
// takes it off (AURA_REMOVE_BY_DEFAULT, which does not explode again), so the new bomb starts with its own 10 cuts.
class spell_enchant_frost_bomb : public SpellScript
{
    PrepareSpellScript(spell_enchant_frost_bomb);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_FROST_BOMB_BLAST });
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (missInfo != SPELL_MISS_NONE || !caster || !target)
            return;

        Aura* old = target->GetAura(SPELL_FROST_BOMB, caster->GetGUID());
        if (!old)
            return;

        if (IsClauseActive(caster, ENCHANT_FROST_BOMB, CLAUSE_BOMB))
            if (AuraEffect const* counter = old->GetEffect(EFFECT_0))
                Explode(caster, target, counter->GetAmount());

        old->Remove();
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_enchant_frost_bomb::HandleBeforeHit);
    }
};

// 226541 - Frost Bomb, the bomb: explodes when it expires, is dispelled or its target dies.
class spell_enchant_frost_bomb_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_frost_bomb_aura);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_FROST_BOMB_BLAST });
    }

    void HandleRemove(AuraEffect const* aurEff, AuraEffectHandleModes /*mode*/)
    {
        if (!Explodes(GetTargetApplication()->GetRemoveMode()))
            return;

        Unit* caster = GetCaster();
        if (!caster || !caster->IsAlive() || !IsClauseActive(caster, ENCHANT_FROST_BOMB, CLAUSE_BOMB))
            return;

        Explode(caster, GetTarget(), aurEff->GetAmount());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_frost_bomb_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 116 Frostbolt, 120 Cone of Cold, 44572 Deep Freeze: a hit on the caster's bomb's target sends a wave. Deep Freeze is
// only a stun, so on a target immune to it (every boss) the wave goes from BeforeHit, where the immune miss still
// arrives; AfterHit runs only for a hit. Cone of Cold sends one wave per bombed target it hits. Triggered casts send
// none.
class spell_enchant_frost_bomb_wave : public SpellScript
{
    PrepareSpellScript(spell_enchant_frost_bomb_wave);

    ObjectGuid _sentOnMiss;

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_FROST_BOMB, SPELL_FROST_BOMB_WAVE });
    }

    bool Load() override
    {
        return SendsWave(OriginalOf(GetSpellInfo()->Id));
    }

    void SendWave(Unit* target)
    {
        Unit* caster = GetCaster();
        if (!caster || !target || target == caster || !target->IsAlive() || GetSpell()->IsTriggered())
            return;

        if (!IsClauseActive(caster, ENCHANT_FROST_BOMB, CLAUSE_WAVE) ||
            !target->HasAura(SPELL_FROST_BOMB, caster->GetGUID()))
            return;

        caster->CastSpell(target, SPELL_FROST_BOMB_WAVE, true);
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        bool const immune = missInfo == SPELL_MISS_IMMUNE || missInfo == SPELL_MISS_IMMUNE2;
        Unit* target = GetHitUnit();
        if (!target || !WaveDespiteMiss(OriginalOf(GetSpellInfo()->Id), immune))
            return;

        _sentOnMiss = target->GetGUID();
        SendWave(target);
    }

    void HandleAfterHit()
    {
        Unit* target = GetHitUnit();
        if (target && target->GetGUID() != _sentOnMiss)
            SendWave(target);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_enchant_frost_bomb_wave::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_enchant_frost_bomb_wave::HandleAfterHit);
    }
};

// 226542 the wave, 226543 the explosion: only splash targets (Engagement; the wave's own target always), as
// Snowblind and Harbinger. Each enemy hit gives a haste stack and cuts Summon
// Water Elemental's cooldown, up to 10 cuts per bomb: the wave counts them on its bomb (EFFECT_0), the explosion gets
// the bomb's remainder in EFFECT_1.
class spell_enchant_frost_bomb_damage : public SpellScript
{
    PrepareSpellScript(spell_enchant_frost_bomb_damage);

    int32 _blastCutsLeft = 0;

    bool Load() override
    {
        if (GetSpellInfo()->Id == SPELL_FROST_BOMB_BLAST)
            _blastCutsLeft = GetSpellValue()->EffectBasePoints[EFFECT_1];
        return true;
    }

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        if (GetSpellInfo()->Id == SPELL_FROST_BOMB_WAVE)
        {
            Engagement::KeepSplashTargets(targets, caster, GetExplTargetUnit());
            return;
        }

        WorldLocation const* dest = GetExplTargetDest();
        if (dest && caster)
            Engagement::KeepSplashTargetsAt(targets, caster, *dest);
        else
            Engagement::KeepSplashTargets(targets, caster, GetExplTargetUnit());
    }

    void HandleHit(SpellEffIndex /*effIndex*/)
    {
        Unit* caster = GetCaster();
        if (!caster)
            return;

        if (GetSpellInfo()->Id == SPELL_FROST_BOMB_BLAST)
        {
            if (Reward(caster, _blastCutsLeft))
                --_blastCutsLeft;
            return;
        }

        // The wave: its bomb is on the wave's target, unless that target already died to this wave.
        Unit* bombTarget = GetExplTargetUnit();
        AuraEffect* counter = bombTarget ? bombTarget->GetAuraEffect(SPELL_FROST_BOMB, EFFECT_0, caster->GetGUID())
                                         : nullptr;
        if (Reward(caster, counter ? CutsLeft(counter->GetAmount()) : 0) && counter)
            counter->SetAmount(counter->GetAmount() + 1);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_enchant_frost_bomb_damage::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
        OnEffectHitTarget += SpellEffectFn(spell_enchant_frost_bomb_damage::HandleHit, EFFECT_0,
            SPELL_EFFECT_SCHOOL_DAMAGE);
    }
};

void AddSC_custom_enchant_frost_bomb()
{
    RegisterSpellScript(spell_enchant_frost_bomb_enchant);
    RegisterSpellScript(spell_enchant_frost_bomb);
    RegisterSpellScript(spell_enchant_frost_bomb_aura);
    RegisterSpellScript(spell_enchant_frost_bomb_wave);
    RegisterSpellScript(spell_enchant_frost_bomb_damage);
}

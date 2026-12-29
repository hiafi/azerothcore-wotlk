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

// Custom: classless enchants W8, Dominant Word: Shield: the scripts (EnchantDominantWordShield.h). Every effect is
// gated by MysticEnchants::IsClauseActive. The absorb itself is one line in spell_pri_power_word_shield_aura
// (spell_priest.cpp), after its Mastery step.

#include "EnchantDominantWordShield.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 17 - Power Word: Shield, the aura: the large shield lasts 5 sec.
class spell_custom_dominant_word_shield_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_dominant_word_shield_aura);

public:
    [[nodiscard]] bool IsDominant() const { return _dominant; }

private:
    // The same question at the same moment as the absorb's own line, so the two always agree. Asked once per cast: the
    // application may heal the target over the line (Glyph of Power Word: Shield).
    void Decide(AuraEffect const* /*aurEff*/, int32& /*amount*/, bool& /*canBeRecalculated*/)
    {
        _dominant = MysticEnchants::DominantWordShield::Applies(GetCaster(), GetUnitOwner(), GetId());
    }

    // Runs after the core set the duration, for a new shield and for a recast. A recast that is not the large one is
    // back to the full duration by itself (Aura::RefreshTimers).
    void Shorten(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (!_dominant)
            return;

        SetMaxDuration(MysticEnchants::DominantWordShield::SHIELD_DURATION_MS);
        SetDuration(MysticEnchants::DominantWordShield::SHIELD_DURATION_MS);
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_dominant_word_shield_aura::Decide, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB);
        AfterEffectApply += AuraEffectApplyFn(spell_custom_dominant_word_shield_aura::Shorten, EFFECT_0,
            SPELL_AURA_SCHOOL_ABSORB, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }

    bool _dominant = false;
};

// 17 - Power Word: Shield, the cast: a cast that put the large shield up has a shorter cooldown.
class spell_custom_dominant_word_shield : public SpellScript
{
    PrepareSpellScript(spell_custom_dominant_word_shield);

    void HandleAfterHit()
    {
        Aura const* shield = GetHitAura();
        auto const* script = shield ? shield->GetScript<spell_custom_dominant_word_shield_aura>(
            "spell_custom_dominant_word_shield") : nullptr;
        _dominant = script && script->IsDominant();
    }

    void HandleAfterCast()
    {
        Player* priest = GetCaster()->ToPlayer();
        if (_dominant && priest && !GetSpell()->IsTriggered())   // a triggered cast started no cooldown
            MysticEnchants::DominantWordShield::CutCooldown(priest);
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_dominant_word_shield::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_dominant_word_shield::HandleAfterCast);
    }

    bool _dominant = false;
};

void AddSC_custom_enchant_dominant_word_shield()
{
    RegisterSpellAndAuraScriptPair(spell_custom_dominant_word_shield, spell_custom_dominant_word_shield_aura);
}

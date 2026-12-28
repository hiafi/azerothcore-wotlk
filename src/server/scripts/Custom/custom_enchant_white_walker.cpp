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

// Custom: classless enchants W6, White Walker: the scripts (EnchantWhiteWalker.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantWhiteWalker.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"

// 227410 - White Walker, the slotted enchant. The player's Slice and Ice does not outlive it.
class spell_custom_white_walker_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_white_walker_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::WhiteWalker::Clear(GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_white_walker_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227411 - Slice and Ice: cast only while clause 1 is usable and one two-handed weapon is held, nothing in the off
// hand (the spell's own item requirement checks the two-hander's subclass).
class spell_custom_white_walker_slice_and_ice : public SpellScript
{
    PrepareSpellScript(spell_custom_white_walker_slice_and_ice);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::WhiteWalker::CheckSliceAndIce(GetCaster());
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_white_walker_slice_and_ice::HandleCheckCast);
    }
};

// 1752 Sinister Strike, 2098 Eviscerate, 227391 Eclipse Strike (a Sinister Strike twin): beside the stock and enchant
// scripts. The cast's target and combo points are read before its hit (BeforeHit, a landed hit only); a landed hit on
// that enemy (AfterHit runs only for a unit the cast hit; Eviscerate's EFFECT_1 also hits the rogue, skipped) launches
// the Ice Lance on a crit and rolls Eviscerate's Fingers of Frost, once per cast.
class spell_custom_white_walker_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_white_walker_strike);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::WhiteWalker::SPELL_SLICE_AND_ICE,
            MysticEnchants::WhiteWalker::SPELL_ICE_LANCE, MysticEnchants::WhiteWalker::SPELL_FINGERS_OF_FROST });
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (missInfo != SPELL_MISS_NONE || !caster || !target || target == caster || !_target.IsEmpty())
            return;

        _target = target->GetGUID();
        _points = caster->GetComboPoints();
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (_done || !player || !target || target->GetGUID() != _target)
            return;

        _done = true;
        bool crit = false;
        for (TargetInfo const& info : *GetSpell()->GetUniqueTargetInfo())
            if (info.targetGUID == _target)
                crit = info.crit;

        MysticEnchants::WhiteWalker::OnStrikeHit(player, target, GetSpellInfo()->Id, crit, GetSpell()->IsTriggered(),
            _points);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_white_walker_strike::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_white_walker_strike::HandleAfterHit);
    }

    ObjectGuid _target;
    uint8 _points = 0;
    bool _done = false;
};

// 74396 - Fingers of Frost, the charges: a second check script beside spell_mage_fingers_of_frost and Fingers of
// Death's grant hook. Its consume row takes triggered casts, so White Walker's launched Ice Lance would spend a
// charge: no proc of the charges while the owner is launching one (the cast is synchronous; its CAST-phase consume
// runs inside it).
class spell_custom_white_walker_fingers_of_frost : public AuraScript
{
    PrepareAuraScript(spell_custom_white_walker_fingers_of_frost);

    bool HandleCheckProc(ProcEventInfo& /*eventInfo*/)
    {
        return !MysticEnchants::WhiteWalker::IsLaunchingIceLance(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_white_walker_fingers_of_frost::HandleCheckProc);
    }
};

// 30455 - Ice Lance: beside the stock and enchant scripts. A lance White Walker launched (Load runs inside the launch
// scope, in Spell::prepare) hits after travel, outside that scope: its hit enters the scope again, from BeforeHit to
// AfterHit, so the procs of the hit (Frozen Core's capstone reads Mage::IsFrozenTarget, a Fingers of Frost consume)
// see no Fingers of Frost charge either. Permafrost is still read and spent (review ruling B).
class spell_custom_white_walker_ice_lance : public SpellScript
{
    PrepareSpellScript(spell_custom_white_walker_ice_lance);

    bool Load() override
    {
        _launched = MysticEnchants::WhiteWalker::IsLaunchingIceLance(GetCaster());
        return true;
    }

    void HandleBeforeHit(SpellMissInfo /*missInfo*/)
    {
        if (!_launched || _inScope)
            return;

        _previous = MysticEnchants::WhiteWalker::EnterLaunchedHit(GetCaster());
        _inScope = true;
    }

    void HandleAfterHit()
    {
        if (!_inScope)
            return;

        MysticEnchants::WhiteWalker::LeaveLaunchedHit(_previous);
        _inScope = false;
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_white_walker_ice_lance::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_white_walker_ice_lance::HandleAfterHit);
    }

    Unit const* _previous = nullptr;
    bool _launched = false;
    bool _inScope = false;
};

// 227411 - Slice and Ice, the buff: its Intellect-to-crit percent is the enchant's constant. It keeps Slice and Dice's
// class bits for the duration talents, so Slice and Dice's haste mods (Improved Slice and Dice's EFFECT2 half, the
// Bonescythe bonus, the all-effects item bonus) would raise EFFECT_1 too (ruling A: no haste mods).
class spell_custom_white_walker_slice_and_ice_aura : public AuraScript
{
    PrepareAuraScript(spell_custom_white_walker_slice_and_ice_aura);

    void HandleCalcAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& /*canBeRecalculated*/)
    {
        amount = MysticEnchants::WhiteWalker::INTELLECT_TO_CRIT_PCT;
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_custom_white_walker_slice_and_ice_aura::HandleCalcAmount,
            EFFECT_1, SPELL_AURA_MOD_RATING_FROM_STAT);
    }
};

void AddSC_custom_enchant_white_walker()
{
    RegisterSpellScript(spell_custom_white_walker_enchant);
    RegisterSpellAndAuraScriptPair(spell_custom_white_walker_slice_and_ice,
        spell_custom_white_walker_slice_and_ice_aura);
    RegisterSpellScript(spell_custom_white_walker_strike);
    RegisterSpellScript(spell_custom_white_walker_ice_lance);
    RegisterSpellScript(spell_custom_white_walker_fingers_of_frost);
}

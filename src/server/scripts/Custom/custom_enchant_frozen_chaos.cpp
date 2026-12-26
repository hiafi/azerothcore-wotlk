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

// Custom: classless enchants P1, Frozen Chaos: the scripts (EnchantFrozenChaos.h). Every effect is gated by
// MysticEnchants::IsClauseActive; the charges exist only while the enchant is on.

#include "EnchantFrozenChaos.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"

using namespace MysticEnchants;

// 226300 - Frozen Chaos, the slotted enchant. Its spell_proc row fires once per cast that crit at least one target.
class spell_custom_frozen_chaos_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_frozen_chaos_enchant);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && FrozenChaos::GrantsCharge(OriginalOf(spellInfo->Id)) && // W3: Water Bolt counts
            IsClauseActive(GetTarget(), ENCHANT_FROZEN_CHAOS, FrozenChaos::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(GetTarget(), FrozenChaos::SPELL_FROZEN_CHAOS_CHARGE, true);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(FrozenChaos::SPELL_FROZEN_CHAOS_CHARGE);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_frozen_chaos_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_frozen_chaos_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_frozen_chaos_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226301 - Frozen Chaos, the charges.
class spell_custom_frozen_chaos_charge : public AuraScript
{
    PrepareAuraScript(spell_custom_frozen_chaos_charge);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* player = GetTarget()->ToPlayer())
            FrozenChaos::OnFirstCharge(player);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        if (Player* player = GetTarget()->ToPlayer())
            FrozenChaos::OnChargesGone(player);
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_frozen_chaos_charge::HandleApply, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_frozen_chaos_charge::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 50796 - Chaos Bolt. Bound to the player's spell only: Havoc's and Soulburn's copies, the echoes and the Rift's bolts
// are other ids.
class spell_custom_frozen_chaos_bolt : public SpellScript
{
    PrepareSpellScript(spell_custom_frozen_chaos_bolt);

    bool _started = false;
    bool _free = false;

    // Runs at the start of the cast and again at its end; only the start decides.
    SpellCastResult HandleCheckCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (_started || !player || GetSpell()->IsTriggered())
            return SPELL_CAST_OK;

        _started = true;
        _free = FrozenChaos::HasCharge(player);

        // The last charge ran out during a cast that was then canceled, and the cooldown is not back yet.
        if (!_free && FrozenChaos::RestoreCooldown(player))
            return SPELL_FAILED_NOT_READY;

        return SPELL_CAST_OK;
    }

    void HandleAfterCast()
    {
        Player* player = GetCaster()->ToPlayer();
        if (_free && player)
            FrozenChaos::OnFreeBoltCast(player);
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_frozen_chaos_bolt::HandleCheckCast);
        AfterCast += SpellCastFn(spell_custom_frozen_chaos_bolt::HandleAfterCast);
    }
};

// The charges are not saved, so the cooldown they hold aside goes back before the logout save.
class Custom_EnchantFrozenChaos : public PlayerScript
{
public:
    Custom_EnchantFrozenChaos() : PlayerScript("Custom_EnchantFrozenChaos", { PLAYERHOOK_ON_BEFORE_LOGOUT }) { }

    void OnPlayerBeforeLogout(Player* player) override
    {
        FrozenChaos::RestoreCooldown(player);
    }
};

void AddSC_custom_enchant_frozen_chaos()
{
    RegisterSpellScript(spell_custom_frozen_chaos_enchant);
    RegisterSpellScript(spell_custom_frozen_chaos_charge);
    RegisterSpellScript(spell_custom_frozen_chaos_bolt);
    new Custom_EnchantFrozenChaos();
}

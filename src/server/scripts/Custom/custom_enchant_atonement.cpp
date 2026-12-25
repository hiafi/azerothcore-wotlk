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

// Custom: classless enchants P1, Atonement: the scripts (EnchantAtonement.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantAtonement.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"

using namespace MysticEnchants;
using namespace MysticEnchants::Atonement;

// 226380 - the enchant's aura. Its spell_proc row lets the damage of Smite, Holy Fire and Penance's bolts through.
class spell_custom_atonement : public AuraScript
{
    PrepareAuraScript(spell_custom_atonement);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_ATONEMENT_HEAL });
    }

    // The row's class mask also holds creature copies of these spells; only the priest's own count.
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spell = eventInfo.GetSpellInfo();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        return spell && damage && damage->GetDamage() && IsAtoningSpell(OriginalOf(spell->Id)) &&
            eventInfo.GetActionTarget() != GetTarget() && IsClauseActive(GetTarget(), ENCHANT_ATONEMENT, CLAUSE_HEAL);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        AuraEffect const* fullAllies = GetEffect(EFFECT_1);
        HealGraced(GetTarget(), eventInfo.GetDamageInfo()->GetDamage(), aurEff->GetAmount(),
            fullAllies ? uint32(fullAllies->GetAmount()) : 1);
    }

    // The enchant is off (unslot, build load, library unlearn, a sim's end): Grace is back to one target.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        TrimGraces(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_atonement::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_atonement::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_atonement::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 139 - Renew, 596 - Prayer of Healing, 34861 - Circle of Healing: each target of a real cast rolls Grace. The Renews
// Answered Prayers copies are triggered and roll none.
class spell_custom_atonement_grace : public SpellScript
{
    PrepareSpellScript(spell_custom_atonement_grace);

    void HandleAfterHit()
    {
        if (!GetSpell()->IsTriggered())
            RollGrace(GetCaster(), GetHitUnit());
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_atonement_grace::HandleAfterHit);
    }
};

// A respec takes the Grace talent, and with it the lifted limit, while the enchant's aura stays on. A spec swap and a
// build load already remove every Grace (Player::ActivateSpec, custom_saved_builds.cpp).
class Custom_EnchantAtonement : public PlayerScript
{
public:
    Custom_EnchantAtonement() : PlayerScript("Custom_EnchantAtonement", { PLAYERHOOK_ON_TALENTS_RESET }) { }

    void OnPlayerTalentsReset(Player* player, bool /*noCost*/) override
    {
        if (player->HasAura(SPELL_ATONEMENT_AURA))
            TrimGraces(player);
    }
};

void AddSC_custom_enchant_atonement()
{
    RegisterSpellScript(spell_custom_atonement);
    RegisterSpellScript(spell_custom_atonement_grace);
    new Custom_EnchantAtonement();
}

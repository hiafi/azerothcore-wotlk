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

// Custom: classless enchants W6, Spell Shredder: the scripts (EnchantSpellShredder.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantSpellShredder.h"
#include "EnchantStrikeHit.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227430 - Spell Shredder, the slotted enchant. Its spell_proc row fires once per harmful magic cast (family 0, phase
// CAST: after the cast passed its last check, so a Fireball that fails at the end of its cast gives nothing; triggered
// casts, such as Lightning Overload's copies, never proc). A Fireball, Frostbolt or Lightning Bolt (or a spell that
// counts as one) grants its element's Shredder, fresh. Its removal takes the Shredders away.
class spell_custom_spell_shredder_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_spell_shredder_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::SpellShredder::SPELL_FIRE_SHREDDER,
            MysticEnchants::SpellShredder::SPELL_FROST_SHREDDER,
            MysticEnchants::SpellShredder::SPELL_NATURE_SHREDDER });
    }

    MysticEnchants::SpellShredder::Element ElementOf(ProcEventInfo& eventInfo) const
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Spell const* spell = eventInfo.GetProcSpell();
        if (!spellInfo || !spell)
            return MysticEnchants::SpellShredder::Element::None;

        return MysticEnchants::SpellShredder::GrantedBy(GetTarget(), spellInfo->Id, spell->IsTriggered());
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return ElementOf(eventInfo) != MysticEnchants::SpellShredder::Element::None;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        MysticEnchants::SpellShredder::GrantShredder(GetTarget(), ElementOf(eventInfo));
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::SpellShredder::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_spell_shredder_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_spell_shredder_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_spell_shredder_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 12294 - Mortal Strike, a binding beside the stock spell_warr_mortal_strike_arms. AfterHit runs only for a unit that
// was hit; the main target only, once per cast (as the stock hook). One hit per Shredder up, each a critical strike
// when Mortal Strike crit on that target.
class spell_custom_spell_shredder_mortal_strike : public SpellScript
{
    PrepareSpellScript(spell_custom_spell_shredder_mortal_strike);

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::SpellShredder::SPELL_FIRE_SHRED,
            MysticEnchants::SpellShredder::SPELL_FROST_SHRED, MysticEnchants::SpellShredder::SPELL_NATURE_SHRED });
    }

    void HandleAfterHit()
    {
        Player* player = GetCaster()->ToPlayer();
        Unit* target = GetHitUnit();
        if (_done || !player || !target || target != GetExplTargetUnit())
            return;

        _done = true;
        MysticEnchants::SpellShredder::OnMortalStrikeHit(player, target,
            MysticEnchants::StrikeHit::StrikeCrit(GetSpell(), target));
    }

    void Register() override
    {
        AfterHit += SpellHitFn(spell_custom_spell_shredder_mortal_strike::HandleAfterHit);
    }

private:
    bool _done = false;
};

void AddSC_custom_enchant_spell_shredder()
{
    RegisterSpellScript(spell_custom_spell_shredder_enchant);
    RegisterSpellScript(spell_custom_spell_shredder_mortal_strike);
}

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

// Custom: classless enchants W1, Harbinger of Flame: the scripts (EnchantHarbingerOfFlame.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantHarbingerOfFlame.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;

// 226580 - the enchant aura and its proc (family-0 row: every damaging hit, no periodic ticks, no triggered spells,
// 15%): ignites the target, marks it for 4 sec and raises the caster's Fire damage. Its removal takes the buff away.
class spell_enchant_harbinger_of_flame : public AuraScript
{
    PrepareAuraScript(spell_enchant_harbinger_of_flame);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ HarbingerOfFlame::SPELL_HARBINGER_IGNITE, HarbingerOfFlame::SPELL_HARBINGER_KINDLE,
            HarbingerOfFlame::SPELL_HARBINGER_MARK });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        Unit* target = eventInfo.GetActionTarget();
        if (eventInfo.GetActor() != owner || !target || target == owner || !target->IsAlive() ||
            !owner->IsValidAttackTarget(target))
            return false;

        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        bool const marked = target->HasAura(HarbingerOfFlame::SPELL_HARBINGER_MARK, owner->GetGUID());
        return HarbingerOfFlame::CanIgnite(spellInfo ? spellInfo->Id : 0, marked) &&
            IsClauseActive(owner, ENCHANT_HARBINGER_OF_FLAME, HarbingerOfFlame::CLAUSE_IGNITE);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* owner = GetTarget();
        Unit* target = eventInfo.GetActionTarget();
        if (!target)
            return;

        owner->CastSpell(target, HarbingerOfFlame::SPELL_HARBINGER_MARK, true, nullptr, aurEff);
        owner->CastSpell(target, HarbingerOfFlame::SPELL_HARBINGER_IGNITE, true, nullptr, aurEff);
        owner->CastSpell(owner, HarbingerOfFlame::SPELL_HARBINGER_KINDLE, true, nullptr, aurEff);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(HarbingerOfFlame::SPELL_HARBINGER_KINDLE);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_enchant_harbinger_of_flame::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_enchant_harbinger_of_flame::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_harbinger_of_flame::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_harbinger_of_flame()
{
    RegisterSpellScript(spell_enchant_harbinger_of_flame);
}

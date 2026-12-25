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

// Custom: classless enchants W1, Consumed by Fire: the scripts (EnchantConsumedByFire.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantConsumedByFire.h"
#include "EnchantHotStreak.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "Unit.h"

using namespace MysticEnchants;
using namespace MysticEnchants::ConsumedByFire;

// 226500 - the slotted enchant. Unslotted (or the aura gone at logout), the keep buff goes with it.
class spell_custom_consumed_by_fire_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_consumed_by_fire_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_CONSUMED_BY_FIRE_KEEP);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_consumed_by_fire_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 226501 - clause 2: a direct Soul Fire hit counts toward Hot Streak (a crit heats up, a non-crit resets). The row is
// Soul Fire's class bit and direct magic damage; a Soul Fire made instant by Molten Core, Empowered Imp or Soulburn is
// not a triggered cast, so it counts too.
class spell_custom_consumed_by_fire_hot_streak : public AuraScript
{
    PrepareAuraScript(spell_custom_consumed_by_fire_hot_streak);

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == owner && CountsTowardHotStreak(OriginalOf(spellInfo->Id)) &&
            IsClauseActive(owner, ENCHANT_CONSUMED_BY_FIRE, CLAUSE_HOT_STREAK);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        HotStreak::CountHit(GetTarget(), (eventInfo.GetHitMask() & PROC_EX_CRITICAL_HIT) != 0);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_consumed_by_fire_hot_streak::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_consumed_by_fire_hot_streak::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 226502 - clause 4: a Soul Fire cast that won the row's roll (20%, Proc Chance included) grants the keep buff.
class spell_custom_consumed_by_fire_keep_roll : public AuraScript
{
    PrepareAuraScript(spell_custom_consumed_by_fire_keep_roll);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_CONSUMED_BY_FIRE_KEEP });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetUnitOwner();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == owner && RollsKeep(OriginalOf(spellInfo->Id)) &&
            IsClauseActive(owner, ENCHANT_CONSUMED_BY_FIRE, CLAUSE_KEEP_BACKDRAFT);
    }

    void HandleProc(AuraEffect const* aurEff, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(GetTarget(), SPELL_CONSUMED_BY_FIRE_KEEP, true, nullptr, aurEff);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_consumed_by_fire_keep_roll::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_consumed_by_fire_keep_roll::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
    }
};

// 54274, 54276, 54277 - Backdraft (the charges): while the keep buff is up and the clause active, a cast that would
// spend a charge does not. A CheckProc that returns false takes no charge; the cast-time and global cooldown cuts are
// spell modifiers set at the cast's start, so they still apply. Nothing changes for anyone else.
class spell_custom_consumed_by_fire_backdraft : public AuraScript
{
    PrepareAuraScript(spell_custom_consumed_by_fire_backdraft);

    bool CheckProc(ProcEventInfo& /*eventInfo*/)
    {
        Unit* owner = GetUnitOwner();
        return SpendsBackdraftCharge(owner->HasAura(SPELL_CONSUMED_BY_FIRE_KEEP),
                                     IsClauseActive(owner, ENCHANT_CONSUMED_BY_FIRE, CLAUSE_KEEP_BACKDRAFT));
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_consumed_by_fire_backdraft::CheckProc);
    }
};

// 11366 - Pyroblast, clause 3: a hit refreshes the caster's Corruption on the target, duration only (as Everlasting
// Affliction: amount, crit and the tick counter of Contagion are untouched).
class spell_custom_consumed_by_fire_pyroblast : public SpellScript
{
    PrepareSpellScript(spell_custom_consumed_by_fire_pyroblast);

    bool _hit = false;

    // A reflected spell reaches AfterHit too, with the caster as its target.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_hit || !caster || !target || !RefreshesCorruption(OriginalOf(GetSpellInfo()->Id)) ||
            !IsClauseActive(caster, ENCHANT_CONSUMED_BY_FIRE, CLAUSE_CORRUPTION))
            return;

        ObjectGuid const casterGuid = caster->GetGUID();
        for (auto const& [spellId, application] : target->GetAppliedAuras())
        {
            Aura* aura = application->GetBase();
            if (aura->GetCasterGUID() == casterGuid && IsCorruption(OriginalOf(spellId)))
                aura->RefreshDuration();
        }
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_consumed_by_fire_pyroblast::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_consumed_by_fire_pyroblast::HandleAfterHit);
    }
};

void AddSC_custom_enchant_consumed_by_fire()
{
    RegisterSpellScript(spell_custom_consumed_by_fire_enchant);
    RegisterSpellScript(spell_custom_consumed_by_fire_hot_streak);
    RegisterSpellScript(spell_custom_consumed_by_fire_keep_roll);
    RegisterSpellScript(spell_custom_consumed_by_fire_backdraft);
    RegisterSpellScript(spell_custom_consumed_by_fire_pyroblast);
}

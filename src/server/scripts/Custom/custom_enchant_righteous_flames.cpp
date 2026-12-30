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

// Custom: classless enchants W3, Righteous Flames: the scripts (EnchantRighteousFlames.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "EnchantRighteousFlames.h"
#include "EnchantTwins.h"
#include "EngagementMechanics.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <algorithm>
#include <list>
#include <vector>

// 226800 - Righteous Flames, the slotted enchant. Its spell_proc row is every finished Fire or Holy spell cast (family
// 0, phase CAST, so before the spell's hit; triggered casts never proc). A mage or warlock Fire spell with a base cast
// time (RighteousFlames::IsFireBuilder) adds 1 sec to the caster's Holy Fire on its target and a stack of Righteous
// Flames; a Holy Fire (or a spell that counts as it) cast at 5 stacks spends them for Righteous Blaze at its target and
// up to 5 enemies near it. The removal of the enchant takes the stacks away (an unslot, a build swap, the logout).
class spell_custom_righteous_flames_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_righteous_flames_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::RighteousFlames::SPELL_RIGHTEOUS_FLAMES_BUFF,
            MysticEnchants::RighteousFlames::SPELL_RIGHTEOUS_BLAZE });
    }

    static bool IsBuilder(SpellInfo const* spellInfo)
    {
        int32 const baseCastMs = spellInfo->CastTimeEntry ? spellInfo->CastTimeEntry->CastTime : 0;
        return MysticEnchants::RighteousFlames::IsFireBuilder(spellInfo->Id, spellInfo->SpellFamilyName,
            spellInfo->SchoolMask, baseCastMs, spellInfo->IsChanneled());
    }

    static bool IsHolyFire(SpellInfo const* spellInfo)
    {
        return MysticEnchants::OriginalOf(spellInfo->Id) == MysticEnchants::RighteousFlames::SPELL_HOLY_FIRE;
    }

    // The cast's unit target. A ground spell (Flamestrike, Rain of Fire) has none: then the caster's selected unit.
    static Unit* TargetOf(Player* caster, ProcEventInfo& eventInfo, bool orSelected)
    {
        Spell const* spell = eventInfo.GetProcSpell();
        Unit* target = spell ? spell->m_targets.GetUnitTarget() : nullptr;
        if (!target && orSelected)
            target = caster->GetSelectedUnit();
        return target && target != caster ? target : nullptr;
    }

    // The nearest living enemies within 8 yd of `target`, not `target`, splash targets (Engagement), attackable, in
    // line of sight of `target`, and not held by a crowd control that damage breaks; up to 5.
    static std::vector<Unit*> FindBlazeTargets(Unit* caster, Unit* target)
    {
        float const radius = MysticEnchants::RighteousFlames::BLAZE_RADIUS;
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, radius);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, radius);

        std::vector<Unit*> found;
        for (Unit* unit : nearby)
            if (unit != target && unit != caster && unit->IsAlive() &&
                Engagement::IsSplashTarget(unit, caster, target) && caster->IsValidAttackTarget(unit) &&
                !unit->HasBreakableByDamageCrowdControlAura() && target->IsWithinLOSInMap(unit))
                found.push_back(unit);

        std::sort(found.begin(), found.end(), [target](Unit const* a, Unit const* b)
        {
            return target->GetExactDistSq(a) < target->GetExactDistSq(b);
        });
        found.resize(MysticEnchants::RighteousFlames::BlazeExtraCount(found.size()));
        return found;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && eventInfo.GetActor() == GetTarget() && GetTarget()->IsPlayer() &&
            (IsBuilder(spellInfo) || IsHolyFire(spellInfo)) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_RIGHTEOUS_FLAMES,
                MysticEnchants::RighteousFlames::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Player* caster = GetTarget()->ToPlayer();
        if (IsHolyFire(eventInfo.GetSpellInfo()))
            Spend(caster, TargetOf(caster, eventInfo, false));
        else
            Build(caster, TargetOf(caster, eventInfo, true));
    }

    // A Fire cast: 1 sec more on the caster's Holy Fire on `target` (or the spell that counts as it), and a stack.
    // Holy Fire's tick count follows its current maximum (AuraEffect::GetTotalTicks), so the extra second is one
    // more tick unhasted and exactly 1 sec of damage when hasted; the per-tick amount is unchanged.
    static void Build(Player* caster, Unit* target)
    {
        if (target)
        {
            ObjectGuid const casterGuid = caster->GetGUID();
            uint32 const holyFireId = MysticEnchants::Twins::OwnAuraIdCountingAs(target, casterGuid,
                MysticEnchants::RighteousFlames::SPELL_HOLY_FIRE);
            if (Aura* holyFire = target->GetAura(holyFireId, casterGuid))
            {
                if (!holyFire->IsRemoved() && holyFire->GetDuration() > 0)
                {
                    holyFire->SetMaxDuration(MysticEnchants::RighteousFlames::Extended(holyFire->GetMaxDuration()));
                    holyFire->SetDuration(MysticEnchants::RighteousFlames::Extended(holyFire->GetDuration()));
                }
            }
        }

        // AddAura on the buff already there adds a stack (CumulativeAura 5) and refreshes its duration.
        caster->AddAura(MysticEnchants::RighteousFlames::SPELL_RIGHTEOUS_FLAMES_BUFF, caster);
    }

    // A Holy Fire cast at 5 stacks: they go, and the blaze hits the Holy Fire's target and up to 5 enemies near it.
    static void Spend(Player* caster, Unit* target)
    {
        Aura* stacks = caster->GetAura(MysticEnchants::RighteousFlames::SPELL_RIGHTEOUS_FLAMES_BUFF);
        if (!target || !stacks || !MysticEnchants::RighteousFlames::Spends(
                MysticEnchants::RighteousFlames::SPELL_HOLY_FIRE, stacks->GetStackAmount()))
            return;

        stacks->Remove();
        if (!target->IsAlive() || !caster->IsValidAttackTarget(target))
            return;

        std::vector<Unit*> victims = FindBlazeTargets(caster, target);
        victims.insert(victims.begin(), target);
        for (Unit* victim : victims)
        {
            // The spell carries NO_THREAT, so it does not start the fight
            Engagement::StartFight(caster, victim);
            caster->CastSpell(victim, MysticEnchants::RighteousFlames::SPELL_RIGHTEOUS_BLAZE, true);
        }
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::RighteousFlames::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_righteous_flames_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_righteous_flames_enchant::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_righteous_flames_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

void AddSC_custom_enchant_righteous_flames()
{
    RegisterSpellScript(spell_custom_righteous_flames_enchant);
}

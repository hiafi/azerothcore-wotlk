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
// Custom: classless enchants W2, Splintering Ice: the scripts (EnchantAmpIceLance.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "CellImpl.h"
#include "EnchantAmpIceLance.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include <list>

// 226980 - Splintering Ice, the slotted enchant. Its spell_proc row is every landed harmful spell hit (family 0,
// phase HIT); Ice Lance, or a spell that counts as it, launches the splinter 226981 at the nearest other enemy within
// 8 yd of its target that is in combat with the caster. A triggered cast never procs.
class spell_custom_amp_ice_lance_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_amp_ice_lance_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::AmpIceLance::SPELL_SPLINTER });
    }

    // The nearest living enemy within 8 yd of `target`, not `target`, in combat with the caster, attackable, in line
    // of sight of `target`, and not held by a crowd control that damage breaks. Null when there is none.
    static Unit* FindSplinterTarget(Unit* caster, Unit* target)
    {
        std::list<Unit*> nearby;
        Acore::AnyUnfriendlyUnitInObjectRangeCheck check(target, caster, MysticEnchants::AmpIceLance::SPLINTER_RADIUS);
        Acore::UnitListSearcher<Acore::AnyUnfriendlyUnitInObjectRangeCheck> searcher(target, nearby, check);
        Cell::VisitObjects(target, searcher, MysticEnchants::AmpIceLance::SPLINTER_RADIUS);

        Unit* best = nullptr;
        float bestDist = 0.0f;
        for (Unit* unit : nearby)
        {
            if (unit == target || unit == caster || !unit->IsAlive() || !unit->IsInCombatWith(caster) ||
                !caster->IsValidAttackTarget(unit) || unit->HasBreakableByDamageCrowdControlAura() ||
                !target->IsWithinLOSInMap(unit))
                continue;

            float const dist = target->GetExactDist(unit);
            if (!best || dist < bestDist)
            {
                best = unit;
                bestDist = dist;
            }
        }
        return best;
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        Unit* target = eventInfo.GetActionTarget();
        return spellInfo && target && target != GetTarget() &&
            MysticEnchants::AmpIceLance::Splinters(MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_AMP_ICE_LANCE,
                MysticEnchants::AmpIceLance::CLAUSE);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* caster = GetTarget();
        if (Unit* splinterTarget = FindSplinterTarget(caster, eventInfo.GetActionTarget()))
            caster->CastSpell(splinterTarget, MysticEnchants::AmpIceLance::SPELL_SPLINTER, true);
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_amp_ice_lance_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_amp_ice_lance_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
    }
};

// 226981 - Splintering Ice, the copy. Family 0, so the Mage case of the done-damage mods (Ice Lance's icon-186 triple,
// Frostbite Mastery, Ice Shards) never runs for it; this applies the triple itself, on its own target only. OnHit
// comes after the done and taken bonuses and before the crit multiplier, as for Ice Lance's own triple.
class spell_custom_amp_ice_lance_splinter : public SpellScript
{
    PrepareSpellScript(spell_custom_amp_ice_lance_splinter);

    void HandleHit()
    {
        Unit* caster = GetCaster();
        Unit* victim = GetHitUnit();
        int32 const damage = GetHitDamage();
        if (!caster || !victim || damage <= 0)
            return;

        Unit const* owner = caster->GetOwner() ? caster->GetOwner() : caster;
        bool const frozen = victim->HasAuraState(AURA_STATE_FROZEN) ||
            victim->HasAura(MysticEnchants::AmpIceLance::SPELL_SHATTERING_COLD, caster->GetGUID());
        float const factor = MysticEnchants::AmpIceLance::FrozenMultiplier(frozen,
            owner->HasAura(MysticEnchants::AmpIceLance::SPELL_GLYPH_OF_ICE_LANCE),
            victim->GetLevel() > owner->GetLevel());
        if (factor != 1.0f)
            SetHitDamage(int32(damage * factor));
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_amp_ice_lance_splinter::HandleHit);
    }
};

void AddSC_custom_enchant_amp_ice_lance()
{
    RegisterSpellScript(spell_custom_amp_ice_lance_enchant);
    RegisterSpellScript(spell_custom_amp_ice_lance_splinter);
}

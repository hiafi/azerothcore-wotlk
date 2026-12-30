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

// Custom: classless enchants W5, Fire Watch: the scripts (EnchantFireWatch.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantFireWatch.h"
#include "EnchantTrapDamage.h"
#include "EngagementMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <list>

namespace
{
    // The explosion at the charge's place, so a charge whose target died still hits the enemies near it.
    void Explode(Unit* caster, Unit* target)
    {
        SpellCastTargets targets;
        targets.SetDst(*target);
        caster->CastSpell(targets,
            sSpellMgr->AssertSpellInfo(MysticEnchants::FireWatch::SPELL_EXPLOSIVE_CHARGE_BLAST), nullptr,
            TRIGGERED_FULL_MASK);
    }

    // The trap damage hook (MysticEnchants::TrapDamage): a landed trap hit or tick gives a Fire Watch stack, at most
    // one a second. The hook already checked the enchant aura; the clause is checked here.
    void OnTrapHit(Player* hunter, Unit* /*target*/, SpellInfo const* /*spellInfo*/,
        MysticEnchants::TrapDamage::Path /*path*/, uint32 /*damage*/, bool /*crit*/)
    {
        using namespace MysticEnchants::FireWatch;
        if (!hunter->IsAlive() || !MysticEnchants::IsClauseActive(hunter, MysticEnchants::ENCHANT_FIRE_WATCH,
            CLAUSE_STACKS))
            return;

        Aura const* buff = hunter->GetAura(SPELL_FIRE_WATCH_BUFF);
        if (!GrantsStack(buff != nullptr, buff ? buff->GetDuration() : 0, buff ? buff->GetMaxDuration() : 0))
            return;

        hunter->CastSpell(hunter, SPELL_FIRE_WATCH_BUFF, true);
    }

    // Each trap hit or tick, before crit and the target's taken modifiers: 5% more per Fire Watch stack.
    void ModifyTrapDamage(Player* hunter, Unit* /*target*/, SpellInfo const* /*spellInfo*/,
        MysticEnchants::TrapDamage::Path /*path*/, uint32& damage)
    {
        using namespace MysticEnchants::FireWatch;
        Aura const* buff = hunter->GetAura(SPELL_FIRE_WATCH_BUFF);
        if (!buff || !MysticEnchants::IsClauseActive(hunter, MysticEnchants::ENCHANT_FIRE_WATCH, CLAUSE_STACKS))
            return;

        damage = Boosted(damage, buff->GetStackAmount());
    }
}

// 227310 - Fire Watch, the slotted enchant: the stacks go with it. It is taken off by an unslot, a build swap and the
// logout. A charge already on an enemy stays, but does not explode (the explosion asks the clause).
class spell_custom_fire_watch_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_fire_watch_enchant);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(MysticEnchants::FireWatch::SPELL_FIRE_WATCH_BUFF);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_fire_watch_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 60103 Lava Lash, 226361 Ice Lash, 227471 Lava Sweep (count as Lava Lash): second bindings beside
// spell_sha_stoneskin_grant (and spell_custom_ice_lash, spell_custom_lava_sweep). A landed hit while the clause is active
// leaves an Explosive Charge on the target; a charge of this caster already on it explodes first, then goes without
// exploding again. A miss, dodge or parry leaves none.
class spell_custom_fire_watch_lash : public SpellScript
{
    PrepareSpellScript(spell_custom_fire_watch_lash);

    bool _hit = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer() &&
            MysticEnchants::FireWatch::LeavesCharge(MysticEnchants::OriginalOf(GetSpellInfo()->Id));
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::FireWatch::SPELL_EXPLOSIVE_CHARGE,
            MysticEnchants::FireWatch::SPELL_EXPLOSIVE_CHARGE_BLAST });
    }

    // A reflected spell reaches the hit hooks too, with the caster as its target: it is not SPELL_MISS_NONE here.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleAfterHit()
    {
        using namespace MysticEnchants::FireWatch;
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        // Lava Sweep's cone: the charge goes on its main target only (W6; Lava Lash's target is always the main one).
        if (!_hit || !caster || !target || target == caster || !target->IsAlive() || target != GetExplTargetUnit() ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_FIRE_WATCH, CLAUSE_CHARGE))
            return;

        if (Aura* old = target->GetAura(SPELL_EXPLOSIVE_CHARGE, caster->GetGUID()))
        {
            Explode(caster, target);
            old->Remove();
        }

        caster->CastSpell(target, SPELL_EXPLOSIVE_CHARGE, true);
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_fire_watch_lash::HandleBeforeHit);
        AfterHit += SpellHitFn(spell_custom_fire_watch_lash::HandleAfterHit);
    }
};

// 227311 - Explosive Charge: explodes at its place when it expires or its target dies. A caster who is dead, gone from
// the map or without the clause (unslotted) gets nothing: the charge fizzles.
class spell_custom_fire_watch_charge : public AuraScript
{
    PrepareAuraScript(spell_custom_fire_watch_charge);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::FireWatch::SPELL_EXPLOSIVE_CHARGE_BLAST });
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        using namespace MysticEnchants::FireWatch;
        if (!Explodes(GetTargetApplication()->GetRemoveMode()))
            return;

        Unit* caster = GetCaster();
        if (!caster || !caster->IsAlive() || !caster->IsInWorld() || caster->GetMap() != GetTarget()->GetMap() ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_FIRE_WATCH, CLAUSE_CHARGE))
            return;

        Explode(caster, GetTarget());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_fire_watch_charge::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227312 - Explosive Charge, the explosion: only splash targets (Engagement) around the spot, as Frost Bomb's; the
// charged target always is one, the Lash hit it.
class spell_custom_fire_watch_blast : public SpellScript
{
    PrepareSpellScript(spell_custom_fire_watch_blast);

    void FilterTargets(std::list<WorldObject*>& targets)
    {
        Unit* caster = GetCaster();
        WorldLocation const* dest = GetExplTargetDest();
        if (!caster || !dest)
        {
            targets.clear();
            return;
        }

        Engagement::KeepSplashTargetsAt(targets, caster, *dest);
    }

    void Register() override
    {
        OnObjectAreaTargetSelect += SpellObjectAreaTargetSelectFn(spell_custom_fire_watch_blast::FilterTargets,
            EFFECT_0, TARGET_UNIT_DEST_AREA_ENEMY);
    }
};

void AddSC_custom_enchant_fire_watch()
{
    RegisterSpellScript(spell_custom_fire_watch_enchant);
    RegisterSpellScript(spell_custom_fire_watch_lash);
    RegisterSpellScript(spell_custom_fire_watch_charge);
    RegisterSpellScript(spell_custom_fire_watch_blast);

    MysticEnchants::TrapDamage::Listener listener;
    listener.enchantAura = MysticEnchants::FireWatch::SPELL_FIRE_WATCH_AURA;
    listener.onHit = &OnTrapHit;
    listener.modifyDamage = &ModifyTrapDamage;
    MysticEnchants::TrapDamage::Register(listener);
}

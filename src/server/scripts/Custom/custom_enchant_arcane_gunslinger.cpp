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

// Custom: classless enchants W5, Arcane Gunslinger: the scripts (EnchantArcaneGunslinger.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantArcaneGunslinger.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

// 227210 - Arcane Gunslinger, the slotted enchant. Its spell_proc row is every landed ranged auto attack and
// ranged-class spell hit: the owner's own Auto Shot 75 (never the Wild Quiver shot 53254 on its bit) or Arcane Shot
// hit (OriginalOf 3044, and the free 201933), while clause 1 is active, grants a Gunslinger stack. The removal of the
// enchant (an unslot, a build swap, the logout) takes Gunslinger away.
class spell_custom_arcane_gunslinger_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_arcane_gunslinger_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::ArcaneGunslinger::SPELL_GUNSLINGER });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        Unit* owner = GetTarget();
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return eventInfo.GetActor() == owner && owner->IsPlayer() && spellInfo && eventInfo.GetDamageInfo() &&
            eventInfo.GetActionTarget() != owner &&
            MysticEnchants::ArcaneGunslinger::GrantsGunslinger(spellInfo->Id,
                                                               MysticEnchants::OriginalOf(spellInfo->Id)) &&
            MysticEnchants::IsClauseActive(owner, MysticEnchants::ENCHANT_ARCANE_GUNSLINGER,
                                           MysticEnchants::ArcaneGunslinger::CLAUSE_GUNSLINGER);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        MysticEnchants::ArcaneGunslinger::AddStack(GetTarget()->ToPlayer());
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ArcaneGunslinger::Clear(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_arcane_gunslinger_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_arcane_gunslinger_enchant::HandleProc, EFFECT_0,
            SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_arcane_gunslinger_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227211 - Arcane Bullet, the taught shot: cast only while clause 2 is usable. Its ranged weapon need is its own
// EquippedItemClass.
class spell_custom_arcane_gunslinger_bullet : public SpellScript
{
    PrepareSpellScript(spell_custom_arcane_gunslinger_bullet);

    SpellCastResult HandleCheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_ARCANE_GUNSLINGER,
                                              MysticEnchants::ArcaneGunslinger::CLAUSE_ARCANE_BULLET)
            ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_arcane_gunslinger_bullet::HandleCheckCast);
    }
};

// 44425 - Arcane Barrage, a second binding beside spell_mage_arcane_barrage: each landed hit of a caster with
// Gunslinger, while clause 1 is active, deals 4% more per stack. Arcane Barrage is family 3, so the family 9 aura's
// spell modifier cannot reach it. OnHit runs before the crit roll and the target's taken modifiers. A caster without
// Gunslinger (every Classic mage) is not changed.
class spell_custom_arcane_gunslinger_barrage : public SpellScript
{
    PrepareSpellScript(spell_custom_arcane_gunslinger_barrage);

    bool _hit = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer();
    }

    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _hit = missInfo == SPELL_MISS_NONE;
    }

    void HandleOnHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!_hit || !caster || !target || caster == target)
            return;

        _hit = false;
        uint8 const stacks = MysticEnchants::ArcaneGunslinger::Stacks(caster);
        int32 damage = GetHitDamage();
        if (!stacks || damage <= 0 ||
            !MysticEnchants::IsClauseActive(caster, MysticEnchants::ENCHANT_ARCANE_GUNSLINGER,
                                            MysticEnchants::ArcaneGunslinger::CLAUSE_GUNSLINGER))
            return;

        SetHitDamage(AddPct(damage, MysticEnchants::ArcaneGunslinger::BarrageBonusPct(stacks)));
    }

    void Register() override
    {
        BeforeHit += BeforeSpellHitFn(spell_custom_arcane_gunslinger_barrage::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_arcane_gunslinger_barrage::HandleOnHit);
    }
};

// 44401 - Missile Barrage, a second binding beside spell_mage_missile_barrage_proc: gaining the buff from any source
// (the talent, an enchant's cast) or refreshing it removes Gunslinger from a character with the enchant. Nothing for
// anyone else.
class spell_custom_arcane_gunslinger_missile_barrage : public AuraScript
{
    PrepareAuraScript(spell_custom_arcane_gunslinger_missile_barrage);

    void HandleApply(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::ArcaneGunslinger::OnMissileBarrageGained(GetTarget());
    }

    void Register() override
    {
        AfterEffectApply += AuraEffectApplyFn(spell_custom_arcane_gunslinger_missile_barrage::HandleApply, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL_OR_REAPPLY_MASK);
    }
};

void AddSC_custom_enchant_arcane_gunslinger()
{
    RegisterSpellScript(spell_custom_arcane_gunslinger_enchant);
    RegisterSpellScript(spell_custom_arcane_gunslinger_bullet);
    RegisterSpellScript(spell_custom_arcane_gunslinger_barrage);
    RegisterSpellScript(spell_custom_arcane_gunslinger_missile_barrage);
}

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

// Custom: classless enchants W6, Molten Earth: the scripts (EnchantMoltenEarth.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantMoltenEarth.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "Unit.h"

// 227510 - Molten Earth, the slotted enchant. Its spell_proc row is every Fire magic hit that crit (triggered casts
// too); clause 2 turns it into Super Hot, except for Flametongue Attack, Lava Lash and the patch. Its removal (unslot,
// logout) takes Super Hot and Super Heated away.
class spell_custom_molten_earth_enchant : public AuraScript
{
    PrepareAuraScript(spell_custom_molten_earth_enchant);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::MoltenEarth::SPELL_SUPER_HOT });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        SpellInfo const* spellInfo = eventInfo.GetSpellInfo();
        return spellInfo && MysticEnchants::MoltenEarth::GrantsSuperHot(spellInfo->Id,
            MysticEnchants::OriginalOf(spellInfo->Id), spellInfo->GetSchoolMask(),
            (eventInfo.GetHitMask() & PROC_HIT_CRITICAL) != 0) &&
            MysticEnchants::IsClauseActive(GetTarget(), MysticEnchants::ENCHANT_MOLTEN_EARTH,
                MysticEnchants::MoltenEarth::CLAUSE_SUPER_HOT);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& /*eventInfo*/)
    {
        PreventDefaultAction();
        GetTarget()->CastSpell(GetTarget(), MysticEnchants::MoltenEarth::SPELL_SUPER_HOT, true);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::MoltenEarth::OnEnchantRemoved(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_molten_earth_enchant::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_molten_earth_enchant::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_molten_earth_enchant::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 227513, 227514 - Super Heated, the mage and the shaman half. One aura cannot name two families, so the two are given
// together; when either goes (its charge spent, expired, removed), the other goes too.
class spell_custom_molten_earth_super_heated : public AuraScript
{
    PrepareAuraScript(spell_custom_molten_earth_super_heated);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::MoltenEarth::OnSuperHeatedRemoved(GetTarget(), GetId());
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_molten_earth_super_heated::HandleRemove, EFFECT_0,
            SPELL_AURA_ADD_PCT_MODIFIER, AURA_EFFECT_HANDLE_REAL);
    }
};

// 60103 Lava Lash, 226361 Ice Lash, 227471 Lava Sweep (count as Lava Lash): beside their other bindings. Super Hot is
// read and spent at the cast (clause 2, hit or not, as a charge would be): every target's hit is raised, a Super Hot a
// Fire crit grants during the hits stays, and after the cast Super Heated is granted. A landed hit on the main target leaves the patch (clause 1), once per cast.
class spell_custom_molten_earth_lash : public SpellScript
{
    PrepareSpellScript(spell_custom_molten_earth_lash);

    int32 _superHotPct = 0;
    bool _landed = false;
    bool _patched = false;

    bool Load() override
    {
        return GetCaster()->IsPlayer() && MysticEnchants::OriginalOf(GetSpellInfo()->Id) ==
            MysticEnchants::MoltenEarth::SPELL_LAVA_LASH;
    }

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        using namespace MysticEnchants::MoltenEarth;
        return ValidateSpellInfo({ SPELL_MOLTEN_EARTH_PATCH, SPELL_SUPER_HOT, SPELL_SUPER_HEATED,
            SPELL_SUPER_HEATED_SHAMAN });
    }

    void HandleOnCast()
    {
        _superHotPct = MysticEnchants::MoltenEarth::SuperHotPct(GetCaster());
        if (_superHotPct > 0)
            MysticEnchants::MoltenEarth::SpendSuperHot(GetCaster()->ToPlayer());
    }

    // A reflected spell reaches the hit hooks too, with the caster as its target: it is not SPELL_MISS_NONE here.
    void HandleBeforeHit(SpellMissInfo missInfo)
    {
        _landed = missInfo == SPELL_MISS_NONE;
    }

    void HandleHit()
    {
        if (_superHotPct > 0)
            SetHitDamage(MysticEnchants::MoltenEarth::SuperHotDamage(GetHitDamage(), _superHotPct));
    }

    void HandleAfterHit()
    {
        Unit* target = GetHitUnit();
        if (!MysticEnchants::MoltenEarth::LeavesPatch(_landed, target && target == GetExplTargetUnit(), _patched))
            return;

        _patched = true;
        MysticEnchants::MoltenEarth::LeavePatch(GetCaster()->ToPlayer(), target);
    }

    void HandleAfterCast()
    {
        if (_superHotPct > 0)
            MysticEnchants::MoltenEarth::GrantSuperHeated(GetCaster()->ToPlayer());
    }

    void Register() override
    {
        OnCast += SpellCastFn(spell_custom_molten_earth_lash::HandleOnCast);
        BeforeHit += BeforeSpellHitFn(spell_custom_molten_earth_lash::HandleBeforeHit);
        OnHit += SpellHitFn(spell_custom_molten_earth_lash::HandleHit);
        AfterHit += SpellHitFn(spell_custom_molten_earth_lash::HandleAfterHit);
        AfterCast += SpellCastFn(spell_custom_molten_earth_lash::HandleAfterCast);
    }
};

void AddSC_custom_enchant_molten_earth()
{
    RegisterSpellScript(spell_custom_molten_earth_enchant);
    RegisterSpellScript(spell_custom_molten_earth_super_heated);
    RegisterSpellScript(spell_custom_molten_earth_lash);
}

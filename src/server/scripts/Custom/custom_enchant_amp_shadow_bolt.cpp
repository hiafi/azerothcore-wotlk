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

// Custom: classless enchants W1, Relentless Shadow: the scripts (EnchantAmpShadowBolt.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "DataMap.h"
#include "EnchantAmpShadowBolt.h"
#include "MysticEnchants.h"
#include "ObjectGuid.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

using namespace MysticEnchants;
using namespace MysticEnchants::AmpShadowBolt;

namespace
{
    // The target of the caster's last Shadow Bolt. The stacks are the buff; without it this guid means nothing.
    struct LastTarget : public DataMap::Base
    {
        ObjectGuid guid;
    };

    constexpr char const* LAST_TARGET_KEY = "EnchantAmpShadowBolt.LastTarget";

    uint8 HeldStacks(Unit const* caster)
    {
        Aura const* buff = caster->GetAura(SPELL_AMP_SHADOW_BOLT_BUFF);
        return buff ? buff->GetStackAmount() : 0;
    }
}

// 226900 - Relentless Shadow, the slotted enchant: the stacks go with it (unslot, build swap, logout).
class spell_enchant_amp_shadow_bolt_aura : public AuraScript
{
    PrepareAuraScript(spell_enchant_amp_shadow_bolt_aura);

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        GetTarget()->RemoveAurasDueToSpell(SPELL_AMP_SHADOW_BOLT_BUFF);
    }

    void Register() override
    {
        AfterEffectRemove += AuraEffectRemoveFn(spell_enchant_amp_shadow_bolt_aura::HandleRemove, EFFECT_0,
            SPELL_AURA_DUMMY, AURA_EFFECT_HANDLE_REAL);
    }
};

// 686 - Shadow Bolt: the bonus of the stacks held, then a stack. Only the player's own casts count and benefit:
// triggered casts (procs, copies) do neither. A bolt that misses changes nothing.
class spell_enchant_amp_shadow_bolt : public SpellScript
{
    PrepareSpellScript(spell_enchant_amp_shadow_bolt);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ SPELL_AMP_SHADOW_BOLT_BUFF });
    }

    bool Counts(Unit* caster, Unit* target)
    {
        return caster && target && target != caster && !GetSpell()->IsTriggered() &&
            OriginalOf(GetSpellInfo()->Id) == SPELL_SHADOW_BOLT && IsClauseActive(caster, ENCHANT_AMP_SHADOW_BOLT,
            CLAUSE);
    }

    static bool IsLastTarget(Unit* caster, Unit const* target)
    {
        LastTarget const* last = caster->CustomData.Get<LastTarget>(LAST_TARGET_KEY);
        return last && last->guid == target->GetGUID();
    }

    // Relative, so it commutes with Legion Strength's OnHit and the spell modifiers.
    void HandleOnHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!Counts(caster, target))
            return;

        int32 const pct = BonusPct(HeldStacks(caster), IsLastTarget(caster, target));
        if (pct <= 0)
            return;

        int32 damage = GetHitDamage();
        AddPct(damage, pct);
        SetHitDamage(damage);
    }

    void HandleAfterHit()
    {
        Unit* caster = GetCaster();
        Unit* target = GetHitUnit();
        if (!Counts(caster, target))
            return;

        bool const same = IsLastTarget(caster, target);
        uint8 const stacks = NextStacks(HeldStacks(caster), same);
        caster->CustomData.GetDefault<LastTarget>(LAST_TARGET_KEY)->guid = target->GetGUID();

        Aura* buff = caster->GetAura(SPELL_AMP_SHADOW_BOLT_BUFF);
        if (!buff)
            buff = caster->AddAura(SPELL_AMP_SHADOW_BOLT_BUFF, caster);
        if (!buff)
            return;

        buff->SetStackAmount(stacks);
        buff->RefreshDuration();
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_enchant_amp_shadow_bolt::HandleOnHit);
        AfterHit += SpellHitFn(spell_enchant_amp_shadow_bolt::HandleAfterHit);
    }
};

void AddSC_custom_enchant_amp_shadow_bolt()
{
    RegisterSpellScript(spell_enchant_amp_shadow_bolt_aura);
    RegisterSpellScript(spell_enchant_amp_shadow_bolt);
}

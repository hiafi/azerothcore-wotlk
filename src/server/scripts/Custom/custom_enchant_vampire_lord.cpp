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

// Custom: classless enchants W8, Vampire Lord: the scripts (EnchantVampireLord.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantVampireLord.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"

// 227820 - the enchant's aura. Its spell_proc row lets every damage event with a Shadow school bit through; the rule
// (EnchantVampireLord.h RateOf) decides which count.
class spell_custom_vampire_lord : public AuraScript
{
    PrepareAuraScript(spell_custom_vampire_lord);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::VampireLord::SPELL_VAMPIRE_LORD_HEAL,
            MysticEnchants::VampireLord::SPELL_BEACON_OF_SHADOW,
            MysticEnchants::VampireLord::SPELL_BEACON_OF_SHADOW_HEAL });
    }

    // A bolt still in flight when the player dies heals no one.
    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return GetTarget()->IsAlive() && MysticEnchants::VampireLord::EventRate(GetTarget(), eventInfo) !=
            MysticEnchants::VampireLord::LeechRate::None;
    }

    int32 Percent(SpellEffIndex effect) const
    {
        AuraEffect const* percent = GetEffect(effect);
        return percent ? percent->GetAmount() : 0;
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        Unit* player = GetTarget();
        uint32 const damage = eventInfo.GetDamageInfo()->GetDamage();
        if (MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_VAMPIRE_LORD,
            MysticEnchants::VampireLord::CLAUSE_LEECH))
        {
            bool const direct = MysticEnchants::VampireLord::EventRate(player, eventInfo) ==
                MysticEnchants::VampireLord::LeechRate::Direct;
            MysticEnchants::VampireLord::Leech(player, damage, Percent(direct ? EFFECT_0 : EFFECT_1));
        }

        if (MysticEnchants::OriginalOf(eventInfo.GetSpellInfo()->Id) ==
                MysticEnchants::VampireLord::SPELL_SHADOW_BOLT &&
            MysticEnchants::IsClauseActive(player, MysticEnchants::ENCHANT_VAMPIRE_LORD,
                MysticEnchants::VampireLord::CLAUSE_BEACON))
            MysticEnchants::VampireLord::HealBeacon(player, damage, Percent(EFFECT_2));
    }

    // The enchant is off (unslot, build load, library unlearn): the Beacon goes with it.
    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::VampireLord::RemoveBeacon(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_vampire_lord::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_vampire_lord::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_vampire_lord::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 227822 - Beacon of Shadow: only while its clause is usable. The spell data keeps it to one ally, never the caster.
class spell_custom_beacon_of_shadow : public SpellScript
{
    PrepareSpellScript(spell_custom_beacon_of_shadow);

    SpellCastResult CheckCast()
    {
        return MysticEnchants::IsClauseActive(GetCaster(), MysticEnchants::ENCHANT_VAMPIRE_LORD,
            MysticEnchants::VampireLord::CLAUSE_BEACON) ? SPELL_CAST_OK : SPELL_FAILED_SPELL_UNAVAILABLE;
    }

    void Register() override
    {
        OnCheckCast += SpellCheckCastFn(spell_custom_beacon_of_shadow::CheckCast);
    }
};

void AddSC_custom_enchant_vampire_lord()
{
    RegisterSpellScript(spell_custom_beacon_of_shadow);
    RegisterSpellScript(spell_custom_vampire_lord);
}

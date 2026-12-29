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

// Custom: classless enchants W9, Seed of Life: the scripts (EnchantSeedOfLife.h). Every effect is gated by
// MysticEnchants::IsClauseActive.

#include "EnchantNatureHeal.h"
#include "EnchantSeedOfLife.h"
#include "MysticEnchants.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"

// 227960 - Seed of Life, the slotted enchant. Its spell_proc row lets each tick of the druid's Rejuvenation,
// Germination and Regrowth through, on a target at full health too.
class spell_custom_seed_of_life : public AuraScript
{
    PrepareAuraScript(spell_custom_seed_of_life);

    bool Validate(SpellInfo const* /*spellInfo*/) override
    {
        return ValidateSpellInfo({ MysticEnchants::SeedOfLife::SPELL_SEED_OF_LIFE_HOT });
    }

    bool CheckProc(ProcEventInfo& eventInfo)
    {
        return eventInfo.GetActionTarget() && MysticEnchants::IsClauseActive(GetTarget(),
            MysticEnchants::ENCHANT_SEED_OF_LIFE, MysticEnchants::SeedOfLife::CLAUSE_PLANT);
    }

    void HandleProc(AuraEffect const* /*aurEff*/, ProcEventInfo& eventInfo)
    {
        PreventDefaultAction();
        // Keeps the seed's tick clock: planted more often than every 3 sec, it would never heal otherwise.
        MysticEnchants::NatureHeal::ApplyHot(GetTarget(), eventInfo.GetActionTarget(),
            MysticEnchants::SeedOfLife::SPELL_SEED_OF_LIFE_HOT);
    }

    void HandleRemove(AuraEffect const* /*aurEff*/, AuraEffectHandleModes /*mode*/)
    {
        MysticEnchants::SeedOfLife::RemoveSeeds(GetTarget());
    }

    void Register() override
    {
        DoCheckProc += AuraCheckProcFn(spell_custom_seed_of_life::CheckProc);
        OnEffectProc += AuraEffectProcFn(spell_custom_seed_of_life::HandleProc, EFFECT_0, SPELL_AURA_DUMMY);
        AfterEffectRemove += AuraEffectRemoveFn(spell_custom_seed_of_life::HandleRemove, EFFECT_0, SPELL_AURA_DUMMY,
            AURA_EFFECT_HANDLE_REAL);
    }
};

// 200560, 200561 - Bloom and its jumps: the seeds on each target. Always the original caster: the previous target
// launches a jump for the druid. Harmony counts the seeds before the hit (spell_dru_harmony_direct), so they go after
// it.
class spell_custom_seed_of_life_bloom : public SpellScript
{
    PrepareSpellScript(spell_custom_seed_of_life_bloom);

    void HandleOnHit()
    {
        Unit* druid = GetOriginalCaster();
        _seeds = MysticEnchants::SeedOfLife::SeedsForBloom(druid, GetHitUnit());
        if (_seeds)
            SetHitHeal(MysticEnchants::SeedOfLife::RaiseBloom(druid, GetHitHeal(), _seeds));
    }

    void HandleAfterHit()
    {
        Unit* druid = GetOriginalCaster();
        Unit* target = GetHitUnit();
        if (_seeds && druid && target)
            MysticEnchants::SeedOfLife::SpendSeeds(druid, target, _seeds);
    }

    void Register() override
    {
        OnHit += SpellHitFn(spell_custom_seed_of_life_bloom::HandleOnHit);
        AfterHit += SpellHitFn(spell_custom_seed_of_life_bloom::HandleAfterHit);
    }

private:
    uint8 _seeds = 0;
};

void AddSC_custom_enchant_seed_of_life()
{
    RegisterSpellScript(spell_custom_seed_of_life);
    RegisterSpellScript(spell_custom_seed_of_life_bloom);
}

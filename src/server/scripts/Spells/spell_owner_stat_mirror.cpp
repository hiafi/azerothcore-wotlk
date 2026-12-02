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

/*
 * Custom: gear-scaling S6 (user ruling 2026-11-30; docs/Systems.md section 5 "What they inherit"). The owner-stat
 * mirror pairs on summons that have no per-class mirror of their own: Balance treants (200618 / 200619) and the
 * shaman's four elementals (202285 / 202286). The owner adds both auras to the summon; this script sets every amount
 * from the owner (OwnerStatMirror) and the second aura's 1 s PERIODIC_DUMMY recalculates both. Warlock demons use
 * spell_warl_demon_aura instead; hunter pets and DK minions keep their own mirrors.
 */

#include "Generated/ShamanData.h"
#include "OwnerStatMirror.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "Unit.h"
#include <array>
#include <cmath>
#include <utility>

namespace
{
    // Treant Mirror / Treant Mirror: Versatility (druid_trigger_spells.py; druid has no generated header).
    constexpr uint32 SPELL_TREANT_MIRROR = 200618;
    constexpr uint32 SPELL_TREANT_MIRROR_VERSATILITY = 200619;

    // Each pair: the crit / haste / Versatility-done aura and the Versatility-taken / healing aura carrying the tick.
    constexpr std::array<std::pair<uint32, uint32>, 2> MIRROR_PAIRS =
    {{
        { SPELL_TREANT_MIRROR, SPELL_TREANT_MIRROR_VERSATILITY },
        { ShamanData::SPELL_ELEMENTAL_MIRROR, ShamanData::SPELL_ELEMENTAL_MIRROR_VERSATILITY }
    }};
}

// 200618, 200619, 202285, 202286 - owner-stat mirror auras on a summon
class spell_gen_owner_stat_mirror : public AuraScript
{
    PrepareAuraScript(spell_gen_owner_stat_mirror);

    void CalculateAmount(AuraEffect const* aurEff, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = true;

        Unit* casterUnit = GetCaster();
        Player const* owner = casterUnit ? casterUnit->ToPlayer() : nullptr;
        Unit const* summon = GetUnitOwner();
        if (!owner || !summon)
        {
            amount = 0;
            return;
        }

        float const versatility = OwnerStatMirror::GetVersatilityPct(owner);
        switch (aurEff->GetAuraType())
        {
            case SPELL_AURA_MOD_CRIT_PCT:
                amount = OwnerStatMirror::GetCritAmount(owner, summon, GetId());
                break;
            case SPELL_AURA_MELEE_SLOW:
                amount = OwnerStatMirror::GetHasteAmount(owner, summon, GetId());
                break;
            case SPELL_AURA_MOD_DAMAGE_PERCENT_DONE:
            case SPELL_AURA_MOD_HEALING_DONE_PERCENT:
                amount = int32(std::lround(versatility));
                break;
            case SPELL_AURA_MOD_DAMAGE_PERCENT_TAKEN:
                amount = -int32(std::lround(versatility / 2.0f));
                break;
            default:
                break;
        }
    }

    void HandleRefresh(AuraEffect const* /*aurEff*/)
    {
        PreventDefaultAction();

        Unit* summon = GetUnitOwner();
        ObjectGuid const casterGuid = GetCasterGUID();
        for (auto const& [mirror, versatility] : MIRROR_PAIRS)
        {
            if (GetId() != versatility)
                continue;

            for (uint32 spellId : { mirror, versatility })
                if (Aura* aura = summon->GetAura(spellId, casterGuid))
                    for (uint8 i = 0; i < MAX_SPELL_EFFECTS; ++i)
                        if (AuraEffect* effect = aura->GetEffect(i))
                            if (effect->GetAuraType() != SPELL_AURA_PERIODIC_DUMMY)
                                effect->RecalculateAmount();
        }
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_gen_owner_stat_mirror::CalculateAmount, EFFECT_ALL,
            SPELL_AURA_ANY);
        // SPELL_AURA_ANY: one class serves both auras of a pair, and only the second has a periodic effect (a fixed
        // aura type would not match the first one's effects, the spell_warl_demon_aura lesson).
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_gen_owner_stat_mirror::HandleRefresh, EFFECT_ALL,
            SPELL_AURA_ANY);
    }
};

void AddSC_owner_stat_mirror_spell_scripts()
{
    RegisterSpellScript(spell_gen_owner_stat_mirror);
}

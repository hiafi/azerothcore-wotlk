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

// Custom: classless enchants W10, Steward of Eternity: the hook functions called from other files
// (EnchantStewardOfEternity.h).

#include "EnchantStewardOfEternity.h"
#include "EnchantAllyHeal.h"
#include "EnchantAllyMarks.h"
#include "EnchantCharges.h"
#include "EnchantDamageStore.h"
#include "EnchantEnergyDrain.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>
#include <limits>
#include <vector>

namespace MysticEnchants::StewardOfEternity
{
    bool IsSteward(Unit const* unit)
    {
        return unit && unit->HasAura(SPELL_STEWARD_OF_ETERNITY_AURA);
    }

    // Each rank of the talent triggers its own buff.
    static void GrantBorrowedTime(Player* player)
    {
        Aura const* talent = player->GetAuraOfRankedSpell(SPELL_BORROWED_TIME_TALENT);
        uint32 const buff = talent ? talent->GetSpellInfo()->Effects[EFFECT_0].TriggerSpell : 0;
        if (!buff)
            return;

        player->RemoveAurasDueToSpell(buff);    // so an old, spent one cannot take the new one with it
        player->CastSpell(player, buff, true);
    }

    void AfterHeal(Player* player, uint32 spellId, Unit const* target, int32 energyCost)
    {
        if (!IsClauseActive(player, ENCHANT_STEWARD_OF_ETERNITY, CLAUSE_HEALS))
            return;

        GrantBorrowedTime(player);

        // The stacks first: the cast that empties the bar counts for the Eternity it releases.
        if (IsClauseActive(player, ENCHANT_STEWARD_OF_ETERNITY, CLAUSE_ETERNITY))
        {
            uint32 const stacks = StacksFor(spellId == SPELL_ALIGN,
                target && target->HasAura(SPELL_TIME_BOUND, player->GetGUID()), player->HasAura(SPELL_ETERNITY));
            for (uint32 stack = 0; stack < stacks; ++stack)
                player->CastSpell(player, SPELL_TEMPORAL_DISTORTION, true);
        }

        EnergyDrain::Drain(player, energyCost);
    }

    void ReleaseAtZeroEnergy(Player* player)
    {
        // Every player's update comes here: the cheap test first.
        if (player->GetPower(POWER_ENERGY))
            return;

        Aura* distortion = player->GetAura(SPELL_TEMPORAL_DISTORTION);
        if (!distortion)
            return;

        uint32 const stacks = distortion->GetStackAmount();
        if (!Releases(player->GetPower(POWER_ENERGY), stacks, player->IsAlive(), player->HasAura(SPELL_ETERNITY)))
            return;

        // The stacks go before Eternity's regeneration counts: the two multiply, and theirs may be negative.
        distortion->Remove();
        if (!IsClauseActive(player, ENCHANT_STEWARD_OF_ETERNITY, CLAUSE_ETERNITY))
            return;

        CustomSpellValues values;
        values.AddSpellMod(SPELLVALUE_BASE_POINT0, EternityBonusPct(stacks));
        values.AddSpellMod(SPELLVALUE_AURA_DURATION, EternityMs(stacks));
        player->CastCustomSpell(SPELL_ETERNITY, values, player, TRIGGERED_FULL_MASK);
    }

    void Synchronize(Player* player)
    {
        if (!IsClauseActive(player, ENCHANT_STEWARD_OF_ETERNITY, CLAUSE_HEALS))
            return;

        float range = SYNCHRONIZE_RANGE;
        player->ApplySpellMod(SPELL_SYNCHRONIZE, SPELLMOD_RANGE, range);   // Arcane Subtlety

        std::vector<Unit*> const allies = AllyMarks::Marked(player, { SPELL_ALIGNED, SPELL_TIME_BOUND }, range,
            SPELL_SYNCHRONIZE_HEAL);
        int32 const pct = SharePct(uint32(allies.size()));
        for (Unit* ally : allies)
            player->CastCustomSpell(SPELL_SYNCHRONIZE_HEAL, SPELLVALUE_BASE_POINT1, pct, ally, true);
    }

    void EternityWave(Player* player, int32 bonusPct)
    {
        // Injured allies only, so these are the ones the wave heals.
        std::vector<Unit*> const allies = AllyHeal::Pick(player, player, ETERNITY_RANGE,
            std::numeric_limits<uint32>::max(), SPELL_ETERNITY_WAVE);
        int32 const pct = WavePct(bonusPct, uint32(allies.size()));
        for (Unit* ally : allies)
            player->CastCustomSpell(SPELL_ETERNITY_WAVE, SPELLVALUE_BASE_POINT1, pct, ally, true);

        if (uint32 const mana = ManaPerWave(player->GetPower(POWER_MANA), player->GetMaxPower(POWER_MANA)))
            player->EnergizeBySpell(player, SPELL_ETERNITY, mana, POWER_MANA);
    }

    void Bind(Player* player, Unit* ally)
    {
        // The running bond ends as if its time were up, on this ally or another, so what it stored is paid. It has to
        // happen before the cast, which would only take it off (one ally at a time).
        Aura* bond = nullptr;
        for (Aura* aura : player->GetSingleCastAuras())
            if (aura->GetId() == SPELL_TIME_BOUND)
                bond = aura;

        if (bond)
            bond->Remove(AURA_REMOVE_BY_EXPIRE);

        player->CastSpell(ally, SPELL_TIME_BOUND, true);
    }

    // Empowered Renew's instant heal, as spell_pri_renew casts it for a Renew: the talent's EFFECT_1 is its percent, 0
    // below the last rank.
    static void CastEmpoweredRenew(Unit* caster, Unit* ally, uint32 healingPart)
    {
        constexpr uint32 ICON_EMPOWERED_RENEW = 3021;
        AuraEffect const* talent = caster->GetDummyAuraEffect(SPELLFAMILY_PRIEST, ICON_EMPOWERED_RENEW, EFFECT_1);
        int32 const heal = talent ? InstantHeal(healingPart, talent->GetAmount()) : 0;
        if (!heal)
            return;

        // The bond ends seconds after its cast. This spell needs a line of sight and the heal over time does not, so
        // without one the ally casts it for the caster.
        Unit* source = caster->IsWithinLOSInMap(ally, VMAP::ModelIgnoreFlags::M2) ? caster : ally;
        source->CastCustomSpell(ally, SPELL_EMPOWERED_RENEW_HEAL, &heal, nullptr, nullptr, true, nullptr, nullptr,
            caster->GetGUID());
    }

    void PayBond(Unit* caster, Unit* ally, int32 store)
    {
        SpellInfo const* button = sSpellMgr->GetSpellInfo(SPELL_TIME_BIND);
        SpellInfo const* hot = sSpellMgr->GetSpellInfo(SPELL_TIME_BIND_HOT);
        if (!button || !hot || !IsClauseActive(caster, ENCHANT_STEWARD_OF_ETERNITY, CLAUSE_HEALS))
            return;

        // The button heals nothing itself: it holds the potency, with Renew's bits for its talents.
        int32 const base = button->Effects[EFFECT_0].CalcValue(caster, nullptr, ally);
        uint32 const part = caster->SpellHealingBonusDone(ally, button, uint32(std::max(base, 0)), DOT, EFFECT_0);
        uint32 const healing = AsRenew(part, ally->SpellHealingBonusTaken(caster, button, part, DOT),
            ally->SpellHealingBonusTaken(caster, hot, part, DOT));

        if (AllyHeal::HealOverTime(caster, ally, SPELL_TIME_BIND_HOT,
            DamageStore::Share(store, TIME_BIND_STORE_PCT) + healing))
            CastEmpoweredRenew(caster, ally, healing);
    }

    static void RemoveFromAllies(Unit* unit, uint32 spellId)
    {
        for (Unit* ally : AllyMarks::Marked(unit, { spellId }, MAX_VISIBILITY_DISTANCE, SPELL_SYNCHRONIZE_HEAL))
            ally->RemoveAurasDueToSpell(spellId, unit->GetGUID());
    }

    void ClearMarks(Unit* unit)
    {
        RemoveFromAllies(unit, SPELL_ALIGNED);
        RemoveFromAllies(unit, SPELL_TIME_BOUND);
    }

    void Clear(Unit* unit)
    {
        // The channel first: its end gives and takes time on the marks.
        Spell const* channel = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        if (channel && channel->GetSpellInfo()->Id == SPELL_SYNCHRONIZE)
            unit->InterruptSpell(CURRENT_CHANNELED_SPELL);

        ClearMarks(unit);
        RemoveFromAllies(unit, SPELL_TIME_BIND_HOT);
        unit->RemoveAurasDueToSpell(SPELL_TEMPORAL_DISTORTION);
        unit->RemoveAurasDueToSpell(SPELL_ETERNITY);
        Charges::Clear(unit, SPELL_SYNCHRONIZE_RECHARGE);
    }
}

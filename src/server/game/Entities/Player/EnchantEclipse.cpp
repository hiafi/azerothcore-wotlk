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

// Custom: classless enchants W2, the one way into Eclipse (EnchantEclipse.h). The rules are the ones
// spell_dru_eclipse_balance (spell_druid_balance.cpp) held before W2; its 30 s limits moved from the aura script into
// the player's CustomData, so the talent and every enchant share them. They live as long as the Player object: a
// logout clears them, as the old members were cleared with the talent aura.

#include "EnchantEclipse.h"
#include "DataMap.h"
#include "DruidMechanics.h"
#include "GameTime.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "Random.h"
#include "SpellAuraEffects.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "Unit.h"

namespace MysticEnchants::Eclipse
{
    namespace
    {
        constexpr char const* LIMITS_KEY = "MysticEnchants.Eclipse.Limits";

        struct LimitsData : public DataMap::Base
        {
            Limits limits;
        };

        Limits CurrentLimits(Unit const* caster)
        {
            LimitsData const* data = caster->CustomData.Get<LimitsData>(LIMITS_KEY);
            return data ? data->limits : Limits{};
        }

        uint32 Now()
        {
            return uint32(GameTime::GetGameTimeMS().count());
        }
    }

    bool SideOf(uint32 spellId, Side& side)
    {
        // Checked by id, not family flag - the Starfire cleave (200337) deliberately shares Starfire's bit and must
        // not proc this. A taught twin counts as its original.
        switch (OriginalOf(spellId))
        {
            case Druid::SPELL_STARFIRE:
                side = Side::Solar;
                return true;
            case Druid::SPELL_WRATH:
                side = Side::Lunar;
                return true;
            default:
                return false;
        }
    }

    AuraEffect const* FindTalent(Unit const* caster)
    {
        if (!caster)
            return nullptr;

        for (uint32 rank : { Druid::SPELL_ECLIPSE_R3, Druid::SPELL_ECLIPSE_R2, Druid::SPELL_ECLIPSE_R1 })
            if (AuraEffect const* talent = caster->GetAuraEffect(rank, EFFECT_0))
                return talent;
        return nullptr;
    }

    Limits GetLimits(Unit const* caster)
    {
        return caster ? CurrentLimits(caster) : Limits{};
    }

    bool CanTrigger(Unit const* caster, Side side)
    {
        if (!caster || !caster->IsPlayer())
            return false;

        // Fail if either Eclipse side is already up. Celestial Alignment is not checked.
        return CanEnter(CurrentLimits(caster), side, caster->HasAura(SPELL_ECLIPSE_SOLAR),
                        caster->HasAura(SPELL_ECLIPSE_LUNAR), Now());
    }

    void Trigger(Unit* caster, Side side, AuraEffect const* talent)
    {
        Player* player = caster ? caster->ToPlayer() : nullptr;
        if (!player || !talent)
            return;

        player->CastCustomSpell(SpellOf(side), SPELLVALUE_BASE_POINT0, talent->GetAmount(), player,
                                TRIGGERED_FULL_MASK);

        LimitsData* data = player->CustomData.GetDefault<LimitsData>(LIMITS_KEY);
        data->limits = AfterEntering(data->limits, side, Now());

        // Balance of Power capstone (talent table 5,2): both effects (EFFECT_0 damage, EFFECT_1 healing) get the
        // talent rank's own amount - a single-mod CastCustomSpell call only overrides EFFECT_0 and leaves EFFECT_1 at
        // its static DBC value, so this needs both SPELLVALUE_BASE_POINT0 and _BASE_POINT1 set together. Only one
        // rank is ever active at a time.
        AuraEffect const* bop = player->GetAuraEffect(Druid::TALENT_BALANCE_OF_POWER_R2, EFFECT_0);
        if (!bop)
            bop = player->GetAuraEffect(Druid::TALENT_BALANCE_OF_POWER_R1, EFFECT_0);

        if (bop)
        {
            CustomSpellValues values;
            values.AddSpellMod(SPELLVALUE_BASE_POINT0, bop->GetAmount());
            values.AddSpellMod(SPELLVALUE_BASE_POINT1, bop->GetAmount());
            player->CastCustomSpell(Druid::SPELL_BALANCE_OF_POWER_BUFF, values, player, TRIGGERED_FULL_MASK);
        }
    }

    bool TryTrigger(Unit* caster, Side side)
    {
        AuraEffect const* talent = FindTalent(caster);
        if (!talent || !CanTrigger(caster, side))
            return false;

        // The talent's proc chance (spell_proc -48516: 100 today), scaled as the proc system scales it for Starfire
        // and Wrath: Aura::CalcProcChance on the talent's own aura (chance modifiers, the Proc Chance stat, the
        // enchants' bonus). The event carries only the actor: the row has no PPM, which would need the hit.
        if (SpellProcEntry const* entry = sSpellMgr->GetSpellProcEntry(talent->GetId()))
        {
            ProcEventInfo event(caster, nullptr, nullptr, 0, 0, 0, 0, nullptr, nullptr, nullptr);
            float const chance = talent->GetBase()->CalcProcChance(*entry, event);
            if (chance < 100.0f && !roll_chance_f(chance))
                return false;
        }

        Trigger(caster, side, talent);
        return true;
    }
}

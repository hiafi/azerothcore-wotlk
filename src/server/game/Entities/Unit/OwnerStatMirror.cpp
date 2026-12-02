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

#include "OwnerStatMirror.h"
#include "Player.h"
#include "SpellAuraEffects.h"
#include "Unit.h"
#include <algorithm>
#include <cmath>

namespace
{
    // A creature's crit is 5 + its crit auras (Unit::GetUnitCriticalChance, Unit::SpellDoneCritChance).
    constexpr float CREATURE_BASE_CRIT_PCT = 5.0f;
}

namespace OwnerStatMirror
{
    int32 GetCritAmount(Player const* owner, Unit const* summon, uint32 mirrorSpellId)
    {
        if (!owner || !summon)
            return 0;

        float spellCrit = 0.0f;
        for (uint8 school = SPELL_SCHOOL_HOLY; school < MAX_SPELL_SCHOOL; ++school)
            spellCrit = std::max(spellCrit,
                owner->GetFloatValue(static_cast<uint16>(PLAYER_SPELL_CRIT_PERCENTAGE1) + school));

        float const meleeCrit = owner->GetFloatValue(PLAYER_CRIT_PERCENTAGE);
        bool const melee = meleeCrit > spellCrit;

        // The crit auras inside the owner number that the summon carries itself too (the Insight and Pack scrolls on a
        // warlock's main demon): they already count once on the summon. Aura 290 is in both owner numbers; aura 52 is
        // in the melee one, aura 57 in the spell one. Group-aware like the engine's own totals.
        auto const shared = [owner, mirrorSpellId](AuraEffect const* auraEffect)
        {
            return auraEffect->GetId() != mirrorSpellId && owner->HasAura(auraEffect->GetId());
        };

        float const sharedCrit = float(summon->GetTotalAuraModifier(SPELL_AURA_MOD_CRIT_PCT, shared) +
            summon->GetTotalAuraModifier(melee ? SPELL_AURA_MOD_WEAPON_CRIT_PERCENT : SPELL_AURA_MOD_SPELL_CRIT_CHANCE,
                shared));

        float const ownerCrit = melee ? meleeCrit : spellCrit;
        return std::max<int32>(0, int32(std::lround(ownerCrit - CREATURE_BASE_CRIT_PCT - sharedCrit)));
    }

    int32 GetHasteAmount(Player const* owner, Unit const* summon, uint32 mirrorSpellId)
    {
        if (!owner || !summon)
            return 0;

        float const castSpeed = owner->GetFloatValue(UNIT_MOD_CAST_SPEED);
        if (castSpeed <= 0.0f)
            return 0;

        // Casting speed auras the summon shares with the owner (Bloodlust, Wrath of Air): already on the summon once.
        auto const shared = [owner, mirrorSpellId](AuraEffect const* auraEffect)
        {
            return auraEffect->GetId() != mirrorSpellId && owner->HasAura(auraEffect->GetId());
        };

        float const sharedMultiplier =
            summon->GetTotalAuraMultiplier(SPELL_AURA_MOD_CASTING_SPEED_NOT_STACK, shared) *
            summon->GetTotalAuraMultiplier(SPELL_AURA_MELEE_SLOW, shared) *
            summon->GetTotalAuraMultiplier(SPELL_AURA_HASTE_SPELLS, shared);

        float const haste = (1.0f / castSpeed) / std::max(sharedMultiplier, 0.01f) - 1.0f;
        return std::max<int32>(0, int32(std::lround(haste * 100.0f)));
    }

    float GetVersatilityPct(Player const* owner)
    {
        return owner ? owner->GetVersatilityPercentage() : 0.0f;
    }
}

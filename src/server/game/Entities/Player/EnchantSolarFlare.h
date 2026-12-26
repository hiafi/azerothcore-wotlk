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

#ifndef AZEROTHCORE_ENCHANT_SOLAR_FLARE_H
#define AZEROTHCORE_ENCHANT_SOLAR_FLARE_H

// Custom: classless enchants W2, Solar Flare (Fire Mage x Balance; working name)
// (.agents/plans/classless-fusions/classless-fusions.CASTER-MAPPING.md section 5, Fire Mage x Balance). The spells are
// apps/dbc-tools/source/world/mystic_enchants_solar_flare.py, the scripts
// src/server/scripts/Custom/custom_enchant_solar_flare.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantSolarFlareTest.cpp).

#include "Define.h"

class Player;
class SpellInfo;

namespace MysticEnchants::SolarFlare
{
    // apps/dbc-tools/lib/mystic_enchants_w2/solar_flare.py
    enum Spells : uint32
    {
        SPELL_SOLAR_FLARE_AURA = 226700,    // clause 1; its proc row is a direct Wrath hit

        SPELL_WRATH            = 5176,
    };

    constexpr uint8 CLAUSE_HOT_STREAK = 1;  // Wrath hits count toward Hot Streak
    constexpr uint8 CLAUSE_SOLAR_FIRE = 2;  // Solar Eclipse also raises Fire damage

    // ---- pure rules ----

    // The percent more damage Solar Eclipse gives a spell through clause 2, on top of what Eclipse already gives it
    // (Druid::ApplyDoneDamagePctMods). Eclipse itself raises Nature (Solar) and Arcane (Lunar) spells; this adds the
    // Solar amount to Fire spells. A spell with Nature in it already has the Solar amount, so it gets nothing more; a
    // Fire and Arcane spell gets it beside Lunar's (both schools' bonuses count, ruling 2026-12-24). The Solar amount
    // is read as the talent reads it: Solar's own amount, at least Celestial Alignment's while that is up, plus the
    // Eclipse Mastery share while either is up. `solar` and `alignment` are 0 when the aura is not up.
    constexpr float SolarFirePct(bool fire, bool nature, float solar, float alignment, float mastery)
    {
        if (!fire || nature)
            return 0.0f;
        float const s = solar > alignment ? solar : alignment;
        return s > 0.0f ? s + mastery : 0.0f;
    }

    // ---- the world side (EnchantSolarFlare.cpp) ----

    // Clause 2: called from Druid::ApplyDoneDamagePctMods for every spell a player deals, above its Nature and Arcane
    // early out. Raises `doneTotalMod` by SolarFirePct while the clause is active, else leaves it.
    void ApplySolarFire(Player* player, SpellInfo const* spellProto, float& doneTotalMod);
}

#endif

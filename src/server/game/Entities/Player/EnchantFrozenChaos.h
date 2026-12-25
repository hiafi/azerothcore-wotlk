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

#ifndef AZEROTHCORE_ENCHANT_FROZEN_CHAOS_H
#define AZEROTHCORE_ENCHANT_FROZEN_CHAOS_H

// Custom: classless enchants P1, Frozen Chaos (.agents/plans/classless-fusions/classless-fusions.PILOT-MAPPING.md). The
// spells are apps/dbc-tools/source/world/mystic_enchants_frozen_chaos.py, the scripts
// src/server/scripts/Custom/custom_enchant_frozen_chaos.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantFrozenChaosTest.cpp).

#include "Define.h"
#include <chrono>
#include <optional>

class Player;

namespace MysticEnchants::FrozenChaos
{
    // apps/dbc-tools/lib/mystic_enchants_p1/frozen_chaos.py
    enum Spells : uint32
    {
        SPELL_FROZEN_CHAOS_AURA     = 226300,
        SPELL_FROZEN_CHAOS_CHARGE   = 226301,   // the visible charges (stacks): 4, 20 s
        SPELL_CHAOS_BOLT            = 50796,    // the player's; its copies are other ids and spend nothing
        SPELL_FROSTBOLT             = 116,
        SPELL_ICE_LANCE             = 30455,
        SPELL_CONE_OF_COLD          = 120,
        SPELL_FROST_SHOCK           = 8056,
    };

    constexpr uint8 CLAUSE = 1;

    // ---- pure rules ----

    // A crit with one of these grants a charge. Exact ids: item and creature spells share the class masks.
    constexpr bool GrantsCharge(uint32 spellId)
    {
        return spellId == SPELL_FROSTBOLT || spellId == SPELL_ICE_LANCE || spellId == SPELL_CONE_OF_COLD ||
            spellId == SPELL_FROST_SHOCK;
    }

    // The cooldown of Chaos Bolt set aside while charges are up. It keeps its end time, so it runs on meanwhile, and
    // comes back when the last charge is gone.
    class HeldCooldown
    {
    public:
        using TimePoint = std::chrono::system_clock::time_point;

        bool IsHeld() const { return _end.has_value(); }

        // The first charge sets the end time; a later one changes nothing.
        void Hold(TimePoint end)
        {
            if (!_end)
                _end = end;
        }

        // Emberstorm's cooldown cuts reach the held cooldown too.
        void Reduce(std::chrono::milliseconds amount)
        {
            if (_end)
                *_end -= std::chrono::duration_cast<TimePoint::duration>(amount);
        }

        // Ends the hold: the end time to put back, none when nothing was held or its time is up.
        std::optional<TimePoint> Release(TimePoint now)
        {
            std::optional<TimePoint> const end = _end;
            _end.reset();
            return end && *end > now ? end : std::nullopt;
        }

    private:
        std::optional<TimePoint> _end;
    };

    // ---- the player side (EnchantFrozenChaos.cpp) ----

    // The first charge: Chaos Bolt's running cooldown is set aside and cleared, on the client too.
    void OnFirstCharge(Player* player);

    // The last charge is gone: the cooldown comes back, but not under a free Chaos Bolt still casting, which would then
    // fail at its end; it waits for that cast.
    void OnChargesGone(Player* player);

    // Whether the Chaos Bolt being cast is free: decided when the cast starts.
    bool HasCharge(Player const* player);

    // Puts a held cooldown back now (logout; a new cast begun without a charge). Returns whether one came back.
    bool RestoreCooldown(Player* player);

    // A free Chaos Bolt left: no cooldown, one charge less (none when it ran out during the cast).
    void OnFreeBoltCast(Player* player);

    // Warlock::ReduceChaosBoltCooldown, for a cooldown that is set aside.
    void ReduceHeldCooldown(Player* player, uint32 ms);
}

#endif

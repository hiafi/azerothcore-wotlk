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

#ifndef AZEROTHCORE_ENCHANT_SHADOW_CLONE_H
#define AZEROTHCORE_ENCHANT_SHADOW_CLONE_H

// Custom: classless enchants W10, the Shadow (census-w10/WP1-REPORT.md): a clone of the player with its look, its melee
// weapons and a shadow tint. It stands where it is put, fights nobody and cannot be targeted. Its throw is only a look:
// the player casts the real hit, since weapon damage cast by the clone would read the clone's weapon. The shape is
// Akaari's Echo's (RogueMechanics.cpp FireAkaariEcho). The rows are apps/dbc-tools/source/world/mystic_enchants_shared.py.

#include "Define.h"
#include "Duration.h"

class Player;
class Unit;
struct Position;

namespace MysticEnchants::ShadowClone
{
    // apps/dbc-tools/source/world/mystic_enchants_shared.py
    enum Ids : uint32
    {
        SPELL_SHADOW_TINT   = 228340,   // on the clone: the shadowy look, for as long as it stands
        SPELL_SHADOW_THROW  = 228341,   // the clone throws a dagger: a missile without any effect
        NPC_SHADOW          = 300390,
    };

    // How often the clone looks after its player: how late it may be gone after a death, a logout or a map change.
    constexpr Milliseconds WATCH_INTERVAL = 250ms;

    // ---- pure rules ----

    // Whether the clone stays: its player is on the same map (one that logged out is on none), alive, and still has the
    // aura the clone belongs to.
    constexpr bool Stays(bool playerOnMap, bool alive, bool hasAura)
    {
        return playerOnMap && alive && hasAura;
    }

    // ---- the world side (EnchantShadowClone.cpp) ----

    // Puts `player`'s Shadow at `position`; an older one goes. It stays while the player has the aura `whileAura`, at
    // most `lifetime`. That aura may come later in the same script, it is first asked for after WATCH_INTERVAL. False
    // when nothing was summoned.
    bool Summon(Player* player, Position const& position, uint32 whileAura, Milliseconds lifetime);

    // The Shadow goes at once. Nothing happens without one.
    void Dismiss(Player* player);

    // The Shadow turns to `target` and throws a dagger at it. No damage, combat, threat or proc. False without a Shadow
    // or when `target` is not on its map.
    bool Throw(Player* player, Unit* target);
}

#endif

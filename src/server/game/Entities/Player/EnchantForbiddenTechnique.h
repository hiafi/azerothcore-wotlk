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

#ifndef AZEROTHCORE_ENCHANT_FORBIDDEN_TECHNIQUE_H
#define AZEROTHCORE_ENCHANT_FORBIDDEN_TECHNIQUE_H

// Custom: classless enchants W10, Forbidden Technique (Subtlety x hunter shots)
// (.agents/plans/classless-fusions/classless-fusions.HARD-SEVEN-MAPPING.md section 4). The spells are
// apps/dbc-tools/source/world/mystic_enchants_forbidden_technique.py, the scripts
// src/server/scripts/Custom/custom_enchant_forbidden_technique.cpp. The pure rules take plain values, so they are unit
// tested without the world (src/test/server/game/Entities/EnchantForbiddenTechniqueTest.cpp).

#include "Define.h"
#include "SharedDefines.h"

class Player;
class Spell;
class SpellInfo;
class Unit;

namespace MysticEnchants::ForbiddenTechnique
{
    // apps/dbc-tools/lib/mystic_enchants_w10/forbidden_technique.py
    enum Spells : uint32
    {
        SPELL_FORBIDDEN_TECHNIQUE_AURA = 228200,
        SPELL_FORBIDDEN_TECHNIQUE      = 228201,    // taught: the shot
        SPELL_FORBIDDEN_DANCE          = 228202,    // every rule of the enchant hangs on it, never on Shadow Dance
        SPELL_DUSK_DAGGER              = 228203,    // the player's own hit per Ambush

        // The player's spells
        SPELL_AMBUSH                   = 8676,
        SPELL_AMBUSH_TELEPORT          = 203726,    // appears behind the target; Ambush's from Stealth
        SPELL_SHADOW_DANCE             = 51713,     // the real one: many rogue rules check its id
    };

    // The clauses, 1-based (IsClauseActive).
    enum Clauses : uint8
    {
        CLAUSE_TECHNIQUE = 1,    // the shot, the Dance and the way back
    };

    // ---- pure rules ----

    // The player at the shot's cast and again when it lands.
    struct Situation
    {
        bool clauseActive = true;
        bool dancing = false;       // Forbidden Dance is up
        bool inVehicle = false;     // a boss's grab too: the teleport would free the player
        bool onTransport = false;   // the way back would be open sea
    };

    // Whether the shot may be cast, the weapon aside (SpellInfo's own check follows).
    constexpr SpellCastResult CheckShot(Situation const& now)
    {
        if (!now.clauseActive)
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        if (now.dancing)
            return SPELL_FAILED_NOT_READY;

        if (now.inVehicle || now.onTransport)
            return SPELL_FAILED_CANT_DO_THAT_RIGHT_NOW;

        return SPELL_CAST_OK;
    }

    // Whether the landed shot takes the player to the target. The missile flies up to a second, so everything is asked
    // again; an enemy the shot killed gives nothing. `teleporting`: another teleport of the player is under way, and of
    // two only the last one happens.
    constexpr bool StepsIn(Situation const& now, bool playerAlive, bool targetAlive, bool teleporting)
    {
        return playerAlive && targetAlive && !teleporting && CheckShot(now) == SPELL_CAST_OK;
    }

    // Whether a landed spell makes the Shadow throw: the player's own cast of Ambush or a twin of it (`original`,
    // MysticEnchants::OriginalOf) at an enemy that is still alive. The Dusk Dagger is triggered and no Ambush, so it
    // cannot throw another.
    constexpr bool ThrowsDagger(uint32 original, bool triggered, bool dancing, bool clauseActive, bool targetAlive)
    {
        return original == SPELL_AMBUSH && !triggered && dancing && clauseActive && targetAlive;
    }

    // ---- hook functions (EnchantForbiddenTechnique.cpp) ----

    SpellCastResult CheckCast(Unit* caster, SpellInfo const* spellInfo);

    // The shot landed on `target`, its damage dealt: the Shadow stays, the player goes and the Dance starts.
    void OnShotHit(Player* player, Unit* target, SpellInfo const* spellInfo);

    // `spell` landed on `target`, its damage dealt.
    void OnAmbushHit(Player* player, Spell* spell, Unit* target);

    // Forbidden Dance is gone from `player`, for whatever reason: the Shadow goes, and the player goes back to where it
    // stood unless it died or the way is not safe (SafeReturn).
    void OnDanceRemoved(Player* player, bool died);

    // Takes Forbidden Dance off, which runs OnDanceRemoved: the enchant went off, or the player changed the map.
    void EndDance(Unit* unit);
}

#endif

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

#ifndef AZEROTHCORE_ENCHANT_RET_ENH_H
#define AZEROTHCORE_ENCHANT_RET_ENH_H

// Custom: classless enchants W6, Storm Crusader (Retribution x Enhancement) (epic)
// (.agents/plans/classless-fusions/classless-fusions.MELEE-MAPPING.md section 5, Retribution x Enhancement (epic)). The
// spells are apps/dbc-tools/source/world/mystic_enchants_ret_enh.py, the scripts
// src/server/scripts/Custom/custom_enchant_ret_enh.cpp. The pure rules take plain values, so they are unit tested
// without the world (src/test/server/game/Entities/EnchantRetEnhTest.cpp).

#include "Define.h"

class Player;

namespace MysticEnchants::Stormstrike
{
    struct Landed;
}

namespace MysticEnchants::RetEnh
{
    // apps/dbc-tools/lib/mystic_enchants_w6/ret_enh.py
    enum Spells : uint32
    {
        SPELL_RET_ENH_AURA          = 227530,
        SPELL_STORMSTRIKE           = 17364,
        SPELL_MAELSTROM_WEAPON_BUFF = 53817,
    };

    // Clauses (1-based, the order of ENCHANTS in ret_enh.py).
    constexpr uint8 CLAUSE_SEAL = 1;            // Stormstrike adds a seal stack
    constexpr uint8 CLAUSE_ART_OF_WAR = 2;      // each Art of War proc gives 2 Maelstrom Weapon

    constexpr uint8 SEAL_STACKS_PER_STORMSTRIKE = 1;
    constexpr uint8 MAELSTROM_PER_ART_OF_WAR = 2;

    // Seal stacks a landed Stormstrike adds: 1 with an active seal, else none (AddSealStacks needs one).
    constexpr uint8 SealStacksFromStormstrike(bool sealActive)
    {
        return sealActive ? SEAL_STACKS_PER_STORMSTRIKE : 0;
    }

    // Maelstrom Weapon stacks an Art of War proc gives: 2 with a Maelstrom Weapon talent rank (as Frostbrand's grant
    // asks), else none.
    constexpr uint8 MaelstromFromArtOfWar(bool knowsMaelstromWeapon)
    {
        return knowsMaelstromWeapon ? MAELSTROM_PER_ART_OF_WAR : 0;
    }

    // The shared Stormstrike hook's listener (registered by AddSC_custom_enchant_ret_enh). Clause 1: one stack of the
    // active seal; Improved Judgements' +1 marker is neither spent nor made by it.
    void OnStormstrikeLanded(Stormstrike::Landed const& landed);

    // From spell_pal_art_of_war::AfterProc, once per real proc (after its 6 s cooldown and chance). Clause 2: two
    // casts of Maelstrom Weapon 53817 on the player.
    void OnArtOfWarProc(Player* player);
}

#endif

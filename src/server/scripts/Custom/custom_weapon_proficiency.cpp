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

// Custom: every class automatically knows every weapon type it is allowed to equip, instead of
// having to buy the proficiency from a weapon trainer. "Allowed" is whatever SkillRaceClassInfo.dbc
// lists for the player's race/class, i.e. exactly what the trainers would have offered.
// Runs on login, so existing characters are caught up too; already-known spells are skipped.
//
// The same script grants Plate (Warrior, Paladin) and Mail (Hunter, Shaman) from level 1 instead of level 40, from an
// explicit list so no other armor skill is granted. The equip check is skill-only and ignores the
// SkillRaceClassInfo MinLevel, and the level-40 trainer rows are removed in dbc-tools (dungeon-prereqs S1).
// The Classless Hero (class 10, decision 6A) gets every armor type, shields and Dual Wield (28A) from that list, and
// every weapon from its SkillRaceClassInfo rows (apps/dbc-tools/source/world/hero_class.py).

#include "HeroMechanics.h"
#include "ScriptMgr.h"

// The grants live in Hero::GrantLoginProficiencies (HeroMechanics.cpp), so a sim actor or bot can run the same code.
class Custom_WeaponProficiency : public PlayerScript
{
public:
    Custom_WeaponProficiency() : PlayerScript("Custom_WeaponProficiency") { }

    void OnPlayerLogin(Player* player) override
    {
        Hero::GrantLoginProficiencies(player);
    }
};

void AddSC_custom_weapon_proficiency()
{
    new Custom_WeaponProficiency();
}

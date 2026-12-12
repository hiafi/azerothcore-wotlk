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

#ifndef __HEROMECHANICS_H
#define __HEROMECHANICS_H

#include "Define.h"

class Unit;

/*
 * The Classless Hero, player class 10 (Classless Hero plan, .agents/plans/classless-hero/, section 3.1). The id is the
 * empty class slot (SharedDefines.h keeps `//CLASS_UNK = 10`), so every class-indexed array already has its slot.
 * CLASSMASK_ALL_PLAYABLE stays without bit 512: that keeps random bots off the class and makes the creation table
 * loaders refuse a class 10 mask. The Hero's creation data is its own class 10 rows (playercreateinfo, actions,
 * player_class_stats) plus the classMask 0 skill rows its SkillRaceClassInfo bit 512 lets through; the ChrClasses row
 * and the class tables are dbc-tools data (apps/dbc-tools/source/world/hero_class.py). Scripts: custom_hero.cpp.
 */
namespace Hero
{
    constexpr uint8 CLASS_HERO = 10;

    constexpr bool IsHeroClass(uint8 classId) { return classId == CLASS_HERO; }

    bool IsHero(Unit const* unit);

    // A player whose rune switch, IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY), is false: any class but a Death
    // Knight or a Hero. Its runes are null (or frozen, after the GM rune test), so no rune state may be read.
    bool IsRunelessPlayer(Unit const* unit);

    // The character creation gate (decision 2A): on a Classic realm only a GM account may create a Hero; on a Classless
    // realm (worldserver.conf Custom.Realm.Classless) only the Hero may be created.
    constexpr bool MayCreateCharacter(uint8 classId, bool classlessRealm, bool gameMaster)
    {
        if (classlessRealm)
            return IsHeroClass(classId);

        return !IsHeroClass(classId) || gameMaster;
    }
}

#endif

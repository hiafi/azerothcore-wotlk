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

#ifndef __CRITOVERFLOW_H
#define __CRITOVERFLOW_H

#include "SharedDefines.h"

class SpellInfo;
class Unit;
enum WeaponAttackType : uint8;

/*
 * Crit chance above 100% becomes critical strike damage (gear-scaling GS5 S6 / S12). One rule for every user:
 * Splintering Blows (Bear Pulverize / Savage Bite, Druid::GetCritOverflowDamageMult) and Killing Machine Obliterates
 * (DeathKnight::GetKillingMachineCritOverflowMult). The chance is the one the engine rolls (Spell.cpp: the caster's
 * SpellDoneCritChance, then the target's SpellTakenCritChance), so spell mods such as Killing Machine's +80% count.
 * The callers apply the multiplier in OnHit, before the crit bonus, so a crit's damage gains it.
 */
namespace CritOverflow
{
    // The crit chance past 100, in percent points; 0 at or below 100 or with a missing argument.
    float GetChanceAbove100(Unit const* caster, Unit const* target, SpellInfo const* spellInfo,
        SpellSchoolMask schoolMask, WeaponAttackType attackType);

    // 1 + pctPerPoint / 100 x GetChanceAbove100(...): the damage multiplier for pctPerPoint % per point over 100.
    float GetDamageMult(Unit const* caster, Unit const* target, SpellInfo const* spellInfo,
        SpellSchoolMask schoolMask, WeaponAttackType attackType, float pctPerPoint);
}

#endif

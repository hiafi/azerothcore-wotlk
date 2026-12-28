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

#ifndef AZEROTHCORE_ENCHANT_PET_SPECIALS_H
#define AZEROTHCORE_ENCHANT_PET_SPECIALS_H

// Custom: classless enchants W5, the shared pet special attack hook (.agents/plans/classless-fusions/census-w5/
// WP1-REPORT.md "Shared hooks"; CENSUS-W5-D section 2). An enchant registers a Listener from its AddSC_ function; the
// three UnitScript / AllSpellScript hooks in src/server/scripts/Custom/custom_enchant_pet_specials.cpp call it for a
// hunter pet's (a Hero's tamed pet included) basic and commanded special attacks, and only for an owner who carries
// the listener's enchant aura. The listener checks its own clause (MysticEnchants::IsClauseActive). Nothing here
// touches 201809 or its spell_proc row, so a character without a listening enchant sees no change.

#include "Define.h"

class Player;
class Spell;
class SpellInfo;
class Unit;

namespace MysticEnchants::PetSpecials
{
    // Hunter family 9, SpellFamilyFlags[2]: basic attacks (Claw, Bite, Smack, Venom Spit, Spit) and commanded attacks
    // (the kit's Command I / II and their splash, pulse and multi-hit helpers). Stomp (d2 b24) is in neither group.
    constexpr uint32 SPELLFAMILY_HUNTER_ID = 9;
    constexpr uint32 BASIC_D2 = 0x00800000;
    constexpr uint32 COMMANDED_D2 = 0x00400000;
    // Kill Command and its cosmetic strike are the hunter's own hit, never a pet special attack.
    constexpr uint32 SPELL_KILL_COMMAND = 34026;
    constexpr uint32 SPELL_KILL_COMMAND_STRIKE = 201705;

    enum class Kind : uint8
    {
        None,
        Basic,      // d2 0x800000
        Commanded,  // d2 0x400000
    };

    // Pure: which kind of pet special attack a spell is (Basic wins if a row carried both bits).
    constexpr Kind Classify(uint32 familyName, uint32 familyFlags2, uint32 spellId)
    {
        if (familyName != SPELLFAMILY_HUNTER_ID)
            return Kind::None;
        if (spellId == SPELL_KILL_COMMAND || spellId == SPELL_KILL_COMMAND_STRIKE)
            return Kind::None;
        if (familyFlags2 & BASIC_D2)
            return Kind::Basic;
        if (familyFlags2 & COMMANDED_D2)
            return Kind::Commanded;
        return Kind::None;
    }

    // Pure: whether a cast of this kind counts as one special attack (OnCast). A basic attack always does; a commanded
    // spell only when it is the slotted command itself (Hunter::IsSlottedCommand), not one of its helpers.
    constexpr bool CountsAsAttack(Kind kind, bool slottedCommand)
    {
        return kind == Kind::Basic || (kind == Kind::Commanded && slottedCommand);
    }

    // One landed hit of a pet special attack.
    struct Hit
    {
        Player* owner;              // the pet's owner (never null here)
        Unit* pet;                  // the caster (a HUNTER_PET pet)
        Unit* target;               // the hit target
        SpellInfo const* spellInfo; // the hitting spell (a slotted command, a helper or a basic attack)
        Kind kind;
    };

    struct Listener
    {
        // The enchant's aura (SPELL_<STEM>_AURA). No callback runs for an owner without it.
        uint32 enchantAura = 0;
        // Once per special attack cast (AllSpellScript::OnSpellCast at Spell::cast, before the hit): a basic attack or
        // a slotted command, not its helpers. target may be null (a self or area command).
        void (*onCast)(Player* owner, Unit* pet, Unit* target, SpellInfo const* spellInfo, Kind kind) = nullptr;
        // Once per landed damaging hit, after mitigation (UnitScript::OnSpellDamageTakenFinal): every hit of a basic
        // attack, a slotted command or a helper (each target of a splash, each strike of a multi-hit).
        void (*onHit)(Hit const& hit, int32 damage, bool crit) = nullptr;
        // Per damaging hit, before armor, crit and the target's taken modifiers
        // (UnitScript::ModifySpellDamageTaken), for "X% more pet special attack damage".
        void (*modifyDamage)(Hit const& hit, int32& damage) = nullptr;
    };

    // Call from an AddSC_ function (startup, single thread). Listeners are never removed.
    void Register(Listener const& listener);

    // The world side, called by the scripts in custom_enchant_pet_specials.cpp. Each returns at once while no listener
    // is registered, for a caster that is not a hunter pet, or for a spell that is no special attack.
    void OnCast(Spell const* spell, Unit* caster, SpellInfo const* spellInfo);
    void OnHit(Unit* target, Unit* attacker, int32 damage, SpellInfo const* spellInfo, bool crit);
    void ModifyDamage(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo);
}

#endif

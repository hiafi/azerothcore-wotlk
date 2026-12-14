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

#ifndef __HEROPETS_H
#define __HEROPETS_H

#include "DatabaseEnvFwd.h"
#include "HeroMechanics.h"
#include "Define.h"
#include "Optional.h"
#include "PetDefines.h"
#include "Errors.h"
#include "SharedDefines.h"
#include <algorithm>
#include <utility>

class Pet;
class Player;
class Unit;

/*
 * Classless Hero HC7: pets (plan section 3.10, ruling 13A). A Hero has one pet slot for every pet type: a hunter pet,
 * a demon, a ghoul and a water elemental replace each other. The owner-class checks of the pet code (the PET context
 * of Player::IsClass) can't answer for a Hero from the owner, so they answer from the pet: its pet type, the spell
 * family of the spell that made it, its creature type or its entry. Every function here gives the stock answer for
 * any owner that isn't a Hero.
 */
namespace Hero
{
    enum PetEntries : uint32
    {
        NPC_WATER_ELEMENTAL_TIMED     = 510,
        NPC_WATER_ELEMENTAL_PERMANENT = 37994,  // Glyph of Eternal Water
        NPC_GREATER_EARTH_ELEMENTAL   = 15352,
        NPC_GREATER_FIRE_ELEMENTAL    = 15438,
    };

    enum PetSpells : uint32
    {
        SPELL_TAME_BEAST              = 1515,
        SPELL_CALL_PET                = 883,
        SPELL_RAISE_DEAD_PET          = 52150,  // the ghoul as a pet (Master of Ghouls)
        SPELL_SUMMON_WATER_ELEMENTAL  = 31687,
        SPELL_GLYPH_OF_ETERNAL_WATER  = 70937,
    };

    // The class whose pet this is: a hunter pet is the hunter's; else the spell family of the spell that made it; else
    // a demon is the warlock's and an undead the death knight's; else the water elementals and the shaman's greater
    // elementals by entry. CLASS_NONE when nothing matches (a guardian from an item or a quest).
    constexpr uint8 PetClassFrom(bool hunterPet, uint32 spellFamily, uint32 creatureType, uint32 entry)
    {
        if (hunterPet)
            return CLASS_HUNTER;

        switch (spellFamily)
        {
            case SPELLFAMILY_WARLOCK:     return CLASS_WARLOCK;
            case SPELLFAMILY_DEATHKNIGHT: return CLASS_DEATH_KNIGHT;
            case SPELLFAMILY_MAGE:        return CLASS_MAGE;
            case SPELLFAMILY_SHAMAN:      return CLASS_SHAMAN;
            case SPELLFAMILY_HUNTER:      return CLASS_HUNTER;
            case SPELLFAMILY_DRUID:       return CLASS_DRUID;
            default:                      break;
        }

        switch (creatureType)
        {
            case CREATURE_TYPE_DEMON:  return CLASS_WARLOCK;
            case CREATURE_TYPE_UNDEAD: return CLASS_DEATH_KNIGHT;
            default:                   break;
        }

        switch (entry)
        {
            case NPC_WATER_ELEMENTAL_TIMED:
            case NPC_WATER_ELEMENTAL_PERMANENT: return CLASS_MAGE;
            case NPC_GREATER_EARTH_ELEMENTAL:
            case NPC_GREATER_FIRE_ELEMENTAL:    return CLASS_SHAMAN;
            default:                            return CLASS_NONE;
        }
    }

    // Pet::IsPermanentPetFor for a Hero's summoned (not hunter) pet: the stock rule of the class the pet belongs to.
    constexpr bool IsPermanentSummonPetOf(uint8 petClass, uint32 creatureType, uint32 entry)
    {
        switch (petClass)
        {
            case CLASS_WARLOCK:      return creatureType == CREATURE_TYPE_DEMON;
            case CLASS_DEATH_KNIGHT: return creatureType == CREATURE_TYPE_UNDEAD;
            case CLASS_MAGE:         return entry == NPC_WATER_ELEMENTAL_PERMANENT;
            default:                 return false;
        }
    }

    // A live pet or guardian (null: CLASS_NONE).
    uint8 PetClassOf(Unit const* pet);
    // A stored pet (the pet stable).
    uint8 PetClassOf(PetStable::PetInfo const& info);

    // The PET-context class checks of the pet code, keyed on the pet for a Hero: true when `pet` belongs to
    // `petClass`. Any other owner answers owner->IsClass(petClass, CLASS_CONTEXT_PET), the stock check.
    bool IsPetOfClass(Unit const* owner, Unit const* pet, Classes petClass);
    bool IsStoredPetOfClass(Player const* owner, PetStable::PetInfo const& info, Classes petClass);

    // The Hero's answer to IsClass(X, CLASS_CONTEXT_PET) through OnPlayerIsClass: the class of the pet it has out
    // (false without one). Callers that have the pet use IsPetOfClass instead.
    bool AnswerPetContext(Player const* hero, Classes playerClass);

    // A Hero that knows Tame Beast or Call Pet may use the stable (PlayerGossip, GOSSIP_OPTION_STABLEPET).
    bool IsTamer(Player const* player);

    // Pet::IsPermanentPetFor for a Hero's SUMMON_PET.
    bool IsPermanentSummonPet(Pet const* pet);

    // Player::CanResummonPet for a Hero (the caller checked IsHero): the stock rule of the class whose pet sits in the
    // current slot (a hunter pet always; a ghoul with Master of Ghouls; the permanent water elemental with its glyph;
    // else the pet's summon spell must be known).
    bool CanResummonPet(Player const* hero, uint32 lastPetSpell);

    // Call Pet (a SUMMON_PET effect with no entry) cast by a Hero with a pet that is not a hunter pet out: the call
    // replaces that pet, as a warlock summon replaces a demon (SPELL_ATTR1_DISMISS_PET_FIRST). False for anyone else.
    bool CallPetReplacesPet(Unit const* caster, int32 petEntry);

    // ---- the pet stable ----
    // A Hero's current and unslotted pets mix hunter pets and other summons. The stock stable code assumes one kind
    // (a hunter's one unslotted hunter pet, or a warlock's demons), so these give the hunter-only view. A stable with
    // only hunter pets (any hunter) gets the stock answers.

    // True when a pet that isn't a hunter pet sits in the current slot or among the unslotted pets.
    inline bool HoldsSummonedPets(PetStable const& stable)
    {
        if (stable.CurrentPet && stable.CurrentPet->Type != HUNTER_PET)
            return true;

        return std::any_of(stable.UnslottedPets.begin(), stable.UnslottedPets.end(),
            [](PetStable::PetInfo const& info) { return info.Type != HUNTER_PET; });
    }

    // Pet::GetLoadPetInfo for a hunter's Call Pet and Revive Pet (no entry, no number): the current pet if it is a
    // hunter pet, else the one unslotted hunter pet. Used only when HoldsSummonedPets; the stock pick is the current
    // pet, then the first unslotted one, which for a Hero may be a demon.
    inline std::pair<PetStable::PetInfo const*, PetSaveMode> FindCallPetInfo(PetStable const& stable)
    {
        if (stable.CurrentPet && stable.CurrentPet->Type == HUNTER_PET)
            return { &stable.CurrentPet.value(), PET_SAVE_AS_CURRENT };

        if (PetStable::PetInfo const* unslotted = stable.GetUnslottedHunterPet())
            return { unslotted, PET_SAVE_NOT_IN_SLOT };

        return { nullptr, PET_SAVE_AS_DELETED };
    }

    // Moves the one unslotted hunter pet (PetStable::GetUnslottedHunterPet, which must exist) out of the unslotted
    // list. With a single unslotted pet this is the stock `std::move(UnslottedPets.back()); pop_back();`.
    inline PetStable::PetInfo TakeUnslottedHunterPet(PetStable& stable)
    {
        auto itr = std::find_if(stable.UnslottedPets.begin(), stable.UnslottedPets.end(),
            [](PetStable::PetInfo const& info) { return info.Type == HUNTER_PET; });
        ASSERT(itr != stable.UnslottedPets.end());
        PetStable::PetInfo info = std::move(*itr);
        stable.UnslottedPets.erase(itr);
        return info;
    }

    // The stable handlers' "another unslotted pet is in the way" test: any unslotted pet for a stock owner; for a Hero
    // only unslotted hunter pets count (its demons stay where they are).
    bool BlocksUnstable(Player const* owner, PetStable const& stable);

    // The pet the stable takes when the player stables "the active pet": the pet out for a stock owner; for a Hero the
    // pet out only when it is a hunter pet (else the unslotted hunter pet, the stock !pet branch).
    Pet* StableActivePet(Player* owner);

    // The stable list's active row shows the current pet: for a Hero only when it is a hunter pet.
    bool ListsCurrentPetAtStable(Player const* owner, PetStable const& stable);

    // Pet::SavePetToDB of a hunter pet as current or unslotted deletes every other current and unslotted row (one
    // hunter pet outside the stable). For a Hero that would delete its demons, ghoul and elemental: only the other
    // hunter pets' rows are deleted. The caller checked IsHero.
    void DeleteOtherHunterPetRows(CharacterDatabaseTransaction trans, PetStable const& stable, uint32 keptPetNumber);

    // ---- pet hit scaling (spell_pet_hit_expertise_scalling, 61013 / 61017) ----
    // Which owner hit chance the pet's hit and expertise follow: ranged for a hunter (stock: IsClass(Hunter, STATS)),
    // spell for a mana user, melee otherwise. For a Hero the pet decides: a hunter pet ranged, a warlock, mage or
    // shaman pet spell, any other (the ghoul, the army) melee.
    bool PetHitFromRanged(Player const* owner, Unit const* pet);
    bool PetHitFromSpell(Player const* owner, Unit const* pet);
}

#endif

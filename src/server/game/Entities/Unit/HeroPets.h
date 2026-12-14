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
#include "Define.h"
#include "HeroMechanics.h"
#include "Optional.h"
#include "PetDefines.h"
#include "SharedDefines.h"
#include <algorithm>
#include <iterator>
#include <utility>
#include <vector>

class Creature;
class Pet;
class Player;
class SpellInfo;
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

    // ---- the one pet slot ----

    // Call Pet (a SUMMON_PET effect with no entry) cast by a Hero whose pet slot holds anything but a hunter pet (a
    // demon, a ghoul, an elemental, or a guardian that took the slot with no pet out): the call replaces it, as a
    // warlock summon replaces a demon (SPELL_ATTR1_DISMISS_PET_FIRST). Only the pet check is skipped; a charm still
    // blocks. False for anyone else.
    constexpr bool CallPetReplacesPetFor(bool isHero, int32 petEntry, bool petSlotTaken, bool hunterPetOut)
    {
        return isHero && !petEntry && petSlotTaken && !hunterPetOut;
    }
    bool CallPetReplacesPet(Unit const* caster, int32 petEntry);

    // Ruling 58B: a Hero's temporary guardians (Feral Spirit, Force of Nature, the water elemental without the glyph)
    // fight beside the pet. In Unit::SetMinion a guardian never dismisses the Hero's pet or another guardian, and a
    // pet that arrives while a guardian holds the slot takes the slot without dismissing it. Only a pet replacing a
    // pet goes the stock way. False for anyone else.
    constexpr bool KeepsGuardianBesidePetFor(bool isHero, bool sameMinion, bool oldIsPet, bool newIsPet)
    {
        return isHero && !sameMinion && !(oldIsPet && newIsPet);
    }
    bool KeepsGuardianBesidePet(Unit const* owner, Unit const* oldPet, Unit const* minion);

    // Ruling 58B: SPELL_ATTR1_DISMISS_PET_FIRST on a spell with no SUMMON_PET effect (Raise Dead's guardian ghoul,
    // Feral Spirit, Summon Water Elemental, Inferno, Shadowfiend) dismisses the pet at cast for a stock owner. A Hero
    // keeps it, except for a charm or possess (Mind Control), which still takes the pet bar's place.
    bool KeepsPetOnCast(Unit const* caster, SpellInfo const* spellInfo);

    // Tame Beast's "a pet is out" test (Spell::EffectTameCreature): the pet GUID for a stock owner; for a Hero only a
    // Pet (a guardian in the slot gives way, ruling 58B). Called after FreePetSlot, so the Pet is a hunter pet.
    bool PetSlotTaken(Unit const* owner);

    // Ruling 13A: before a Hero tames, unstables or swaps a hunter pet in, a demon, ghoul or elemental in the current
    // slot (out, or put away by a mount) moves out of it, saved unslotted. No-op for anyone else.
    void FreePetSlot(Player* owner);

    // Revive Pet's cast check. The pet it looks at: the guardian pet (any guardian in the pet slot) for a stock owner;
    // for a Hero only a Pet, so a guardian beside no pet doesn't block the revive (ruling 58B).
    Creature* RevivePetCandidate(Unit const* caster);
    // A Hero needs a hunter pet to revive, out (dead) or stored. True for anyone else.
    bool CanRevivePet(Unit const* caster, Unit const* petOut);

    // ---- the pet stable ----
    // A Hero's current and unslotted pets mix hunter pets and other summons. The stock stable code assumes one kind
    // (a hunter's one unslotted hunter pet, or a warlock's demons), so these give the hunter-only view. A stable with
    // only hunter pets (any hunter) gets the stock answers.

    // The one unslotted hunter pet, however many other summons sit beside it (null with none or with two).
    inline PetStable::PetInfo const* FindUnslottedHunterPet(PetStable const& stable)
    {
        PetStable::PetInfo const* hunterPet = nullptr;
        for (PetStable::PetInfo const& info : stable.UnslottedPets)
        {
            if (info.Type != HUNTER_PET)
                continue;

            if (hunterPet)
                return nullptr;

            hunterPet = &info;
        }

        return hunterPet;
    }

    // PetStable::GetUnslottedHunterPet for the tame checks: the stock answer for a stock owner, FindUnslottedHunterPet
    // for a Hero (the stock one is null beside a demon, which would let a second hunter pet be tamed).
    inline PetStable::PetInfo const* UnslottedHunterPetFor(bool isHero, PetStable const& stable)
    {
        return isHero ? FindUnslottedHunterPet(stable) : stable.GetUnslottedHunterPet();
    }
    PetStable::PetInfo const* UnslottedHunterPet(Player const* owner, PetStable const& stable);

    // Tame Beast's "the current slot is taken" test: any current pet for a stock owner; for a Hero only a hunter pet
    // (FreePetSlot moves the rest out when the tame lands).
    inline bool BlocksHunterPetSlotFor(bool isHero, PetStable const& stable)
    {
        return stable.CurrentPet && (!isHero || stable.CurrentPet->Type == HUNTER_PET);
    }
    bool BlocksHunterPetSlot(Player const* owner, PetStable const& stable);

    // Pet::GetLoadPetInfo for a Hero's Call Pet and Revive Pet (no entry, no number, not current): the current pet if
    // it is a hunter pet, else the one unslotted hunter pet. The stock pick is the current pet, then the first
    // unslotted one, which for a Hero may be a demon.
    inline std::pair<PetStable::PetInfo const*, PetSaveMode> FindCallPetInfo(PetStable const& stable)
    {
        if (stable.CurrentPet && stable.CurrentPet->Type == HUNTER_PET)
            return { &stable.CurrentPet.value(), PET_SAVE_AS_CURRENT };

        if (PetStable::PetInfo const* unslotted = FindUnslottedHunterPet(stable))
            return { unslotted, PET_SAVE_NOT_IN_SLOT };

        return { nullptr, PET_SAVE_AS_DELETED };
    }

    // Pet::GetLoadPetInfo with the Hero's Call Pet pick (FindCallPetInfo); the stock answer for anyone else.
    std::pair<PetStable::PetInfo const*, PetSaveMode> GetLoadPetInfo(Player const* owner, PetStable const& stable,
        uint32 petEntry, uint32 petNumber, bool current);

    // The pets a Hero's stable handlers don't see: a summon in the current slot and the unslotted summons.
    struct HiddenPets
    {
        Optional<PetStable::PetInfo> Current;
        std::vector<PetStable::PetInfo> Unslotted;
    };

    // Moves every pet that isn't a hunter pet out of the current slot and the unslotted list into `hidden`.
    inline void HideSummonedPets(PetStable& stable, HiddenPets& hidden)
    {
        if (stable.CurrentPet && stable.CurrentPet->Type != HUNTER_PET)
        {
            hidden.Current = std::move(stable.CurrentPet);
            stable.CurrentPet.reset();
        }

        auto hunterEnd = std::stable_partition(stable.UnslottedPets.begin(), stable.UnslottedPets.end(),
            [](PetStable::PetInfo const& info) { return info.Type == HUNTER_PET; });
        std::move(hunterEnd, stable.UnslottedPets.end(), std::back_inserter(hidden.Unslotted));
        stable.UnslottedPets.erase(hunterEnd, stable.UnslottedPets.end());
    }

    // Puts the hidden pets back. A hidden current pet goes back to the current slot if it is still free, else among
    // the unslotted pets (the handlers never fill it while one is hidden: a hidden current pet means no hunter pet
    // is out).
    inline void RestoreSummonedPets(PetStable& stable, HiddenPets& hidden)
    {
        if (hidden.Current)
        {
            if (!stable.CurrentPet)
                stable.CurrentPet = std::move(hidden.Current);
            else
                stable.UnslottedPets.push_back(std::move(*hidden.Current));

            hidden.Current.reset();
        }

        std::move(hidden.Unslotted.begin(), hidden.Unslotted.end(), std::back_inserter(stable.UnslottedPets));
        hidden.Unslotted.clear();
    }

    // For the scope of a stable handler (WorldSession::SendStablePet, HandleStablePet, HandleUnstablePet,
    // HandleStableSwapPet) a Hero's stable shows only its hunter pets, so the stock code sees a hunter's stable and
    // keeps memory and DB in step. With `freePetSlot` the Hero's demon in the current slot moves out first
    // (FreePetSlot, ruling 13A: the hunter pet coming out replaces it). Does nothing for anyone else.
    class HunterStableView
    {
    public:
        HunterStableView(Player* owner, PetStable& stable, bool freePetSlot = false);
        ~HunterStableView();

        HunterStableView(HunterStableView const&) = delete;
        HunterStableView& operator=(HunterStableView const&) = delete;

    private:
        PetStable* _stable = nullptr;
        HiddenPets _hidden;
    };

    // The pet the stable takes when the player stables "the active pet": the pet out for a stock owner; for a Hero the
    // pet out only when it is a hunter pet (else the unslotted hunter pet, the stock !pet branch).
    Pet* StableActivePet(Player* owner);

    // Pet::SavePetToDB of a hunter pet as current or unslotted deletes every other current and unslotted row (one
    // hunter pet outside the stable). For a Hero that would delete its demons, ghoul and elemental: only the other
    // hunter pets' rows are deleted. HunterPetRowsToDelete is the pick; DeleteOtherHunterPetRows (the caller checked
    // IsHero) appends the deletes.
    inline std::vector<uint32> HunterPetRowsToDelete(PetStable const& stable, uint32 keptPetNumber)
    {
        std::vector<uint32> petNumbers;
        auto pick = [&](PetStable::PetInfo const& info)
        {
            if (info.Type == HUNTER_PET && info.PetNumber != keptPetNumber)
                petNumbers.push_back(info.PetNumber);
        };

        if (stable.CurrentPet)
            pick(*stable.CurrentPet);

        for (PetStable::PetInfo const& info : stable.UnslottedPets)
            pick(info);

        return petNumbers;
    }
    void DeleteOtherHunterPetRows(CharacterDatabaseTransaction trans, PetStable const& stable, uint32 keptPetNumber);

    // ---- pet hit scaling (spell_pet_hit_expertise_scalling, 61013 / 61017) ----
    // Which owner hit chance the pet's hit and expertise follow: ranged for a hunter (stock: IsClass(Hunter, STATS)),
    // spell for a mana user, melee otherwise. For a Hero the pet decides: a hunter pet ranged, a warlock, mage or
    // shaman pet spell, any other (the ghoul, the army) melee.
    bool PetHitFromRanged(Player const* owner, Unit const* pet);
    bool PetHitFromSpell(Player const* owner, Unit const* pet);
}

#endif

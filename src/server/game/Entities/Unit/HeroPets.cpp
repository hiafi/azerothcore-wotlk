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

#include "HeroPets.h"
#include "CharacterDatabase.h"
#include "Creature.h"
#include "DatabaseEnv.h"
#include "HeroMechanics.h"
#include "ObjectMgr.h"
#include "Pet.h"
#include "Player.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <algorithm>

namespace Hero
{
    namespace
    {
        uint32 SpellFamilyOf(uint32 spellId)
        {
            SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
            return spellInfo ? spellInfo->SpellFamilyName : uint32(SPELLFAMILY_GENERIC);
        }

        bool IsUnslottedHunterPet(PetStable::PetInfo const& info)
        {
            return info.Type == HUNTER_PET;
        }
    }

    uint8 PetClassOf(Unit const* pet)
    {
        if (!pet || !pet->IsCreature())
            return CLASS_NONE;

        bool const hunterPet = pet->IsPet() && static_cast<Pet const*>(pet)->getPetType() == HUNTER_PET;
        CreatureTemplate const* cinfo = pet->ToCreature()->GetCreatureTemplate();
        return PetClassFrom(hunterPet, SpellFamilyOf(pet->GetUInt32Value(UNIT_CREATED_BY_SPELL)),
            cinfo ? cinfo->type : 0, pet->GetEntry());
    }

    uint8 PetClassOf(PetStable::PetInfo const& info)
    {
        CreatureTemplate const* cinfo = sObjectMgr->GetCreatureTemplate(info.CreatureId);
        return PetClassFrom(info.Type == HUNTER_PET, SpellFamilyOf(info.CreatedBySpellId), cinfo ? cinfo->type : 0,
            info.CreatureId);
    }

    bool IsPetOfClass(Unit const* owner, Unit const* pet, Classes petClass)
    {
        if (!owner)
            return false;

        if (!IsHero(owner))
            return owner->IsClass(petClass, CLASS_CONTEXT_PET);

        return PetClassOf(pet) == petClass;
    }

    bool IsStoredPetOfClass(Player const* owner, PetStable::PetInfo const& info, Classes petClass)
    {
        if (!IsHero(owner))
            return owner->IsClass(petClass, CLASS_CONTEXT_PET);

        return PetClassOf(info) == petClass;
    }

    bool AnswerPetContext(Player const* hero, Classes playerClass)
    {
        Pet const* pet = hero->GetPet();
        return pet && PetClassOf(pet) == playerClass;
    }

    bool IsTamer(Player const* player)
    {
        return IsHero(player) && (player->HasSpell(SPELL_TAME_BEAST) || player->HasSpell(SPELL_CALL_PET));
    }

    bool IsPermanentSummonPet(Pet const* pet)
    {
        CreatureTemplate const* cinfo = pet->GetCreatureTemplate();
        return IsPermanentSummonPetOf(PetClassOf(pet), cinfo ? cinfo->type : 0, pet->GetEntry());
    }

    bool CanResummonPet(Player const* hero, uint32 lastPetSpell)
    {
        PetStable const* stable = hero->GetPetStable();
        if (!stable || !stable->CurrentPet)
            return hero->HasSpell(lastPetSpell);

        PetStable::PetInfo const& current = *stable->CurrentPet;
        switch (PetClassOf(current))
        {
            case CLASS_HUNTER:
                return true;
            case CLASS_DEATH_KNIGHT:
                if (hero->CanSeeDKPet())
                    return true;
                if (current.CreatedBySpellId == SPELL_RAISE_DEAD_PET)
                    return false;
                break;
            case CLASS_MAGE:
                if (hero->HasSpell(SPELL_SUMMON_WATER_ELEMENTAL) && hero->HasAura(SPELL_GLYPH_OF_ETERNAL_WATER))
                    return true;
                break;
            default:
                break;
        }

        // The last pet spell may be another type's (a demon's before the ghoul): the current pet's own spell decides.
        return hero->HasSpell(current.CreatedBySpellId ? current.CreatedBySpellId : lastPetSpell);
    }

    bool CallPetReplacesPet(Unit const* caster, int32 petEntry)
    {
        if (petEntry || !IsHero(caster))
            return false;

        Pet const* pet = caster->ToPlayer()->GetPet();
        return pet && pet->getPetType() != HUNTER_PET;
    }

    bool BlocksUnstable(Player const* owner, PetStable const& stable)
    {
        if (!IsHero(owner))
            return !stable.UnslottedPets.empty();

        return std::any_of(stable.UnslottedPets.begin(), stable.UnslottedPets.end(), IsUnslottedHunterPet);
    }

    Pet* StableActivePet(Player* owner)
    {
        Pet* pet = owner->GetPet();
        if (pet && IsHero(owner) && pet->getPetType() != HUNTER_PET)
            return nullptr;

        return pet;
    }

    bool ListsCurrentPetAtStable(Player const* owner, PetStable const& stable)
    {
        if (!stable.CurrentPet)
            return false;

        return !IsHero(owner) || stable.CurrentPet->Type == HUNTER_PET;
    }

    void DeleteOtherHunterPetRows(CharacterDatabaseTransaction trans, PetStable const& stable, uint32 keptPetNumber)
    {
        auto deleteRow = [&](PetStable::PetInfo const& info)
        {
            if (info.Type != HUNTER_PET || info.PetNumber == keptPetNumber)
                return;

            CharacterDatabasePreparedStatement* stmt = CharacterDatabase.GetPreparedStatement(CHAR_DEL_CHAR_PET_BY_ID);
            stmt->SetData(0, info.PetNumber);
            trans->Append(stmt);
        };

        if (stable.CurrentPet)
            deleteRow(*stable.CurrentPet);

        for (PetStable::PetInfo const& info : stable.UnslottedPets)
            deleteRow(info);
    }

    bool PetHitFromRanged(Player const* owner, Unit const* pet)
    {
        if (!IsHero(owner))
            return owner->IsClass(CLASS_HUNTER, CLASS_CONTEXT_STATS);

        return PetClassOf(pet) == CLASS_HUNTER;
    }

    bool PetHitFromSpell(Player const* owner, Unit const* pet)
    {
        if (!IsHero(owner))
            return owner->getPowerType() == POWER_MANA;

        switch (PetClassOf(pet))
        {
            case CLASS_WARLOCK:
            case CLASS_MAGE:
            case CLASS_SHAMAN:
                return true;
            default:
                return false;
        }
    }
}

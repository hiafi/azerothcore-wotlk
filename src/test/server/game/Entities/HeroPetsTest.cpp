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

// Custom: Classless Hero HC7 - the pet rules that answer from the pet (ruling 13A): which class a pet belongs to,
// which summoned pets a Hero keeps, and the hunter-only view of a stable that mixes hunter pets and demons.

#include "HeroPets.h"
#include "SharedDefines.h"
#include "gtest/gtest.h"

namespace
{

PetStable::PetInfo MakePet(uint32 number, PetType type, uint32 health = 100)
{
    PetStable::PetInfo info;
    info.PetNumber = number;
    info.Type = type;
    info.Health = health;
    return info;
}

TEST(HeroPetsTest, AHunterPetIsTheHuntersWhateverItIs)
{
    EXPECT_EQ(Hero::PetClassFrom(true, SPELLFAMILY_GENERIC, CREATURE_TYPE_BEAST, 3100), CLASS_HUNTER);
    // A tamed demon or undead beast (exotic families, a GM tame) stays a hunter pet.
    EXPECT_EQ(Hero::PetClassFrom(true, SPELLFAMILY_WARLOCK, CREATURE_TYPE_DEMON, 416), CLASS_HUNTER);
}

TEST(HeroPetsTest, TheSummoningSpellsFamilyNamesTheClass)
{
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_WARLOCK, CREATURE_TYPE_DEMON, 416), CLASS_WARLOCK);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_DEATHKNIGHT, CREATURE_TYPE_UNDEAD, 26125), CLASS_DEATH_KNIGHT);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_MAGE, CREATURE_TYPE_ELEMENTAL, 37994), CLASS_MAGE);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_SHAMAN, CREATURE_TYPE_ELEMENTAL, 15438), CLASS_SHAMAN);
    // Guardians: Stampede beasts, Treants.
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_HUNTER, CREATURE_TYPE_BEAST, 1), CLASS_HUNTER);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_DRUID, CREATURE_TYPE_ELEMENTAL, 1964), CLASS_DRUID);
}

TEST(HeroPetsTest, WithoutAFamilyTheCreatureDecides)
{
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_GENERIC, CREATURE_TYPE_DEMON, 1), CLASS_WARLOCK);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_GENERIC, CREATURE_TYPE_UNDEAD, 1), CLASS_DEATH_KNIGHT);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_GENERIC, CREATURE_TYPE_ELEMENTAL, 510), CLASS_MAGE);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_GENERIC, CREATURE_TYPE_ELEMENTAL, 37994), CLASS_MAGE);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_GENERIC, CREATURE_TYPE_ELEMENTAL, 15352), CLASS_SHAMAN);
    EXPECT_EQ(Hero::PetClassFrom(false, SPELLFAMILY_GENERIC, CREATURE_TYPE_BEAST, 1), CLASS_NONE);
}

TEST(HeroPetsTest, PermanentPetsFollowTheStockOwnerRule)
{
    EXPECT_TRUE(Hero::IsPermanentSummonPetOf(CLASS_WARLOCK, CREATURE_TYPE_DEMON, 416));
    EXPECT_FALSE(Hero::IsPermanentSummonPetOf(CLASS_WARLOCK, CREATURE_TYPE_ELEMENTAL, 89));
    EXPECT_TRUE(Hero::IsPermanentSummonPetOf(CLASS_DEATH_KNIGHT, CREATURE_TYPE_UNDEAD, 26125));
    EXPECT_TRUE(Hero::IsPermanentSummonPetOf(CLASS_MAGE, CREATURE_TYPE_ELEMENTAL, 37994));
    EXPECT_FALSE(Hero::IsPermanentSummonPetOf(CLASS_MAGE, CREATURE_TYPE_ELEMENTAL, 510));
    EXPECT_FALSE(Hero::IsPermanentSummonPetOf(CLASS_SHAMAN, CREATURE_TYPE_ELEMENTAL, 15438));
    EXPECT_FALSE(Hero::IsPermanentSummonPetOf(CLASS_NONE, CREATURE_TYPE_DEMON, 416));
}

TEST(HeroPetsTest, AStockStableKeepsItsUnslottedHunterPetAnswer)
{
    PetStable hunter;
    EXPECT_EQ(hunter.GetUnslottedHunterPet(), nullptr);

    hunter.UnslottedPets.push_back(MakePet(1, HUNTER_PET));
    ASSERT_NE(hunter.GetUnslottedHunterPet(), nullptr);
    EXPECT_EQ(hunter.GetUnslottedHunterPet()->PetNumber, 1u);

    hunter.UnslottedPets.push_back(MakePet(2, HUNTER_PET));
    EXPECT_EQ(hunter.GetUnslottedHunterPet(), nullptr);

    PetStable warlock;
    warlock.UnslottedPets.push_back(MakePet(3, SUMMON_PET));
    EXPECT_EQ(warlock.GetUnslottedHunterPet(), nullptr);
    EXPECT_FALSE(Hero::HoldsSummonedPets(hunter));
    EXPECT_TRUE(Hero::HoldsSummonedPets(warlock));
}

TEST(HeroPetsTest, AHerosHunterPetIsFoundBesideItsDemons)
{
    PetStable hero;
    hero.UnslottedPets.push_back(MakePet(10, SUMMON_PET));
    hero.UnslottedPets.push_back(MakePet(11, HUNTER_PET));
    hero.UnslottedPets.push_back(MakePet(12, SUMMON_PET));

    ASSERT_NE(hero.GetUnslottedHunterPet(), nullptr);
    EXPECT_EQ(hero.GetUnslottedHunterPet()->PetNumber, 11u);
    EXPECT_TRUE(Hero::HoldsSummonedPets(hero));

    // Call Pet and Revive Pet: never the first unslotted demon.
    auto [info, slot] = Hero::FindCallPetInfo(hero);
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(info->PetNumber, 11u);
    EXPECT_EQ(slot, PET_SAVE_NOT_IN_SLOT);

    PetStable::PetInfo taken = Hero::TakeUnslottedHunterPet(hero);
    EXPECT_EQ(taken.PetNumber, 11u);
    ASSERT_EQ(hero.UnslottedPets.size(), 2u);
    EXPECT_EQ(hero.UnslottedPets[0].PetNumber, 10u);
    EXPECT_EQ(hero.UnslottedPets[1].PetNumber, 12u);
    EXPECT_EQ(hero.GetUnslottedHunterPet(), nullptr);
}

TEST(HeroPetsTest, CallPetPrefersTheCurrentHunterPet)
{
    PetStable hero;
    hero.CurrentPet = MakePet(20, HUNTER_PET);
    hero.UnslottedPets.push_back(MakePet(21, SUMMON_PET));

    auto [info, slot] = Hero::FindCallPetInfo(hero);
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(info->PetNumber, 20u);
    EXPECT_EQ(slot, PET_SAVE_AS_CURRENT);
}

TEST(HeroPetsTest, CallPetFindsNothingWithOnlyDemons)
{
    PetStable hero;
    hero.CurrentPet = MakePet(30, SUMMON_PET);
    hero.UnslottedPets.push_back(MakePet(31, SUMMON_PET));

    auto [info, slot] = Hero::FindCallPetInfo(hero);
    EXPECT_EQ(info, nullptr);
    EXPECT_EQ(slot, PET_SAVE_AS_DELETED);
}

TEST(HeroPetsTest, TakingTheOnlyUnslottedPetMatchesTheStockMove)
{
    PetStable hunter;
    hunter.UnslottedPets.push_back(MakePet(40, HUNTER_PET));

    PetStable::PetInfo taken = Hero::TakeUnslottedHunterPet(hunter);
    EXPECT_EQ(taken.PetNumber, 40u);
    EXPECT_TRUE(hunter.UnslottedPets.empty());
}

}

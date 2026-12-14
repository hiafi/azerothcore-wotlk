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
#include <vector>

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

// A stable with one kind of pet (any stock hunter or warlock) gets the stock answers from every Hero pick.
TEST(HeroPetsTest, AOneKindStableGetsTheStockAnswers)
{
    PetStable hunter;
    hunter.UnslottedPets.push_back(MakePet(1, HUNTER_PET));
    EXPECT_EQ(Hero::FindUnslottedHunterPet(hunter), hunter.GetUnslottedHunterPet());
    EXPECT_EQ(Hero::UnslottedHunterPetFor(true, hunter), Hero::UnslottedHunterPetFor(false, hunter));

    hunter.UnslottedPets.push_back(MakePet(2, HUNTER_PET));
    EXPECT_EQ(Hero::FindUnslottedHunterPet(hunter), nullptr);
    EXPECT_EQ(hunter.GetUnslottedHunterPet(), nullptr);

    PetStable warlock;
    warlock.UnslottedPets.push_back(MakePet(3, SUMMON_PET));
    EXPECT_EQ(Hero::FindUnslottedHunterPet(warlock), nullptr);
    EXPECT_EQ(warlock.GetUnslottedHunterPet(), nullptr);

    PetStable current;
    current.CurrentPet = MakePet(4, HUNTER_PET);
    EXPECT_TRUE(Hero::BlocksHunterPetSlotFor(true, current));
    EXPECT_TRUE(Hero::BlocksHunterPetSlotFor(false, current));
}

TEST(HeroPetsTest, AStockOwnerKeepsTheStockPicksOnAMixedStable)
{
    PetStable mixed;
    mixed.CurrentPet = MakePet(5, SUMMON_PET);
    mixed.UnslottedPets.push_back(MakePet(6, HUNTER_PET));
    mixed.UnslottedPets.push_back(MakePet(7, SUMMON_PET));

    EXPECT_TRUE(Hero::BlocksHunterPetSlotFor(false, mixed));
    EXPECT_EQ(Hero::UnslottedHunterPetFor(false, mixed), mixed.GetUnslottedHunterPet());
    EXPECT_EQ(Hero::UnslottedHunterPetFor(false, mixed), nullptr);
}

TEST(HeroPetsTest, AHerosHunterPetIsFoundBesideItsDemons)
{
    PetStable hero;
    hero.UnslottedPets.push_back(MakePet(10, SUMMON_PET));
    hero.UnslottedPets.push_back(MakePet(11, HUNTER_PET));
    hero.UnslottedPets.push_back(MakePet(12, SUMMON_PET));

    ASSERT_NE(Hero::UnslottedHunterPetFor(true, hero), nullptr);
    EXPECT_EQ(Hero::UnslottedHunterPetFor(true, hero)->PetNumber, 11u);

    // Call Pet and Revive Pet: never the first unslotted demon.
    auto [info, slot] = Hero::FindCallPetInfo(hero);
    ASSERT_NE(info, nullptr);
    EXPECT_EQ(info->PetNumber, 11u);
    EXPECT_EQ(slot, PET_SAVE_NOT_IN_SLOT);
}

// Ruling 13A: a demon in a Hero's current slot doesn't block a tame, a hunter pet does.
TEST(HeroPetsTest, OnlyAHunterPetBlocksAHerosTame)
{
    PetStable hero;
    EXPECT_FALSE(Hero::BlocksHunterPetSlotFor(true, hero));

    hero.CurrentPet = MakePet(13, SUMMON_PET);
    EXPECT_FALSE(Hero::BlocksHunterPetSlotFor(true, hero));

    hero.CurrentPet = MakePet(14, HUNTER_PET);
    EXPECT_TRUE(Hero::BlocksHunterPetSlotFor(true, hero));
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

// The stable handlers' view: the stock code sees a hunter's stable, and everything comes back afterwards.
TEST(HeroPetsTest, TheStableViewHidesAndRestoresTheDemons)
{
    PetStable hero;
    hero.CurrentPet = MakePet(40, SUMMON_PET);
    hero.UnslottedPets.push_back(MakePet(41, SUMMON_PET));
    hero.UnslottedPets.push_back(MakePet(42, HUNTER_PET));
    hero.UnslottedPets.push_back(MakePet(43, SUMMON_PET));

    Hero::HiddenPets hidden;
    Hero::HideSummonedPets(hero, hidden);
    EXPECT_FALSE(hero.CurrentPet);
    ASSERT_EQ(hero.UnslottedPets.size(), 1u);
    ASSERT_NE(hero.GetUnslottedHunterPet(), nullptr);
    EXPECT_EQ(hero.GetUnslottedHunterPet()->PetNumber, 42u);

    // the stock unstable moves the unslotted hunter pet to the current slot, then into a stable slot
    hero.CurrentPet = std::move(hero.UnslottedPets.back());
    hero.UnslottedPets.pop_back();
    hero.StabledPets[0] = std::move(hero.CurrentPet);
    hero.CurrentPet.reset();

    Hero::RestoreSummonedPets(hero, hidden);
    ASSERT_TRUE(hero.CurrentPet);
    EXPECT_EQ(hero.CurrentPet->PetNumber, 40u);
    ASSERT_EQ(hero.UnslottedPets.size(), 2u);
    EXPECT_EQ(hero.UnslottedPets[0].PetNumber, 41u);
    EXPECT_EQ(hero.UnslottedPets[1].PetNumber, 43u);
    ASSERT_TRUE(hero.StabledPets[0]);
    EXPECT_EQ(hero.StabledPets[0]->PetNumber, 42u);
}

TEST(HeroPetsTest, AHiddenCurrentPetNeverOverwritesANewOne)
{
    PetStable hero;
    hero.CurrentPet = MakePet(50, SUMMON_PET);

    Hero::HiddenPets hidden;
    Hero::HideSummonedPets(hero, hidden);
    hero.CurrentPet = MakePet(51, HUNTER_PET);
    Hero::RestoreSummonedPets(hero, hidden);

    ASSERT_TRUE(hero.CurrentPet);
    EXPECT_EQ(hero.CurrentPet->PetNumber, 51u);
    ASSERT_EQ(hero.UnslottedPets.size(), 1u);
    EXPECT_EQ(hero.UnslottedPets[0].PetNumber, 50u);
}

// The SavePetToDB data-loss fix: a Hero's demons are never in the delete list.
TEST(HeroPetsTest, SavingAHunterPetNeverDeletesTheDemons)
{
    PetStable hero;
    hero.CurrentPet = MakePet(60, HUNTER_PET);
    hero.UnslottedPets.push_back(MakePet(61, SUMMON_PET));
    hero.UnslottedPets.push_back(MakePet(62, HUNTER_PET));
    hero.UnslottedPets.push_back(MakePet(63, SUMMON_PET));

    EXPECT_EQ(Hero::HunterPetRowsToDelete(hero, 60), std::vector<uint32>({ 62 }));
    EXPECT_EQ(Hero::HunterPetRowsToDelete(hero, 62), std::vector<uint32>({ 60 }));

    PetStable demonsOnly;
    demonsOnly.CurrentPet = MakePet(64, SUMMON_PET);
    demonsOnly.UnslottedPets.push_back(MakePet(65, SUMMON_PET));
    EXPECT_TRUE(Hero::HunterPetRowsToDelete(demonsOnly, 66).empty());
}

// Call Pet replaces anything but a hunter pet in a Hero's slot; a stock owner keeps the stock check.
TEST(HeroPetsTest, CallPetReplacesAnythingButAHunterPet)
{
    EXPECT_TRUE(Hero::CallPetReplacesPetFor(true, 0, true, false));   // a demon or a guardian in the slot
    EXPECT_FALSE(Hero::CallPetReplacesPetFor(true, 0, true, true));   // the hunter pet is out
    EXPECT_FALSE(Hero::CallPetReplacesPetFor(true, 0, false, false)); // nothing out: the stock check passes anyway
    EXPECT_FALSE(Hero::CallPetReplacesPetFor(true, 416, true, false)); // a summon with an entry: stock rules
    EXPECT_FALSE(Hero::CallPetReplacesPetFor(false, 0, true, false));
}

// Ruling 58B: a Hero's guardians and its pet stay out together; only a pet replaces a pet.
TEST(HeroPetsTest, GuardiansFightBesideAHerosPet)
{
    EXPECT_TRUE(Hero::KeepsGuardianBesidePetFor(true, false, true, false));  // Feral Spirit beside the pet
    EXPECT_TRUE(Hero::KeepsGuardianBesidePetFor(true, false, false, true));  // Call Pet beside the treants
    EXPECT_TRUE(Hero::KeepsGuardianBesidePetFor(true, false, false, false)); // two guardians
    EXPECT_FALSE(Hero::KeepsGuardianBesidePetFor(true, false, true, true));  // a pet replaces a pet
    EXPECT_FALSE(Hero::KeepsGuardianBesidePetFor(true, true, false, false)); // the same minion
    EXPECT_FALSE(Hero::KeepsGuardianBesidePetFor(false, false, true, false));
}

}

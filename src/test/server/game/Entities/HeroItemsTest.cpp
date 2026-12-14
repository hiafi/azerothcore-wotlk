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

// Custom: Classless Hero HC8 - the item and quest class mask rules (ruling 15A), the trainer letter list and the
// decision 60 class quest chain walk.

#include "HeroItems.h"
#include "SharedDefines.h"
#include "gtest/gtest.h"
#include <algorithm>
#include <vector>

namespace
{

constexpr uint32 Mask(Classes playerClass)
{
    return 1 << (playerClass - 1);
}

constexpr Classes ALL_CLASSES[] = { CLASS_WARRIOR, CLASS_PALADIN, CLASS_HUNTER, CLASS_ROGUE, CLASS_PRIEST,
    CLASS_DEATH_KNIGHT, CLASS_SHAMAN, CLASS_MAGE, CLASS_WARLOCK, CLASS_DRUID };

// ---- items ----

TEST(HeroItemsTest, TheHeroBitIs512)
{
    EXPECT_EQ(Hero::CLASSMASK_HERO, 512u);
    EXPECT_EQ(Hero::CLASSMASK_HERO & CLASSMASK_ALL_PLAYABLE, 0u);
}

TEST(HeroItemsTest, AHeroUsesEveryClassItem)
{
    uint32 const hero = Hero::ItemClassMaskForClass(Hero::CLASS_HERO);
    for (Classes playerClass : ALL_CLASSES)
        EXPECT_NE(Mask(playerClass) & hero, 0u) << int(playerClass);

    // Masks from the live item_template census: one class, a set of classes, -1 and an imported mask with bit 512.
    for (uint32 allowableClass : { 1u, 64u, 1024u, 400u, 1032u, 35u, 0xFFFFFFFFu, 31296u })
        EXPECT_NE(allowableClass & hero, 0u) << allowableClass;

    // A mask that names no class stays unusable.
    EXPECT_EQ(0u & hero, 0u);
}

TEST(HeroItemsTest, StockClassesKeepTheirOwnBit)
{
    for (Classes playerClass : ALL_CLASSES)
        EXPECT_EQ(Hero::ItemClassMaskForClass(playerClass), Mask(playerClass)) << int(playerClass);
}

TEST(HeroItemsTest, OnlyAHerosItemQueryGetsTheHeroBit)
{
    EXPECT_EQ(Hero::QueryAllowableClass(256u, true), 256u | 512u);
    EXPECT_EQ(Hero::QueryAllowableClass(1503u, true), 2015u);
    EXPECT_EQ(Hero::QueryAllowableClass(0xFFFFFFFFu, true), 0xFFFFFFFFu);
    EXPECT_EQ(Hero::QueryAllowableClass(0u, true), 0u);

    for (uint32 allowableClass : { 0u, 256u, 1503u, 31296u, 0xFFFFFFFFu })
        EXPECT_EQ(Hero::QueryAllowableClass(allowableClass, false), allowableClass) << allowableClass;
}

TEST(HeroItemsTest, LoadersAcceptTheHeroBit)
{
    EXPECT_EQ(2015u & ~Hero::LOADER_CLASSMASK, 0u);
    EXPECT_EQ(1503u & ~Hero::LOADER_CLASSMASK, 0u);
    EXPECT_NE(2048u & ~Hero::LOADER_CLASSMASK, 0u);
}

// ---- quests ----

TEST(HeroItemsTest, AHeroTakesEveryClassQuestButTheDeathKnights)
{
    for (Classes playerClass : ALL_CLASSES)
    {
        bool const expected = playerClass != CLASS_DEATH_KNIGHT;
        EXPECT_EQ(Hero::HeroSatisfiesQuestClass(Mask(playerClass), Hero::QuestHold::None), expected)
            << int(playerClass);
    }

    EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(0, Hero::QuestHold::None));
    EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(1503, Hero::QuestHold::None));    // every class but the DK
    EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(35, Hero::QuestHold::None));      // Warrior, Paladin, DK
}

TEST(HeroItemsTest, HeldQuestsStayRefused)
{
    for (Hero::QuestHold hold : { Hero::QuestHold::ClassSpell, Hero::QuestHold::TrainerLetter })
    {
        EXPECT_FALSE(Hero::HeroSatisfiesQuestClass(Mask(CLASS_WARLOCK), hold));
        EXPECT_FALSE(Hero::HeroSatisfiesQuestClass(1503, hold));
        // A quest open to every class is never class-held.
        EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(0, hold));
    }
}

TEST(HeroItemsTest, TrainerLettersAreSortedAndKnown)
{
    EXPECT_TRUE(std::is_sorted(std::begin(Hero::TRAINER_LETTER_QUESTS), std::end(Hero::TRAINER_LETTER_QUESTS)));
    EXPECT_EQ(std::size(Hero::TRAINER_LETTER_QUESTS), 52u);
    for (uint32 questId : { 3100u, 3105u, 3120u, 8328u, 9289u, 9676u })    // Simple Letter ... Paladin Training
        EXPECT_TRUE(Hero::IsTrainerLetterQuest(questId)) << questId;

    for (uint32 questId : { 1598u, 1599u, 8344u, 3111u, 783u })   // the imp quests (decision 60), unused, A Threat Within
        EXPECT_FALSE(Hero::IsTrainerLetterQuest(questId)) << questId;
}

std::vector<uint32> Chains(std::vector<Hero::ClassQuestLink> const& links)
{
    return Hero::FindClassSpellChains(links);
}

TEST(HeroItemsTest, AClassSpellQuestHoldsItsChain)
{
    // The warlock Voidwalker chain (live data): 1685 Gakin's Summons -> 1688 Surena Caledon -> 1689 The Binding
    // (teaches Summon Voidwalker), linked by RewardNextQuest, and 1689 names 1688 as its PrevQuestID.
    std::vector<Hero::ClassQuestLink> links = {
        { 1685, 256, false, 0, 0, 1688 },
        { 1688, 256, false, 0, 0, 1689 },
        { 1689, 256, true, 1688, 0, 0 },
        { 9999, 256, false, 0, 0, 0 },  // an unrelated warlock quest
    };
    EXPECT_EQ(Chains(links), (std::vector<uint32>{ 1685, 1688, 1689 }));
}

TEST(HeroItemsTest, APrevQuestLinkHoldsTheQuestBefore)
{
    // Only the later quest names the earlier one (PrevQuestID). Live data: 6001 Body and Heart (teaches Bear Form)
    // names 5931 Back to Darnassus.
    std::vector<Hero::ClassQuestLink> links = {
        { 5931, 1024, false, 0, 0, 0 },
        { 6001, 1024, true, 5931, 0, 0 },
    };
    EXPECT_EQ(Chains(links), (std::vector<uint32>{ 5931, 6001 }));
}

TEST(HeroItemsTest, ChainsDontCrossClasses)
{
    // A quest of another class that leads into a held quest stays open.
    std::vector<Hero::ClassQuestLink> links = {
        { 100, 1, false, 0, 200, 0 },   // warrior quest pointing at a warlock quest
        { 200, 256, true, 0, 0, 0 },
        { 300, 257, false, 0, 200, 0 }, // warrior or warlock: shares the warlock bit
    };
    EXPECT_EQ(Chains(links), (std::vector<uint32>{ 200, 300 }));
}

TEST(HeroItemsTest, NothingTeachesNothingHeld)
{
    std::vector<Hero::ClassQuestLink> links = {
        { 1, 4, false, 0, 2, 0 },
        { 2, 4, false, 1, 0, 0 },
    };
    EXPECT_TRUE(Chains(links).empty());
    EXPECT_TRUE(Chains({}).empty());
}

}

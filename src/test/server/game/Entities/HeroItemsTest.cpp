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

// Custom: Classless Hero HC8 - the item and quest class mask rules (rulings 15A, 61A, 62A) and the quest reward spell
// plan (ruling 60A).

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
}

TEST(HeroItemsTest, StockClassesKeepTheirOwnBit)
{
    for (Classes playerClass : ALL_CLASSES)
        EXPECT_EQ(Hero::ItemClassMaskForClass(playerClass), Mask(playerClass)) << int(playerClass);

    EXPECT_EQ(Hero::ItemClassMaskForClass(0), 0u);  // no class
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

constexpr uint32 SOME_QUEST = 1598;    // The Stolen Tome (warlock): a class spell quest, not a trainer letter

TEST(HeroItemsTest, AHeroTakesEveryClassQuestButTheDeathKnights)
{
    for (Classes playerClass : ALL_CLASSES)
    {
        bool const expected = playerClass != CLASS_DEATH_KNIGHT;
        EXPECT_EQ(Hero::HeroSatisfiesQuestClass(Mask(playerClass), SOME_QUEST), expected) << int(playerClass);
    }

    EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(0, SOME_QUEST));
    EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(1503, SOME_QUEST));    // every class but the DK
    EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(35, SOME_QUEST));      // Warrior, Paladin, DK
}

TEST(HeroItemsTest, TrainerLettersStayRefused)
{
    for (uint32 questId : { 3100u, 9676u })
    {
        EXPECT_FALSE(Hero::HeroSatisfiesQuestClass(Mask(CLASS_WARRIOR), questId)) << questId;
        EXPECT_FALSE(Hero::HeroSatisfiesQuestClass(1503, questId)) << questId;
        // A quest open to every class is never refused.
        EXPECT_TRUE(Hero::HeroSatisfiesQuestClass(0, questId)) << questId;
    }
}

TEST(HeroItemsTest, TrainerLettersAreSortedAndKnown)
{
    EXPECT_TRUE(std::is_sorted(std::begin(Hero::TRAINER_LETTER_QUESTS), std::end(Hero::TRAINER_LETTER_QUESTS)));
    EXPECT_EQ(std::size(Hero::TRAINER_LETTER_QUESTS), 52u);
    for (uint32 questId : { 3100u, 3105u, 3120u, 8328u, 9289u, 9676u })    // Simple Letter ... Paladin Training
        EXPECT_TRUE(Hero::IsTrainerLetterQuest(questId)) << questId;

    // The imp quests (class spell quests, ruling 60A), an unused id, A Threat Within
    for (uint32 questId : { 1598u, 1599u, 8344u, 3111u, 783u })
        EXPECT_FALSE(Hero::IsTrainerLetterQuest(questId)) << questId;
}

// ---- quest reward spells (ruling 60A) ----

// Selector abilities from the live hero_ability table, as the plan's lookup sees them.
bool Listed(uint32 spellId)
{
    switch (spellId)
    {
        case 71:    // Defensive Stance
        case 7386:  // Sunder Armor
        case 355:   // Taunt
        case 2458:  // Berserker Stance
        case 688:   // Summon Imp
            return true;
        default:
            return false;
    }
}

Hero::QuestRewardTeaching Plan(std::vector<uint32> const& taught)
{
    return Hero::PlanQuestRewardTeaching(std::span<uint32 const>(taught), Listed);
}

TEST(HeroItemsTest, ARewardOfListedAbilitiesTeachesNothing)
{
    // 8121 Defensive Stance, Sunder Armor and Taunt (Veteran Uzzek, quest 1505 and its twins): all on the selector.
    Hero::QuestRewardTeaching plan = Plan({ 71, 7386, 355 });
    EXPECT_FALSE(plan.castWhole);
    EXPECT_TRUE(plan.learn.empty());

    // 7763 Summon Imp (The Stolen Tome).
    plan = Plan({ 688 });
    EXPECT_FALSE(plan.castWhole);
    EXPECT_TRUE(plan.learn.empty());
}

TEST(HeroItemsTest, AMixedRewardTeachesTheUnlistedSpellAlone)
{
    // No live reward mixes the two (the server's 8616 Path of the Berserker teaches Berserker Stance alone; the stock
    // one also taught Intercept 20252, which the selector doesn't list). The Hero learns only the unlisted spell.
    Hero::QuestRewardTeaching plan = Plan({ 2458, 20252 });
    EXPECT_FALSE(plan.castWhole);
    EXPECT_EQ(plan.learn, (std::vector<uint32>{ 20252 }));

    plan = Plan({ 2458 });  // 8616 as the server has it
    EXPECT_FALSE(plan.castWhole);
    EXPECT_TRUE(plan.learn.empty());
}

TEST(HeroItemsTest, ARewardWithNoListedSpellIsCastWhole)
{
    // 13820 Summon Warhorse (the paladin mount quest): the mount 13819 and Apprentice Riding 33388, as for any class.
    Hero::QuestRewardTeaching plan = Plan({ 13819, 33388 });
    EXPECT_TRUE(plan.castWhole);
    EXPECT_TRUE(plan.learn.empty());

    // A reward spell that teaches nothing (a buff or an item) is cast whole too.
    plan = Plan({});
    EXPECT_TRUE(plan.castWhole);
    EXPECT_TRUE(plan.learn.empty());
}

}

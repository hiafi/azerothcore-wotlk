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

#ifndef __HEROITEMS_H
#define __HEROITEMS_H

#include "Define.h"
#include "HeroMechanics.h"
#include "SharedDefines.h"
#include <algorithm>
#include <iterator>
#include <span>
#include <vector>

class Player;
class Quest;
class Unit;

/*
 * Classless Hero HC8: items, quests, relics and wands (plan section 3.12, ruling 15A). Unit::getClassMask() is 512 for
 * a Hero, a bit no stock item, quest or condition mask holds, so every class mask check answers here instead:
 *
 * - Items: a Hero counts as every class (AllowableClass: equip, use, loot rolls, vendors, the auction filter,
 *   transmog). Its client gets each restricted item's AllowableClass with the Hero bit added, so the tooltip and the
 *   bag, vendor and loot icons don't show the item as unusable.
 * - Quests: a Hero counts as every class but the Death Knight, except for the quests held for decisions 60 and 61
 *   (class quest chains that teach a class spell, the level 1 class trainer letters). Held quests stay refused, the
 *   answer the Hero had before HC8.
 * - Relics and shields: answered by Hero::AnswerIsClass (HeroMechanics.h), not here.
 * - Wands: a Hero's wand shot deals the wand's school, as a priest's, mage's or warlock's does.
 *
 * Every function gives the stock answer for any unit that isn't a Hero.
 */
namespace Hero
{
    // The Hero's own class bit, 1 << (CLASS_HERO - 1).
    constexpr uint32 CLASSMASK_HERO = 1 << (CLASS_HERO - 1);

    // Ruling 15A: every class for items. The Hero bit is in too: some imported item masks (later expansions' class 10)
    // already hold it.
    constexpr uint32 ITEM_CLASSMASK = CLASSMASK_ALL_PLAYABLE | CLASSMASK_HERO;

    // The class mask a class id checks items with: ITEM_CLASSMASK for the Hero, else the stock 1 << (class - 1).
    // For callers that have only a class id (an offline character's cache entry).
    constexpr uint32 ItemClassMaskForClass(uint8 classId)
    {
        return IsHeroClass(classId) ? ITEM_CLASSMASK : uint32(1 << (classId - 1));
    }

    // The class mask item checks use: ITEM_CLASSMASK for a Hero player, else getClassMask().
    uint32 ItemClassMask(Unit const* unit);

    // The AllowableClass an item query answer carries: a Hero's client gets the Hero bit added to a restricted mask, so
    // the client's own class check passes; a mask of 0 (nobody) stays 0. Everyone else gets the item's own mask.
    constexpr uint32 QueryAllowableClass(uint32 allowableClass, bool hero)
    {
        return hero && allowableClass ? allowableClass | CLASSMASK_HERO : allowableClass;
    }

    uint32 QueryAllowableClass(uint32 allowableClass, Player const* receiver);

    // ---- quests ----

    // Decision 62 (held): a Hero counts as every class but the Death Knight for quests. It never reaches the Ebon Hold
    // start (the DK TELEPORT and QUEST contexts are false), and where a quest has a DK and a non-DK twin (the Argent
    // Tournament, Once More Unto the Breach, Hellfire Fortifications) it takes the non-DK one.
    constexpr uint32 QUEST_CLASSMASK = CLASSMASK_ALL_PLAYABLE & ~uint32(1 << (CLASS_DEATH_KNIGHT - 1));

    // Why a class quest is held from a Hero until the designer rules.
    enum class QuestHold : uint8
    {
        None,
        ClassSpell,     // decision 60: the quest teaches a class spell, or leads to one in a class quest chain
        TrainerLetter,  // decision 61: a level 1 letter that sends a new character to its class trainer
    };

    // Whether a Hero may take a quest with this RequiredClasses (0 = any class) and hold.
    constexpr bool HeroSatisfiesQuestClass(uint32 requiredClasses, QuestHold hold)
    {
        if (!requiredClasses)
            return true;

        if (hold != QuestHold::None)
            return false;

        return (requiredClasses & QUEST_CLASSMASK) != 0;
    }

    // Decision 61: the level 1 class letters and "<Class> Training" quests of the starting zones, whose ender is a
    // class trainer (world DB census, 2026-12-14). Sorted for the binary search. The warlock's Beginnings, The Stolen
    // Tome and Windows to the Source also teach Summon Imp, so they are decision 60 quests instead.
    inline constexpr uint32 TRAINER_LETTER_QUESTS[] =
    {
        2383, 3065, 3082, 3083, 3084, 3085, 3086, 3087, 3088, 3089, 3090, 3091, 3092, 3093, 3094, 3095, 3096, 3097,
        3098, 3099, 3100, 3101, 3102, 3103, 3104, 3105, 3106, 3107, 3108, 3109, 3110, 3112, 3113, 3114, 3115, 3116,
        3117, 3118, 3119, 3120, 8328, 8563, 8564, 9287, 9288, 9289, 9290, 9291, 9392, 9393, 9421, 9676,
    };

    constexpr bool IsTrainerLetterQuest(uint32 questId)
    {
        return std::binary_search(std::begin(TRAINER_LETTER_QUESTS), std::end(TRAINER_LETTER_QUESTS), questId);
    }

    // A class quest chain link, for the decision 60 hold: the quest, its class mask and the quests it points at.
    struct ClassQuestLink
    {
        uint32 questId = 0;
        uint32 requiredClasses = 0;
        bool teachesSpell = false;  // its reward spell or start spell has SPELL_EFFECT_LEARN_SPELL
        uint32 prevQuestId = 0;     // |PrevQuestID|
        uint32 nextQuestId = 0;     // NextQuestID
        uint32 nextInChain = 0;     // RewardNextQuest
    };

    // The decision 60 quests among `links` (class-restricted quests only): every quest that teaches a class spell, then,
    // until nothing changes, every class quest whose next quest (NextQuestID or RewardNextQuest) is held or that a held
    // quest names as its PrevQuestID, when the two share a class. The result is sorted.
    std::vector<uint32> FindClassSpellChains(std::span<ClassQuestLink const> links);

    // Builds the decision 60 list from the quest and spell stores (WorldScript OnStartup, custom_hero_class.cpp).
    void LoadQuestHolds();

    QuestHold GetQuestHold(Quest const* quest);

    // The class mask SatisfyQuestClass checks RequiredClasses against: getClassMask() for anyone but a Hero; for a Hero
    // QUEST_CLASSMASK, or 0 when the quest is held.
    uint32 QuestClassMask(Player const* player, Quest const* quest);

    // ---- wands ----

    // A Hero whose ranged slot holds a wand: its ranged attack spells (Shoot) take the wand's damage school, as a wand
    // class's do (Spell::Spell). A Hero with a bow, gun or crossbow keeps physical damage.
    bool ShootsWand(Player const* player);

    // ---- loader masks ----

    // The class bits a class mask loaded from the DB may hold: the stock playable classes and the Hero. HC5 (ruling
    // 42A) gave the Collector's Edition voucher mails Class 2015 (1503 | 512); ServerMailMgr's loader refused the row
    // as an invalid mask and dropped the condition, so every class, Death Knights included, got those mails.
    constexpr uint32 LOADER_CLASSMASK = CLASSMASK_ALL_PLAYABLE | CLASSMASK_HERO;
}

#endif

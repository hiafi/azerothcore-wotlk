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
 * - Quests: a Hero counts as every class but the Death Knight (ruling 62A), except for the level 1 class trainer
 *   letters (ruling 61A), which stay refused. Items count the Hero as a Death Knight, quests don't. A class quest's
 *   reward spell teaches a Hero only what the ability selector doesn't list (ruling 60A).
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

    // The class mask a class id checks items with: ITEM_CLASSMASK for the Hero, else the stock 1 << (class - 1), and 0
    // for class id 0 (no class).
    // For callers that have only a class id (an offline character's cache entry).
    constexpr uint32 ItemClassMaskForClass(uint8 classId)
    {
        if (!classId)
            return 0;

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

    // Ruling 62A: a Hero counts as every class but the Death Knight for quests (items include the Death Knight:
    // ITEM_CLASSMASK). It never reaches the Ebon Hold start (the DK TELEPORT and QUEST contexts are false), and where a
    // quest has a DK and a non-DK twin (the Argent Tournament, Once More Unto the Breach, Hellfire Fortifications) it
    // takes the non-DK one.
    constexpr uint32 QUEST_CLASSMASK = CLASSMASK_ALL_PLAYABLE & ~uint32(1 << (CLASS_DEATH_KNIGHT - 1));

    // Ruling 61A: the level 1 class letters and "<Class> Training" quests of the starting zones, whose ender is a class
    // trainer (world DB census, 2026-12-14), stay hidden from a Hero: the trainer teaches it nothing. Sorted for the
    // binary search. The warlock's Beginnings, The Stolen Tome and Windows to the Source also teach Summon Imp, so they
    // are class spell quests (ruling 60A) instead.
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

    // Whether a Hero may take a quest with this RequiredClasses (0 = any class).
    constexpr bool HeroSatisfiesQuestClass(uint32 requiredClasses, uint32 questId)
    {
        if (!requiredClasses)
            return true;

        if (IsTrainerLetterQuest(questId))
            return false;

        return (requiredClasses & QUEST_CLASSMASK) != 0;
    }

    // The class mask SatisfyQuestClass checks RequiredClasses against: getClassMask() for anyone but a Hero; for a Hero
    // QUEST_CLASSMASK, or 0 for a trainer letter.
    uint32 QuestClassMask(Player const* player, Quest const* quest);

    // ---- quest reward spells (ruling 60A) ----

    // What a Hero gets from a quest reward spell whose SPELL_EFFECT_LEARN_SPELL effects teach `taught`: when none of
    // them is a selector ability (hero_ability), the spell is cast as for any class (`castWhole`: the class mounts and
    // their riding skill step). Otherwise it is not cast; the Hero learns only the taught spells the selector doesn't
    // list (`learn`), so the selector stays the one way to an ability. Each taught spell is judged alone: Path of
    // Defense (8121) teaches Defensive Stance, Sunder Armor and Taunt, all listed, so it teaches a Hero nothing.
    struct QuestRewardTeaching
    {
        bool castWhole = true;
        std::vector<uint32> learn;
    };

    template <typename IsListed>
    QuestRewardTeaching PlanQuestRewardTeaching(std::span<uint32 const> taught, IsListed&& isListed)
    {
        QuestRewardTeaching plan;
        if (std::none_of(taught.begin(), taught.end(), isListed))
            return plan;

        plan.castWhole = false;
        for (uint32 spellId : taught)
            if (!isListed(spellId))
                plan.learn.push_back(spellId);

        return plan;
    }

    // Called where the core casts a quest's reward spell on the player (Player::RewardQuest, the login relearn
    // Player::learnQuestRewardedSpells, which `.learn all my quest` also uses). False for anyone but a Hero, and for a
    // reward that is cast whole; else it teaches the plan's unknown spells and returns true (the caller skips the
    // cast).
    bool TeachQuestRewardSpell(Player* player, uint32 rewardSpellId);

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

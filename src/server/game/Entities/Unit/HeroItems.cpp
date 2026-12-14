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

// Custom: Classless Hero HC8 - fork file, not upstream.

#include "HeroItems.h"
#include "Item.h"
#include "Log.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "QuestDef.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <cstdlib>

namespace Hero
{
    uint32 ItemClassMask(Unit const* unit)
    {
        return IsHero(unit) ? ITEM_CLASSMASK : unit->getClassMask();
    }

    uint32 QueryAllowableClass(uint32 allowableClass, Player const* receiver)
    {
        return QueryAllowableClass(allowableClass, IsHero(receiver));
    }

    namespace
    {
        std::vector<uint32> ClassSpellQuests;

        bool TeachesSpell(uint32 spellId)
        {
            SpellInfo const* spellInfo = spellId ? sSpellMgr->GetSpellInfo(spellId) : nullptr;
            return spellInfo && spellInfo->HasEffect(SPELL_EFFECT_LEARN_SPELL);
        }
    }

    void LoadQuestHolds()
    {
        std::vector<ClassQuestLink> links;
        for (auto const& [questId, quest] : sObjectMgr->GetQuestTemplates())
        {
            if (!quest->GetRequiredClasses())
                continue;

            // Player::RewardQuest casts RewardSpell, or RewardDisplaySpell when there is none; the start spell is cast
            // on accept (Teleport: Moonglade).
            uint32 rewardSpell = quest->GetRewSpellCast() > 0 ? uint32(quest->GetRewSpellCast()) : quest->GetRewSpell();
            links.push_back({ questId, quest->GetRequiredClasses(),
                TeachesSpell(rewardSpell) || TeachesSpell(quest->GetSrcSpell()),
                uint32(std::abs(quest->GetPrevQuestId())), quest->GetNextQuestId(), quest->GetNextQuestInChain() });
        }

        ClassSpellQuests = FindClassSpellChains(links);
        LOG_INFO("server.loading", ">> Classless Hero: {} of {} class quests held for decision 60 (class spells)",
            ClassSpellQuests.size(), links.size());
    }

    QuestHold GetQuestHold(Quest const* quest)
    {
        uint32 questId = quest->GetQuestId();
        if (std::binary_search(ClassSpellQuests.begin(), ClassSpellQuests.end(), questId))
            return QuestHold::ClassSpell;

        if (IsTrainerLetterQuest(questId))
            return QuestHold::TrainerLetter;

        return QuestHold::None;
    }

    uint32 QuestClassMask(Player const* player, Quest const* quest)
    {
        if (!IsHero(player))
            return player->getClassMask();

        return HeroSatisfiesQuestClass(quest->GetRequiredClasses(), GetQuestHold(quest)) ? QUEST_CLASSMASK : 0;
    }

    bool ShootsWand(Player const* player)
    {
        if (!IsHero(player))
            return false;

        Item const* ranged = player->GetWeaponForAttack(RANGED_ATTACK);
        return ranged && ranged->GetTemplate()->SubClass == ITEM_SUBCLASS_WEAPON_WAND;
    }
}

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
#include "HeroAbilities.h"
#include "Item.h"
#include "Player.h"
#include "QuestDef.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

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

    uint32 QuestClassMask(Player const* player, Quest const* quest)
    {
        if (!IsHero(player))
            return player->getClassMask();

        return HeroSatisfiesQuestClass(quest->GetRequiredClasses(), quest->GetQuestId()) ? QUEST_CLASSMASK : 0;
    }

    bool TeachQuestRewardSpell(Player* player, uint32 rewardSpellId)
    {
        if (!IsHero(player))
            return false;

        SpellInfo const* spellInfo = rewardSpellId ? sSpellMgr->GetSpellInfo(rewardSpellId) : nullptr;
        if (!spellInfo)
            return false;

        std::vector<uint32> taught;
        for (SpellEffectInfo const& effect : spellInfo->GetEffects())
            if (effect.IsEffect(SPELL_EFFECT_LEARN_SPELL) && effect.TriggerSpell)
                taught.push_back(effect.TriggerSpell);

        QuestRewardTeaching plan = PlanQuestRewardTeaching(taught,
            [](uint32 spellId) { return Abilities::Find(spellId) != nullptr; });
        if (plan.castWhole)
            return false;

        for (uint32 spellId : plan.learn)
            if (!player->HasSpell(spellId))
                player->learnSpell(spellId);

        return true;
    }

    bool ShootsWand(Player const* player)
    {
        if (!IsHero(player))
            return false;

        Item const* ranged = player->GetWeaponForAttack(RANGED_ATTACK);
        return ranged && ranged->GetTemplate()->SubClass == ITEM_SUBCLASS_WEAPON_WAND;
    }
}

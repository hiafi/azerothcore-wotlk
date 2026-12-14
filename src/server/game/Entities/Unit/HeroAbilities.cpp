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

#include "HeroAbilities.h"
#include "Chat.h"
#include "DeathKnightMechanics.h"
#include "HeroMechanics.h"
#include "HunterMechanics.h"
#include "Player.h"
#include "SpellMgr.h"
#include <algorithm>
#include <utility>

namespace Hero::Abilities
{
    namespace
    {
        // The event group of the queued SyncLines (one per player, coalesced).
        constexpr uint8 SYNC_EVENT_GROUP = 0xB6;

        // The stock class ids that have a Hero line: 1-9 and 11 (the Hero itself, 10, has none).
        constexpr bool HasLine(uint8 classId) { return classId >= 1 && classId <= 11 && classId != Hero::CLASS_HERO; }
    }

    Context MakeContext(Player const* player, uint32 spellId)
    {
        Context context;
        context.isHero = Hero::IsHero(player);
        context.level = player->GetLevel();
        context.raceMask = player->getRaceMask();
        context.inCombat = player->IsInCombat();
        context.known = player->HasSpell(spellId);
        // The trainer's rule (Trainer::Spell): every spell in spell_required must be known.
        for (auto const& [spell, required] : sSpellMgr->GetSpellsRequiredForSpellBounds(spellId))
            if (!player->HasSpell(required))
                context.requirementsMet = false;

        return context;
    }

    void RefreshMechanics(Player* player)
    {
        if (Hunter::IsHunterActor(player))
            Hunter::OnBeastMasteryTalentsChanged(player);

        DeathKnight::EnsureHeroRuneHaste(player);
        DeathKnight::EnsureHeroObliterateGuard(player, 0);
    }

    void SyncLines(Player* player)
    {
        if (!Hero::IsHero(player))
            return;

        // The class lines the Hero holds an ability of. A talent ability counts: it sorts onto the same tab.
        bool holds[12] = {};
        for (Ability const& ability : GetTable())
            if (ability.classId < 12 && !holds[ability.classId] && player->HasSpell(ability.spell))
                holds[ability.classId] = true;

        for (uint8 classId = 1; classId <= 11; ++classId)
        {
            if (!HasLine(classId))
                continue;

            uint32 const line = SkillLineForClass(classId);
            bool const has = player->HasSkill(line);
            if (holds[classId] && !has)
                player->LearnDefaultSkill(line, 0);
            else if (!holds[classId] && has)
                player->SetSkill(line, 0, 0, 0);   // also forgets any spell left on the line (none is known)
        }

        RefreshMechanics(player);
    }

    void ScheduleSync(Player* player)
    {
        if (!Hero::IsHero(player))
            return;

        player->m_Events.CancelEventGroup(SYNC_EVENT_GROUP);
        player->m_Events.AddEventAtOffset([player]()
        {
            if (player->IsInWorld())
                SyncLines(player);
        }, 1ms, SYNC_EVENT_GROUP);
    }

    Result LearnAbility(Player* player, uint32 spellId)
    {
        Ability const* ability = Find(spellId);
        Result result = ValidateLearn(spellId, ability, MakeContext(player, spellId));
        if (result != Result::Ok)
            return result;

        player->learnSpell(spellId);
        if (!player->HasSpell(spellId))
            return Result::Refused;

        // The line first, so the client has the tab when the spellbook rebuilds.
        uint32 const line = SkillLineForClass(ability->classId);
        if (!player->HasSkill(line))
            player->LearnDefaultSkill(line, 0);

        RefreshMechanics(player);
        return Result::Ok;
    }

    Result UnlearnAbility(Player* player, uint32 spellId)
    {
        Ability const* ability = Find(spellId);
        Result result = ValidateUnlearn(spellId, ability, MakeContext(player, spellId));
        if (result != Result::Ok)
            return result;

        // removeSpell only takes a talent's dependents along, so the abilities that require this one (spell_required)
        // go with it: a spell that needs a spell the Hero no longer has would be dead in the book.
        std::vector<uint32> remove = { spellId };
        for (std::size_t i = 0; i < remove.size(); ++i)
        {
            auto [begin, end] = sSpellMgr->GetSpellsRequiringSpellBounds(remove[i]);
            for (auto itr = begin; itr != end; ++itr)
            {
                Ability const* dependent = Find(itr->second);
                if (dependent && dependent->kind != Kind::Talent && player->HasSpell(dependent->spell) &&
                    std::find(remove.begin(), remove.end(), dependent->spell) == remove.end())
                    remove.push_back(dependent->spell);
            }
        }

        for (uint32 id : remove)
            player->removeSpell(id, SPEC_MASK_ALL, false);

        // Drops the class line if that was its last spell, and refreshes the class mechanics.
        SyncLines(player);
        return Result::Ok;
    }

    uint32 LearnAllAvailable(Player* player)
    {
        if (!Hero::IsHero(player))
            return 0;

        // A spell that needs another one (Demoralizing Roar needs Bear Form) can come before it in the table, so go
        // round until a pass learns nothing.
        uint32 learned = 0;
        bool progress = true;
        while (progress)
        {
            progress = false;
            for (Ability const& ability : GetTable())
            {
                Context context = MakeContext(player, ability.spell);
                context.inCombat = false;   // a GM tool: combat does not stop it
                if (ValidateLearn(ability.spell, &ability, context) != Result::Ok)
                    continue;

                player->learnSpell(ability.spell);
                if (player->HasSpell(ability.spell))
                {
                    ++learned;
                    progress = true;
                }
            }
        }

        SyncLines(player);
        return learned;
    }

    bool LearnAllMyClassCommand(ChatHandler* handler)
    {
        handler->PSendSysMessage("Learned {} Hero abilities.", LearnAllAvailable(handler->GetPlayer()));
        return true;
    }
}

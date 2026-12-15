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
#include "DBCStores.h"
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

        // And the trainer's ReqAbility, which spell_required does not hold (Greater Blessing of Might needs Blessing
        // of Might), folded into hero_ability by write_class_advancement.py.
        Ability const* ability = Find(spellId);
        if (ability && ability->reqSpell && !player->HasSpell(ability->reqSpell))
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

        // No table (the startup load found no rows): do nothing. An empty table must never read as "the Hero knows
        // nothing", which would drop every line and, with it, every class spell.
        bool const tableLoaded = !GetTable().empty();
        if (!tableLoaded)
            return;

        for (uint8 classId = 1; classId <= 11; ++classId)
        {
            if (!HasLine(classId))
                continue;

            // "Holds" is decided from the line's own SkillLineAbility rows against the spell map in every spec: that
            // is exactly what dropping the skill removes spells from (Player::SetSkill), so a drop loses nothing, and
            // it does not depend on the hero_ability table agreeing with the rows.
            uint32 const line = SkillLineForClass(classId);
            bool holdsSpell = false;
            for (SkillLineAbilityEntry const* pAbility : GetSkillLineAbilitiesBySkillLine(line))
            {
                auto itr = player->GetSpellMap().find(pAbility->Spell);
                if (itr != player->GetSpellMap().end() &&
                    IsKnownInAnySpec(itr->second->State == PLAYERSPELL_REMOVED, itr->second->specMask))
                {
                    holdsSpell = true;
                    break;
                }
            }

            switch (DecideLineAction(tableLoaded, player->HasSkill(line), holdsSpell))
            {
                case LineAction::Grant:
                    player->LearnDefaultSkill(line, 0);
                    break;
                case LineAction::Drop:
                    player->SetSkill(line, 0, 0, 0);
                    break;
                case LineAction::Keep:
                    break;
            }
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

        // removeSpell only takes a talent's dependents along, so the abilities that need this one (spell_required, or
        // the trainer's ReqAbility in hero_ability) go with it: a spell that needs a spell the Hero no longer has
        // would be dead in the book.
        std::vector<uint32> remove = UnlearnClosure(spellId, [player](uint32 spell)
        {
            std::vector<uint32> dependents;
            auto addIfKnownAbility = [&](uint32 id)
            {
                Ability const* dependent = Find(id);
                if (dependent && dependent->kind != Kind::Talent && player->HasSpell(id))
                    dependents.push_back(id);
            };

            auto [begin, end] = sSpellMgr->GetSpellsRequiringSpellBounds(spell);
            for (auto itr = begin; itr != end; ++itr)
                addIfKnownAbility(itr->second);

            for (Ability const& other : GetTable())
                if (other.reqSpell == spell)
                    addIfKnownAbility(other.spell);

            return dependents;
        });

        for (uint32 id : remove)
            player->removeSpell(id, SPEC_MASK_ALL, false);

        // Drops the class line if that was its last spell, and refreshes the class mechanics.
        SyncLines(player);
        return Result::Ok;
    }

    uint32 LearnAllAvailable(Player* player, uint8 onlyClass)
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
                if (!PassesClassFilter(ability, onlyClass))
                    continue;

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

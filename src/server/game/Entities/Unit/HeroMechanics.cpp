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

// Custom: Classless Hero HC2 - fork file, not upstream.

#include "HeroMechanics.h"
#include "Player.h"
#include "Log.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include <vector>

namespace Hero
{
    bool IsHero(Unit const* unit)
    {
        return unit && unit->IsPlayer() && IsHeroClass(unit->getClass());
    }

    bool IsRunelessPlayer(Unit const* unit)
    {
        Player const* player = unit ? unit->ToPlayer() : nullptr;
        return player && !player->IsClass(CLASS_DEATH_KNIGHT, CLASS_CONTEXT_ABILITY);
    }

    namespace
    {
        std::vector<uint32> RogueEnergySpells;
    }

    void LoadRogueEnergySpells()
    {
        RogueEnergySpells.clear();
        for (uint32 spellId = 1; spellId < sSpellMgr->GetSpellInfoStoreSize(); ++spellId)
            if (SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId))
                if (spellInfo->SpellFamilyName == SPELLFAMILY_ROGUE && spellInfo->PowerType == POWER_ENERGY)
                    RogueEnergySpells.push_back(spellId);

        LOG_INFO("server.loading", ">> Classless Hero: {} rogue energy spells count for the rogue kit",
            RogueEnergySpells.size());
    }

    std::span<uint32 const> GetRogueEnergySpells()
    {
        return RogueEnergySpells;
    }

    bool KnowsKit(Player const* player, Kit kit)
    {
        auto hasSpell = [player](uint32 spellId) { return player->HasSpell(spellId); };
        if (KnowsAnyRank(GetKitKeySpells(kit), hasSpell,
            [](uint32 spellId) { return sSpellMgr->GetNextSpellInChain(spellId); }))
            return true;

        if (kit != Kit::Rogue)
            return false;

        for (uint32 spellId : RogueEnergySpells)
            if (hasSpell(spellId))
                return true;

        return false;
    }

    Optional<bool> AnswerIsClass(Player const* hero, Classes playerClass, ClassContext context)
    {
        return AnswerIsClass(playerClass, context, hero->GetShapeshiftForm(),
            [hero](Kit kit) { return KnowsKit(hero, kit); });
    }

    Optional<bool> OnPlayerIsClass(Player const* player, Classes playerClass, ClassContext context)
    {
        if (!IsHeroClass(player->getClass()))
            return std::nullopt;

        return AnswerIsClass(player, playerClass, context);
    }

    bool OnPlayerHasActivePowerType(Player const* player, Powers power)
    {
        return IsHeroClass(player->getClass()) && HasActivePowerType(power);
    }

    bool KeepsPoolsOnShift(Unit const* unit)
    {
        return IsHero(unit);
    }

    void OnRuneReady(Player* player, uint8 index)
    {
        if (IsHero(player))
            player->AddRunePower(index);
    }

    bool GetsRangedWeaponAttackPower(Player const* player)
    {
        return IsHero(player) || player->IsClass(CLASS_HUNTER, CLASS_CONTEXT_STATS);
    }
}

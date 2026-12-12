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

// Custom: the Classless Hero's class checks and resources (.agents/plans/classless-hero/classless-hero.PLAN.md,
// stage HC3; sections 3.5 and 3.6, decisions 8A and 11).
//
// - OnPlayerIsClass: the capability table in Hero::AnswerIsClass (HeroMechanics.h). ScriptMgr takes the first
//   script that answers. rogue_hooks.cpp also answers (Rogue, ABILITY_REACTIVE), false for every player, and
//   custom_hero_test.cpp answers (DK, ABILITY) true for its GM testers. A Hero gives the same answers to both pairs,
//   so the order the loaders register these scripts in doesn't matter.
// - OnPlayerHasActivePowerType: mana, rage, energy and runic power are active for a Hero in any form (ruling 11aB,
//   23A).
// - OnStartup: the rogue kit's energy spell list (Hero::LoadRogueEnergySpells), built once from the spell store.
// Every other class returns at the class compare (Hero::OnPlayerIsClass): Player::IsClass asks this for every class
// check on every player.

#include "HeroMechanics.h"
#include "Player.h"
#include "ScriptMgr.h"

class Custom_HeroClass : public PlayerScript
{
public:
    Custom_HeroClass() : PlayerScript("Custom_HeroClass",
        { PLAYERHOOK_ON_PLAYER_IS_CLASS, PLAYERHOOK_ON_PLAYER_HAS_ACTIVE_POWER_TYPE }) { }

    Optional<bool> OnPlayerIsClass(Player const* player, Classes playerClass, ClassContext context) override
    {
        return Hero::OnPlayerIsClass(player, playerClass, context);
    }

    bool OnPlayerHasActivePowerType(Player const* player, Powers power) override
    {
        return Hero::OnPlayerHasActivePowerType(player, power);
    }
};

class Custom_HeroClassWorld : public WorldScript
{
public:
    Custom_HeroClassWorld() : WorldScript("Custom_HeroClassWorld", { WORLDHOOK_ON_STARTUP }) { }

    void OnStartup() override
    {
        Hero::LoadRogueEnergySpells();
    }
};

void AddSC_custom_hero_class()
{
    new Custom_HeroClass();
    new Custom_HeroClassWorld();
}

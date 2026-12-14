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
//   script that answers. rogue_hooks.cpp and warrior_hooks.cpp also answer (Rogue, ABILITY_REACTIVE) and (Warrior,
//   ABILITY_REACTIVE), false for every player, and custom_hero_test.cpp answers (DK, ABILITY) true for its GM
//   testers. A Hero gives the same answers to all three pairs, so the order the loaders register these scripts in
//   doesn't matter.
// - OnPlayerHasActivePowerType: mana, rage, energy and runic power are active for a Hero in any form (ruling 11aB,
//   23A).
// - OnPlayerLogin: Rune Haste and its sync for a Hero (DeathKnight::EnsureHeroRuneHaste, HC5 ruling 39A); a Death
//   Knight gets them from Runic Focus. Login covers a new Hero too (its first login).
// - OnPlayerLearnSpell and OnPlayerLogin: the Obliterate disease guard when a Hero learns Obliterate
//   (DeathKnight::EnsureHeroObliterateGuard, ruling 45A); login covers a Hero that learned it before this hook.
// - OnPlayerBeforeGuardianInitStatsForLevel (HC7, ruling 13A): a Hero's pet keeps the pet type it was made with
//   (a tamed or called hunter pet, a summoned demon, ghoul or elemental). Guardian::InitStatsForLevel otherwise picks
//   it from the owner's class (IsClass(X, CLASS_CONTEXT_PET)), before the pet is the Hero's active pet.
// - OnStartup: the rogue kit's energy spell list (Hero::LoadRogueEnergySpells), built once from the spell store, and
//   (HC8) the class quests held from a Hero for decision 60 (Hero::LoadQuestHolds, HeroItems.h).
// Every other class returns at the class compare (Hero::OnPlayerIsClass): Player::IsClass asks this for every class
// check on every player.

#include "DeathKnightMechanics.h"
#include "HeroItems.h"
#include "HeroMechanics.h"
#include "Pet.h"
#include "Player.h"
#include "ScriptMgr.h"

class Custom_HeroClass : public PlayerScript
{
public:
    Custom_HeroClass() : PlayerScript("Custom_HeroClass",
        { PLAYERHOOK_ON_PLAYER_IS_CLASS, PLAYERHOOK_ON_PLAYER_HAS_ACTIVE_POWER_TYPE, PLAYERHOOK_ON_LOGIN,
          PLAYERHOOK_ON_LEARN_SPELL, PLAYERHOOK_ON_BEFORE_GUARDIAN_INIT_STATS_FOR_LEVEL }) { }

    Optional<bool> OnPlayerIsClass(Player const* player, Classes playerClass, ClassContext context) override
    {
        return Hero::OnPlayerIsClass(player, playerClass, context);
    }

    bool OnPlayerHasActivePowerType(Player const* player, Powers power) override
    {
        return Hero::OnPlayerHasActivePowerType(player, power);
    }

    void OnPlayerLogin(Player* player) override
    {
        DeathKnight::EnsureHeroRuneHaste(player);
        DeathKnight::EnsureHeroObliterateGuard(player, 0);
    }

    void OnPlayerLearnSpell(Player* player, uint32 spellId) override
    {
        DeathKnight::EnsureHeroObliterateGuard(player, spellId);
    }

    void OnPlayerBeforeGuardianInitStatsForLevel(Player* player, Guardian* guardian, CreatureTemplate const* /*cinfo*/,
        PetType& petType) override
    {
        if (petType != MAX_PET_TYPE || !Hero::IsHero(player) || !guardian->IsPet())
            return;

        petType = guardian->ToPet()->getPetType();
    }
};

class Custom_HeroClassWorld : public WorldScript
{
public:
    Custom_HeroClassWorld() : WorldScript("Custom_HeroClassWorld", { WORLDHOOK_ON_STARTUP }) { }

    void OnStartup() override
    {
        Hero::LoadRogueEnergySpells();
        Hero::LoadQuestHolds();
    }
};

void AddSC_custom_hero_class()
{
    new Custom_HeroClass();
    new Custom_HeroClassWorld();
}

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

// Custom: classless enchants W5, Beast and Blade: the hook functions called from other files (EnchantBeastAndBlade.h).

#include "EnchantBeastAndBlade.h"
#include "EnchantPetSpecials.h"
#include "EnchantWarriorPoints.h"
#include "MysticEnchants.h"
#include "Pet.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include <algorithm>

namespace MysticEnchants::BeastAndBlade
{
    namespace
    {
        bool ClauseActive(Unit const* unit, uint8 clause)
        {
            return IsClauseActive(unit, ENCHANT_BEAST_AND_BLADE, clause);
        }

        bool AddsComboPoints(SpellInfo const* spellInfo)
        {
            return std::any_of(spellInfo->Effects.begin(), spellInfo->Effects.end(), [](SpellEffectInfo const& effect)
            {
                return effect.IsEffect(SPELL_EFFECT_ADD_COMBO_POINTS);
            });
        }

        // The player's own hunter pet (a Hero's tamed pet is one), alive and in the world, or null.
        Pet* HunterPet(Player* player)
        {
            Pet* pet = player->GetPet();
            if (!pet || !pet->IsInWorld() || !pet->IsAlive() || pet->getPetType() != HUNTER_PET)
                return nullptr;
            return pet;
        }

        void GrantBladeBeast(Player* player)
        {
            if (Pet* pet = HunterPet(player))
                player->AddAura(SPELL_BLADE_BEAST, pet);   // a fresh stack and a fresh 10 sec (stacks to 5)
        }

        void RollPlanOfAttack(Player* player, uint8 pointsSpent)
        {
            if (!player->IsAlive() || !ClauseActive(player, CLAUSE_PLAN_OF_ATTACK))
                return;

            if (Rogue::RollProcChance(player, PlanOfAttackChancePct(pointsSpent)))
                player->AddAura(SPELL_PLAN_OF_ATTACK, player);
        }

        // A finisher: the points are read at the cast, before its effects. A melee finisher spends them in its own
        // finish phase (this update) and keeps them on a miss, dodge or parry, so the roll waits one update and runs
        // only if the points dropped (the rogue rule, RogueMechanics.cpp OnSpellCast). A missile finisher (Deadly
        // Throw) clears them at impact: it rolls at the cast, as the rogue code counts it.
        void OnFinisherCast(Player* player, SpellInfo const* spellInfo, uint8 points)
        {
            if (spellInfo->Speed > 0.0f)
            {
                RollPlanOfAttack(player, points);
                return;
            }

            player->m_Events.AddEventAtOffset([player, points]()
            {
                uint8 const now = player->GetComboPoints();
                if (now < points)
                    RollPlanOfAttack(player, points);
            }, Milliseconds(1));
        }

        // Ambush spends every Plan of Attack stack for a fresh Double Team with as many stacks (the old one removed
        // first, so a refresh never keeps its old count).
        void SpendPlanOfAttack(Player* player)
        {
            Aura* plan = player->GetAura(SPELL_PLAN_OF_ATTACK, player->GetGUID());
            if (!plan)
                return;

            uint8 const stacks = plan->GetStackAmount();
            plan->Remove();
            player->RemoveAurasDueToSpell(SPELL_DOUBLE_TEAM);
            player->SetAuraStack(SPELL_DOUBLE_TEAM, player, stacks);
        }

        // PetSpecials onCast: one basic attack or slotted command of the owner's hunter pet.
        void OnPetSpecialCast(Player* owner, Unit* pet, Unit* /*target*/, SpellInfo const* /*spellInfo*/,
            PetSpecials::Kind /*kind*/)
        {
            if (!pet || !ClauseActive(owner, CLAUSE_BLADE_BEAST))
                return;

            uint32 const energy = EnergyForSpecial(pet->HasAura(SPELL_BLADE_BEAST, owner->GetGUID()),
                owner->GetMaxPower(POWER_ENERGY));
            if (energy)
                owner->EnergizeBySpell(owner, SPELL_BLADE_BEAST, energy, POWER_ENERGY);
        }

        // PetSpecials modifyDamage: every hit of a pet special attack (helpers included) while Double Team is up.
        void ModifyPetSpecialDamage(PetSpecials::Hit const& hit, int32& damage)
        {
            Aura const* team = hit.owner->GetAura(SPELL_DOUBLE_TEAM, hit.owner->GetGUID());
            if (!team || !ClauseActive(hit.owner, CLAUSE_PLAN_OF_ATTACK))
                return;

            damage = DoubleTeamDamage(damage, team->GetStackAmount());
        }
    }

    void OnPlayerCast(Player* player, Spell const* spell)
    {
        if (!player || !spell || spell->IsTriggered() || !player->HasAura(SPELL_BEAST_AND_BLADE_AURA))
            return;

        SpellInfo const* spellInfo = spell->GetSpellInfo();
        uint32 const original = OriginalOf(spellInfo->Id);

        bool const warriorBuilder = WarriorPoints::IsBuilder(original) && WarriorPoints::IsActive(player);
        bool const addsComboPoints = AddsComboPoints(spellInfo) && !IsPointGrantOnly(original);
        if (IsBuilderCast(false, addsComboPoints, warriorBuilder) &&
            ClauseActive(player, CLAUSE_BLADE_BEAST))
            GrantBladeBeast(player);

        uint8 const points = player->GetComboPoints();
        if (IsFinisherCast(false, spellInfo->NeedsComboPoints(), points) &&
            ClauseActive(player, CLAUSE_PLAN_OF_ATTACK))
            OnFinisherCast(player, spellInfo, points);

        if (original == SPELL_AMBUSH && ClauseActive(player, CLAUSE_PLAN_OF_ATTACK))
            SpendPlanOfAttack(player);
    }

    void OnEnchantRemoved(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_PLAN_OF_ATTACK);
        unit->RemoveAurasDueToSpell(SPELL_DOUBLE_TEAM);

        if (Player* player = unit->ToPlayer())
            if (Pet* pet = player->GetPet())
                pet->RemoveAurasDueToSpell(SPELL_BLADE_BEAST, player->GetGUID());
    }

    void RegisterPetListener()
    {
        PetSpecials::Listener listener;
        listener.enchantAura = SPELL_BEAST_AND_BLADE_AURA;
        listener.onCast = &OnPetSpecialCast;
        listener.modifyDamage = &ModifyPetSpecialDamage;
        PetSpecials::Register(listener);
    }
}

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

// Custom: classless enchants W11, Thermal Void: the world side (EnchantThermalVoid.h).

#include "EnchantThermalVoid.h"
#include "DBCStores.h"
#include "DruidMechanics.h"
#include "Item.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "ShamanMechanics.h"
#include "Spell.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "WarlockMechanics.h"
#include "WarriorMechanics.h"

namespace MysticEnchants::ThermalVoid
{
    namespace
    {
        // As Player::_ApplyItemBonuses adds it to the armor's BASE_VALUE.
        uint32 BaseArmorOf(Player const* player, ItemTemplate const* proto)
        {
            if (proto->ScalingStatValue > 0)
            {
                ScalingStatDistributionEntry const* distribution = proto->ScalingStatDistribution ?
                    sScalingStatDistributionStore.LookupEntry(proto->ScalingStatDistribution) : nullptr;
                uint32 const level = distribution ? std::min<uint32>(player->GetLevel(), distribution->MaxLevel) :
                    player->GetLevel();
                if (ScalingStatValuesEntry const* values = sScalingStatValuesStore.LookupEntry(level))
                {
                    uint32 const armor = values->getArmorMod(proto->ScalingStatValue);
                    return armor ? armor : proto->Armor;
                }
            }

            return ItemBaseArmor(proto->Armor, proto->ArmorDamageModifier);
        }

        void EndStorm(Unit* unit)
        {
            unit->RemoveAurasDueToSpell(SPELL_SNOWSTORM);
            unit->RemoveAurasDueToSpell(SPELL_CLAD_IN_FROST);
        }
    }

    bool IsReady(Unit const* unit, uint8 clause)
    {
        return unit && unit->HasAura(SPELL_ROCKBITER_WEAPON) && IsClauseActive(unit, ENCHANT_THERMAL_VOID, clause);
    }

    int32 WantedClothArmor(Player const* player)
    {
        if (!player || !player->HasAura(SPELL_ICE_ARMOR) || !IsReady(player, CLAUSE_CLOTH))
            return 0;

        // These forms multiply item armor themselves. Bestial Fury too: its form is FORM_BEAR, with 1178's +370%.
        ShapeshiftForm const form = player->GetShapeshiftForm();
        if (Druid::IsInBearForm(player) || Warlock::IsInDarkApotheosis(player) || form == FORM_METAMORPHOSIS ||
            form == FORM_MOONKIN || form == FORM_TREE)
            return 0;

        uint32 clothArmor = 0;
        for (uint8 slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
            if (Item const* item = player->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            {
                ItemTemplate const* proto = item->GetTemplate();
                clothArmor += ClothArmorOf(proto->Class, proto->SubClass, item->IsBroken(),
                    BaseArmorOf(player, proto));
            }

        return ClothArmorBonus(clothArmor);
    }

    void Sync(Player* player)
    {
        if (!player->HasAura(SPELL_THERMAL_VOID_AURA))
            return;

        // The aura's script computes the amount (spell_custom_thermal_void_armor), so any recount gives the same.
        int32 const wanted = WantedClothArmor(player);
        AuraEffect* armor = player->GetAuraEffect(SPELL_CLOTH_ARMOR, EFFECT_0);
        if (!wanted)
        {
            if (armor)
                player->RemoveAurasDueToSpell(SPELL_CLOTH_ARMOR);
        }
        else if (!armor)
            player->CastSpell(player, SPELL_CLOTH_ARMOR, TRIGGERED_FULL_MASK);
        else if (armor->GetAmount() != wanted)
            armor->ChangeAmount(wanted);

        if ((player->HasAura(SPELL_SNOWSTORM) || player->HasAura(SPELL_CLAD_IN_FROST)) &&
            !IsReady(player, CLAUSE_STORM))
            EndStorm(player);
    }

    void Clear(Unit* unit)
    {
        if (!unit)
            return;

        unit->RemoveAurasDueToSpell(SPELL_CLOTH_ARMOR);
        EndStorm(unit);
    }

    bool MayRecastBarrier(Unit const* caster, AuraEffect const* barrier)
    {
        return caster && barrier && barrier->GetId() == SPELL_ICE_BARRIER &&
            barrier->GetCasterGUID() == caster->GetGUID() && IsReady(caster, CLAUSE_STORM);
    }

    void OnBarrierCast(Player* player)
    {
        if (!player || !player->IsAlive() || !IsReady(player, CLAUSE_STORM))
            return;

        player->CastSpell(player, SPELL_SNOWSTORM, TRIGGERED_FULL_MASK);
        player->CastSpell(player, SPELL_CLAD_IN_FROST, TRIGGERED_FULL_MASK);
    }

    void OnSpellCast(Player* player, Spell const* spell)
    {
        SpellInfo const* spellInfo = spell->GetSpellInfo();
        if (!player->HasAura(SPELL_CLAD_IN_FROST) || !CutsBarrier(spellInfo->Id, spellInfo->GetSchoolMask(),
            spell->IsTriggered(), spell->m_CastItem != nullptr) || !IsReady(player, CLAUSE_STORM))
            return;

        // It waits for the end of Ice Barrier's own GCD, so the client keeps the sweep.
        Warrior::ReduceCooldown(player, SPELL_ICE_BARRIER, Milliseconds(CLAD_CUT_MS));
    }

    void OnFrostBlastHit(Player* player)
    {
        if (!IsReady(player, CLAUSE_FROST_BLAST))
            return;

        Warrior::ReduceCooldown(player, SPELL_ICE_BARRIER, Milliseconds(BLAST_CUT_MS));
        Shaman::AddStoneskin(player, BLAST_STONESKIN);
    }
}

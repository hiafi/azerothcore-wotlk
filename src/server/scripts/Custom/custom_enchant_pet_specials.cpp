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

// Custom: classless enchants W5, the shared pet special attack hook (EnchantPetSpecials.h): the three hooks. Nothing
// runs while no enchant has registered a listener; each listener is gated by its enchant aura and checks its own
// clause.

#include "AllSpellScript.h"
#include "EnchantPetSpecials.h"
#include "ScriptMgr.h"
#include "UnitScript.h"

// Once per pet special attack cast (Spell::cast): a basic attack or a slotted command, not its helpers.
class custom_enchant_pet_specials_cast : public AllSpellScript
{
public:
    custom_enchant_pet_specials_cast()
        : AllSpellScript("custom_enchant_pet_specials_cast", { ALLSPELLHOOK_ON_CAST })
    {
    }

    void OnSpellCast(Spell* spell, Unit* caster, SpellInfo const* spellInfo, bool /*skipCheck*/) override
    {
        MysticEnchants::PetSpecials::OnCast(spell, caster, spellInfo);
    }
};

// Every landed hit (after mitigation) and its damage before mitigation (Unit::CalculateSpellDamageTaken).
class custom_enchant_pet_specials_hit : public UnitScript
{
public:
    custom_enchant_pet_specials_hit()
        : UnitScript("custom_enchant_pet_specials_hit", true,
            { UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN, UNITHOOK_ON_SPELL_DAMAGE_TAKEN_FINAL })
    {
    }

    void ModifySpellDamageTaken(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo) override
    {
        MysticEnchants::PetSpecials::ModifyDamage(target, attacker, damage, spellInfo);
    }

    void OnSpellDamageTakenFinal(Unit* target, Unit* attacker, int32 damage, SpellInfo const* spellInfo,
        bool isCrit) override
    {
        MysticEnchants::PetSpecials::OnHit(target, attacker, damage, spellInfo, isCrit);
    }
};

void AddSC_custom_enchant_pet_specials()
{
    new custom_enchant_pet_specials_cast();
    new custom_enchant_pet_specials_hit();
}

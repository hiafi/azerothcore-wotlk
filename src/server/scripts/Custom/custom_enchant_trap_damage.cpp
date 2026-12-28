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

// Custom: classless enchants W5, the shared trap damage hook (EnchantTrapDamage.h): one UnitScript for the three paths
// (the Explosive Trap blast 13812 and ground fire 202057, direct hits; the Immolation Trap DoT 13797, ticks). No spell
// script is bound to a trap spell. Nothing runs while no enchant has registered a listener; each listener is gated by
// its enchant aura and checks its own clause.

#include "EnchantTrapDamage.h"
#include "ScriptMgr.h"
#include "UnitScript.h"

class custom_enchant_trap_damage : public UnitScript
{
public:
    custom_enchant_trap_damage()
        : UnitScript("custom_enchant_trap_damage", true,
            { UNITHOOK_MODIFY_SPELL_DAMAGE_TAKEN, UNITHOOK_ON_SPELL_DAMAGE_TAKEN_FINAL,
              UNITHOOK_MODIFY_PERIODIC_DAMAGE_AURAS_TICK, UNITHOOK_ON_PERIODIC_DAMAGE_FINAL })
    {
    }

    // The blast and the ground fire, before armor, crit and the target's taken modifiers.
    void ModifySpellDamageTaken(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo) override
    {
        MysticEnchants::TrapDamage::ModifyDirectDamage(target, attacker, damage, spellInfo);
    }

    void OnSpellDamageTakenFinal(Unit* target, Unit* attacker, int32 damage, SpellInfo const* spellInfo,
        bool isCrit) override
    {
        if (damage > 0)
            MysticEnchants::TrapDamage::OnHit(target, attacker, uint32(damage), spellInfo, isCrit);
    }

    // The Immolation Trap tick, before the target's taken modifiers and crit
    // (AuraEffect::HandlePeriodicDamageAurasTick).
    void ModifyPeriodicDamageAurasTick(Unit* target, Unit* attacker, uint32& damage,
        SpellInfo const* spellInfo) override
    {
        MysticEnchants::TrapDamage::ModifyTickDamage(target, attacker, damage, spellInfo);
    }

    void OnPeriodicDamageFinal(Unit* target, Unit* attacker, uint32 damage, SpellInfo const* spellInfo,
        bool isCrit) override
    {
        if (damage)
            MysticEnchants::TrapDamage::OnHit(target, attacker, damage, spellInfo, isCrit);
    }
};

void AddSC_custom_enchant_trap_damage()
{
    new custom_enchant_trap_damage();
}

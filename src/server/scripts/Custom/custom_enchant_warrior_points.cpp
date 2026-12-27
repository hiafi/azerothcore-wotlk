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

// Custom: classless enchants W4, combo points for warriors (EnchantWarriorPoints.h): the builder hook. Gated by
// MysticEnchants::IsClauseActive inside WarriorPoints::OnSpellHit.

#include "EnchantWarriorPoints.h"
#include "ScriptMgr.h"
#include "UnitScript.h"

// Heroic Strike, Mortal Strike and Slam award their point here. Unit::CalculateSpellDamageTaken calls this hook once
// per landed, damaging hit (Spell::DoAllEffectOnTarget's m_damage > 0 branch, after the hit roll and the immunity
// check), so a miss, dodge, parry or immune hit gives nothing, and the hook runs once per hit however many enchants are
// slotted. All three are instant GCD strikes in this fork (Heroic Strike 78 has no ON_NEXT_SWING attribute), so the
// point lands with the strike. A spell script per strike would need three bindings and a twin's binding each; a proc
// row on the enchant auras would fire once per slotted enchant.
class custom_enchant_warrior_points_builder : public UnitScript
{
public:
    custom_enchant_warrior_points_builder()
        : UnitScript("custom_enchant_warrior_points_builder", true, { UNITHOOK_ON_SPELL_DAMAGE_TAKEN_FINAL })
    {
    }

    void OnSpellDamageTakenFinal(Unit* target, Unit* attacker, int32 /*damage*/, SpellInfo const* spellInfo,
        bool /*isCrit*/) override
    {
        MysticEnchants::WarriorPoints::OnSpellHit(target, attacker, spellInfo);
    }
};

void AddSC_custom_enchant_warrior_points()
{
    new custom_enchant_warrior_points_builder();
}

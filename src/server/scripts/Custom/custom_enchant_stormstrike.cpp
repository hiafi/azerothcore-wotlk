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

// Custom: classless enchants W6, the shared "your Stormstrike landed" hook (EnchantStormstrike.h): the UnitScript that
// records each strike's damage and crit for a shaman carrying a listener's enchant aura. The landed call itself is one
// Custom line in spell_sha_enh_stormstrike (spell_shaman_enhancement.cpp). Nothing runs while no enchant has
// registered a listener.

#include "EnchantStormstrike.h"
#include "ScriptMgr.h"
#include "UnitScript.h"

class custom_enchant_stormstrike : public UnitScript
{
public:
    custom_enchant_stormstrike()
        : UnitScript("custom_enchant_stormstrike", true, { UNITHOOK_ON_SPELL_DAMAGE_TAKEN_FINAL })
    {
    }

    void OnSpellDamageTakenFinal(Unit* target, Unit* attacker, int32 damage, SpellInfo const* spellInfo,
        bool isCrit) override
    {
        MysticEnchants::Stormstrike::OnStrikeDamage(target, attacker, damage, spellInfo, isCrit);
    }
};

void AddSC_custom_enchant_stormstrike()
{
    new custom_enchant_stormstrike();
}

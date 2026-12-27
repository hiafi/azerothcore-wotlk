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

// Custom: classless enchants W4, Dragon Warrior: the hook functions called from other files (EnchantDragonWarrior.h).

#include "EnchantDragonWarrior.h"
#include "CooldownMechanics.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "WarriorMechanics.h"

namespace MysticEnchants::DragonWarrior
{
    namespace
    {
        // Slam's cooldown ends now, or once its own GCD sweep has run (Warrior::ResetMortalStrike's shape: never on
        // the GCD category). A deferred reset checks the clause again; the event list dies with the player.
        void ResetSlam(Player* warrior)
        {
            if (!warrior->GetSpellHistory()->HasCooldown(SPELL_SLAM))
                return;

            if (uint32 const waitMs = Warrior::OwnGcdRemainingMs(warrior, SPELL_SLAM))
            {
                warrior->m_Events.AddEventAtOffset([warrior]()
                {
                    if (IsClauseActive(warrior, ENCHANT_DRAGON_WARRIOR, CLAUSE_DRAGON_WARRIOR))
                        CooldownMechanics::ResetSpellCooldown(warrior, SPELL_SLAM);
                }, Milliseconds(waitMs));
                return;
            }

            CooldownMechanics::ResetSpellCooldown(warrior, SPELL_SLAM);
        }
    }

    void Grant(Player* warrior)
    {
        if (!warrior || !IsClauseActive(warrior, ENCHANT_DRAGON_WARRIOR, CLAUSE_DRAGON_WARRIOR))
            return;

        warrior->RemoveAurasDueToSpell(SPELL_DRAGON_WARRIOR_BUFF);
        warrior->AddAura(SPELL_DRAGON_WARRIOR_BUFF, warrior);
        ResetSlam(warrior);
    }

    bool IsEmpowered(Unit const* warrior)
    {
        return warrior && warrior->HasAura(SPELL_DRAGON_WARRIOR_BUFF) &&
            IsClauseActive(warrior, ENCHANT_DRAGON_WARRIOR, CLAUSE_DRAGON_WARRIOR);
    }

    void Spend(Player* warrior)
    {
        if (!warrior)
            return;

        warrior->RemoveAurasDueToSpell(SPELL_DRAGON_WARRIOR_BUFF);
        if (warrior->IsAlive())
            warrior->CastSpell(warrior, SPELL_DRAGON_FURY, true);
    }

    void Clear(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_DRAGON_WARRIOR_BUFF);
    }
}

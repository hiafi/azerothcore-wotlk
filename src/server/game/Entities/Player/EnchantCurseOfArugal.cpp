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

// Custom: classless enchants W11, Curse of Arugal: the hook functions called from other files (EnchantCurseOfArugal.h).

#include "EnchantCurseOfArugal.h"
#include "EnchantFormGate.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"

namespace MysticEnchants::CurseOfArugal
{
    namespace
    {
        // The Vampiric Touch whose hit is being applied on this thread (a map's update thread). Set only around that
        // synchronous hit (Spell::DoAllEffectOnTarget, BeforeHit to AfterHit), so nothing else reads it as set.
        thread_local Landing t_landing;
    }

    bool InWorgenForm(Unit const* unit)
    {
        return FormGate::InForm(unit, SPELL_WORGEN_FORM);
    }

    bool GivesShadowDamage(Player const* player)
    {
        return IsClauseActive(player, ENCHANT_CURSE_OF_ARUGAL, CLAUSE_FORM) &&
            IsClauseActive(player, ENCHANT_CURSE_OF_ARUGAL, CLAUSE_SHADOWFORM) && !player->HasAura(SPELL_SHADOWFORM);
    }

    void OnFinisherLanded(Unit* caster)
    {
        Player* player = caster ? caster->ToPlayer() : nullptr;
        if (!player || !player->IsAlive() || !InWorgenForm(player) ||
            !IsClauseActive(player, ENCHANT_CURSE_OF_ARUGAL, CLAUSE_GUILE))
            return;

        if (!Rogue::RollProcChance(player, GuileChancePct(player->GetComboPoints())))
            return;

        // A fresh 12 sec, never a refresh: so no modifier of the old buff is carried over.
        player->RemoveAurasDueToSpell(SPELL_GOLDRINNS_GUILE);
        player->CastSpell(player, SPELL_GOLDRINNS_GUILE, true);
    }

    void AwardGuilePoints(Player* player, Unit* target)
    {
        if (player && target && target != player)
            Rogue::GainComboPoints(player, target, int8(GUILE_COMBO_POINTS));
    }

    void EnterLanding(ObjectGuid caster, bool empowered)
    {
        t_landing = { caster, empowered };
    }

    void LeaveLanding()
    {
        t_landing = {};
    }

    Landing const& CurrentLanding()
    {
        return t_landing;
    }

    void Clear(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_GOLDRINNS_GUILE);
    }
}

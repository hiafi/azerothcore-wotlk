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

// Custom: classless enchants W10, Forbidden Technique: the hook functions called from other files
// (EnchantForbiddenTechnique.h).

#include "EnchantForbiddenTechnique.h"
#include "EnchantSafeReturn.h"
#include "EnchantShadowClone.h"
#include "EnchantStrikeHit.h"
#include "Item.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "RogueMechanics.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace MysticEnchants::ForbiddenTechnique
{
    // The Shadow goes with Forbidden Dance; this only bounds it should nothing else take it away.
    static constexpr Milliseconds SHADOW_SPARE_TIME = 2s;

    static Situation Now(Player const* player)
    {
        Situation now;
        now.clauseActive = IsClauseActive(player, ENCHANT_FORBIDDEN_TECHNIQUE, CLAUSE_TECHNIQUE);
        now.dancing = player->HasAura(SPELL_FORBIDDEN_DANCE);
        now.inVehicle = player->GetVehicle() != nullptr;
        now.onTransport = player->GetTransport() != nullptr;
        return now;
    }

    SpellCastResult CheckCast(Unit* caster, SpellInfo const* spellInfo)
    {
        Player const* player = caster ? caster->ToPlayer() : nullptr;
        if (!player || !spellInfo)
            return SPELL_FAILED_SPELL_UNAVAILABLE;

        SpellCastResult const result = CheckShot(Now(player));
        if (result != SPELL_CAST_OK)
            return result;

        Item const* weapon = player->GetWeaponForAttack(RANGED_ATTACK, true);
        if (!weapon || !weapon->IsFitToSpellRequirements(spellInfo))
            return SPELL_FAILED_EQUIPPED_ITEM_CLASS;

        return SPELL_CAST_OK;
    }

    void OnShotHit(Player* player, Unit* target, SpellInfo const* spellInfo)
    {
        // A target immune to the damage still counts as hit
        if (!player || !target || target == player || !player->IsInWorld() ||
            target->IsImmunedToDamage(player, spellInfo) || !StepsIn(Now(player), player->IsAlive(), target->IsAlive(), player->IsBeingTeleported()))
            return;

        SpellInfo const* dance = sSpellMgr->GetSpellInfo(SPELL_FORBIDDEN_DANCE);
        if (!dance)
            return;

        // The point first: the server keeps the old position until the client has answered the teleport.
        SafeReturn::Point const point = SafeReturn::Remember(player);
        bool const started = ShadowClone::Summon(player, Position(point.x, point.y, point.z, point.orientation),
            SPELL_FORBIDDEN_DANCE, Milliseconds(dance->GetMaxDuration()) + SHADOW_SPARE_TIME) &&
            player->CastSpell(target, SPELL_AMBUSH_TELEPORT, TRIGGERED_FULL_MASK) == SPELL_CAST_OK;
        if (started)
        {
            if (player->CastSpell(player, SPELL_SHADOW_DANCE, TRIGGERED_FULL_MASK) == SPELL_CAST_OK)
                Rogue::GrantPremeditation(player);
            player->CastSpell(player, SPELL_FORBIDDEN_DANCE, TRIGGERED_FULL_MASK);
        }

        // No Shadow and no point without the Dance that ends them
        if (!player->HasAura(SPELL_FORBIDDEN_DANCE))
        {
            ShadowClone::Dismiss(player);
            SafeReturn::Forget(player);
        }
    }

    void OnAmbushHit(Player* player, Spell* spell, Unit* target)
    {
        // Every Ambush on either realm comes here: the aura first
        if (!player || !spell || !target || !player->HasAura(SPELL_FORBIDDEN_DANCE))
            return;

        if (!ThrowsDagger(OriginalOf(spell->GetSpellInfo()->Id), spell->IsTriggered(), true,
            IsClauseActive(player, ENCHANT_FORBIDDEN_TECHNIQUE, CLAUSE_TECHNIQUE), target->IsAlive()))
            return;

        ShadowClone::Throw(player, target);
        StrikeHit::Cast(player, target, SPELL_DUSK_DAGGER, StrikeHit::StrikeCrit(spell, target));
    }

    void OnDanceRemoved(Player* player, bool died)
    {
        if (!player)
            return;

        ShadowClone::Dismiss(player);
        // Another teleport is under way (a boss moves the player, or a Shadowstep): ours would replace it
        if (died || player->IsBeingTeleported())
            SafeReturn::Forget(player);
        else
            SafeReturn::Return(player);
    }

    void EndDance(Unit* unit)
    {
        if (unit)
            unit->RemoveAurasDueToSpell(SPELL_FORBIDDEN_DANCE);
    }
}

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

// Custom: classless enchants W8, Vampire Lord: the hook functions called from other files (EnchantVampireLord.h).

#include "EnchantVampireLord.h"
#include "EnchantAllyHeal.h"
#include "EnchantAtonement.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "Unit.h"

namespace MysticEnchants::VampireLord
{
    LeechRate EventRate(Unit const* player, ProcEventInfo const& eventInfo)
    {
        SpellInfo const* spell = eventInfo.GetSpellInfo();
        DamageInfo const* damage = eventInfo.GetDamageInfo();
        if (!spell || !damage || !damage->GetDamage() || eventInfo.GetActionTarget() == player)
            return LeechRate::None;

        // Set for a hit, not for a periodic tick.
        Spell const* hit = eventInfo.GetProcSpell();
        SpellInfo const* parent = hit ? hit->GetTriggeredByAuraSpellInfo() : nullptr;
        return RateOf({
            .schoolMask = uint32(spell->GetSchoolMask()),
            .magicClass = spell->DmgClass == SPELL_DAMAGE_CLASS_MAGIC,
            .area = spell->IsAffectingArea() || spell->GetFirstRankSpell()->Id == SPELL_SEED_OF_CORRUPTION,
            .periodic = damage->GetDamageType() == DOT,
            .parentArea = parent && parent->IsAffectingArea(),
            .parentChanneled = parent && parent->IsChanneled(),
        });
    }

    void Leech(Unit* player, uint32 damage, int32 pct)
    {
        if (AllyHeal::NeedsHealing(player->GetHealth(), player->GetMaxHealth()))
            AllyHeal::Heal(player, player, SPELL_VAMPIRE_LORD_HEAL, Atonement::HealPerAlly(damage, pct, 1, 1));

        AllyHeal::HealFromDamage(player, player, damage,
            {
                .heal = SPELL_VAMPIRE_LORD_HEAL,
                .pct = pct,
                .allies = LEECH_ALLIES,
                .range = AllyHeal::RANGE_NEAR_CASTER,
                .withCaster = false,
            });
    }

    static Aura* FindBeaconAura(Unit* player)
    {
        // LIMIT_N: at most one, in the caster's list wherever its ally is.
        for (Aura* aura : player->GetSingleCastAuras())
            if (aura->GetId() == SPELL_BEACON_OF_SHADOW)
                return aura;

        return nullptr;
    }

    Unit* FindBeacon(Unit* player)
    {
        Aura const* beacon = FindBeaconAura(player);
        return beacon ? beacon->GetUnitOwner() : nullptr;
    }

    void HealBeacon(Unit* player, uint32 damage, int32 pct)
    {
        Unit* ally = FindBeacon(player);
        if (ally && AllyHeal::NeedsHealing(ally->GetHealth(), ally->GetMaxHealth()) &&
            player->IsWithinDistInMap(ally, BEACON_HEAL_RANGE) &&
            AllyHeal::CanHeal(player, ally, SPELL_BEACON_OF_SHADOW_HEAL))
            AllyHeal::Heal(player, ally, SPELL_BEACON_OF_SHADOW_HEAL, Atonement::HealPerAlly(damage, pct, 1, 1));
    }

    void RemoveBeacon(Unit* player)
    {
        if (Aura* beacon = FindBeaconAura(player))
            beacon->Remove();
    }
}

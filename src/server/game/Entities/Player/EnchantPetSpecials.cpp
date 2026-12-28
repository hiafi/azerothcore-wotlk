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

// Custom: classless enchants W5, the shared pet special attack hook: the world side (EnchantPetSpecials.h).

#include "EnchantPetSpecials.h"
#include "HunterMechanics.h"
#include "Pet.h"
#include "Player.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "Unit.h"
#include <vector>

namespace MysticEnchants::PetSpecials
{
    static_assert(SPELL_KILL_COMMAND == HunterData::SPELL_KILL_COMMAND);
    static_assert(SPELL_KILL_COMMAND_STRIKE == HunterData::SPELL_KILL_COMMAND_STRIKE);

    namespace
    {
        // Filled at startup by the enchants' AddSC_ functions, read only afterwards (the map threads never write).
        std::vector<Listener>& Listeners()
        {
            static std::vector<Listener> listeners;
            return listeners;
        }

        // The owner of a hunter pet that casts a pet special attack, or null. Cheapest checks first: this runs for
        // every spell cast and every damaging spell hit in the world while a listener is registered.
        Player* OwnerOf(Unit* caster, SpellInfo const* spellInfo, Kind& kind)
        {
            kind = Kind::None;
            if (!caster || !spellInfo || !caster->IsPet())
                return nullptr;

            kind = Classify(spellInfo->SpellFamilyName, spellInfo->SpellFamilyFlags[2], spellInfo->Id);
            if (kind == Kind::None)
                return nullptr;

            Pet* pet = caster->ToPet();
            if (pet->getPetType() != HUNTER_PET)
                return nullptr;

            Player* owner = pet->GetOwner();
            if (!owner || owner->GetPetGUID() != pet->GetGUID())
                return nullptr;

            // A pet charmed away from its owner attacks for someone else.
            ObjectGuid const charmer = pet->GetCharmerGUID();
            if (!charmer.IsEmpty() && charmer != owner->GetGUID())
                return nullptr;

            return owner;
        }
    }

    void Register(Listener const& listener)
    {
        if (listener.enchantAura)
            Listeners().push_back(listener);
    }

    void OnCast(Spell const* spell, Unit* caster, SpellInfo const* spellInfo)
    {
        if (Listeners().empty())
            return;

        Kind kind;
        Player* owner = OwnerOf(caster, spellInfo, kind);
        if (!owner || !CountsAsAttack(kind, kind == Kind::Commanded && Hunter::IsSlottedCommand(spellInfo->Id)))
            return;

        Unit* target = spell ? spell->m_targets.GetUnitTarget() : nullptr;
        for (Listener const& listener : Listeners())
            if (listener.onCast && owner->HasAura(listener.enchantAura))
                listener.onCast(owner, caster, target, spellInfo, kind);
    }

    void OnHit(Unit* target, Unit* attacker, int32 damage, SpellInfo const* spellInfo, bool crit)
    {
        if (Listeners().empty() || !target)
            return;

        Kind kind;
        Player* owner = OwnerOf(attacker, spellInfo, kind);
        if (!owner)
            return;

        Hit const hit{ owner, attacker, target, spellInfo, kind };
        for (Listener const& listener : Listeners())
            if (listener.onHit && owner->HasAura(listener.enchantAura))
                listener.onHit(hit, damage, crit);
    }

    void ModifyDamage(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo)
    {
        if (Listeners().empty() || !target || damage <= 0)
            return;

        Kind kind;
        Player* owner = OwnerOf(attacker, spellInfo, kind);
        if (!owner)
            return;

        Hit const hit{ owner, attacker, target, spellInfo, kind };
        for (Listener const& listener : Listeners())
            if (listener.modifyDamage && owner->HasAura(listener.enchantAura))
                listener.modifyDamage(hit, damage);
    }
}

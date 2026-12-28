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

// Custom: classless enchants W5, the shared trap damage hook: the world side (EnchantTrapDamage.h).

#include "EnchantTrapDamage.h"
#include "Generated/HunterData.h"
#include "MysticEnchants.h"
#include "Player.h"
#include "SpellInfo.h"
#include "Unit.h"
#include <vector>

namespace MysticEnchants::TrapDamage
{
    static_assert(SPELL_EXPLOSIVE_TRAP_BLAST == HunterData::SPELL_EXPLOSIVE_TRAP_EFFECT);
    static_assert(SPELL_EXPLOSIVE_TRAP_FIRE == HunterData::SPELL_EXPLOSIVE_TRAP_FIRE);
    static_assert(SPELL_IMMOLATION_TRAP_DOT == HunterData::SPELL_IMMOLATION_TRAP_13797);

    namespace
    {
        // Filled at startup by the enchants' AddSC_ functions, read only afterwards (the map threads never write).
        std::vector<Listener>& Listeners()
        {
            static std::vector<Listener> listeners;
            return listeners;
        }

        // The hunter whose trap made this hit, or null. Cheapest checks first: this runs for every damaging spell hit
        // and tick in the world while a listener is registered. The attacker is the trap's original caster for the
        // blast (Spell::DoAllEffectOnTarget), the caster of 202057, and the Immolation Trap aura's caster.
        Player* HunterOf(Unit* attacker, SpellInfo const* spellInfo, Path& path)
        {
            path = Path::None;
            if (!attacker || !spellInfo || !attacker->IsPlayer())
                return nullptr;

            path = Classify(MysticEnchants::OriginalOf(spellInfo->Id));
            return path == Path::None ? nullptr : attacker->ToPlayer();
        }
    }

    void Register(Listener const& listener)
    {
        if (listener.enchantAura)
            Listeners().push_back(listener);
    }

    void OnHit(Unit* target, Unit* attacker, uint32 damage, SpellInfo const* spellInfo, bool crit)
    {
        if (Listeners().empty() || !target)
            return;

        Path path;
        Player* hunter = HunterOf(attacker, spellInfo, path);
        if (!hunter)
            return;

        for (Listener const& listener : Listeners())
            if (listener.onHit && hunter->HasAura(listener.enchantAura))
                listener.onHit(hunter, target, spellInfo, path, damage, crit);
    }

    void ModifyDirectDamage(Unit* target, Unit* attacker, int32& damage, SpellInfo const* spellInfo)
    {
        if (Listeners().empty() || !target || damage <= 0)
            return;

        Path path;
        Player* hunter = HunterOf(attacker, spellInfo, path);
        if (!hunter || IsPeriodic(path))
            return;

        uint32 amount = uint32(damage);
        for (Listener const& listener : Listeners())
            if (listener.modifyDamage && hunter->HasAura(listener.enchantAura))
                listener.modifyDamage(hunter, target, spellInfo, path, amount);
        damage = int32(amount);
    }

    void ModifyTickDamage(Unit* target, Unit* attacker, uint32& damage, SpellInfo const* spellInfo)
    {
        if (Listeners().empty() || !target || !damage)
            return;

        Path path;
        Player* hunter = HunterOf(attacker, spellInfo, path);
        if (!hunter || !IsPeriodic(path))
            return;

        for (Listener const& listener : Listeners())
            if (listener.modifyDamage && hunter->HasAura(listener.enchantAura))
                listener.modifyDamage(hunter, target, spellInfo, path, damage);
    }
}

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

#ifndef AZEROTHCORE_ENCHANT_TWINS_H
#define AZEROTHCORE_ENCHANT_TWINS_H

// Custom: classless enchants W3, the twins in the last exact-id checks of the caster wave (mapping section 3): Lightning
// Overload (spell_sha_ele_lightning_overload, spell_shaman_elemental.cpp) and Conflagrate (spell_warl_conflagrate,
// spell_warlock_destruction.cpp). A twin is an added spell that counts as an original (MysticEnchants::OriginalOf);
// it exists only while its enchant is on, so a character without one sees no change. The pure rule is unit tested
// (src/test/server/game/Entities/EnchantTwinsTest.cpp).

#include "Define.h"
#include "ObjectGuid.h"

class AuraEffect;
class Player;
class Unit;
enum SpellCastResult : uint8;

namespace MysticEnchants::Twins
{
    // The damage factor of a Lightning Overload copy cast for a twin of its parent: the twin's spell power coefficient
    // over the original's (potency makes the base and the coefficient move together, so this is the twin's hit over
    // the original's). 1 when either is unknown, so the copy then deals what it deals for the original.
    constexpr float CopyScale(float twinCoefficient, float originalCoefficient)
    {
        return twinCoefficient > 0.0f && originalCoefficient > 0.0f ? twinCoefficient / originalCoefficient : 1.0f;
    }

    // CopyScale for the parent `parentId`: its first SCHOOL_DAMAGE effect against the original's. 1 for an original or
    // an unknown spell.
    float CopyScaleOf(uint32 parentId);

    // Lightning Overload's copy cast: for an original exactly the stock CastSpell(target, copy, true); for a twin the
    // same cast with the twin's id in the copy's effect 2 value (the copies have no effect 2), which
    // spell_custom_enchant_twin_overload_copy reads to scale the hit.
    SpellCastResult CastOverloadCopy(Player* player, Unit* target, uint32 copy, uint32 parentId);

    // The DoT Conflagrate reads: the caster's EFFECT_0 aura effect of `original` on `target` (Immolate's DoT, as the
    // stock site reads it), or else the caster's periodic damage effect of a twin of it. Null when there is neither.
    AuraEffect* FindDot(Unit const* target, uint32 original, ObjectGuid casterGuid);

    // For the other sites that key an aura by id (HasAura, GetAura; census-w3 CENSUS-W3-B): the id of the caster's aura
    // on `target` that is, or counts as, `original` (by its periodic damage effect), else `original` itself. A twin
    // that shares the original's place (spell_group) is alone, so the first match is the only one.
    uint32 OwnAuraIdCountingAs(Unit const* target, ObjectGuid casterGuid, uint32 original);
}

#endif

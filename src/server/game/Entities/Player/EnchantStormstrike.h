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

#ifndef AZEROTHCORE_ENCHANT_STORMSTRIKE_H
#define AZEROTHCORE_ENCHANT_STORMSTRIKE_H

// Custom: classless enchants W6, the shared "your Stormstrike landed" hook (census-w6/WP1-REPORT.md "Shared pieces";
// CENSUS-W6-D section 3). An enchant registers a Listener from its AddSC_ function. Once per Stormstrike 17364 cast
// that hit its target and had at least one weapon strike land (a damaging hit, absorbed or not; W6 review ruling E),
// after the stock work of spell_sha_enh_stormstrike's AfterHit (one Custom line there calls OnLanded), each listener
// whose enchant aura the shaman carries gets the target, the stock landed sum of both strikes and each strike's
// damage and crit (tracked by the UnitScript in src/server/scripts/Custom/
// custom_enchant_stormstrike.cpp, only for a player carrying a listener's aura). The listener checks its own clause
// (MysticEnchants::IsClauseActive). Nothing runs while no listener is registered.

#include "Define.h"

class Player;
class SpellInfo;
class Unit;

namespace MysticEnchants::Stormstrike
{
    constexpr uint32 SPELL_STORMSTRIKE = 17364;             // the cast; d1 0x1000000 is its own cooldown bit
    constexpr uint32 SPELL_STORMSTRIKE_MAIN_HAND = 32175;   // the main-hand strike (TRIGGER_SPELL, ALWAYS_HIT)
    constexpr uint32 SPELL_STORMSTRIKE_OFF_HAND = 32176;    // the off-hand strike; none without an off-hand weapon

    enum class Hand : uint8 { None, Main, Off };

    // Pure: which strike a spell is (exact ids: no Stormstrike twin exists).
    constexpr Hand HandOf(uint32 spellId)
    {
        return spellId == SPELL_STORMSTRIKE_MAIN_HAND ? Hand::Main
            : spellId == SPELL_STORMSTRIKE_OFF_HAND ? Hand::Off : Hand::None;
    }

    struct Strike
    {
        bool hit = false;       // the strike dealt a damaging hit to the target
        bool crit = false;
        uint32 damage = 0;      // after mitigation, before absorbs (OnSpellDamageTakenFinal)
    };

    struct Landed
    {
        Player* shaman = nullptr;
        Unit* target = nullptr;     // the primary target; may have died to the strikes
        uint32 landed = 0;          // the stock sum (both strikes; 0 when both were fully absorbed)
        Strike mainHand;
        Strike offHand;

        constexpr bool AnyCrit() const { return mainHand.crit || offHand.crit; }
        constexpr uint8 StrikesHit() const { return uint8(mainHand.hit) + uint8(offHand.hit); }
        // W6 review ruling E: the listeners run only when a weapon strike landed (a fully absorbed one counts).
        constexpr bool FiresListeners() const { return landed > 0 || StrikesHit() > 0; }
    };

    struct Listener
    {
        // The enchant's aura (SPELL_<STEM>_AURA). No callback runs for a shaman without it.
        uint32 enchantAura = 0;
        void (*onLanded)(Landed const& landed) = nullptr;
    };

    // Call from an AddSC_ function (startup, single thread). Listeners are never removed.
    void Register(Listener const& listener);

    // The world side. OnStrikeDamage: the UnitScript, per damaging strike hit. OnLanded: spell_sha_enh_stormstrike's
    // AfterHit, once per cast on its primary target (player casters only). Both return at once while no listener is
    // registered.
    void OnStrikeDamage(Unit* target, Unit* attacker, int32 damage, SpellInfo const* spellInfo, bool crit);
    void OnLanded(Player* shaman, Unit* target, uint32 landed);
}

#endif

/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License as published by the
 * Free Software Foundation; either version 2 of the License, or (at your
 * option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#ifndef MODULE_DPSSIM_SIMACTOR_H
#define MODULE_DPSSIM_SIMACTOR_H

#include "Define.h"
#include "ObjectGuid.h"
#include "SharedDefines.h"
#include <array>
#include <map>
#include <string>
#include <vector>

class Player;
class WorldSession;

// A real, socketless Player built entirely in-memory - the mechanism the Phase 0
// headless-Player-construction spike confirmed (see the plan doc): core AzerothCore, no
// mod-playerbots dependency, touches zero SQL writes (the read-only in-memory PlayerInfo/
// PlayerLevelInfo/PlayerClassLevelInfo tables ObjectMgr already caches at boot are the only DB
// data consulted, via the same GiveLevel()/Player::Create() path a real login uses). Once
// created, it ticks through the normal Map::Update()/Unit::Update() path exactly like any other
// player on the map - no special pump loop needed.
class SimActor
{
public:
    struct Config
    {
        std::string Name = "SimActor";
        uint8 Race = 0;   // set by DpsSim.cpp/SimDaemon to a valid race/class combo (RACE_TROLL)
        uint8 Class = 0;  // (CLASS_MAGE) - kept unset here so a caller can't forget to pick one
        // Classless Hero HC10 WP-D: nonzero = create the actor as a Hero (class 10) bot with this profile class (a
        // stock playable class, normally Class). Create() stores the profile in mod-playerbots' HeroProfileStore in
        // memory only (never the shared playerbots DB), so PlayerbotAI::BotClass() and the factory take the Hero path
        // from SimBot::Create() on, and runs the login grants a Hero gets (see Create()). 0: a stock actor of Class.
        uint8 HeroProfileClass = 0;
        uint8 Gender = 0; // GENDER_MALE
        uint8 Level = 80;
        // Flat spell power added on top of the level/race baseline (Intellect/Spirit already
        // contribute automatically - see Unit::SpellBaseDamageBonusDone's "Custom: 0.5 point of
        // spellpower per point of Intellect and Spirit"). 0 models an unbuffed, ungeared actor.
        int32 SpellPower = 0;

        // Real item ids to equip, in listed order, via Player::StoreNewItemInBestSlots() - see
        // SimProfile.h's Profile::GearItemIds for the full doc comment (this struct just carries
        // whatever RunConfig::GearItemIds already holds). Applied before CombatRatings below.
        std::vector<uint32> GearItemIds;

        // Synthetic combat-rating top-ups, keyed by CombatRating (Unit.h) - see SimProfile.h's
        // Profile::CombatRatings for the full doc comment. Applied via Player::ApplyRatingMod()
        // after GearItemIds, so these layer on top of whatever gear already contributed rather
        // than replacing it.
        std::map<uint8, int32> CombatRatings;

        // Synthetic core-stat top-ups (Strength/Agility/Stamina/Intellect/Spirit), keyed by Stats
        // (SharedDefines.h) - see SimProfile.h's Profile::Stats for the full doc comment. Applied
        // via Player::HandleStatFlatModifier()/UpdateStatBuffMod().
        std::map<uint8, float> Stats;

        // Flat attack power on top of gear/level/race - see SimProfile.h's Profile::AttackPower
        // for the full doc comment. Applied via Player::HandleStatFlatModifier() against both the
        // melee and ranged attack-power UnitMods.
        int32 AttackPower = 0;

        // Optional start position on the map the Player is created on (the start map of Race/Class). Used by the
        // healing sim's allies, which must stand next to the healer; they take the healer's race, so both start on the
        // same map. Applied before the Player is added to the map, so no relocation or visibility update is involved.
        // Unset: the race's start position, as for every DPS-sim actor.
        bool HasPosition = false;
        // With HasPosition: the map the position is on, when it is not the race's start map (the mechanics sim puts a
        // whole group of mixed races on one map). The Player is moved to it before it is added to any map. Unset
        // (MAP_ID_START_MAP): the start map of Race/Class.
        static constexpr uint32 MAP_ID_START_MAP = 0xFFFFFFFF;
        uint32 MapId = MAP_ID_START_MAP;
        float PositionX = 0.0f;
        float PositionY = 0.0f;
        float PositionZ = 0.0f;
        float PositionO = 0.0f;
    };

    // run-sim.sh points the sim at a throwaway copy of the characters schema, never the live one. Defence in depth
    // on top of that: sim actors take guids from this reserved block instead of the Player generator (which would
    // give max(characters.guid)+1), so a stray write could never land on a real character even if the isolation
    // failed. The low guid is 32 bits; a generator would need two billion characters to reach it.
    static constexpr ObjectGuid::LowType SIM_GUID_BASE = 0x7FFF0000;

    [[nodiscard]] static bool IsSimGuid(ObjectGuid guid)
    {
        return guid.IsPlayer() && guid.GetCounter() >= SIM_GUID_BASE;
    }

    // Times Player::SaveToDB() was entered for a sim actor, counted by DpsSimPlayerScript::OnPlayerSave(). Must stay
    // 0: Create() zeroes the autosave interval, and nothing else in the sim path saves. Read by SimTests.
    static uint32 GetSaveAttempts();
    static void NoteSaveAttempt(ObjectGuid guid);

    ~SimActor();

    // Builds the socketless WorldSession + Player, levels it to Config.Level, applies the
    // synthetic stat block, and adds it live to its starting map. Returns false (logging why) on
    // any failure - the caller should abort the sim run rather than proceed with a half-built
    // actor. Safe to call at most once per instance.
    bool Create(Config const& config);

    [[nodiscard]] Player* GetPlayer() const { return _player; }

    // Equips the gear Create() could not: Dual Wield is learned later, by SimBot::Create(), so a second one-hand
    // weapon is refused at first (EQUIP_ERR_ITEM_CANT_BE_EQUIPPED, or EQUIP_ERR_CANT_DUAL_WIELD for an off-hand-only
    // weapon) for a class that learns the skill from a trainer (shaman, hunter, warrior). A Hero also defers a second
    // two-hander refused for a missing Titan's Grip and a relic refused until the kit teaches its class line; those
    // are the only refusals deferred. SimBot::Create() calls this once its spells, kit and talents are taught, with
    // the same Player. The items go in the order the profile listed them; one refused again is logged as an error, as
    // on the first pass. Nothing deferred (every class whose gear fits at creation): a no-op.
    static void EquipDeferredGear(Player* player);

    // The actor's power stats as the fight sees them: Create()'s "SimActor sheet" line is taken before talents, forms,
    // armors and buffs, so a caster's real spell power reads far above it (level60-stat-curve S6). Each iteration
    // loop (DPS, heal, tank, mechanics) samples its actor once per sim step after the AI has acted and logs one
    // "SimActor in-combat sheet" line at the end: the time-weighted mean over the measured fight of
    //   - spell power as spell damage reads it, Unit::SpellBaseDamageBonusDone() (the value
    //     Unit::SpellDamageBonusDone() adds x the coefficient), for the school with the highest mean (Holy to Arcane),
    //     split into the flat part (Player::GetBaseSpellPowerBonus(), the sheet line's "flat spell power"), the
    //     Intellect/2 + Spirit/2 part and the rest (auras, stat and attack power conversions);
    //   - healing power, Unit::SpellBaseHealingBonusDone(), for its own highest school;
    //   - melee and ranged attack power, Unit::GetTotalAttackPowerValue() (forms and weapon scaling included);
    //   - Intellect and Spirit.
    class InCombatSheet
    {
    public:
        // One sample, weighted by the step it covers
        void Sample(Player* player, uint32 stepMs);
        // The log line for the samples so far (nothing without one), then a reset for the next iteration
        void LogAndReset(std::string const& name);

    private:
        uint64 _totalMs = 0;
        std::array<double, MAX_SPELL_SCHOOL> _spellPower{};
        std::array<double, MAX_SPELL_SCHOOL> _healingPower{};
        double _flatSpellPower = 0.0;
        double _intellectSpiritPart = 0.0;
        double _meleeAttackPower = 0.0;
        double _rangedAttackPower = 0.0;
        double _intellect = 0.0;
        double _spirit = 0.0;
    };

private:
    WorldSession* _session = nullptr;
    Player* _player = nullptr;
    ObjectGuid::LowType _guidLow = 0;
};

#endif

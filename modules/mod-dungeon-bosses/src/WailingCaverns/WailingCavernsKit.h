/*
 * mod-dungeon-bosses, Wailing Caverns: the engine glue of the skeleton (WP-S0; handoff section 3.2 items 3, 8 and 9).
 * The pure half is WailingCavernsRework.h; the contracts are FangLordDream.h (the lords' dream and Fragments, defined
 * in WailingCavernsKit.cpp), NaralexAwakening.h (the awakening's helpers, defined there too) and MutanusFight.h (D9's).
 * The shared kit (src/Kit/) is under all of it. Owned by WP-S0 until it reports, then by the orchestrator (a WP asks
 * for a change in its report).
 *
 *   NoAssist              rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before UpdateVictim() (the
 *                         template's DONT_CALL_ASSISTANCE stops only the first call). Every boss and boss add, called
 *                         qualified: `WailingCavernsRework::NoAssist(me);` (tests/wailing_caverns_test.cpp checks every
 *                         `struct boss_` of every listed boss file).
 *   LeashOptions          the arena guard of a Wailing Caverns boss: the arena leash, no grips (the kit's LeashPreset).
 *   OnBossPull            the pull line: "wailing-caverns-build <boss> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   BoundsOf, FloorBounds the bots' hard bounds (`.Within(...)`): a slot's room (WailingCavernsRework.h ArenaFor) with
 *                         its z band (rule 14, RB-80).
 *   Instance helpers      WailingInstance (the instance or nullptr off map 43), SlotState, SectionOfSlot.
 *   RandomPlayer          the "random player" of the specs: the tank included unless the spec says otherwise (s7 #30
 *                         h A); RandomPlayerRule() for PickPlayers.
 *   go_wc_dwell_object    the dungeon's DungeonKit::JobObjectAI (portal, rod, thorns), AddSC_wailing_caverns_kit.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_KIT_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_KIT_H

#include "ArenaGuard.h"
#include "Define.h"
#include "DungeonKitLogic.h"
#include "MechanicRegistry.h"
#include "WailingCavernsRework.h"
#include <string>

class Creature;
class InstanceScript;
class Player;
class WorldObject;

namespace WailingCavernsRework
{
    // Rule 29 (LESSONS L1): no assist calls, every tick. Call first thing in UpdateAI, before UpdateVictim(), always
    // qualified (the host test greps for "WailingCavernsRework::NoAssist(me);").
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;

    // The arena guard options of a Wailing Caverns boss; `boss` names the log prefix "wailing-caverns-build <boss>
    // arena". Rule 77: a boss whose dream holds a living group member never evades (KT-WC's hold wraps this guard).
    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    // The pull of a reworked boss, from JustEngagedWith once the boss is engaged (after the health is set).
    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode = false);

    // The bots' bounds of a room (polygons and circles of the arena, with their z bands).
    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    // The room of a slot (the hard mode kill is Mutanus's chamber).
    BossMechanics::SpotBounds FloorBounds(uint32 slot);

    // The instance script of `o`'s map when it is Wailing Caverns' rework instance, else nullptr.
    InstanceScript* WailingInstance(WorldObject const* o);

    // A slot's state (TO_BE_DECIDED read as NOT_STARTED); NOT_STARTED without an instance.
    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    // The "random player" rule of this dungeon's specs (s7 #30 h A): the tank included, no range floor, any distance
    // up to `maxRange`. A spec that says "non-tank" sets rule.nonTank itself.
    DungeonKit::PickRule RandomPlayerRule(float maxRange = 100.f);
    // One random player of `me`'s fight by RandomPlayerRule (nullptr when none).
    Player* RandomPlayer(Creature* me, float maxRange = 100.f);

    // A bot (no session, or its socket closed; the Zul'Gurub altar rule): never arms the hard mode, never collects a
    // Fragment (s7 #12 A, rule 34).
    bool IsBotPlayer(Player const* player);
}

#endif

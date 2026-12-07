/*
 * mod-dungeon-bosses, Stormwind Stockade: the engine glue of the Stockade skeleton (WP-S0; handoff section 3.2 item
 * 9). The pure half is StockadeRework.h; the hostage tricks contract is HostageTricks.h; Bazil's hard mode hooks are
 * BazilFight.h; the shared kit (src/Kit/) is under all of it. Owned by WP-S0 until it reports, then by the
 * orchestrator (a WP asks for a change in its report). KT-S's GuardRoster (src/Kit/) drives freed and fighting guards;
 * this file only finds them.
 *
 *   NoAssist              section 3.5 rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before
 *                         UpdateVictim() (the template's DONT_CALL_ASSISTANCE stops only the first call). Every
 *                         boss, called qualified: `StockadeRework::NoAssist(me);` (tests/stockade_test.cpp checks
 *                         every `struct boss_` of every boss file).
 *   LeashOptions          the arena guard of a Stockade boss: the arena leash, no grips (the kit's LeashPreset);
 *                         only the group keeps him fighting (kLeashPlayerSideOnly, kLeashNoPlayersMs).
 *   OnBossPull            the pull line: "stockade-build <boss> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   <Room>FloorBounds     the bots' hard bounds (`.Within(...)`, section 3.5 rule 14): a room's arena with its z band,
 *                         Strict for Kam, Hamhock and Bazil (FloorBoundsStrict: a bot outside walks in).
 *   Instance helpers      StockadeInstance (the instance or nullptr off map 34), SlotState, RescuedMask,
 *                         IsHardModeArmed.
 *   Hostage helpers       HostageGuard / TrioGuards / LivingTrioGuards (by HostageBit through GetGuidData, never by
 *                         distance: RB-3), RescuedGuard, ReportHostageLost (rule 39: the boss reports, the instance
 *                         commits), ReleaseShackles (the chain, Shackled and the kneel off; the Broken Chains flash).
 *
 * The instance (instance_the_stockade_rework.cpp) owns: the 7 slots, the hostages (summoned bound at load and on a
 * boss's reset, committed at his DONE), the chain anchors, the rescued mask and its save, Bruegal's roll, the Bazil
 * gate (Bazil, his Insurgent and Convict, the dialogue guard), the door roster, the hard mode flag, its verdict, its
 * kill slot and loot bit, and the "STK" save. A boss reads its data with GetData (StockadeRework.h StockadeData) and
 * reports with SetData.
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_KIT_H
#define MOD_DUNGEON_BOSSES_STOCKADE_KIT_H

#include "ArenaGuard.h"
#include "Define.h"
#include "MechanicRegistry.h"
#include "StockadeRework.h"
#include <array>
#include <string>
#include <vector>

class Creature;
class InstanceScript;
class Unit;
class WorldObject;

namespace StockadeRework
{
    // Section 3.5 rule 29 (LESSONS L1): no assist calls, every tick. Call first thing in UpdateAI, before
    // UpdateVictim(), always qualified (the host test greps for "StockadeRework::NoAssist(me);").
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;
    // R-1-FW M-1 / R-1-BZ M2: only players and their pets, guardians and totems keep a Stockade boss fighting. The
    // freed guards (faction 495, held at 0 threat by the GuardRoster) count for neither rule: inside, nobody of the
    // group for 10 s evades him as before, and no living player-side unit on his threat list at all (a wipe) evades
    // him after 2 s (EVADE_REASON_NO_HOSTILES).
    bool constexpr kLeashPlayerSideOnly = true;
    uint32 constexpr kLeashNoPlayersMs = 2000;

    // The arena guard options of a Stockade boss; `boss` names the log prefix "stockade-build <boss> arena".
    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    // The pull of a reworked boss, from JustEngagedWith once the boss is engaged (after the health is set).
    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode = false);

    // The bots' bounds of a room (polygons and circles of the arena, with their z bands).
    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    // A slot's room (ArenaFor), Strict where FloorBoundsStrict (StockadeRework.h) says so: Kam, Hamhock, Bazil.
    BossMechanics::SpotBounds FloorBoundsOf(uint32 slot);
    BossMechanics::SpotBounds TargorrFloorBounds();
    BossMechanics::SpotBounds BruegalFloorBounds();
    BossMechanics::SpotBounds DextrenFloorBounds();     // the chamber and the west hall
    BossMechanics::SpotBounds KamFloorBounds();
    BossMechanics::SpotBounds HamhockFloorBounds();     // Hamhock's hall
    BossMechanics::SpotBounds BazilFloorBounds();       // Hamhock's hall too (s10 #20)

    // The instance script of `o`'s map when it is the Stockade's, else nullptr.
    InstanceScript* StockadeInstance(WorldObject const* o);

    // A slot's state (TO_BE_DECIDED read as NOT_STARTED); NOT_STARTED without an instance.
    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    // The committed 12-bit rescued mask (0 without an instance) and its count.
    uint32 RescuedMask(InstanceScript const* instance);
    uint32 RescuedCountOf(InstanceScript const* instance);

    // Bazil's pull is armed (heroic, the flag, the armed verdict): the hard mode package reads this.
    bool IsHardModeArmed(InstanceScript const* instance);

    // ---- Hostages (rule 39, RB-3) ----
    // The bound hostage of `bit` while the instance has one summoned (alive or dead), else nullptr.
    Creature* HostageGuard(InstanceScript* instance, uint32 bit);
    // The trio's three hostages by guard index (a slot is nullptr when that hostage is not summoned).
    std::array<Creature*, kGuardsPerTrio> TrioGuards(InstanceScript* instance, uint32 trio);
    // The trio's hostages alive and not reported lost, in guard order (the boss's "all dead" fallback is an empty
    // list).
    std::vector<Creature*> LivingTrioGuards(InstanceScript* instance, uint32 trio);
    // The Rescued Stockade Guard of `bit` at Bazil's door, else nullptr.
    Creature* RescuedGuard(InstanceScript* instance, uint32 bit);
    // The HostageBit of a bound hostage (by guid through the instance), else kHostageCount.
    uint32 HostageBitOf(InstanceScript* instance, Creature const* hostage);
    // Rule 39: a boss reports one of its trio lost (the instance counts it; its own death is counted too). Safe twice.
    void ReportHostageLost(InstanceScript* instance, uint32 bit);
    // Frees a bound hostage's body: the chain aura (any caster), Shackled and the kneel off, the Broken Chains flash.
    // Faction, react state and the fight are KT-S GuardRoster's (s7 #10 A: faction 495 while fighting).
    void ReleaseShackles(Creature* hostage);
    // Binds a hostage again (kneel, Shackled; the chain from `anchor` when given): the instance's summon path, and a
    // boss putting a guard back in the row (TG3 heroic: a saved guard goes back).
    void BindHostage(Creature* hostage, Unit* anchor);
}

#endif

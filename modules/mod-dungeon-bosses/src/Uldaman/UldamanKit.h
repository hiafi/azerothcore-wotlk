/*
 * mod-dungeon-bosses, Uldaman: the engine glue of the Uldaman skeleton (WP-S0; handoff section 3.2). The pure half is
 * UldamanRework.h; the Makers' Lights contract is MakersLights.h; Archaedas's hard mode hooks are ArchaedasFight.h;
 * the shared kit (src/Kit/) is under all of it. Owned by WP-S0 until it reports, then by the orchestrator (a WP asks
 * for a change in its report).
 *
 *   NoAssist              section 3.2 item 9, section 3.5 rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI,
 *                         before UpdateVictim() (the template's DONT_CALL_ASSISTANCE stops only the first call). Every
 *                         boss, called qualified: `UldamanRework::NoAssist(me);` (tests/uldaman_test.cpp checks every
 *                         `struct boss_` of every boss file).
 *   LeashOptions          the arena guard of an Uldaman boss: the arena leash, no grips (the kit's LeashPreset with the
 *                         Ragefire / Zul'Farrak / Gnomeregan values).
 *   OnBossPull            the pull line: "uldaman-build <boss> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   <Room>FloorBounds     the bots' hard bounds (`.Within(...)`, section 3.5 rule 14): a room's arena with its z band.
 *   SameFloor             rule 39: |dz| <= 8 yd between two objects (section 3's two floors).
 *   Instance helpers      UldamanInstance (the instance or nullptr off map 70), SlotState, IsHardModeArmed.
 *
 * The instance (instance_uldaman_rework.cpp) owns: the 10 slots, the doors and Ironaya's release, the Stone Keepers'
 * trial frame and controller summon, the Keepers' chest, the End NPC, the Conduit latch, the hard mode flag, its
 * verdict, its kill slot and loot bit, the Finder section, and the "ULD" save. A boss reads its data with GetData
 * (UldamanRework.h UldamanData) and reports with SetData.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_KIT_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_KIT_H

#include "ArenaGuard.h"
#include "Define.h"
#include "MechanicRegistry.h"
#include "UldamanRework.h"
#include <string>

class Creature;
class InstanceScript;
class WorldObject;

namespace UldamanRework
{
    // Section 3.2 item 9 (LESSONS L1): no assist calls, every tick. Call first thing in UpdateAI, before
    // UpdateVictim(), always qualified (the host test greps for "UldamanRework::NoAssist(me);").
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;

    // The arena guard options of an Uldaman boss; `boss` names the log prefix "uldaman-build <boss> arena".
    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    // The pull of a reworked boss, from JustEngagedWith once the boss is engaged (after the health is set).
    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode = false);

    // The bots' bounds of a room (polygons and circles of the arena, with their z bands).
    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    BossMechanics::SpotBounds ReveloshFloorBounds();
    BossMechanics::SpotBounds DwarvesFloorBounds();
    BossMechanics::SpotBounds IronayaFloorBounds();
    BossMechanics::SpotBounds SentinelFloorBounds();
    BossMechanics::SpotBounds StoneKeeperFloorBounds();     // the Ancient Stone Keeper's hall
    BossMechanics::SpotBounds GalgannFloorBounds();
    BossMechanics::SpotBounds GrimlokFloorBounds();
    BossMechanics::SpotBounds KeepersHallFloorBounds();     // the upper floor (the Stone Keepers)
    BossMechanics::SpotBounds ArchaedasFloorBounds();       // the lower floor (Archaedas, the hard mode)

    // Rule 39: the two objects stand on one floor (|dz| <= kSameFloorYd). False when either is missing.
    bool SameFloor(WorldObject const* a, WorldObject const* b);

    // The instance script of `o`'s map when it is Uldaman's, else nullptr.
    InstanceScript* UldamanInstance(WorldObject const* o);

    // A slot's state (TO_BE_DECIDED read as NOT_STARTED); NOT_STARTED without an instance.
    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    // Archaedas's pull is armed (heroic, the committed flag, the armed verdict): the hard mode package reads this.
    bool IsHardModeArmed(InstanceScript const* instance);
}

#endif

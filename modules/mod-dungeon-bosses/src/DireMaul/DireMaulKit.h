/*
 * mod-dungeon-bosses, Dire Maul: the engine glue of the Dire Maul skeleton (WP-S0; handoff section 3.2 items 5 to 9).
 * The pure half is DireMaulRework.h; the boss contracts are AlzzinFight.h, ImmoltharFight.h, GordokFight.h and
 * HenchmanMoves.h; the shared kit (src/Kit/) is under all of it. Owned by WP-S0 until it reports, then by the
 * orchestrator (a WP asks for a change in its report).
 *
 *   NoAssist              section 3.2 item 9, rule 29, LESSONS L1: SetAssistanceTimer(0) every UpdateAI, before
 *                         UpdateVictim() (the template's DONT_CALL_ASSISTANCE stops only the first call). Every boss
 *                         and boss add, called qualified: `DireMaulRework::NoAssist(me);` (tests/dire_maul_test.cpp
 *                         checks every `struct boss_` of every listed boss file).
 *   LeashOptions          the arena guard of a Dire Maul boss: the arena leash, no grips (the kit's LeashPreset).
 *   OnBossPull            the pull line: "dire-maul-build <boss> pull health=<max> heroic=<0|1> hardmode=<0|1>".
 *   FloorBounds(slot)     the bots' hard bounds (`.Within(...)`): the slot's first-cut room with its z band.
 *   Instance helpers      DireMaulInstance (the instance or nullptr off map 429), SlotState, IsHardModePull,
 *                         FavorMask, IsYielded, IsBotPlayer.
 *   The yield's unit part ApplyYieldedState (friendly, quiet, npcflags back, kept loaded) and ThroneSpot: KT-DM's Yield
 *                         and the instance's reload path share them, so a yielded henchman looks the same either way.
 *   Hard mode triggers    ArmHardMode (the pod, the Limiter, Kromcrush's gossip, the GM), and the gossip of Kromcrush's
 *                         opt-in that D14's AI forwards (KromcrushOptInHello / KromcrushOptInSelect).
 *   GO scripts            go_dm_fel_ripe_pod, go_dm_arcane_limiter (AddSC_dire_maul_kit).
 *
 * The KT-DM kit (handoff section 3.11; pure half and ids: DireMaulKitLogic.h; shared kit: DungeonKitTurned.h,
 * DungeonKitControlCount.h, DungeonKitObjectJobs.h):
 *   Yield                 F4, rule 58: a henchman yields alive (the instance's commit, then his unit part and the walk
 *                         to his throne spot); D10 to D14 call it once their favor's condition is met.
 *   TurnedTemplate        F36, rule 59, s7 #29 A: the TurnedSpec of Turned 217220 (released at half health, topped up
 *                         at the turn, the floor hook on); D4H arms a DungeonKit::TurnedSet with it.
 *   ForgeJob              F52, IM9: the ObjectJobSpec of Forge the Chain (217225 for humans, a 5 s DPS dwell at
 *                         anchor 301621 for bots); D9H opens a DungeonKit::ObjectJobs job per dark pylon.
 *   ShrugItOff            F62, GF3: the ControlCounterSpec of Fengus's count (full, half, none per kind per chase);
 *                         D12 (and D15H's Fengus) arms a DungeonKit::ControlCounter with it.
 *   go_dm_dwell_object    the job object's script (a DungeonKit::JobObjectAI); AddSC_dire_maul_kit also registers the
 *                         Turned floor hook (DungeonKit::AddSC_dungeon_kit_turned).
 *
 * The instance (instance_dire_maul_rework.cpp) owns: the 18 slots and the DONE-stays-DONE rule, the stock words 0 to 4,
 * the West gate, the pods, the Limiter's spawn, the favors and the yield commit, the favor buffs, the throne line-up
 * after a reload, the three hard mode flags, their pull snapshot, loot bit and kill slot, every chest (yield, hard
 * mode, tribute), Cho'Rush's credit, the respawn hold, the Finder section and the "DMR" save. A boss reads its data
 * with GetData (DireMaulRework.h DireMaulData) and reports with SetData or its BossAI slot.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_KIT_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_KIT_H

#include "ArenaGuard.h"
#include "Define.h"
#include "DireMaulKitLogic.h"
#include "DireMaulRework.h"
#include "DungeonKitControlCount.h"
#include "DungeonKitObjectJobs.h"
#include "DungeonKitTurned.h"
#include "MechanicRegistry.h"
#include "Position.h"
#include <functional>
#include <string>
#include <vector>

class Creature;
class GameObject;
class InstanceScript;
class Player;
class SummonList;
class Unit;
class WorldObject;

namespace DireMaulRework
{
    // Section 3.2 item 9 (LESSONS L1): no assist calls, every tick. Call first thing in UpdateAI, before
    // UpdateVictim(), always qualified (the host test greps for "DireMaulRework::NoAssist(me);").
    void NoAssist(Creature* me);

    uint32 constexpr kLeashNoTargetMs = 10000;      // evade after 10 s with no target inside
    uint32 constexpr kLeashBossGraceMs = 2000;      // the boss himself off it this long
    bool constexpr kLeashSwitchToInside = true;

    // The arena guard options of a Dire Maul boss; `boss` names the log prefix "dire-maul-build <boss> arena".
    DungeonKit::ArenaGuardOptions LeashOptions(std::string const& boss);

    // The pull of a reworked boss, from JustEngagedWith once the boss is engaged (after the health is set).
    void OnBossPull(Creature* boss, char const* bossKey, bool hardMode = false);

    // The bots' bounds of a room (polygons and circles of the arena, with their z bands).
    BossMechanics::SpotBounds BoundsOf(Arena const& arena);
    // The first-cut room of a slot (a hard mode slot is its end boss's room).
    BossMechanics::SpotBounds FloorBounds(uint32 slot);

    // The instance script of `o`'s map when it is Dire Maul's rework instance, else nullptr.
    InstanceScript* DireMaulInstance(WorldObject const* o);

    // A slot's state (TO_BE_DECIDED read as NOT_STARTED); NOT_STARTED without an instance.
    uint32 SlotState(InstanceScript const* instance, uint32 slot);

    // The end boss's pull of `section` is armed (heroic and its flag at his IN_PROGRESS): the hard mode package reads
    // this at the pull (after BossAI's _JustEngagedWith), never the flag alone.
    bool IsHardModePull(InstanceScript const* instance, uint32 section);

    // The favor mask (DireMaulRework.h FavorBit) and one henchman's yielded state.
    uint32 FavorMask(InstanceScript const* instance);
    bool IsYielded(InstanceScript const* instance, uint32 favor);
    // `me` is a henchman whose favor is committed (his slot DONE by a yield): his AI stays passive and changes nothing.
    bool IsYielded(Creature const* me);

    // A bot (no session, or its socket closed; the Zul'Gurub altar rule): never arms a hard mode.
    bool IsBotPlayer(Player const* player);

    // ----------------------------------------------------------------------------------------------------------------
    // The yield's unit part (section 3.2 item 7; KT-DM's Yield calls it right after the instance's commit)
    // ----------------------------------------------------------------------------------------------------------------
    // The henchman's spot before the throne (Kromcrush: before the arena), as a Position.
    Position ThroneSpot(uint32 favor);
    // Friendly (faction 35), out of combat with threat cleared, passive, the template's npcflags back (gossip, vendor,
    // quests), kept loaded (active: his walk crosses grids). Does not move him: KT-DM walks him to ThroneSpot; the
    // instance's reload path teleports him there.
    void ApplyYieldedState(Creature* henchman, uint32 favor);

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode triggers (section 3.7, s7 #15 A): the player-side checks (a bot, in combat) here, the rest again in
    // the instance. `pod` is the ripe pod's number (1 to 5) for East, 0 otherwise. Returns the verdict; logs a refusal.
    // ----------------------------------------------------------------------------------------------------------------
    ArmVerdict ArmHardMode(Player* player, uint32 section, uint32 pod = 0, bool gm = false);

    // Kromcrush's opt-in (D14 forwards its gossip here while he stands yielded; heroic, five favors, the confirm box):
    // Hello adds the option (or the missing count) and sends the menu; returns false when it is not his time (not
    // yielded, not Dire Maul) so D14 can show its own. Select runs the arm; true when the action was the opt-in's.
    uint32 constexpr kKromcrushOptInAction = 5300033;
    bool KromcrushOptInHello(Player* player, Creature* kromcrush);
    bool KromcrushOptInSelect(Player* player, Creature* kromcrush, uint32 action);

    // ----------------------------------------------------------------------------------------------------------------
    // The KT-DM kit (handoff section 3.11)
    // ----------------------------------------------------------------------------------------------------------------

    // F4, rule 58 (section 3.2 item 7; S0's commit): a henchman yields alive. Call it from the henchman's UpdateAI
    // (never from DamageTaken or SpellHit: keep him alive there and yield on the next tick) once his favor's condition
    // is met.
    //   1. instance->SetData(DATA_YIELD, slot): the instance checks it (a henchman slot, his own, not DONE, his body
    //      alive) and commits it: favor and yielded bits, slot DONE, his encounter credit, the favor buffs, his chest
    //      at his feet, the save. This helper never credits, sets DONE or places a chest (S0's deviation).
    //   2. Read back IsYielded(henchman): a refused commit returns Refused and changes nothing (the fight goes on).
    //   3. The unit part: his registry encounter ended (Mechanic::EndEncounter: zones, Soaks, the descriptor), the
    //      spec's summons despawned and fight auras taken off every player, other casters' auras off him (DoTs would
    //      pull him back into combat), full health, ApplyYieldedState (friendly 35, quiet, passive, his npcflags back,
    //      kept loaded), home set to ThroneSpot(favor) and a walk there (kYieldWalkPoint).
    // Afterwards his AI must stay passive: stop its events and scheduler, keep its arena guard off, and return early in
    // UpdateAI while IsYielded(me) (S0's contract). Logs "dire-maul-build <favor> yield-helper <result> why=<why>".
    struct YieldSpec
    {
        char const* why = "condition";              // the favor's condition, for the log ("door-broken", "contest")
        std::vector<uint32> clearPlayerAuras;       // the fight's auras taken off every player in the instance
        SummonList* summons = nullptr;              // despawned (BossAI's `summons`)
        bool fullHealth = true;                     // he stands at his throne at full health
        bool walk = true;                           // false: he stays where he is (his home is still the spot)
    };
    YieldResult Yield(Creature* henchman, uint32 slot, YieldSpec const& spec = {});
    // A yielded henchman's UpdateAI, every tick (then return): a walk that ended short of his spot (a path cut on the
    // long North walks, a stuck step) is finished by a teleport to his home (the throne spot).
    void YieldedTick(Creature* henchman);

    // F36, rule 59: Turned 217220 for a Dire Maul boss (D4H, The Nightmare Grove): released at kTurnedReleasePct of
    // max health, topped up to kTurnedFillPct at the turn, the floor hook on, the all-turned end the kit's KillTurned
    // unless `onAllTurned` is given. Arm a DungeonKit::TurnedSet with it at the hard mode pull; Describe() it into the
    // descriptor (bots attack a Turned teammate, the tank included; healers skip them).
    DungeonKit::TurnedSpec TurnedTemplate(char const* boss,
        std::function<void(Player* player, DungeonKit::TurnedRelease why)> onRelease = {},
        std::function<void(Player* player)> onTurn = {},
        std::function<void(std::vector<Player*> const& turned)> onAllTurned = {});

    // F52, IM9: Forge the Chain for a Dire Maul job object (D9H, Chain Him Yourselves): humans cast 217225 at the
    // object (5 s; the marker 217226), bots hold a 3 yd, 5 s Soak at anchor 301621 (bots only, DPS by default; D9H adds
    // its gaze aura to `who.excludeAuras`). One taker, then the job closes and the object locks.
    DungeonKit::ObjectJobSpec ForgeJob(char const* boss, std::function<void(Player* taker, GameObject* object)> onDone);

    // F62, GF3: Fengus's Shrug It Off for the unit of `entry` (D12; D15H's Fengus by `guid`): the count of
    // ShrugItOffRule, the bots' ControlEntry worth synced for every kind (pass `syncKinds` without the taunt for an
    // entry that never taunts), the push by script (a dungeon boss's knockback is voided by the core).
    DungeonKit::ControlCounterSpec ShrugItOff(uint32 entry,
        std::function<void(Unit* caster, DungeonKit::ControlVerdict const& verdict)> onUse, char const* boss = "fengus",
        uint64 guid = 0, uint8 syncKinds = DungeonKit::kControlKindAll);
}

#endif

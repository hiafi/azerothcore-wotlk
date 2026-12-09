/*
 * mod-dungeon-bosses, Wailing Caverns: the reworked Naralex awakening's contract (WP-S0 declares it; handoff section
 * 3.2 item 2, section 3.5 D9, section 3.7; rulings 2, 54, 55, 56, 60; s7 #13 A). S0 owns the state machine's first half
 * and its persistence; D9 (npc_naralex_awakening_rework.cpp on this header, plus
 * boss_mutanus_the_devourer_rework.cpp) owns the scene from Waiting on. After S0 reports this file is the
 * orchestrator's.
 *
 * The states (WailingCavernsRework.h AwakeningState; saved at once at every change, DATA_AWAKENING):
 *
 *   Idle     fewer than four fang lords DONE. The Disciple of Naralex (3678, faction 35) stands at his spawn with his
 *            idle menu (kGossipMenuIdle); Naralex (3679) sleeps on his bed.
 *   Flying   S0: at the fourth fang lord's DONE (any order, either section) the Disciple yells his stock group 0, takes
 *            the Owl Form copy (SPELL_DISCIPLE_OWL_FORM) and flies a straight line to kRitualSpot; at arrival, or after
 *            kFlightWatchdogMs, the instance sets him down there (home = the spot) and writes Waiting.
 *   Waiting  the Disciple at kRitualSpot with the Waiting menu (kGossipMenuWaiting): option 0 "Wake him." (plain, while
 *            the hard mode flag is off or option 1 cannot show: PlainWakeOffered) and, on heroic with four Fragments,
 *            option 1 "Wake him all at once." with its confirm box (HardModeOffered; it arms the flag through
 *            ArmHardModeAt). D9.
 *   Ritual   D9: the 10 s channel (SPELL_DISCIPLE_AWAKENING, the 6271 copy) while UNIT_FLAG_NON_ATTACKABLE; Naralex
 *            thrashes; no waves.
 *   Fight    D9: Mutanus (3654) summoned beside the bed at kMutanusStop (NM misfit 2: not the river spot), his slot 7.
 *            A wipe despawns him and every add, puts the Disciple back at the ritual spot with his gossip
 *            (ForceCreatureRespawn where a unit must return, rule 12) and writes Waiting. The instance's backstop does
 *            the same write when slot 7 leaves IN_PROGRESS without DONE.
 *   Done     the instance, at slot 7's DONE. D9's scene: Naralex says his stock lines 3 to 5, stands up and stays at
 *            his bed with the Disciple on both difficulties (the Waking Naralex ender on normal only; no fly-off).
 *
 * After a restart (S0, the instance's watch): the state settles by the slots (AwakeningSettled: four lords -> Waiting,
 * slot 7 DONE -> Done; a flight, a ritual or a fight cut by the restart starts over at Waiting); the Disciple stands at
 * the ritual spot from Waiting on (placed by the instance, home there); Naralex per NaralexRestored (asleep; awake at
 * his bed once slot 7 is DONE, on normal and heroic alike: s10 U11 B).
 *
 * What D9's Disciple AI keeps (the instance flies and places him):
 *   - In Idle and Flying it never moves him or changes his flight flags; it returns early from movement code while
 *     AwakeningState(me) is Flying (the instance's MotionMaster point and the watchdog own him).
 *   - It never evades him off the ritual spot (his home is set by the instance) and never despawns him.
 *   - His stock creature_text group 0 (the four lords' yell) stays as it is; the instance says it.
 *   - Bots never see option 1 or arm the hard mode (rule 34): IsBotPlayer(player) gets the plain menu or nothing.
 * Lord Serpentis's stock group 0 (said by the instance at Cobrahn's DONE while Serpentis lives) stays for D7 too.
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_NARALEX_AWAKENING_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_NARALEX_AWAKENING_H

#include "Define.h"
#include "WailingCavernsRework.h"

class Creature;
class Player;
class WorldObject;

namespace WailingCavernsRework
{
    // The state now (AWAKE_IDLE without an instance).
    uint32 AwakeningStateOf(WorldObject const* any);

    // D9's writes (AwakeningSetAllowed: Waiting -> Ritual, Ritual -> Fight | Waiting, Fight -> Waiting). True when the
    // instance took it (saved at once, one INFO line "wailing-caverns-build awakening state <from>-><to> how=<why>").
    bool SetAwakeningState(WorldObject const* any, uint32 to, char const* why);

    // The two units (the DB spawns 18675 and 33973; nullptr when their grid is not loaded or off map 43).
    Creature* FindDisciple(WorldObject const* any);
    Creature* FindNaralex(WorldObject const* any);

    // The menu the Disciple shows a player now (DiscipleMenu of the state) and its options' rules.
    uint32 DiscipleMenuFor(WorldObject const* any);
    bool PlainWakeOfferedNow(WorldObject const* any);
    bool HardModeOfferedNow(WorldObject const* any);

    // The hard mode's arm from the Disciple's option 1 (after the confirm box): refused for a bot, in combat, or when
    // the instance refuses it (HardModeOffered again at the Set). True when the flag is armed now; the caller then
    // starts the ritual (the flag holds through wipes until Mutanus is DONE).
    bool ArmHardModeAt(Player* player, Creature* disciple);

    // Mutanus's pull (RB-24): D9 sends the verdict once per pull, after BossAI's engage (slot 7 IN_PROGRESS): armed
    // when the pull built D9H's package (MutanusFight.h), plain otherwise. The instance lights the loot bit at the
    // armed verdict and writes slot 9 at his kill.
    void SendMutanusVerdict(Creature* mutanus, bool armed);
    // The pull is armed (heroic, the flag, the armed verdict): the hard mode package reads this, never the flag alone.
    bool IsHardModePull(WorldObject const* any);

    // A player of this map is a bot (no session, or its socket closed; the Zul'Gurub altar rule).
    bool IsBotPlayer(Player const* player);
}

#endif

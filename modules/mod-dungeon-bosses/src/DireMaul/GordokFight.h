/*
 * mod-dungeon-bosses, Dire Maul D15: King Gordok's hooks (engine side) for the hard mode package D15H (Da Court,
 * gordok_hard_mode.cpp; handoff section 3.2 item 10, section 3.5 D15 / D15H, section 3.7). The Uldaman ArchaedasFight.h
 * shape. Written by WP-S0 as a stub, finished by WP-D15 (implemented by boss_king_gordok_rework.cpp, which also holds
 * the registry functions); after D15 reports it is the orchestrator's. D15H never edits boss_king_gordok_rework.cpp and
 * shares only this file. Pure rules, ids and numbers: GordokLogic.h (the same namespace: KingMoveId, Tier, the text
 * groups of 11501 and 14324, the circle, Tune).
 *
 *   GordokFight     what D15 offers the package, valid from his pull to the encounter's end (passed to every hook;
 *                   King Gordok's AI implements it). Find it from anywhere with DireMaulGordok::FindGordokFight(map):
 *                   nullptr between pulls.
 *   GordokHardMode  the package's per-pull object. The package registers a factory once, from its AddSC_:
 *                       DireMaulGordok::RegisterGordokHardMode(
 *                           [](DireMaulGordok::GordokFight& fight) { return std::make_unique<X>(fight); });
 *
 * Arming (section 3.7, RB-24). At his pull D15 reads DireMaulRework::IsHardModePull(instance, SECTION_NORTH) (the
 * instance's snapshot of heroic and the North flag at his IN_PROGRESS; the instance has already lit the loot bit and
 * writes slot 17 inside his DONE). True: the pull is Da Court (Tier::HardMode) and D15 asks the registered factory for
 * one object. A pull armed with no object (no package, or the factory returned nullptr) still runs D15's hard mode
 * column (below) and still counts for the loot and the kill slot: D15 logs "dire-maul-build gordok hardmode-missing".
 *
 * What D15 runs on a hard mode pull, package or not: his health 460,000 (ruling 111); Cho'Rush the judge (he walks to
 * GordokLogic.h kJudgeSpot, cannot be attacked or targeted, casts nothing, never knocked out; he yells
 * YELL_CHORUSH_COURT); no Teamwork, no set-up cast, no tag team, no Bloodlust; the King's own rotation from the pull
 * (HM2: a move every 10 s in turn, the Charge at 6 s: Charge 80%, War Stomp 90%, every gained move in its place:
 * GainMove), Mortal Strike on the tank (stock 15708, 9 to 14 s) and his melee. Everything else of Da Court (the clock
 * of rounds, the circle and its out-of-bounds burn, the knights at their posts and their moves through HenchmanMoves.h,
 * the Yank, sudden death, the round calls) is the package's.
 *
 * The King's moves (KingMove; GordokLogic.h KingMoveId; each registered by the King, every handle tracked by D15, each
 * hit times the King's damage multiplier: KingDamageMult):
 *   KING_MOVE_CHARGE         a 2 s mark (SPELL_CHARGE_MARK) on targets[0] (else a random fight player, the tank
 *                            included), then the 6 yd lane him to the mark (the marked player spared; the bots aim it
 *                            off the group), then he charges to the mark's spot. Tag 600 (617 on a hard mode pull).
 *                            Returns 2,000 ms.
 *   KING_MOVE_STOMP          the 3 s bar (not kickable), 10 yd on him; with Aftershock gained the donut follows 2 s
 *                            later. Tag 601 (623 on a hard mode pull; the donut 618). Returns 3,000 ms (5,000 with
 *                            Aftershock). Refused while he casts.
 *   KING_MOVE_TRIPLE_CHARGE  three marks and lanes 1 s apart (targets[0..2], the rest picked at random, no player
 *                            twice while there are three); he charges each in turn. Tag 617. Returns 4,000 ms.
 *   KING_MOVE_AFTERSHOCK     the 10-35 yd donut on his spot now, 2 s warning. Tag 618. Returns 2,000 ms.
 *   KING_MOVE_ROYAL_WHIRL    the 2 s bar, then four 45 degree cones 35 yd long a quarter turn apart, then three more
 *                            steps 1.5 s apart each turned 45 degrees the same way; he stands still throughout. Tag
 *                            619. Returns RoyalWhirlMs() (6,500 ms). Refused while he casts.
 *   KING_MOVE_LEAP_STOMP     he leaps to targets[0]'s spot now (else a random fight player's); 10 yd there, 2 s
 *                            warning. Tag 623. Returns 2,000 ms. Refused while a Royal Whirl roots him.
 *   KING_MOVE_STOMP_LOOK     his stomp pose and dust only (no shape): the package draws the Door's full Stomp through
 *                            Mol'dar's move. Returns 500 ms.
 * A move returns 0 when refused (not engaged, an unknown id, he is casting for the two bars, nobody to aim at). The
 * hard mode values (Charge 80%, the rest 90%) are used whenever HardMode() is true, else heroic or normal.
 *
 * Hook order:
 *   the pull          BossAI's engage (slot 14 IN_PROGRESS), the tier, his health, Cho'Rush's (or the judge's) state,
 *                     D15's encounter (the bar, the clocks), the package made, then OnEngage, then the descriptors
 *                     (D15's, then DescribeExtra), then the yells (his aggro line; the judge's line on a hard mode
 *                     pull), then the pull line ("dire-maul-build gordok pull health=460000 heroic=1 hardmode=1").
 *   every tick        D15's clocks (the rotation unless held, Mortal Strike unless switched off, and on N and H the
 *                     set-up casts, the tag teams, the knock-out), then OnUpdate, then the package's HealthThresholds
 *                     (highest first, once per pull each), then his melee unless switched off.
 *   a King's move     OnKingMove(move, fromRotation) right after it starts (KingMove's or the rotation's).
 *   the end           OnEnd(won) first in D15's cleanup (his death: won; a wipe or an evade: not), with the fight still
 *                     usable; then D15 clears its own handles, units, auras and flags (his targetable state, the
 *                     holds, the extra damage), and puts Cho'Rush back (alive and walking home on a wipe; friendly
 *                     and seated after a kill, as stock).
 *
 * Units the package summons come from Summon (despawned by D15's cleanup) and registry handles go to Track (canceled
 * with the fight). Bot shapes inside the circle take `.Within(DireMaulGordok::GordokCircleBounds())`, elsewhere in
 * the hall `.Within(DireMaulGordok::GordokFloorBounds())` (rule 14). FightPlayers is the hall (rule 39).
 *
 * The henchmen (D10-D14 contracts, ORCH-NOTES): a court owner must be hostile for its round (the package flips a
 * yielded henchman and flips him back in OnEnd), forwards SpellHit to FengusCourtSpellHit, and is never teleported home
 * by YieldedTick while out of combat. Kreeg's Sloshed (218023) on the King raises his melee by the aura and every hit
 * D15 deals by KingDamageMult (D11's request). Wings apart (ruling 12): nothing here reads East or West state.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_FIGHT_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "GordokLogic.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

class Creature;
class InstanceScript;
class Map;
class Player;
class Unit;
class WorldObject;

namespace DireMaulGordok
{
    // The bots' hard bounds of the King's hall (rule 14): the ring with the columns, with its z band.
    BossMechanics::SpotBounds GordokFloorBounds();
    // The challenge circle's bounds (HM1: 34 yd round the circle's middle, the hall's z band).
    BossMechanics::SpotBounds GordokCircleBounds();

    // D15's encounter, as the hard mode sees it (valid from his pull to the encounter's end).
    class GordokFight
    {
    public:
        virtual ~GordokFight() = default;

        virtual Creature* Boss() = 0;
        virtual InstanceScript* Instance() = 0;
        virtual bool Heroic() const = 0;
        virtual bool HardMode() const = 0;              // IsHardModePull at this pull (package made or not)
        virtual Tier FightTier() const = 0;             // Normal, Heroic or HardMode
        virtual uint64 ClockMs() const = 0;             // since his pull
        // The players of the fight: alive, in the world, not game masters, inside his hall (the ring and its z band).
        virtual std::vector<Player*> FightPlayers() = 0;

        // ---- Cho'Rush, the judge ----
        // Cho'Rush (nullptr when he is not in the world). On a hard mode pull he stands at kJudgeSpot, passive and
        // unattackable; the package may move him (he returns to his spawn at the end).
        virtual Creature* ChoRush() = 0;
        // His creature_text group (GordokLogic.h ChoRushTexts: the round calls, the out-of-bounds call); `target` for
        // $n. False when he is not in the world.
        virtual bool ChoRushSay(uint8 group, WorldObject const* target = nullptr) = 0;

        // ---- The challenge circle (HM1; section 7 #26 A) ----
        virtual Position CircleCenter() const = 0;      // (832.5, 483.0) on the floor
        virtual float CircleRadius() const = 0;         // 35 yd

        // ---- The King ----
        // One of his moves by KingMoveId (above); returns its running time in ms (0: refused).
        virtual uint32 KingMove(uint32 move, std::vector<ObjectGuid> const& targets = {}) = 0;
        // HM3-HM5: a gained move joins his rotation for the rest of the pull (Triple Charge replaces the Charge,
        // Aftershock follows each Stomp, Royal Whirl joins the turn). He yells YELL_KING_LEARN unless `quiet`. False:
        // not a gainable move, or already gained.
        virtual bool GainMove(uint32 move, bool quiet = false) = 0;
        virtual bool Gained(uint32 move) const = 0;
        // Holds his rotation (true) until released (false): no new Charge, Stomp or Whirl of his own; a move already
        // running finishes, except a Royal Whirl, which the hold ends at once (bar, unresolved cones and root; R-1-GK
        // M-1). A rotation move overdue at the release waits 2 s. D15 releases it at the end.
        virtual void HoldKing(bool hold) = 0;
        virtual bool KingHeld() const = 0;
        // Mortal Strike on the tank (ruling 108: during the rounds only in round 3). On from the pull; D15 resets it.
        virtual void SetMortalStrike(bool on) = 0;
        // His melee swing (on from the pull). Off: he keeps his victim and facing but does not swing.
        virtual void SetMelee(bool on) = 0;
        // Ruling 110: false makes him not selectable and not attackable (players' damage on him is dropped; his own
        // moves, melee and threat list go on). D15 makes him targetable again at the end.
        virtual void SetKingTargetable(bool targetable) = 0;
        virtual bool KingTargetable() const = 0;
        // HM16 (sudden death): extra percent damage on every hit of his (the anger aura's value and KingDamageMult).
        // Replaces the last value; 0 removes it. Held at the anger ceiling (Tune::kAngerCeilingPct).
        virtual void SetExtraDamagePct(float pct) = 0;
        // His multiplier for a hit the package deals in his name (the Yank): the anger times Kreeg's Sloshed stacks.
        virtual float KingDamageMult() const = 0;

        // ---- Plumbing ----
        // A unit for the fight (manual despawn unless `despawnMs`), despawned by D15's cleanup; never zoned into
        // combat. nullptr: refused.
        virtual Creature* Summon(uint32 entry, Position const& at, uint32 despawnMs = 0) = 0;
        // A registry handle canceled with the fight.
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        // Describe the boss again (DescribeExtra included).
        virtual void RefreshDescriptors() = 0;
        // `pct` of the reference row (the tank row on the tank) with Gordok as the owner (rule 2), without his
        // multiplier (times KingDamageMult() for a hit of his).
        virtual uint32 RefFlatOn(Unit const* target, float pct) = 0;
        // His creature_text group (GordokLogic.h KingTexts); `target` for $n.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "dire-maul-build gordok <mechanic> <detail> hp=<pct> t=<s>".
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // The package's object for one pull. Every hook has a do-nothing default.
    class GordokHardMode
    {
    public:
        virtual ~GordokHardMode() = default;

        virtual void OnEngage(GordokFight& /*fight*/) { }
        virtual void OnUpdate(GordokFight& /*fight*/, uint32 /*diff*/) { }
        // His health crossed `pct` downward (each threshold named here, once per pull, highest first).
        virtual std::vector<float> HealthThresholds() const { return {}; }
        virtual void OnHealthPct(GordokFight& /*fight*/, float /*pct*/) { }
        // A move of his just started (KingMoveId): `fromRotation` true for his own rotation, false for KingMove.
        virtual void OnKingMove(GordokFight& /*fight*/, uint32 /*move*/, bool /*fromRotation*/) { }
        // The encounter ends: his death (won), a wipe or an evade. Undo everything here.
        virtual void OnEnd(GordokFight& /*fight*/, bool /*won*/) { }
        // Extra entries for the bots' boss data; D15's are already in `d`.
        virtual void DescribeExtra(GordokFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        // One line for `.dbtest diremaul gordok state`.
        virtual std::string Describe() const { return {}; }
    };

    using GordokHardModeFactory = std::function<std::unique_ptr<GordokHardMode>(GordokFight& fight)>;

    // D15H, from its AddSC_ function (once; a second call replaces the first; any AddSC_ order). Defined by D15.
    void RegisterGordokHardMode(GordokHardModeFactory factory);
    // D15, at an armed pull: the registered package's object (nullptr: none registered, or it opted out).
    std::unique_ptr<GordokHardMode> CreateGordokHardMode(GordokFight& fight);
    bool GordokHardModeRegistered();
    // The fight on `map` (nullptr between pulls or off map 429).
    GordokFight* FindGordokFight(Map* map);
}

#endif

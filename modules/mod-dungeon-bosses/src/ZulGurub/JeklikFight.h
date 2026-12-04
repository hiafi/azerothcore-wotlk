/*
 * mod-dungeon-bosses, Zul'Gurub D1: High Priestess Jeklik's hard mode hooks (engine side). WP-D1 owns this file (the
 * Scarlet Monastery ThalnosFight.h pattern, HANDOFF section 3.5 rule 32).
 *
 * The hard mode, The low flight (WP-D1H, heroic only; SPEC "Hard mode", JK14, rulings 31 and 34-38), fights on D1's
 * AI, boss_jeklik_rework, without editing it. Two interfaces:
 *
 *   JeklikHardMode   D1H's per-pull object. D1H registers a factory once, from AddSC_zg_jeklik_hard_mode:
 *                        ZgJeklik::RegisterJeklikHardMode([](Creature*) { return std::make_unique<X>(); });
 *                    On a pull the raid frame marks as hard mode (heroic, the offering latched: RaidBossAI::HardMode())
 *                    D1 asks the factory for one and calls its hooks; on any other pull none is made (a hard mode pull
 *                    with no factory runs the plain heroic and logs a warning).
 *   JeklikFight      what D1's AI offers the hard mode during the pull (passed to every hook).
 *
 * What D1 already does on a hard mode pull: the health per player is kHardModeHealthPerPlayer (JeklikLogic.h; the frame
 * reads it at the pull, before the factory runs); the pull line says hardmode=1; the instance keeps the loot bit and
 * the kill slot (S0, rule 32). Everything else is the heroic's until D1H changes it.
 *
 * The 100% to 30% half (SPEC "fire that stays"): FireLifeMs() answers the lasting fire's life for every new patch
 * (5 min); Burning Wake stays 15 s unless WakeLifeMs() says otherwise.
 *
 * The 30% to dead half (The low flight): OnThreshold runs once, the first tick her health is at or below
 * ThresholdPct() (30%). From there D1H calls TakeOver(): D1's cycle stops for good (no ground kit, no takeoff or
 * landing, no Dives, Shrieks or Snatches of its own, no rider pace changes); the riders keep bombing at the pace D1H
 * sets; her current mechanic in flight (a Dive, the Shriek's bar, a Snatch) finishes first (TakeOver waits for it:
 * InMechanic()).
 * Then D1H drives her with the verbs below every OnUpdate:
 *   SetBatForm(attackable)      the bat for good; attackable: selectable and hittable at head height; REACT_PASSIVE
 *   ClearThreatAndFreeze()      "no threat list and cannot be taunted" (threat cleared each beat, taunts refused)
 *   Shriek(pack)                the JK2 bar and resolve (30% / 40%, the silence, the Quiet window); `pack` summons a
 *                               bat pack (1 per 2 players)
 *   Dive(lane, shade, wake)     one Dive along `lane` (from where she is: LaneToward); the warning, the hit, the Sonic
 *                               Boom; `shade` flies the crossing lane through another player; `wake` burns both
 *   Snatch(target, rules)       JK13 with the hard mode's rules (no drop, double damage taken, the full 10 s)
 *   HoverAt(point)              she flies to a point at head height and holds there
 *   SetRiders(n), SetRiderPace  the bombing run (riders spawn from the ledge; the pace applies to every rider)
 *   SetFireLifeMs(ms)           every new Liquid Fire patch's life; 0: never burns out (ruling 35)
 *   SetMaxFirePatches(cap)      at most `cap` patches burn; the oldest goes out first (GAP-1; D1's 150 until then)
 * Hook order: OnEngage after D1's own pull (descriptor set, the fire sets registered, the intro started).
 * ThresholdPct read once at the pull. OnThreshold once. OnUpdate every AI tick in combat after D1's own tick (also
 * before TakeOver). OnBeat each second. OnDamageTaken from DamageTaken (the Snatch's double damage is D1's, through
 * SnatchRules::damageTakenPct). ConfigureDescriptor before D1 sets its descriptor (the pull, the Snatch, TakeOver,
 * RefreshDescriptor). OnEnd from D1's OnFightEnd (death, evade, reset; `died` on the death), before the frame despawns
 * the summons: undo anything D1H did to her itself; D1 then strips her flags and auras, cancels every handle passed to
 * Track and despawns every unit passed to TrackSummon.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_JEKLIK_FIGHT_H
#define MOD_DUNGEON_BOSSES_ZG_JEKLIK_FIGHT_H

#include "BossMechanics.h"
#include "Define.h"
#include "JeklikLogic.h"
#include "Position.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class Creature;
class Player;
class Unit;
class WorldObject;

namespace ZgJeklik
{
    class JeklikHardMode;

    // Where D1's cycle is.
    enum class Stage : uint8
    {
        Idle,           // out of combat
        Intro,          // flying from the ledge to the ground spot
        Ground,         // the priestess (JK7-JK11)
        Shriek,         // the takeoff bar (JK2)
        Air,            // the bombing run (JK3-JK6)
        Snatch,         // (H) holding a player low (JK13)
        Landing,        // coming down on her tank
        HardMode,       // D1H drives her (TakeOver)
    };

    char const* StageName(Stage stage);

    // JK13's rules for one Snatch.
    struct SnatchRules
    {
        uint32 maxMs = Tune::kSnatchMaxMs;
        float dropPct = Tune::kSnatchDropPct;   // of her health taken; 0: never drops (the low flight)
        float damageTakenPct = 100.f;           // 200: double damage while she feeds (the low flight)
        bool heal = true;                       // 0.5% a second to her
    };

    // D1's AI, as the hard mode sees it during one pull.
    class JeklikFight
    {
    public:
        virtual ~JeklikFight() = default;

        virtual Creature* Jeklik() = 0;
        virtual bool Heroic() const = 0;
        // The frame's held count (clamped 10-40) and its 1-per-k targets (rule 11).
        virtual uint32 Clamped() const = 0;
        virtual uint32 Targets(uint32 perK) const = 0;
        // ms since the pull, and since her first landing (the cycle's clock; 0 before it).
        virtual uint32 FightMs() const = 0;
        virtual uint32 CycleMs() const = 0;
        virtual Stage CurrentStage() const = 0;
        // Air phases started so far (the soft enrage's run).
        virtual uint32 Run() const = 0;
        // The players of the fight: alive, not game masters, in the room (rule 14), not held by a Snatch.
        virtual std::vector<Player*> FightPlayers() = 0;
        // A Dive, the Shriek's bar or a Snatch is still running.
        virtual bool InMechanic() const = 0;

        // ---- the takeover ----
        // Ends D1's cycle for good (logged with `why`). False until InMechanic() is false (call it again next tick).
        virtual bool TakeOver(char const* why) = 0;
        virtual void SetBatForm(bool attackable) = 0;
        // Each call clears her threat list and keeps her from being taunted until the fight ends.
        virtual void ClearThreatAndFreeze() = 0;
        virtual void HoverAt(Position const& point) = 0;

        // ---- the kit on demand (after TakeOver; false when refused: a mechanic is running, nobody to target) ----
        virtual bool Shriek(bool pack) = 0;
        // One Dive along `lane` (its from end: where she starts; z from the floor under it). `shade`: Hir'eek's shade
        // flies a crossing lane of the same length through another fight player. `wake`: both burn (JK12).
        virtual bool Dive(Lane const& lane, bool shade, bool wake) = 0;
        virtual bool Snatch(Player* target, SnatchRules const& rules) = 0;
        virtual bool Snatching() const = 0;

        // ---- the bombing run ----
        virtual uint32 Riders() const = 0;
        virtual void SetRiders(uint32 count) = 0;
        virtual void SetRiderPaceMs(uint32 ms) = 0;
        // Every new Liquid Fire patch's life; 0: never burns out.
        virtual void SetFireLifeMs(uint32 ms) = 0;
        // At most `cap` patches burn at once (GAP-1, ruling 2): a new one over it puts out the oldest, circle and look.
        virtual void SetMaxFirePatches(uint32 cap) = 0;
        virtual uint32 LiveFirePatches() const = 0;

        // ---- units and bookkeeping ----
        virtual void Track(BossMechanics::MechanicHandle handle) = 0;
        virtual void TrackSummon(Creature* summon) = 0;
        virtual void RefreshDescriptor() = 0;
        // Her creature_text line `group` (Texts), aimed at `target` when given.
        virtual void Say(uint8 group, WorldObject const* target = nullptr) = 0;
        // One INFO line "zg jeklik <mechanic> <detail>" in module.dungeonbosses.
        virtual void Log(char const* mechanic, std::string const& detail = {}) = 0;
        virtual void LogCycle(char const* mechanic, std::string const& detail = {}) = 0;
    };

    // D1H's hard mode for one pull. Every hook has a do-nothing default.
    class JeklikHardMode
    {
    public:
        virtual ~JeklikHardMode() = default;

        // After D1's pull.
        virtual void OnEngage(JeklikFight& /*fight*/) { }
        // The Liquid Fire life before the threshold (SPEC: 5 min; `normalMs` is the heroic's 45 s).
        virtual uint32 FireLifeMs(JeklikFight const& /*fight*/, uint32 normalMs) const { return normalMs; }
        virtual uint32 WakeLifeMs(JeklikFight const& /*fight*/, uint32 normalMs) const { return normalMs; }
        // Read once at the pull (SPEC: 30%).
        virtual float ThresholdPct(JeklikFight const& /*fight*/) const { return 30.f; }
        // Once, the first tick her health is at or below ThresholdPct.
        virtual void OnThreshold(JeklikFight& /*fight*/) { }
        // Every AI tick in combat, after D1's own.
        virtual void OnUpdate(JeklikFight& /*fight*/, uint32 /*diff*/) { }
        virtual void OnBeat(JeklikFight& /*fight*/) { }
        virtual void OnDamageTaken(JeklikFight& /*fight*/, Unit* /*attacker*/, uint32& /*damage*/) { }
        // A Snatch ended (`why`: dropped, time, dead, end).
        virtual void OnSnatchEnd(JeklikFight& /*fight*/, char const* /*why*/) { }
        // A Dive's strike landed (after the hit and the wake).
        virtual void OnDiveStruck(JeklikFight& /*fight*/, Lane const& /*lane*/) { }
        // Her MovementInform (D1 ignores the point ids >= kHardModePointBase).
        virtual void OnMovementInform(JeklikFight& /*fight*/, uint32 /*type*/, uint32 /*id*/) { }
        virtual void ConfigureDescriptor(JeklikFight& /*fight*/, BossMechanics::Descriptor& /*d*/) { }
        virtual void OnEnd(JeklikFight& /*fight*/, bool /*died*/) { }
    };

    // Movement point ids at and above this are D1H's.
    uint32 constexpr kHardModePointBase = 100;

    using JeklikHardModeFactory = std::function<std::unique_ptr<JeklikHardMode>(Creature* boss)>;

    // D1H, from its AddSC_ function (once; a second call replaces the first).
    void RegisterJeklikHardMode(JeklikHardModeFactory factory);
    // D1: the branch exists (a factory is registered).
    bool HasJeklikHardMode();
    // D1, at a hard mode pull: nullptr when nothing is registered.
    std::unique_ptr<JeklikHardMode> CreateJeklikHardMode(Creature* boss);
}

#endif

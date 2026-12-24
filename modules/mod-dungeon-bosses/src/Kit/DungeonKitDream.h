/*
 * mod-dungeon-bosses, the shared dungeon kit (Wailing Caverns WP-KT-WC, handoff sections 3.11 and 3.5 rules 77-79; F14
 * to F17, F21, F35; s10 #8 A, #9 A, #12 A, #25 A, #30 a to c): the Shared Dream, a second world (a phase) a player
 * enters by choice through a portal and leaves by a job, a timer or any end of the fight. The pure rules are
 * DungeonKitDreamLogic.h; the Wailing Caverns wiring (ids, places, limits, the Fragment's instance fields) is
 * src/WailingCaverns/FangLordDream.h.
 *
 * Nothing in this repository phased a player before (FACTS-FRAMEWORK 5.2). The shapes it generalizes: the kit's
 * TurnedSet (a set of players under an aura with a 250 ms poll and a release on every end path, ReleaseAll's sweep) and
 * ObjectJobs (humans use an object, bots hold a Soak). The phase itself is the core's SPELL_AURA_PHASE (261): the
 * player's phase becomes the OR of its phase auras, a pet follows its owner (Unit::SetPhaseMask moves controlled
 * units), heals and attacks never cross (SpellInfo::CheckTarget, CanSeeOrDetect), death drops the aura with the others.
 *
 *   DreamWorld     the dream of one boss: Enter (the Dreaming aura, phase 2 only, plus the look's screen effect
 *                  overlay), Wake (clean or not), WakeAll, ReleaseAll (every end path: evade, reset, the owner's death,
 *                  the fight's end; a sweep of every dream aura on the map), the 250 ms poll (timer, death, logout or
 *                  map change, a lost aura), IsDreaming, the dreamers' guid set, SummonDream / SummonDreamObject
 *                  (phase 2 or 3), and the hold: HoldsEvade / Holding (rule 77, s10 #9 A: the owner never evades
 *                  while a living group member dreams; it holds and keeps its dream-side beats)
 *   DreamPortal    the portal as an ObjectJobs config: an instant use by humans, places counted (0: no limit), open
 *                  10 s (0: until closed), humans alone for 3 s, then bots by role order (ranged DPS first, never the
 *                  tank or the group's only awake healer), closeOnDone false until the places are spent; onClosed
 *                  hands the script the places taken (the stake)
 *   DreamJobSpec   an in-dream Use job (Pythas's rod, Mutanus's thorns): ObjectJobs eligible Dreaming, its anchor and
 *                  its Soak's markers in the dream phase
 *   ClickJobs      the creature-click job (s10 #8 A, Soothe the Beast): a human's 2 s cast on a creature through
 *                  npc_spellclick_spells; the click spell's aura on the creature is the marker; bots hold a Soak on the
 *                  creature; the first to finish takes it (onDone once)
 *   DreamCrossing  Cobrahn heroic (F35): two open doors (the portal awake, the Waking Light in the dream), no place
 *                  limit, onCross for the terror cleanse and the Shudder, the bots' crossings planned by PlanCrossings
 *   CarriedUnit    the Fragment of Nightmare (F21, rule 79, s10 #30 a): spawned in the dream at the instance's carried
 *                  health, never regenerating, reported at every wake, at its death (killed), at its lord's death
 *                  (lost) and at the fight's end (stood); bots never attack it (s10 #12 A: Describe adds an ignore)
 *   DreamFight     the bundle a dream boss holds: the world, its portal and its carried unit, with the end paths
 *                  in one call each (Evaded, Reset, OwnerDied, FightEnd), the carried unit reported at every wake and
 *                  stood down (reported, despawned) when its dream is over (the portal shut, nobody dreaming)
 *   ApplySide      rule 78: a registry shape's world (awake only, dream only, both) as eligibility plus
 *                  MechanicRef::PhaseMask (BM-W1, F18)
 *   SideOf, IsPresent, CountSides   Sunken Temple KT-ST (rule 146, WC LESSONS 7.1): "side" and "present" defined
 *                  once (the pure rules in DungeonKitDreamLogic.h); every two-world count reads these, never the phase
 *   HitBothWorlds  Sunken Temple KT-ST F49, promoted from Wailing Caverns (Cobrahn's Shudder, Anacondra's Volley; WC
 *                  re-exports it as WailingCavernsRework::HitBothWorlds): a registry hit on exact players in either
 *                  world (a RunOut from the owner, NoTelegraph, warn 0, its resolve caster in both phases)
 *
 * The dreamers' phase-1 stand-ins (waking by touch, F50) are DungeonKitDreamWake.h.
 *
 * Load: DungeonKit::AddSC_dungeon_kit_dream() once (the login, logout, map change and death sweeps and the carried
 * unit's AI kCarriedUnitScript). The objects (portals, doors, rods) are any clickable GO whose ScriptName is a
 * JobObjectAI (Wailing Caverns: go_wc_dwell_object). Every lambda captures guids, the owner or the owning AI only; a
 * DreamFight, DreamPortal, ClickJobs or DreamCrossing lives in the boss AI and is never copied while open.
 *
 *     DungeonKit::DreamFight _dream;          // the boss AI's member
 *     void JustEngagedWith(Unit*) override { _dream.Arm(me, WailingCavernsRework::LordDreamFight(me, LORD_PYTHAS)); }
 *     void EnterEvadeMode(EvadeReason why) override
 *     {
 *         if (_dream.HoldsEvade(me, why))
 *             return;                         // a living group member dreams: hold (rule 77, s10 #9 A)
 *         _dream.Evaded(me);                  // portal shut, Fragment stood down, every dreamer woken
 *         BossAI::EnterEvadeMode(why);
 *     }
 *     void Reset() override { _dream.Reset(me); BossAI::Reset(); }       // before _Reset: the Fragment reports
 *     void JustDied(Unit* killer) override { _dream.OwnerDied(me); BossAI::JustDied(killer); }
 *     void SummonedCreatureDies(Creature* s, Unit* k) override { _dream.OnSummonDied(me, s); ... }
 *     void UpdateAI(uint32 diff) override
 *     {
 *         bool const fighting = UpdateVictim();
 *         if (!fighting && !_dream.Holding(me))
 *             return;
 *         _dream.Update(me, diff);
 *         ...                                 // dream-side beats run while holding; melee only when fighting
 *     }
 */

#ifndef MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_DREAM_H
#define MOD_DUNGEON_BOSSES_KIT_DUNGEON_KIT_DREAM_H

#include "BossMechanics.h"
#include "CreatureAI.h"
#include "Define.h"
#include "DungeonKitDreamLogic.h"
#include "DungeonKitObjectJobs.h"
#include "DungeonKitSoaks.h"
#include "Duration.h"
#include "Object.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <functional>
#include <map>
#include <optional>
#include <vector>

class Creature;
class GameObject;
class Player;
class Unit;

namespace DungeonKit
{
    // The carried unit's AI AddSC_dungeon_kit_dream registers (creature_template ScriptName of the Fragment): passive,
    // no regeneration, an evade only stops combat (no refill, no walk home).
    inline constexpr char kCarriedUnitScript[] = "npc_dungeon_kit_carried_unit";

    // ----------------------------------------------------------------------------------------------------------------
    // The process-wide dream auras (the sweeps at login, logout, map change and death read them)
    // ----------------------------------------------------------------------------------------------------------------

    // Registers a dream's phase aura and its overlay looks (DreamWorld::Arm does it). Up to 8 phase auras and 16
    // overlays process-wide; the same id again is a no-op. False when a table is full (logged).
    bool RegisterDreamAuras(uint32 dreamingAura, std::vector<uint32> const& overlays);
    // The unit (a player, or a pet or guardian through its owner) carries a registered Dreaming aura.
    bool IsDreaming(Unit const* unit);
    // Removes every registered dream aura (Dreaming and every overlay) from `player`. True when one was removed;
    // `why` names the sweep in the log line.
    bool StripDream(Player* player, char const* why);
    // The sweeps (a PlayerScript: OnPlayerLogin, OnPlayerBeforeLogout, OnPlayerMapChanged, OnPlayerJustDied) and the
    // carried unit's AI (kCarriedUnitScript). Idempotent; call once from an AddSC_ at load.
    void AddSC_dungeon_kit_dream();

    // ----------------------------------------------------------------------------------------------------------------
    // Shapes per world (rule 78)
    // ----------------------------------------------------------------------------------------------------------------

    // `base` with the world's aura rule: Dream adds auraSpell = the Dreaming aura, minStacks 1 (unless base already
    // names another stack aura: the phase filter then does the work); Awake adds it to excludeAuras; Both leaves it.
    BossMechanics::Eligibility SideEligibility(DreamSide side, uint32 dreamingAura,
        BossMechanics::Eligibility base = {});
    // Sets the shape's eligibility (SideEligibility of `base`) and its marker phase (MechanicRef::PhaseMask, BM-W1:
    // awake 1, dream `dreamPhase`, both 1 | dreamPhase). Call it in the registering statement, in place of Eligible.
    void ApplySide(BossMechanics::MechanicRef& ref, DreamSide side, uint32 dreamingAura,
        uint32 dreamPhase = kDreamPhase, BossMechanics::Eligibility base = {});

    // ----------------------------------------------------------------------------------------------------------------
    // "Side" and "present" (Sunken Temple KT-ST, rule 146; pure rules SideOf / Present / SideTakes / HealCrosses /
    // NobodyAwake in DungeonKitDreamLogic.h)
    // ----------------------------------------------------------------------------------------------------------------

    // The unit's world: Dream while it (or, for a pet or guardian, its owner) carries a registered Dreaming aura.
    DreamSide SideOf(Unit const* unit);
    // Present in `owner`'s fight on either side: a player in the world on the owner's map, alive, no GM (a dreamer is
    // present). Null either way: false.
    bool IsPresent(Creature const* owner, Player const* player);
    // The present players on the owner's map by side (withinYd > 0: only those within it of the owner, 2D).
    SideCount CountSides(Creature const* owner, float withinYd = 0.f);

    // ----------------------------------------------------------------------------------------------------------------
    // F49: a hit in both worlds (Sunken Temple KT-ST; from Wailing Caverns Cobrahn and Anacondra)
    // ----------------------------------------------------------------------------------------------------------------

    struct BothWorldsHitSpec
    {
        float pct = 0.f;                    // % of the reference non-tank row
        float tankPct = -1.f;               // < 0: the tank takes `pct` of the tank row (WC's TankDamage(pct))
        uint8 school = 0;
        uint32 spellId = 0;                 // the dungeon's copy of the resolve spell
        uint32 tag = 0;
        uint32 dreamingAura = 0;            // the world's Dreaming aura (Both adds no aura rule; kept for ApplySide)
        uint32 dreamPhase = kDreamPhase;
        bool weakened = false;              // WC's hits are unavoidable (no Weakened)
    };

    // Hits exactly the present players of `targets` (either world: IsPresent) now: a RunOut measured from the owner
    // with the reach of BothWorldsReach (the farthest target plus 10 yd, 2D and in height), NoTelegraph, warn 0,
    // carriers = the players found, and ApplySide(Both) so its hidden resolve caster sees the dreamers too (BM-W1
    // phase mask 1 | dreamPhase). Returns the mechanic (invalid: no present target, no owner).
    BossMechanics::MechanicHandle HitBothWorlds(Unit* owner, GuidSet const& targets, BothWorldsHitSpec const& spec);
    // The Wailing Caverns form: Damage(pct).TankDamage(pct), no Weakened.
    BossMechanics::MechanicHandle HitBothWorlds(Unit* owner, GuidSet const& targets, float pct, uint32 spellId,
        uint8 school, uint32 tag, uint32 dreamingAura, uint32 dreamPhase = kDreamPhase);

    // ----------------------------------------------------------------------------------------------------------------
    // DreamWorld
    // ----------------------------------------------------------------------------------------------------------------

    struct DreamSpec
    {
        uint32 aura = 0;                    // Dreaming: SPELL_AURA_PHASE (misc = phaseMask) and the ghost look; the
                                            // rule 78 eligibility aura. The player casts it on itself, triggered.
        uint32 overlay = 0;                 // the screen effect overlay applied with it (s10 #25 A: the instance's
                                            // look variant; 0: none)
        std::vector<uint32> overlays;       // every overlay variant (the sweeps remove all; SetOverlay picks among)
        uint32 phaseMask = kDreamPhase;     // the dream's phase (Dreaming's misc value; SummonDream's default)
        Milliseconds limit{ 0 };            // one dream's time limit (0: none); Enter may override it per dreamer
        uint32 wakeLook = 0;                // a clean wake's look (Job, Door): the player casts it on itself, triggered
        uint32 enterLook = 0;               // optional look at the entry
        // Capture guids or the owning AI only. onWake runs after the aura is gone; `player` is null when the dreamer
        // left the map (logout, map change), `guid` is always set.
        std::function<void(Player* player)> onEnter;
        std::function<void(Player* player, ObjectGuid guid, DreamWake why)> onWake;
        char const* dungeon = "kit";        // LogMechanic: "<dungeon> <boss> dream-enter|dream-wake|dream-hold ..."
        char const* boss = "dream";
    };

    class DreamWorld
    {
    public:
        static uint32 constexpr kPollMs = 250;

        // The spec for this fight (at the pull, or before the first Enter): registers the auras with the sweeps.
        void Arm(Creature* owner, DreamSpec spec);
        bool Armed() const { return _spec.aura != 0; }
        DreamSpec const& Spec() const { return _spec; }

        // Puts `player` in the dream: Dreaming (phase 2 only) and the overlay. `limit` overrides the spec's (nullopt:
        // the spec's; 0: none). Logged either way.
        DreamEnter Enter(Creature* owner, Player* player, std::optional<Milliseconds> limit = std::nullopt);
        // Wakes one dreamer now (the auras removed, the clean look for Job / Door, onWake). False when they were not
        // dreaming (nothing done).
        bool Wake(Creature* owner, Player* player, DreamWake why = DreamWake::Job);
        // Wakes every dreamer of this world (Cobrahn's merge: WakeAll). The set is empty after.
        void WakeAll(Creature* owner, DreamWake why = DreamWake::WakeAll);
        // Every end path (evade, reset, the owner's death, the fight's end): WakeAll, then a sweep of every dream aura
        // on the map (a dreamer this set lost, a reload mid-fight). Safe to call twice; the spec stays armed.
        void ReleaseAll(Creature* owner, DreamWake why);
        // The poll: the timer, death, a logout or map change, a lost aura; an overlay left without Dreaming is swept.
        void Update(Creature* owner, uint32 diff);

        // The s10 #25 A look switch: the overlay for later entries and, swapped live, on every current dreamer.
        void SetOverlay(Creature* owner, uint32 overlay);

        bool IsDreaming(Unit const* unit) const;         // in this world's set
        std::size_t Count() const { return _dreamers.size(); }
        GuidSet Dreamers() const;
        uint32 LeftMs(ObjectGuid player) const;          // kNoDreamLimit: no limit or not dreaming
        // Living players on the owner's map carrying the Dreaming aura (this set or not).
        uint32 LivingDreamers(Creature const* owner) const;

        // The hold (rule 77, s10 #9 A). Call first in EnterEvadeMode: true = do not evade (logged once per hold).
        bool HoldsEvade(Creature* owner, CreatureAI::EvadeReason why);
        // The owner is engaged and alive, has no victim and a living group member dreams: its script keeps running
        // its timers (the dream-side beats) although UpdateVictim returned false.
        bool Holding(Creature const* owner) const;

        // A unit in the dream: summoned by `owner`, then put in `mask` (0: the spec's phase; 3: both worlds).
        Creature* SummonDream(Creature* owner, uint32 entry, Position const& at, uint32 mask = 0,
            TempSummonType type = TEMPSUMMON_MANUAL_DESPAWN, uint32 despawnMs = 0) const;
        // An object in the dream, `lifeSec` seconds (the caller despawns it earlier when done).
        GameObject* SummonDreamObject(Creature* owner, uint32 entry, Position const& at, uint32 mask = 0,
            uint32 lifeSec = 3600) const;

    private:
        struct Dreamer
        {
            uint64 enteredMs = 0;
            uint32 limitMs = 0;
        };

        void Remove(Player* player);
        void Erase(ObjectGuid guid);
        void Woke(Creature* owner, Player* player, ObjectGuid guid, DreamWake why);

        DreamSpec _spec;
        std::map<ObjectGuid, Dreamer> _dreamers;
        uint32 _pollMs = 0;
        bool _holdLogged = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // DreamPortal (rule 77, s10 #8 A)
    // ----------------------------------------------------------------------------------------------------------------

    struct DreamPortalSpec
    {
        uint32 places = 1;                      // kNoPlaceLimit (0): no limit
        Milliseconds open{ 10000 };             // closes after this (0: only Close closes it)
        Milliseconds humansFirst{ 3000 };       // the bots are named this long after the open
        // Humans: an instant use on themselves at the portal (JobObjectAI); its own aura is the marker.
        uint32 useSpell = 0;
        uint32 doneAura = 0;
        float useRangeYd = 8.f;
        // Bots: a held Soak on an invisible anchor at the portal (0: humans only).
        uint32 anchorEntry = 0;
        float radius = 3.f;
        Milliseconds dwell{ 0 };                // on touch: the portal is an instant use
        bool bots = true;                       // false: no bot ever takes a place
        // The bots' Soak is MustMeet (BM): with no clean way in, a named bot still goes in by the least time in the
        // hazards, instead of holding a clean spot outside (Wailing Caverns CLEAR1, Anacondra's patches). Opt-in.
        bool mustMeet = false;
        PortalRules rules;
        bool draw = true;
        std::optional<BossMechanics::Color> color;
        uint32 tag = 0;
        std::optional<Milliseconds> dreamLimit; // per-entry limit (nullopt: the world's)
        // Capture guids or the owning AI only.
        std::function<void(Player* dreamer)> onEnter;           // after the entry (the job's setup)
        std::function<void(uint32 taken)> onClosed;             // once: the time ran out, the places were spent, or
                                                                // Close; never on Clear (the reset paths)
        char const* dungeon = "kit";
        char const* boss = "dream";
        char const* name = "dream-portal";
    };

    class DreamPortal
    {
    public:
        // Opens the portal on a placed `portal` (a clickable GO whose ScriptName is a JobObjectAI: Wailing Caverns'
        // go_wc_dwell_object). False: refused (one already open, no object). The GO is not despawned on close.
        bool Open(Creature* owner, GameObject* portal, DreamPortalSpec spec);
        // Summons `goEntry` at `at` (the owner's phase), opens it, and despawns it on close or Clear.
        GameObject* OpenAt(Creature* owner, uint32 goEntry, Position const& at, DreamPortalSpec spec);
        void Update(Creature* owner, DreamWorld& world, uint32 diff);
        void Close(Creature* owner, char const* why = "script");
        // The reset paths: closed without onClosed.
        void Clear(Creature* owner);

        bool IsOpen() const { return _jobId != 0; }
        uint32 Taken() const { return _taken; }
        uint32 PlacesLeft() const;
        ObjectGuid Portal() const { return _portal; }
        uint32 MsOpen() const { return _msOpen; }

    private:
        std::vector<ObjectGuid> BotOrder(Creature* owner) const;
        void Shut(Creature* owner, char const* why, bool notify);

        ObjectJobs _jobs;
        DreamPortalSpec _spec;
        uint32 _jobId = 0;
        ObjectGuid _portal;
        bool _summoned = false;
        bool _named = false;
        uint32 _msOpen = 0;
        uint32 _taken = 0;
        std::vector<ObjectGuid> _pending;       // takers caught in the job's onDone, entered after its Update
    };

    // ----------------------------------------------------------------------------------------------------------------
    // In-dream Use jobs (F17: Pythas's rod, Mutanus's thorns)
    // ----------------------------------------------------------------------------------------------------------------

    // `spec` made a dream job: the bots' Soak eligible Dreaming (auraSpell, minStacks 1), its anchor and markers in
    // the dream phase. Place the object itself with DreamWorld::SummonDreamObject (phase 2).
    ObjectJobSpec DreamJobSpec(ObjectJobSpec spec, uint32 dreamingAura, uint32 dreamPhase = kDreamPhase);

    // ----------------------------------------------------------------------------------------------------------------
    // ClickJobs: a job at a creature (s10 #8 A, Soothe the Beast)
    // ----------------------------------------------------------------------------------------------------------------

    struct ClickJobSpec
    {
        // Humans: npc_spellclick_spells (the creature's entry, this spell, cast_flags 1: the clicker casts at the
        // creature, user_type 0) makes the clicker cast it, not triggered (the bar shows; moving breaks it). Its aura
        // on the creature (caster = the player) is the marker, unless `doneAura` names another.
        uint32 clickSpell = 0;
        uint32 doneAura = 0;
        float useRangeYd = 10.f;            // a completion counts within this of the creature (2D)
        uint32 yieldBackMs = 1000;          // the bots' Soak returns this long after the last human cast stopped
        bool setClickFlag = true;           // Open sets UNIT_NPC_FLAG_SPELLCLICK on the creature, Close clears it
        // Bots: a held Soak on the creature itself.
        bool bots = true;
        float radius = 3.f;
        Milliseconds dwell{ 2000 };
        BossMechanics::Eligibility who;
        uint32 excludeAura = 0;
        std::function<std::vector<ObjectGuid>(Creature* owner)> botCarriers;   // unset: every bot on the map
        uint32 phaseMask = 0;               // its Soak's markers (a dream twin: the dream phase; 0: the owner's)
        // Molten Core KT-MC: more options for the bots' Soak (a job inside a hazard: MustMeet). Capture guids only.
        std::function<void(BossMechanics::MechanicRef&)> configureSoak;
        bool draw = true;
        std::optional<BossMechanics::Color> color;
        uint32 tag = 0;
        bool closeOnDone = true;
        // Capture guids or the owning AI only. Called once per completion, after the job closed.
        std::function<void(Player* taker, Creature* target)> onDone;
        char const* dungeon = "kit";
        char const* boss = "click";
        char const* name = "click-job";
    };

    class ClickJobs
    {
    public:
        static uint32 constexpr kPollMs = 250;

        // Opens a job on `target`. Returns its id (0: refused: no owner or target, a dead one, a job already on it).
        uint32 Open(Creature* owner, Creature* target, ClickJobSpec spec);
        // The bots' held Soak on the creature (while no human casts at it).
        bool NameForBots(Creature* owner, uint32 id);
        void UnnameForBots(Creature* owner, uint32 id);
        void Close(Creature* owner, uint32 id);
        void Update(Creature* owner, uint32 diff);
        void Clear(Creature* owner);

        bool IsOpen(uint32 id) const;
        uint32 JobOn(ObjectGuid target) const;
        std::vector<uint32> Ids() const;
        std::size_t Count() const { return _jobs.size(); }

    private:
        struct Job
        {
            uint32 id = 0;
            ObjectGuid target;
            ClickJobSpec spec;
            bool named = false;
            uint32 soak = 0;
            GuidSet carriers;
            uint32 sinceHumanMs = 0;
        };

        Job* Find(uint32 id);
        Job const* Find(uint32 id) const;
        void SyncSoak(Creature* owner, Job& job, bool humanCasting);
        void DropSoak(Creature* owner, Job& job);
        void Shut(Creature* owner, Job& job, Creature* target);
        void Finish(Creature* owner, uint32 id, Player* taker, char const* how);

        std::vector<Job> _jobs;
        DwellSoaks _soaks;
        uint32 _nextId = 1;
        uint32 _pollMs = 0;
        std::vector<std::pair<uint32, ObjectGuid>> _botDone;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // DreamCrossing (F35, Cobrahn heroic)
    // ----------------------------------------------------------------------------------------------------------------

    struct CrossingSpec
    {
        uint32 portalUseSpell = 0;          // the awake door's instant use (its aura the marker)
        uint32 lightUseSpell = 0;           // the dream door's (the Waking Light)
        float useRangeYd = 8.f;
        uint32 anchorEntry = 0;             // the bots' Soak anchors (0: humans only)
        float radius = 3.f;
        Milliseconds dwell{ 0 };
        CrossingRules rules;
        // The stacks of the terror of the world `player` is in (Waking Nightmare awake, Deep Terrors dreaming).
        std::function<uint32(Player* player)> stacksOf;
        // After a crossing (the cleanse, the Shudder): `intoDream` true through the portal, false through the light.
        std::function<void(Player* player, bool intoDream)> onCross;
        bool draw = true;
        std::optional<BossMechanics::Color> color;
        uint32 tag = 0;
        char const* dungeon = "kit";
        char const* boss = "crossing";
    };

    class DreamCrossing
    {
    public:
        // Opens both doors (the portal awake, the light in the dream: both placed by the caller, the light with
        // DreamWorld::SummonDreamObject) and names the bots at once; `world` gives the Dreaming aura and the dream
        // phase for the light's job. False: refused (already open, an object missing, the world not armed).
        bool Open(Creature* owner, DreamWorld const& world, GameObject* portal, GameObject* light, CrossingSpec spec);
        void Update(Creature* owner, DreamWorld& world, uint32 diff);
        void Clear(Creature* owner);

        bool IsOpen() const { return _portalJob != 0; }
        uint32 MsSinceCross(ObjectGuid player) const;
        // The bots the last poll's plan sent through a door.
        std::vector<ObjectGuid> const& Planned() const { return _plan; }

    private:
        void Plan(Creature* owner);
        void Crossed(Creature* owner, DreamWorld& world, Player* player, bool intoDream);

        ObjectJobs _jobs;
        CrossingSpec _spec;
        uint32 _portalJob = 0;
        uint32 _lightJob = 0;
        uint32 _clockMs = 0;
        uint32 _planMs = 0;
        std::map<ObjectGuid, uint32> _lastCross;     // clock ms of the last crossing
        std::vector<ObjectGuid> _plan;
        std::vector<std::pair<ObjectGuid, bool>> _pending;     // (player, into the dream)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // CarriedUnit (F21, rule 79: the Fragment of Nightmare)
    // ----------------------------------------------------------------------------------------------------------------

    struct CarriedUnitSpec
    {
        uint32 entry = 0;                   // its template: ScriptName kCarriedUnitScript, faction 7 (no bot pulls it)
        uint32 phaseMask = kDreamPhase;
        // The instance's carried health (read at Spawn; 0: none left) and the report (ReportFragment). Capture guids
        // or the owning AI only.
        std::function<uint32()> carried;
        std::function<void(uint32 health, CarriedEnd end)> report;
        char const* dungeon = "kit";
        char const* boss = "carried";
        char const* name = "carried";
    };

    class CarriedUnit
    {
    public:
        static uint32 constexpr kPollMs = 250;

        // The spec for this fight (at the pull: Describe reads its entry).
        void Arm(CarriedUnitSpec spec);
        bool Armed() const { return _spec.entry != 0; }
        // Summons it at `at` in the spec's phase with the carried health (passive, no regeneration). Null: refused
        // (not armed, it is up already, no carried health left, the summon failed). The caller checks
        // ShouldSpawnCarried (heroic, not killed, not lost).
        Creature* Spawn(Creature* owner, Position const& at);
        // The poll: health never comes back (CarriedClamp); its death reports Killed.
        void Update(Creature* owner, uint32 diff);
        // Its health now, to the instance (call at every wake and at the portal's close). Nothing when it is not up.
        void Report(Creature* owner);
        // Its lord died first: reported Lost, despawned.
        void Lose(Creature* owner);
        // The fight ended without a kill (a wipe, an evade, a reset): reported, despawned. Call BEFORE the boss's
        // summon list despawns it (before _Reset / summons.DespawnAll).
        void Stand(Creature* owner);
        // From the owner's SummonedCreatureDies: true when it was this unit (reported Killed).
        bool OnSummonDied(Creature* owner, Creature* summon);

        bool IsUp() const { return !_guid.IsEmpty(); }
        ObjectGuid Guid() const { return _guid; }
        uint32 Health() const { return _health; }
        // s10 #12 A: the bots never attack it (an IgnoreEntry for its entry). Call inside Describe or EditDescriptor.
        void Describe(BossMechanics::Descriptor& d) const;

    private:
        void End(Creature* owner, CarriedEnd end, bool despawn);

        CarriedUnitSpec _spec;
        ObjectGuid _guid;
        uint32 _health = 0;
        uint32 _pollMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // DreamFight: a dream boss's bundle
    // ----------------------------------------------------------------------------------------------------------------

    struct DreamFightSpec
    {
        DreamSpec dream;                    // its onWake still runs (after the carried unit's report)
        DreamPortalSpec portal;             // every opening's template (OpenPortal may override places, window, limit)
        uint32 portalEntry = 0;             // the portal GO summoned at each opening
        CarriedUnitSpec carried;            // entry 0: none
        // The carried unit's rules (capture the owner or guids only): due now (heroic, not killed, not lost, the
        // lord not done), and where it stands for a portal at `arrival`.
        std::function<bool()> carriedDue;
        std::function<Position(Position const& arrival)> carriedSpot;
    };

    class DreamFight
    {
    public:
        // At the pull: arms the world and the carried unit (the onWake wrap reports the carried unit at every wake).
        void Arm(Creature* owner, DreamFightSpec spec);
        bool Armed() const { return _world.Armed(); }

        // Opens a portal at `at` (summoned, despawned on close) and, when due, stands the carried unit up at its
        // spot for this dream. Null: refused (one open, the summon failed).
        GameObject* OpenPortal(Creature* owner, Position const& at, std::optional<uint32> places = std::nullopt,
            std::optional<Milliseconds> open = std::nullopt, std::optional<Milliseconds> dreamLimit = std::nullopt);
        // The carried unit for a dream with no portal of this bundle (Cobrahn heroic's crossing): stood up at its spot
        // for `arrival`, kept the whole fight (reported at every wake, never stood down by the dream's end).
        Creature* SpawnCarried(Creature* owner, Position const& arrival, bool wholeFight);

        // The world, the portal and the carried unit; a dream that is over (the portal shut, nobody dreaming) stands
        // its carried unit down (reported, despawned).
        void Update(Creature* owner, uint32 diff);

        bool HoldsEvade(Creature* owner, CreatureAI::EvadeReason why) { return _world.HoldsEvade(owner, why); }
        bool Holding(Creature const* owner) const { return _world.Holding(owner); }

        // The end paths (rule 77): the portal shut without its onClosed, the carried unit stood down (Evaded, Reset,
        // FightEnd: reported and despawned) or lost (OwnerDied: despawned), every dreamer woken and the map swept.
        void Evaded(Creature* owner);
        void Reset(Creature* owner);
        void OwnerDied(Creature* owner);
        void FightEnd(Creature* owner, DreamWake why = DreamWake::FightEnd);
        // From SummonedCreatureDies: true when it was the carried unit (reported killed).
        bool OnSummonDied(Creature* owner, Creature* summon) { return _carried.OnSummonDied(owner, summon); }
        // s10 #12 A: the bots never attack the carried unit.
        void Describe(BossMechanics::Descriptor& d) const { _carried.Describe(d); }

        DreamWorld& World() { return _world; }
        DreamWorld const& World() const { return _world; }
        DreamPortal& Portal() { return _portal; }
        CarriedUnit& Carried() { return _carried; }

    private:
        void Close(Creature* owner, DreamWake why, bool lost);

        DreamFightSpec _spec;
        DreamWorld _world;
        DreamPortal _portal;
        CarriedUnit _carried;
        bool _carriedWholeFight = false;
    };
}

#endif

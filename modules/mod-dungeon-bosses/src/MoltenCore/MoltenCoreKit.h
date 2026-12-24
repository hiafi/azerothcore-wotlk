/*
 * mod-dungeon-bosses, Molten Core: the shared encounter kit (WP KT-MC; HANDOFF 3.11). One helper a pattern, so no boss
 * file copies one. The pure rules are MoltenCoreKitLogic.h, the ids MoltenCoreKitIds.h, the brands Brands.h, the trash
 * frame Trash.h; the general pieces it stands on are src/Kit/ (LiveChain, StraightFlights, LinkPull, RaidBossAI::Win).
 *
 *   McRaidBossAI      the base of the ten bosses: NoAssist every tick, the carried brands, the embers at the kill
 *   LavaPools         pools of fire in ONE ZoneSet: under a mark, dropped, lit in a chain, removed
 *   LivingBombs       a bomb on a player: everyone else within the radius, the carrier's own hit, what it leaves
 *   FixatedRunner     a unit that hunts one player (Kit Chaser) and whom that player's bots run from (BM Flee)
 *   FireswornMarch    the marching Firesworn: touch, channel and burst; or killed, kneel and a smaller burst
 *   Standards         the flame spear: the hit, the burning standard, Inspire, the pull, the throw into a target
 *   HealingCurse      stacks on players that Fire burns off and a curse removal takes three of
 *   HoldAtOne         a unit kept at 1 health until the script lets it die or go on
 *   FarthestCharge    a mark on the farthest player, then a charge down that line
 *   AddTaken          damage taken stacks on a boss
 *   ChainLook         the look of a LiveChain: two stalkers and a channel, cold (thin iron) or burning
 *
 * Every helper is a member of the owning AI (or of the pack owner's), is told `Update(me, diff)` from UpdateFight and
 * `Clear(me)` from OnFightEnd, and is never copied or moved. `owner` is always the unit that owns the BM encounter: the
 * boss, or a trash pack's stalker (McTrashAI::ShapeOwner()). Callbacks capture guids or the owning AI only. Every
 * percent is of the reference row (non-tank; the tank's row on the tank), read by BM at the hit.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_KIT_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_KIT_H

#include "BossMechanics.h"
#include "Define.h"
#include "DungeonKit.h"
#include "DungeonKitChase.h"
#include "DungeonKitDream.h"
#include "DungeonKitFields.h"
#include "DungeonKitLanes.h"
#include "DungeonKitRaid.h"
#include "Duration.h"
#include "MoltenCoreKitIds.h"
#include "MoltenCoreKitLogic.h"
#include "MoltenCoreShared.h"
#include "ObjectGuid.h"
#include "Position.h"
#include <array>
#include <limits>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

class Creature;
class Player;
class Unit;

namespace MoltenCoreKit
{
    using namespace MoltenCoreRework;

    class BrandDirector;

    // Alive, in the world, no game master.
    bool CountsAsPlayer(Player const* player);
    // The living players on `on`'s map within `yd` of it (2D), no game masters.
    std::vector<Player*> LivingPlayers(WorldObject const* on, float yd);
    // `at` on dry floor (section 7.7 i): 2 yd from any lava, slid to the nearest such floor within 12 yd. Unchanged
    // when nothing dry is near.
    Position DrySpot(Unit const* on, Position const& at);

    // ----------------------------------------------------------------------------------------------------------------
    // McRaidBossAI
    // ----------------------------------------------------------------------------------------------------------------

    // The base of every boss with a slot. It does by itself: SetAssistanceTimer(0) every tick, the brand director from
    // the pull (after OnPull, so BeginEncounter and Describe have run) to the fight's end, and the embers at the kill
    // or at Win(), before the slot turns DONE. A boss file calls none of these.
    //
    //     struct boss_garr_rework : public MoltenCoreKit::McRaidBossAI
    //     {
    //         explicit boss_garr_rework(Creature* c) : McRaidBossAI(c, SLOT_GARR) { }
    //         bool BrandBusy(uint32 brand) const override { return _calledNearHim; }
    //         std::vector<uint32> MarkAuras() const override { return { SPELL_MY_MARK }; }
    //         std::vector<Creature*> FightEnemies() override { ... }          // him and his adds
    //         ... the hooks of RaidBossAI (Kit/DungeonKitRaid.h) ...
    //     };
    class McRaidBossAI : public DungeonKit::RaidBossAI
    {
    public:
        McRaidBossAI(Creature* creature, uint32 slot);
        ~McRaidBossAI() override;

        uint32 Slot() const { return _slot; }
        BrandDirector& Brands() { return *_brands; }
        BrandDirector const& Brands() const { return *_brands; }

    protected:
        // The fight has no room for `brand` now (BrandsLogic.h's tables: `return InWindows(kBusyGeddon, FightMs());`).
        // It waits 5 s at most.
        virtual bool BrandBusy(uint32 /*brand*/) const { return false; }
        // The enemies of the fight: who a standard Inspires, whom a pulled spear may hit, whose victims are tanks.
        // The default: him and his living summons in combat.
        virtual std::vector<Creature*> FightEnemies();
        // Auras of this fight's own marks: a brand skips their carriers while anyone else is left.
        virtual std::vector<uint32> MarkAuras() const { return {}; }
        // A player no pick may take now (thrown, in transit, outside; rule 6). The default: outside the slot's room.
        virtual bool OutOfPlay(Player const* player) const;

        void FrameTick(uint32 diff) override;
        void FramePulled(Unit* who) override;
        void FrameUpdate(uint32 diff) override;
        void FrameEnding(DungeonKit::Raid::FightEnd why) override;
        void FrameKilled(Unit* killer) override;

    private:
        uint32 _slot;
        std::unique_ptr<BrandDirector> _brands;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Lava pools
    // ----------------------------------------------------------------------------------------------------------------

    struct PoolSpec
    {
        float radius = 4.f;
        float pct = 25.f;                       // a tick
        uint32 tickMs = 1000;
        uint32 lifeMs = 60000;                  // 0: until removed (the whole fight)
        uint8 school = 2;                       // Fire
        uint32 burnSpell = 0;                   // a resolve copy of the boss's slice
        uint32 lookSpell = SPELL_POOL_LOOK;     // cast by a stalker on itself; 0: the ring alone
        uint32 tag = 0;
        BossMechanics::Color color = BossMechanics::Color::Orange;
        BossMechanics::Eligibility who;
        std::function<void(Unit* hit)> onHit;
        std::function<void(uint32 id, Position const& at)> onDrop;
    };

    // A blast out of a pool: the pool goes when it lands, and every pool within `chainYd` is lit in its turn.
    struct PoolBlastSpec
    {
        float radius = 10.f;
        uint32 warnMs = 2000;
        float pct = 40.f;
        uint32 spellId = 0;
        bool weakened = true;
        float chainYd = 0.f;                    // 0: no chain
        uint32 tag = 0;
    };

    class LavaPools
    {
    public:
        static constexpr uint32 kPollMs = 250;

        LavaPools() = default;
        LavaPools(LavaPools const&) = delete;
        LavaPools& operator=(LavaPools const&) = delete;

        // At the pull, after BeginEncounter. Registers nothing until the first pool.
        void Configure(PoolSpec spec) { _spec = std::move(spec); }

        // `player` carries a circle of the pool's radius for `markMs`; where they stand then, a pool lands (slid off
        // the lava). `markAura` (0: none) marks them. A carrier who died leaves none.
        BossMechanics::MechanicHandle Mark(Creature* owner, Player* player, uint32 markMs, uint32 markAura, uint32 tag);
        // A pool now. Its id (0: refused).
        uint32 Drop(Creature* owner, Position const& at);
        bool Remove(Creature* owner, uint32 id);
        // Lights pool `id`: a circle on it for `warnMs`, then the hit, and the pool is gone.
        bool Detonate(Creature* owner, uint32 id, PoolBlastSpec const& blast);

        void Update(Creature* owner, uint32 diff);
        // Everything, the marks still on their carriers included: nothing lands after it.
        void Clear(Creature* owner);

        std::vector<PoolSpot> All() const;
        std::optional<uint32> At(Position const& p) const;      // the pool `p` stands in
        std::size_t Count() const { return _pools.size(); }
        BossMechanics::MechanicHandle Set() const { return _set; }

    private:
        struct Pool
        {
            uint32 id = 0;                      // the ZoneSet's circle id
            Position at;
            uint32 leftMs = 0;                  // 0 with lifeMs 0
            bool lit = false;
            ObjectGuid look;
        };

        struct Carry
        {
            ObjectGuid carrier;
            uint32 aura = 0;
            uint32 leftMs = 0;
        };

        void Landed(Creature* owner, uint32 id, PoolBlastSpec const& blast);
        void DropLook(Creature* owner, Pool const& pool);

        PoolSpec _spec;
        std::vector<Pool> _pools;
        std::vector<Carry> _marks;
        BossMechanics::MechanicHandle _set;
        std::vector<std::pair<uint32, PoolBlastSpec>> _landed;  // blasts to run after the registry's own update
        std::vector<Position> _dropped;                         // marks that landed, dropped at the next Update
        InFlight<BossMechanics::MechanicHandle> _falling;       // marks that did not land yet
        uint32 _pollMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Living Bombs
    // ----------------------------------------------------------------------------------------------------------------

    struct BombSpec
    {
        uint32 auraSpell = 0;                   // on the carrier for the fuse
        uint32 fuseMs = 8000;
        float radius = 15.f;
        float pct = 60.f;                       // everyone else inside
        float carrierPct = 30.f;                // the carrier (0: none)
        uint32 blastSpell = 0;                  // resolve copies of the caller's slice
        uint32 selfSpell = 0;
        bool weakened = false;
        uint32 tag = 0;
        // Once, when it bursts: where, who carried it, and whom it hit (Geddon: who it jumps to). `carrier` may be
        // null when they left the map.
        std::function<void(Player* carrier, Position const& at, BossMechanics::ResolveResult const& r)> onBlast;
        std::function<void(ObjectGuid carrier)> onLost;     // the carrier died or left: no burst
    };

    class LivingBombs
    {
    public:
        LivingBombs() = default;
        LivingBombs(LivingBombs const&) = delete;
        LivingBombs& operator=(LivingBombs const&) = delete;

        // False: no player, dead, or carrying one of this set already.
        bool Arm(Creature* owner, Player* carrier, BombSpec spec);
        void Update(Creature* owner, uint32 diff);
        // Takes a bomb off without a burst (a cure).
        bool Disarm(Creature* owner, ObjectGuid carrier);
        void Clear(Creature* owner);

        bool Carries(ObjectGuid player) const;
        std::size_t Count() const { return _bombs.size(); }
        // The shortest fuse left (0: no bomb): `EndingSoon(_bombs.LeftMs())` is the brands' busy window.
        uint32 LeftMs() const;

    private:
        struct Bomb
        {
            ObjectGuid carrier;
            BombSpec spec;
            uint32 leftMs = 0;
            BossMechanics::MechanicHandle run;
        };

        std::vector<Bomb> _bombs;
        std::vector<std::pair<ObjectGuid, std::pair<Position, BossMechanics::ResolveResult>>> _burst;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The fixated runner
    // ----------------------------------------------------------------------------------------------------------------

    struct RunnerSpec
    {
        DungeonKit::ChaserSpec chase;           // speed, reach, life, retargetEvery ... (not its onArrive, onTarget
                                                // and onEnd: use the ones below)
        float fleeYd = 6.f;                     // the bots' run zone round the chaser; 0: none, its target stays put
        bool tankStays = true;                  // a tank does not run from it (Garr's kite: false)
        uint8 toward = BossMechanics::Flee::kTowardRanged;
        uint32 markAura = 0;                    // on the hunted player, moved with the target
        uint32 tag = 0;
        std::function<Unit*(Creature* chaser)> pickNext;        // the target died or left; unset: the run ends
        std::function<void(Creature* chaser, Unit* target)> onArrive;
        std::function<void(Creature* chaser, Unit* target)> onTarget;       // every target, the first too
        std::function<void(Creature* chaser, DungeonKit::ChaseEnd why)> onEnd;
    };

    // Chaser plus the Flee circle, re-registered under `owner` at every new target. A target that is no player (Garr)
    // gets no circle.
    class FixatedRunner
    {
    public:
        FixatedRunner() = default;
        FixatedRunner(FixatedRunner const&) = delete;
        FixatedRunner& operator=(FixatedRunner const&) = delete;

        bool Start(Creature* owner, Creature* chaser, Unit* target, RunnerSpec spec);
        void Update(Creature* owner, uint32 diff);
        void Stop(Creature* owner);

        bool Active() const { return _chaser.Active(); }
        ObjectGuid Body() const { return _body; }
        ObjectGuid Target() const { return _chaser.Target(); }
        DungeonKit::Chaser& Chase() { return _chaser; }

    private:
        bool Launch(Creature* chaser, Unit* target);
        void Aimed(Creature* chaser, Unit* target);
        void Unmark(Creature* owner);

        RunnerSpec _spec;
        DungeonKit::Chaser _chaser;
        ObjectGuid _owner;
        ObjectGuid _body;
        ObjectGuid _marked;
        BossMechanics::MechanicHandle _flee;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The marching Firesworn
    // ----------------------------------------------------------------------------------------------------------------

    struct MarchSpec
    {
        float speed = 2.5f;                     // yd/s
        float touchYd = 5.f;
        MarchTiming timing;                     // channel 5 s, kneel 3 s
        float radius = 15.f;
        float touchPct = 60.f;
        float killPct = 40.f;
        uint32 burstSpell = 0;                  // a resolve copy of the caller's slice
        bool weakened = false;
        bool flee = true;                       // its goal's bot runs from it; false: the caller leads the bot
        bool tankStays = false;                 // false: the goal's bot runs even when it tanks
        uint32 markAura = 0;                    // on the player it marches on
        uint32 fleeTag = 0;
        uint32 burstTag = 0;
        uint32 despawnMs = 1500;                // after the burst; 0: the caller ends it
        std::function<Unit*(Creature* unit)> pickNext;          // its goal died; unset: any living player near it
        std::function<void(Creature* unit, MarchStep step)> onStep;
        // It burst (its body still there): `killed`: the raid put it down first.
        std::function<void(Creature* unit, Position const& at, bool killed)> onBurst;
    };

    // Drives one Firesworn of any AI. The unit's AI must hand its damage over, and nothing else may move it:
    //
    //     void DamageTaken(Unit* a, uint32& damage, DamageEffectType, SpellSchoolMask) override
    //     {
    //         if (FireswornMarch* march = FireswornMarch::Of(me))
    //             march->Intercept(me, damage);
    //     }
    //
    // The burst belongs to `owner` and stands on the unit: the unit must outlive it (it is held at 1 health).
    class FireswornMarch
    {
    public:
        FireswornMarch() = default;
        FireswornMarch(FireswornMarch const&) = delete;
        FireswornMarch& operator=(FireswornMarch const&) = delete;
        ~FireswornMarch();

        bool Start(Creature* owner, Creature* unit, Unit* goal, MarchSpec spec);
        void Update(Creature* owner, uint32 diff);
        // From the unit's DamageTaken: a lethal hit while it marches makes it kneel; from then on it takes none.
        bool Intercept(Creature* unit, uint32& damage);
        // Every end path. `despawn`: the unit goes with it (the brand's own).
        void Stop(Creature* owner, bool despawn);

        bool Active() const { return _active; }
        MarchStep Step() const { return _clock.Step(); }
        ObjectGuid Body() const { return _body; }
        ObjectGuid Goal() const { return _runner.Target(); }
        // Yards left to its goal (a big number when not marching).
        float YardsLeft(Creature* owner) const;

        // The march that drives `unit` (null: none).
        static FireswornMarch* Of(Creature const* unit);

    private:
        void Enter(Creature* owner, Creature* unit);
        void Finish();

        MarchSpec _spec;
        MarchClock _clock;
        FixatedRunner _runner;
        DungeonKit::LethalGuard _guard;
        BossMechanics::MechanicHandle _burst;
        ObjectGuid _body;
        ObjectGuid _owner;
        bool _entered = false;
        bool _active = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Flame spears and standards
    // ----------------------------------------------------------------------------------------------------------------

    struct StandardSpec
    {
        // The spear: a circle on its target, then the hit; the spear stands where the target stood.
        float spearRadius = 8.f;
        uint32 spearWarnMs = 2000;
        float spearPct = 40.f;
        uint32 spearSpell = 0;                  // a resolve copy
        bool spearWeakened = true;
        uint32 spearTag = 0;
        bool plant = true;                      // false: a throw and nothing left (Majordomo's coal)
        // The standard
        uint32 entry = NPC_BRAND_STANDARD;      // a creature with an npc_spellclick_spells row for pullSpell
        uint32 lifeMs = 60000;                  // 0: until pulled
        float burnRadius = 10.f;
        float burnPct = 10.f;
        uint32 burnTickMs = 2000;
        uint32 burnWarnMs = 2000;               // its ring stands this long before the first burn
        uint32 burnSpell = 0;
        uint32 burnTag = 0;
        uint32 inspireSpell = 0;                // on every enemy within inspireYd; 0: none
        float inspireYd = 10.f;
        uint32 inspireLingerMs = 5000;          // after it left the standard
        uint32 lookSpell = SPELL_POOL_LOOK;     // the fire under it, cast by the standard on itself
        // The pull
        uint32 pullSpell = 0;                   // the click's cast; 0: it cannot be pulled
        uint32 pullMs = 2000;
        float pullPct = 30.f;
        uint32 pullHitSpell = 0;
        uint32 pullTag = 0;
        uint32 botsAfterMs = 4000;              // humans alone this long, then one bot is sent
        // The flight into the target
        uint32 flightSpell = SPELL_SPEAR_FLIGHT;
        float flightSpeed = 24.f;
        uint32 piercedSpell = 0;                // damage taken on whoever it hits (AddTaken)
        uint32 piercedMax = 0;                  // stacks (0: the spell's own)
        std::function<std::vector<Creature*>()> enemies;        // who is Inspired and may be hit; required
        std::function<Player*(Creature* standard)> pickPuller;  // the bot that pulls; unset: the default below
        std::function<Creature*(Player* puller, Creature* standard)> pickTarget;    // unset: the default below
        std::function<void(Creature* standard)> onPlant;
        // The spear reached `target` (null: nobody to fly at), `puller` may be gone.
        std::function<void(ObjectGuid puller, Creature* target)> onPierce;
        char const* key = "brands";             // the log lines' boss key
    };

    // The default puller is the nearest living damage dealer among the bots with 60% health or more. The default
    // target is the one the puller has selected when it is one of `enemies`, else the puller's victim, else the enemy
    // nearest to the standard.
    class Standards
    {
    public:
        static constexpr uint32 kPollMs = 500;

        Standards() = default;
        Standards(Standards const&) = delete;
        Standards& operator=(Standards const&) = delete;

        void Configure(StandardSpec spec) { _spec = std::move(spec); }

        // The spear falls on `target`: its circle follows them, then it hits them and everyone else in it.
        bool Throw(Creature* owner, Player* target);
        // A standard now (heroic's spears that fall back out of a target).
        Creature* Plant(Creature* owner, Position const& at);
        // The spear out of a standard's place (or anyone's hand) into `target`, with no pull.
        void FlyAt(Creature* owner, Unit* from, Creature* target, ObjectGuid puller = ObjectGuid::Empty);
        bool Remove(Creature* owner, ObjectGuid standard);

        void Update(Creature* owner, uint32 diff);
        // Everything, the spears still in the air included: nothing lands after it.
        void Clear(Creature* owner);

        std::vector<ObjectGuid> Standing() const;
        std::size_t Count() const { return _standing.size(); }
        // A standard within the burn's radius of `p`.
        bool Near(Position const& p) const;

    private:
        struct Standard
        {
            ObjectGuid unit;
            Position at;
            uint32 circle = 0;
            uint32 leftMs = 0;
            uint32 ageMs = 0;
            uint32 job = 0;
            ObjectGuid puller;                  // the bot named for it
            uint32 sentMs = 0;                  // since then
            bool named = false;
        };
        struct Flight
        {
            ObjectGuid target;
            ObjectGuid puller;
            uint32 leftMs = 0;
        };

        void Pulled(Creature* owner, Player* puller, Creature* standard);
        void Inspire(Creature* owner);
        // `last`: the one that did not get there; again only when nobody else is left.
        Player* DefaultPuller(Creature* standard, ObjectGuid last) const;
        Creature* DefaultTarget(Player* puller, Creature* standard) const;

        StandardSpec _spec;
        std::vector<Standard> _standing;
        std::vector<Flight> _flights;
        std::vector<Position> _landed;          // spears to plant at the next Update
        InFlight<BossMechanics::MechanicHandle> _falling;       // spears that did not land yet
        std::vector<std::pair<ObjectGuid, ObjectGuid>> _pulled;     // puller, standard: handled at the next Update
        GuidSet _inspired;
        BossMechanics::MechanicHandle _burn;
        DungeonKit::ClickJobs _jobs;
        uint32 _pollMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The healing curse
    // ----------------------------------------------------------------------------------------------------------------

    struct CurseSpec
    {
        uint32 spell = 0;                       // the caller's own curse, bound to kBurnableCurseScript (a curse
                                                // removal takes 3 stacks) and registered below
        uint32 cap = 5;
        uint32 perFireHit = 1;                  // stacks a Fire hit burns off
        std::function<void(Player* player, uint32 burned, uint32 left)> onBurned;
    };

    // Names `spell` to the damage hook. Once, from the WP's AddSC_ function (before any fight).
    void RegisterBurnableCurse(uint32 spell);

    // The hook (a UnitScript on every direct spell hit, map 409 only) counts Fire hits on a carrier in a queue and
    // changes nothing (rule 11); Update takes the stacks. A hit that a shield absorbs counts, an immune one does not;
    // ticks of a debuff (periodic auras) do not count, a pool's ticks do (they are hits of BM's resolve spell).
    class HealingCurse
    {
    public:
        using SkipFn = std::function<bool(Player const*)>;
        static constexpr float kWholeMap = std::numeric_limits<float>::max();

        void Configure(CurseSpec spec) { _spec = std::move(spec); }
        // `stacks` more on `player`, to the cap. The new count.
        uint32 Add(Creature* owner, Player* player, uint32 stacks) const;
        // On every living player of the map, or of the fight only: within `yd` of the owner and not `skip`.
        void AddAll(Creature* owner, uint32 stacks, float yd = kWholeMap, SkipFn const& skip = {}) const;
        void Update(Creature* owner, uint32 diff);
        // Off everyone, and the queue emptied.
        void Clear(Creature* owner);
        // The living players with a stack, of the map or of the fight only.
        uint32 Carriers(Creature const* owner, float yd = kWholeMap, SkipFn const& skip = {}) const;
        CurseSpec& Spec() { return _spec; }

    private:
        CurseSpec _spec;
        uint32 _pollMs = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Small ones
    // ----------------------------------------------------------------------------------------------------------------

    // Damage taken stacks on a boss: `spell` is the caller's stacking MOD_DAMAGE_PERCENT_TAKEN aura. The new count,
    // logged as "mc <key> taken ...". `delta` below 0 takes some off.
    uint32 AddTaken(Creature* boss, uint32 spell, int32 delta, char const* key, uint32 max = 0);

    // The look of a chain between two units: two stalkers keep to them and the first channels on the second, so neither
    // unit's own casts are touched. Cold (SPELL_CHAIN_LOOK_COLD) while the chain burns nobody, burning
    // (SPELL_CHAIN_LOOK) while it does. The chain's rules are DungeonKit::LiveChain; tell the look after its Update:
    //
    //     _look.Show(me, dog, me, _chain.Lit());       // once, when the chain starts
    //     _look.Burn(me, _chain.Lit());                // every update; casts only at a change
    //     _look.Drop(me);                              // every end path
    class ChainLook
    {
    public:
        // `lifeMs`: the stalkers go by themselves after it; 0: only by Drop. False: no stalker could be summoned.
        bool Show(Creature* owner, Unit* a, Unit* b, bool burning, uint32 lifeMs = 0);
        void Burn(Creature* owner, bool burning);
        void Drop(Creature* owner);
        bool Shown() const { return bool(_ends[0]); }
        bool Burning() const { return Shown() && _burning; }

    private:
        void Cast(Creature* owner);

        std::array<ObjectGuid, 2> _ends;
        bool _burning = false;
    };

    // A unit kept at 1 health instead of dying, until the script says how it goes on:
    //
    //     void DamageTaken(Unit* a, uint32& damage, ...) override
    //     {
    //         _hold.Intercept(me, a, damage, [this] { StartLastBombs(); });    // once, at the first lethal hit
    //     }
    //     _hold.LetDie(me);          // now: the kill goes to whoever would have landed it
    //     _hold.GoOn(me, 50.f);      // he rises at 50%, and the next lethal hit is real (or `again`: held once more)
    class HoldAtOne
    {
    public:
        // From Reset / OnPull: armed, not fired.
        void Reset();
        void Disarm() { _guard.Disarm(); }
        bool Intercept(Creature* me, Unit* attacker, uint32& damage, std::function<void()> const& onZero = {});
        bool Held() const { return _guard.Fired() && _guard.Armed(); }
        void LetDie(Creature* me);
        void GoOn(Creature* me, float healthPct, bool again = false);

    private:
        DungeonKit::LethalGuard _guard;
        ObjectGuid _last;
    };

    struct FarthestChargeSpec
    {
        DungeonKit::LaneChargeSpec lane;        // strike.warn is the mark's time (3 s), strike.onHit the hits
        float minYd = 8.f;                      // nobody farther than this: no charge
        float maxYd = 60.f;
        std::function<bool(Player const*)> skip;    // thrown, in transit
        uint32 markAura = 0;
    };

    // The farthest player is marked and the lane through them drawn; after the lane's warning the charger runs it.
    class FarthestCharge
    {
    public:
        Player* Start(Creature* owner, Creature* mover, FarthestChargeSpec spec);
        // True in the step the run ends.
        bool Update(Creature* owner, Creature* mover, uint32 diff);
        void MovementInform(uint32 type, uint32 id) { _lane.MovementInform(type, id); }     // from the mover's AI
        void Stop(Creature* owner, Creature* mover);

        bool Active() const { return _active; }
        bool Running() const { return _lane.Running(); }

    private:
        void Unmark(Creature* owner);

        FarthestChargeSpec _spec;
        DungeonKit::LaneCharge _lane;
        BossMechanics::MechanicHandle _strike;
        ObjectGuid _target;
        uint32 _leftMs = 0;
        bool _active = false;
        bool _launched = false;
    };
}

// One loader line for the kit, the brands and the trash frame: the hook and the aura script of the burnable curses,
// npc_mcore_brand_firesworn (Brands.cpp), npc_mcore_pack_owner and `.dbtest mc trash` (Trash.cpp).
void AddSC_mcore_kit();

#endif

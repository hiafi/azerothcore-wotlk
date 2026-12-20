/*
 * mod-dungeon-bosses, Sunken Temple: the Defenders' kept stock kits as one shared driver (F-1a, the R-1 F-1 queue's
 * "D7H -> D8 hoist"). D8 wrote them for the six statue Defenders (defenders_sunken_temple.cpp) and D7H copied them at
 * the heroic column for the six pit Defenders (atalalarion_hard_mode.cpp); both AIs call this driver instead, so a fix
 * lands once. The numbers, ids, tags and pure rules stay D8's (DefendersLogic.h: Tune, EXTRA_*, WaveDue, MayRaise,
 * RenewPick, PctOf, Counters). Owned with SunkenTempleKit.* (F-1a; then the orchestrator).
 *
 * The kits (S:1726-1735; one owner holds the bits Defenders::ExtrasOf(statue entry) gives it):
 *   Cleave      Zul'Lor: a Weakened cone on his tank's side (the tank row on the tank), inside `bounds` (rule 12)
 *   Totem       Zolo: a passive rooted totem raising a skeleton every 5 s for 60 s (Tune::kSkeletonCeiling alive)
 *   Shield Slam Loro: on his tank while the tank casts, at most every 8 s
 *   Guardians   Hukku: the three, once, 3 s in, sent at his tank (rule 19)
 *   Shadow Bolt Hukku: a kickable 3 s bar at his tank
 *   Healing Wave Mijan: a kickable 3 s bar below half health
 *   Renew       Mijan: on the most hurt ally below 90% (himself, plus `renewAllies`: his statue's guards)
 *
 * Use (the AI keeps its own summon list: the adds reach it through JustSummoned; this driver never despawns them):
 *
 *     SunkenTempleKit::DefenderExtras _extras;
 *     // the pull (D8) or the landing (D7H), after DefenderPowers::Arm:
 *     SunkenTempleKit::DefenderExtrasHooks hooks;
 *     hooks.log = [this](std::string const& what, std::string const& detail) { Log(what.c_str(), detail); };
 *     hooks.renewAllies = [this]() { return Guards(); };          // D8 only
 *     _extras.Arm(me, Defenders::ExtrasOf(statueEntry), heroic, FloorBounds(slot), std::move(hooks));
 *     _extras.Describe(me);                                       // the kept kits' bot entries
 *     UpdateAI: ...; _powers.Update(me, diff); _extras.Update(me, diff);
 *               if (_powers.Busy(me) || _extras.Busy(me)) return; _extras.Act(me); DoMeleeAttackIfReady();
 *     OnSpellCast / OnSpellFailed: _extras.OnSpellCast(me, spell) / _extras.OnSpellFailed(me, spell);
 *     SummonedCreatureDies: _extras.OnAddDied(summon);
 *     every end path (rule 6): _extras.Stop(me); then the AI's own summons.DespawnAll().
 *     Summary: Defenders::SummaryLine(_extras.Counters()) (guardsLinked is the AI's: _extras.Counters().guardsLinked).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_KIT_DEFENDER_EXTRAS_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_KIT_DEFENDER_EXTRAS_H

#include "BossMechanics.h"
#include "DefendersLogic.h"
#include "Define.h"
#include "DungeonKitBarLatch.h"
#include "ObjectGuid.h"
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

class Creature;
class SpellInfo;

namespace SunkenTempleKit
{
    struct DefenderExtrasHooks
    {
        // Every line the kits log: `what` the event ("cleave", "skeleton-totem", "guardians", "shield-slam", "renew",
        // "healing-wave", the kicks, "skeleton", "skeleton-ceiling"), `detail` its fields. Unset: no lines. A caller
        // that prefixes its events (D7H's "hm-") does it here.
        std::function<void(std::string const& what, std::string const& detail)> log;
        // Renew's allies besides the owner (D8: his statue's living guards); checked within Tune::kRenewRangeYd.
        // Unset: the owner alone (D7H's pit).
        std::function<std::vector<Creature*>()> renewAllies;
        // The bar latch's log key (D8 "defenders", D7H its own).
        std::string barKey = Defenders::kKey;
    };

    class DefenderExtras
    {
    public:
        // At the pull or the landing: the kits held (Defenders::EXTRA_* bits), the column (heroic), the floor the
        // Cleave keeps (rule 12), the hooks. The clocks start at 0 (each kit's Tune first time). A re-Arm stops first.
        void Arm(Creature* owner, uint8 extras, bool heroic, BossMechanics::SpotBounds bounds,
            DefenderExtrasHooks hooks = {});

        // The kept kits' bot entries (kick Shadow Bolt and Healing Wave; kill the totem, skeletons and Guardians),
        // for `casterEntry` (the owner's entry).
        static void Describe(BossMechanics::Descriptor& d, uint32 casterEntry, uint8 extras);
        // The same into `owner`'s descriptor (Mechanic::EditDescriptor; nothing with no kit held).
        void Describe(Creature* owner) const;

        // Every tick while fighting, before the gate: the clock, the bars' check (rule 86) and the totems' raises.
        void Update(Creature* owner, uint32 diff);
        // The bars' check alone (a caller that checks before its UpdateVictim gate; Update checks too).
        void CheckBars(Creature* owner);
        // The gate: one of this driver's bars runs.
        bool Busy(Creature const* owner) const { return _bars.Busy(owner); }
        // After the gate: at most one kit acts (the order: Guardians, Cleave, Totem, Shield Slam, Wave, Renew, Bolt).
        void Act(Creature* owner);

        // From the AI's hooks (after the base).
        void OnSpellCast(Creature* owner, SpellInfo const* spell);
        void OnSpellFailed(Creature* owner, SpellInfo const* spell);
        // From SummonedCreatureDies: counted (addsKilled), a totem forgotten.
        void OnAddDied(Creature* summon);

        // Every end path (rule 6): the Cleave cones cancelled, the bars cancelled (alive) and reset, the totems and
        // skeletons forgotten. The adds themselves are the AI's to despawn. Safe twice.
        void Stop(Creature* owner);

        bool Armed() const { return _armed; }
        uint8 Extras() const { return _extras; }
        uint64 FightMs() const { return _fightMs; }
        std::size_t Totems() const { return _totems.size(); }
        Defenders::Counters& Counters() { return _c; }
        Defenders::Counters const& Counters() const { return _c; }

    private:
        void Log(char const* what, std::string const& detail) const;
        void UpdateTotems(Creature* owner, uint32 diff);
        void Cleave(Creature* owner);
        void Totem(Creature* owner);
        void RaiseSkeleton(Creature* owner, Creature* totem);
        bool ShieldSlam(Creature* owner);
        void SummonGuardians(Creature* owner);
        void StartBolt(Creature* owner);
        void StartWave(Creature* owner);
        void Renew(Creature* owner);
        void OnBarEnded(Creature* owner, DungeonKit::BarResult const& r);
        uint32 SkeletonsAlive(Creature* owner);

        DefenderExtrasHooks _hooks;                         // _bars logs under _hooks.barKey (kept alive here)
        BossMechanics::SpotBounds _bounds;
        DungeonKit::BarLatch _bars{ SunkenTempleRework::kLogDungeon, Defenders::kKey };    // Shadow Bolt and Wave
        std::map<ObjectGuid, uint32> _totems;               // totem -> ms since its last raise
        std::set<ObjectGuid> _skeletons;                    // raised by this driver (the ceiling counts the living)
        std::vector<BossMechanics::MechanicHandle> _handles;    // the Cleave cones
        Defenders::Counters _c;
        uint64 _fightMs = 0;
        uint64 _cleaveAt = 0;
        uint64 _totemAt = 0;
        uint64 _slamAt = 0;
        uint64 _guardiansAt = 0;
        uint64 _boltAt = 0;
        uint64 _waveAt = 0;
        uint64 _renewAt = 0;
        uint8 _extras = 0;
        bool _heroic = false;
        bool _armed = false;
        bool _ceilingLogged = false;
    };
}

#endif

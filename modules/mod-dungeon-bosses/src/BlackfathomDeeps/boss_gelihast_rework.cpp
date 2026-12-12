/*
 * mod-dungeon-bosses, Blackfathom Deeps D4: Gelihast (6243), "the tribe in the water". Build spec
 * docs/dungeons/blackfathom-deeps-rework.md "Gelihast" (S:607-774, Build spec 733-774; rulings 24, 26 to 30); handoff
 * section 3.5 D4 digest, 3.6, 3.8, 3.9 rows 5 and 6, section 7 #14 and #18, and section 10. WP-S0's shell (the slot,
 * the arena leash, the pull line, NoAssist, `.dbtest bfd gelihast info`) is kept; bound by apps/dbc-tools
 * source/npcs/blackfathom_deeps/gelihast.py. Pure rules and numbers: GelihastLogic.h (its header lists GE1 to GE5).
 *
 *   slot      SLOT_GELIHAST (2); ScriptName boss_gelihast_rework
 *   numbers   BlackfathomDeepsRework::Health::kGelihast; the adds' health and every cadence in Gelihast::Tune
 *   spells    kSpellsGelihast 221180-221239 (17 used); creatures 301934-301939 (Oracle, Muckdweller, net, Puffer
 *             Carrier, marcher, pufferfish)
 *   notes     the instance makes the Shrine of Gelihast usable at his slot's DONE (data 0); five Blindlight murlocs
 *             hidden (section 7 #18, S0's rev)
 *
 * Boss data: kill order Oracle (8), net (7), Puffer Carrier (6), Muckdwellers oldest first (5 down to 1, S0's age
 * ladder), Gelihast; kick Mending Tide (2, every 8 s; heroic every 10 s); cure Leech Poison. Rule 108: no registry
 * marker is drawn on the wading floor until V reports section 7 #14 (Tune::kDrawOnWadingFloor); the bots read every
 * shape either way. Every timer runs on the AI's own clock (ms since the pull); every firing logs one INFO line
 * "blackfathom-deeps-build gelihast <mechanic> hp=<pct> t=<s> ..."; `.dbtest bfd gelihast
 * info|state|call|net|march|spear|puffer` fires one on demand.
 * Mirrored stock code (AGENTS.md credit rule): none (the Muckdweller's Leech Poison cadence is the stock SmartAI's
 * 3-9 s, then 10-18 s, read from the live smart_scripts rows).
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitChase.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlex.h"
#include "DungeonKitFronts.h"
#include "GelihastLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace Gelihast;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    constexpr uint64 kNever = std::numeric_limits<uint64>::max();
    constexpr uint32 kStandPointId = 1;
    constexpr char kOracleLogKey[] = "gelihast-oracle";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // Rule 86: every bar uses the kit's latch. Net, spear and bolt must land (they retry); Mending Tide is the kick.
    constexpr DungeonKit::BarSpec kNetBar{ .spell = SPELL_NET_THROW, .tag = BAR_NET, .name = "net-throw",
        .kickable = false, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kSpearBar{ .spell = SPELL_SPEAR_BAR, .tag = BAR_SPEAR, .name = "hurl-spear",
        .kickable = false, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kMendingBar{ .spell = SPELL_MENDING_TIDE, .tag = BAR_MENDING, .name = "mending-tide",
        .kickable = true, .retryMs = 1000 };
    constexpr DungeonKit::BarSpec kBoltBar{ .spell = SPELL_TRIBE_BOLT, .tag = BAR_BOLT, .name = "tribe-bolt",
        .kickable = false, .retryMs = 1000 };

    // Rule 108: every shape of this fight is NoTelegraph until the wading floor's smoke answer is in.
    void FloorDraw(MechanicRef& ref)
    {
        if (!Tune::kDrawOnWadingFloor)
            ref.NoTelegraph();
    }

    bool Hittable(Player const* player, WorldObject const* ref)
    {
        return player && player->IsAlive() && player->IsInWorld() && !player->IsGameMaster()
            && player->GetMap() == ref->GetMap();
    }

    // The live players within `yd` (2D, inside a 5 yd z band) of `at`.
    GuidSet PlayersNear(WorldObject const* at, float yd)
    {
        GuidSet out;
        if (!at || !at->IsInWorld())
            return out;
        for (MapReference const& ref : at->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!Hittable(player, at))
                continue;
            if (at->GetExactDist2d(player) <= yd && std::fabs(at->GetPositionZ() - player->GetPositionZ()) <= 5.f)
                out.insert(player->GetGUID());
        }
        return out;
    }

    // Sets a script-applied aura's clock (the DT rows carry the same durations; this keeps them in step).
    void TimeAura(Aura* aura, uint32 ms)
    {
        if (!aura)
            return;
        aura->SetMaxDuration(int32(ms));
        aura->SetDuration(int32(ms));
    }
}

struct boss_gelihast_rework;

namespace
{
    boss_gelihast_rework* GelihastOf(Map* map, ObjectGuid guid);
}

// ---------------------------------------------------------------------------------------------------------------------
// Tribe Oracle (301934): wades in, stands back about 22 yd from him, casts Mending Tide (a kickable 3 s heal of 10%,
// heroic 25% on its turn) and Lightning Bolt (a 2 s must-land bar, 6.5%) at a random player between heals.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_tribe_oracle_rework : public ScriptedAI
{
    explicit npc_bfd_tribe_oracle_rework(Creature* creature) : ScriptedAI(creature), _bars(kLogDungeon, kOracleLogKey)
    {
    }

    void Reset() override
    {
        _bars.Cancel(me);
        _bars.Reset();
        me->SetCombatMovement(false);       // it stands at its spot and casts
        _clock = 0;
        _walking = false;
        _placed = false;
        _mendAt = kNever;
        _boltAt = kNever;
    }

    void JustDied(Unit* /*killer*/) override
    {
        _bars.Reset();
    }

    // From Gelihast's call: walk to `spot`, then cast. Heroic: Mending Tide only on its turn (StartMending).
    void Stand(Position const& spot, Creature* boss, bool heroic)
    {
        _boss = boss ? boss->GetGUID() : ObjectGuid::Empty;
        _heroic = heroic;
        _placed = true;
        _walking = true;
        _walkEnd = _clock + Tune::kOracleWalkMaxMs;
        me->SetCombatMovement(false);
        me->GetMotionMaster()->MovePoint(kStandPointId, spot);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type == POINT_MOTION_TYPE && id == kStandPointId && _walking)
            Arrive();
    }

    // Alive, at its spot, not casting: it may take the heroic turn.
    bool ReadyToMend() const
    {
        return me->IsAlive() && _placed && !_walking && !_bars.Busy(me);
    }

    bool StartMending()
    {
        if (!ReadyToMend())
            return false;
        return _bars.Start(me, nullptr, kMendingBar) == DungeonKit::BarStart::Started;
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        ScriptedAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
        if (auto r = _bars.Check(me))
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _clock += diff;
        if (_walking)
        {
            if (_clock < _walkEnd)
                return;
            me->StopMoving();       // it casts from where it is (a blocked path never holds it)
            Arrive();
        }
        if (!_placed || _bars.Busy(me))
            return;
        if (!_heroic && _clock >= _mendAt)
        {
            if (_bars.Start(me, nullptr, kMendingBar) == DungeonKit::BarStart::Started)
                _mendAt = _clock + Tune::kMendingEveryMs;
            else
                _mendAt = _clock + DungeonKit::BarLatch::RetryMs(kMendingBar);
            return;
        }
        if (_clock >= _boltAt)
            StartBolt();
    }

private:
    void Arrive()
    {
        _walking = false;
        me->GetMotionMaster()->MoveIdle();
        if (Unit* victim = me->GetVictim())
            me->SetFacingToObject(victim);
        _mendAt = _heroic ? kNever : _clock;            // normal: on arrival, then every 8 s
        _boltAt = _clock + Tune::kBoltFirstMs;
    }

    void StartBolt()
    {
        Player* target = RandomPlayer(me, Tune::kOracleRangeYd);
        if (!target)
        {
            _boltAt = _clock + DungeonKit::BarLatch::RetryMs(kBoltBar);
            return;
        }
        Creature* boss = me->GetMap()->GetCreature(_boss);
        int32 const bp0 = int32(DungeonKit::RefFlatOn(boss ? boss : me, target, Tune::kBoltPct));
        if (_bars.Start(me, target, kBoltBar, &bp0) == DungeonKit::BarStart::Started)
            _boltAt = _clock + Tune::kBoltEveryMs;
        else
            _boltAt = _clock + DungeonKit::BarLatch::RetryMs(kBoltBar);
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == BAR_BOLT)
        {
            if (r.retryMs)
                _boltAt = _clock + r.retryMs;
            return;
        }
        if (r.tag != BAR_MENDING)
            return;
        if (r.CountsAsKick())
        {
            ++_kicks;
            DungeonKit::LogMechanic(kLogDungeon, kKey, "mending-kicked", Acore::StringFormat("oracle={} n={}",
                me->GetGUID().GetCounter(), _kicks));
            return;
        }
        if (!r.Landed())
        {
            if (r.retryMs && !_heroic)
                _mendAt = _clock + r.retryMs;
            return;
        }
        Creature* boss = me->GetMap()->GetCreature(_boss);
        if (!boss || !boss->IsAlive())
            return;
        float const pct = Tune::kMendingPct(_heroic);
        int32 const heal = int32(float(boss->GetMaxHealth()) * pct / 100.f);
        me->CastCustomSpell(boss, SPELL_MENDING_HEAL, &heal, nullptr, nullptr, true);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "mending-tide", Acore::StringFormat("oracle={} pct={:.0f} "
            "heal={} boss-hp={:.1f}", me->GetGUID().GetCounter(), pct, heal, boss->GetHealthPct()));
    }

    DungeonKit::BarLatch _bars;
    ObjectGuid _boss;
    uint64 _clock = 0;
    uint64 _walkEnd = 0;
    uint64 _mendAt = kNever;
    uint64 _boltAt = kNever;
    uint32 _kicks = 0;
    bool _heroic = false;
    bool _walking = false;
    bool _placed = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// Tribe Muckdweller (301935): small, not elite; Leech Poison on its target (the stock cadence); Feeding Frenzy on a
// netted player (Gelihast starts and ends it: a fixated chase and +50% damage done).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_tribe_muckdweller_rework : public ScriptedAI
{
    explicit npc_bfd_tribe_muckdweller_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        EndFrenzy();
        _clock = 0;
        _leechAt = urand(Tune::kLeechFirstMinMs, Tune::kLeechFirstMaxMs);
    }

    void JustDied(Unit* /*killer*/) override
    {
        EndFrenzy();
    }

    // Turns on the netted `target` until EndFrenzy (or the chase's life: the root's 6 s and a second).
    void Frenzy(Unit* target)
    {
        if (!target || !me->IsAlive())
            return;
        if (_chase.Active() && _chase.Target() == target->GetGUID())
            return;
        if (_chase.Active())
            _chase.Stop(me);
        DungeonKit::ChaserSpec spec;
        spec.speed = 0.f;                   // its own run speed
        spec.reach = 2.f;
        spec.life = Ms(Tune::kNetRootMs + 1000);
        spec.endOnArrive = false;           // it keeps on the netted player and melees it
        spec.fixate = true;
        spec.pick.maxRange = 0.f;           // no new target when the netted one goes (Gelihast ends it)
        if (!_chase.Start(me, target, spec))
            return;
        if (!me->HasAura(SPELL_FEEDING_FRENZY))
            me->AddAura(SPELL_FEEDING_FRENZY, me);
    }

    void EndFrenzy()
    {
        if (_chase.Active())
            _chase.Stop(me);
        me->RemoveAurasDueToSpell(SPELL_FEEDING_FRENZY);
    }

    bool Frenzied() const { return _chase.Active(); }
    ObjectGuid FrenzyTarget() const { return _chase.Active() ? _chase.Target() : ObjectGuid::Empty; }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
        if (_chase.Active())
            _chase.Update(me, diff);
        else if (me->HasAura(SPELL_FEEDING_FRENZY))
            me->RemoveAurasDueToSpell(SPELL_FEEDING_FRENZY);   // the chase ran out on its own
        if (!UpdateVictim())
            return;
        _clock += diff;
        if (_clock >= _leechAt && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            if (Unit* victim = me->GetVictim())
                me->CastSpell(victim, SPELL_LEECH_POISON, false);
            _leechAt = _clock + urand(Tune::kLeechEveryMinMs, Tune::kLeechEveryMaxMs);
        }
        DoMeleeAttackIfReady();
    }

private:
    DungeonKit::Chaser _chase;
    uint64 _clock = 0;
    uint64 _leechAt = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// Gelihast's net (301936): the attackable net on a rooted player. Rooted, passive, no melee; Gelihast reads it.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_gelihast_net_rework : public ScriptedAI
{
    explicit npc_bfd_gelihast_net_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Puffer Carrier (301937, heroic): walks at a random player at 3.5 yd/s hauling a pufferfish. Arriving (or after 45 s)
// the fish bursts on the players within 8 yd; killed, it drops the fish (Gelihast runs both ends).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_puffer_carrier_rework : public ScriptedAI
{
    explicit npc_bfd_puffer_carrier_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        if (_chase.Active())
            _chase.Stop(me);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void JustDied(Unit* /*killer*/) override
    {
        if (_chase.Active())
            _chase.Stop(me);
    }

    // From Gelihast: walk at `target`; `onDone(arrived)` when it reaches it or its walk runs out; `onRetarget(new
    // target)` when its target went and the chase picked another (guids only: Gelihast re-marks it on his tick).
    bool Hunt(Unit* target, std::function<void(bool arrived)> onDone, std::function<void(ObjectGuid)> onRetarget)
    {
        _onDone = std::move(onDone);
        _onRetarget = std::move(onRetarget);
        _walkedMs = 0;
        return Walk(target, Tune::kPufferWalkMaxMs);
    }

    // From Gelihast: walk at `target` instead for what is left of the walk (R-1-B M1: the chase's own retarget may
    // pick a netted player; he turns it off them).
    bool Redirect(Unit* target)
    {
        if (!_chase.Active() || !target)
            return false;
        uint32 const left = _walkedMs < Tune::kPufferWalkMaxMs ? Tune::kPufferWalkMaxMs - uint32(_walkedMs) : 0;
        return Walk(target, std::max<uint32>(left, 1000));
    }

    ObjectGuid Target() const { return _chase.Active() ? _chase.Target() : ObjectGuid::Empty; }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
        if (_chase.Active())
        {
            _walkedMs += diff;
            _chase.Update(me, diff);
        }
    }

private:
    bool Walk(Unit* target, uint32 lifeMs)
    {
        auto const onDone = _onDone;
        auto const onRetarget = _onRetarget;
        DungeonKit::ChaserSpec spec;
        spec.speed = Tune::kPufferSpeed;
        spec.reach = Tune::kPufferReachYd;
        spec.life = Ms(lifeMs);
        spec.endOnArrive = true;
        spec.fixate = false;
        spec.pick = RandomPlayerRule();     // its target gone: another random player (the tank included)
        spec.onArrive = [onDone](Creature*, Unit*) { if (onDone) onDone(true); };
        spec.onEnd = [onDone](Creature*, DungeonKit::ChaseEnd) { if (onDone) onDone(false); };
        spec.onTarget = [onRetarget](Creature*, Unit* pick)
        {
            if (onRetarget && pick)
                onRetarget(pick->GetGUID());
        };
        return _chase.Start(me, target, spec);
    }

    DungeonKit::Chaser _chase;
    std::function<void(bool arrived)> _onDone;
    std::function<void(ObjectGuid)> _onRetarget;
    uint64 _walkedMs = 0;                   // the walk's own clock: a redirect keeps what is left of its 45 s
};

// ---------------------------------------------------------------------------------------------------------------------
// Gelihast
// ---------------------------------------------------------------------------------------------------------------------
struct boss_gelihast_rework : public BossAI
{
    enum class TestMechanic : uint8
    {
        Call,
        Net,
        March,
        Spear,
        Puffer,
    };

    explicit boss_gelihast_rework(Creature* creature)
        : BossAI(creature, SLOT_GELIHAST), _arena(ArenaFor(SLOT_GELIHAST), LeashOptions(kKey)),
          _bars(kLogDungeon, kKey), _room(ArenaFor(SLOT_GELIHAST))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _now = 0;
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_GELIHAST;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        OnBossPull(me, kKey);
        Talk(YELL_AGGRO);
        _live = true;
        _callAt = Tune::kCallFirstMs;
        _netAt = Tune::kNetFirstMs;
        _marchAt = Tune::kMarchFirstMs;
        _spearAt = _heroic ? uint64(Tune::kSpearFirstMs) : kNever;
        _mendTurnAt = _heroic ? uint64(Tune::kCallFirstMs) : kNever;
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("calls={} summoned={} nets={} "
            "net-kills={} marches={} rows={} spears={} carriers={} puffer-bursts={} carrier-kills={} fish-kills={} "
            "mend-turns={} rending-max={} killer={}", _calls, _summoned, _netsThrown, _netKills, _marches, _rows,
            _spears, _carriersCalled, _pufferBursts, _carrierKills, _fishKills, _mendTurns, _rendingMax,
            killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Summons: the tribe, the nets and the Carriers go in BossAI's list (zoned into the fight); the marchers (the
    // front director's carriers) and the fish never do.
    // ----------------------------------------------------------------------------------------------------------------
    void JustSummoned(Creature* summon) override
    {
        switch (summon->GetEntry())
        {
            case NPC_TRIBE_ORACLE:
                _oracles.Add(summon);
                BossAI::JustSummoned(summon);
                break;
            case NPC_TRIBE_MUCKDWELLER:
                _muckdwellers.Add(summon);
                BossAI::JustSummoned(summon);
                break;
            case NPC_GELIHAST_NET:
                _netUnits.Add(summon);
                BossAI::JustSummoned(summon);
                break;
            case NPC_PUFFER_CARRIER:
                _carriers.Add(summon);
                BossAI::JustSummoned(summon);
                break;
            case NPC_PUFFERFISH:
                _fish.Add(summon);
                break;
            default:
                break;
        }
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        switch (summon->GetEntry())
        {
            case NPC_TRIBE_MUCKDWELLER:
                if (_ladder.Remove(summon->GetGUID().GetRawValue()))
                    _ladderDirty = true;
                break;
            case NPC_GELIHAST_NET:
                ++_netKills;
                break;      // the next tick frees its player
            case NPC_PUFFER_CARRIER:
                CarrierKilled(summon);
                break;
            default:
                break;
        }
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        _oracles.Remove(guid);
        _muckdwellers.Remove(guid);
        _netUnits.Remove(guid);
        _carriers.Remove(guid);
        _fish.Remove(guid);
        if (_ladder.Remove(guid.GetRawValue()))
            _ladderDirty = true;
        BossAI::SummonedCreatureDespawn(summon);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    // GE5 heroic Rending Spear: every melee hit on his victim adds a stack (no cap; the aura's counter tops at 255).
    void DamageDealt(Unit* victim, uint32& damage, DamageEffectType type, SpellSchoolMask /*mask*/) override
    {
        if (!_live || !_heroic || !victim || !damage || type != DIRECT_DAMAGE || victim != me->GetVictim()
            || !victim->IsPlayer())
            return;
        uint32 const stacks = DungeonKit::AddStacks(victim, SPELL_RENDING_SPEAR, 1, me, Tune::kRendingCeiling);
        _rendingMax = std::max(_rendingMax, stacks);
        if (stacks >= Tune::kRendingCeiling && !_rendingCeilingLogged)
        {
            _rendingCeilingLogged = true;
            Log("rending-ceiling", Acore::StringFormat("{} held at {} (the aura's counter)", victim->GetName(),
                stacks));
        }
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))              // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        _now += diff;
        _fronts.Update(me, diff);

        UpdateNets();
        UpdateFrenzy();
        UpdatePuffers();
        if (_ladderDirty)
            PublishLadder();

        if (_now >= _callAt)
        {
            CallTribe("timer");
            _callAt = NextBeat(_callAt, _now, Tune::kCallEveryMs);
        }
        if (_now >= _marchAt)
        {
            March("timer");
            _marchAt = NextBeat(_marchAt, _now, Tune::kMarchEveryMs);
        }
        if (_now >= _mendTurnAt)
            MendTurn();
        if (!_bars.Busy(me))
        {
            if (_now >= _netAt)
                TryNet();
            else if (_now >= _spearAt)
                StartSpear();
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE1 Call the Tribe
    // ----------------------------------------------------------------------------------------------------------------
    void CallTribe(char const* why)
    {
        CallPlan const plan = CallComposition(_calls, _heroic);
        std::size_t const first = urand(0, uint32(kWaveEdges.size()) - 1);
        std::size_t n = 0;
        auto spots = [this, first, &n](uint32 count)
        {
            std::vector<Position> out;
            for (uint32 i = 0; i < count; ++i, ++n)
                out.push_back(FloorSpotNear(kWaveEdges[EdgeFor(first, n)]));
            return out;
        };
        std::vector<Position> const oracleSpots = spots(plan.oracles);
        std::vector<Position> const carrierSpots = spots(plan.puffers);
        std::vector<Position> const muckSpots = spots(plan.muckdwellers);
        Talk(EMOTE_CALL);

        DungeonKit::WaveSpec oracle;
        oracle.entry = NPC_TRIBE_ORACLE;
        oracle.health = Gelihast::Health::kOracle(_heroic);
        std::vector<Creature*> const oracles = DungeonKit::SummonWave(me, oracle, oracleSpots, summons);
        Vec2 const boss = DungeonKit::PlaneOf(me);
        for (Creature* add : oracles)
            if (auto* ai = dynamic_cast<npc_bfd_tribe_oracle_rework*>(add->AI()))
            {
                Vec2 const stand = OracleStandSpot(boss, DungeonKit::PlaneOf(add));
                ai->Stand(FloorSpotNear(stand), me, _heroic);      // rule 82 (R-1-B n2)
            }

        DungeonKit::WaveSpec muck;
        muck.entry = NPC_TRIBE_MUCKDWELLER;
        muck.health = Gelihast::Health::kMuckdweller(_heroic);
        std::vector<Creature*> const mucks = DungeonKit::SummonWave(me, muck, muckSpots, summons);
        for (Creature* add : mucks)
            _ladder.Add(add->GetGUID().GetRawValue(), uint32(_now));
        _ladderDirty = true;

        uint32 carriers = 0;
        for (Position const& at : carrierSpots)
            carriers += SpawnCarrier(at) ? 1 : 0;

        _summoned += uint32(oracles.size() + mucks.size()) + carriers;
        ++_calls;
        Log("call", Acore::StringFormat("why={} n={} oracles={}/{} muckdwellers={}/{} carriers={}/{} first-edge={} "
            "standing: oracles={} muckdwellers={} carriers={}", why, _calls, oracles.size(), plan.oracles,
            mucks.size(), plan.muckdwellers, carriers, plan.puffers, first, _oracles.CountAlive(me),
            _muckdwellers.CountAlive(me), _carriers.CountAlive(me)));
    }

    // A floor spot within 3 yd of a point (an edge, an Oracle's stand; rule 82: the point itself is the fallback).
    Position FloorSpotNear(Vec2 edge) const
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = edge;
        rules.minRange = 0.f;
        rules.maxRange = Tune::kEdgeJitterYd;
        rules.tries = 12;
        DungeonKit::FloorProbe probe;
        probe.z = me->GetPositionZ();
        probe.reachable = true;
        if (std::optional<Position> const spot = DungeonKit::PickFloorSpot(me, &_room, rules, probe, { edge }))
            return *spot;
        return DungeonKit::ToPosition(edge, me->GetPositionZ());
    }

    void PublishLadder()
    {
        _ladderDirty = false;
        BlackfathomDeepsShared::PublishAgeLadder(me, _ladder, _published);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE2 heroic Mending Tide: one cast every 10 s, the Oracles in turn
    // ----------------------------------------------------------------------------------------------------------------
    void MendTurn()
    {
        std::vector<MenderState> states;
        std::vector<npc_bfd_tribe_oracle_rework*> ais;
        for (Creature* oracle : _oracles.Alive(me))
            if (auto* ai = dynamic_cast<npc_bfd_tribe_oracle_rework*>(oracle->AI()))
            {
                states.push_back(MenderState{ oracle->GetGUID().GetRawValue(), ai->ReadyToMend() });
                ais.push_back(ai);
            }
        std::optional<std::size_t> const next = NextMender(states, _lastMender);
        if (!next || !ais[*next]->StartMending())
        {
            _mendTurnAt = _now + 500;       // nobody ready: the turn waits for the first ready one
            return;
        }
        _lastMender = states[*next].guid;
        _mendTurnAt = _now + Tune::kMendingTurnMs;
        ++_mendTurns;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE3 Net and Feeding Frenzy
    // ----------------------------------------------------------------------------------------------------------------
    struct NetHold
    {
        ObjectGuid player;
        ObjectGuid net;
        uint64 endAt = 0;
    };

    // The net is due: thrown now unless the March's quiet window holds it (no net in the 6 s before a call nor
    // until the March is over).
    void TryNet()
    {
        uint64 const nextEnd = _marchAt + MarchDurationMs(MarchRows(_marches, _heroic));
        uint64 at = NetThrowAt(_now, _marchAt, nextEnd);
        if (_now < _lastMarchEnd)
            at = std::max<uint64>(at, _lastMarchEnd);
        if (at > _now)
        {
            if (_netAt != at)
                Log("net-held", Acore::StringFormat("until={}s march={}s", at / 1000, _marchAt / 1000));
            _netAt = at;
            return;
        }
        StartNet("timer");
    }

    bool StartNet(char const* why)
    {
        uint32 const want = Tune::kNets(_heroic);
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, RandomPlayerRule(), want);
        if (picks.empty() || _bars.Start(me, nullptr, kNetBar) != DungeonKit::BarStart::Started)
        {
            _netAt = _now + DungeonKit::BarLatch::RetryMs(kNetBar);
            return false;
        }
        _netTargets.clear();
        std::string who;
        for (Player* player : picks)
        {
            _netTargets.push_back(player->GetGUID());
            TimeAura(me->AddAura(SPELL_NET_MARK, player), Tune::kNetThrowMs);
            who += Acore::StringFormat("{}{}", who.empty() ? "" : ",", player->GetName());
        }
        _netAt = _now + Tune::kNetEveryMs;
        Log("net-throw", Acore::StringFormat("why={} on={} want={} throw={}ms", why, who, want, Tune::kNetThrowMs));
        return true;
    }

    void LandNets()
    {
        std::vector<ObjectGuid> const targets = std::move(_netTargets);
        _netTargets.clear();
        for (ObjectGuid const& guid : targets)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (player)
                player->RemoveAurasDueToSpell(SPELL_NET_MARK);
            if (!Hittable(player, me))
                continue;
            me->CastSpell(player, SPELL_NET_LOOK, true);
            TimeAura(me->AddAura(SPELL_NET_ROOT, player), Tune::kNetRootMs);
            Creature* net = me->SummonCreature(NPC_GELIHAST_NET, player->GetPosition(), TEMPSUMMON_MANUAL_DESPAWN);
            if (net)
            {
                DungeonKit::Flex::SetHealth(net, Gelihast::Health::kNet(_heroic), true);
                Mechanic::TrackUnit(me, net);
            }
            _holds.push_back(NetHold{ player->GetGUID(), net ? net->GetGUID() : ObjectGuid::Empty,
                _now + Tune::kNetRootMs });
            ++_netsThrown;
            Log("net", Acore::StringFormat("on={} bot={} net={} health={} root={}ms", player->GetName(),
                IsBotPlayer(player) ? 1 : 0, net ? 1 : 0, net ? net->GetMaxHealth() : 0, Tune::kNetRootMs));
        }
        UpdateFrenzy();
    }

    // A net ends when it dies, after 6 s, or when its player dies or leaves: the root and the net go.
    void UpdateNets()
    {
        if (_holds.empty())
            return;
        std::vector<NetHold> kept;
        for (NetHold const& hold : _holds)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, hold.player);
            Creature* net = hold.net.IsEmpty() ? nullptr : me->GetMap()->GetCreature(hold.net);
            char const* why = nullptr;
            if (!Hittable(player, me))
                why = "player-gone";
            else if (!hold.net.IsEmpty() && (!net || !net->IsAlive()))
                why = "net-killed";
            else if (_now >= hold.endAt)
                why = "timeout";
            if (!why)
            {
                kept.push_back(hold);
                continue;
            }
            EndHold(hold, why);
        }
        _holds = std::move(kept);
    }

    void EndHold(NetHold const& hold, char const* why)
    {
        Player* player = ObjectAccessor::GetPlayer(*me, hold.player);
        if (player)
            player->RemoveAurasDueToSpell(SPELL_NET_ROOT);
        if (Creature* net = hold.net.IsEmpty() ? nullptr : me->GetMap()->GetCreature(hold.net))
            net->DespawnOrUnsummon(Ms(net->IsAlive() ? 0 : 2000));
        Log("net-end", Acore::StringFormat("on={} why={}", player ? player->GetName() : "gone", why));
    }

    // Every living Muckdweller turns on the nearest netted player while a net holds (a later call's too); a
    // Muckdweller already on a live net keeps it. No net: every frenzy ends.
    void UpdateFrenzy()
    {
        std::vector<Unit*> targets;
        std::vector<Vec2> spots;
        for (NetHold const& hold : _holds)
            if (Player* player = ObjectAccessor::GetPlayer(*me, hold.player))
                if (Hittable(player, me))
                {
                    targets.push_back(player);
                    spots.push_back(DungeonKit::PlaneOf(player));
                }
        for (Creature* muck : _muckdwellers.Alive(me))
        {
            auto* ai = dynamic_cast<npc_bfd_tribe_muckdweller_rework*>(muck->AI());
            if (!ai)
                continue;
            if (targets.empty())
            {
                if (ai->Frenzied())
                    ai->EndFrenzy();
                continue;
            }
            ObjectGuid const current = ai->FrenzyTarget();
            bool const onLiveNet = std::any_of(targets.begin(), targets.end(),
                [current](Unit const* t) { return t->GetGUID() == current; });
            if (onLiveNet)
                continue;
            if (std::optional<std::size_t> const nearest = NearestNet(DungeonKit::PlaneOf(muck), spots))
                ai->Frenzy(targets[*nearest]);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE4 March of the Murlocs
    // ----------------------------------------------------------------------------------------------------------------
    void March(char const* why)
    {
        uint32 const rows = MarchRows(_marches, _heroic);
        std::size_t const first = urand(0, uint32(kMarchWalls.size()) - 1);
        Talk(EMOTE_MARCH);
        me->HandleEmoteCommand(EMOTE_ONESHOT_ROAR);     // he raises his spear
        uint32 const cleared = _heroic ? ClearRending() : 0;
        std::string walls;
        bool const heroic = _heroic;
        for (uint32 row = 0; row < rows; ++row)
        {
            MarchWall const& wall = kMarchWalls[MarchWallFor(first, row)];
            DungeonKit::WallSequence ws;
            ws.facing = wall.facing;
            ws.travelYd = wall.travelYd;
            ws.widthYd = wall.widthYd;
            ws.bandYd = Tune::kMarchBandYd;
            ws.speed = Tune::kMarchSpeed;
            ws.walls = 1;
            ws.firstWarnMs = Tune::kMarchWarnMs + row * Tune::kMarchRowSpacingMs;
            ws.gaps.gapYd = Tune::kMarchGapYd;
            ws.gaps.spanYd = Tune::kMarchGapSpanYd;
            ws.gaps.count = Tune::kMarchGaps;
            ws.gaps.minApartYd = Tune::kMarchGapApartYd;
            ws.gaps.otherSide = false;
            ws.gaps.withinYd = -1.f;
            ws.decorate = [heroic](MechanicRef& ref, uint32)
            {
                float const pct = Tune::kMarchPct(heroic);
                ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_MARCH_HIT)
                    .Tag(heroic ? TAG_MARCH_HEROIC : TAG_MARCH);
                if (!heroic || Tune::kMarchWeakenedHeroic)
                    ref.Weakened();
                FloorDraw(ref);
            };
            ws.within = FloorBounds(SLOT_GELIHAST);
            ws.carriers.entry = NPC_MURLOC_MARCHER;
            ws.carriers.spacingYd = Tune::kMarcherSpacingYd;
            ws.carriers.maxCount = Tune::kMarcherMax;
            ws.dungeon = kLogDungeon;
            ws.boss = kKey;
            uint32 const id = _fronts.StartWalls(me, Position(wall.x, wall.y, me->GetPositionZ(), wall.facing),
                std::move(ws));
            std::string gaps;
            for (std::vector<DungeonKit::Fronts::GapPick> const& wallGaps : _fronts.AllGaps(id))
                for (DungeonKit::Fronts::GapPick const& g : wallGaps)
                    gaps += Acore::StringFormat("{}{:.1f}", gaps.empty() ? "" : "/", g.centre);
            walls += Acore::StringFormat("{}{}{}[{}]", walls.empty() ? "" : ",", wall.name, id ? "" : "(refused)",
                gaps);
            ++_rows;
        }
        ++_marches;
        _lastMarchEnd = _now + MarchDurationMs(rows);
        Log("march", Acore::StringFormat("why={} n={} rows={} walls={} pct={:.0f} weakened={} rending-cleared={} "
            "over={}s", why, _marches, rows, walls, Tune::kMarchPct(_heroic),
            (!_heroic || Tune::kMarchWeakenedHeroic) ? 1 : 0, cleared, _lastMarchEnd / 1000));
    }

    uint32 ClearRending()
    {
        uint32 cleared = 0;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource())
                if (player->HasAura(SPELL_RENDING_SPEAR))
                {
                    player->RemoveAurasDueToSpell(SPELL_RENDING_SPEAR);
                    ++cleared;
                }
        return cleared;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE5 heroic: who the spear and the Carrier pick (R-1-B M1: never a netted player while anyone else qualifies)
    // ----------------------------------------------------------------------------------------------------------------

    // The netted players: the marks of the net bar in flight and the rooted players of the live nets (raw guids).
    std::vector<uint64> NettedIds() const
    {
        std::vector<uint64> out;
        for (ObjectGuid const& guid : _netTargets)
            out.push_back(guid.GetRawValue());
        for (NetHold const& hold : _holds)
            out.push_back(hold.player.GetRawValue());
        return out;
    }

    bool IsNetted(ObjectGuid guid) const
    {
        std::vector<uint64> const netted = NettedIds();
        return std::find(netted.begin(), netted.end(), guid.GetRawValue()) != netted.end();
    }

    // GelihastLogic.h PickUnnetted: a random player who is not netted; only when everyone is, any random player.
    Player* PickUnnetted()
    {
        if (Player* pick = DungeonKit::PickPlayer(me, WithoutNetted(RandomPlayerRule(), NettedIds())))
            return pick;
        return RandomPlayer(me);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE5 heroic Hurl Spear
    // ----------------------------------------------------------------------------------------------------------------
    bool StartSpear()
    {
        Player* target = PickUnnetted();
        if (!target || _bars.Start(me, target, kSpearBar) != DungeonKit::BarStart::Started)
        {
            _spearAt = _now + DungeonKit::BarLatch::RetryMs(kSpearBar);
            return false;
        }
        // The spot is the player's when the bar starts: 2 s to step out of 4 yd. The bar and the player's 2 s mark are
        // the look (R-1-B m3: readable while rule 108 keeps the floor undrawn); the circle owns the hit and resolves on
        // its own. No Weakened (R-1-B m2: the spec's Penalty column says none).
        TimeAura(me->AddAura(SPELL_SPEAR_MARK, target), Tune::kSpearWarnMs);
        MechanicRef circle = Mechanic::Circle(me, target->GetPosition(), Tune::kSpearRadiusYd,
            Ms(Tune::kSpearWarnMs));
        circle.Damage(Tune::kSpearPct).TankDamage(Tune::kSpearPct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_SPEAR_HIT)
            .Within(FloorBounds(SLOT_GELIHAST)).Tag(TAG_SPEAR);
        if (Tune::kSpearWeakened)
            circle.Weakened();
        FloorDraw(circle);
        bool const registered = circle.IsValid();
        _spearAt = _now + Tune::kSpearEveryMs;
        ++_spears;
        Log("hurl-spear", Acore::StringFormat("on={} at=({:.1f}, {:.1f}) pct={:.0f} warn={}ms circle={}",
            target->GetName(), target->GetPositionX(), target->GetPositionY(), Tune::kSpearPct, Tune::kSpearWarnMs,
            registered ? 1 : 0));
        return true;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != BAR_NET)
            return;     // the spear's circle was registered at its start
        if (r.Landed())
        {
            LandNets();
            return;
        }
        for (ObjectGuid const& guid : _netTargets)      // not thrown: the marks go, the net retries soon
            if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                player->RemoveAurasDueToSpell(SPELL_NET_MARK);
        _netTargets.clear();
        _netAt = _now + (r.retryMs ? r.retryMs : DungeonKit::BarLatch::RetryMs(kNetBar));
        Log("net-lost", "the throw did not land; retrying");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE5 heroic Puffer Carrier
    // ----------------------------------------------------------------------------------------------------------------
    struct Puffer
    {
        ObjectGuid carrier;
        ObjectGuid fish;
        MechanicHandle circle;
        uint64 fuseAt = kNever;     // the dropped fish bursts on the Muckdwellers then
        bool done = false;          // burst (or ended): the entry goes on the next tick
    };

    Creature* SpawnCarrier(Position const& at)
    {
        DungeonKit::WaveSpec spec;
        spec.entry = NPC_PUFFER_CARRIER;
        spec.health = Gelihast::Health::kPufferCarrier;
        std::vector<Creature*> const made = DungeonKit::SummonWave(me, spec, { at }, summons);
        if (made.empty())
        {
            Log("puffer-refused", "summon refused");
            return nullptr;
        }
        Creature* carrier = made.front();
        auto* ai = dynamic_cast<npc_bfd_puffer_carrier_rework*>(carrier->AI());
        Player* target = PickUnnetted();
        Puffer puffer;
        puffer.carrier = carrier->GetGUID();
        if (Creature* fish = me->SummonCreature(NPC_PUFFERFISH, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            fish->SetReactState(REACT_PASSIVE);
            fish->GetMotionMaster()->MoveFollow(carrier, 1.f, DungeonKit::kPi);
            puffer.fish = fish->GetGUID();
        }
        // The script bursts it (arrival, the walk's end); the circle rides the Carrier so the bots keep 8 yd off it.
        MechanicRef circle = Mechanic::Circle(me, carrier, Tune::kPufferBurstYd, Ms(Tune::kPufferWalkMaxMs + 5000));
        circle.Damage(Tune::kPufferBurstPct).TankDamage(Tune::kPufferBurstPct).School(SPELL_SCHOOL_NATURE)
            .Spell(SPELL_PUFFER_BURST).Within(FloorBounds(SLOT_GELIHAST)).Tag(TAG_PUFFER);
        FloorDraw(circle);
        puffer.circle = circle.Handle();
        _puffers.push_back(puffer);
        if (target)
            me->AddAura(SPELL_PUFFER_FIXATE, target);
        Map* map = me->GetMap();
        ObjectGuid const bossGuid = me->GetGUID();
        ObjectGuid const carrierGuid = carrier->GetGUID();
        bool const hunting = ai && target && ai->Hunt(target, [map, bossGuid, carrierGuid](bool arrived)
        {
            if (boss_gelihast_rework* boss = GelihastOf(map, bossGuid))
                boss->_pufferEnds.emplace_back(carrierGuid, arrived);      // queued: the burst runs on his tick
        }, [map, bossGuid, carrierGuid](ObjectGuid pick)
        {
            if (boss_gelihast_rework* boss = GelihastOf(map, bossGuid))
                boss->_pufferRetargets.emplace_back(carrierGuid, pick);    // queued: the re-mark runs on his tick
        });
        ++_carriersCalled;
        Log("puffer", Acore::StringFormat("on={} speed={:.1f} burst={:.0f}yd pct={:.0f} fish={} hunting={}",
            target ? target->GetName() : "nobody", Tune::kPufferSpeed, Tune::kPufferBurstYd, Tune::kPufferBurstPct,
            puffer.fish.IsEmpty() ? 0 : 1, hunting ? 1 : 0));
        return carrier;
    }

    Puffer* PufferOf(ObjectGuid carrier)
    {
        for (Puffer& p : _puffers)
            if (p.carrier == carrier && !p.done)
                return &p;
        return nullptr;
    }

    void UpdatePuffers()
    {
        std::vector<std::pair<ObjectGuid, ObjectGuid>> const retargets = std::move(_pufferRetargets);
        _pufferRetargets.clear();
        for (auto const& [guid, pick] : retargets)
            Remark(guid, pick);
        std::vector<std::pair<ObjectGuid, bool>> const ends = std::move(_pufferEnds);
        _pufferEnds.clear();
        for (auto const& [guid, arrived] : ends)
            if (Puffer* p = PufferOf(guid))
                BurstOnPlayers(*p, arrived ? "arrived" : "walk-over");
        for (Puffer& p : _puffers)
            if (!p.done && _now >= p.fuseAt)
                BurstOnAdds(p);
        std::erase_if(_puffers, [](Puffer const& p) { return p.done; });
    }

    // A Carrier's chase picked `pick` after its target went (R-1-B m4, M1): a netted pick is turned to a player who
    // is not netted when there is one; the new target gets the Hunted mark, the old one loses it.
    void Remark(ObjectGuid carrierGuid, ObjectGuid pick)
    {
        Creature* carrier = me->GetMap()->GetCreature(carrierGuid);
        auto* ai = carrier && carrier->IsAlive() ? dynamic_cast<npc_bfd_puffer_carrier_rework*>(carrier->AI())
            : nullptr;
        if (!ai || !PufferOf(carrierGuid) || ai->Target() != pick)
            return;
        Player* target = ObjectAccessor::GetPlayer(*me, pick);
        bool redirected = false;
        if (target && IsNetted(target->GetGUID()))
            if (Player* other = DungeonKit::PickPlayer(me, WithoutNetted(RandomPlayerRule(), NettedIds())))
                if (ai->Redirect(other))
                {
                    target = other;
                    redirected = true;
                }
        if (target && Hittable(target, me))
            me->AddAura(SPELL_PUFFER_FIXATE, target);
        RemoveFixate();
        Log("puffer-retarget", Acore::StringFormat("on={} redirected={}", target ? target->GetName() : "gone",
            redirected ? 1 : 0));
    }

    // Arriving (or at the walk's end) the fish bursts: 60% Nature on every player within 8 yd; the pair goes.
    void BurstOnPlayers(Puffer& p, char const* why)
    {
        Creature* carrier = me->GetMap()->GetCreature(p.carrier);
        if (p.circle)
            Mechanic::Cancel(me, p.circle);
        p.circle = MechanicHandle();
        GuidSet hit;
        if (carrier && carrier->IsAlive())
        {
            hit = PlayersNear(carrier, Tune::kPufferBurstYd);
            if (!hit.empty())
            {
                DungeonKit::RegistryHitSpec spec;
                spec.pct = Tune::kPufferBurstPct;
                spec.tankPct = Tune::kPufferBurstPct;
                spec.school = SPELL_SCHOOL_NATURE;
                spec.spellId = SPELL_PUFFER_BURST;
                spec.weakened = false;
                spec.tag = TAG_PUFFER;
                DungeonKit::RegistryHit(me, hit, spec);
            }
            carrier->DespawnOrUnsummon(Ms(500));
        }
        if (Creature* fish = me->GetMap()->GetCreature(p.fish))
            fish->DespawnOrUnsummon(Ms(500));
        p.done = true;
        RemoveFixate();
        ++_pufferBursts;
        Log("puffer-burst", Acore::StringFormat("why={} hit={} pct={:.0f}", why, hit.size(), Tune::kPufferBurstPct));
    }

    // Killed: the fish drops where it is and bursts 2 s later on the Muckdwellers within 8 yd (their full health).
    void CarrierKilled(Creature* carrier)
    {
        Puffer* p = PufferOf(carrier->GetGUID());
        if (!p)
            return;
        ++_carrierKills;
        if (p->circle)
            Mechanic::Cancel(me, p->circle);
        p->circle = MechanicHandle();
        Creature* fish = me->GetMap()->GetCreature(p->fish);
        if (!fish)
        {
            p->done = true;
            RemoveFixate();
            Log("puffer-killed", "no fish");
            return;
        }
        fish->GetMotionMaster()->Clear();
        fish->StopMoving();
        fish->GetMotionMaster()->MoveIdle();
        p->fuseAt = _now + Tune::kPufferFuseMs;
        p->carrier = ObjectGuid::Empty;     // off the hunted list (RemoveFixate)
        RemoveFixate();
        Log("puffer-killed", Acore::StringFormat("fish at=({:.1f}, {:.1f}) fuse={}ms", fish->GetPositionX(),
            fish->GetPositionY(), Tune::kPufferFuseMs));
    }

    void BurstOnAdds(Puffer& p)
    {
        p.done = true;
        Creature* fish = me->GetMap()->GetCreature(p.fish);
        if (!fish)
            return;
        uint32 killed = 0;
        for (Creature* muck : _muckdwellers.Alive(me))
        {
            if (fish->GetExactDist2d(muck) > Tune::kPufferBurstYd)
                continue;
            int32 const bp0 = int32(muck->GetMaxHealth());
            fish->CastCustomSpell(muck, SPELL_PUFFER_BURST_ADDS, &bp0, nullptr, nullptr, true);
            if (muck->IsAlive())
                Unit::Kill(fish, muck);     // the spec's "kills every Muckdweller within 8 yd"
            ++killed;
        }
        _fishKills += killed;
        fish->DespawnOrUnsummon(Ms(1000));
        Log("fish-burst", Acore::StringFormat("muckdwellers={} at=({:.1f}, {:.1f})", killed, fish->GetPositionX(),
            fish->GetPositionY()));
    }

    // The fixate mark stays only on a player a live, hunting Carrier still walks at.
    void RemoveFixate()
    {
        GuidSet hunted;
        for (Creature* carrier : _carriers.Alive(me))
            if (auto* ai = dynamic_cast<npc_bfd_puffer_carrier_rework*>(carrier->AI()))
                if (PufferOf(carrier->GetGUID()) && !ai->Target().IsEmpty())
                    hunted.insert(ai->Target());
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource())
                if (!hunted.count(player->GetGUID()))
                    player->RemoveAurasDueToSpell(SPELL_PUFFER_FIXATE);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // Boss data (Build spec "Boss data"): kill the Oracles, then the nets, then the Puffer Carriers, then the
    // Muckdwellers oldest first (the age ladder, published on every change), then Gelihast; kick Mending Tide; cure
    // Leech Poison.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_TRIBE_ORACLE), int8(8), BossMechanics::Who::Dps);
        d.targets.emplace_back(uint32(NPC_GELIHAST_NET), int8(7), BossMechanics::Who::Dps);
        d.targets.emplace_back(uint32(NPC_PUFFER_CARRIER), int8(6), BossMechanics::Who::Dps);
        d.interrupts.emplace_back(uint32(NPC_TRIBE_ORACLE), uint32(SPELL_MENDING_TIDE), uint8(2),
            Ms(_heroic ? Tune::kMendingTurnMs : Tune::kMendingEveryMs));
        d.dispels.emplace_back(uint32(SPELL_LEECH_POISON), uint8(1));
        Mechanic::Describe(me, std::move(d));
        _published.clear();
    }

    // RB-1: every flag, shape, unit, latch, aura and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _live = false;
        _bars.Cancel(me);
        _bars.Reset();
        if (me->IsInWorld())
        {
            _fronts.Clear(me);
            for (Puffer const& p : _puffers)
                if (p.circle)
                    Mechanic::Cancel(me, p.circle);
            for (Creature* muck : _muckdwellers.Alive(me))
                if (auto* ai = dynamic_cast<npc_bfd_tribe_muckdweller_rework*>(muck->AI()))
                    ai->EndFrenzy();
            _netUnits.DespawnAll(me);
            _fish.DespawnAll(me);
            for (MapReference const& ref : me->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    player->RemoveAurasDueToSpell(SPELL_NET_MARK);
                    player->RemoveAurasDueToSpell(SPELL_NET_ROOT);
                    player->RemoveAurasDueToSpell(SPELL_RENDING_SPEAR);
                    player->RemoveAurasDueToSpell(SPELL_PUFFER_FIXATE);
                    player->RemoveAurasDueToSpell(SPELL_SPEAR_MARK);
                    player->RemoveAurasDueToSpell(SPELL_LEECH_POISON);
                }
        }
        _oracles.Clear();
        _muckdwellers.Clear();
        _netUnits.Clear();
        _carriers.Clear();
        _fish.Clear();
        _ladder.Clear();
        _published.clear();
        _ladderDirty = false;
        _holds.clear();
        _netTargets.clear();
        _puffers.clear();
        _pufferEnds.clear();
        _pufferRetargets.clear();
        _now = 0;
        _callAt = _netAt = _marchAt = _spearAt = _mendTurnAt = kNever;
        _lastMarchEnd = 0;
        _lastMender = 0;
        _calls = _summoned = _netsThrown = _netKills = _marches = _rows = _spears = _carriersCalled = 0;
        _pufferBursts = _carrierKills = _fishKills = _mendTurns = _rendingMax = 0;
        _rendingCeilingLogged = false;
        _arena.Reset();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest bfd gelihast` entry points
    // ----------------------------------------------------------------------------------------------------------------

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged() || !_live)
            return "Gelihast must be in combat (the fight's clock and his threat list drive every firing).";
        switch (mechanic)
        {
            case TestMechanic::Call:
                CallTribe("test");
                break;
            case TestMechanic::Net:
                if (_bars.Busy(me))
                    return "He is casting; try again in a moment.";
                if (!StartNet("test"))
                    return "No net: nobody to throw at, or the throw was refused.";
                break;
            case TestMechanic::March:
                March("test");
                break;
            case TestMechanic::Spear:
                if (_bars.Busy(me))
                    return "He is casting; try again in a moment.";
                if (!StartSpear())
                    return "No spear: nobody to throw at, or the bar was refused.";
                break;
            case TestMechanic::Puffer:
                if (!SpawnCarrier(FloorSpotNear(kWaveEdges[urand(0, uint32(kWaveEdges.size()) - 1)])))
                    return "No Puffer Carrier (the summon was refused).";
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} calls={} oracles={} muckdwellers={} ladder={} nets={} "
            "holds={} marches={} rows={} next-march={}s spears={} carriers={}/{} mend-turns={} rending-max={} bar={}",
            _now / 1000, _heroic ? 1 : 0, me->GetHealthPct(), _calls, _oracles.CountAlive(me),
            _muckdwellers.CountAlive(me), _ladder.Size(), _netsThrown, _holds.size(), _marches, _rows,
            _marchAt == kNever ? 0 : _marchAt / 1000, _spears, _carriers.CountAlive(me), _carriersCalled, _mendTurns,
            _rendingMax, _bars.Name());
    }

    // Puffer ends queued by the Carriers' chases (arrived or walked out), drained on his tick (rule 11).
    std::vector<std::pair<ObjectGuid, bool>> _pufferEnds;
    // Carrier retargets queued by their chases (the Carrier, its new pick), drained on his tick (R-1-B m4).
    std::vector<std::pair<ObjectGuid, ObjectGuid>> _pufferRetargets;

private:
    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_now), detail);
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    DungeonKit::Arena const _room;
    DungeonKit::FrontDirector _fronts;
    BlackfathomDeepsShared::SummonSet _oracles;
    BlackfathomDeepsShared::SummonSet _muckdwellers;
    BlackfathomDeepsShared::SummonSet _netUnits;
    BlackfathomDeepsShared::SummonSet _carriers;
    BlackfathomDeepsShared::SummonSet _fish;
    BlackfathomDeepsShared::AgeLadder _ladder;
    std::vector<uint64> _published;         // the ladder's last published guids
    std::vector<NetHold> _holds;
    std::vector<ObjectGuid> _netTargets;    // the marked players of the net bar in flight
    std::vector<Puffer> _puffers;
    uint64 _fightMs = 0;                    // ms since the pull, for the death line
    uint64 _now = 0;                        // ms since the pull: every timer of the fight
    uint64 _callAt = kNever;
    uint64 _netAt = kNever;
    uint64 _marchAt = kNever;               // the next March's call
    uint64 _lastMarchEnd = 0;               // the last March's last row out of the cavern
    uint64 _spearAt = kNever;
    uint64 _mendTurnAt = kNever;
    uint64 _lastMender = 0;
    uint32 _calls = 0;
    uint32 _summoned = 0;
    uint32 _netsThrown = 0;
    uint32 _netKills = 0;
    uint32 _marches = 0;
    uint32 _rows = 0;
    uint32 _spears = 0;
    uint32 _carriersCalled = 0;
    uint32 _pufferBursts = 0;
    uint32 _carrierKills = 0;
    uint32 _fishKills = 0;
    uint32 _mendTurns = 0;
    uint32 _rendingMax = 0;
    bool _heroic = false;
    bool _live = false;
    bool _ladderDirty = false;
    bool _rendingCeilingLogged = false;
};

namespace
{
    boss_gelihast_rework* GelihastOf(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_gelihast_rework*>(boss->AI());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd gelihast <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_gelihast_rework* FindGelihastAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_GELIHAST);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_gelihast_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Gelihast is not running boss_gelihast_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_gelihast_rework::TestMechanic mechanic, char const* what)
    {
        boss_gelihast_rework* ai = FindGelihastAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Gelihast: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_GELIHAST, SLOT_GELIHAST);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_gelihast_rework* ai = FindGelihastAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Gelihast: {}", ai->TestState());
        return true;
    }

    bool HandleCall(ChatHandler* handler)
    {
        return Fire(handler, boss_gelihast_rework::TestMechanic::Call, "Call the Tribe (the next call's murlocs)");
    }

    bool HandleNet(ChatHandler* handler)
    {
        return Fire(handler, boss_gelihast_rework::TestMechanic::Net, "a net throw (1.5 s, then the root and the net)");
    }

    bool HandleMarch(ChatHandler* handler)
    {
        return Fire(handler, boss_gelihast_rework::TestMechanic::March, "March of the Murlocs (3 s warning)");
    }

    bool HandleSpear(ChatHandler* handler)
    {
        return Fire(handler, boss_gelihast_rework::TestMechanic::Spear, "Hurl Spear (2 s, 4 yd on the spot)");
    }

    bool HandlePuffer(ChatHandler* handler)
    {
        return Fire(handler, boss_gelihast_rework::TestMechanic::Puffer, "a Puffer Carrier from the cavern's edge");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "call",   HandleCall,   SEC_GAMEMASTER, Console::No },
            { "net",    HandleNet,    SEC_GAMEMASTER, Console::No },
            { "march",  HandleMarch,  SEC_GAMEMASTER, Console::No },
            { "spear",  HandleSpear,  SEC_GAMEMASTER, Console::No },
            { "puffer", HandlePuffer, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_gelihast_rework()
{
    RegisterDungeonReworkCreatureAI(boss_gelihast_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_tribe_oracle_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_tribe_muckdweller_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_gelihast_net_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_puffer_carrier_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}

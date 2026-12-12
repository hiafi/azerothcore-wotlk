/*
 * mod-dungeon-bosses, Blackfathom Deeps D7: Old Serra'kis (4830), "the hunter in the dark". Build spec
 * docs/dungeons/blackfathom-deeps-rework.md "Old Serra'kis" (S:1082-1205, Build spec 1171-1205; rulings 1, 43 to 45);
 * handoff section 3.5 D7 digest, 3.6, 3.8, 3.9 row 9, section 7 #12, #15, #18, #21, #28 and section 10. WP-S0's shell
 * (the slot, the arena leash, the pull line, NoAssist, `.dbtest bfd serrakis info`) is kept; bound by apps/dbc-tools
 * source/npcs/blackfathom_deeps/old_serrakis.py. Pure rules and numbers: OldSerrakisLogic.h.
 *
 *   The floor    he fights on the Forgotten Pool floor (ruling 2 A): his combat movement is his own floor chase, the
 *                victim's spot with his z held within 3 yd of the floor under him (Mechanic::PoolFloorZ), so a tank
 *                swimming high never pulls him out of the floor bots' melee. His stock patrol (path 274020) runs out
 *                of combat only: off at the pull (the idle motion, RK Agathelos's PenPatrolOff), back once he is home
 *                (R-1-C M1).
 *   Into the Murk  first at 15 s, then every 30 s (never sooner than 5 s after the last Thrash): the boss emote, his
 *                murk aura, and he circles the group at about 30 yd (clipped to the arena) for 4 s, attackable, no
 *                melee.
 *   Thresher's Rush  then 2 rushes (heroic 3, 4, 5 and on): a 3 s bar that must land and a 40 by 6 yd lane through a
 *                random player (the tank included; heroic a bleeding one first), a column from the floor to the
 *                surface (ruling 1 A: rising never dodges, the dodge is sideways). Hit: 40% (heroic 70%) Physical,
 *                Weakened, a short knock aside; every player takes the 5% (heroic 8%) wake as he runs. Each rush starts
 *                where the last one ended.
 *   Thrash       back to the tank (at most 3 s), a 2 s bar, then 6 s of an 8 yd circle on him that spares his front
 *                60 degrees: 10% (heroic 25%) a second. He holds his spot and keeps biting the tank.
 *   Heroic       Blood in the Water: Rending Bite on the tank every 20 s and every rush hit leave Bleeding (15 s, 4% a
 *                second, not dispellable); each bleed draws two Frenzied Threshfins (5,000) that chase the bleeder and
 *                ignore threat; the boss emote at most once every 30 s.
 *   The breath   while he lives (out of combat too) every player in the pool's water box keeps the pool's water
 *                breathing aura; at his death a helper beside the dive's foot keeps it for 60 s more and throws every
 *                swimmer within 4 yd up onto the walkway by the Fathom Stone (Baron's Spat Back fling, pets along;
 *                the Stone, the take-off and the dive landing stay clear, R-1 Q6 A and RF-1 Q1 B).
 *
 * Rule 108: no marker is drawn on the pool floor until V's smoke answer (Tune::kDrawPoolMarkers false): every shape is
 * NoTelegraph, the bots read the registry all the same. Boss data: kill order Frenzied Threshfin (2), then him; no
 * interrupt, no dispel. Every timer runs on the AI's own clock (ms since the pull); every firing logs one INFO line
 * "blackfathom-deeps-build serrakis <mechanic> hp=<pct> t=<s> ..."; `.dbtest bfd serrakis info|state|murk|thrash|bite|
 * current` fires one on demand.
 * Mirrored stock code (AGENTS.md credit rule): none; the lane run is the shared kit's LaneCharge (Razorfen Kraul's
 * Agathelos precedent, this repo).
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "DungeonKitFlex.h"
#include "DungeonKitLanes.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "OldSerrakisLogic.h"
#include "Player.h"
#include "Random.h"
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
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace OldSerrakis;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
namespace Depth = BossMechanics::Depth;

namespace
{
    constexpr uint32 kChasePointId = 47101;     // the floor chase's MovePoint
    constexpr uint32 kMurkPointBase = 47110;    // murk leg n: kMurkPointBase + n

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    // Rule 86: both bars use the kit's latch. Neither is kickable (the kick table: Thresher's Rush must land).
    constexpr DungeonKit::BarSpec kRushBar{ .spell = SPELL_RUSH_BAR, .tag = BAR_RUSH, .name = "thresher-rush",
        .kickable = false, .retryMs = Tune::kRetryMs };
    constexpr DungeonKit::BarSpec kThrashBar{ .spell = SPELL_THRASH_BAR, .tag = BAR_THRASH, .name = "thrash",
        .kickable = false, .retryMs = Tune::kRetryMs };

    Depth::Volume const& Pool()
    {
        return Depth::BlackfathomDeepsForgottenPool();
    }

    // Rule 100: S0's water box over the Forgotten Pool (BM-B2's volume box, its surface and its lowest floor). The
    // walkway (-29.6), the ramp top and the Kelris hall lie above the surface, so they are never in it.
    BlackfathomDeepsShared::WaterBox PoolBox()
    {
        Depth::Volume const& v = Pool();
        return BlackfathomDeepsShared::WaterBox::Polygon({ { v.minX, v.minY }, { v.maxX, v.minY },
            { v.maxX, v.maxY }, { v.minX, v.maxY } }, kForgottenPoolSurfaceZ, v.floorMinZ);
    }

    // The floor under (x, y) (std::nullopt: none: off the floor component, or out of the pool's box).
    std::optional<float> FloorUnder(Unit const* on, float x, float y)
    {
        float const z = Mechanic::PoolFloorZ(on, x, y);
        if (z <= Depth::kNoFloor)
            return std::nullopt;
        return z;
    }

    // The pool's breath on `player` for kBreathMs more (cast by `caster`: the boss, or the current's helper).
    void KeepBreath(Unit* caster, Player* player)
    {
        if (!caster || !player)
            return;
        Aura* aura = player->GetAura(SPELL_BREATH);
        if (!aura)
            aura = caster->AddAura(SPELL_BREATH, player);
        if (aura)
        {
            aura->SetMaxDuration(int32(Tune::kBreathMs));
            aura->SetDuration(int32(Tune::kBreathMs));
        }
    }

    // One breath beat: every live player in the pool's water keeps the aura. Returns how many.
    uint32 BreathBeat(Creature* caster, BlackfathomDeepsShared::WaterBoxWatch& watch, uint32 diff)
    {
        uint32 kept = 0;
        for (BlackfathomDeepsShared::InWaterBody const& body : watch.Update(caster, diff))
        {
            Player* player = ObjectAccessor::GetPlayer(*caster, body.guid);
            if (!player || player->IsGameMaster())
                continue;
            KeepBreath(caster, player);
            ++kept;
        }
        return kept;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 301947 Frenzied Threshfin (heroic): chases its bleeder and ignores threat; another bleeder (else any player near)
// once its own is gone. Old Serra'kis sets the bleeder (SetGUID) and its body.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_frenzied_threshfin_rework : public ScriptedAI
{
    explicit npc_bfd_frenzied_threshfin_rework(Creature* creature) : ScriptedAI(creature)
    {
    }

    void SetGUID(ObjectGuid const& guid, int32 /*id*/) override
    {
        _bleeder = guid;
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
        Unit* target = Quarry();
        if (!target)
            return;
        if (me->GetVictim() != target)
            AttackStart(target);
        DoMeleeAttackIfReady();
    }

private:
    static bool Valid(Creature* me, Player* player)
    {
        return player && player->IsAlive() && !player->IsGameMaster() && player->GetMap() == me->GetMap()
            && me->IsValidAttackTarget(player);
    }

    // Its bleeder; else the nearest bleeding player; else the nearest player (it never waits on threat).
    Unit* Quarry()
    {
        Player* own = _bleeder.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _bleeder);
        if (Valid(me, own))
            return own;
        Player* bleeding = nullptr;
        Player* nearest = nullptr;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!Valid(me, player) || !me->IsWithinDist(player, 100.f))
                continue;
            if (player->HasAura(SPELL_BLEEDING) && (!bleeding || me->GetDistance(player) < me->GetDistance(bleeding)))
                bleeding = player;
            if (!nearest || me->GetDistance(player) < me->GetDistance(nearest))
                nearest = player;
        }
        Player* pick = bleeding ? bleeding : nearest;
        if (pick)
            _bleeder = pick->GetGUID();
        return pick;
    }

    ObjectGuid _bleeder;
};

// ---------------------------------------------------------------------------------------------------------------------
// 301948 the current (at his death, 60 s): the pool's breath for 60 s more, and every swimmer within 4 yd of its spot
// beside the dive's foot (off the dive line) is thrown up onto the walkway (Baron's Spat Back fling; the pets follow).
// DC event 8 stays the fallback.
// ---------------------------------------------------------------------------------------------------------------------
struct npc_bfd_serrakis_current_rework : public ScriptedAI
{
    explicit npc_bfd_serrakis_current_rework(Creature* creature) : ScriptedAI(creature), _watch(PoolBox())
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

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29: every boss add, every tick
        _clock += diff;
        _breathDiff += diff;
        if (_clock >= _breathAt)
        {
            _breathAt = _clock + Tune::kBreathEveryMs;
            if (_clock <= Tune::kAfterDeathMs)
                BreathBeat(me, _watch, _breathDiff);
            _breathDiff = 0;
        }
        if (_clock >= _currentAt)
        {
            _currentAt = _clock + Tune::kCurrentEveryMs;
            Current();
        }
    }

private:
    void Current()
    {
        std::vector<Point3> const spots(kWalkwayDrySpots.begin(), kWalkwayDrySpots.end());
        std::vector<Point3> taken;
        for (MapReference const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!player || !player->IsAlive() || player->IsGameMaster())
                continue;
            if (!InCurrent(Vec2{ player->GetPositionX(), player->GetPositionY() }, player->GetPositionZ()))
                continue;       // R-1 Q6 A, RF-1 Q1 B: the Stone, the take-off and the landing stay clear
            auto it = _flungAt.find(player->GetGUID());
            if (it != _flungAt.end() && _clock < it->second + Tune::kFlingRepeatMs)
                continue;
            std::optional<Point3> const landed = BlackfathomDeepsShared::FlingToDrySpot(player, spots, 0.f, 1000.f,
                taken, Tune::kFlingSpacingYd, Tune::kFlingSpeedXY, Tune::kFlingSpeedZ);
            _flungAt[player->GetGUID()] = _clock;
            me->CastSpell(me, SPELL_CURRENT_LOOK, true);
            LogFiring(me, kKey, "current-fling", _clock, Acore::StringFormat("on={} bot={} landed={} "
                "at=({:.1f}, {:.1f}, {:.1f})", player->GetName(), IsBotPlayer(player) ? 1 : 0, landed ? 1 : 0,
                landed ? landed->x : 0.f, landed ? landed->y : 0.f, landed ? landed->z : 0.f));
        }
    }

    BlackfathomDeepsShared::WaterBoxWatch _watch;
    std::unordered_map<ObjectGuid, uint32> _flungAt;
    uint32 _clock = 0;
    uint32 _breathAt = 0;
    uint32 _breathDiff = 0;
    uint32 _currentAt = 0;
};

// ---------------------------------------------------------------------------------------------------------------------
// Old Serra'kis
// ---------------------------------------------------------------------------------------------------------------------
struct boss_old_serrakis_rework : public BossAI
{
    enum class TestMechanic : uint8
    {
        Murk,
        Thrash,
        Bite,
    };

    explicit boss_old_serrakis_rework(Creature* creature)
        : BossAI(creature, SLOT_SERRAKIS), _arena(ArenaFor(SLOT_SERRAKIS), LeashOptions(kKey)),
          _bars(kLogDungeon, kKey), _room(ArenaFor(SLOT_SERRAKIS)), _breath(PoolBox())
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        Cleanup();
        me->SetCombatMovement(false);   // ruling 2 A: his combat movement is the floor chase
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        me->SetCombatMovement(false);
        PatrolOff();    // R-1-C M1: the waypoint in the idle slot would walk him along his path mid-fight
        _fightMs = 0;
        _now = 0;
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_SERRAKIS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        OnBossPull(me, kKey);
        _live = true;
        _phase = Phase::Tank;
        _murkAt = Tune::kFirstMurkMs;
        _biteAt = Tune::kFirstBiteMs;
    }

    // His melee target only: no chase of its own (the floor chase moves him).
    void AttackStart(Unit* who) override
    {
        if (who)
            me->Attack(who, true);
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("murks={} rushes={} rush-hits={} wakes={} "
            "thrashes={} bites={} bleeds={} fins={} fin-kills={} killer={}", _murks, _rushes, _rushHits, _wakes,
            _thrashes, _bites, _bleeds, _finsSpawned, _finKills, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
        SummonCurrent("death");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Summons (one SummonSet for the fins; BossAI's list is never used, so no fin is zoned into the fight)
    // ----------------------------------------------------------------------------------------------------------------
    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() == NPC_FRENZIED_THRESHFIN)
            _fins.Add(summon);
    }

    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        if (summon->GetEntry() != NPC_FRENZIED_THRESHFIN)
            return;
        ++_finKills;
        Log("fin-killed", Acore::StringFormat("alive={} killer={}", _fins.CountAlive(me),
            killer ? killer->GetName() : "none"));
        summon->DespawnOrUnsummon(Ms(2000));
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        _fins.Remove(summon->GetGUID());
        BossAI::SummonedCreatureDespawn(summon);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        _charge.MovementInform(type, id);
        if (type == POINT_MOTION_TYPE && id >= kMurkPointBase && id < kMurkPointBase + Tune::kMurkLegs)
            _murkLegDone = true;    // queued: the next leg goes out on the next tick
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

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))              // every tick, before any gate (rule 86)
            OnBarEnded(*r);
        UpdateBreath(diff);                         // while he lives, in combat or not
        PatrolBack();                               // home after an evade: his patrol again (R-1-C M1)
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        _now += diff;

        DrainHits();
        if (_charge.Running())
        {
            DungeonKit::ChargeStep const step = _charge.Update(me, diff);
            if (step == DungeonKit::ChargeStep::Arrived || step == DungeonKit::ChargeStep::TimedOut)
                AfterRun(step == DungeonKit::ChargeStep::TimedOut);
            return;
        }

        switch (_phase)
        {
            case Phase::Tank:
                if (_now >= _murkAt)
                {
                    StartMurk("timer");
                    return;
                }
                Chase();
                Bite();
                break;
            case Phase::Murk:
                UpdateMurk();
                return;     // no melee in the murk
            case Phase::Rush:
                if (!_launched && _now >= _launchAt)
                    LaunchRush("timer");
                return;
            case Phase::Return:
                Chase();
                if (InReach() || _now >= _returnEnd)
                    StartThrash();
                break;
            case Phase::ThrashBar:
            case Phase::Thrash:
                FaceVictim();
                Bite();
                if (_now >= _thrashEnd)
                    EndThrash();
                break;
        }
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His patrol (R-1-C M1)
    // ----------------------------------------------------------------------------------------------------------------

    // Guid 274020 is MovementType 2: its waypoint generator holds the idle motion slot and nothing at the pull clears
    // it, so each finished chase point would hand him back to the path. From the pull his idle motion is standing
    // still (RK Agathelos's PenPatrolOff); the default type is kept for PatrolBack.
    void PatrolOff()
    {
        if (_patrolOff || me->GetDefaultMovementType() == IDLE_MOTION_TYPE)
            return;
        _patrolType = me->GetDefaultMovementType();
        _patrolOff = true;
        me->SetDefaultMovementType(IDLE_MOTION_TYPE);
        me->GetMotionMaster()->MoveIdle();
        me->StopMoving();
        Log("patrol-off", Acore::StringFormat("type={}", uint32(_patrolType)));
    }

    // Out of combat and home (the evade's walk done): the default type back and the motion rebuilt from it, so the
    // pre-pull patrol (the DC arrival sits on its loop, R-1 Q9 A) runs again. Never inside a movement callback.
    void PatrolBack()
    {
        if (!PatrolBackDue(_patrolOff, me->IsAlive(), me->IsInCombat(), me->IsInEvadeMode(),
            me->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE))
            return;
        _patrolOff = false;
        me->SetDefaultMovementType(_patrolType);
        me->GetMotionMaster()->Initialize();
        DungeonKit::LogMechanic(kLogDungeon, kKey, "patrol-back", Acore::StringFormat("type={}",
            uint32(_patrolType)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The floor chase (ruling 2 A)
    // ----------------------------------------------------------------------------------------------------------------

    bool InReach() const
    {
        Unit* victim = me->GetVictim();
        return victim && me->IsWithinMeleeRange(victim);
    }

    void FaceVictim()
    {
        if (Unit* victim = me->GetVictim())
            if (!me->isMoving() && !me->HasInArc(kPi / 6.f, victim))
                me->SetFacingToObject(victim);
    }

    // The victim's spot with his z held to the floor band (the floor under the goal, else under him).
    void Chase()
    {
        if (_now < _chaseAt || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        _chaseAt = _now + Tune::kChaseEveryMs;
        Unit* victim = me->GetVictim();
        if (!victim)
            return;
        if (InReach())
        {
            if (me->isMoving() && _chasing)
                me->StopMoving();
            _chasing = false;
            FaceVictim();
            return;
        }
        float const reach = std::max(1.f, me->GetMeleeRange(victim) - 1.5f);
        Vec2 const goal = ChaseGoal(Vec2{ me->GetPositionX(), me->GetPositionY() },
            Vec2{ victim->GetPositionX(), victim->GetPositionY() }, reach);
        std::optional<float> floor = FloorUnder(me, goal.x, goal.y);
        if (!floor)
            floor = FloorUnder(me, me->GetPositionX(), me->GetPositionY());
        float const z = ChaseZ(victim->GetPositionZ(), floor.has_value(), floor.value_or(0.f), kForgottenPoolSurfaceZ);
        if (_chasing && me->isMoving() && !ChaseMoved(_chaseGoal, _chaseZ, goal, z))
            return;
        _chaseGoal = goal;
        _chaseZ = z;
        _chasing = true;
        me->GetMotionMaster()->MovePoint(kChasePointId, goal.x, goal.y, z);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Into the Murk
    // ----------------------------------------------------------------------------------------------------------------

    void StartMurk(char const* why)
    {
        _bars.Cancel(me);
        _phase = Phase::Murk;
        _murkStart = _now;
        _murkEnd = _now + Tune::kMurkMs;
        _rushesThis = RushesFor(_heroic, _murks);
        if (RushesAtCeiling(_heroic, _murks) && !_rushCeilingLogged)
        {
            _rushCeilingLogged = true;
            Log("rush-ceiling", Acore::StringFormat("held at {} a murk (rule 48)", _rushesThis));
        }
        ++_murks;
        _chasing = false;
        me->StopMoving();
        Talk(TEXT_MURK);
        if (Aura* aura = me->AddAura(SPELL_MURK, me))
        {
            aura->SetMaxDuration(int32(Tune::kMurkMs));
            aura->SetDuration(int32(Tune::kMurkMs));
        }
        PlanMurkLegs();
        _murkLeg = 0;
        _murkLegDone = false;
        if (!_murkLegs.empty())
            me->GetMotionMaster()->MovePoint(kMurkPointBase, _murkLegs[0]);
        Log("murk", Acore::StringFormat("why={} n={} rushes={} legs={} center=({:.1f}, {:.1f})", why, _murks,
            _rushesThis, _murkLegs.size(), _murkCenter.x, _murkCenter.y));
    }

    // The legs round the group's middle at about 30 yd, from his side of it, each 40 degrees on; every leg in the
    // arena with a floor under it, kFloorBandYd over that floor.
    void PlanMurkLegs()
    {
        _murkLegs.clear();
        std::vector<Player*> const players = PoolPlayers();
        Vec2 center{ me->GetPositionX(), me->GetPositionY() };
        if (!players.empty())
        {
            center = Vec2{ 0.f, 0.f };
            for (Player* player : players)
            {
                center.x += player->GetPositionX();
                center.y += player->GetPositionY();
            }
            center.x /= float(players.size());
            center.y /= float(players.size());
        }
        _murkCenter = center;
        float const start = std::atan2(me->GetPositionY() - center.y, me->GetPositionX() - center.x);
        bool const clockwise = urand(0, 1) == 1;
        for (uint32 leg = 0; leg < Tune::kMurkLegs; ++leg)
        {
            std::optional<Vec2> const p = MurkPoint(center, MurkLegAngle(start, leg, clockwise), Tune::kMurkRadiusYd,
                kSerrakisCentroid.XY(), kArenaRadiusYd);
            if (!p)
                continue;
            std::optional<float> const floor = FloorUnder(me, p->x, p->y);
            if (!floor)
                continue;
            float const z = ChaseZ(*floor + Tune::kFloorBandYd, true, *floor, kForgottenPoolSurfaceZ);
            _murkLegs.emplace_back(p->x, p->y, z);
        }
    }

    void UpdateMurk()
    {
        if (_now >= _murkEnd)
        {
            me->StopMoving();
            StartRush(0);
            return;
        }
        if (!_murkLegDone)
            return;
        _murkLegDone = false;
        if (++_murkLeg < _murkLegs.size())
            me->GetMotionMaster()->MovePoint(kMurkPointBase + _murkLeg, _murkLegs[_murkLeg]);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Thresher's Rush
    // ----------------------------------------------------------------------------------------------------------------

    DungeonKit::LaneChargeSpec RushSpec(float overrun) const
    {
        DungeonKit::LaneChargeSpec spec;
        spec.strike.width = Tune::kRushWidthYd;
        spec.strike.overrun = overrun;
        spec.room = &_room;
        spec.rayYd = Tune::kRushLengthYd + 2.f * kArenaRadiusYd;     // the walls under water (W24)
        spec.speed = Tune::kRushSpeed;
        spec.slackMs = Tune::kRushSlackMs;
        spec.swim = DungeonKit::SwimLaneSpec{ .heightYd = Tune::kRunHeightYd * 2.f, .runHeightYd = Tune::kRunHeightYd };
        return spec;
    }

    // The players of the fight in the pool (R-1-C n3): on his threat list, in his arena's circle and in the water;
    // one on the walkway over it is never aimed at, hit by the wake or counted in the murk's middle.
    std::vector<Player*> PoolPlayers() const
    {
        std::vector<Player*> players = DungeonKit::PickPlayers(me, RandomPlayerRule(), 40);
        players.erase(std::remove_if(players.begin(), players.end(), [](Player const* p)
            {
                return !InPoolFight(Vec2{ p->GetPositionX(), p->GetPositionY() }, p->GetPositionZ());
            }), players.end());
        return players;
    }

    // The aim order: heroic the bleeding players first (shuffled), then the rest (shuffled); the tank included.
    std::vector<Player*> RushCandidates() const
    {
        std::vector<Player*> players = PoolPlayers();
        Acore::Containers::RandomShuffle(players);
        if (_heroic)
            std::stable_partition(players.begin(), players.end(),
                [](Player const* p) { return p->HasAura(SPELL_BLEEDING); });
        return players;
    }

    void StartRush(uint32 index)
    {
        _phase = Phase::Rush;
        _rushIndex = index;
        _launched = false;
        _launchAt = _now + Tune::kRushWarnMs;
        _rushPlan = DungeonKit::LanePlan();
        Player* aim = nullptr;
        bool reached = false;
        std::vector<DungeonKit::LanePlan> plans;
        std::vector<Player*> const candidates = RushCandidates();
        for (Player* candidate : candidates)
        {
            float const dist = me->GetExactDist2d(candidate);
            plans.push_back(_charge.Plan(me, static_cast<Unit const*>(candidate), RushSpec(RushOverrun(dist))));
        }
        if (std::optional<DungeonKit::LaneAim> const pick = DungeonKit::FirstReaching(plans))
        {
            aim = candidates[pick->index];
            reached = pick->reached;
            _rushPlan = plans[pick->index];
            _rushSpec = RushSpec(RushOverrun(me->GetExactDist2d(aim)));
        }
        if (!aim || !_rushPlan.valid)
        {
            Log("rush-refused", Acore::StringFormat("n={} of {} candidates={} (no valid lane)", index + 1,
                _rushesThis, candidates.size()));
            AfterRun(false);
            return;
        }
        RegisterLane(aim, reached);
        me->SetFacingTo(_rushPlan.bearing);
        me->AddAura(SPELL_RUSH_MARK, aim);
        if (_bars.Start(me, me, kRushBar) != DungeonKit::BarStart::Started)
            Log("rush-bar-refused", Acore::StringFormat("n={} (the lane and the timer stand)", index + 1));
    }

    // The lane: a column from the lowest floor under it to the surface (ruling 1 A, rule 102), Weakened, the knock and
    // (heroic) Bleeding through the queued hits.
    void RegisterLane(Player* aim, bool reached)
    {
        float floor = _rushPlan.hasFloors ? std::min(_rushPlan.startFloorZ, _rushPlan.endFloorZ)
            : me->GetPositionZ() - Tune::kRunHeightYd;
        for (uint32 i = 0; i < Tune::kLaneSamples; ++i)
        {
            float const t = float(i) / float(Tune::kLaneSamples - 1) * _rushPlan.length;
            float const x = _rushPlan.from.x + std::cos(_rushPlan.bearing) * t;
            float const y = _rushPlan.from.y + std::sin(_rushPlan.bearing) * t;
            if (std::optional<float> const f = FloorUnder(me, x, y))
                floor = std::min(floor, *f);
        }
        Depth::ColumnBand const band = Depth::Column(Pool(), floor);
        if (!ColumnClearsHall(band.z, band.zTolerance) && !_hallLogged)
        {
            _hallLogged = true;
            Log("column-hall", Acore::StringFormat("z={:.1f} tol={:.1f} reaches {:.1f}", band.z, band.zTolerance,
                kHallFloorZ));
        }
        float const pct = Tune::kRushPct(_heroic);
        Vec2 const from = _rushPlan.from;
        float const bearing = _rushPlan.bearing;
        float const length = _rushPlan.length;
        MechanicRef lane = Mechanic::Line(me, Position(from.x, from.y, band.z, bearing), bearing, length,
            Tune::kRushWidthYd, Ms(Tune::kRushWarnMs));
        lane.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_RUSH_HIT).Weakened()
            .ZTolerance(band.zTolerance).Within(FloorBounds(SLOT_SERRAKIS)).Tag(TAG_RUSH)
            .OnHit(OnSerrakisHit([from, bearing, length](boss_old_serrakis_rework& ai, Unit* hit)
            {
                ai._hitQueue.push_back(QueuedHit{ hit->GetGUID(), from, bearing, length });
            }))
            .OnResolve(OnSerrakis([](boss_old_serrakis_rework& ai, BossMechanics::ResolveResult const& result)
            {
                ai._rushHits += uint32(result.hits.size());
            }));
        if (!Tune::kDrawPoolMarkers)
            lane.NoTelegraph();     // rule 108
        _lane = lane.Handle();
        Log("rush", Acore::StringFormat("n={} of {} at={} bot={} bleeding={} reached={} len={:.1f} clipped={} "
            "floors={} column=({:.1f} +-{:.1f}) pct={:.0f} lane={}", _rushIndex + 1, _rushesThis, aim->GetName(),
            IsBotPlayer(aim) ? 1 : 0, aim->HasAura(SPELL_BLEEDING) ? 1 : 0, reached ? 1 : 0, length,
            _rushPlan.clipped ? 1 : 0, _rushPlan.hasFloors ? 1 : 0, band.z, band.zTolerance, pct, _lane ? 1 : 0));
    }

    void LaunchRush(char const* why)
    {
        if (_launched)
            return;
        _launched = true;
        if (!_rushPlan.valid || !_charge.Launch(me, _rushPlan, _rushSpec))
        {
            Log("rush-run-refused", Acore::StringFormat("n={} why={}", _rushIndex + 1, why));
            AfterRun(false);
            return;
        }
        ++_rushes;
        _chasing = false;
        me->CastSpell(me, SPELL_RUSH_LOOK, true);
        Wake();
    }

    // The wake: every player of the fight in the pool takes 5% (heroic 8%) as he runs (no Weakened).
    void Wake()
    {
        GuidSet everyone;
        for (Player* player : PoolPlayers())
            everyone.insert(player->GetGUID());
        if (everyone.empty())
            return;
        float const pct = Tune::kWakePct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_NORMAL;
        spec.spellId = SPELL_WAKE_HIT;
        spec.weakened = false;
        spec.tag = TAG_WAKE;
        DungeonKit::RegistryHit(me, everyone, spec);
        ++_wakes;
    }

    // The run ended (arrived, or finished by a teleport): the next rush from here, or back to the tank.
    void AfterRun(bool timedOut)
    {
        if (timedOut)
            Log("rush-teleported", Acore::StringFormat("n={} end=({:.1f}, {:.1f})", _rushIndex + 1,
                _rushPlan.end.x, _rushPlan.end.y));
        _lane = MechanicHandle();
        if (_rushIndex + 1 < _rushesThis)
        {
            StartRush(_rushIndex + 1);
            return;
        }
        _phase = Phase::Return;
        _returnEnd = _now + Tune::kReturnMs;
        _chaseAt = 0;
        _chasing = false;
    }

    // The queued lane hits (rule 11: nothing moved inside the resolve): the knock aside from the lane's axis, heroic
    // Bleeding.
    void DrainHits()
    {
        std::vector<QueuedHit> const queue = std::move(_hitQueue);
        _hitQueue.clear();
        for (QueuedHit const& hit : queue)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, hit.guid);
            if (!player || !player->IsAlive() || player->IsGameMaster())
                continue;
            float const dx = std::cos(hit.bearing);
            float const dy = std::sin(hit.bearing);
            float const along = std::clamp((player->GetPositionX() - hit.from.x) * dx
                + (player->GetPositionY() - hit.from.y) * dy, 0.f, hit.length);
            float ax = hit.from.x + dx * along;
            float ay = hit.from.y + dy * along;
            if (player->GetExactDist2d(ax, ay) < 0.3f)
            {
                float const side = urand(0, 1) ? 1.f : -1.f;    // on the axis: either side
                ax -= dy * side;
                ay += dx * side;
            }
            player->KnockbackFrom(ax, ay, Tune::kKnockXY, Tune::kKnockZ);
            if (_heroic)
                Bleed(player, "rush");
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Thrash
    // ----------------------------------------------------------------------------------------------------------------

    // The 2 s bar and, registered with it, the 8 yd circle sparing his front 60 degrees: live 6 s from the bar's end,
    // a tick a second. A column from the floor under him to the surface (he holds his spot while it lasts).
    void StartThrash()
    {
        _phase = Phase::ThrashBar;
        _chasing = false;
        me->StopMoving();
        FaceVictim();
        _thrashLiveAt = _now + Tune::kThrashWarnMs;
        _thrashEnd = _thrashLiveAt + Tune::kThrashMs;
        std::optional<float> const floor = FloorUnder(me, me->GetPositionX(), me->GetPositionY());
        float const z = me->GetPositionZ();
        float const tolerance = Depth::ColumnTolerance(Pool(), z, floor.value_or(z - Tune::kFloorBandYd));
        float const pct = Tune::kThrashPct(_heroic);
        MechanicRef zone = Mechanic::Zone(me, BossMechanics::Shapes::CircleSparingFront(me, Tune::kThrashRadiusYd,
            Tune::kThrashSpareDeg), Ms(Tune::kThrashWarnMs));
        zone.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_THRASH_HIT)
            .Persistent(Ms(Tune::kThrashMs), Ms(Tune::kThrashTickMs)).ZTolerance(tolerance)
            .Within(FloorBounds(SLOT_SERRAKIS)).Tag(TAG_THRASH);
        if (!Tune::kDrawPoolMarkers)
            zone.NoTelegraph();     // rule 108
        _thrash = zone.Handle();
        ++_thrashes;
        if (_bars.Start(me, me, kThrashBar) != DungeonKit::BarStart::Started)
            Log("thrash-bar-refused", "the circle and the timer stand");
        Log("thrash", Acore::StringFormat("n={} pct={:.0f} z={:.1f} floor={:.1f} tol={:.1f} zone={} in-reach={}",
            _thrashes, pct, z, floor.value_or(0.f), tolerance, _thrash ? 1 : 0, InReach() ? 1 : 0));
    }

    void ThrashLive()
    {
        if (_phase != Phase::ThrashBar)
            return;
        _phase = Phase::Thrash;
        if (Aura* aura = me->AddAura(SPELL_THRASH, me))
        {
            int32 const left = _thrashEnd > _now ? int32(_thrashEnd - _now) : 0;
            aura->SetMaxDuration(int32(Tune::kThrashMs));
            aura->SetDuration(left);
        }
    }

    void EndThrash()
    {
        if (_phase == Phase::ThrashBar)
            ThrashLive();   // a lost bar result never holds the fight
        _thrash = MechanicHandle();
        me->RemoveAurasDueToSpell(SPELL_THRASH);
        _phase = Phase::Tank;
        _chaseAt = 0;
        _murkAt = NextMurkAt(_murkStart, _now);
        Log("thrash-end", Acore::StringFormat("next-murk={}s", _murkAt / 1000));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag == BAR_RUSH)
        {
            if (_phase == Phase::Rush && !_launched)
                LaunchRush(r.Landed() ? "bar" : "bar-ended");
            return;
        }
        if (r.tag == BAR_THRASH)
            ThrashLive();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic: Rending Bite, Bleeding, the Frenzied Threshfins
    // ----------------------------------------------------------------------------------------------------------------

    // Every 20 s on the tank; due while he is off the tank, it waits for him to be back at its head.
    void Bite()
    {
        if (!_heroic || _now < _biteAt || _bars.Busy(me))
            return;
        Unit* victim = me->GetVictim();
        Player* tank = victim ? victim->ToPlayer() : nullptr;
        if (!tank || !me->IsWithinMeleeRange(tank))
            return;
        _biteAt = _now + Tune::kBiteEveryMs;
        me->CastSpell(tank, SPELL_RENDING_BITE, true);
        ++_bites;
        Bleed(tank, "bite");
    }

    // A bleed: Bleeding (15 s, refreshed), two fins from the murk, the emote at most once every 30 s.
    void Bleed(Player* player, char const* why)
    {
        me->CastSpell(player, SPELL_BLEEDING, true);
        ++_bleeds;
        if (BloodEmoteDue(_bloodSaid, _bloodAt, _now))
        {
            _bloodSaid = true;
            _bloodAt = _now;
            Talk(TEXT_BLOOD);
        }
        uint32 const alive = _fins.CountAlive(me);
        uint32 const want = FinsToSpawn(alive);
        if (want < Tune::kFinsPerBleed && !_finCeilingLogged)
        {
            _finCeilingLogged = true;
            Log("fin-ceiling", Acore::StringFormat("alive={} spawned={} (RB-57)", alive, want));
        }
        uint32 spawned = 0;
        for (uint32 i = 0; i < want; ++i)
            spawned += SpawnFin(player) ? 1 : 0;
        Log("bleed", Acore::StringFormat("why={} on={} bot={} fins={} alive={}", why, player->GetName(),
            IsBotPlayer(player) ? 1 : 0, spawned, _fins.CountAlive(me)));
    }

    // A fin 20 to 25 yd from the bleeder, in the arena, kFloorBandYd over the floor; it goes for the bleeder.
    bool SpawnFin(Player* bleeder)
    {
        for (uint32 attempt = 0; attempt < Tune::kFinSpotTries; ++attempt)
        {
            float const angle = frand(0.f, 2.f * kPi);
            float const dist = frand(Tune::kFinMinYd, Tune::kFinMaxYd);
            Vec2 const p{ bleeder->GetPositionX() + std::cos(angle) * dist,
                bleeder->GetPositionY() + std::sin(angle) * dist };
            if (!InArena(p))
                continue;
            std::optional<float> const floor = FloorUnder(me, p.x, p.y);
            if (!floor)
                continue;
            float const z = ChaseZ(*floor + Tune::kFloorBandYd, true, *floor, kForgottenPoolSurfaceZ);
            float const facing = std::atan2(bleeder->GetPositionY() - p.y, bleeder->GetPositionX() - p.x);
            Creature* fin = me->SummonCreature(NPC_FRENZIED_THRESHFIN, p.x, p.y, z, facing,
                TEMPSUMMON_MANUAL_DESPAWN);
            if (!fin)
                return false;
            DungeonKit::Flex::SetHealth(fin, Tune::kFinHealth, true);
            if (fin->IsAIEnabled)
                fin->AI()->SetGUID(bleeder->GetGUID(), 0);
            ++_finsSpawned;
            return true;
        }
        Log("fin-refused", Acore::StringFormat("near={} no arena spot with a floor", bleeder->GetName()));
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The breath and the current
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBreath(uint32 diff)
    {
        _breathDiff += diff;
        _breathClock += diff;
        if (_breathClock < _breathAt)
            return;
        _breathAt = _breathClock + Tune::kBreathEveryMs;
        BreathBeat(me, _breath, _breathDiff);
        _breathDiff = 0;
    }

    // The helper beside the dive's foot: 60 s of breath and the current up (despawns on its own).
    bool SummonCurrent(char const* why)
    {
        TempSummon* current = me->SummonCreature(NPC_SERRAKIS_CURRENT, kCurrentSpot.x, kCurrentSpot.y,
            kCurrentSpot.z, 0.f, TEMPSUMMON_TIMED_DESPAWN, Tune::kAfterDeathMs + 2000);
        LogFiring(me, kKey, "current", uint32(_fightMs), Acore::StringFormat("why={} at=({:.1f}, {:.1f}, {:.1f}) "
            "for={}s summoned={}", why, kCurrentSpot.x, kCurrentSpot.y, kCurrentSpot.z, Tune::kAfterDeathMs / 1000,
            current ? 1 : 0));
        return current != nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots and the cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // Boss data (Build spec "Boss data"): kill order Frenzied Threshfin, then him; no interrupt, no dispel.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_FRENZIED_THRESHFIN), Tune::kFinPriority);
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: every flag, shape, unit, latch, aura and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _live = false;
        _charge.Stop(me);
        if (_lane)
            Mechanic::Cancel(me, _lane);
        if (_thrash)
            Mechanic::Cancel(me, _thrash);
        _lane = MechanicHandle();
        _thrash = MechanicHandle();
        _bars.Cancel(me);
        _bars.Reset();
        if (me->IsInWorld())
        {
            _fins.DespawnAll(me);       // W15: the set is swapped out before the first despawn
            for (MapReference const& ref : me->GetMap()->GetPlayers())
                if (Player* player = ref.GetSource())
                {
                    player->RemoveAurasDueToSpell(SPELL_BLEEDING);
                    player->RemoveAurasDueToSpell(SPELL_RUSH_MARK);
                }
        }
        _fins.Clear();
        me->RemoveAurasDueToSpell(SPELL_MURK);
        me->RemoveAurasDueToSpell(SPELL_THRASH);
        _hitQueue.clear();
        _murkLegs.clear();
        _phase = Phase::Tank;
        _now = 0;
        _murkAt = 0;
        _murkStart = 0;
        _murkEnd = 0;
        _launchAt = 0;
        _returnEnd = 0;
        _thrashLiveAt = 0;
        _thrashEnd = 0;
        _biteAt = 0;
        _bloodAt = 0;
        _chaseAt = 0;
        _rushIndex = 0;
        _rushesThis = 0;
        _murkLeg = 0;
        _murkLegDone = false;
        _launched = false;
        _chasing = false;
        _bloodSaid = false;
        _rushCeilingLogged = false;
        _finCeilingLogged = false;
        _hallLogged = false;
        _murks = _rushes = _rushHits = _wakes = _thrashes = _bites = _bleeds = _finsSpawned = _finKills = 0;
        _arena.Reset();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest bfd serrakis` entry points
    // ----------------------------------------------------------------------------------------------------------------

    std::string TestFire(TestMechanic mechanic, Player* gm)
    {
        if (!me->IsEngaged() || !_live)
            return "Old Serra'kis must be in combat (the fight's clock and his threat list drive every firing).";
        if (_charge.Running() || (_phase != Phase::Tank && _phase != Phase::Thrash))
            return "He is busy (the murk, a rush or the return): try again on the tank.";
        switch (mechanic)
        {
            case TestMechanic::Murk:
                if (_phase != Phase::Tank)
                    return "Thrash is still up: try again once it ends.";
                StartMurk("test");
                break;
            case TestMechanic::Thrash:
                if (_phase == Phase::Thrash)
                    return "Thrash is already up.";
                StartThrash();
                break;
            case TestMechanic::Bite:
            {
                if (!_heroic)
                    return "Rending Bite and Bleeding are heroic only.";
                Unit* selected = gm ? gm->GetSelectedUnit() : nullptr;
                Player* target = selected && selected->IsPlayer() ? selected->ToPlayer() : nullptr;
                if (!target)
                {
                    Unit* victim = me->GetVictim();
                    target = victim ? victim->ToPlayer() : nullptr;
                }
                if (!target)
                    return "Select a player (or let him hold a player).";
                Bleed(target, "test");
                break;
            }
        }
        return {};
    }

    bool TestCurrent()
    {
        return SummonCurrent("test");
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        char const* phase = _phase == Phase::Tank ? "tank" : _phase == Phase::Murk ? "murk"
            : _phase == Phase::Rush ? "rush" : _phase == Phase::Return ? "return"
            : _phase == Phase::ThrashBar ? "thrash-bar" : "thrash";
        std::optional<float> const floor = FloorUnder(me, me->GetPositionX(), me->GetPositionY());
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} murks={} next-murk={}s rush={}/{} running={} "
            "z={:.1f} floor={} fins={} rushes={} rush-hits={} thrashes={} bites={} bleeds={} bar={}", _now / 1000,
            _heroic ? 1 : 0, me->GetHealthPct(), phase, _murks, _murkAt / 1000, _rushIndex + 1, _rushesThis,
            _charge.Running() ? 1 : 0, me->GetPositionZ(), floor ? Acore::StringFormat("{:.1f}", *floor) : "none",
            _fins.CountAlive(me), _rushes, _rushHits, _thrashes, _bites, _bleeds, _bars.Name());
    }

private:
    struct QueuedHit
    {
        ObjectGuid guid;
        Vec2 from;
        float bearing = 0.f;
        float length = 0.f;
    };

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_now), detail);
    }

    // Runs `fn(ai, ...)` on this boss when the registry calls back, if he is still there. Captures the map and the
    // guid only (a lambda the registry keeps must not hold a Unit*).
    template <typename Fn>
    std::function<void(BossMechanics::ResolveResult const&)> OnSerrakis(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](BossMechanics::ResolveResult const& result)
        {
            if (boss_old_serrakis_rework* ai = From(map, guid))
                fn(*ai, result);
        };
    }

    template <typename Fn>
    std::function<void(Unit*)> OnSerrakisHit(Fn fn)
    {
        Map* map = me->GetMap();
        ObjectGuid const guid = me->GetGUID();
        return [map, guid, fn](Unit* hit)
        {
            if (!hit)
                return;
            if (boss_old_serrakis_rework* ai = From(map, guid))
                fn(*ai, hit);
        };
    }

    static boss_old_serrakis_rework* From(Map* map, ObjectGuid guid)
    {
        if (!map)
            return nullptr;
        Creature* boss = map->GetCreature(guid);
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_old_serrakis_rework*>(boss->AI());
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    DungeonKit::Arena const _room;
    BlackfathomDeepsShared::WaterBoxWatch _breath;
    BlackfathomDeepsShared::SummonSet _fins;
    DungeonKit::LaneCharge _charge;
    DungeonKit::LaneChargeSpec _rushSpec;
    DungeonKit::LanePlan _rushPlan;
    std::vector<QueuedHit> _hitQueue;       // the lane hits since the last tick
    std::vector<Position> _murkLegs;
    Vec2 _murkCenter;
    Vec2 _chaseGoal;
    MechanicHandle _lane;
    MechanicHandle _thrash;
    Phase _phase = Phase::Tank;
    uint64 _fightMs = 0;                    // ms since the pull, for the death line
    uint64 _now = 0;                        // ms since the pull: every timer of the fight
    uint64 _murkAt = 0;
    uint64 _murkStart = 0;
    uint64 _murkEnd = 0;
    uint64 _launchAt = 0;
    uint64 _returnEnd = 0;
    uint64 _thrashLiveAt = 0;
    uint64 _thrashEnd = 0;
    uint64 _biteAt = 0;
    uint64 _bloodAt = 0;
    uint64 _chaseAt = 0;
    uint64 _breathClock = 0;                // the breath's own clock (out of combat too)
    uint64 _breathAt = 0;
    uint32 _breathDiff = 0;
    float _chaseZ = 0.f;
    MovementGeneratorType _patrolType = IDLE_MOTION_TYPE;   // his default before the pull (PatrolBack restores it)
    uint32 _rushIndex = 0;                  // 0: the murk's first rush
    uint32 _rushesThis = 0;                 // this murk's rushes
    uint32 _murkLeg = 0;
    uint32 _murks = 0;
    uint32 _rushes = 0;
    uint32 _rushHits = 0;
    uint32 _wakes = 0;
    uint32 _thrashes = 0;
    uint32 _bites = 0;
    uint32 _bleeds = 0;
    uint32 _finsSpawned = 0;
    uint32 _finKills = 0;
    bool _heroic = false;
    bool _live = false;
    bool _launched = false;                 // this rush's run went out
    bool _murkLegDone = false;
    bool _chasing = false;                  // the last MovePoint is the floor chase's
    bool _bloodSaid = false;
    bool _rushCeilingLogged = false;
    bool _finCeilingLogged = false;
    bool _hallLogged = false;
    bool _patrolOff = false;                // R-1-C M1: the pull took his patrol off; never reset by Cleanup
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd serrakis <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_old_serrakis_rework* FindSerrakisAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_SERRAKIS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_old_serrakis_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Old Serra'kis is not running boss_old_serrakis_rework (check the "
                "ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_old_serrakis_rework::TestMechanic mechanic, char const* what)
    {
        boss_old_serrakis_rework* ai = FindSerrakisAI(handler);
        if (!ai)
            return false;
        Player* gm = handler->GetSession() ? handler->GetSession()->GetPlayer() : nullptr;
        std::string const error = ai->TestFire(mechanic, gm);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Old Serra'kis: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_SERRAKIS, SLOT_SERRAKIS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_old_serrakis_rework* ai = FindSerrakisAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Old Serra'kis: {}", ai->TestState());
        return true;
    }

    bool HandleMurk(ChatHandler* handler)
    {
        return Fire(handler, boss_old_serrakis_rework::TestMechanic::Murk,
            "Into the Murk (the circle, then the rushes, the return and Thrash)");
    }

    bool HandleThrash(ChatHandler* handler)
    {
        return Fire(handler, boss_old_serrakis_rework::TestMechanic::Thrash, "Thrash (the 2 s bar, then 6 s)");
    }

    bool HandleBite(ChatHandler* handler)
    {
        return Fire(handler, boss_old_serrakis_rework::TestMechanic::Bite,
            "a bleed on the selected player (Bleeding, two Frenzied Threshfins)");
    }

    bool HandleCurrent(ChatHandler* handler)
    {
        boss_old_serrakis_rework* ai = FindSerrakisAI(handler);
        if (!ai)
            return false;
        if (!ai->TestCurrent())
        {
            handler->SendErrorMessage("{}", "The current's helper did not stand up.");
            return false;
        }
        handler->PSendSysMessage("{}", "Old Serra'kis: the current stands beside the dive's foot for 60 s (breath "
            "and the throw up to the walkway).");
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "murk",    HandleMurk,    SEC_GAMEMASTER, Console::No },
            { "thrash",  HandleThrash,  SEC_GAMEMASTER, Console::No },
            { "bite",    HandleBite,    SEC_GAMEMASTER, Console::No },
            { "current", HandleCurrent, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_old_serrakis_rework()
{
    RegisterDungeonReworkCreatureAI(boss_old_serrakis_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_frenzied_threshfin_rework, BlackfathomDeepsRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_bfd_serrakis_current_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}

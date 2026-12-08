/*
 * mod-dungeon-bosses, Dire Maul D1: Zevrim Thornhoof (11490), "The Altar Drinks" (hub rulings 14-16). Build spec
 * docs/dungeons/dire-maul-1-east.md "Zevrim Thornhoof" (ZT1-ZT7, Build spec 184-235); handoff section 3.5 D1 digest,
 * 3.6, 3.8 (his room, NAVMESH East 1), section 7 #33 (a), section 10. Bound by apps/dbc-tools
 * source/npcs/dire_maul/zevrim_thornhoof.py (SmartAI off; this WP's rev drops his three SmartAI rows: Intense Pain
 * 22478, Sacrifice 22651 and the death's instance data 0 = 1, which the rework instance now writes at his DONE). Pure
 * rules: ZevrimLogic.h.
 *
 *   ZT1 Sacrifice at 10 s, then every 25 s (heroic 12.5 s, one victim): yell line 1, he leaps beside the stone and
 *       casts a 2 s bar, then pulls a random non-tank player onto the stone (s7 #33 (a): its top, z -36.0) and wraps
 *       them in Thorn Bindings (301630, 4,000 / 4,800, top of the kill order): a root, so the victim keeps acting.
 *       While bound the victim is leeched 5% a second and he heals the same. Killing the bindings frees them. At 8 s
 *       the knife falls (yell line 3): 40% to the victim (heroic: the victim dies), the bindings go and he gains 3
 *       Stolen Bark. He melees the tank throughout the bind.
 *   ZT2 Blood on the Stone, with each Sacrifice's bar: a pool at a random floor spot (at least 8 yd from the stone, a
 *       whole 4 yd disc on floor, so 4 yd inside the west ledge, off the prop), 4 yd, growing 0.75 yd a second while
 *       the victim is bound, then staying all fight: 5% (heroic 25%) a second to everyone inside. Standing in any
 *       pool he heals 1% of his health a second (Bloodfed) and the Roots cannot strip his bark.
 *   ZT3 Ironbark's Roots at 22 s (heroic 16 s), then every 25 s: yell line 2, lanes 3 yd wide from the stone through
 *       2 random players (the tank included) to the wall, ledge or prop, 2 s markers: 50% (heroic 60%) Nature and a
 *       3 s root (ruling 15). A lane through him outside every pool and older wall strips all his Stolen Bark.
 *   ZT4 Stolen Bark: a stack every 8 s and 3 per completed Sacrifice; 5% less damage taken a stack; cap 10 (heroic
 *       none, the technical ceiling 19 logged).
 *   ZT5 heroic Bloodroot wall: every lane stays all fight, 30% a second to cross.
 *   ZT6 Intense Pain as he lands at the stone: 2 random players (the tank included), Magic, 8% each 3 s for 15 s; on
 *       heroic every other Sacrifice and each tick 50% larger than the last until dispelled.
 *   ZT7 his stock melee.
 *
 * Boss data: the kill order (Thorn Bindings, then him), the dispel list (Intense Pain), the tank's park: the bots'
 * tank holds him inside the newest lane (the tank's own, else the one nearest him) and outside every pool and wall
 * (BM-D1 ParkClear, on the short-lived lane, never on a lasting wall: F-1 QUEUE [BM-D1 -> D1]); pools and walls are
 * lasting hazards the drag-out keeps him off. Every firing logs one INFO line "dire-maul-build zevrim <mechanic> ...
 * hp=<pct> t=<s>"; `.dbtest diremaul zevrim info|state|sacrifice|roots|pain|bark` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock fight was three SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitZones.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellInfo.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "ZevrimLogic.h"
#include <algorithm>
#include <limits>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulZevrim;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "zevrim";
    uint8 constexpr kSchoolNature = 3;     // SPELL_SCHOOL_NATURE
    uint8 constexpr kSchoolShadow = 5;     // SPELL_SCHOOL_SHADOW
    uint32 constexpr kForeverMs = 3600000; // a lasting wall "for the fight": an hour outlives any pull

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    float Rand01()
    {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        return std::uniform_real_distribution<float>(0.f, 1.f)(rng) * 0.999999f;
    }

    // The vmap floor under (x, y) inside his room's z band (rule 51), else the DB floor.
    float FloorZ(WorldObject const* o, Vec2 p)
    {
        if (!o || !o->GetMap())
            return kFloorZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), p.x, p.y, kAltar.z + 1.f, true, 6.f);
        return z >= kRoomZMin && z <= kRoomZMax ? z : kFloorZ;
    }

    BossMechanics::SpotBounds BotBounds()
    {
        BossMechanics::SpotBounds bounds = BoundsOf(ZevrimBotArena());
        bounds.keepOut.push_back({ Position(kProp.Center().x, kProp.Center().y, kFloorZ), kPropKeepOutYd });
        return bounds;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Thorn Bindings (301630): the kill target on the Sacrifice's victim. Rooted, never attacks, never evades on its own;
// Zevrim summons, tracks and despawns it (his SummonedCreatureDies frees the victim).
// ---------------------------------------------------------------------------------------------------------------------
struct npc_dm_thorn_bindings : public ScriptedAI
{
    explicit npc_dm_thorn_bindings(Creature* creature) : ScriptedAI(creature) { }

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
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
    }
};

struct boss_zevrim_thornhoof_rework : public BossAI
{
    explicit boss_zevrim_thornhoof_rework(Creature* creature)
        : BossAI(creature, BOSS_ZEVRIM), _arena(ZevrimArena(), LeashOptions(kKey))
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
        _heroic = IsHeroicMap(me);
        _bounds = BotBounds();
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_ZEVRIM;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);

        _sacrificeDue = Tune::kSacrificeFirstMs;
        _rootsDue = Tune::kRootsFirstMs(_heroic);
        _barkDue = Tune::kBarkEveryMs;
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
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
        Talk(YELL_DEATH);
        Log("death", Acore::StringFormat("sacrifices={} freed={} knives={} pools={} roots={} stripped={} bark={} "
            "killer={}", _sacrifices, _freed, _knives, _pools.size(), _rootsCasts, _strips, _bark,
            killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);   // the instance writes East data 0 = 1 at his DONE: Old Ironbark is freed
    }

    // The bindings are his to zone into combat; the pool's look is scenery (no combat).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        if (summon->GetEntry() == NPC_THORN_BINDINGS && me->IsEngaged())
            DoZoneInCombat(summon);
    }

    // RB-64 / rule 41: the hook only notes it; the next UpdateAI frees the victim.
    void SummonedCreatureDies(Creature* summon, Unit* /*killer*/) override
    {
        if (summon && summon->GetGUID() == _bindings)
            _bindingsDied = true;
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his room, or nobody in it for 10 s: evading

        _zones.Update(me, diff);
        UpdateSacrifice();
        UpdateRootsLanding();
        UpdateFed(diff);
        UpdateBark();
        Reassert(diff);
        UpdateBeats();
        if (_sac.Busy() || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The beats (a due beat stays due; one Sacrifice at a time)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBeats()
    {
        if (_clockMs >= _sacrificeDue && !_sac.Running())
        {
            if (StartSacrifice(nullptr))
                _sacrificeDue = NextDue(_sacrificeDue, Tune::kSacrificeEveryMs(_heroic), _clockMs);
            else
                _sacrificeDue = _clockMs + Tune::kRetryMs;
        }
        if (_clockMs >= _rootsDue)
        {
            if (_sac.Busy())
                return;     // rule 42: held through the leap and the bar (UpdateSacrifice sets the restart)
            if (StartRoots())
                _rootsDue = NextDue(_rootsDue, Tune::kRootsEveryMs, _clockMs);
            else
                _rootsDue = _clockMs + Tune::kRetryMs;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT1 Sacrifice (with ZT2's pool and ZT6's Intense Pain at the bar)
    // ----------------------------------------------------------------------------------------------------------------

    bool StartSacrifice(Player* forced)
    {
        if (_sac.Running())
            return false;
        _forcedVictim = forced ? forced->GetGUID() : ObjectGuid::Empty;
        Vec2 const stand = AltarStandSpot(DungeonKit::PlaneOf(me));
        bool const leap = DungeonKit::Distance(stand, DungeonKit::PlaneOf(me)) > Tune::kNoLeapYd;
        _sac.Start(_clockMs, leap);
        Talk(YELL_SACRIFICE);
        _standSpot = stand;
        if (leap)
        {
            me->StopMoving();
            Position const dest(stand.x, stand.y, FloorZ(me, stand), me->GetOrientation());
            DungeonKit::JumpTo(me, dest, Tune::kLeapSpeedXY, Tune::kLeapMinSpeedZ, SPELL_LEAP_LOOK, me);
        }
        Log("sacrifice-start", Acore::StringFormat("n={} leap={} spot=({:.1f}, {:.1f})", _sacrifices + 1,
            leap ? 1 : 0, stand.x, stand.y));
        return true;
    }

    void UpdateSacrifice()
    {
        if (_bindingsDied)
        {
            _bindingsDied = false;
            if (_sac.Phase() == SacPhase::Bound)
                EndBind("freed");
        }
        if (_sac.Phase() == SacPhase::Leap
            && DungeonKit::Distance(DungeonKit::PlaneOf(me), _standSpot) <= Tune::kLandedYd
            && !me->HasUnitState(UNIT_STATE_JUMPING))
            _sac.Landed(_clockMs);
        if (_sac.Phase() == SacPhase::Bound && !VictimHeld())
        {
            EndBind("victim-gone");
            return;
        }

        bool const wasBusy = _sac.Busy();
        switch (_sac.Update(_clockMs))
        {
            case SacTick::LeapTimedOut:
                Log("sacrifice-leap-timeout", "");
                [[fallthrough]];
            case SacTick::RetryCast:
                TryBar();
                break;
            case SacTick::CastGaveUp:
                Log("sacrifice-refused", "the bar never took (rule 15)");
                break;
            case SacTick::CastDone:
                PullVictim();
                break;
            case SacTick::LeechTick:
                LeechTick();
                break;
            case SacTick::Knife:
                Knife();
                break;
            default:
                break;
        }
        if (wasBusy && !_sac.Busy())
            _rootsDue = RootsDueAfterSacrifice(_rootsDue, _clockMs);
    }

    void TryBar()
    {
        if (_sac.Phase() != SacPhase::Cast || _sac.BarUp())
            return;
        me->StopMoving();
        me->SetFacingTo(DungeonKit::BearingTo(DungeonKit::PlaneOf(me), PlaneOf(kAltar)));
        SpellCastResult const result = me->CastSpell(me, SPELL_SACRIFICE_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            Log("sacrifice-bar-refused", Acore::StringFormat("result={}", uint32(result)));
            _sac.BarRefused(_clockMs);
            return;
        }
        _sac.BarTook(_clockMs);
        AddPool();
        if (PainDue(_heroic, _sacrifices))
            IntensePain();
        ++_sacrifices;
    }

    // The bar is over: the victim onto the stone, the bindings on them.
    void PullVictim()
    {
        Player* victim = PickVictim();
        if (!victim)
        {
            _sac.Stop(_clockMs);
            Log("sacrifice-no-victim", "nobody but the tank on the floor");
            return;
        }
        me->CastSpell(victim, SPELL_SACRIFICE_PULL, true);
        victim->NearTeleportTo(kAltar.x, kAltar.y, kAltar.z, victim->GetOrientation());
        Position const at(kAltar.x, kAltar.y, FloorZ(me, PlaneOf(kAltar)), victim->GetOrientation());
        Creature* bindings = me->SummonCreature(NPC_THORN_BINDINGS, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!bindings)
        {
            _sac.Stop(_clockMs);
            Log("sacrifice-no-bindings", Acore::StringFormat("victim={}", victim->GetName()));
            return;
        }
        uint32 const health = Tune::kBindingsHealth(_heroic);
        bindings->SetMaxHealth(health);
        bindings->SetHealth(health);
        bindings->CastSpell(victim, SPELL_THORN_BINDINGS, true);
        bindings->CastSpell(me, SPELL_LEECH_BEAM, true);
        _bindings = bindings->GetGUID();
        _victim = victim->GetGUID();
        _lastVictim = _victim;
        _sac.Bind(_clockMs);
        Log("sacrifice", Acore::StringFormat("n={} victim={} bindings={} pool={}", _sacrifices, victim->GetName(),
            health, _growingPool));
    }

    bool VictimHeld() const
    {
        Player* victim = ObjectAccessor::GetPlayer(*me, _victim);
        return CountsAsPlayer(victim) && victim->IsInMap(me);
    }

    // A second of the bind: the leech (and his heal) and the pool's growth.
    void LeechTick()
    {
        Player* victim = ObjectAccessor::GetPlayer(*me, _victim);
        if (!CountsAsPlayer(victim))
            return;
        int32 const amount = int32(DungeonKit::RefFlatOn(me, victim, Tune::kLeechPct));
        me->CastSpell(victim, SPELL_LEECH, true);
        me->CastCustomSpell(me, SPELL_LEECH_HEAL, &amount, nullptr, nullptr, true);
        GrowPool();
    }

    void GrowPool()
    {
        if (!_growingPool)
            return;
        PoolSize const size = PoolRadiusAfter(_sac.BoundForMs(_clockMs));
        _zones.GrowTo(me, _growingPool, size.radius);
        auto it = _poolLooks.find(_growingPool);
        if (it != _poolLooks.end())
            if (Creature* look = ObjectAccessor::GetCreature(*me, it->second.look))
                look->SetObjectScale(PoolLookScale(size.radius));
        if (size.ceilingHit && !_poolCeilingLogged)
        {
            _poolCeilingLogged = true;
            Log("pool-ceiling", Acore::StringFormat("radius={:.1f} (rule 48: technical ceiling)", size.radius));
        }
    }

    void Knife()
    {
        Player* victim = ObjectAccessor::GetPlayer(*me, _victim);
        Talk(YELL_KNIFE);
        if (CountsAsPlayer(victim))
            me->CastSpell(victim, _heroic ? SPELL_KNIFE_LETHAL : SPELL_KNIFE, true);
        ++_knives;
        AddBark(Tune::kKnifeBark, "knife");
        Log("knife", Acore::StringFormat("victim={} heroic={} bark={}", victim ? victim->GetName() : "gone",
            _heroic ? 1 : 0, _bark));
        ReleaseVictim();
    }

    void EndBind(char const* why)
    {
        if (std::string(why) == "freed")
            ++_freed;
        Log("sacrifice-end", Acore::StringFormat("why={} bound={}ms", why, _sac.BoundForMs(_clockMs)));
        _sac.Stop(_clockMs);
        ReleaseVictim();
    }

    // The victim's root and the bindings go; the pool stops growing (it stays all fight).
    void ReleaseVictim()
    {
        if (Player* victim = ObjectAccessor::GetPlayer(*me, _victim))
            victim->RemoveAurasDueToSpell(SPELL_THORN_BINDINGS);
        me->RemoveAurasDueToSpell(SPELL_LEECH_BEAM);
        if (Creature* bindings = ObjectAccessor::GetCreature(*me, _bindings))
            if (bindings->IsAlive())
                bindings->DespawnOrUnsummon();
        _bindings.Clear();
        _victim.Clear();
        _growingPool = 0;
    }

    // A random non-tank player on his floor (rule 5), not the last victim while anyone else qualifies (rule 46); a
    // `.dbtest` selection when it qualifies.
    Player* PickVictim()
    {
        if (!_forcedVictim.IsEmpty())
        {
            Player* forced = ObjectAccessor::GetPlayer(*me, _forcedVictim);
            _forcedVictim.Clear();
            if (CountsAsPlayer(forced) && forced->IsInMap(me) && forced != me->GetVictim())
                return forced;
        }
        DungeonKit::PickRule rule;
        rule.nonTank = true;
        ExcludeOffFloor(rule);
        DungeonKit::PickRule fresh = rule;
        if (!_lastVictim.IsEmpty())
            fresh.exclude.push_back(_lastVictim.GetRawValue());
        if (Player* player = DungeonKit::PickPlayer(me, fresh))
            return player;
        return DungeonKit::PickPlayer(me, rule);
    }

    void AddPool()
    {
        Vec2 const at = PickPoolSpot(Rand01);
        float const z = FloorZ(me, at);
        DungeonKit::GrowingZoneSpec spec;
        spec.anchor = BossMechanics::Anchor(Position(at.x, at.y, z));
        spec.fromYd = Tune::kPoolFromYd;
        spec.toYd = Tune::kPoolFromYd;
        spec.warnMs = Tune::kSacrificeCastMs;
        spec.stepWarnMs = Tune::kPoolStepWarnMs;
        spec.tickMs = Tune::kPoolTickMs;
        spec.pct = Tune::kPoolPct(_heroic);
        spec.tankPct = Tune::kPoolPct(_heroic);
        spec.school = kSchoolShadow;
        spec.spellId = SPELL_BLOOD_HIT;
        spec.color = BossMechanics::Color::Red;
        spec.tag = kTagPool;
        BossMechanics::SpotBounds const bounds = _bounds;
        spec.configure = [bounds](MechanicRef& ref) { ref.Crossable().Within(bounds); };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "pool";
        uint32 const id = _zones.Add(me, std::move(spec));
        if (!id)
        {
            Log("pool-refused", Acore::StringFormat("at=({:.1f}, {:.1f})", at.x, at.y));
            return;
        }
        PoolLook look;
        look.center = at;
        if (Creature* stalker = me->SummonCreature(NPC_BLOOD_POOL, Position(at.x, at.y, z), TEMPSUMMON_MANUAL_DESPAWN))
        {
            stalker->SetObjectScale(PoolLookScale(Tune::kPoolFromYd));
            look.look = stalker->GetGUID();
        }
        _poolLooks[id] = look;
        _pools.push_back(id);
        _growingPool = id;
        Log("pool", Acore::StringFormat("n={} at=({:.1f}, {:.1f}) pct={:.0f}", _pools.size(), at.x, at.y,
            Tune::kPoolPct(_heroic)));
    }

    static float PoolLookScale(float radius)
    {
        return radius / kBloodPoolQuadRadius;
    }

    // The live pools (past their first warning) as shapes.
    std::vector<PoolShape> LivePools() const
    {
        std::vector<PoolShape> out;
        for (uint32 id : _pools)
        {
            DungeonKit::GrowingZone const* zone = _zones.Get(id);
            auto it = _poolLooks.find(id);
            if (!zone || !zone->Active() || zone->ElapsedMs() < Tune::kSacrificeCastMs || it == _poolLooks.end())
                continue;
            out.push_back({ it->second.center, zone->Radius() });
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT2: fed in the blood
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateFed(uint32 diff)
    {
        _fedMs += diff;
        if (_fedMs < Tune::kFedTickMs)
            return;
        _fedMs = 0;
        std::vector<PoolShape> const pools = LivePools();
        bool const fed = InAnyPool(DungeonKit::PlaneOf(me), pools);
        if (fed != _fed)
        {
            _fed = fed;
            if (fed)
                me->CastSpell(me, SPELL_BLOODFED, true);
            else
                me->RemoveAurasDueToSpell(SPELL_BLOODFED);
            Log(fed ? "fed-start" : "fed-end", "");
        }
        if (!fed)
            return;
        int32 const heal = int32(std::max<uint32>(1u, me->CountPctFromMaxHealth(Tune::kFedHealPct)));
        me->CastCustomSpell(me, SPELL_BLOODFED_HEAL, &heal, nullptr, nullptr, true);
        ++_fedSeconds;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT3 Ironbark's Roots (ZT5 heroic walls)
    // ----------------------------------------------------------------------------------------------------------------

    bool StartRoots()
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        ExcludeOffFloor(rule);
        if (!_victim.IsEmpty())
            rule.exclude.push_back(_victim.GetRawValue());     // on the stone: the lanes spare it
        std::vector<Player*> const targets = DungeonKit::PickPlayers(me, rule, Tune::kRootsTargets);
        if (targets.empty())
            return false;
        Talk(YELL_ROOTS);
        _castLanes.clear();
        _wallsBeforeCast = _walls.size();
        Unit const* tank = me->GetVictim();
        // The parked lane: the tank's own, else the one nearest him (designer question 3).
        std::size_t parked = 0;
        float nearest = std::numeric_limits<float>::max();
        float const fallbackFacing = DungeonKit::BearingTo(PlaneOf(kAltar), DungeonKit::PlaneOf(me));
        std::vector<Lane> lanes;
        for (std::size_t i = 0; i < targets.size(); ++i)
        {
            lanes.push_back(LaneThrough(DungeonKit::PlaneOf(targets[i]), fallbackFacing));
            float const d = DungeonKit::SegmentDistance(lanes[i].from, lanes[i].end, DungeonKit::PlaneOf(me));
            if (targets[i] == tank)
            {
                parked = i;
                nearest = -1.f;
            }
            else if (nearest >= 0.f && d < nearest)
            {
                parked = i;
                nearest = d;
            }
        }
        std::string who;
        for (std::size_t i = 0; i < lanes.size(); ++i)
        {
            RegisterLane(lanes[i], i == parked, targets[i] == tank);
            if (_heroic)
                RegisterWall(lanes[i]);
            who += Acore::StringFormat("{}{}{}", i ? "," : "", targets[i]->GetName(),
                targets[i] == tank ? "(tank)" : "");
        }
        _castLanes = lanes;
        _rootsLandAt = _clockMs + Tune::kRootsWarnMs;
        ++_rootsCasts;
        Log("roots", Acore::StringFormat("n={} targets={} parked={} pct={:.0f} walls={}", _rootsCasts, who, parked,
            Tune::kRootsPct(_heroic), _walls.size()));
        return true;
    }

    void RegisterLane(Lane const& lane, bool park, bool throughTank)
    {
        if (lane.length <= Tune::kAltarSafeYd)
            return;
        Position const start(lane.from.x, lane.from.y, kFloorZ, lane.facing);
        float const pct = Tune::kRootsPct(_heroic);
        MechanicRef ref = Mechanic::Line(me, start, lane.facing, lane.length, Tune::kLaneWidthYd,
            Ms(Tune::kRootsWarnMs));
        ref.Damage(pct).TankDamage(pct).School(kSchoolNature).Spell(SPELL_ROOTS_HIT).Rider(SPELL_ROOTS_ROOT)
            .ExcludeSourceEnd(Tune::kAltarSafeYd).Tag(throughTank ? kTagLaneTank : kTagLane).Within(_bounds);
        if (park)
            ref.Park(me).ParkClear();   // BM-D1 F18 on the short-lived lane only (F-1 QUEUE [BM-D1 -> D1])
        Track(ref.Handle());
    }

    // ZT5 heroic: the lane stays as a wall, hot a second after the lane lands (a player rooted in it takes 3 s of it).
    void RegisterWall(Lane const& lane)
    {
        if (lane.length <= Tune::kAltarSafeYd)
            return;
        Position const start(lane.from.x, lane.from.y, kFloorZ, lane.facing);
        MechanicRef ref = Mechanic::Line(me, start, lane.facing, lane.length, Tune::kLaneWidthYd,
            Ms(Tune::kRootsWarnMs + Tune::kWallHotAfterLaneMs));
        ref.Persistent(Ms(kForeverMs), Ms(Tune::kWallTickMs)).Damage(Tune::kWallPct).TankDamage(Tune::kWallPct)
            .School(kSchoolNature).Spell(SPELL_BLOODROOT_HIT).ExcludeSourceEnd(Tune::kAltarSafeYd)
            .Color(BossMechanics::Color::Orange).Crossable().Tag(kTagWall).Within(_bounds);
        Track(ref.Handle());
        _walls.push_back(lane);
    }

    // The lanes land: the strip check (ZT3's reward) on his spot now.
    void UpdateRootsLanding()
    {
        if (!_rootsLandAt || _clockMs < _rootsLandAt)
            return;
        _rootsLandAt = 0;
        std::vector<PoolShape> const pools = LivePools();
        std::vector<Lane> const older(_walls.begin(), _walls.begin() + std::min(_wallsBeforeCast, _walls.size()));
        StripVerdict const verdict = StripCheck(DungeonKit::PlaneOf(me), _bark, _castLanes, pools, older);
        if (verdict == StripVerdict::Stripped)
        {
            uint32 const had = _bark;
            _bark = 0;
            SetBark();
            ++_strips;
            Log("bark-stripped", Acore::StringFormat("had={}", had));
        }
        else
            Log("bark-kept", Acore::StringFormat("why={} bark={}", StripVerdictName(verdict), _bark));
        _castLanes.clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT4 Stolen Bark (rule 25: reasserted every second)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBark()
    {
        if (_clockMs < _barkDue)
            return;
        _barkDue = NextDue(_barkDue, Tune::kBarkEveryMs, _clockMs);
        AddBark(1, "tick");
    }

    void AddBark(uint32 add, char const* why)
    {
        BarkStep const step = BarkAfter(_bark, add, _heroic);
        _bark = step.stacks;
        SetBark();
        if (step.ceilingHit && !_barkCeilingLogged)
        {
            _barkCeilingLogged = true;
            Log("bark-ceiling", Acore::StringFormat("stacks={} why={} (rule 48: technical ceiling)", _bark, why));
        }
    }

    void SetBark()
    {
        uint32 const have = DungeonKit::Stacks(me, SPELL_STOLEN_BARK, me->GetGUID());
        if (have == _bark)
            return;
        DungeonKit::AddStacks(me, SPELL_STOLEN_BARK, int32(_bark) - int32(have), me, Tune::kBarkTechnicalCeiling);
    }

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        SetBark();
        if (_fed && !me->HasAura(SPELL_BLOODFED))
            me->CastSpell(me, SPELL_BLOODFED, true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT6 Intense Pain
    // ----------------------------------------------------------------------------------------------------------------

    void IntensePain()
    {
        DungeonKit::PickRule rule;
        rule.nonTank = false;
        ExcludeOffFloor(rule);
        DungeonKit::PickRule fresh = rule;     // rule 46: those without a live Intense Pain first
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
            if (Unit* unit = ref->GetVictim())
                if (unit->HasAura(SPELL_INTENSE_PAIN))
                    fresh.exclude.push_back(unit->GetGUID().GetRawValue());
        std::vector<Player*> targets = DungeonKit::PickPlayers(me, fresh, Tune::kPainTargets);
        if (targets.size() < Tune::kPainTargets)
        {
            DungeonKit::PickRule more = rule;
            for (Player* p : targets)
                more.exclude.push_back(p->GetGUID().GetRawValue());
            for (Player* p : DungeonKit::PickPlayers(me, more, Tune::kPainTargets - uint32(targets.size())))
                targets.push_back(p);
        }
        std::string who;
        for (Player* p : targets)
        {
            me->CastSpell(p, SPELL_INTENSE_PAIN, true);
            who += Acore::StringFormat("{}{}", who.empty() ? "" : ",", p->GetName());
        }
        Log("intense-pain", Acore::StringFormat("targets={} heroic-ramp={}", who, _heroic ? 1 : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (spec "Bots", "Boss data")
    // ----------------------------------------------------------------------------------------------------------------

    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_THORN_BINDINGS, 2, BossMechanics::Who::Dps);
        d.targets.emplace_back(NPC_ZEVRIM, 1, BossMechanics::Who::Dps);
        d.dispels.emplace_back(SPELL_INTENSE_PAIN, 1);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul zevrim` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Sacrifice,
        Roots,
        Pain,
        Bark,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Zevrim must be in combat (the picks read his threat list).";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Sacrifice:
                if (_sac.Running())
                    return "A Sacrifice is running already.";
                if (!StartSacrifice(forced))
                    return "No Sacrifice.";
                break;
            case TestMechanic::Roots:
                if (_rootsLandAt)
                    return "Roots are landing already.";
                if (!StartRoots())
                    return "No Roots (nobody on his floor).";
                break;
            case TestMechanic::Pain:
                IntensePain();
                break;
            case TestMechanic::Bark:
                AddBark(Tune::kKnifeBark, "test");
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} sacrifices={} freed={} knives={} pools={} "
            "roots={} walls={} stripped={} bark={} fed={} fed-s={} next-sacrifice={}s next-roots={}s", _clockMs / 1000,
            _heroic ? 1 : 0, me->GetHealthPct(), SacPhaseName(_sac.Phase()), _sacrifices, _freed, _knives,
            _pools.size(), _rootsCasts, _walls.size(), _strips, _bark, _fed ? 1 : 0, _fedSeconds,
            _sacrificeDue > _clockMs ? (_sacrificeDue - _clockMs) / 1000 : 0,
            _rootsDue > _clockMs ? (_rootsDue - _clockMs) / 1000 : 0);
    }

private:
    struct PoolLook
    {
        Vec2 center;
        ObjectGuid look;
    };

    static float constexpr kBloodPoolQuadRadius = 6.5f;     // _visuals.py BLOOD_POOL_QUAD_RADIUS (VR: radius / 6.5)

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    // Rule 5: players off his floor (another level, the cavern below the ledge) are never picked.
    void ExcludeOffFloor(DungeonKit::PickRule& rule) const
    {
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            if (unit && !InRoomBand(DungeonKit::PlaneOf(unit), unit->GetPositionZ()))
                rule.exclude.push_back(unit->GetGUID().GetRawValue());
        }
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        _sac.Stop(_clockMs);
        if (Creature* bindings = ObjectAccessor::GetCreature(*me, _bindings))
            bindings->DespawnOrUnsummon();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        _zones.Clear(me);
        for (auto const& [id, look] : _poolLooks)
            if (Creature* stalker = ObjectAccessor::GetCreature(*me, look.look))
                stalker->DespawnOrUnsummon();
        _poolLooks.clear();
        _pools.clear();
        for (uint32 spell : { uint32(SPELL_STOLEN_BARK), uint32(SPELL_BLOODFED), uint32(SPELL_LEECH_BEAM) })
            me->RemoveAurasDueToSpell(spell);
        if (instance)
            for (uint32 spell : { uint32(SPELL_THORN_BINDINGS), uint32(SPELL_ROOTS_ROOT), uint32(SPELL_INTENSE_PAIN) })
                instance->DoRemoveAurasDueToSpellOnPlayers(spell);
        _walls.clear();
        _castLanes.clear();
        _wallsBeforeCast = 0;
        _bindings.Clear();
        _victim.Clear();
        _lastVictim.Clear();
        _forcedVictim.Clear();
        _bindingsDied = false;
        _growingPool = 0;
        _clockMs = 0;
        _sacrificeDue = 0;
        _rootsDue = 0;
        _rootsLandAt = 0;
        _barkDue = 0;
        _reassertMs = 0;
        _fedMs = 0;
        _sacrifices = 0;
        _freed = 0;
        _knives = 0;
        _rootsCasts = 0;
        _strips = 0;
        _bark = 0;
        _fedSeconds = 0;
        _fed = false;
        _barkCeilingLogged = false;
        _poolCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::GrowingZones _zones;
    BossMechanics::SpotBounds _bounds;
    SacrificeFlow _sac;
    std::vector<MechanicHandle> _live;          // lanes and walls
    std::map<uint32, PoolLook> _poolLooks;      // pool id -> center and look
    std::vector<uint32> _pools;
    std::vector<Lane> _walls;                   // heroic: every wall raised this pull
    std::vector<Lane> _castLanes;               // the newest cast's lanes until they land
    std::size_t _wallsBeforeCast = 0;
    Vec2 _standSpot;
    ObjectGuid _bindings;
    ObjectGuid _victim;
    ObjectGuid _lastVictim;
    ObjectGuid _forcedVictim;
    bool _bindingsDied = false;
    uint32 _growingPool = 0;
    uint64 _clockMs = 0;                        // ms since the pull: every timer of the fight
    uint64 _sacrificeDue = 0;
    uint64 _rootsDue = 0;
    uint64 _rootsLandAt = 0;
    uint64 _barkDue = 0;
    uint32 _reassertMs = 0;
    uint32 _fedMs = 0;
    uint32 _sacrifices = 0;                     // bars that took (ZT6's cadence counts them)
    uint32 _freed = 0;
    uint32 _knives = 0;
    uint32 _rootsCasts = 0;
    uint32 _strips = 0;
    uint32 _bark = 0;
    uint32 _fedSeconds = 0;
    bool _heroic = false;
    bool _fed = false;
    bool _barkCeilingLogged = false;
    bool _poolCeilingLogged = false;
};

namespace
{
    boss_zevrim_thornhoof_rework* FindZevrimAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_ZEVRIM);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_zevrim_thornhoof_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Zevrim is not running boss_zevrim_thornhoof_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_zevrim_thornhoof_rework::TestMechanic mechanic, char const* what)
    {
        boss_zevrim_thornhoof_rework* ai = FindZevrimAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Zevrim: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_ZEVRIM, BOSS_ZEVRIM);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_zevrim_thornhoof_rework* ai = FindZevrimAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Zevrim: {}", ai->TestState());
        return true;
    }

    bool HandleSacrifice(ChatHandler* handler)
    {
        return Fire(handler, boss_zevrim_thornhoof_rework::TestMechanic::Sacrifice,
            "Sacrifice (ZT1 + ZT2: the selected non-tank player onto the stone, else random; a new pool)");
    }

    bool HandleRoots(ChatHandler* handler)
    {
        return Fire(handler, boss_zevrim_thornhoof_rework::TestMechanic::Roots,
            "Ironbark's Roots (ZT3: two lanes from the stone; heroic walls)");
    }

    bool HandlePain(ChatHandler* handler)
    {
        return Fire(handler, boss_zevrim_thornhoof_rework::TestMechanic::Pain,
            "Intense Pain (ZT6: two random players)");
    }

    bool HandleBark(ChatHandler* handler)
    {
        return Fire(handler, boss_zevrim_thornhoof_rework::TestMechanic::Bark,
            "Stolen Bark (ZT4: +3 stacks, as a completed Sacrifice)");
    }

    ChatCommandTable const& ZevrimTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "sacrifice", HandleSacrifice, SEC_GAMEMASTER, Console::No },
            { "roots",     HandleRoots,     SEC_GAMEMASTER, Console::No },
            { "pain",      HandlePain,      SEC_GAMEMASTER, Console::No },
            { "bark",      HandleBark,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// Intense Pain 217265 (ZT6): each tick a percent of the reference row (RefFlatOn, the boss as owner, rule 2); on
// heroic each tick 50% larger than the last until dispelled. The amount is fixed at the apply (never recalculated), so
// the ramp is the script's alone.
// ---------------------------------------------------------------------------------------------------------------------
class spell_dm_zevrim_intense_pain : public AuraScript
{
    PrepareAuraScript(spell_dm_zevrim_intense_pain);

    void CalcAmount(AuraEffect const* /*aurEff*/, int32& amount, bool& canBeRecalculated)
    {
        canBeRecalculated = false;
        Unit* caster = GetCaster();
        Unit* owner = GetUnitOwner();
        Unit* reference = caster ? caster : owner;
        if (!reference || !owner)
            return;
        _heroic = DungeonKit::IsHeroicMap(owner);
        _base = DungeonKit::RefFlatOn(reference, owner, PainTickPct(false, 0));
        _ticks = 0;
        amount = int32(std::min<uint32>(_base, uint32(std::numeric_limits<int32>::max())));
    }

    // Runs before the tick's damage (AuraEffect::PeriodicTick calls the hooks first): the n-th tick (from 0) is
    // 8% x 1.5^n on heroic.
    void OnPeriodic(AuraEffect const* /*aurEff*/)
    {
        if (!_heroic)
            return;
        AuraEffect* effect = GetEffect(EFFECT_0);
        if (!effect)
            return;
        double const next = double(_base) * double(PainTickPct(true, _ticks)) / double(PainTickPct(false, 0));
        effect->ChangeAmount(int32(std::min(next, double(std::numeric_limits<int32>::max() / 2))));
        ++_ticks;
    }

    void Register() override
    {
        DoEffectCalcAmount += AuraEffectCalcAmountFn(spell_dm_zevrim_intense_pain::CalcAmount, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_dm_zevrim_intense_pain::OnPeriodic, EFFECT_0,
            SPELL_AURA_PERIODIC_DAMAGE);
    }

    uint32 _base = 0;
    uint32 _ticks = 0;
    bool _heroic = false;
};

void AddSC_boss_zevrim_thornhoof_rework()
{
    RegisterDungeonReworkCreatureAI(boss_zevrim_thornhoof_rework, DireMaulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_dm_thorn_bindings, DireMaulRework::kInstanceScriptName);
    RegisterSpellScript(spell_dm_zevrim_intense_pain);
    DireMaulTest::RegisterBoss("zevrim", ZevrimTestCommands());
}

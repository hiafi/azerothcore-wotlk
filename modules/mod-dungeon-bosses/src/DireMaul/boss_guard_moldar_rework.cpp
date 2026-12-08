/*
 * mod-dungeon-bosses, Dire Maul D10: Guard Mol'dar (14326), "The Door and Moxie" (hub rulings 61-68). Build spec
 * docs/dungeons/dire-maul-3-north.md "Guard Mol'dar" (GM1-GM8, Build spec 236-285) and the favor frame (north doc
 * 45-84); handoff section 3.5 D10 digest, 3.6, 3.8 (his pit, NAVMESH North 1), section 7 #20, #21, #31, #33 and
 * section 10. Bound by apps/dbc-tools source/npcs/dire_maul/guard_moldar.py (SmartAI off; this WP's rev drops his
 * eight SmartAI rows). Pure rules: MoldarLogic.h.
 *
 * Da Court's moves (FIRST deliverable, HenchmanMoves.h; N 1426-1570): AddSC_boss_guard_moldar_rework registers
 *   MOVE_MOLDAR_LANE  HM8: a lane 8 yd wide from the owner through the farthest player (or args.targets[0]) to the far
 *                     side of the challenge circle, 2 s warning, 90%; the owner charges down it at the warning's end
 *                     and stays where he lands. Returns 2,000 ms plus the charge's travel.
 *   MOVE_MOLDAR_DOOR  HM10: the owner charges to args.anchor (the circle's middle) and plants the Door facing a random
 *                     way; 2.5 s (one beat) after the call the Stomp hits the whole circle but the 30 degree, 10 yd
 *                     cone behind the Door (a 330 degree cone of 10 yd plus a donut 10 to 40 yd, disjoint), 90%; the
 *                     bots' gather is a Stack on the rear cone. Returns 2,500 ms.
 * Both register through args.owner only (the registry owner, rule 31), hand every handle to args.track, read no other
 * wing's state, and with args.hardMode false use the GM2 lane (6 yd, 50% / 80%, to the player's spot).
 *
 * The fight:
 *   GM1 The Door: attacks from his front half (180 degrees) do 90% less to him; the cut part goes to the Door (90,000
 *       / 150,000 on his power bar). The bots' standing rule is a persistent tank-exempt 180 degree, 30 yd cone that
 *       follows his facing (Damage 0, a judge: F55). Cracks at two thirds and one third (emote).
 *   GM2 Shield Charge at 10 s, then every 15 s (3 s sooner a Moxie stack): a 2 s mark on a random player other than
 *       his target, then a 6 yd lane from him to where that player stands: 50% (heroic 80%) and an 8 yd knockback out
 *       of the lane to everyone in it; he holds the Door down the lane for 3 s. Heroic Battering Ram: 1 + Moxie
 *       stacks charges, each 1.5 s after the last at a new player; a pillar ends the chain.
 *   GM3 Into the pillar: a standing pillar on the lane stops him short of it: a 4 s stun with the Door down (nothing
 *       is cut), the Door loses 15% (next tick: rule 67), the pillar crumbles to rubble. Six pillars on the ring of
 *       section 7 #20 A; all stand again on reset. The marked bot baits behind the nearest one (BM-D3 geometric Hide).
 *   GM4 Shield Bash at 6 s, then every 12 s: a 2 s bar, the 8 yd half circle in front, 50% (heroic 70%), the tank
 *       included; a spell being cast in it is stopped and its school locked 4 s (heroic 6 s; the lock spell's
 *       SPELL_EFFECT_INTERRUPT_CAST does it in the engine).
 *   GM5 Moxie: when his health runs out he drops to a knee for 3 s (the Door open: all damage goes to it), then gets up
 *       at 30% with a Moxie stack (+20% / +25% damage and attack speed). Rises: 2 (heroic 3); the next time is the end.
 *   GM6 The Door breaks: he heals 30% of his health a rise not used yet (past full health: the over-full aura), goes
 *       into a frenzy (+50% / +75% attack speed, +30% / +40% damage); nothing is cut any more.
 *   GM7 The yield: the next knockdown after the break: KT-DM's Yield (credit, favor, chest, no death).
 *   GM8 Strike (stock 15580) on the tank every 5 to 8 s.
 *
 * Every firing logs one INFO line "dire-maul-build moldar <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul moldar
 * info|state|charge|bash|pillar|knee|door|break|pillars` fires one on demand.
 *
 * Cooldown API sites: none (every timer is the fight's own clock; the Bash's school lock is the engine's
 * SPELL_EFFECT_INTERRUPT_CAST on the lock spells, no script call).
 * Mirrored code (AGENTS.md credit rule): the lane judge follows this repository's BM-D3 Hide::FirstOnLane (BM
 * src/MechanicHide.h); nothing from another core or the stock scripts (the stock fight was eight SmartAI rows).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitRaidUnits.h"
#include "DungeonKitRingLogic.h"
#include "GameObject.h"
#include "HenchmanMoves.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MoldarLogic.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulMoldar;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;

namespace
{
    char constexpr kKey[] = "moldar";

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

    // The vmap floor under (x, y) near `nearZ` (rule 51), else `nearZ`.
    float GroundZ(WorldObject const* o, float x, float y, float nearZ)
    {
        if (!o || !o->GetMap())
            return nearZ;
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), x, y, nearZ + 3.f, true, 8.f);
        return z > INVALID_HEIGHT + 1.f && std::fabs(z - nearZ) <= 8.f ? z : nearZ;
    }

    void LogMove(char const* what, std::string const& detail)
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, detail);
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Da Court's moves (HenchmanMoves.h, HM8 and HM10). Everything goes through args.owner; the handles go to
    // args.track (the owner fight cancels them with the fight). A move never blocks: its charge is an event on the
    // owner (it dies with the owner).
    // ---------------------------------------------------------------------------------------------------------------

    // The court's players: alive, in the world, not game masters, on the owner's map within the circle and a margin.
    std::vector<Player*> CourtPlayers(Creature* owner, Position const& anchor)
    {
        std::vector<Player*> out;
        Map* map = owner->GetMap();
        if (!map)
            return out;
        float const reach = Court::kCircleRadiusYd + 15.f;
        for (auto const& ref : map->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && player->GetExactDist2d(anchor.GetPositionX(), anchor.GetPositionY()) <= reach)
                out.push_back(player);
        }
        return out;
    }

    Player* PickCourtTarget(DireMaulHenchmen::HenchmanMoveArgs const& args, Vec2 from)
    {
        for (ObjectGuid const& guid : args.targets)
            if (Player* player = ObjectAccessor::GetPlayer(*args.owner, guid))
                if (CountsAsPlayer(player))
                    return player;
        std::vector<Player*> const players = CourtPlayers(args.owner, args.anchor);
        std::vector<Court::Candidate> candidates;
        for (Player* player : players)
            candidates.push_back({ player->GetGUID().GetRawValue(), DungeonKit::PlaneOf(player) });
        std::optional<std::size_t> const pick = Court::Farthest(from, candidates);
        return pick ? players[*pick] : nullptr;
    }

    void Track(DireMaulHenchmen::HenchmanMoveArgs const& args, MechanicHandle handle)
    {
        if (handle && args.track)
            args.track(handle);
    }

    // The owner charges to `end` (facing `end.o`) after `delayMs`; an owner that died or left meanwhile does nothing
    // (the event is the owner's own and dies with him).
    void ChargeLater(Creature* owner, Position const& end, uint32 delayMs)
    {
        auto charge = [owner, end]()
        {
            if (!owner->IsAlive() || !owner->IsInWorld())
                return;
            owner->StopMoving();
            owner->CastSpell(owner, SPELL_CHARGE_LOOK, true);
            owner->GetMotionMaster()->MoveCharge(end.GetPositionX(), end.GetPositionY(), end.GetPositionZ(),
                SPEED_CHARGE, EVENT_CHARGE, nullptr, false, end.GetOrientation());
        };
        if (!delayMs)
        {
            charge();
            return;
        }
        owner->m_Events.AddEventAtOffset(std::move(charge), Ms(delayMs));
    }

    // MOVE_MOLDAR_LANE (HM8; with hardMode false the GM2 lane: 6 yd, 50% / 80%, to the player's spot).
    uint32 MoldarLaneMove(DireMaulHenchmen::HenchmanMoveArgs const& args)
    {
        Creature* owner = args.owner;
        if (!owner || !owner->IsInWorld() || !owner->IsAlive())
            return 0;
        Vec2 const from = DungeonKit::PlaneOf(owner);
        Player* target = PickCourtTarget(args, from);
        if (!target)
        {
            LogMove("court-lane-none", Acore::StringFormat("beat={} hardmode={}", args.beat, args.hardMode ? 1 : 0));
            return 0;
        }
        bool const heroic = IsHeroicMap(owner);
        Vec2 const anchor{ args.anchor.GetPositionX(), args.anchor.GetPositionY() };
        Court::Lane lane;
        if (args.hardMode)
            lane = Court::LaneThrough(from, DungeonKit::PlaneOf(target), anchor, Court::kCircleRadiusYd);
        else
        {
            lane.from = from;
            lane.to = DungeonKit::PlaneOf(target);
            lane.length = DungeonKit::Distance(from, lane.to);
            lane.facing = lane.length > 0.01f ? DungeonKit::BearingTo(from, lane.to) : owner->GetOrientation();
        }
        if (lane.length < 1.f)
            return 0;
        float const width = args.hardMode ? Court::kLaneWidthYd : Court::kOwnLaneWidthYd;
        float const pct = args.hardMode ? Court::kLanePct : Tune::kChargePct(heroic);
        uint32 const warn = args.hardMode ? Court::kLaneWarnMs : Tune::kChargeMarkMs;
        float const z = owner->GetPositionZ();
        Position const start(lane.from.x, lane.from.y, z, lane.facing);
        MechanicRef ref = Mechanic::Line(owner, start, lane.facing, lane.length, width, Ms(warn));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Tag(args.hardMode ? kTagCourtLane : kTagCharge);
        if (args.hardMode)
            ref.Spell(SPELL_COURT_LANE_HIT); // GM2's own hit is a script hit; its lane takes the school resolve spell
        Track(args, ref.Handle());
        Position const end(lane.to.x, lane.to.y, GroundZ(owner, lane.to.x, lane.to.y, z), lane.facing);
        ChargeLater(owner, end, warn);
        LogMove("court-lane", Acore::StringFormat("beat={} hardmode={} target={} length={:.1f} width={:.0f} pct={:.0f} "
            "tag={}", args.beat, args.hardMode ? 1 : 0, target->GetName(), lane.length, width, pct,
            args.hardMode ? kTagCourtLane : kTagCharge));
        return warn + Court::ChargeMs(lane.length);
    }

    // MOVE_MOLDAR_DOOR (HM10).
    uint32 MoldarDoorMove(DireMaulHenchmen::HenchmanMoveArgs const& args)
    {
        Creature* owner = args.owner;
        if (!owner || !owner->IsInWorld() || !owner->IsAlive())
            return 0;
        float const facing = Court::DoorFacing(Rand01());
        float const z = GroundZ(owner, args.anchor.GetPositionX(), args.anchor.GetPositionY(),
            args.anchor.GetPositionZ());
        Position const door(args.anchor.GetPositionX(), args.anchor.GetPositionY(), z, facing);
        float back = facing + kPi;
        if (back >= kTwoPi)
            back -= kTwoPi;
        Position const rear(door.GetPositionX(), door.GetPositionY(), z, back);
        float const outer = Court::kCircleRadiusYd + Court::kDoorOuterMarginYd;
        Milliseconds const warn = Ms(Court::kDoorBeatMs);

        // The charge to the middle (or a turn when he is already there), then the plant's look on arrival.
        float const dist = owner->GetExactDist2d(door.GetPositionX(), door.GetPositionY());
        uint32 const travel = Court::ChargeMs(dist);
        if (dist > 1.f)
            ChargeLater(owner, door, 0);
        else
            owner->SetFacingTo(facing);
        owner->m_Events.AddEventAtOffset([owner]()
        {
            if (owner->IsAlive() && owner->IsInWorld())
                owner->CastSpell(owner, SPELL_COURT_DOOR_LOOK, true);
        }, Ms(std::min<uint32>(travel + 100, Court::kDoorBeatMs)));

        // The whole circle but the rear cone: a 330 degree cone of 10 yd and a donut from 10 yd out (disjoint).
        MechanicRef cone = Mechanic::Zone(owner, BossMechanics::Shapes::Cone(BossMechanics::Anchor(door),
            360.f - Court::kDoorSafeArcDeg, Court::kDoorSafeYd), warn);
        cone.Damage(Court::kStompPct).TankDamage(Court::kStompPct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_COURT_STOMP_HIT).Tag(kTagCourtStomp);
        Track(args, cone.Handle());
        MechanicRef donut = Mechanic::Donut(owner, BossMechanics::Anchor(door), Court::kDoorSafeYd, outer, warn);
        donut.Damage(Court::kStompPct).TankDamage(Court::kStompPct).School(SPELL_SCHOOL_NORMAL)
            .Spell(SPELL_COURT_STOMP_HIT).Tag(kTagCourtStomp);
        Track(args, donut.Handle());
        // The bots' gather behind the Door (F76): a get-in on the rear cone, no damage of its own.
        MechanicRef gather = Mechanic::Stack(owner, BossMechanics::Shapes::Cone(BossMechanics::Anchor(rear),
            Court::kDoorSafeArcDeg, Court::kDoorSafeYd), warn);
        gather.Color(BossMechanics::Color::Green).Tag(kTagCourtGather);
        Track(args, gather.Handle());

        LogMove("court-door", Acore::StringFormat("beat={} at=({:.1f}, {:.1f}) facing={:.2f} charge={:.1f}yd "
            "outer={:.0f} pct={:.0f}", args.beat, door.GetPositionX(), door.GetPositionY(), facing, dist, outer,
            Court::kStompPct));
        return Court::kDoorBeatMs;
    }
}

namespace
{
    // `.dbtest` actions (DoAction) and data (GetData).
    enum MoldarTestActions : int32
    {
        ACTION_TEST_CHARGE  = 1,    // GM2 now (the mark, then the charge; the chain on heroic)
        ACTION_TEST_BASH    = 2,    // GM4 now
        ACTION_TEST_PILLAR  = 3,    // GM3 now: the outcome of a charge into the nearest standing pillar
        ACTION_TEST_KNEE    = 4,    // GM5 now: a knockdown (a knee while a rise is left)
        ACTION_TEST_DOOR    = 5,    // GM1: a third of the Door's health off now (a crack)
        ACTION_TEST_BREAK   = 6,    // GM6 now: the Door breaks
    };
    uint32 constexpr DATA_TEST_ENGAGED = 1;

    uint32 constexpr kFightLongMs = 30 * 60 * 1000;     // the Door judge's life (cancelled with the Door or the fight)
    uint32 constexpr kPillarPollMs = 5000;              // out of combat: the pillars checked this often
    uint8 constexpr kVirtualOffHand = 1;                // the shield's virtual item slot
    uint32 constexpr ITEM_SHIELD_INTACT = 1985;         // _visuals.py ITEM_SHIELD_INTACT
    uint32 constexpr ITEM_SHIELD_CRACKED = 2052;        // _visuals.py ITEM_SHIELD_CRACKED (his stock off hand)

    uint32 Pick(uint32 lo, uint32 hi)
    {
        return lo < hi ? urand(lo, hi) : lo;
    }
}

struct boss_guard_moldar_rework : public BossAI
{
    explicit boss_guard_moldar_rework(Creature* creature)
        : BossAI(creature, BOSS_MOLDAR), _arena(MoldarLeashArena(), LeashOptions(kKey)), _room(MoldarLeashArena()),
        _bounds(BoundsOf(MoldarFloorArena()))
    {
        _pillarSpots = PillarSpots();
        _standing.fill(true);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        _pillarsDirty = true;   // all six stand again (UpdateAI places them: Reset may run before he is in the world)
        if (me->IsAlive() && !IsYielded(me))
        {
            me->LoadEquipment(1, true);
            me->SetFullHealth();    // rule 47 (RB-71)
        }
    }

    void JustEngagedWith(Unit* who) override
    {
        if (IsYielded(me))
            return;
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` firing out of combat may have left something behind
        RestorePillars();
        _heroic = IsHeroicMap(me);
        _engaged = true;
        _risesLeft = Tune::kRises(_heroic);
        _chargeAt = Tune::kChargeFirstMs;
        _bashAt = Tune::kBashFirstMs;
        _strikeAt = Pick(Tune::kStrikeFirstMinMs, Tune::kStrikeFirstMaxMs);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_MOLDAR;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        _door.Begin(Tune::kDoorHealth(_heroic));
        DungeonKit::MeterSpec meter;
        meter.power = POWER_MANA;
        meter.max = _door.Max();
        _meter.Begin(me, meter);
        _meter.Set(me, _door.Left());
        me->SetVirtualItem(kVirtualOffHand, ITEM_SHIELD_INTACT);
        me->CastSpell(me, SPELL_THE_DOOR, true);
        RaiseDoorJudge(Tune::kDoorWarnMs);
        Talk(YELL_AGGRO);
        Log("engage", Acore::StringFormat("heroic={} who={} door={} rises={} pillars={}", _heroic ? 1 : 0,
            who ? who->GetName() : "-", _door.Max(), _risesLeft, StandingCount()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (IsYielded(me))
            return;     // he stands down at his throne spot (KT-DM's walk; YieldedTick finishes it)
        Log("evade", Acore::StringFormat("reason={} door={}/{} rises-left={} moxie={}", uint32(why), _door.Left(),
            _door.Max(), _risesLeft, _moxie));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        _pillarsDirty = true;
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_DEATH);
        Log("death", Acore::StringFormat("killer={} door={}/{} broken={} moxie={} pillars={}",
            killer ? killer->GetName() : "-", _door.Left(), _door.Max(), _broken ? 1 : 0, _moxie, StandingCount()));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // GM1 the cut, GM5 the knee, GM5 / GM7 the knockdown. The cut part goes to the Door on the next tick (with its
    // cracks and the break); a hit that would take him down leaves him at 1 and the knockdown is decided on the next
    // tick (never inside the damage hook: KT-DM's Yield contract), except a plain death (no rise, the Door whole).
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        if (!_engaged || !damage)
            return;
        bool const doorWhole = !_broken && _door.Whole();
        bool const fromFront = attacker && attacker != me
            && DoorCovers(me->isInFront(attacker, float(M_PI)), me->GetExactDist2d(attacker));  // F-1e Minor 1
        DoorSplit const split = SplitHit(damage, doorWhole, _onKnee, Stunned(), fromFront);
        damage = split.toBoss;
        _doorPending += split.toDoor;
        if (_knockdownDue)
        {
            damage = 0;     // he is already down this tick
            return;
        }
        if (damage < me->GetHealth())
            return;
        bool const brokenAfter = !doorWhole || _doorPending >= _door.Left();
        if (OnKnockdown(brokenAfter, _risesLeft) == DireMaulMoldar::Knockdown::Die || (brokenAfter && _yieldRefused))
            return;         // GM5: no rise left and the Door whole (or the yield was refused): he dies
        damage = me->GetHealth() > 1 ? uint32(me->GetHealth() - 1) : 0;
        _knockdownDue = true;
    }

    // Rule 15: a bar that ended without its cast leaves nothing behind.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_BASH_CAST)
        {
            CancelHandle(_bashZone);
            Log("bash-stopped", "the bar ended without the cast");
        }
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_CHARGE:
                if (_stage == ChargeStage::Idle)
                    _chargeAt = _now;
                break;
            case ACTION_TEST_BASH:
                _bashAt = _now;
                break;
            case ACTION_TEST_PILLAR:
                if (std::optional<uint32> i = NearestStandingPillar())
                {
                    CancelCharge("test");
                    PillarImpact(*i);
                }
                break;
            case ACTION_TEST_KNEE:
                if (!_onKnee)
                    _knockdownDue = true;
                break;
            case ACTION_TEST_DOOR:
                _doorPending += _door.Max() / 3 + 1;
                break;
            case ACTION_TEST_BREAK:
                _doorPending += _door.Left();
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        return id == DATA_TEST_ENGAGED ? (_engaged ? 1 : 0) : 0;
    }

    // `.dbtest diremaul moldar state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} t={}s hp={:.1f} | door {}/{} cracked={} broken={} pending={} "
            "| rises left {} moxie {} knee={} stunned={} | charge {} in {} chain-left={} | bash in {} | strike in {} "
            "| pillars standing {}/{}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now / 1000, me->GetHealthPct(),
            _door.Left(), _door.Max(), _door.Cracked(), _broken ? 1 : 0, _doorPending, _risesLeft, _moxie,
            _onKnee ? 1 : 0, Stunned() ? 1 : 0, StageName(), Until(_chargeAt), _chainLeft, Until(_bashAt),
            Until(_strikeAt), StandingCount(), Tune::kPillarCount);
    }

    // `.dbtest diremaul moldar pillars`.
    std::string DescribePillars() const
    {
        std::string out;
        for (uint32 i = 0; i < Tune::kPillarCount; ++i)
            out += Acore::StringFormat("{}#{} ({:.1f}, {:.1f}) {}", i ? " | " : "", i + 1, _pillarSpots[i].x,
                _pillarSpots[i].y, _standing[i] ? "standing" : "rubble");
        return out;
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (IsYielded(me))
        {
            YieldedTick(me);    // KT-DM: a walk that ended short is finished by a teleport
            return;
        }
        if (!me->IsInCombat())
            UpdateIdle(diff);
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his pit, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        Reassert(diff);
        if (_pillarLossDue)
            ApplyPillarLoss();                  // rule 67: the tick after the stun began, never the same one
        ApplyDoorPending();
        if (_knockdownDue && HandleKnockdown())
            return;                             // he yielded
        if (_onKnee)
        {
            if (_now >= _kneeUntil)
                Rise();
            else
                return;
        }
        if (Stunned())
            return;
        if (_stunUntil)
            EndStun();
        UpdateCharge();
        if (_stage == ChargeStage::Running || _stage == ChargeStage::Holding)
            return;
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_stage == ChargeStage::Idle && _now >= _chargeAt && StartChain())
            return;
        if (_stage == ChargeStage::Idle && _now >= _bashAt && StartBash())
            return;
        if (_now >= _strikeAt && me->GetVictim())
        {
            DoCastVictim(SPELL_STOCK_STRIKE);
            _strikeAt = _now + Pick(Tune::kStrikeEveryMinMs, Tune::kStrikeEveryMaxMs);
        }
        DoMeleeAttackIfReady();
    }

private:
    enum class ChargeStage : uint8
    {
        Idle,
        Marked,     // the mark is up; the charge fires at _fireAt
        Running,    // he is charging; he arrives at _arriveAt
        Holding,    // GM2: he holds the Door down the lane until _holdUntil
    };

    char const* StageName() const
    {
        switch (_stage)
        {
            case ChargeStage::Marked: return "marked";
            case ChargeStage::Running: return "running";
            case ChargeStage::Holding: return "holding";
            default: return "idle";
        }
    }

    bool Stunned() const
    {
        return _stunUntil && _now < _stunUntil;
    }

    // The players of the fight: alive, not GMs, in combat with him, in his pit (rule 5).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    // ---- GM1 the Door -----------------------------------------------------------------------------------------------

    // The bots' standing rule: everyone but the tank out of his front half (F55; a judge, no damage, no marker).
    void RaiseDoorJudge(uint32 warnMs)
    {
        if (_doorJudge || _broken || !_door.Whole())
            return;
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kDoorArcDeg, Tune::kDoorRadiusYd, Ms(warnMs),
            BossMechanics::TankExempt::Yes);
        ref.FollowFacing().Persistent(Ms(kFightLongMs), Ms(Tune::kDoorTickMs)).NoTelegraph().Tag(kTagDoor)
            .Within(_bounds);
        _doorJudge = ref.Handle();
    }

    void LowerDoorJudge()
    {
        CancelHandle(_doorJudge);
    }

    void ApplyDoorPending()
    {
        if (!_doorPending)
            return;
        uint32 const amount = _doorPending;
        _doorPending = 0;
        if (_broken)
            return;
        TakeDoor(_door.Take(amount), "hits", amount);
    }

    void ApplyPillarLoss()
    {
        _pillarLossDue = false;
        if (_broken)
            return;
        TakeDoor(_door.Pillar(), "pillar", _door.PillarLoss());
    }

    void TakeDoor(DoorLedger::Step const& step, char const* why, uint32 amount)
    {
        _meter.Set(me, _door.Left());
        for (uint32 i = 0; i < step.cracks; ++i)
        {
            uint32 const crack = _door.Cracked() - step.cracks + i + 1;
            Talk(EMOTE_CRACK);
            me->CastSpell(me, SPELL_DOOR_CRACK_LOOK, true);
            if (crack >= Tune::kDoorCrackFractions.size())
                me->SetVirtualItem(kVirtualOffHand, ITEM_SHIELD_CRACKED);
            Log("door-crack", Acore::StringFormat("crack={} why={} left={}/{}", crack, why, _door.Left(),
                _door.Max()));
        }
        if (step.broke)
            BreakDoor(why);
        else if (std::string(why) != "hits")
            Log("door", Acore::StringFormat("why={} amount={} taken={} left={}/{}", why, amount, step.taken,
                _door.Left(), _door.Max()));
    }

    // GM6: the heal for his unused rises (held while he is on a knee), the frenzy, nothing cut any more.
    void BreakDoor(char const* why)
    {
        _broken = true;
        uint32 const heal = BreakHeal(me->GetMaxHealth(), _risesLeft);
        uint32 const given = _risesLeft;
        _risesLeft = 0;     // the rises are the heal now; the next knockdown is the yield
        LowerDoorJudge();
        _meter.End(me);
        me->RemoveAurasDueToSpell(SPELL_THE_DOOR);
        me->SetVirtualItem(kVirtualOffHand, 0);
        me->CastSpell(me, SPELL_DOOR_CRACK_LOOK, true);
        me->CastSpell(me, _heroic ? SPELL_DOOR_FRENZY_HEROIC : SPELL_DOOR_FRENZY, true);
        Talk(EMOTE_FRENZY);
        Talk(YELL_BREAK);
        if (_onKnee)
            _heldHeal += heal;
        else
            HealOver(heal);
        if (_knockdownDue && heal && !_onKnee)
            _knockdownDue = false;      // the heal stood him up: the knockdown this tick is spent
        Log("door-break", Acore::StringFormat("why={} rises-given={} heal={}{} health={}/{}", why, given, heal,
            _onKnee ? " (held for the rise)" : "", me->GetHealth(), me->GetMaxHealth()));
    }

    // A heal that may go past full health: the part over full is the over-full aura (max and current health up).
    void HealOver(uint32 heal)
    {
        if (!heal)
            return;
        uint32 const health = me->GetHealth();
        uint32 const max = me->GetMaxHealth();
        uint32 const over = OverfullAmount(health, heal, max);
        me->SetHealth(std::min<uint64>(uint64(health) + heal, max));
        if (over)
        {
            int32 const bp = int32(over);
            me->CastCustomSpell(me, SPELL_DOOR_OVERHEAL, &bp, nullptr, nullptr, true);
        }
    }

    // ---- GM5 / GM7 the knockdown ------------------------------------------------------------------------------------

    // Returns true when he yielded (the AI stands down).
    bool HandleKnockdown()
    {
        _knockdownDue = false;
        DireMaulMoldar::Knockdown const kd = OnKnockdown(_broken, _risesLeft);
        Log("knockdown", Acore::StringFormat("result={} rises-left={} broken={}", KnockdownName(kd), _risesLeft,
            _broken ? 1 : 0));
        if (kd == DireMaulMoldar::Knockdown::Knee)
        {
            DropToKnee();
            return false;
        }
        if (kd == DireMaulMoldar::Knockdown::Yield && !_yieldRefused)
            return DoYield();
        // No rise left and the Door whole (a `.dbtest knee` past his rises, or a refused yield): the next hit kills.
        return false;
    }

    void DropToKnee()
    {
        --_risesLeft;
        CancelCharge("knee");
        CancelHandle(_bashZone);
        me->InterruptNonMeleeSpells(false);
        LowerDoorJudge();       // the Door lies open: every side hits the Door
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_STUNNED);
        me->SetStandState(UNIT_STAND_STATE_KNEEL);
        me->CastSpell(me, SPELL_KNEE, true);
        _onKnee = true;
        _kneeUntil = _now + Tune::kKneeMs;
        Log("knee", Acore::StringFormat("rises-left={} door={}/{}", _risesLeft, _door.Left(), _door.Max()));
    }

    void Rise()
    {
        _onKnee = false;
        me->RemoveAurasDueToSpell(SPELL_KNEE);
        me->SetStandState(UNIT_STAND_STATE_STAND);
        if (!Stunned())
            me->SetControlled(false, UNIT_STATE_STUNNED);
        me->SetHealth(std::min<uint32>(RiseHealth(me->GetMaxHealth(), 0), me->GetMaxHealth()));
        uint32 const held = _heldHeal;
        _heldHeal = 0;
        HealOver(held);
        ++_moxie;
        ApplyMoxie();
        Talk(_moxie == 1 ? YELL_RISE_FIRST : YELL_RISE_LATER);
        _chargeAt = std::max<uint64>(_chargeAt, _now + Tune::kChargeAfterRiseMs);    // rule 42
        _bashAt = std::max<uint64>(_bashAt, _now + Tune::kBashAfterRiseMs);
        if (!Stunned())
            RaiseDoorJudge(Tune::kDoorWarnMs);  // a pillar stun still running raises it at its end
        Log("rise", Acore::StringFormat("moxie={} rises-left={} held-heal={} health={}/{}", _moxie, _risesLeft, held,
            me->GetHealth(), me->GetMaxHealth()));
    }

    void ApplyMoxie()
    {
        if (!_moxie)
            return;
        uint32 const spell = _heroic ? SPELL_MOXIE_HEROIC : SPELL_MOXIE;
        Aura* aura = me->GetAura(spell);
        if (!aura)
            aura = me->AddAura(spell, me);
        if (aura && aura->GetStackAmount() != _moxie)
            aura->SetStackAmount(uint8(_moxie));
    }

    // GM7: the Door is broken and he is down: KT-DM's Yield (the instance's commit: credit, favor, chest).
    bool DoYield()
    {
        Talk(YELL_YIELD);
        CancelCharge("yield");
        YieldSpec spec;
        spec.why = "door-broken";
        spec.clearPlayerAuras = { SPELL_CHARGE_MARK };
        spec.summons = &summons;
        YieldResult const result = Yield(me, BOSS_MOLDAR, spec);
        Log("yield", Acore::StringFormat("result={}", YieldResultName(result)));
        if (result != YieldResult::Yielded)
        {
            _yieldRefused = true;   // the fight goes on to his death (no favor)
            return false;
        }
        StandDown();
        return true;
    }

    // After the yield: KT-DM ended his encounter and walks him to his throne spot; the rest of the fight's state goes
    // here (no registry call: the encounter is over).
    void StandDown()
    {
        _live.clear();
        _doorJudge = {};
        _bashZone = {};
        _lane = {};
        _bait = {};
        ResetFightState();
        _arena.Reset();
        events.Reset();
        scheduler.CancelAll();
        RemoveFightAuras();
        me->SetFullHealth();
        me->LoadEquipment(1, true);
    }

    // ---- GM3 the pillars --------------------------------------------------------------------------------------------

    uint32 StandingCount() const
    {
        uint32 n = 0;
        for (bool s : _standing)
            n += s ? 1 : 0;
        return n;
    }

    std::optional<uint32> NearestStandingPillar() const
    {
        std::optional<uint32> best;
        float bestD = 0.f;
        Vec2 const at = DungeonKit::PlaneOf(me);
        for (uint32 i = 0; i < Tune::kPillarCount; ++i)
        {
            if (!_standing[i])
                continue;
            float const d = DungeonKit::Distance(at, _pillarSpots[i]);
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    GameObject* PlaceObject(uint32 entry, Vec2 at)
    {
        float const z = GroundZ(me, at.x, at.y, kFloorZ);
        return me->SummonGameObject(entry, at.x, at.y, z, 0.f, 0.f, 0.f, 0.f, 0.f, 0, true, GO_SUMMON_TIMED_DESPAWN);
    }

    void RemoveObject(ObjectGuid& guid)
    {
        if (guid)
            if (GameObject* go = ObjectAccessor::GetGameObject(*me, guid))
                go->DespawnOrUnsummon();
        guid.Clear();
    }

    // All six stand (rubble gone); a pillar whose object vanished is placed again.
    void RestorePillars()
    {
        if (!me->IsInWorld())
            return;
        uint32 placed = 0;
        for (uint32 i = 0; i < Tune::kPillarCount; ++i)
        {
            RemoveObject(_rubble[i]);
            _standing[i] = true;
            if (_pillar[i] && ObjectAccessor::GetGameObject(*me, _pillar[i]))
                continue;
            _pillar[i].Clear();
            if (GameObject* go = PlaceObject(GO_PILLAR, _pillarSpots[i]))
            {
                _pillar[i] = go->GetGUID();
                ++placed;
            }
        }
        _pillarsDirty = false;
        if (placed)
            Log("pillars", Acore::StringFormat("placed={} standing={}", placed, StandingCount()));
    }

    // GM3: he ran into pillar `i`: stunned 4 s with the Door down, the pillar crumbles, the Door loses 15% next tick.
    void PillarImpact(uint32 i)
    {
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_STUNNED);
        me->CastSpell(me, SPELL_PILLAR_HIT_LOOK, true);
        me->CastSpell(me, SPELL_DAZED, true);
        _stunUntil = _now + Tune::kPillarStunMs;
        LowerDoorJudge();
        _standing[i] = false;
        RemoveObject(_pillar[i]);
        if (GameObject* go = PlaceObject(GO_RUBBLE, _pillarSpots[i]))
            _rubble[i] = go->GetGUID();
        _pillarLossDue = !_broken;
        Talk(YELL_PILLAR);
        Log("pillar", Acore::StringFormat("pillar={} at=({:.1f}, {:.1f}) standing={} door-loss={}", i + 1,
            _pillarSpots[i].x, _pillarSpots[i].y, StandingCount(), _broken ? 0 : _door.PillarLoss()));
    }

    void EndStun()
    {
        _stunUntil = 0;
        me->RemoveAurasDueToSpell(SPELL_DAZED);
        if (!_onKnee)
            me->SetControlled(false, UNIT_STATE_STUNNED);
        RaiseDoorJudge(Tune::kDoorWarnMs);
        _chargeAt = std::max<uint64>(_chargeAt, _now + Tune::kChargeAfterRiseMs);   // rule 42 after a long stop
        _bashAt = std::max<uint64>(_bashAt, _now + Tune::kBashAfterRiseMs);
        Log("stun-end", Acore::StringFormat("door={}/{}", _door.Left(), _door.Max()));
    }

    // ---- GM2 Shield Charge ------------------------------------------------------------------------------------------

    std::vector<Vec2> StandingSpots(std::array<bool, Tune::kPillarCount>& standing) const
    {
        standing = _standing;
        return std::vector<Vec2>(_pillarSpots.begin(), _pillarSpots.end());
    }

    // A random player of the fight other than his target and the players this chain already charged, within range.
    Player* PickMark() const
    {
        std::vector<Player*> pool;
        Unit const* victim = me->GetVictim();
        for (Player* player : FightPlayers())
            if (player != victim && !_chainUsed.count(player->GetGUID())
                && me->GetExactDist2d(player) <= Tune::kMarkRangeYd)
                pool.push_back(player);
        if (pool.empty())
            return nullptr;
        return pool[urand(0, uint32(pool.size() - 1))];
    }

    bool StartChain()
    {
        _chainUsed.clear();
        _chainLeft = ChainLength(_heroic, _moxie);
        _chainIndex = 0;
        if (!Mark(Tune::kChargeMarkMs))
        {
            _chainLeft = 0;
            _chargeAt = _now + Tune::kRetryMs;  // rule 15: nobody to mark (a lone tank): try again in 1 s
            return false;
        }
        _chargeAt = NextDue(_chargeAt, ChargePeriodMs(_moxie), _now);
        Talk(YELL_CHARGE);
        return true;
    }

    // The mark and its registry shapes: the lane (him to the marked player, live) for everyone else, and the marked
    // player's bait behind a standing pillar (BM-D3 geometric Hide, F56).
    bool Mark(uint32 warnMs)
    {
        Player* target = PickMark();
        if (!target)
            return false;
        --_chainLeft;
        _chainUsed.insert(target->GetGUID());
        _markTarget = target->GetGUID();
        _markSpot = DungeonKit::PlaneOf(target);
        me->CastSpell(target, SPELL_CHARGE_MARK, true);
        uint32 const tag = _chainIndex ? kTagChargeChain : kTagCharge;

        BossMechanics::Eligibility others;
        others.excludeAuras = { SPELL_CHARGE_MARK };
        MechanicRef lane = Mechanic::Line(me, BossMechanics::Anchor(me), BossMechanics::Anchor(target),
            Tune::kLaneWidthYd, Ms(warnMs));
        lane.Eligible(others).Tag(tag).Within(_bounds);
        _lane = lane.Handle();
        Track(_lane);

        BossMechanics::HideSpec hide{ BossMechanics::Anchor(me) };
        hide.Geometric().Range(Tune::kMarkRangeYd + 10.f);
        for (uint32 i = 0; i < Tune::kPillarCount; ++i)
            if (_standing[i])
                hide.Blocker(_pillar[i], Position(_pillarSpots[i].x, _pillarSpots[i].y, kFloorZ, 0.f),
                    Tune::kPillarRadiusYd);
        if (!hide.blockers.empty())
        {
            BossMechanics::Eligibility marked;
            marked.carriers = { target->GetGUID() };
            MechanicRef bait = Mechanic::Hide(me, hide, Ms(warnMs));
            bait.Eligible(marked).Tag(kTagBait).Within(_bounds);
            _bait = bait.Handle();
            Track(_bait);
        }
        _stage = ChargeStage::Marked;
        _fireAt = _now + warnMs;
        Log("charge-mark", Acore::StringFormat("chain={}/{} target={} warn={} tag={} bait-pillars={}",
            _chainIndex + 1, _chainIndex + 1 + _chainLeft, target->GetName(), warnMs, tag, hide.blockers.size()));
        return true;
    }

    void UpdateCharge()
    {
        switch (_stage)
        {
            case ChargeStage::Marked:
                if (Player* target = ObjectAccessor::GetPlayer(*me, _markTarget))
                    if (CountsAsPlayer(target))
                        _markSpot = DungeonKit::PlaneOf(target);
                if (_now >= _fireAt)
                    FireCharge();
                break;
            case ChargeStage::Running:
                if (_now >= _arriveAt)
                    Arrive();
                break;
            case ChargeStage::Holding:
                if (_now >= _holdUntil)
                    EndHold();
                else
                    me->SetFacingTo(_holdFacing);
                break;
            default:
                break;
        }
    }

    // The charge: the lane from him to the marked player's spot now, cut short at the first standing pillar on it.
    // Everyone in the lane he runs (to where he stops) is hit and knocked 8 yd out of it (validated onto the floor).
    void FireCharge()
    {
        CancelHandle(_lane);
        CancelHandle(_bait);
        if (Player* target = ObjectAccessor::GetPlayer(*me, _markTarget))
            target->RemoveAurasDueToSpell(SPELL_CHARGE_MARK, me->GetGUID());
        Vec2 const from = DungeonKit::PlaneOf(me);
        Vec2 const to = _markSpot;
        if (DungeonKit::Distance(from, to) < Tune::kLaneMinYd)
        {
            Log("charge-short", Acore::StringFormat("length={:.1f}", DungeonKit::Distance(from, to)));
            ChainOn();
            return;
        }
        std::array<bool, Tune::kPillarCount> standing{};
        std::vector<Vec2> const spots = StandingSpots(standing);
        std::span<bool const> const standingSpan(standing.data(), standing.size());
        std::optional<uint32> const pillar = FirstPillarOnLane(from, to, spots, standingSpan, Tune::kPillarRadiusYd,
            Tune::kLaneWidthYd * 0.5f);
        std::optional<Vec2> const pillarAt = pillar ? std::optional<Vec2>(_pillarSpots[*pillar]) : std::nullopt;
        float const facing = DungeonKit::BearingTo(from, to);
        Vec2 stop = ChargeStop(from, to, pillarAt, Tune::kPillarRadiusYd);
        // Rule 44 (RB-68): he never leaves his pit; a stop past its box is pulled back along the lane.
        for (uint32 step = 0; step < 200 && !_room.Contains(stop, me->GetPositionZ()); ++step)
            stop = DungeonKit::Advance(stop, facing + kPi, 0.5f);
        float const pct = Tune::kChargePct(_heroic);
        std::vector<Vec2> const floor = FloorPolygon();

        uint32 hit = 0;
        uint32 knocked = 0;
        for (Player* player : FightPlayers())
        {
            Vec2 const p = DungeonKit::PlaneOf(player);
            if (!InLane(from, stop, Tune::kLaneWidthYd, p))
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            me->CastCustomSpell(player, SPELL_CHARGE_HIT, &amount, nullptr, nullptr, true);
            ++hit;
            if (std::optional<Knockback> kb = PlanKnockback(from, stop, p, spots, standingSpan, floor,
                Tune::kPillarRadiusYd))
            {
                player->KnockbackFrom(kb->source.x, kb->source.y,
                    DungeonKit::PushSpeedXY(kb->distance, Tune::kKnockbackSpeedZ), Tune::kKnockbackSpeedZ);
                ++knocked;
            }
        }

        float const length = DungeonKit::Distance(from, stop);
        Position const end(stop.x, stop.y, GroundZ(me, stop.x, stop.y, me->GetPositionZ()), facing);
        if (length >= 0.5f)
            ChargeLater(me, end, 0);
        else
            me->SetFacingTo(facing);
        _holdFacing = facing;
        _pillarHit = pillar;
        _stage = ChargeStage::Running;
        _arriveAt = _now + Court::ChargeMs(length) + 100;
        ++_chainIndex;
        Log("charge", Acore::StringFormat("chain={} length={:.1f} pillar={} hit={} knocked={} pct={:.0f} tag={}",
            _chainIndex, length, pillar ? int32(*pillar + 1) : 0, hit, knocked, pct,
            _chainIndex > 1 ? kTagChargeChain : kTagCharge));
    }

    void Arrive()
    {
        if (_pillarHit)
        {
            uint32 const i = *_pillarHit;
            _pillarHit.reset();
            _stage = ChargeStage::Idle;
            _chainLeft = 0;     // GM3: a pillar ends the chain
            PillarImpact(i);
            return;
        }
        ChainOn();
    }

    // Heroic Battering Ram: the next charge at a new player 1.5 s on; else (or on normal) he holds the Door.
    void ChainOn()
    {
        if (_chainLeft && Mark(Tune::kChainGapMs))
            return;
        _chainLeft = 0;
        StartHold();
    }

    // GM2: he holds the Door down the lane for 3 s (rooted, facing the lane; the bot tank does not walk round him).
    void StartHold()
    {
        _stage = ChargeStage::Holding;
        _holdUntil = _now + Tune::kHoldDoorMs;
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_ROOT);
        me->SetTarget(ObjectGuid::Empty);
        me->SetFacingTo(_holdFacing);
        Mechanic::HoldTankFacing(me, nullptr, Ms(Tune::kHoldDoorMs));
        Log("charge-hold", Acore::StringFormat("facing={:.2f} for={} tag={}", _holdFacing, Tune::kHoldDoorMs,
            kTagHoldFacing));
    }

    void EndHold()
    {
        _stage = ChargeStage::Idle;
        me->SetControlled(false, UNIT_STATE_ROOT);
        if (Unit* victim = me->GetVictim())
            me->SetTarget(victim->GetGUID());
    }

    // A charge stopped where it stands (a knee, the yield, a reset); safe at any stage.
    void CancelCharge(char const* why)
    {
        if (_stage == ChargeStage::Idle)
            return;
        CancelHandle(_lane);
        CancelHandle(_bait);
        if (Player* target = ObjectAccessor::GetPlayer(*me, _markTarget))
            target->RemoveAurasDueToSpell(SPELL_CHARGE_MARK, me->GetGUID());
        if (_stage == ChargeStage::Holding)
            EndHold();
        _stage = ChargeStage::Idle;
        _chainLeft = 0;
        _pillarHit.reset();
        Log("charge-cancel", Acore::StringFormat("why={}", why));
    }

    // ---- GM4 Shield Bash --------------------------------------------------------------------------------------------

    bool StartBash()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        if (me->CastSpell(victim, SPELL_BASH_CAST, false) != SPELL_CAST_OK)
        {
            _bashAt = _now + Tune::kRetryMs;    // rule 15
            return false;
        }
        _bashAt = NextDue(_bashAt, Tune::kBashEveryMs, _now);
        float const pct = Tune::kBashPct(_heroic);
        MechanicRef cone = Mechanic::Cone(me, me, Tune::kBashArcDeg, Tune::kBashRadiusYd, Ms(Tune::kBashCastMs));
        cone.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_BASH_HIT)
            .Rider(_heroic ? SPELL_BASH_LOCK_HEROIC : SPELL_BASH_LOCK).Tag(kTagShieldBash).Within(_bounds);
        _bashZone = cone.Handle();
        Track(_bashZone);
        Log("bash", Acore::StringFormat("pct={:.0f} lock={} tag={}", pct, Tune::kBashLockMs(_heroic),
            kTagShieldBash));
        return true;
    }

    // ---- upkeep -----------------------------------------------------------------------------------------------------

    // Rule 25: the Door's bar and his auras each second (a stat update may reset the bar; a dispel takes nothing:
    // the auras are NO_IMMUNITIES and undispellable, but a missing one is put back).
    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        if (_meter.Active())
            _meter.Reassert(me);
        ApplyMoxie();
        if (_broken)
        {
            uint32 const frenzy = _heroic ? SPELL_DOOR_FRENZY_HEROIC : SPELL_DOOR_FRENZY;
            if (!me->HasAura(frenzy))
                me->CastSpell(me, frenzy, true);
        }
        else if (!me->HasAura(SPELL_THE_DOOR))
            me->CastSpell(me, SPELL_THE_DOOR, true);
    }

    void UpdateIdle(uint32 diff)
    {
        if (!me->IsAlive() || _engaged)
            return;
        _idleMs += diff;
        if (!_pillarsDirty && _idleMs < kPillarPollMs)
            return;
        _idleMs = 0;
        bool missing = _pillarsDirty;
        for (uint32 i = 0; i < Tune::kPillarCount && !missing; ++i)
            missing = !_pillar[i] || !ObjectAccessor::GetGameObject(*me, _pillar[i]);
        if (missing)
            RestorePillars();
    }

    // ---- bookkeeping, cleanup ---------------------------------------------------------------------------------------

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    void CancelHandle(MechanicHandle& handle)
    {
        if (handle)
            Mechanic::Cancel(me, handle);
        handle = {};
    }

    std::string Until(uint64 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    void Log(char const* mechanic, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={:.1f}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), float(_now) / 1000.f));
    }

    void RemoveFightAuras()
    {
        for (uint32 spell : { uint32(SPELL_MOXIE), uint32(SPELL_MOXIE_HEROIC), uint32(SPELL_DOOR_FRENZY),
            uint32(SPELL_DOOR_FRENZY_HEROIC), uint32(SPELL_DOOR_OVERHEAL), uint32(SPELL_KNEE), uint32(SPELL_DAZED),
            uint32(SPELL_THE_DOOR) })
            me->RemoveAurasDueToSpell(spell);
    }

    void ResetFightState()
    {
        if (_meter.Active())
            _meter.End(me);
        if (me->HasUnitState(UNIT_STATE_STUNNED))
            me->SetControlled(false, UNIT_STATE_STUNNED);
        if (me->HasUnitState(UNIT_STATE_ROOT))
            me->SetControlled(false, UNIT_STATE_ROOT);
        if (me->IsAlive())
            me->SetStandState(UNIT_STAND_STATE_STAND);
        _engaged = false;
        _stage = ChargeStage::Idle;
        _markTarget.Clear();
        _chainUsed.clear();
        _chainLeft = 0;
        _chainIndex = 0;
        _pillarHit.reset();
        _now = 0;
        _chargeAt = 0;
        _bashAt = 0;
        _strikeAt = 0;
        _fireAt = 0;
        _arriveAt = 0;
        _holdUntil = 0;
        _stunUntil = 0;
        _kneeUntil = 0;
        _reassertMs = 0;
        _doorPending = 0;
        _heldHeal = 0;
        _risesLeft = 0;
        _moxie = 0;
        _onKnee = false;
        _broken = false;
        _knockdownDue = false;
        _pillarLossDue = false;
        _yieldRefused = false;
        _door.Begin(0);
    }

    // RB-1: everything of the pull in one place: the registry handles, the mark on every player, his bar and his
    // auras, the stun, root and kneel, the Door's bar, the clocks, counters and latches, the leash. Safe twice. The
    // pillars stand again at the next idle tick (_pillarsDirty, set by Reset and the evade).
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        CancelHandle(_doorJudge);
        _bashZone = {};
        _lane = {};
        _bait = {};
        summons.DespawnAll();
        if (me->IsAlive())
            me->InterruptNonMeleeSpells(false);
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_CHARGE_MARK))
                    {
                        player->RemoveAurasDueToSpell(SPELL_CHARGE_MARK);
                        ++cleared;
                    }
        ResetFightState();
        RemoveFightAuras();
        _arena.Reset();
        if (was || cleared)
            Log("cleanup", Acore::StringFormat("why={} players-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::PowerMeter _meter;
    DoorLedger _door;
    std::array<Vec2, Tune::kPillarCount> _pillarSpots{};
    std::array<bool, Tune::kPillarCount> _standing{};
    std::array<ObjectGuid, Tune::kPillarCount> _pillar{};
    std::array<ObjectGuid, Tune::kPillarCount> _rubble{};
    std::vector<MechanicHandle> _live;
    MechanicHandle _doorJudge;
    MechanicHandle _bashZone;
    MechanicHandle _lane;
    MechanicHandle _bait;
    GuidSet _chainUsed;
    ObjectGuid _markTarget;
    Vec2 _markSpot;
    std::optional<uint32> _pillarHit;
    ChargeStage _stage = ChargeStage::Idle;
    float _holdFacing = 0.f;
    uint64 _now = 0;
    uint64 _chargeAt = 0;
    uint64 _bashAt = 0;
    uint64 _strikeAt = 0;
    uint64 _fireAt = 0;
    uint64 _arriveAt = 0;
    uint64 _holdUntil = 0;
    uint64 _stunUntil = 0;
    uint64 _kneeUntil = 0;
    uint32 _reassertMs = 0;
    uint32 _idleMs = 0;
    uint32 _doorPending = 0;
    uint32 _heldHeal = 0;
    uint32 _risesLeft = 0;
    uint32 _moxie = 0;
    uint32 _chainLeft = 0;
    uint32 _chainIndex = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _onKnee = false;
    bool _broken = false;
    bool _knockdownDue = false;
    bool _pillarLossDue = false;
    bool _pillarsDirty = true;
    bool _yieldRefused = false;
};

namespace
{
    boss_guard_moldar_rework* MoldarAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_MOLDAR);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_guard_moldar_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Guard Mol'dar is not running boss_guard_moldar_rework (check the "
                "ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_guard_moldar_rework* ai = MoldarAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("{}", "Guard Mol'dar is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("moldar {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_MOLDAR, BOSS_MOLDAR);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_guard_moldar_rework* ai = MoldarAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("moldar: {}", ai->DescribeState());
        return true;
    }

    bool HandlePillars(ChatHandler* handler)
    {
        boss_guard_moldar_rework* ai = MoldarAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("moldar pillars: {}", ai->DescribePillars());
        return true;
    }

    bool HandleCharge(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CHARGE, "charge"); }
    bool HandleBash(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BASH, "bash"); }
    bool HandlePillar(ChatHandler* handler) { return Fire(handler, ACTION_TEST_PILLAR, "pillar"); }
    bool HandleKnee(ChatHandler* handler) { return Fire(handler, ACTION_TEST_KNEE, "knee"); }
    bool HandleDoor(ChatHandler* handler) { return Fire(handler, ACTION_TEST_DOOR, "door"); }
    bool HandleBreak(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BREAK, "break"); }

    ChatCommandTable const& MoldarTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "charge",   HandleCharge,   SEC_GAMEMASTER, Console::No },
            { "bash",     HandleBash,     SEC_GAMEMASTER, Console::No },
            { "pillar",   HandlePillar,   SEC_GAMEMASTER, Console::No },
            { "knee",     HandleKnee,     SEC_GAMEMASTER, Console::No },
            { "door",     HandleDoor,     SEC_GAMEMASTER, Console::No },
            { "break",    HandleBreak,    SEC_GAMEMASTER, Console::No },
            { "pillars",  HandlePillars,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_guard_moldar_rework()
{
    RegisterDungeonReworkCreatureAI(boss_guard_moldar_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss(kKey, MoldarTestCommands());
    DireMaulHenchmen::RegisterHenchmanMove(DireMaulHenchmen::MOVE_MOLDAR_LANE, MoldarLaneMove);
    DireMaulHenchmen::RegisterHenchmanMove(DireMaulHenchmen::MOVE_MOLDAR_DOOR, MoldarDoorMove);
}

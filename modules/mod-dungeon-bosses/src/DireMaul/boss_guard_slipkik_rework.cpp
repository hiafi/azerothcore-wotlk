/*
 * mod-dungeon-bosses, Dire Maul D13: Guard Slip'kik (14323), "The Trapper" (hub rulings 80-84, 104, 105, 108, 112, 119,
 * 121). Build spec docs/dungeons/dire-maul-3-north.md "Guard Slip'kik" (GS1-GS13, Build spec 888-951) and the favor
 * frame (north doc 45-84); handoff section 3.5 D13 digest, 3.6, 3.8 (his hall, NAVMESH North 4) and section 10. Bound
 * by apps/dbc-tools source/npcs/dire_maul/guard_slipkik.py (SmartAI off; rev_guard_slipkik_dire_maul.sql drops his
 * fifteen SmartAI rows and the Broken Trap's freeze). Pure rules: SlipkikLogic.h. Da Court's web:
 * slipkik_court_move.cpp (registered here through RegisterSlipkikCourtMove()).
 *
 * The fight:
 *   GS1  Ice Trap: from 6 s, every 8 s (heroic 6 s), a trap 5 yd behind a random player on the hall floor (the tank
 *        included), on the side away from him (turned up to 90 degrees to stay on the floor and clear of standing
 *        traps). A registry Mine, 4 yd, armed after 2 s: 30% / 40% and the 6 s root (Magic). "Watch your feet. Heh."
 *        on every third throw.
 *   GS2  heroic Three Kinds, thrown Ice, Fire, Spring in turn: Fire 40% and a 6 yd patch for 20 s (20% a second, a
 *        lingering Zone on a stalker, rule 31); Spring 30% and thrown 20 yd the way the player was moving.
 *   GS3  heroic Tripwires: an armed trap is joined to the nearest armed trap within 25 yd by a 1 yd persistent Line (no
 *        registry damage; the script judges every 250 ms). Crossing one, on foot, thrown or dragged, springs both
 *        traps on that player.
 *   GS4  Shield Charge: from 10 s, every 14 s: a 2 s mark on a random player at least 4 yd away and a 6 yd lane to
 *        their spot, 50% / 70%; he charges down it and every player hit is thrown 15 yd on down the lane. Traps and
 *        wires on a throw's path are sprung on the player (a Spring trap sprung in the air throws nobody again).
 *   GS5  Yank: from 16 s, every 18 s: the farthest player (no stick) gets a 1.5 s bar and a line, then is dragged to
 *        2.5 yd in front of him for 20% / 30%; traps and wires on the drag are sprung on them. Between Yanks the
 *        farthest player (3 yd stick, re-picked every second) carries BM-D3's standing clear line (tag 582).
 *   GS6  Gotcha: a player frozen by one of his Ice Traps: he leaves the tank (taunt immune until it lands), walks to
 *        them and, if they are still frozen when he arrives, winds up 3 s: 4 yd on the spot, 60% / 90%. One per frozen
 *        player, in order; a walk that has not arrived after 8 s gives up. A root dispelled mid-walk does not end
 *        the walk (GS9 can still catch him); only the blow on arrival is skipped (F-1e, R-1-N Q2).
 *   GS7  Take a trap apart: a human's 3 s use of an armed trap (the kit's job object; bots never, ruling 105): the trap
 *        and its wires are gone and the player gains one Trap Parts (lost on death) while the favor is open.
 *   GS8  Knot's repair: a carrier within 6 yd of Knot hands the parts over (A Broken Trap turned in counts as one,
 *        SetData 1 1 from the Broken Trap's quest row). At three the Broken Trap becomes the Fixed Trap.
 *   GS9  Caught: a Gotcha walk that enters the Fixed Trap (4 yd) stops him: frozen 6 s (SetControlled, rule 8; the
 *        look 218160), "Doh!", the Gotcha dropped. The Fixed Trap is spent (the Broken Trap is back). A walk that
 *        starts inside the circle (parked on it) does not catch him (F-1e, R-1-N Q3).
 *   GS10 Frenzy for the rest of the fight when the ice ends (218161 / heroic 218162).
 *   GS11 The yield: caught above 10%, at 10% he yields (KT-DM's Yield). Otherwise he fights to his death.
 *   GS12 Strike 15580 on the tank every 5 to 8 s.
 *   GS13 Around the Fixed Trap: outside a Gotcha walk, when his line to his victim passes within 6 yd of the Fixed Trap
 *        he walks to a point 7 yd beside it first (F66). Fallback: standing in it does nothing; "Slip'kik know where he
 *        step." (at most every 30 s).
 *
 * Every firing logs one INFO line "dire-maul-build slipkik <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul slipkik
 * info|state|trap|charge|yank|part|catch|yield|web` fires one on demand.
 *
 * Cooldown API sites: none (every timer is the fight's own clock).
 * Mirrored code (AGENTS.md credit rule): none (the stock fight was fifteen SmartAI rows; the gossip buff keeps the
 * stock row 14's cast of 22820).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitObjectJobs.h"
#include "GameObject.h"
#include "HenchmanMoves.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicClearLine.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SlipkikLogic.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulSlipkik;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DireMaulHenchmen::HenchmanMoveArgs;
using DungeonKit::IsHeroicMap;

// Da Court (slipkik_court_move.cpp; HenchmanMoves.h declarations are a shared-file request in the D13 report).
void RegisterSlipkikCourtMove();
void SlipkikCourtCancel(Creature* owner);

namespace
{
    char constexpr kKey[] = "slipkik";
    uint32 constexpr kChargePointId = 0x534B0001;   // "SK" 1: MovementInform for the Shield Charge
    uint32 constexpr kGotchaPointId = 0x534B0002;   // the Gotcha walk
    uint32 constexpr kDetourPointId = 0x534B0003;   // GS13 the point beside the Fixed Trap
    uint32 constexpr kHiddenPhase = 0x40000000;     // the Broken Trap's phase while the Fixed Trap stands
    uint32 constexpr kWireLifeMs = 600000;          // a wire lasts until one of its traps goes (canceled then)
    uint32 constexpr kTrapObjectLifeSec = 600;      // a trap object's own despawn (the script removes it first)
    uint32 constexpr kFixedTrapLifeSec = 3600;
    uint32 constexpr kDetourGiveUpMs = 4000;
    uint32 constexpr kKnowStepGapMs = 30000;
    float constexpr kThrowFlightSec = 0.6f;         // a Charge or Spring throw's flight
    float constexpr kThrowMinYd = 0.5f;
    float constexpr kYankSpeedZ = 3.f;
    float constexpr kKnotSearchYd = 200.f;
    float constexpr kHallEdgeYd = 2.f;              // a player this far past the hall box still counts as in it
    float constexpr kColumnKeepOutYd = 8.3f;        // the column's footprint as the bots' keep-out circle
    float constexpr kColumnX = 488.6f;
    float constexpr kColumnY = 591.0f;
    float constexpr kGotchaArriveSlackYd = 1.5f;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    bool InHall(WorldObject const* o)
    {
        float const x = o->GetPositionX();
        float const y = o->GetPositionY();
        float const z = o->GetPositionZ();
        return z >= kHallZMin && z <= kHallZMax && x >= kHallMinX - kHallEdgeYd && x <= kHallMaxX + kHallEdgeYd
            && y >= kHallMinY - kHallEdgeYd && y <= kHallMaxY + kHallEdgeYd;
    }

    template <class T>
    void Shuffle(std::vector<T>& v)
    {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        std::shuffle(v.begin(), v.end(), rng);
    }

    // The bots' hard bounds: the hall box with its z band, the column kept out.
    BossMechanics::SpotBounds const& HallBounds()
    {
        static BossMechanics::SpotBounds const bounds = []()
        {
            BossMechanics::SpotBounds b;
            std::vector<Position> points;
            for (Vec2 const& p : HallPolygon())
                points.emplace_back(p.x, p.y, kFloorZ, 0.f);
            b.Polygon(std::move(points), kHallZMin, kHallZMax);
            BossMechanics::SpotBounds::KeepOutCircle column;
            column.center = Position(kColumnX, kColumnY, kFloorZ, 0.f);
            column.radius = kColumnKeepOutYd;
            b.keepOut.push_back(column);
            return b;
        }();
        return bounds;
    }

    BossMechanics::Color ColorOf(TrapKind kind)
    {
        switch (kind)
        {
            case TrapKind::Fire: return BossMechanics::Color::Red;
            case TrapKind::Spring: return BossMechanics::Color::Yellow;
            default: return BossMechanics::Color::Blue;
        }
    }

    uint32 MineSpellOf(TrapKind kind)
    {
        switch (kind)
        {
            case TrapKind::Fire: return SPELL_FIRE_TRAP_HIT;
            case TrapKind::Spring: return SPELL_SPRING_TRAP_HIT;
            default: return SPELL_ICE_TRAP_HIT;
        }
    }

    uint32 ScriptSpellOf(TrapKind kind)
    {
        switch (kind)
        {
            case TrapKind::Fire: return SPELL_FIRE_SCRIPT_HIT;
            case TrapKind::Spring: return SPELL_SPRING_SCRIPT_HIT;
            default: return SPELL_ICE_SCRIPT_HIT;
        }
    }

    char const* KindName(TrapKind kind)
    {
        switch (kind)
        {
            case TrapKind::Fire: return "fire";
            case TrapKind::Spring: return "spring";
            default: return "ice";
        }
    }

    // A mine that went off (queued from its OnResolve: never touch the registry inside its callback, rule 11).
    struct Trip
    {
        uint32 trap = 0;
        std::vector<ObjectGuid> hits;
    };
}

// ---------------------------------------------------------------------------------------------------------------------
// Guard Slip'kik (14323): the fight (GS1-GS13) and, once yielded, his stock gossip buff.
struct boss_guard_slipkik_rework : public BossAI
{
    enum class Phase : uint8
    {
        Fight,      // he fights the tank (detours round the Fixed Trap)
        ChargeMark, // the 2 s mark
        Charging,
        YankMark,   // the 1.5 s bar
        GotchaWalk,
        GotchaCast,
        Caught,
    };

    struct Trap
    {
        uint32 id = 0;
        TrapKind kind = TrapKind::Ice;
        Vec2 at;
        float z = 0.f;
        ObjectGuid go;
        MechanicHandle mine;
        uint32 job = 0;
        uint64 armAt = 0;
        bool armed = false;
        bool gone = false;
    };

    struct Wire
    {
        uint32 id = 0;
        uint32 a = 0;
        uint32 b = 0;
        MechanicHandle line;
        bool gone = false;
    };

    struct PendingRoot
    {
        ObjectGuid player;
        uint64 at = 0;
    };

    explicit boss_guard_slipkik_rework(Creature* creature)
        : BossAI(creature, BOSS_SLIPKIK), _arena(SlipkikHallArena(), LeashOptions(kKey)),
          _trips(std::make_shared<std::vector<Trip>>()), _thrown(std::make_shared<std::vector<ObjectGuid>>())
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        if (IsYielded(me))
            return;     // KT-DM: a yielded henchman's AI changes nothing
        _Reset();
        Cleanup();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        if (IsYielded(me))
            return;
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_SLIPKIK;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        _trapAt = Tune::kTrapFirstMs;
        _chargeAt = Tune::kChargeFirstMs;
        _yankAt = Tune::kYankFirstMs;
        _strikeAt = urand(Tune::kStrikeFirstMinMs, Tune::kStrikeFirstMaxMs);
        Talk(YELL_AGGRO);
        if (Creature* knot = Knot())
            sCreatureTextMgr->SendChat(knot, KNOT_YELL_PULL);
        OnBossPull(me, kKey);
        Log("favor-open", Acore::StringFormat("parts={} quest-part={}", _ledger.Parts(), _questPart ? 1 : 0));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        if (IsYielded(me))
            return;
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_DEATH);
        Log("death", Acore::StringFormat("throws={} stepped={} sprung={} charges={} yanks={} gotchas={} disarms={} "
            "parts={} caught={} killer={}", _throws, _stepped, _scriptSprung, _charges, _yanks, _gotchas, _disarms,
            _ledger.Parts(), _ledger.Caught() ? 1 : 0, killer ? killer->GetName() : "none"));
        SlipkikCourtCancel(me);
        Cleanup();
        BossAI::JustDied(killer);
    }

    // A Broken Trap turned in (quest 1193; its GO SmartAI row 0 sets data 1 1 on him): one Trap Part for the instance.
    void SetData(uint32 type, uint32 data) override
    {
        if (type != 1 || data != 1 || _questPart || IsYielded(me))
            return;
        _questPart = true;
        bool const repair = _ledger.AddPart(1);
        Log("quest-part", Acore::StringFormat("parts={}/{}", _ledger.Parts(), Tune::kPartsNeeded));
        if (repair)
            Repair();
    }

    // GS11: the hit that takes him to 10% after he was caught is clamped to the line; the yield runs next tick.
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageTaken(attacker, damage, type, mask);
        if (IsYielded(me))
        {
            damage = 0;
            return;
        }
        if (!me->IsEngaged() || !damage)
            return;
        uint32 const line = uint32(std::ceil(float(me->GetMaxHealth()) * Tune::kYieldPct / 100.f));
        float const after = me->GetHealth() > damage
            ? float(me->GetHealth() - damage) * 100.f / float(me->GetMaxHealth()) : 0.f;
        if (_yieldNow || _ledger.YieldsAt(after))
        {
            damage = me->GetHealth() > line ? std::min(damage, me->GetHealth() - line) : 0;
            if (!_yieldNow)
                Log("yield-due", Acore::StringFormat("after={:.1f}", after));
            _yieldNow = true;
        }
        else if (!_favorLostLogged && after <= Tune::kYieldPct)
        {
            _favorLostLogged = true;
            Log("yield-lost", Acore::StringFormat("caught={} parts={}", _ledger.Caught() ? 1 : 0, _ledger.Parts()));
        }
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        BossAI::MovementInform(type, id);
        if (type != POINT_MOTION_TYPE)
            return;
        if (id == kChargePointId && _phase == Phase::Charging)
            ResumeFight();
        else if (id == kGotchaPointId && _phase == Phase::GotchaWalk)
            _gotchaArrived = true;
        else if (id == kDetourPointId && _detouring)
            EndDetour("arrived");
    }

    // His stock gossip, once yielded: Slip'kik's Savvy 22820 (the stock SmartAI row 14; the menu's conditions stay).
    void sGossipSelect(Player* player, uint32 menuId, uint32 gossipListId) override
    {
        if (!player || !IsYielded(me) || menuId != kStockGossipMenu || gossipListId != 0)
            return;
        me->CastSpell(player, SPELL_STOCK_SAVVY, true);
        CloseGossipMenuFor(player);
    }

    void UpdateAI(uint32 diff) override
    {
        DireMaulRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (IsYielded(me))
        {
            YieldedTick(me);
            return;
        }
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (_yieldNow && TryYield())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his hall, or nobody in it for 10 s: evading

        _jobs.Update(me, diff);
        ArmTraps();
        HandleTrips();
        HandleThrown();
        HandlePendingRoots();
        if (_clockMs >= _pollAt)
        {
            _pollAt = _clockMs + Tune::kPollMs;
            PollPlayers();
        }

        // GS1 / GS2: the throws go on in every phase but Caught (rule 11: NextDue, never twice at once).
        if (_phase != Phase::Caught && _clockMs >= _trapAt)
        {
            ThrowTrap(false);
            _trapAt = NextDue(_trapAt, Tune::kTrapEveryMs(_heroic), _clockMs);
        }

        switch (_phase)
        {
            case Phase::Fight:
                UpdateFight();
                break;
            case Phase::ChargeMark:
                if (_clockMs >= _phaseAt)
                    LaunchCharge();
                break;
            case Phase::Charging:
                if (_clockMs >= _phaseAt)
                    ResumeFight();  // a charge that never reported its end (blocked)
                break;
            case Phase::YankMark:
                if (_clockMs >= _phaseAt)
                    Drag();
                break;
            case Phase::GotchaWalk:
                UpdateGotchaWalk();
                break;
            case Phase::GotchaCast:
                if (_clockMs >= _phaseAt)
                    EndGotcha("landed");
                break;
            case Phase::Caught:
                if (_clockMs >= _phaseAt)
                    EndCaught();
                break;
        }

        if (_phase != Phase::YankMark && _clockMs >= _yankLineAt)
        {
            _yankLineAt = _clockMs + Tune::kYankRepickMs;
            UpdateYankLine();
        }
        PurgeGone();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight phase: Gotcha first, then the Charge, then the Yank; Strike and the melee; GS13
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateFight()
    {
        if (!_gotchaQueue.empty() && StartGotcha())
            return;
        if (_clockMs >= _chargeAt)
        {
            _chargeAt = NextDue(_chargeAt, Tune::kChargeEveryMs, _clockMs);
            if (StartCharge())
                return;
            _chargeAt = _clockMs + Tune::kRetryMs;     // rule 15: nobody to mark; try again in 1 s
        }
        if (_clockMs >= _yankAt)
        {
            _yankAt = NextDue(_yankAt, Tune::kYankEveryMs, _clockMs);
            if (StartYank())
                return;
            _yankAt = _clockMs + Tune::kRetryMs;
        }
        UpdateDetour();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        Unit* victim = me->GetVictim();
        if (victim && _clockMs >= _strikeAt && me->IsWithinMeleeRange(victim))
        {
            me->CastSpell(victim, SPELL_STOCK_STRIKE, false);
            _strikeAt = _clockMs + urand(Tune::kStrikeEveryMinMs, Tune::kStrikeEveryMaxMs);
            return;
        }
        DoMeleeAttackIfReady();
    }

    // Back to the tank after a Charge, a Yank, a Gotcha or the ice.
    void ResumeFight()
    {
        _phase = Phase::Fight;
        SetTauntImmune(false);
        me->SetCombatMovement(true);
        if (Unit* victim = me->GetVictim())
        {
            me->GetMotionMaster()->Clear();
            me->GetMotionMaster()->MoveChase(victim);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS1 / GS2 / GS3 traps
    // ----------------------------------------------------------------------------------------------------------------

    bool ThrowTrap(bool forced)
    {
        std::vector<Vec2> standing;
        for (Trap const& t : _traps)
            if (!t.gone)
                standing.push_back(t.at);
        if (standing.size() >= Tune::kTrapCeiling)
        {
            if (!_ceilingLogged)
            {
                _ceilingLogged = true;
                Log("trap-ceiling", Acore::StringFormat("standing={}", standing.size()));
            }
            return false;
        }
        std::vector<Player*> players = HallPlayers();
        Shuffle(players);
        Vec2 const boss = DungeonKit::PlaneOf(me);
        Player* target = nullptr;
        std::optional<Vec2> spot;
        for (Player* player : players)
        {
            spot = TrapSpotBehind(boss, DungeonKit::PlaneOf(player), standing);
            if (spot)
            {
                target = player;
                break;
            }
        }
        if (!spot)
        {
            Log("trap-none", Acore::StringFormat("players={} standing={}", players.size(), standing.size()));
            return false;
        }

        TrapKind const kind = KindOfThrow(_throws, _heroic);
        float const pct = TrapPct(kind, _heroic);
        Trap trap;
        trap.id = _nextTrapId++;
        trap.kind = kind;
        trap.at = *spot;
        trap.z = FloorZ(*spot);
        trap.armAt = _clockMs + Tune::kTrapArmMs;
        if (GameObject* go = me->SummonGameObject(TrapObjectOf(kind), trap.at.x, trap.at.y, trap.z,
            frand(0.f, kTwoPi), 0.f, 0.f, 0.f, 0.f, kTrapObjectLifeSec))
            trap.go = go->GetGUID();
        Position const pos(trap.at.x, trap.at.y, trap.z, 0.f);
        MechanicRef ref = Mechanic::Mine(me, pos, Tune::kTrapRadiusYd, Ms(Tune::kTrapArmMs), Ms(Tune::kTrapGraceMs));
        ref.Damage(pct).TankDamage(pct).Spell(MineSpellOf(kind)).Color(ColorOf(kind)).Within(HallBounds())
            .Tag(TrapTagOf(kind));
        if (kind == TrapKind::Ice)
            ref.Rider(SPELL_ICE_ROOT);
        std::weak_ptr<std::vector<Trip>> queue = _trips;
        uint32 const id = trap.id;
        ref.OnResolve([queue, id](BossMechanics::ResolveResult const& r)
        {
            if (r.fizzled)
                return;
            if (std::shared_ptr<std::vector<Trip>> q = queue.lock())
                q->push_back({ id, r.hits });
        });
        trap.mine = ref.Handle();
        _traps.push_back(trap);
        me->CastSpell(me, SPELL_TRAP_THROW_LOOK, true);
        if (_throws % Tune::kTrapYellEvery == 0)
            Talk(YELL_TRAP);
        ++_throws;
        Log("trap", Acore::StringFormat("n={} kind={} player={} at=({:.1f}, {:.1f}) pct={:.0f} standing={} forced={} "
            "tag={}", _throws, KindName(kind), target->GetName(), trap.at.x, trap.at.y, pct, standing.size() + 1,
            forced ? 1 : 0, TrapTagOf(kind)));
        return true;
    }

    // A trap armed: its disarm job opens (humans only) and, on heroic, its wire to the nearest armed trap.
    void ArmTraps()
    {
        for (Trap& t : _traps)
        {
            if (t.gone || t.armed || _clockMs < t.armAt)
                continue;
            t.armed = true;
            if (GameObject* go = t.go.IsEmpty() ? nullptr : me->GetMap()->GetGameObject(t.go))
            {
                DungeonKit::ObjectJobSpec spec;
                spec.useSpell = SPELL_DISARM;
                spec.doneAura = SPELL_DISARMED;
                spec.useRangeYd = Tune::kDisarmRangeYd;
                spec.anchorEntry = 0;           // ruling 105: bots never take a trap apart
                spec.dungeon = kLogDungeon;
                spec.boss = kKey;
                spec.name = "disarm";
                uint32 const id = t.id;
                spec.onDone = [guid = me->GetGUID(), id](Player* taker, GameObject* /*object*/)
                {
                    Creature* boss = taker ? ObjectAccessor::GetCreature(*taker, guid) : nullptr;
                    if (auto* ai = boss && boss->IsAIEnabled
                        ? dynamic_cast<boss_guard_slipkik_rework*>(boss->AI()) : nullptr)
                        ai->OnDisarmed(id, taker);
                };
                t.job = _jobs.Open(me, go, std::move(spec));
            }
            if (_heroic)
                AddWire(t);
        }
    }

    void AddWire(Trap const& fresh)
    {
        std::vector<Vec2> spots;
        std::vector<uint32> ids;
        for (Trap const& t : _traps)
            if (!t.gone && t.armed && t.id != fresh.id)
            {
                spots.push_back(t.at);
                ids.push_back(t.id);
            }
        std::optional<std::size_t> const partner = WirePartner(fresh.at, spots);
        if (!partner)
            return;
        Trap const* other = FindTrap(ids[*partner]);
        if (!other)
            return;
        Wire wire;
        wire.id = _nextWireId++;
        wire.a = fresh.id;
        wire.b = other->id;
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(Position(fresh.at.x, fresh.at.y, fresh.z, 0.f)),
            BossMechanics::Anchor(Position(other->at.x, other->at.y, other->z, 0.f)), Tune::kWireWidthYd,
            Ms(Tune::kWireTickMs));
        ref.Persistent(Ms(kWireLifeMs), Ms(Tune::kWireTickMs)).NoFillTimer().Color(BossMechanics::Color::White)
            .Within(HallBounds()).Tag(kTagTripwire);
        wire.line = ref.Handle();
        _wires.push_back(wire);
        Log("wire", Acore::StringFormat("wire={} traps={}+{} length={:.1f} tag={}", wire.id, wire.a, wire.b,
            DungeonKit::Distance(fresh.at, other->at), kTagTripwire));
    }

    // A trap leaves the floor: its mine, its job, its object and every wire on it go.
    void RemoveTrap(Trap& trap, char const* how)
    {
        if (trap.gone)
            return;
        trap.gone = true;
        if (trap.mine)
            Mechanic::Cancel(me, trap.mine);
        trap.mine = MechanicHandle();
        if (trap.job)
            _jobs.Close(me, trap.job);
        trap.job = 0;
        if (GameObject* go = trap.go.IsEmpty() ? nullptr : me->GetMap()->GetGameObject(trap.go))
            go->DespawnOrUnsummon();
        trap.go.Clear();
        for (Wire& w : _wires)
            if (!w.gone && (w.a == trap.id || w.b == trap.id))
            {
                w.gone = true;
                if (w.line)
                    Mechanic::Cancel(me, w.line);
                w.line = MechanicHandle();
            }
        Log("trap-gone", Acore::StringFormat("trap={} kind={} how={}", trap.id, KindName(trap.kind), how));
    }

    // A trap sprung on `player` by the script (a wire, a throw, a drag): its kind's hit and effect, then it is gone.
    // `throwBearing`: a Spring trap's throw (none while the player is already in the air). `rootDelayMs`: the Ice
    // root waits for the landing.
    void SpringOn(Trap& trap, Player* player, char const* why, std::optional<float> throwBearing, uint32 rootDelayMs)
    {
        if (trap.gone || !player || !player->IsAlive())
            return;     // F-1e (R-1-N nit): a player an earlier trap on the path killed springs nothing more
        TrapKind const kind = trap.kind;
        Vec2 const at = trap.at;
        float const z = trap.z;
        float const pct = TrapPct(kind, _heroic);
        int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
        me->CastCustomSpell(player, ScriptSpellOf(kind), &amount, nullptr, nullptr, true);
        ++_scriptSprung;
        Log("trap-sprung", Acore::StringFormat("trap={} kind={} player={} why={} pct={:.0f}", trap.id,
            KindName(kind), player->GetName(), why, pct));
        RemoveTrap(trap, why);
        switch (kind)
        {
            case TrapKind::Ice:
                if (rootDelayMs)
                    _pendingRoots.push_back({ player->GetGUID(), _clockMs + rootDelayMs });
                else
                    Freeze(player);
                break;
            case TrapKind::Fire:
                FirePatch(at, z);
                break;
            case TrapKind::Spring:
                if (throwBearing)
                    Throw(player, *throwBearing, Tune::kSpringThrowYd, "spring");
                break;
        }
    }

    void Freeze(Player* player)
    {
        if (!player->HasAura(SPELL_ICE_ROOT))
            me->AddAura(SPELL_ICE_ROOT, player);
        QueueGotcha(player);
    }

    // GS2 heroic: the 6 yd patch for 20 s, a lingering Zone on a stalker (rule 31: it outlives him).
    void FirePatch(Vec2 at, float z)
    {
        Position const pos(at.x, at.y, z, 0.f);
        Creature* stalker = me->SummonCreature(NPC_FIRE_PATCH, pos, TEMPSUMMON_TIMED_DESPAWN,
            Tune::kFirePatchMs + 1000);
        if (!stalker)
        {
            Log("fire-patch-none", Acore::StringFormat("at=({:.1f}, {:.1f})", at.x, at.y));
            return;
        }
        stalker->CastSpell(stalker, SPELL_FIRE_PATCH_LOOK, true);
        DungeonKit::LingerSpec linger;
        linger.duration = Ms(Tune::kFirePatchMs);
        linger.tick = Ms(Tune::kFirePatchTickMs);
        linger.pct = Tune::kFirePatchPct;
        linger.school = SPELL_SCHOOL_FIRE;
        linger.spellId = SPELL_FIRE_PATCH_HIT;
        linger.slow = false;
        linger.color = BossMechanics::Color::Red;
        linger.tag = kTagFirePatch;
        DungeonKit::Linger(stalker, BossMechanics::Shapes::Circle(BossMechanics::Anchor(pos), Tune::kFirePatchYd),
            linger);
        ++_firePatches;
        Log("fire-patch", Acore::StringFormat("at=({:.1f}, {:.1f}) r={:.0f} pct={:.0f}/s tag={}", at.x, at.y,
            Tune::kFirePatchYd, Tune::kFirePatchPct, kTagFirePatch));
    }

    // The mines that went off since the last tick: the registry hit them (and rooted them on an Ice Trap).
    void HandleTrips()
    {
        if (_trips->empty())
            return;
        std::vector<Trip> trips;
        trips.swap(*_trips);
        for (Trip const& trip : trips)
        {
            Trap* trap = FindTrap(trip.trap);
            if (!trap || trap->gone)
                continue;
            trap->mine = MechanicHandle();  // resolved: the registry dropped it
            TrapKind const kind = trap->kind;
            Vec2 const at = trap->at;
            float const z = trap->z;
            ++_stepped;
            std::vector<Player*> players;
            for (ObjectGuid const& guid : trip.hits)
                if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                    if (CountsAsPlayer(player))
                        players.push_back(player);
            Log("trap-stepped", Acore::StringFormat("trap={} kind={} hits={}", trap->id, KindName(kind),
                players.size()));
            RemoveTrap(*trap, "stepped");
            switch (kind)
            {
                case TrapKind::Ice:
                    for (Player* player : players)
                        QueueGotcha(player);
                    break;
                case TrapKind::Fire:
                    FirePatch(at, z);
                    break;
                case TrapKind::Spring:
                    for (Player* player : players)
                        Throw(player, MovingBearing(player), Tune::kSpringThrowYd, "spring");
                    break;
            }
        }
    }

    // A throw (the Charge's 15 yd, a Spring trap's 20 yd): shortened at the walls and the column; every trap and wire
    // on the path is sprung on the player (no second throw), then the jump.
    void Throw(Player* player, float bearing, float yd, char const* why)
    {
        Vec2 const from = DungeonKit::PlaneOf(player);
        float const length = ThrowLength(from, bearing, yd);
        Vec2 const landing = DungeonKit::Advance(from, bearing, length);
        uint32 const flightMs = uint32(kThrowFlightSec * 1000.f);
        SpringPath(player, from, landing, why, flightMs);
        if (!player->IsAlive())
            return;     // F-1e (R-1-N nit): killed by a trap on the path: no jump
        if (length >= kThrowMinYd)
            DungeonKit::JumpTo(player, Position(landing.x, landing.y, FloorZ(landing), bearing),
                std::max(10.f, length / kThrowFlightSec), Tune::kThrowSpeedZ);
        _lastPos[player->GetGUID()] = landing;
        Log("throw", Acore::StringFormat("player={} why={} yd={:.1f} of {:.0f}", player->GetName(), why, length, yd));
    }

    // The traps and live wires on a move from `from` to `to` sprung on `player`, nearest the start first.
    void SpringPath(Player* player, Vec2 from, Vec2 to, char const* why, uint32 rootDelayMs)
    {
        PathSprings const springs = SpringsOnPath(from, to, TrapsOnFloor(), WiresOnFloor());
        for (uint32 id : springs.traps)
        {
            if (!player->IsAlive())
                break;  // F-1e (R-1-N nit)
            if (Trap* trap = FindTrap(id))
                SpringOn(*trap, player, why, std::nullopt, rootDelayMs);
        }
    }

    void HandlePendingRoots()
    {
        if (_pendingRoots.empty())
            return;
        std::vector<PendingRoot> keep;
        for (PendingRoot const& p : _pendingRoots)
        {
            if (_clockMs < p.at)
            {
                keep.push_back(p);
                continue;
            }
            if (Player* player = ObjectAccessor::GetPlayer(*me, p.player))
                if (CountsAsPlayer(player))
                    Freeze(player);
        }
        _pendingRoots.swap(keep);
    }

    // Every 250 ms: each hall player's step since the last poll (GS3 heroic: a live wire crossed springs both of its
    // traps on them; the Spring trap throws the way they were going) and Knot's hand-in (GS8).
    void PollPlayers()
    {
        std::vector<WireOnFloor> live = WiresOnFloor();
        std::vector<TrapOnFloor> const none;
        Creature* knot = Knot();
        std::vector<Player*> const players = HallPlayers();
        // F-1e (R-1-N Minor 10): a player not in the hall this poll (dead, gone) loses the last spot, so a return is
        // never judged as one step from the old spot across live wires.
        for (auto it = _lastPos.begin(); it != _lastPos.end();)
        {
            bool const seen = std::any_of(players.begin(), players.end(),
                [&it](Player const* p) { return p->GetGUID() == it->first; });
            it = seen ? std::next(it) : _lastPos.erase(it);
        }
        // F-1e (R-1-N M4): Knot freed before the favor (the instance's quest gate is F-1a's): logged once when a
        // carrier reaches his chain spot, so a lost favor is never silent.
        if (!knot && !_ledger.Repaired() && !_knotMissingLogged)
            for (Player* player : players)
                if (player->HasAura(SPELL_TRAP_PARTS)
                    && DungeonKit::Distance(DungeonKit::PlaneOf(player), Vec2{ kKnotSpot.x, kKnotSpot.y })
                        <= Tune::kKnotHandYd)
                {
                    _knotMissingLogged = true;
                    Log("knot-missing", Acore::StringFormat("player={} parts={}: Knot is not in the hall (freed?), "
                        "no hand-in", player->GetName(), player->GetAuraCount(SPELL_TRAP_PARTS)));
                    break;
                }
        for (Player* player : players)
        {
            Vec2 const now = DungeonKit::PlaneOf(player);
            auto it = _lastPos.find(player->GetGUID());
            Vec2 const from = it == _lastPos.end() ? now : it->second;
            _lastPos[player->GetGUID()] = now;
            if (it != _lastPos.end() && DungeonKit::Distance(from, now) > 0.3f)
                _lastBearing[player->GetGUID()] = DungeonKit::BearingTo(from, now);

            if (!live.empty())
            {
                PathSprings const springs = SpringsOnPath(from, now, none, live, Tune::kTrapRadiusYd,
                    Tune::kWireWidthYd / 2.f);
                if (!springs.wires.empty())
                {
                    Wire* wire = FindWire(springs.wires.front());
                    if (wire && !wire->gone)
                    {
                        uint32 const a = wire->a;
                        uint32 const b = wire->b;
                        float const bearing = MovingBearing(player);
                        ++_wiresCrossed;
                        Log("wire-crossed", Acore::StringFormat("wire={} traps={}+{} player={}", wire->id, a, b,
                            player->GetName()));
                        // The Spring throw (if any) goes last, so the other trap's hit lands first.
                        Trap* ta = FindTrap(a);
                        Trap* tb = FindTrap(b);
                        if (ta && ta->kind == TrapKind::Spring)
                            std::swap(ta, tb);
                        if (ta)
                            SpringOn(*ta, player, "wire", bearing, 0);
                        if (tb)
                            SpringOn(*tb, player, "wire", bearing, 0);
                        live = WiresOnFloor();
                    }
                }
            }

            if (knot && !_ledger.Repaired() && player->GetExactDist2d(knot) <= Tune::kKnotHandYd)
                if (Aura* parts = player->GetAura(SPELL_TRAP_PARTS))
                {
                    uint32 const n = parts->GetStackAmount();
                    player->RemoveAurasDueToSpell(SPELL_TRAP_PARTS);
                    bool const repair = _ledger.AddPart(n);
                    Log("parts-handed", Acore::StringFormat("player={} n={} parts={}/{}", player->GetName(), n,
                        _ledger.Parts(), Tune::kPartsNeeded));
                    if (repair)
                        Repair();
                }
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS7 / GS8 the favor's first half
    // ----------------------------------------------------------------------------------------------------------------

    void OnDisarmed(uint32 id, Player* taker)
    {
        Trap* trap = FindTrap(id);
        if (!trap || trap->gone)
            return;
        trap->job = 0;  // closed by the job itself
        ++_disarms;
        RemoveTrap(*trap, "disarmed");
        if (!taker || _ledger.Repaired())
            return;
        if (Aura* parts = taker->GetAura(SPELL_TRAP_PARTS))
        {
            if (parts->GetStackAmount() < Tune::kPartsCeiling)
                parts->ModStackAmount(1);
        }
        else
            me->AddAura(SPELL_TRAP_PARTS, taker);
        if (Creature* knot = Knot())
            sCreatureTextMgr->SendChat(knot, KNOT_YELL_PARTS, taker);
        Log("disarm", Acore::StringFormat("trap={} by={} carried={}", id, taker->GetName(),
            taker->GetAuraCount(SPELL_TRAP_PARTS)));
    }

    // GS8: Knot repairs the Broken Trap where it lies: it becomes the Fixed Trap.
    void Repair()
    {
        if (Creature* knot = Knot())
            sCreatureTextMgr->SendChat(knot, KNOT_YELL_DONE);
        if (GameObject* broken = GetClosestGameObjectWithEntry(me, GO_BROKEN_TRAP, kKnotSearchYd))
        {
            _brokenTrap = broken->GetGUID();
            broken->SetPhaseMask(kHiddenPhase, true);
        }
        if (GameObject* fixed = me->SummonGameObject(GO_FIXED_TRAP, kBrokenTrapSpot.x, kBrokenTrapSpot.y,
            kBrokenTrapSpot.z, 0.f, 0.f, 0.f, 0.f, 0.f, kFixedTrapLifeSec))
            _fixedTrap = fixed->GetGUID();
        Log("repair", Acore::StringFormat("parts={} fixed={} engaged={}", _ledger.Parts(), _fixedTrap.IsEmpty() ? 0 : 1,
            me->IsEngaged() ? 1 : 0));
    }

    bool FixedTrapStands() const
    {
        return _ledger.Repaired() && !_ledger.Caught();
    }

    // The Fixed Trap goes (spent or reset) and the Broken Trap is back.
    void RestoreBrokenTrap()
    {
        if (!_fixedTrap.IsEmpty())
            if (GameObject* fixed = me->GetMap()->GetGameObject(_fixedTrap))
                fixed->DespawnOrUnsummon();
        _fixedTrap.Clear();
        if (!_brokenTrap.IsEmpty())
            if (GameObject* broken = me->GetMap()->GetGameObject(_brokenTrap))
                broken->SetPhaseMask(PHASEMASK_NORMAL, true);
        _brokenTrap.Clear();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS4 Shield Charge
    // ----------------------------------------------------------------------------------------------------------------

    bool StartCharge()
    {
        std::vector<Player*> players = HallPlayers();
        Shuffle(players);
        Vec2 const from = DungeonKit::PlaneOf(me);
        // F-1e (R-1-N nit): MoveCharge has no path, so the lane stops at the column: a player with a clear lane
        // first, else the first whose lane, cut at the column, is still long enough (he stops at the column).
        Player* target = nullptr;
        float lane = 0.f;
        for (bool clearOnly : { true, false })
        {
            for (Player* player : players)
            {
                Vec2 const at = DungeonKit::PlaneOf(player);
                float const full = DungeonKit::Distance(from, at);
                if (full < Tune::kChargeMinYd)
                    continue;
                float const cut = ChargeLaneLength(from, at);
                if ((clearOnly && cut < full) || cut < Tune::kChargeMinYd)
                    continue;
                target = player;
                lane = cut;
                break;
            }
            if (target)
                break;
        }
        if (!target)
            return false;
        EndDetour("charge");
        float const facing = DungeonKit::BearingTo(from, DungeonKit::PlaneOf(target));
        Vec2 const end = DungeonKit::Advance(from, facing, lane);
        float const length = lane;
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetFacingTo(facing);
        if (Aura* mark = me->AddAura(SPELL_CHARGE_MARK, target))
        {
            mark->SetMaxDuration(int32(Tune::kChargeMarkMs));
            mark->SetDuration(int32(Tune::kChargeMarkMs));
        }
        float const pct = Tune::kChargePct(_heroic);
        Position const start(from.x, from.y, me->GetPositionZ(), facing);
        std::weak_ptr<std::vector<ObjectGuid>> queue = _thrown;
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(start), facing, length, Tune::kChargeWidthYd,
            Ms(Tune::kChargeMarkMs));
        ref.Damage(pct).TankDamage(pct).Spell(SPELL_CHARGE_HIT).Within(HallBounds()).Tag(kTagShieldCharge)
            .OnHit([queue](Unit* hit)
            {
                if (!hit || !hit->ToPlayer())
                    return;
                if (std::shared_ptr<std::vector<ObjectGuid>> q = queue.lock())
                    q->push_back(hit->GetGUID());
            });
        _chargeFacing = facing;
        _chargeEnd = Position(end.x, end.y, FloorZ(end), facing);
        _phase = Phase::ChargeMark;
        _phaseAt = _clockMs + Tune::kChargeMarkMs;
        ++_charges;
        Log("charge", Acore::StringFormat("n={} player={} length={:.1f} pct={:.0f} tag={}", _charges,
            target->GetName(), length, pct, kTagShieldCharge));
        return true;
    }

    void LaunchCharge()
    {
        _phase = Phase::Charging;
        float const travel = me->GetExactDist2d(_chargeEnd.GetPositionX(), _chargeEnd.GetPositionY());
        _phaseAt = _clockMs + uint64(travel / Tune::kChargeSpeedYdPerSec * 1000.f) + 1000;
        me->CastSpell(me, SPELL_CHARGE_LOOK, true);
        me->GetMotionMaster()->MoveCharge(_chargeEnd.GetPositionX(), _chargeEnd.GetPositionY(),
            _chargeEnd.GetPositionZ(), Tune::kChargeSpeedYdPerSec, kChargePointId, nullptr, false,
            _chargeEnd.GetOrientation());
    }

    // The Charge's hits, thrown 15 yd on down the lane (queued from its OnHit).
    void HandleThrown()
    {
        if (_thrown->empty())
            return;
        std::vector<ObjectGuid> thrown;
        thrown.swap(*_thrown);
        for (ObjectGuid const& guid : thrown)
            if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                if (CountsAsPlayer(player))
                    Throw(player, _chargeFacing, Tune::kChargeThrowYd, "charge");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS5 Yank and the standing clear line (BM-D3)
    // ----------------------------------------------------------------------------------------------------------------

    std::vector<BossMechanics::ClearLine::Who> YankCandidates(std::vector<Player*> const& players) const
    {
        std::vector<BossMechanics::ClearLine::Who> out;
        for (Player* player : players)
        {
            BossMechanics::ClearLine::Who who;
            who.guid = player->GetGUID().GetRawValue();
            who.p = { player->GetPositionX(), player->GetPositionY(), player->GetPositionZ() };
            out.push_back(who);
        }
        return out;
    }

    Player* FarthestOf(std::vector<Player*> const& players, uint64 current, float stickYd) const
    {
        BossMechanics::Geo::Vec3 const source{ me->GetPositionX(), me->GetPositionY(), me->GetPositionZ() };
        uint64 const pick = BossMechanics::ClearLine::FarthestPick(source, YankCandidates(players), current, stickYd);
        for (Player* player : players)
            if (player->GetGUID().GetRawValue() == pick)
                return player;
        return nullptr;
    }

    void CancelYankLine()
    {
        if (_yankLine)
            Mechanic::Cancel(me, _yankLine);
        _yankLine = MechanicHandle();
        _yankCarrier.Clear();
    }

    // The standing line to the farthest player until the next Yank: invisible, no damage, only its carrier eligible.
    void UpdateYankLine()
    {
        uint64 const leftMs = _yankAt > _clockMs ? _yankAt - _clockMs : 0;
        bool const lineLive = _yankLine && _clockMs < _yankLineUntil;
        if (leftMs < Tune::kYankRepickMs && lineLive)
            return;     // the Yank is about to mark: keep the line as it is
        // F-1e (R-1-N nit): a line that ran out (a late Yank) is drawn again for at least one re-pick.
        uint64 const lifeMs = std::max<uint64>(leftMs, Tune::kYankRepickMs);
        std::vector<Player*> const players = HallPlayers();
        Player* carrier = FarthestOf(players, _yankCarrier.IsEmpty() ? 0 : _yankCarrier.GetRawValue(),
            Tune::kYankStickYd);
        if (!carrier)
        {
            CancelYankLine();
            return;
        }
        if (lineLive && carrier->GetGUID() == _yankCarrier)
            return;
        CancelYankLine();
        BossMechanics::Eligibility only;
        only.carriers.insert(carrier->GetGUID());
        only.playersOnly = true;
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(me), BossMechanics::Anchor(carrier), 2.f,
            Ms(lifeMs));
        ref.NoTelegraph().Eligible(only).DropSpot(BossMechanics::DropSpotRule().ClearLine().KeepFarthest()
            .MaxRange(Tune::kYankMaxRangeYd).Within(HallBounds())).Tag(kTagYank);
        _yankLine = ref.Handle();
        _yankLineUntil = _clockMs + lifeMs;
        _yankCarrier = carrier->GetGUID();
        Log("yank-line", Acore::StringFormat("carrier={} left={}ms tag={}", carrier->GetName(), leftMs, kTagYank));
    }

    bool StartYank()
    {
        Player* target = FarthestOf(HallPlayers(), 0, 0.f);
        if (!target)
            return false;
        CancelYankLine();
        EndDetour("yank");
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetFacingToObject(target);
        Talk(YELL_YANK, target);
        me->CastSpell(target, SPELL_YANK_CAST, false);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(me), BossMechanics::Anchor(target),
            Tune::kYankLineYd, Ms(Tune::kYankMarkMs));
        ref.NoFillTimer().Color(BossMechanics::Color::Orange).Within(HallBounds()).Tag(kTagYankMark);
        _yankMark = ref.Handle();
        _yanked = target->GetGUID();
        _phase = Phase::YankMark;
        _phaseAt = _clockMs + Tune::kYankMarkMs;
        ++_yanks;
        Log("yank", Acore::StringFormat("n={} player={} yd={:.1f} tag={}", _yanks, target->GetName(),
            me->GetExactDist2d(target), kTagYankMark));
        return true;
    }

    // The drag: to 2.5 yd in front of him; every trap and wire on the way is sprung on them.
    void Drag()
    {
        if (_yankMark)
            Mechanic::Cancel(me, _yankMark);
        _yankMark = MechanicHandle();
        Player* player = _yanked.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _yanked);
        _yanked.Clear();
        if (player && CountsAsPlayer(player) && player->GetMap() == me->GetMap() && InHall(player))
        {
            Vec2 const boss = DungeonKit::PlaneOf(me);
            Vec2 const from = DungeonKit::PlaneOf(player);
            float const bearing = DungeonKit::BearingTo(boss, from);
            Vec2 const landing = DungeonKit::Advance(boss, bearing, Tune::kYankLandYd);
            float const yd = DungeonKit::Distance(from, landing);
            uint32 const flightMs = uint32(yd / Tune::kYankSpeedXY * 1000.f) + 100;
            SpringPath(player, from, landing, "yank", flightMs);
            if (!player->IsAlive())
            {
                Log("yank-lost", "killed by a trap on the drag");   // F-1e (R-1-N nit): no hit, no jump on a corpse
                ResumeFight();
                _yankLineAt = _clockMs;
                return;
            }
            float const pct = Tune::kYankPct(_heroic);
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            me->CastCustomSpell(player, SPELL_YANK_HIT, &amount, nullptr, nullptr, true);
            DungeonKit::JumpTo(player, Position(landing.x, landing.y, FloorZ(landing), bearing + kPi),
                Tune::kYankSpeedXY, kYankSpeedZ);
            _lastPos[player->GetGUID()] = landing;
            Log("yank-drag", Acore::StringFormat("player={} yd={:.1f} pct={:.0f}", player->GetName(), yd, pct));
        }
        else
            Log("yank-lost", "the player left or died");
        ResumeFight();
        _yankLineAt = _clockMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS6 Gotcha, GS9 Caught, GS10 Frenzy
    // ----------------------------------------------------------------------------------------------------------------

    void QueueGotcha(Player* player)
    {
        ObjectGuid const guid = player->GetGUID();
        if (guid == _gotchaTarget || std::find(_gotchaQueue.begin(), _gotchaQueue.end(), guid) != _gotchaQueue.end())
            return;
        _gotchaQueue.push_back(guid);
    }

    Player* NextFrozen()
    {
        while (!_gotchaQueue.empty())
        {
            ObjectGuid const guid = _gotchaQueue.front();
            _gotchaQueue.pop_front();
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (player && player->GetMap() == me->GetMap() && InHall(player)
                && GotchaStillDue(player->HasAura(SPELL_ICE_ROOT), CountsAsPlayer(player)))
                return player;
        }
        return nullptr;
    }

    bool StartGotcha()
    {
        Player* player = NextFrozen();
        if (!player)
            return false;
        _gotchaTarget = player->GetGUID();
        _gotchaStart = _clockMs;
        _gotchaArrived = false;
        _walkLast = DungeonKit::PlaneOf(me);
        EndDetour("gotcha");
        SetTauntImmune(true);
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        Vec2 const to = DungeonKit::PlaneOf(player);
        Vec2 const from = DungeonKit::PlaneOf(me);
        Vec2 const stop = DungeonKit::Distance(from, to) > Tune::kGotchaReachYd
            ? DungeonKit::Advance(to, DungeonKit::BearingTo(to, from), Tune::kGotchaReachYd) : from;
        me->GetMotionMaster()->MovePoint(kGotchaPointId, stop.x, stop.y, FloorZ(stop));
        _phase = Phase::GotchaWalk;
        Log("gotcha-walk", Acore::StringFormat("player={} yd={:.1f} fixed={}", player->GetName(),
            me->GetExactDist2d(player), FixedTrapStands() ? 1 : 0));
        return true;
    }

    void UpdateGotchaWalk()
    {
        // GS9: a walk step that enters the Fixed Trap catches him (F-1e, Minor 9 / Q3: parked on it, he is not).
        Vec2 const now = DungeonKit::PlaneOf(me);
        Vec2 const trap{ kBrokenTrapSpot.x, kBrokenTrapSpot.y };
        if (FixedTrapStands() && SlipEntersCircle(_walkLast, now, trap, Tune::kFixedTrapRadiusYd))
        {
            Catch();
            return;
        }
        _walkLast = now;
        // F-1e (M3, Q2): a dispel does not end the walk; it skips only the blow on arrival.
        Player* player = _gotchaTarget.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _gotchaTarget);
        bool const there = player && player->GetMap() == me->GetMap() && CountsAsPlayer(player);
        bool const arrived = there
            && (_gotchaArrived || me->GetExactDist2d(player) <= Tune::kGotchaReachYd + kGotchaArriveSlackYd);
        switch (GotchaWalkStep(there, there && player->HasAura(SPELL_ICE_ROOT), arrived,
            _clockMs >= _gotchaStart + Tune::kGotchaWalkMaxMs))
        {
            case GotchaStep::Walk:
                break;
            case GotchaStep::WindUp:
                WindUp(player);
                break;
            case GotchaStep::Saved:
                EndGotcha("saved");
                break;
            case GotchaStep::GiveUp:
                EndGotcha("gave-up");
                break;
            case GotchaStep::Lost:
                EndGotcha("lost");
                break;
        }
    }

    void WindUp(Player* player)
    {
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetFacingToObject(player);
        Talk(YELL_GOTCHA, player);
        me->CastSpell(player, SPELL_GOTCHA_CAST, false);
        float const pct = Tune::kGotchaPct(_heroic);
        Position const at(player->GetPositionX(), player->GetPositionY(), player->GetPositionZ(), 0.f);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kGotchaRadiusYd,
            Ms(Tune::kGotchaCastMs));
        ref.Damage(pct).TankDamage(pct).Spell(SPELL_GOTCHA_HIT).Within(HallBounds()).Tag(kTagGotcha);
        _gotchaCircle = ref.Handle();
        _phase = Phase::GotchaCast;
        _phaseAt = _clockMs + Tune::kGotchaCastMs;
        ++_gotchas;
        Log("gotcha", Acore::StringFormat("n={} player={} pct={:.0f} tag={}", _gotchas, player->GetName(), pct,
            kTagGotcha));
    }

    void EndGotcha(char const* why)
    {
        _gotchaCircle = MechanicHandle();   // a landed circle resolves on its own
        if (std::strcmp(why, "landed") != 0)
            Log("gotcha-end", Acore::StringFormat("why={}", why));
        _gotchaTarget.Clear();
        ResumeFight();
    }

    // GS9: frozen in his own trap 6 s; the Gotcha is dropped; the Fixed Trap is spent.
    void Catch()
    {
        if (!_ledger.Catch(me->GetHealthPct()))
            return;
        if (_gotchaCircle)
            Mechanic::Cancel(me, _gotchaCircle);
        _gotchaCircle = MechanicHandle();
        _gotchaTarget.Clear();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_STUNNED);
        if (Aura* look = me->AddAura(SPELL_CAUGHT, me))
        {
            look->SetMaxDuration(int32(Tune::kCaughtMs));
            look->SetDuration(int32(Tune::kCaughtMs));
        }
        Talk(SAY_DOH);
        RestoreBrokenTrap();
        _phase = Phase::Caught;
        _phaseAt = _clockMs + Tune::kCaughtMs;
        Log("caught", Acore::StringFormat("above-yield={} parts={}", _ledger.Earned() ? 1 : 0, _ledger.Parts()));
    }

    // GS10: out of the ice, his Frenzy for the rest of the fight.
    void EndCaught()
    {
        me->SetControlled(false, UNIT_STATE_STUNNED);
        me->RemoveAurasDueToSpell(SPELL_CAUGHT);
        me->AddAura(_heroic ? SPELL_FRENZY_HEROIC : SPELL_FRENZY, me);
        Talk(EMOTE_FRENZY);
        Talk(YELL_SMASH);
        Log("frenzy", Acore::StringFormat("haste={:.0f}% damage={:.0f}%", Tune::kFrenzyHastePct(_heroic),
            Tune::kFrenzyDamagePct(_heroic)));
        ResumeFight();
    }

    void SetTauntImmune(bool apply)
    {
        me->ApplySpellImmune(0, IMMUNITY_STATE, SPELL_AURA_MOD_TAUNT, apply);
        me->ApplySpellImmune(0, IMMUNITY_EFFECT, SPELL_EFFECT_ATTACK_ME, apply);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS13 Around the Fixed Trap (F66) and the fallback line
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateDetour()
    {
        if (!FixedTrapStands())
        {
            EndDetour("no-trap");
            return;
        }
        Vec2 const trap{ kBrokenTrapSpot.x, kBrokenTrapSpot.y };
        Vec2 const here = DungeonKit::PlaneOf(me);
        if (DungeonKit::Distance(here, trap) <= Tune::kFixedTrapRadiusYd && _clockMs >= _knowStepAt)
        {
            _knowStepAt = _clockMs + kKnowStepGapMs;
            Talk(SAY_KNOW_STEP);
            Log("detour-fallback", "he stands in the Fixed Trap; it does not go off");
        }
        if (_detouring)
        {
            if (_clockMs >= _detourStart + kDetourGiveUpMs)
                EndDetour("gave-up");
            return;
        }
        if (_clockMs < _detourCheckAt)
            return;
        _detourCheckAt = _clockMs + Tune::kDetourCheckMs;
        Unit* victim = me->GetVictim();
        if (!victim || me->IsWithinMeleeRange(victim))
            return;
        std::optional<Vec2> const point = DetourPoint(here, DungeonKit::PlaneOf(victim), trap);
        if (!point)
            return;
        _detouring = true;
        _detourStart = _clockMs;
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(kDetourPointId, point->x, point->y, FloorZ(*point));
        ++_detours;
        Log("detour", Acore::StringFormat("n={} point=({:.1f}, {:.1f})", _detours, point->x, point->y));
    }

    void EndDetour(char const* why)
    {
        if (!_detouring)
            return;
        _detouring = false;
        if (_phase == Phase::Fight)
            ResumeFight();
        Log("detour-end", Acore::StringFormat("why={}", why));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS11 The yield (KT-DM's Yield only)
    // ----------------------------------------------------------------------------------------------------------------

    bool TryYield()
    {
        _yieldNow = false;
        if (me->HasUnitState(UNIT_STATE_STUNNED))
            me->SetControlled(false, UNIT_STATE_STUNNED);
        YieldSpec spec;
        spec.why = "caught-in-his-own-trap";
        spec.clearPlayerAuras = { SPELL_ICE_ROOT, SPELL_TRAP_PARTS, SPELL_CHARGE_MARK };
        spec.summons = &summons;
        YieldResult const result = Yield(me, BOSS_SLIPKIK, spec);
        if (result != YieldResult::Yielded)
        {
            Log("yield-refused", Acore::StringFormat("result={}", YieldResultName(result)));
            _ledger.Reset(_questPart);  // the favor is lost for the pull: he fights to his death
            return false;
        }
        Talk(YELL_YIELD);
        Log("yield", Acore::StringFormat("throws={} disarms={} gotchas={} charges={} yanks={}", _throws, _disarms,
            _gotchas, _charges, _yanks));
        Cleanup();
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots
    // ----------------------------------------------------------------------------------------------------------------

    // Boss data: no interrupt list, no kill order; the dispel list is the Ice Trap's root (rewarded, never required).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_SLIPKIK, 1, BossMechanics::Who::Dps);
        d.dispels.emplace_back(SPELL_ICE_ROOT, 1);
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul slipkik` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Trap,
        Charge,
        Yank,
        Part,
        Catch,
        Yield,
        Web,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (mechanic == TestMechanic::Web)
        {
            HenchmanMoveArgs args;
            args.owner = me;
            args.anchor = me->GetPosition();
            args.beat = 1;
            args.hardMode = true;
            if (!DireMaulHenchmen::RunHenchmanMove(DireMaulHenchmen::MOVE_SLIPKIK_WEB, args))
                return "No web (the move is not registered, or he is not in the world).";
            return {};
        }
        if (IsYielded(me))
            return "Slip'kik has yielded.";
        if (mechanic == TestMechanic::Part)
        {
            if (_ledger.Repaired())
                return "The Fixed Trap is up already.";
            bool const repair = _ledger.AddPart(1);
            Log("parts-handed", Acore::StringFormat("player=test n=1 parts={}/{}", _ledger.Parts(),
                Tune::kPartsNeeded));
            if (repair)
                Repair();
            return {};
        }
        if (!me->IsEngaged())
            return "Slip'kik must be in combat.";
        switch (mechanic)
        {
            case TestMechanic::Trap:
                if (!ThrowTrap(true))
                    return "No trap (no player with a floor spot behind them, or the ceiling).";
                break;
            case TestMechanic::Charge:
                if (_phase != Phase::Fight)
                    return "He is busy (wait for the fight phase).";
                if (!StartCharge())
                    return "No Charge (nobody 4 yd or more from him).";
                break;
            case TestMechanic::Yank:
                if (_phase != Phase::Fight)
                    return "He is busy (wait for the fight phase).";
                if (!StartYank())
                    return "No Yank (nobody in the hall).";
                break;
            case TestMechanic::Catch:
                if (_ledger.Caught())
                    return "He was caught already this pull.";
                if (_phase != Phase::Fight && _phase != Phase::GotchaWalk)
                    return "He is busy (wait for the fight phase).";
                if (!_ledger.Repaired())
                {
                    _ledger.AddPart(Tune::kPartsNeeded);
                    Repair();
                }
                Catch();
                break;
            case TestMechanic::Yield:
                if (!_ledger.Earned())
                {
                    if (!_ledger.Repaired())
                        _ledger.AddPart(Tune::kPartsNeeded);
                    _ledger.Catch(100.f);
                }
                _yieldNow = true;
                break;
            case TestMechanic::Part:
            case TestMechanic::Web:
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        static char const* const kPhase[] = { "fight", "charge-mark", "charging", "yank-mark", "gotcha-walk",
            "gotcha-cast", "caught" };
        uint32 standing = 0;
        uint32 armed = 0;
        for (Trap const& t : _traps)
            if (!t.gone)
            {
                ++standing;
                armed += t.armed ? 1 : 0;
            }
        uint32 wires = 0;
        for (Wire const& w : _wires)
            wires += w.gone ? 0 : 1;
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} traps={} armed={} wires={} throws={} "
            "stepped={} sprung={} disarms={} parts={}/{} quest-part={} repaired={} caught={} earned={} gotchas={} "
            "queue={} charges={} yanks={} detours={} wires-crossed={} fire-patches={} frenzy={} yielded={}",
            _clockMs / 1000, _heroic ? 1 : 0,
            me->GetHealthPct(), kPhase[uint8(_phase)], standing, armed, wires, _throws, _stepped, _scriptSprung,
            _disarms, _ledger.Parts(), Tune::kPartsNeeded, _questPart ? 1 : 0, _ledger.Repaired() ? 1 : 0,
            _ledger.Caught() ? 1 : 0, _ledger.Earned() ? 1 : 0, _gotchas, _gotchaQueue.size(), _charges, _yanks,
            _detours, _wiresCrossed, _firePatches, me->HasAura(_heroic ? SPELL_FRENZY_HEROIC : SPELL_FRENZY) ? 1 : 0,
            IsYielded(me) ? 1 : 0);
    }

private:
    std::vector<Player*> HallPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && InHall(player))
                out.push_back(player);
        }
        return out;
    }

    Creature* Knot() const
    {
        return me->FindNearestCreature(NPC_KNOT, kKnotSearchYd, true);
    }

    Trap* FindTrap(uint32 id)
    {
        for (Trap& t : _traps)
            if (t.id == id)
                return &t;
        return nullptr;
    }

    Wire* FindWire(uint32 id)
    {
        for (Wire& w : _wires)
            if (w.id == id)
                return &w;
        return nullptr;
    }

    std::vector<TrapOnFloor> TrapsOnFloor() const
    {
        std::vector<TrapOnFloor> out;
        for (Trap const& t : _traps)
            if (!t.gone)
                out.push_back({ t.id, t.at, t.armed });
        return out;
    }

    // The live wires (both traps standing and armed).
    std::vector<WireOnFloor> WiresOnFloor()
    {
        std::vector<WireOnFloor> out;
        for (Wire const& w : _wires)
        {
            if (w.gone)
                continue;
            Trap const* a = FindTrap(w.a);
            Trap const* b = FindTrap(w.b);
            if (!a || !b || a->gone || b->gone || !a->armed || !b->armed)
                continue;
            out.push_back({ w.id, w.a, w.b, a->at, b->at, true });
        }
        return out;
    }

    // The way a player was going (their last step of 0.3 yd or more), else their facing.
    float MovingBearing(Player const* player) const
    {
        auto it = _lastBearing.find(player->GetGUID());
        return it != _lastBearing.end() ? it->second : player->GetOrientation();
    }

    void PurgeGone()
    {
        _traps.erase(std::remove_if(_traps.begin(), _traps.end(), [](Trap const& t) { return t.gone; }),
            _traps.end());
        _wires.erase(std::remove_if(_wires.begin(), _wires.end(), [](Wire const& w) { return w.gone; }),
            _wires.end());
    }

    // The vmap floor under `p` inside his hall's z band (rule 51), else the DB floor.
    float FloorZ(Vec2 p) const
    {
        float const z = me->GetMap()->GetHeight(me->GetPhaseMask(), p.x, p.y, kFloorZ + 3.f, true, 6.f);
        return z >= kHallZMin && z <= kHallZMax ? z : kFloorZ;
    }

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    // RB-1: every aura, shape, object, latch and clock of a pull, in one place (reset, evade, death, the yield).
    void Cleanup()
    {
        for (Trap& t : _traps)
            RemoveTrap(t, "cleanup");
        _traps.clear();
        _wires.clear();
        _jobs.Clear(me);
        CancelYankLine();
        if (_yankMark)
            Mechanic::Cancel(me, _yankMark);
        _yankMark = MechanicHandle();
        if (_gotchaCircle)
            Mechanic::Cancel(me, _gotchaCircle);
        _gotchaCircle = MechanicHandle();
        RestoreBrokenTrap();
        if (instance)
        {
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_ICE_ROOT);
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_TRAP_PARTS);  // ruling 108: a wipe keeps nothing
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_CHARGE_MARK);
        }
        if (me->HasUnitState(UNIT_STATE_STUNNED))
            me->SetControlled(false, UNIT_STATE_STUNNED);
        me->RemoveAurasDueToSpell(SPELL_CAUGHT);
        me->RemoveAurasDueToSpell(SPELL_FRENZY);
        me->RemoveAurasDueToSpell(SPELL_FRENZY_HEROIC);
        me->RemoveAurasDueToSpell(SPELL_CHARGE_LOOK);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        SetTauntImmune(false);
        me->SetCombatMovement(true);
        _trips->clear();
        _thrown->clear();
        _pendingRoots.clear();
        _gotchaQueue.clear();
        _lastPos.clear();
        _lastBearing.clear();
        _ledger.Reset(_questPart);
        _phase = Phase::Fight;
        _phaseAt = 0;
        _clockMs = 0;
        _trapAt = 0;
        _chargeAt = 0;
        _yankAt = 0;
        _strikeAt = 0;
        _pollAt = 0;
        _yankLineAt = 0;
        _yankLineUntil = 0;
        _detourCheckAt = 0;
        _detourStart = 0;
        _knowStepAt = 0;
        _gotchaStart = 0;
        _gotchaArrived = false;
        _detouring = false;
        _gotchaTarget.Clear();
        _yanked.Clear();
        _yieldNow = false;
        _favorLostLogged = false;
        _ceilingLogged = false;
        _nextTrapId = 1;
        _nextWireId = 1;
        _throws = 0;
        _stepped = 0;
        _scriptSprung = 0;
        _wiresCrossed = 0;
        _firePatches = 0;
        _disarms = 0;
        _charges = 0;
        _yanks = 0;
        _gotchas = 0;
        _detours = 0;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::ObjectJobs _jobs;
    FavorLedger _ledger;
    std::vector<Trap> _traps;
    std::vector<Wire> _wires;
    std::shared_ptr<std::vector<Trip>> _trips;          // mines that went off (OnResolve)
    std::shared_ptr<std::vector<ObjectGuid>> _thrown;   // the Charge's hits (OnHit)
    std::vector<PendingRoot> _pendingRoots;
    std::deque<ObjectGuid> _gotchaQueue;
    std::map<ObjectGuid, Vec2> _lastPos;
    std::map<ObjectGuid, float> _lastBearing;
    MechanicHandle _yankLine;
    MechanicHandle _yankMark;
    MechanicHandle _gotchaCircle;
    ObjectGuid _yankCarrier;
    ObjectGuid _yanked;
    ObjectGuid _gotchaTarget;
    ObjectGuid _brokenTrap;
    ObjectGuid _fixedTrap;
    Position _chargeEnd;
    float _chargeFacing = 0.f;
    Vec2 _walkLast;
    Phase _phase = Phase::Fight;
    uint64 _phaseAt = 0;
    uint64 _clockMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _trapAt = 0;
    uint64 _chargeAt = 0;
    uint64 _yankAt = 0;
    uint64 _strikeAt = 0;
    uint64 _pollAt = 0;
    uint64 _yankLineAt = 0;
    uint64 _yankLineUntil = 0;
    uint64 _detourCheckAt = 0;
    uint64 _detourStart = 0;
    uint64 _knowStepAt = 0;
    uint64 _gotchaStart = 0;
    bool _gotchaArrived = false;
    bool _detouring = false;
    bool _heroic = false;
    // A Broken Trap turned in: kept across pulls in this AI only (R-1-N Minor 11: an instance reload forgets it; quest
    // 1193 is repeatable (live SpecialFlags 1), so the group can hand it in again for the part; instance storage is
    // F-1a's request).
    bool _questPart = false;
    bool _knotMissingLogged = false;        // F-1e (R-1-N M4): the "Knot is gone" line, once
    bool _yieldNow = false;
    bool _favorLostLogged = false;
    bool _ceilingLogged = false;
    uint32 _nextTrapId = 1;
    uint32 _nextWireId = 1;
    uint32 _throws = 0;
    uint32 _stepped = 0;
    uint32 _scriptSprung = 0;
    uint32 _wiresCrossed = 0;
    uint32 _firePatches = 0;
    uint32 _disarms = 0;
    uint32 _charges = 0;
    uint32 _yanks = 0;
    uint32 _gotchas = 0;
    uint32 _detours = 0;
};

namespace
{
    boss_guard_slipkik_rework* FindSlipkikAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_SLIPKIK);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_guard_slipkik_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Slip'kik is not running boss_guard_slipkik_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_guard_slipkik_rework::TestMechanic mechanic, char const* what)
    {
        boss_guard_slipkik_rework* ai = FindSlipkikAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Slip'kik: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_SLIPKIK, BOSS_SLIPKIK);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_guard_slipkik_rework* ai = FindSlipkikAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Slip'kik: {}", ai->TestState());
        return true;
    }

    bool HandleTrap(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_slipkik_rework::TestMechanic::Trap,
            "a trap (GS1/GS2: 5 yd behind a random player, arms in 2 s; heroic kinds in turn)");
    }

    bool HandleCharge(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_slipkik_rework::TestMechanic::Charge,
            "Shield Charge (GS4: 2 s mark, 6 yd lane, the hit thrown 15 yd on)");
    }

    bool HandleYank(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_slipkik_rework::TestMechanic::Yank,
            "Yank (GS5: the farthest player, 1.5 s, dragged through whatever lies on the line)");
    }

    bool HandlePart(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_slipkik_rework::TestMechanic::Part,
            "one Trap Part to Knot (GS8: the third repairs the Broken Trap)");
    }

    bool HandleCatch(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_slipkik_rework::TestMechanic::Catch,
            "Caught (GS9: repairs first if needed; 6 s frozen, then the Frenzy)");
    }

    bool HandleYield(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_slipkik_rework::TestMechanic::Yield,
            "the yield (GS11: KT-DM's Yield next tick; commits the favor, credit and chest)");
    }

    bool HandleWeb(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_slipkik_rework::TestMechanic::Web,
            "Da Court's web round him (HM11: three triangles, sprung after 20 s)");
    }

    ChatCommandTable const& SlipkikTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "trap",   HandleTrap,   SEC_GAMEMASTER, Console::No },
            { "charge", HandleCharge, SEC_GAMEMASTER, Console::No },
            { "yank",   HandleYank,   SEC_GAMEMASTER, Console::No },
            { "part",   HandlePart,   SEC_GAMEMASTER, Console::No },
            { "catch",  HandleCatch,  SEC_GAMEMASTER, Console::No },
            { "yield",  HandleYield,  SEC_GAMEMASTER, Console::No },
            { "web",    HandleWeb,    SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_guard_slipkik_rework()
{
    RegisterDungeonReworkCreatureAI(boss_guard_slipkik_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("slipkik", SlipkikTestCommands());
    RegisterSlipkikCourtMove();
}

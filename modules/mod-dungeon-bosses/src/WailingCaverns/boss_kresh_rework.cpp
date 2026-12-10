/*
 * mod-dungeon-bosses, Wailing Caverns D2: Kresh (3653), the old turtle of the river. Build spec
 * docs/dungeons/wailing-caverns-rework.md "Kresh" (S:598-733, Build spec 713-733); handoff section 3.5 D2 digest, 3.6,
 * 3.8 (his corridor), 3.9 drill row 3 and the user's rulings in section 10: #14 B (he stays faction 7, neutral: he
 * never aggroes, keeps path 273680 and the group opens the fight by attacking him), #26 B amended (the window "on his
 * back" is a stun on the stock turtle, CDI 5126, with V's stun stars SV 8538; no flip, no new model, no Zzz), #28 A
 * (stun immune, set 1977: the script holds him itself), #10 A (the bots' baiter stands on BM's LongestRay). Bound by
 * apps/dbc-tools source/npcs/wailing_caverns/kresh.py (S0's binding); pure rules: KreshLogic.h.
 *
 *   KR1 Ancient Shell: damage taken -50% (heroic -75%) the whole fight but the window on his back.
 *   KR2 Shell Slide at 10 s, then every 20 s from a slide's start (never sooner than 6 s after the last chain ended):
 *       he stops, pulls into his shell (a 2.5 s bar, emote line 0) and a 6 yd lane locks from him through the farthest
 *       player (nobody in water over 1.5 yd deep) to the wall behind them (the engine's first collision out to 120
 *       yd, or the corridor's edge). The lane lands as the bar ends: 40% (heroic 60%) and Weakened to everyone in it,
 *       the baiter and the tank included; he slides down it at 35 yd/s. A run of 30 yd or more cracks him on the
 *       wall: he is on his back for 8 s (KR4). A shorter run just stops him (emote line 2). Each impact sends a
 *       Cavern Quake (KR3).
 *   KR3 Cavern Quake: 5% (heroic 8%) to everyone in the fight at every impact, unavoidable.
 *   KR4 On his back (8 s, emote line 1): the shell is off, he takes double damage (Flipped), and the script holds him
 *       stunned (SetControlled: his stun immunity blocks player stuns only, rule 8) under the stock stun stars.
 *   KR5 Righting Spin in the window's last 2 s (a bar and emote line 3): 8 yd on him, 30% (heroic 60%), Weakened and
 *       a 5 yd push (validated against the corridor and the collision), the tank included.
 *   KR6 Crushing Bite: his swing every 3 s for 20% of the tank row (a guess; melee class: miss, dodge, parry and
 *       armor apply), in place of his stock melee.
 *   KR7 heroic Ricochet: slide N has N legs (no cap; technical ceiling 16, logged); at each impact he caroms at the
 *       player then farthest from him, a new lane 1.5 s ahead (a 1.5 s bar); the flip needs every leg at 30 yd or
 *       more (ruling 25). Each used lane lingers 5 s as Churning Water (20% a second). A chain that ends without a
 *       flip adds a leg for good to every later slide (Unbroken, a stack on him).
 *   Bots: a standing carried line (no marker, no damage) from him to the bots' baiter (a ranged damage dealer bot,
 *       lowest guid, sticky) with BM's LongestRay drop spot and KeepFarthest, from the pull and after each chain until
 *       the next wind-up; the lanes, the churn and the spin are registry Zones (tags 660-664, drill row 3).
 *
 * Boss data: no kill order, no interrupt list, no dispel list (S:731). Every firing logs one INFO line
 * "wailing-caverns-build kresh <mechanic> ... hp=<pct> t=<s>"; `.dbtest wailing kresh info|state|slide|flip` fires one
 * on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (Kresh had no AI, spells or texts in stock).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "InstanceScript.h"
#include "KreshLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WcKresh;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using DungeonKit::Vec2;

namespace
{
    char constexpr kKey[] = "kresh";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The water over the floor under a unit (0 out of water): rule 5 as substituted ("a player in water over 1.5 yd
    // deep is never picked"; his cave is 81% wading water, one 8 sq yd poly reaches 2.0 yd, NAVMESH).
    float WaterDepth(Unit const* unit)
    {
        LiquidData const& liquid = unit->GetLiquidData();
        if (liquid.Status == LIQUID_MAP_NO_WATER || liquid.Level <= INVALID_HEIGHT
            || liquid.DepthLevel <= INVALID_HEIGHT)
            return 0.f;
        return std::max(0.f, liquid.Level - liquid.DepthLevel);
    }
}

struct boss_kresh_rework : public BossAI
{
    explicit boss_kresh_rework(Creature* creature)
        : BossAI(creature, BOSS_KRESH), _arena(KreshArena(), LeashOptions(kKey)), _corridor(KreshArena()),
        _pushes(std::make_shared<std::vector<ObjectGuid>>())
    {
    }

    enum class Phase : uint8
    {
        Fight,      // swinging; the next slide due
        Windup,     // the 2.5 s bar, the first lane locked
        LegMark,    // heroic: a later leg's lane drawn, 1.5 s
        Sliding,    // charging down a lane
        Flipped,    // on his back (8 s), Righting Spin in the last 2 s
    };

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

    // He is faction 7 (s10 #14 B): this runs when the group attacks him; he never opens a fight himself.
    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_KRESH;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        SetShell(true);
        _slideDue = Tune::kSlideFirstMs;
        _biteDue = Tune::kBiteEveryMs;
        Mechanic::NoteNextCastIn(me, SPELL_KR_SLIDE_CAST, Ms(Tune::kSlideFirstMs));
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("by={} at=({:.1f}, {:.1f}, {:.1f})", who ? who->GetName() : "none",
            me->GetPositionX(), me->GetPositionY(), me->GetPositionZ()));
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
        Log("death", Acore::StringFormat("slides={} legs={} flips={} impacts={} unbroken={} killer={}", _slides,
            _legs, _flips, _impacts, _unbroken, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        BossAI::MovementInform(type, id);
        if (type == POINT_MOTION_TYPE && id == kSlidePointId && _phase == Phase::Sliding)
            _arrived = true;    // the impact runs in UpdateAI (never inside the motion update)
    }

    void UpdateAI(uint32 diff) override
    {
        WailingCavernsRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his corridor, or nobody on it for 10 s: evading

        HandlePushes();
        Reassert(diff);
        switch (_phase)
        {
            case Phase::Fight:
                UpdateFight();
                break;
            case Phase::Windup:
            case Phase::LegMark:
                if (_clockMs >= _phaseAt)
                    LaunchLeg();
                break;
            case Phase::Sliding:
                if (_arrived || _clockMs >= _phaseAt)
                    Impact(_arrived ? "arrived" : "backstop");
                break;
            case Phase::Flipped:
                UpdateFlip();
                break;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KR6 the fight between slides: Crushing Bite and the bots' baiter line
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateFight()
    {
        if (_clockMs >= _slideDue && !me->HasUnitState(UNIT_STATE_CASTING))
        {
            if (!StartSlide(nullptr))
                _slideDue = _clockMs + Tune::kRetryMs;      // rule 15: nobody to aim at, or the bar refused
            return;
        }
        UpdateBaitLine();
        Bite();
    }

    // His swing on his own clock (his stock melee is never called): a due bite stays due while the victim is out of
    // reach.
    void Bite()
    {
        if (_clockMs < _biteDue || me->HasUnitState(UNIT_STATE_CASTING))
            return;
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
            return;
        int32 const amount = int32(DungeonKit::RefFlatOn(me, victim, Tune::kBitePct(_heroic)));
        me->CastCustomSpell(victim, SPELL_KR_CRUSHING_BITE, &amount, nullptr, nullptr, true);
        _biteDue = _clockMs + Tune::kBiteEveryMs;
        ++_bites;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KR2 / KR7 Shell Slide and Ricochet
    // ----------------------------------------------------------------------------------------------------------------

    // The first leg. `forced`: the `.dbtest` player (else the farthest).
    bool StartSlide(Player* forced)
    {
        Player* aim = forced ? forced : Farthest();
        if (!aim)
        {
            Log("slide-none", "nobody to aim at (rule 15: again in 1 s)");
            return false;
        }
        Lane const lane = AimLane(aim);
        CancelBaitLine();
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetFacingTo(lane.bearing);
        SpellCastResult const result = me->CastSpell(me, SPELL_KR_SLIDE_CAST, false);
        if (result != SPELL_CAST_OK)
        {
            Log("slide-refused", Acore::StringFormat("result={}", uint32(result)));
            ResumeFight();
            return false;   // rule 15: tried again in 1 s, no lane drawn
        }
        ++_slides;
        LegCount const count = LegsFor(_heroic, _slides, _unbroken);
        if (count.ceilingHit)
            Log("leg-ceiling", Acore::StringFormat("slide={} unbroken={} legs={} (rule 48: technical ceiling)",
                _slides, _unbroken, count.legs));
        _chain = Chain();
        _chain.startMs = _clockMs;
        _chain.legs = count.legs;
        Talk(EMOTE_KR_SLIDE, aim);
        bool const drawn = DrawLane(lane, Tune::kSlideWindupMs, TAG_KR_SLIDE);
        _phase = Phase::Windup;
        _phaseAt = _clockMs + Tune::kSlideWindupMs;
        Log("slide", Acore::StringFormat("n={} legs={} aim={} tank={} dist={:.1f} reach={} lane={:.1f} run={:.1f} "
            "edge={} drawn={} pct={:.0f} tag={}", _slides, count.legs, aim->GetName(), aim == me->GetVictim() ? 1 : 0,
            AimDist(aim), AimReached(aim, lane) ? 1 : 0, lane.length, lane.run, lane.atEdge ? 1 : 0, drawn ? 1 : 0,
            Tune::kLanePct(_heroic), uint32(TAG_KR_SLIDE)));
        return true;
    }

    // A later leg (heroic): from the impact, at the player then farthest, drawn 1.5 s ahead.
    void NextLeg()
    {
        Player* aim = Farthest();
        if (!aim)
        {
            Log("ricochet-none", "nobody to aim at: the chain ends here");
            EndChain();
            return;
        }
        Lane const lane = AimLane(aim);
        me->SetFacingTo(lane.bearing);
        SpellCastResult const result = me->CastSpell(me, SPELL_KR_RICOCHET_CAST, false);
        if (result != SPELL_CAST_OK)
            Log("ricochet-bar-refused", Acore::StringFormat("result={} (the lane still lands)", uint32(result)));
        bool const drawn = DrawLane(lane, Tune::kLegWarnMs, TAG_KR_RICOCHET);
        _phase = Phase::LegMark;
        _phaseAt = _clockMs + Tune::kLegWarnMs;
        Log("ricochet", Acore::StringFormat("leg={}/{} aim={} tank={} dist={:.1f} reach={} lane={:.1f} run={:.1f} "
            "edge={} drawn={} pct={:.0f} tag={}", _chain.runs.size() + 1, _chain.legs, aim->GetName(),
            aim == me->GetVictim() ? 1 : 0, AimDist(aim), AimReached(aim, lane) ? 1 : 0, lane.length, lane.run,
            lane.atEdge ? 1 : 0, drawn ? 1 : 0, Tune::kLanePct(_heroic), uint32(TAG_KR_RICOCHET)));
    }

    // The logs' aim distance and whether the lane reaches them (PickFarthest's Reaches; `lane=` is the lane's own
    // length, to its first collision, not the aim's distance).
    float AimDist(Unit const* aim) const
    {
        return me->GetExactDist2d(aim);
    }

    bool AimReached(Unit const* aim, Lane const& lane) const
    {
        Candidate c;
        c.distance = AimDist(aim);
        c.reach = lane.length;
        return Reaches(c);
    }

    // The lane from his spot through `aim` to the wall (the charge's own collision test, the relative-angle form: the
    // five-argument overload adds his orientation to an absolute angle, BM-W1) or the corridor's edge.
    Lane AimLane(Unit const* aim) const
    {
        Vec2 const from = DungeonKit::PlaneOf(me);
        Vec2 const to = DungeonKit::PlaneOf(aim);
        float const bearing = DungeonKit::Distance(from, to) < 0.5f ? me->GetOrientation()
            : DungeonKit::BearingTo(from, to);
        Position const wall = me->GetFirstCollisionPosition(Tune::kRayYd, bearing - me->GetOrientation());
        float const wallYd = me->GetExactDist2d(wall.GetPositionX(), wall.GetPositionY());
        return LaneFrom(_corridor, from, bearing, wallYd, me->GetPositionZ());
    }

    // The lane's registry Zone, fixed at registration (it never follows him or the aim). False: too short to draw.
    bool DrawLane(Lane const& lane, uint32 warnMs, uint32 tag)
    {
        _lane = lane;
        _laneZ = me->GetPositionZ();
        if (lane.length < Tune::kMinRunYd)
            return false;
        float const pct = Tune::kLanePct(_heroic);
        Position const a(lane.from.x, lane.from.y, _laneZ, lane.bearing);
        Position const b(lane.to.x, lane.to.y, _laneZ, lane.bearing);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(a), BossMechanics::Anchor(b), Tune::kLaneWidthYd,
            Ms(warnMs));
        ref.Damage(pct).TankDamage(pct).Spell(SPELL_KR_SLIDE_HIT).Weakened().Within(FloorBounds(BOSS_KRESH)).Tag(tag);
        Track(ref.Handle());
        return true;
    }

    // The lane has landed (the registry's own timer): he slides down it; heroic leaves the churn behind.
    void LaunchLeg()
    {
        Lane const lane = _lane;
        _chain.runs.push_back(lane.run);
        ++_legs;
        if (_heroic && lane.length >= Tune::kMinRunYd)
            Churn(lane);
        if (lane.run <= 0.f)
        {
            _arrived = true;    // against the wall already: the impact on the spot
            _phase = Phase::Sliding;
            _phaseAt = _clockMs;
            return;
        }
        Vec2 const end = SlideEnd(lane);
        _arrived = false;
        _phase = Phase::Sliding;
        _phaseAt = _clockMs + SlideMs(lane.run) + Tune::kArriveSlackMs;
        me->CastSpell(me, SPELL_KR_SLIDE_LOOK, true);
        me->GetMotionMaster()->MoveCharge(end.x, end.y, FloorZ(end), Tune::kSlideSpeedYdPerSec, kSlidePointId,
            nullptr, false, lane.bearing);
    }

    // KR7 Churning Water: the used lane lingers 5 s, 20% a second (its first tick a second from now).
    void Churn(Lane const& lane)
    {
        DungeonKit::LingerSpec linger;
        linger.duration = Ms(Tune::kChurnMs);
        linger.tick = Ms(Tune::kChurnTickMs);
        linger.pct = Tune::kChurnPct;
        linger.spellId = SPELL_KR_CHURNING_WATER;
        linger.slow = false;
        linger.tag = TAG_KR_CHURN;
        Position const a(lane.from.x, lane.from.y, _laneZ, lane.bearing);
        Position const b(lane.to.x, lane.to.y, _laneZ, lane.bearing);
        MechanicRef ref = DungeonKit::Linger(me, BossMechanics::Shapes::Line(BossMechanics::Anchor(a),
            BossMechanics::Anchor(b), Tune::kLaneWidthYd), linger);
        ref.Within(FloorBounds(BOSS_KRESH));
        Track(ref.Handle());
    }

    // An impact: the quake, then the next leg or the chain's end.
    void Impact(char const* why)
    {
        _arrived = false;
        ++_impacts;
        me->CastSpell(me, SPELL_KR_QUAKE_LOOK, true);
        uint32 const hit = Quake();
        float const run = _chain.runs.empty() ? 0.f : _chain.runs.back();
        Log("impact", Acore::StringFormat("why={} leg={}/{} run={:.1f} quake={} pct={:.0f}", why, _chain.runs.size(),
            _chain.legs, run, hit, Tune::kQuakePct(_heroic)));
        if (_chain.runs.size() < _chain.legs)
            NextLeg();
        else
            EndChain();
    }

    // KR3 Cavern Quake: everyone in the fight, unavoidable (a script hit, no Weakened).
    uint32 Quake()
    {
        std::vector<Player*> const players = FightPlayers();
        for (Player* player : players)
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, Tune::kQuakePct(_heroic)));
            me->CastCustomSpell(player, SPELL_KR_CAVERN_QUAKE, &amount, nullptr, nullptr, true);
        }
        return uint32(players.size());
    }

    // The flip (every leg 30 yd or more), else a thud (heroic: one more leg for good).
    void EndChain()
    {
        bool const flip = FlipEarned(_chain.runs);
        std::string runs;
        for (float run : _chain.runs)
            runs += Acore::StringFormat("{}{:.0f}", runs.empty() ? "" : "/", run);
        Log("chain", Acore::StringFormat("slide={} legs={} runs={} flip={}", _slides, _chain.runs.size(),
            runs.empty() ? "-" : runs, flip ? 1 : 0));
        if (flip)
        {
            StartFlip();
            return;
        }
        Talk(EMOTE_KR_SHORT);
        if (_heroic)
        {
            ++_unbroken;
            SetUnbroken();
            Log("unbroken", Acore::StringFormat("stacks={} next-legs={}", _unbroken,
                LegsFor(true, _slides + 1, _unbroken).legs));
        }
        _slideDue = NextSlideDue(_chain.startMs, _clockMs);
        ResumeFight();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // KR4 / KR5 on his back, Righting Spin
    // ----------------------------------------------------------------------------------------------------------------

    void StartFlip()
    {
        Talk(EMOTE_KR_FLIP);
        SetShell(false);
        me->CastSpell(me, SPELL_KR_FLIPPED, true);
        // #26 B amended: the stunned state itself (no stun spell: he is stun immune, set 1977, and that set blocks
        // player stuns only); his own Flipped look carries no stun mechanic, so nothing in the set strips it (rule 8).
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_STUNNED);
        _phase = Phase::Flipped;
        _flipStartMs = _clockMs;
        _spinDrawn = false;
        ++_flips;
        Log("flip", Acore::StringFormat("n={} ms={} taken=+{:.0f}%", _flips, Tune::kFlipMs, Tune::kFlippedTakenPct));
    }

    void UpdateFlip()
    {
        uint64 const in = _clockMs - _flipStartMs;
        if (!_spinDrawn && in >= Tune::kSpinAtMs)
            StartSpin();
        if (in >= Tune::kFlipMs)
            EndFlip();
    }

    void StartSpin()
    {
        _spinDrawn = true;
        Talk(EMOTE_KR_SPIN);
        // The bar (SPELL_ATTR5_ALLOW_WHILE_STUNNED): the circle is the hit, so a refused bar only loses the look.
        SpellCastResult const result = me->CastSpell(me, SPELL_KR_SPIN_CAST, false);
        float const pct = Tune::kSpinPct(_heroic);
        std::weak_ptr<std::vector<ObjectGuid>> queue = _pushes;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kSpinRadiusYd,
            Ms(Tune::kSpinWarnMs));
        ref.Damage(pct).TankDamage(pct).Spell(SPELL_KR_SPIN_HIT).Weakened().Within(FloorBounds(BOSS_KRESH))
            .Tag(TAG_KR_SPIN).OnHit([queue](Unit* hit)
            {
                if (!hit || !hit->ToPlayer())
                    return;
                if (std::shared_ptr<std::vector<ObjectGuid>> q = queue.lock())
                    q->push_back(hit->GetGUID());
            });
        Track(ref.Handle());
        Log("spin", Acore::StringFormat("r={:.0f} warn={}ms pct={:.0f} bar={} tag={}", Tune::kSpinRadiusYd,
            Tune::kSpinWarnMs, pct, uint32(result), uint32(TAG_KR_SPIN)));
    }

    void EndFlip()
    {
        if (me->HasUnitState(UNIT_STATE_STUNNED))
            me->SetControlled(false, UNIT_STATE_STUNNED);
        me->RemoveAurasDueToSpell(SPELL_KR_FLIPPED);
        SetShell(true);
        _slideDue = NextSlideDue(_chain.startMs, _clockMs);
        Log("upright", Acore::StringFormat("next-slide={}s", (_slideDue - _clockMs) / 1000));
        ResumeFight();
    }

    // KR5's push (queued from the circle's OnHit): 5 yd straight away from him, landing inside the corridor and short
    // of the first collision (rule 44).
    void HandlePushes()
    {
        if (_pushes->empty())
            return;
        std::vector<ObjectGuid> const guids = std::move(*_pushes);
        _pushes->clear();
        Vec2 const boss = DungeonKit::PlaneOf(me);
        for (ObjectGuid const& guid : guids)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(player) || !player->IsInMap(me))
                continue;
            Vec2 const at = DungeonKit::PlaneOf(player);
            Vec2 const target = PushTarget(boss, at, me->GetOrientation());
            float const bearing = DungeonKit::BearingTo(at, target);
            Position const land = player->GetFirstCollisionPosition(Tune::kSpinPushYd,
                bearing - player->GetOrientation());
            Vec2 const landing{ land.GetPositionX(), land.GetPositionY() };
            float const yd = DungeonKit::Distance(at, landing);
            if (yd < 1.f || !_corridor.Contains(landing, land.GetPositionZ()))
            {
                Log("push-refused", Acore::StringFormat("player={} yd={:.1f}", player->GetName(), yd));
                continue;
            }
            DungeonKit::JumpTo(player, Position(landing.x, landing.y, land.GetPositionZ(), bearing),
                Tune::kSpinPushSpeedXY, Tune::kSpinPushSpeedZ);
            Log("push", Acore::StringFormat("player={} yd={:.1f}", player->GetName(), yd));
        }
    }

    void ResumeFight()
    {
        _phase = Phase::Fight;
        _arrived = false;
        me->SetCombatMovement(true);
        if (Unit* victim = me->GetVictim())
        {
            me->GetMotionMaster()->Clear();
            me->GetMotionMaster()->MoveChase(victim);
        }
        Mechanic::NoteNextCastIn(me, SPELL_KR_SLIDE_CAST, Ms(_slideDue > _clockMs ? _slideDue - _clockMs : 0));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots' baiter line (S:706-708, BM-W1 "Notes for D2": a Bait carries no drop rule, so a carried Line on the
    // baiter carries LongestRay until the lane locks)
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateBaitLine()
    {
        Player* carrier = Baiter();
        if (!carrier)
        {
            CancelBaitLine();
            return;
        }
        bool const live = _baitLine && _clockMs + Tune::kRetryMs * 3 < _baitLineUntil;
        if (live && carrier->GetGUID() == _baitCarrier)
            return;     // renewed before it would ever resolve on its carrier
        CancelBaitLine();
        BossMechanics::Eligibility only;
        only.carriers.insert(carrier->GetGUID());
        only.playersOnly = true;
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(me), BossMechanics::Anchor(carrier), 2.f,
            Ms(Tune::kBaitLineMs));
        ref.NoTelegraph().Eligible(only).DropSpot(BossMechanics::DropSpotRule().ClearLine()
            .KeepFarthest(Tune::kBaitLeadYd).LongestRay(0.f, Tune::kRayYd).MaxRange(Tune::kBaitMaxRangeYd)
            .Within(FloorBounds(BOSS_KRESH))).Tag(TAG_KR_BAIT_LINE);
        _baitLine = ref.Handle();
        _baitLineUntil = _clockMs + Tune::kBaitLineMs;
        if (carrier->GetGUID() != _baitCarrier)
            Log("bait-line", Acore::StringFormat("carrier={} tag={}", carrier->GetName(), uint32(TAG_KR_BAIT_LINE)));
        _baitCarrier = carrier->GetGUID();
    }

    void CancelBaitLine()
    {
        if (_baitLine)
            Mechanic::Cancel(me, _baitLine);
        _baitLine = MechanicHandle();
        _baitLineUntil = 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks
    // ----------------------------------------------------------------------------------------------------------------

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    // `withReach`: each one's lane length too (one collision cast a player; PickFarthest only).
    std::vector<Candidate> Candidates(std::vector<Player*> const& players, bool withReach = false) const
    {
        std::vector<Candidate> out;
        out.reserve(players.size());
        BossMechanics::RoleProvider const& roles = BossMechanics::GetRoleProvider();
        for (Player* player : players)
        {
            Candidate c;
            c.id = player->GetGUID().GetRawValue();
            c.distance = me->GetExactDist2d(player);
            c.waterDepth = WaterDepth(player);
            if (withReach)
                c.reach = AimLane(player).length;
            c.bot = IsBotPlayer(player);
            BossMechanics::Role const role = roles.Get(me, player);
            c.tank = role == BossMechanics::Role::Tank || player == me->GetVictim();
            c.healer = role == BossMechanics::Role::Healer;
            c.melee = role == BossMechanics::Role::Damage && BossMechanics::IsMeleeDamageDealer(player);
            out.push_back(c);
        }
        return out;
    }

    Player* Farthest() const
    {
        std::vector<Player*> const players = FightPlayers();
        std::optional<std::size_t> const pick = PickFarthest(Candidates(players, true));
        return pick ? players[*pick] : nullptr;
    }

    Player* Baiter() const
    {
        std::vector<Player*> const players = FightPlayers();
        std::optional<std::size_t> const pick = PickBaiter(Candidates(players), _baitCarrier.GetRawValue());
        return pick ? players[*pick] : nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Auras (rule 25: reasserted every second)
    // ----------------------------------------------------------------------------------------------------------------

    void SetShell(bool on)
    {
        uint32 const want = _heroic ? SPELL_KR_ANCIENT_SHELL_H : SPELL_KR_ANCIENT_SHELL;
        uint32 const other = _heroic ? SPELL_KR_ANCIENT_SHELL : SPELL_KR_ANCIENT_SHELL_H;
        me->RemoveAurasDueToSpell(other);
        if (!on)
        {
            me->RemoveAurasDueToSpell(want);
            return;
        }
        if (!me->HasAura(want))
            me->CastSpell(me, want, true);
    }

    void SetUnbroken()
    {
        uint32 const have = DungeonKit::Stacks(me, SPELL_KR_UNBROKEN, me->GetGUID());
        if (have == _unbroken)
            return;
        DungeonKit::AddStacks(me, SPELL_KR_UNBROKEN, int32(_unbroken) - int32(have), me, Tune::kUnbrokenAuraMax);
    }

    void Reassert(uint32 diff)
    {
        _reassertMs += diff;
        if (_reassertMs < Tune::kReassertMs)
            return;
        _reassertMs = 0;
        if (_phase != Phase::Flipped)
            SetShell(true);
        if (_heroic)
            SetUnbroken();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest wailing kresh` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Slide,
        Flip,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Kresh must be in combat (attack him first: he is neutral).";
        if (_phase != Phase::Fight || me->HasUnitState(UNIT_STATE_CASTING))
            return "He is sliding, on his back or casting already.";
        Player* forced = CountsAsPlayer(who) ? who : nullptr;
        switch (mechanic)
        {
            case TestMechanic::Slide:
                if (!StartSlide(forced))
                    return "No slide (nobody to aim at, or the bar was refused).";
                break;
            case TestMechanic::Flip:
                _chain = Chain();
                _chain.startMs = _clockMs;
                StartFlip();
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        static char const* const kPhase[] = { "fight", "windup", "leg-mark", "sliding", "flipped" };
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} slides={} legs={} chain={}/{} flips={} "
            "impacts={} bites={} unbroken={} next-legs={} next-slide={}s bait={} shell={}", _clockMs / 1000,
            _heroic ? 1 : 0, me->GetHealthPct(), kPhase[uint8(_phase)], _slides, _legs, _chain.runs.size(),
            _chain.legs, _flips, _impacts, _bites, _unbroken, LegsFor(_heroic, _slides + 1, _unbroken).legs,
            _slideDue > _clockMs ? (_slideDue - _clockMs) / 1000 : 0, _baitLine ? 1 : 0,
            me->HasAura(_heroic ? SPELL_KR_ANCIENT_SHELL_H : SPELL_KR_ANCIENT_SHELL) ? 1 : 0);
    }

private:
    struct Chain
    {
        uint64 startMs = 0;
        uint32 legs = 1;
        std::vector<float> runs;    // one per leg slid
    };

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    // The floor under a point of his water (wading: the bed under the surface), near his own height.
    float FloorZ(Vec2 p) const
    {
        float const h = me->GetMap()->GetHeight(me->GetPhaseMask(), p.x, p.y, me->GetPositionZ() + 5.f, true);
        return h > INVALID_HEIGHT ? h : me->GetPositionZ();
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        _live.push_back(handle);
        if (_live.size() > 64)      // the oldest lanes resolved long ago
            _live.erase(_live.begin(), _live.begin() + 32);
    }

    // RB-1: every aura, shape, hold, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        CancelBaitLine();
        _baitCarrier.Clear();
        if (me->HasUnitState(UNIT_STATE_STUNNED))
            me->SetControlled(false, UNIT_STATE_STUNNED);
        for (uint32 spell : { uint32(SPELL_KR_ANCIENT_SHELL), uint32(SPELL_KR_ANCIENT_SHELL_H),
            uint32(SPELL_KR_FLIPPED), uint32(SPELL_KR_UNBROKEN) })
            me->RemoveAurasDueToSpell(spell);
        me->SetCombatMovement(true);
        _pushes->clear();
        _chain = Chain();
        _lane = Lane();
        _laneZ = 0.f;
        _phase = Phase::Fight;
        _phaseAt = 0;
        _clockMs = 0;
        _slideDue = 0;
        _biteDue = 0;
        _flipStartMs = 0;
        _reassertMs = 0;
        _slides = 0;
        _legs = 0;
        _flips = 0;
        _impacts = 0;
        _bites = 0;
        _unbroken = 0;
        _arrived = false;
        _spinDrawn = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _corridor;
    std::shared_ptr<std::vector<ObjectGuid>> _pushes;   // Righting Spin's hits (OnHit), pushed in UpdateAI
    std::vector<MechanicHandle> _live;
    MechanicHandle _baitLine;
    ObjectGuid _baitCarrier;
    Chain _chain;
    Lane _lane;
    float _laneZ = 0.f;
    Phase _phase = Phase::Fight;
    uint64 _phaseAt = 0;
    uint64 _clockMs = 0;            // ms since the pull: every timer of the fight
    uint64 _slideDue = 0;
    uint64 _biteDue = 0;
    uint64 _flipStartMs = 0;
    uint64 _baitLineUntil = 0;
    uint32 _reassertMs = 0;
    uint32 _slides = 0;
    uint32 _legs = 0;
    uint32 _flips = 0;
    uint32 _impacts = 0;
    uint32 _bites = 0;
    uint32 _unbroken = 0;           // heroic: chains that ended without a flip (one leg each for good)
    bool _heroic = false;
    bool _arrived = false;
    bool _spinDrawn = false;
};

namespace
{
    boss_kresh_rework* FindKreshAI(ChatHandler* handler)
    {
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_KRESH);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_kresh_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Kresh is not running boss_kresh_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_kresh_rework::TestMechanic mechanic, char const* what)
    {
        boss_kresh_rework* ai = FindKreshAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Kresh: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return WailingCavernsTest::ShowBossInfo(handler, NPC_KRESH, BOSS_KRESH);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_kresh_rework* ai = FindKreshAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Kresh: {}", ai->TestState());
        return true;
    }

    bool HandleSlide(ChatHandler* handler)
    {
        return Fire(handler, boss_kresh_rework::TestMechanic::Slide,
            "Shell Slide (KR2: the lane through the selected player, else the farthest; heroic: the chain's legs)");
    }

    bool HandleFlip(ChatHandler* handler)
    {
        return Fire(handler, boss_kresh_rework::TestMechanic::Flip,
            "on his back (KR4: 8 s, double damage, Righting Spin in the last 2 s)");
    }

    ChatCommandTable const& KreshTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "slide", HandleSlide, SEC_GAMEMASTER, Console::No },
            { "flip",  HandleFlip,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_kresh_rework()
{
    RegisterDungeonReworkCreatureAI(boss_kresh_rework, WailingCavernsRework::kInstanceScriptName);
    WailingCavernsTest::RegisterBoss("kresh", KreshTestCommands());
}

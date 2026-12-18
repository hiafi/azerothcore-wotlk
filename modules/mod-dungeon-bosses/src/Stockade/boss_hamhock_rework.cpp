/*
 * mod-dungeon-bosses, Stormwind Stockade D5: Hamhock (1717), normal (25) and heroic (60). Build spec: SP 1174-1388
 * (HH1-HH6, Build spec 1325), rulings 26-28; handoff section 3.5 D5 digest, rules 1-56 and the kick table,
 * sections 3.6, 3.8 (his round hall), 3.9 row 6, section 7 #19 A, #22 A, #28 A, section 10 (#20: Bazil fights in this
 * hall after him).
 * Replaces SmartAI 1717 (dropped by the S0 rev: Chain Lightning 421, Bloodlust 6742 twice, the aggro line; both stock
 * spells re-made as copies in the slice, rule 16); his two Insurgents 79099 and 79101 are deleted by the S0 rev. Bound
 * by apps/dbc-tools source/npcs/stormwind_stockade/hamhock.py; numbers in HamhockLogic.h, health in StockadeRework.h
 * Health; his texts in rev_hamhock_stormwind_stockade.sql.
 *
 *   Pull       the stock yell (group 0); a persistent registry Spread on every player for the whole fight (8 yd; heroic
 *              8 yd + 1.2 yd a Static stack through BM-S's RadiusPerStack, s7 #19 A, the larger radius of a pair,
 *              #22 A). The Spread deals nothing (ORCH-NOTES F-1 [BM-S -> D5]): Chain Lightning hits through
 *              SpreadReaches, so nobody is hit twice.
 *   HH1        Guard Toss: the GuardToss trick (HostageTrickToss.cpp) on his trio's living guards (trio 3, by
 *              instance data, never by distance: RB-3): normal one guard every 15 s from 10 s, heroic two every 12 s
 *              from 10 s. PT1 (user 2026-12-18): a caught guard stays where he was caught, kneeling (no walk back, no
 *              pile chain), and a volley picks from the living guards not scooped or in the air, wherever they are;
 *              the instance still rebuilds the pile at a wipe. PT1: the volley's guards one after another: he charges
 *              to the guard (Charge 100's look), scoops (the bar) and throws there, then the next (heroic two), then
 *              goes back to his victim; Chain Lightning and the Crush wait from the first charge to the last throw. A
 *              charge that does not arrive in time throws from where he stands. A dropped guard: Blood on the Stone
 *              (one stack per dead guard, cap 3), the yell, the lost report (rule 39).
 *   HH2        Bodies. Normal: with no free live guard and one dead, a dead guard's body (8 yd red circle, 40%,
 *              Weakened) at a random player's spot in place of the guard. Heroic: dead inmates (Dead Inmate 301525)
 *              with every volley, 0 then one more each, technical ceiling 12 (rule 48, logged), 6 yd red circles clear
 *              of the gold ones, 60%, no Weakened (s7 #28 A).
 *   HH3        Chain Lightning: a 2 s Nature cast (InterruptFlags 0) at a random player, tank included (rule 46: not
 *              the last target when another is there); the target takes 20% / 30%, then it jumps breadth first to
 *              every player a struck one reaches (the Spread's own rule), 30% / 50% and Weakened each. Every 10 s from
 *              5 s, every 6 s under Bloodlust. Heroic: each cast adds a Static stack on every player (ceiling 25,
 *              logged); a catch clears the catcher's.
 *   HH4        "I'll crush you!": the yell, a 2 s Physical bar, a 5 yd circle on the tank's spot (heroic: on the tank
 *              for the first 1 s), 40% / 60% and Weakened, the tank row on the tank. Every 20 s from 15 s.
 *   HH5        Bloodlust: his own copy on himself, 20 s every 40 s from 20 s, Magic (the descriptor's purge, a
 *              reward); the lightning comes every 6 s while it is up.
 *   Death      the instance commits the trio and summons Bazil's party (the gate): nothing here. Every registry shape,
 *              body prop, walk and player aura of his goes with the fight (s10 #20: Bazil fights on this floor next).
 *
 * Every firing logs one INFO line "stockade-build hamhock <mechanic> ... hp=<his health %> t=<fight s>"; `.dbtest
 * stockade hamhock <mechanic>` fires one (toss, chain, crush, bloodlust, static, body) and `state` prints the fight.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "HamhockLogic.h"
#include "HostageTricks.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "MovementTypedefs.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StockadeKit.h"
#include "StockadeRework.h"
#include "StockadeTestCommand.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace StockadeRework;
using namespace StockadeHamhock;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "hamhock";

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::size_t RandomIndex(std::size_t n)
    {
        return n > 1 ? std::size_t(urand(0, uint32(n - 1))) : 0;
    }
}

struct boss_hamhock_rework : public BossAI
{
    explicit boss_hamhock_rework(Creature* creature)
        : BossAI(creature, BOSS_HAMHOCK), _arena(HamhockArena(), LeashOptions(kKey)), _hall(HamhockArena()),
        _bounds(HamhockFloorBounds())
    {
    }

    // Every line carries his health and the fight clock, as Targorr's and Bruegal's do (CLEAR1 DIAG: a clear reads
    // his DPS progress from them).
    void LogHh(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("{}{}hp={:.1f} t={:.1f}", detail,
            detail.empty() ? "" : " ", me->GetHealthPct(), float(_now) / 1000.f));
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _tossAt = Tune::kTossFirstMs(_heroic);
        _chainAt = Tune::kChainFirstMs;
        _crushAt = Tune::kCrushFirstMs;
        _lustAt = Tune::kLustFirstMs;
        MakeTosses();

        Talk(SAY_CRUSH);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_HAMHOCK;
        Mechanic::BeginEncounter(me, options);
        Describe();
        RegisterSpread("pull");
        _arena.Engage(me);
        LogHh("engage", Acore::StringFormat("heroic={} who={} living={}", _heroic ? 1 : 0,
            who ? who->GetName() : "-", LivingGuards().size()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogHh("evade", Acore::StringFormat("reason={} volleys={} dropped={}", uint32(why), _volleys, _dropped));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogHh("death", Acore::StringFormat("killer={} volleys={} caught={} dropped={} bodies={} chains={} crushes={} "
            "lusts={} living={}", killer ? killer->GetName() : "-", _volleys, _caught, _dropped, _bodies, _chains,
            _crushes, _lusts, LivingGuards().size()));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // PT1: his charge to a guard arrived (MoveCharge's point).
    void MovementInform(uint32 type, uint32 id) override
    {
        if (type == POINT_MOTION_TYPE && id == kPointChargeGuard && _run.step == RunStep::Charging)
            _run.arrived = true;
    }

    // HH3: the bar finished, the bolt lands and jumps.
    void OnSpellCast(SpellInfo const* spell) override
    {
        if (spell && spell->Id == SPELL_CHAIN_LIGHTNING)
            ResolveChain();
    }

    // Rule 15: a bar that ended with no cast (InterruptFlags 0: only his death or a reset ends one) leaves nothing.
    void OnSpellFailed(SpellInfo const* spell) override
    {
        if (!spell)
            return;
        if (spell->Id == SPELL_CHAIN_LIGHTNING && !_chainTarget.IsEmpty())
        {
            LogHh("chain-stopped", Acore::StringFormat("target={}", _chainName));
            _chainTarget.Clear();
        }
        else if (spell->Id == SPELL_CRUSH_BAR)
            EndCrush("bar-failed", true);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_TOSS:
                _tossAt = _now;
                break;
            case ACTION_TEST_CHAIN:
                _chainAt = _now;
                break;
            case ACTION_TEST_CRUSH:
                _crushAt = _now;
                break;
            case ACTION_TEST_BLOODLUST:
                _lustAt = _now;
                break;
            case ACTION_TEST_STATIC:
                if (_heroic)
                    for (Player* player : FightPlayers())
                        AddStatic(player, 5);
                break;
            case ACTION_TEST_BODY:
                QueueBodies(1, 0);
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_VOLLEYS:
                return _volleys;
            case DATA_TEST_DROPPED:
                return _dropped;
            case DATA_TEST_CAUGHT:
                return _caught;
            case DATA_TEST_CHAINS:
                return _chains;
            default:
                return 0;
        }
    }

    // `.dbtest stockade hamhock state`.
    std::string DescribeState() const
    {
        std::string tosses;
        for (auto const& toss : _tosses)
            if (toss)
                tosses += " | " + toss->Describe();
        return Acore::StringFormat("engaged={} heroic={} now={} | toss in {} chain in {} crush in {} lust in {} | "
            "volleys={} caught={} dropped={} bodies={} (live {}) chains={} crushes={} lusts={} blood={} spread={}{}",
            _engaged ? 1 : 0, _heroic ? 1 : 0, _now, Until(_tossAt), Until(_chainAt), Until(_crushAt), Until(_lustAt),
            _volleys, _caught, _dropped, _bodies, _flying.size(), _chains, _crushes, _lusts,
            DungeonKit::Stacks(me, SPELL_BLOOD_ON_THE_STONE), _spread ? 1 : 0, tosses);
    }

    void UpdateAI(uint32 diff) override
    {
        StockadeRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the tosses, the bodies and the Crush's marker move every tick, bar or not (L8).
        _now += diff;
        for (auto& toss : _tosses)
            if (toss)
                toss->Update(diff);
        UpdateBodies();
        UpdateCrush();
        CheckChainBar();
        UpdateRun();        // PT1: the volley's charges and scoops (a scoop is a bar: before the bar check)
        _reassertMs += diff;
        if (_reassertMs >= Tune::kReassertMs)
        {
            _reassertMs = 0;
            Reassert();
        }
        if (_now >= _lustAt)
            CastBloodlust();     // instant and triggered: it never waits on a bar
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;
        if (_run.step != RunStep::Idle)
            return;     // PT1 (user 2026-12-18): the Crush and the lightning wait until the volley's last throw

        if (_now >= _crushAt && StartCrush())
            return;
        if (_now >= _tossAt && StartVolley())
            return;
        if (_now >= _chainAt && StartChain())
            return;
        DoMeleeAttackIfReady();
    }

private:
    // ---- the players --------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his hall (rule 5, R-1-B m-3: the bolt's
    // target, the bodies' aims, Static and the jumps never reach a player in a doorway or the corridor).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _hall.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    // ---- HH1 Guard Toss -----------------------------------------------------------------------------------------

    void MakeTosses()
    {
        uint32 const helpers = Tune::kGuardsPerVolley(_heroic);
        for (uint32 i = 0; i < helpers && i < _tosses.size(); ++i)
        {
            HostageTricks::GuardTossSpec spec;
            spec.bossKey = kKey;
            spec.within = _bounds;
            spec.scoopMs = Tune::kScoopMs;
            spec.flightMs = Tune::kFlightMs;
            spec.circleRadiusYd = Tune::kCatchRadiusYd;
            spec.catchPct = Tune::kCatchPct(_heroic);
            spec.missAllPct = Tune::kDropAllPct(_heroic);
            spec.landMinFromPlayersYd = Tune::kLandMinYd;
            spec.landMaxFromPlayersYd = Tune::kLandMaxYd;
            spec.landFallbackMinYd = Tune::kLandFallbackMinYd;
            spec.walkBackToPile = false;    // PT1 (user 2026-12-18): a caught guard stays where he was caught
            // Both carry the emote: each throw has its own bar (PT1: one guard after another).
            spec.scoopText = EMOTE_TOSS;
            spec.onEnd = [this](ObjectGuid victim, HostageTricks::Outcome outcome) { OnTossEnd(victim, outcome); };
            _tosses[i] = HostageTricks::MakeGuardToss(me, spec);
        }
    }

    std::vector<Creature*> LivingGuards() const
    {
        InstanceScript* instance = StockadeInstance(me);
        return instance ? LivingTrioGuards(instance, TRIO_HAMHOCK) : std::vector<Creature*>{};
    }

    // PT1 (user 2026-12-18): the guards a volley may throw: living, on the pile or where they were caught, not
    // scooped or in the air (_inToss).
    std::vector<Creature*> FreeGuards() const
    {
        std::vector<Creature*> out;
        for (Creature* guard : LivingGuards())
            if (guard && !_inToss.count(guard->GetGUID()))
                out.push_back(guard);
        return out;
    }

    uint32 DeadGuards() const
    {
        return kGuardsPerTrio - std::min<uint32>(kGuardsPerTrio, uint32(LivingGuards().size()));
    }

    bool StartVolley()
    {
        std::vector<Creature*> pool = FreeGuards();
        std::size_t const freeCount = pool.size();
        uint32 const dead = DeadGuards();
        uint32 throwGuards = 0;
        uint32 bodies = 0;
        uint32 bodyDisplay = 0;
        if (_heroic)
        {
            throwGuards = GuardsThisVolley(true, uint32(freeCount));
            bool ceiling = false;
            bodies = BodiesThisVolley(true, _volleys, &ceiling);
            if (ceiling && !_bodyCeilingLogged)
            {
                _bodyCeilingLogged = true;
                LogHh("bodies-ceiling", Acore::StringFormat("volley={} bodies={} (rule 48: technical, not a design "
                    "cap)", _volleys, bodies));
            }
        }
        else
        {
            switch (NormalVolleyKind(uint32(freeCount), dead))
            {
                case NormalVolley::Guard:
                    throwGuards = 1;
                    break;
                case NormalVolley::Body:
                    bodies = 1;
                    bodyDisplay = DeadGuardDisplay();
                    break;
                case NormalVolley::None:
                    _tossAt = _now + Tune::kBarRetryMs;     // every living guard is in the air (technical)
                    return false;
            }
        }

        // The guards: distinct random free ones, one after another (PT1: StartRun charges to each in turn).
        std::vector<ObjectGuid> picks;
        for (uint32 i = 0; i < throwGuards && !pool.empty(); ++i)
        {
            std::size_t const pick = RandomIndex(pool.size());
            picks.push_back(pool[pick]->GetGUID());
            pool.erase(pool.begin() + pick);
        }
        if (!picks.empty())
        {
            _tossAt = NextDue(_tossAt, Tune::kTossEveryMs(_heroic), _now);
            LogHh("volley", Acore::StringFormat("count={} guards={} bodies={} free={} dead={} next_in={}",
                _volleys + 1, picks.size(), bodies, freeCount, dead, _tossAt - _now));
            StartRun(std::move(picks), bodies, bodyDisplay);
            return true;
        }
        if (bodies == 0)
        {
            _tossAt = _now + Tune::kBarRetryMs;     // rule 15: nothing to throw: again in a second
            LogHh("toss-refused", Acore::StringFormat("volley={} free={}", _volleys, freeCount));
            return false;
        }

        // Bodies only: his own bar and emote, where he stands.
        SpellCastResult const result = me->CastSpell(me, SPELL_TOSS_SCOOP, false);
        if (result != SPELL_CAST_OK)
        {
            _tossAt = _now + Tune::kBarRetryMs;
            LogHh("toss-refused", Acore::StringFormat("volley={} bodies-only result={}", _volleys, uint32(result)));
            return false;
        }
        Talk(EMOTE_TOSS);
        QueueBodies(bodies, bodyDisplay);
        _tossAt = NextDue(_tossAt, Tune::kTossEveryMs(_heroic), _now);
        LogHh("volley", Acore::StringFormat("count={} guards=0 bodies={} free={} dead={} next_in={}", _volleys + 1,
            bodies, freeCount, dead, _tossAt - _now));
        CountVolley();
        return true;
    }

    // A volley is counted at its first throw (a volley whose every guard was refused is retried, as before PT1).
    void CountVolley()
    {
        if (_heroic && _volleys == Tune::kHeroicShoutVolley)
            Talk(SAY_THROW_ALL);
        ++_volleys;
    }

    // ---- PT1 (user 2026-12-18): the charges, one guard after another ---------------------------------------------

    void StartRun(std::vector<ObjectGuid> guards, uint32 bodies, uint32 bodyDisplay)
    {
        _run = ChargeRun{};
        _run.guards = std::move(guards);
        _run.bodies = bodies;
        _run.bodyDisplay = bodyDisplay;
        ChargeNext();
    }

    // The next guard of the volley still free: charge to him (or scoop at once when already beside him). None left:
    // the volley is done.
    void ChargeNext()
    {
        while (_run.next < _run.guards.size())
        {
            ObjectGuid const guid = _run.guards[_run.next];
            Creature* guard = me->GetMap()->GetCreature(guid);
            if (!guard || !guard->IsAlive() || _inToss.count(guid))
            {
                LogHh("charge-skip", Acore::StringFormat("guard={} n={}/{} why={}", guid.GetCounter(), _run.next + 1,
                    _run.guards.size(), !guard ? "gone" : (!guard->IsAlive() ? "dead" : "in-toss")));
                ++_run.next;
                continue;
            }

            Vec2 const from = DungeonKit::PlaneOf(me);
            Vec2 const stop = ChargeStop(from, DungeonKit::PlaneOf(guard), Tune::kChargeStandOffYd);
            float const yd = DungeonKit::Distance(from, stop);
            _run.step = RunStep::Charging;
            _run.stepAt = _now;
            _run.timeoutAt = _now + ChargeTimeoutMs(yd);
            _run.stop = Position(stop.x, stop.y, guard->GetPositionZ(), 0.f);
            _run.arrived = yd <= Tune::kChargeArriveYd;     // already beside him: the scoop at once
            if (!_run.arrived)
            {
                me->CastSpell(me, SPELL_CHARGE_LOOK, true);
                me->GetMotionMaster()->MoveCharge(stop.x, stop.y, guard->GetPositionZ(), Tune::kChargeSpeedYd,
                    kPointChargeGuard, nullptr, true);
            }
            LogHh("charge", Acore::StringFormat("guard={} n={}/{} dist={:.1f} timeout_ms={}", guid.GetCounter(),
                _run.next + 1, _run.guards.size(), yd, _run.timeoutAt - _now));
            return;
        }
        EndRun("done");
    }

    void UpdateRun()
    {
        switch (_run.step)
        {
            case RunStep::Idle:
                return;
            case RunStep::Charging:
            {
                float const left = me->GetExactDist2d(_run.stop.GetPositionX(), _run.stop.GetPositionY());
                if (_run.arrived || left <= Tune::kChargeArriveYd)
                {
                    Scoop("arrived");
                    return;
                }
                if (_now < _run.timeoutAt)
                    return;

                // The path failed or he was held: off the charge, the scoop from where he stands.
                LogHh("charge-timeout", Acore::StringFormat("guard={} left={:.1f} after_ms={}",
                    _run.guards[_run.next].GetCounter(), left, _now - _run.stepAt));
                me->GetMotionMaster()->Clear();
                if (Unit* victim = me->GetVictim())
                    me->GetMotionMaster()->MoveChase(victim);
                Scoop("timeout");
                return;
            }
            case RunStep::Scooping:
            {
                ObjectGuid const guid = _run.guards[_run.next];
                bool const flying = _tosses[_run.helper] && _tosses[_run.helper]->InFlight();
                if (!flying && _inToss.count(guid) && _now < _run.stepAt + Tune::kScoopWaitMs)
                    return;

                LogHh("charge-thrown", Acore::StringFormat("guard={} n={}/{} how={}", guid.GetCounter(),
                    _run.next + 1, _run.guards.size(), flying ? "flight" : (_inToss.count(guid) ? "wait" : "ended")));
                ++_run.next;
                ChargeNext();
                return;
            }
        }
    }

    // At the guard (or where the charge stopped): the scoop bar and the throw by an idle helper.
    void Scoop(char const* how)
    {
        ObjectGuid const guid = _run.guards[_run.next];
        Creature* guard = me->GetMap()->GetCreature(guid);
        if (guard && guard->IsAlive() && !_inToss.count(guid))
        {
            me->SetFacingToObject(guard);
            for (std::size_t h = 0; h < _tosses.size(); ++h)
            {
                if (!_tosses[h] || !_tosses[h]->Throw(guard))
                    continue;

                _inToss.insert(guid);
                _run.step = RunStep::Scooping;
                _run.stepAt = _now;
                _run.helper = h;
                if (_run.thrown++ == 0)
                {
                    CountVolley();
                    if (_run.bodies > 0)
                        QueueBodies(_run.bodies, _run.bodyDisplay);     // they leave his hands with the first guard
                }
                LogHh("charge-scoop", Acore::StringFormat("guard={} n={}/{} how={} dist={:.1f}", guid.GetCounter(),
                    _run.next + 1, _run.guards.size(), how, me->GetExactDist2d(guard)));
                return;
            }
        }
        LogHh("charge-skip", Acore::StringFormat("guard={} n={}/{} why={}", guid.GetCounter(), _run.next + 1,
            _run.guards.size(), !guard || !guard->IsAlive() ? "gone" : "refused"));
        ++_run.next;
        ChargeNext();
    }

    // The volley's last guard is thrown (or skipped): the beats may fire again, he goes back to his victim.
    void EndRun(char const* why)
    {
        uint32 const thrown = _run.thrown;
        uint32 const bodies = _run.bodies;
        uint32 const bodyDisplay = _run.bodyDisplay;
        std::size_t const picked = _run.guards.size();
        _run = ChargeRun{};
        if (thrown == 0)
        {
            if (bodies > 0)
            {
                QueueBodies(bodies, bodyDisplay);   // no guard left his hands: the bodies still fly
                CountVolley();
            }
            else
                _tossAt = _now + Tune::kBarRetryMs;     // rule 15: every guard refused: again in a second
        }
        Unit* victim = me->GetVictim();
        if (victim && me->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
            me->GetMotionMaster()->MoveChase(victim);
        LogHh("return", Acore::StringFormat("why={} thrown={}/{} bodies={} victim={}", why, thrown, picked, bodies,
            victim ? victim->GetName() : "-"));
    }

    // A dropped guard (VictimDied), a catch (Saved). Called from a helper's Update, Stop or Clear on this AI's tick.
    void OnTossEnd(ObjectGuid victim, HostageTricks::Outcome outcome)
    {
        _inToss.erase(victim);
        if (!_engaged)
            return;     // Cleanup's own Clear
        if (outcome == HostageTricks::Outcome::Saved)
        {
            ++_caught;
            StayWhereCaught(victim);
            return;
        }
        if (outcome != HostageTricks::Outcome::VictimDied)
            return;
        ++_dropped;
        if (InstanceScript* instance = StockadeInstance(me))
            if (Creature* guard = me->GetMap()->GetCreature(victim))
                if (uint32 const bit = HostageBitOf(instance, guard); bit < kHostageCount)
                    ReportHostageLost(instance, bit);   // rule 39 (the death is counted too; safe twice)
        Talk(SAY_SPLAT);
        uint32 const stacks = BloodStoneStacks(DeadGuards());
        SetBloodStone(stacks);
        LogHh("blood-on-the-stone", Acore::StringFormat("stacks={} dead={} haste={}%", stacks, DeadGuards(),
            stacks * Tune::kBloodStonePctPerStack));
    }

    // PT1 (user 2026-12-18): the caught guard kneels at the landing (no walk back, no pile chain) until the next
    // volley picks him or the instance rebuilds the pile at a wipe.
    void StayWhereCaught(ObjectGuid victim)
    {
        Creature* guard = me->GetMap()->GetCreature(victim);
        if (!guard || !guard->IsAlive())
            return;

        guard->StopMoving();
        guard->SetStandState(UNIT_STAND_STATE_KNEEL);
        LogHh("toss-stays", Acore::StringFormat("victim={} at=({:.1f}, {:.1f})", victim.GetCounter(),
            guard->GetPositionX(), guard->GetPositionY()));
    }

    void SetBloodStone(uint32 stacks)
    {
        uint32 const have = DungeonKit::Stacks(me, SPELL_BLOOD_ON_THE_STONE, me->GetGUID());
        if (have != stacks)
            DungeonKit::AddStacks(me, SPELL_BLOOD_ON_THE_STONE, int32(stacks) - int32(have), me,
                Tune::kBloodStoneCap);
    }

    // ---- HH2 bodies ---------------------------------------------------------------------------------------------

    struct FlyingBody
    {
        ObjectGuid prop;
        uint32 landAt = 0;
        uint32 goneAt = 0;
        bool landed = false;
    };

    struct QueuedBodies
    {
        uint32 count = 0;
        uint32 display = 0;
        uint32 at = 0;
    };

    // A normal body wears a dead guard's look.
    uint32 DeadGuardDisplay() const
    {
        InstanceScript* instance = StockadeInstance(me);
        if (!instance)
            return 0;
        for (Creature* guard : TrioGuards(instance, TRIO_HAMHOCK))
            if (guard && !guard->IsAlive())
                return guard->GetDisplayId();
        return 0;
    }

    // The bodies leave his hands with the volley's guards, at the scoop's end.
    void QueueBodies(uint32 count, uint32 display)
    {
        _queued.push_back({ count, display, _now + Tune::kScoopMs });
    }

    // The bodies' landing grid, once: the hall's floor (rule 51: a floor under each point near his height).
    void BuildBodyCandidates()
    {
        if (_bodyCandidatesBuilt)
            return;
        _bodyCandidatesBuilt = true;
        float const z = me->GetHomePosition().GetPositionZ();
        for (Vec2 const& p : LandingGrid(HamhockArena(), z, Tune::kLandingWallMarginYd))
        {
            float const floor = me->GetMapHeight(p.x, p.y, z + 2.f);
            if (floor <= INVALID_HEIGHT || std::fabs(floor - z) > Tune::kLandingFloorZTolYd)
                continue;
            _bodyCandidates.push_back(p);
        }
    }

    void ThrowBodies(QueuedBodies const& q)
    {
        BuildBodyCandidates();
        // Rule 46: the players a body aimed at last volley go last.
        std::vector<Player*> fresh;
        std::vector<Player*> marked;
        for (Player* player : FightPlayers())
            (_lastBodyAims.count(player->GetGUID()) ? marked : fresh).push_back(player);
        std::shuffle(fresh.begin(), fresh.end(), RandomEngine::Instance());
        std::shuffle(marked.begin(), marked.end(), RandomEngine::Instance());
        fresh.insert(fresh.end(), marked.begin(), marked.end());
        std::vector<Vec2> aims;
        for (Player* player : fresh)
            aims.push_back(SnapToCandidates(DungeonKit::PlaneOf(player), _bodyCandidates));     // rule 51 (R-1-B m-3)
        std::vector<Vec2> const golds = HostageTricks::LiveTossLandings(me);
        float const bodyYd = Tune::kBodyRadiusYd(_heroic);
        std::vector<Vec2> const spots = PickBodySpots(_bodyCandidates, aims, golds, q.count, bodyYd,
            Tune::kCatchRadiusYd, RandomIndex);
        _lastBodyAims.clear();
        for (std::size_t i = 0; i < spots.size() && i < fresh.size(); ++i)
            _lastBodyAims.insert(fresh[i]->GetGUID());

        float const pct = Tune::kBodyPct(_heroic);
        for (Vec2 const& spot : spots)
        {
            float z = me->GetMapHeight(spot.x, spot.y, me->GetPositionZ() + 2.f);
            if (z <= INVALID_HEIGHT)
                z = me->GetPositionZ();
            Position const at(spot.x, spot.y, z, 0.f);
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), bodyYd, Ms(Tune::kFlightMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_BODY_HIT)
                .Color(BossMechanics::Color::Red).Within(_bounds).Tag(TAG_BODY);
            if (Tune::kBodyWeakened(_heroic))
                ref.Weakened();
            Track(ref.Handle());

            FlyingBody body;
            body.landAt = _now + Tune::kFlightMs;
            Position const from(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), me->GetOrientation());
            if (TempSummon* prop = me->GetMap()->SummonCreature(NPC_DEAD_INMATE, from))
            {
                prop->SetReactState(REACT_PASSIVE);
                if (q.display)
                    prop->SetDisplayId(q.display);
                prop->SetStandState(UNIT_STAND_STATE_DEAD);
                float const dist = prop->GetExactDist2d(at.GetPositionX(), at.GetPositionY());
                float const speedXY = std::max(0.5f, dist / (float(Tune::kFlightMs) / 1000.f));
                float const speedZ = std::sqrt(2.f * float(Movement::gravity) * Tune::kTossArcHeightYd);
                prop->GetMotionMaster()->MoveJump(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ(), speedXY,
                    speedZ);
                prop->DespawnOrUnsummon(Ms(Tune::kFlightMs + Tune::kBodyLingerMs + 1000));    // a safety net
                body.prop = prop->GetGUID();
            }
            _flying.push_back(body);
            ++_bodies;
        }
        LogHh("bodies", Acore::StringFormat("count={} placed={} radius={:.0f} pct={:.0f} weakened={} golds={} "
            "dead-guard-look={}", q.count, spots.size(), bodyYd, pct, Tune::kBodyWeakened(_heroic) ? 1 : 0,
            golds.size(), q.display ? 1 : 0));
    }

    void UpdateBodies()
    {
        for (auto it = _queued.begin(); it != _queued.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            QueuedBodies const q = *it;
            it = _queued.erase(it);
            ThrowBodies(q);
        }
        for (auto it = _flying.begin(); it != _flying.end();)
        {
            Creature* prop = it->prop.IsEmpty() ? nullptr : me->GetMap()->GetCreature(it->prop);
            if (!it->landed && _now >= it->landAt)
            {
                it->landed = true;
                it->goneAt = _now + Tune::kBodyLingerMs;
                if (prop)
                    prop->CastSpell(prop, SPELL_STONE_SLAM_LOOK, true);
            }
            if (it->landed && _now >= it->goneAt)
            {
                if (prop)
                    prop->DespawnOrUnsummon();
                it = _flying.erase(it);
                continue;
            }
            ++it;
        }
    }

    // ---- HH3 Chain Lightning and Static ---------------------------------------------------------------------------

    // The persistent Spread (no damage: the script's bolt strikes through SpreadReaches). Heroic: its radius per
    // player from Static's stacks (BM-S F33), capped at the technical ceiling's radius.
    void RegisterSpread(char const* why)
    {
        if (_spread)
            Mechanic::Cancel(me, _spread);
        MechanicRef ref = Mechanic::Spread(me, Tune::kChainJumpYd, Ms(kWarningFloorMs));
        ref.Persistent(Ms(Tune::kSpreadMs), Ms(Tune::kSpreadTickMs)).NoFillTimer().Within(_bounds)
            .Tag(_heroic ? TAG_SPREAD_STATIC : TAG_SPREAD);
        if (_heroic)
            ref.RadiusPerStack(SPELL_STATIC, Tune::kStaticPerStackYd, Tune::kStaticMaxYd);
        _spread = ref.Handle();
        LogHh("spread", Acore::StringFormat("why={} base={:.0f} perstack={:.1f} max={:.0f} ok={}", why,
            Tune::kChainJumpYd, _heroic ? Tune::kStaticPerStackYd : 0.f, _heroic ? Tune::kStaticMaxYd : 0.f,
            _spread ? 1 : 0));
    }

    bool StartChain()
    {
        std::vector<Player*> pool = FightPlayers();
        if (pool.size() > 1)
            pool.erase(std::remove_if(pool.begin(), pool.end(),
                [this](Player const* p) { return p->GetGUID() == _lastChainTarget; }), pool.end());
        if (pool.empty())
        {
            _chainAt = _now + Tune::kBarRetryMs;
            return false;
        }
        Player* target = pool[RandomIndex(pool.size())];
        SpellCastResult const result = me->CastSpell(target, SPELL_CHAIN_LIGHTNING, false);
        if (result != SPELL_CAST_OK)
        {
            _chainAt = _now + Tune::kBarRetryMs;    // rule 15
            LogHh("chain-refused", Acore::StringFormat("target={} result={}", target->GetName(), uint32(result)));
            return false;
        }
        bool const lust = me->HasAura(SPELL_BLOODLUST);
        _chainAt = NextDue(_chainAt, ChainEveryMs(lust), _now);
        _lastChainStart = _now;
        _chainTarget = target->GetGUID();
        _lastChainTarget = _chainTarget;
        _chainName = target->GetName();
        Talk(EMOTE_CHAIN, target);
        LogHh("chain", Acore::StringFormat("count={} target={} tank={} lust={} next_in={}", _chains + 1, _chainName,
            target == me->GetVictim() ? 1 : 0, lust ? 1 : 0, _chainAt - _now));
        return true;
    }

    // The bar ended with neither callback (LESSONS A.2 #5): nothing lands.
    void CheckChainBar()
    {
        if (_chainTarget.IsEmpty() || me->FindCurrentSpellBySpellId(SPELL_CHAIN_LIGHTNING))
            return;
        LogHh("chain-lost", Acore::StringFormat("target={} (the bar ended without landing)", _chainName));
        _chainTarget.Clear();
    }

    bool Reach(Player* a, Player* b) const
    {
        if (_spread && Mechanic::SpreadRadius(me, _spread, a) > 0.f)
            return Mechanic::SpreadReaches(me, _spread, a, b);
        // The Spread lapsed (re-registered within a second): the same rule on plain numbers.
        float const ra = StaticRadius(_heroic ? a->GetAuraCount(SPELL_STATIC) : 0);
        float const rb = StaticRadius(_heroic ? b->GetAuraCount(SPELL_STATIC) : 0);
        return std::fabs(a->GetPositionZ() - b->GetPositionZ()) <= 5.f && Reaches(a->GetExactDist2d(b), ra, rb);
    }

    void ResolveChain()
    {
        Unit* first = _chainTarget.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*me, _chainTarget);
        std::string const firstName = _chainName;
        _chainTarget.Clear();
        Player* target = first ? first->ToPlayer() : nullptr;
        if (!CountsAsPlayer(target))
        {
            LogHh("chain-fizzled", Acore::StringFormat("target={} (gone before the bar ended)", firstName));
            return;
        }
        ++_chains;
        std::vector<Player*> players{ target };
        for (Player* player : FightPlayers())
            if (player != target)
                players.push_back(player);
        std::vector<std::size_t> const order = ChainOrder(players.size(), 0,
            [this, &players](std::size_t i, std::size_t j) { return Reach(players[i], players[j]); });

        float const targetPct = Tune::kChainTargetPct(_heroic);
        float const jumpPct = Tune::kChainJumpPct(_heroic);
        uint32 const jumpTag = _heroic ? TAG_SPREAD_STATIC : TAG_SPREAD;
        std::string names;
        for (std::size_t k = 0; k < order.size(); ++k)
        {
            Player* struck = players[order[k]];
            bool const jump = k > 0;
            DungeonKit::RegistryHitSpec spec;
            spec.pct = jump ? jumpPct : targetPct;
            spec.tankPct = spec.pct;
            spec.school = SPELL_SCHOOL_NATURE;
            spec.spellId = jump ? SPELL_CHAIN_JUMP_HIT : SPELL_CHAIN_TARGET_HIT;
            spec.weakened = jump;       // SP HH3: Weakened on the jumps only
            spec.tag = jump ? jumpTag : TAG_CHAIN_TARGET;
            Track(DungeonKit::RegistryHit(me, GuidSet{ struck->GetGUID() }, spec));
            if (jump)
            {
                // The beam from the first struck player who reaches this one.
                for (std::size_t p = 0; p < k; ++p)
                {
                    Player* from = players[order[p]];
                    if (Reach(from, struck))
                    {
                        from->CastSpell(struck, SPELL_CHAIN_JUMP_LOOK, true, nullptr, nullptr, me->GetGUID());
                        break;
                    }
                }
            }
            names += Acore::StringFormat(" {}:{:.0f}", struck->GetName(), spec.pct);
        }
        uint32 added = 0;
        if (_heroic)
            for (Player* player : FightPlayers())
                added += AddStatic(player, Tune::kStaticStacksPerCast);
        LogHh("chain-landed", Acore::StringFormat("target={} jumps={} static-added={}:{}", firstName,
            order.empty() ? 0 : order.size() - 1, added, names));
    }

    // Heroic Static: +n stacks on `player` (the registry counts any caster's stacks), up to the technical ceiling
    // (rule 48, logged once). Returns the stacks added.
    uint32 AddStatic(Player* player, uint32 n)
    {
        uint32 const have = player->GetAuraCount(SPELL_STATIC);
        uint32 const want = std::min(have + n, Tune::kStaticCeiling);
        if (want >= Tune::kStaticCeiling && !_staticCeilingLogged)
        {
            _staticCeilingLogged = true;
            LogHh("static-ceiling", Acore::StringFormat("player={} stacks={} radius={:.0f} (rule 48: technical)",
                player->GetName(), Tune::kStaticCeiling, Tune::kStaticMaxYd));
        }
        if (want <= have)
            return 0;
        DungeonKit::AddStacks(player, SPELL_STATIC, int32(want - have), me, Tune::kAuraStackLimit);
        return want - have;
    }

    // ---- HH4 Crush ----------------------------------------------------------------------------------------------

    bool StartCrush()
    {
        Unit* victim = me->GetVictim();
        if (!victim)
        {
            _crushAt = _now + Tune::kBarRetryMs;
            return false;
        }
        SpellCastResult const result = me->CastSpell(me, SPELL_CRUSH_BAR, false);
        if (result != SPELL_CAST_OK)
        {
            _crushAt = _now + Tune::kBarRetryMs;    // rule 15
            LogHh("crush-refused", Acore::StringFormat("result={}", uint32(result)));
            return false;
        }
        _crushAt = NextDue(_crushAt, Tune::kCrushEveryMs, _now);
        ++_crushes;
        Talk(SAY_CRUSH);
        _crushSpot = victim->GetPosition();
        _crushLandAt = _now + Tune::kCrushCastMs;
        uint32 const follow = Tune::kCrushFollowMs(_heroic);
        if (follow > 0)
        {
            _crushVictim = victim->GetGUID();
            _crushFixAt = _now + follow;
            RegisterCrush(BossMechanics::Anchor(victim), Tune::kCrushCastMs);
        }
        else
            RegisterCrush(BossMechanics::Anchor(_crushSpot), Tune::kCrushCastMs);
        LogHh("crush", Acore::StringFormat("count={} tank={} follow={} next_in={}", _crushes, victim->GetName(), follow,
            _crushAt - _now));
        return true;
    }

    void RegisterCrush(BossMechanics::Anchor const& at, uint32 warnMs)
    {
        if (_crushZone)
            Mechanic::Cancel(me, _crushZone);
        float const pct = Tune::kCrushPct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, at, Tune::kCrushRadiusYd, Ms(warnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_CRUSH_HIT).Weakened().Within(_bounds)
            .Tag(TAG_CRUSH);
        _crushZone = ref.Handle();
        Track(_crushZone);
    }

    // Heroic: after the first second the circle stops on the tank's spot then. The slam's look at the landing.
    void UpdateCrush()
    {
        if (_crushFixAt && _now >= _crushFixAt)
        {
            _crushFixAt = 0;
            if (Unit* victim = _crushVictim.IsEmpty() ? nullptr : ObjectAccessor::GetUnit(*me, _crushVictim))
                if (victim->IsAlive())
                    _crushSpot = victim->GetPosition();
            _crushVictim.Clear();
            uint32 const left = _crushLandAt > _now ? _crushLandAt - _now : 0;
            if (left > 0)
                RegisterCrush(BossMechanics::Anchor(_crushSpot), left);
            LogHh("crush-fixed", Acore::StringFormat("at=({:.1f}, {:.1f}) left={}", _crushSpot.GetPositionX(),
                _crushSpot.GetPositionY(), left));
        }
        if (_crushLandAt && _now >= _crushLandAt)
            EndCrush("landed", false);
    }

    void EndCrush(char const* how, bool cancel)
    {
        if (cancel && _crushZone)
            Mechanic::Cancel(me, _crushZone);
        if (!cancel && _crushLandAt)
        {
            Position const at(_crushSpot.GetPositionX(), _crushSpot.GetPositionY(), _crushSpot.GetPositionZ(), 0.f);
            if (TempSummon* stalker = me->GetMap()->SummonCreature(NPC_CLOUD_STALKER, at))
            {
                stalker->SetReactState(REACT_PASSIVE);
                stalker->CastSpell(stalker, SPELL_STONE_SLAM_LOOK, true);
                stalker->DespawnOrUnsummon(Ms(Tune::kSlamStalkerMs));
            }
        }
        if (cancel)
            LogHh("crush-ended", Acore::StringFormat("how={}", how));
        _crushZone = {};
        _crushLandAt = 0;
        _crushFixAt = 0;
        _crushVictim.Clear();
    }

    // ---- HH5 Bloodlust ------------------------------------------------------------------------------------------

    void CastBloodlust()
    {
        _lustAt = NextDue(_lustAt, Tune::kLustEveryMs, _now);
        me->CastSpell(me, SPELL_BLOODLUST, true);
        ++_lusts;
        Talk(EMOTE_BLOODLUST);
        // The lightning quickens at once: the next bolt no later than 6 s after the last one started.
        uint32 const quick = std::max(_now, _lastChainStart + Tune::kChainLustEveryMs);
        _chainAt = std::min(_chainAt, quick);
        LogHh("bloodlust", Acore::StringFormat("count={} next_in={} chain_in={}", _lusts, _lustAt - _now,
            Until(_chainAt)));
    }

    // ---- rule 25, the Spread's life -----------------------------------------------------------------------------

    void Reassert()
    {
        SetBloodStone(BloodStoneStacks(DeadGuards()));
        std::vector<Player*> const players = FightPlayers();
        if (!players.empty() && (!_spread || Mechanic::SpreadRadius(me, _spread, players.front()) <= 0.f))
            RegisterSpread("lapsed");
        if (!_heroic)
            return;
        for (Player* player : players)
            if (uint32 const have = player->GetAuraCount(SPELL_STATIC); have > Tune::kStaticCeiling)
                DungeonKit::AddStacks(player, SPELL_STATIC, int32(Tune::kStaticCeiling) - int32(have), me,
                    Tune::kAuraStackLimit);
    }

    // ---- descriptor, bookkeeping, cleanup -----------------------------------------------------------------------

    // Boss data (SP "Boss data"): no interrupt (Chain Lightning and the bars have InterruptFlags 0: a bot's kick does
    // nothing), no dispel (Static and Winded cannot be), Bloodlust a purge (a reward; unit 0: the heroic body is
    // another entry).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.purges.emplace_back(0u, uint32(SPELL_BLOODLUST), uint8(Tune::kLustPurgePriority));
        Mechanic::Describe(me, std::move(d));
    }

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    // RB-1: everything of the pull, in one place: the tosses (their Soaks, walks and landings), the registry handles
    // (the Spread, the Crush, the bodies' circles, the hits), the body props, his auras and the players' Static and
    // Winded, the clocks, the counters and the leash. Safe twice.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        _engaged = false;       // OnTossEnd ignores the helpers' Cleared outcome
        for (auto& toss : _tosses)
        {
            if (toss)
                toss->Clear();
            toss.reset();
        }
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        if (_spread)
            Mechanic::Cancel(me, _spread);
        _spread = {};
        _crushZone = {};
        for (FlyingBody const& body : _flying)
            if (Creature* prop = body.prop.IsEmpty() ? nullptr : me->GetMap()->GetCreature(body.prop))
                prop->DespawnOrUnsummon();
        _flying.clear();
        _queued.clear();
        _lastBodyAims.clear();
        _inToss.clear();
        _run = ChargeRun{};
        me->RemoveAurasDueToSpell(SPELL_BLOOD_ON_THE_STONE);
        me->RemoveAurasDueToSpell(SPELL_BLOODLUST);
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_STATIC) || player->HasAura(SPELL_WINDED))
                    {
                        player->RemoveAurasDueToSpell(SPELL_STATIC);
                        player->RemoveAurasDueToSpell(SPELL_WINDED);
                        ++cleared;
                    }
        _chainTarget.Clear();
        _lastChainTarget.Clear();
        _chainName.clear();
        _crushVictim.Clear();
        _now = 0;
        _tossAt = 0;
        _chainAt = 0;
        _crushAt = 0;
        _lustAt = 0;
        _crushLandAt = 0;
        _crushFixAt = 0;
        _lastChainStart = 0;
        _reassertMs = 0;
        _volleys = 0;
        _caught = 0;
        _dropped = 0;
        _bodies = 0;
        _chains = 0;
        _crushes = 0;
        _lusts = 0;
        _bodyCeilingLogged = false;
        _staticCeilingLogged = false;
        _arena.Reset();
        if (was || cleared)
            LogHh("cleanup", Acore::StringFormat("why={} players-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _hall;
    BossMechanics::SpotBounds _bounds;
    std::array<std::unique_ptr<HostageTricks::GuardToss>, 2> _tosses;
    std::vector<MechanicHandle> _live;
    MechanicHandle _spread;
    MechanicHandle _crushZone;
    std::vector<FlyingBody> _flying;
    std::vector<QueuedBodies> _queued;
    GuidSet _lastBodyAims;
    GuidSet _inToss;            // the guards scooped or in the air (from the throw to the trick's end)
    // PT1: a volley's charges, one guard after another (Idle: no volley running; the beats are free).
    enum class RunStep : uint8
    {
        Idle,
        Charging,
        Scooping,
    };
    struct ChargeRun
    {
        RunStep step = RunStep::Idle;
        std::vector<ObjectGuid> guards;     // the volley's guards, in turn
        std::size_t next = 0;               // the guard he is on
        uint32 stepAt = 0;                  // the step's start (the fight clock)
        uint32 timeoutAt = 0;               // a charge not arrived by then throws from where he stands
        Position stop;
        bool arrived = false;               // MovementInform, or close enough
        std::size_t helper = 0;             // the toss helper of the guard being scooped
        uint32 thrown = 0;
        uint32 bodies = 0;                  // heroic: they leave his hands with the first guard's scoop
        uint32 bodyDisplay = 0;
    };
    ChargeRun _run;
    std::vector<Vec2> _bodyCandidates;
    bool _bodyCandidatesBuilt = false;
    ObjectGuid _chainTarget;
    ObjectGuid _lastChainTarget;
    std::string _chainName;
    ObjectGuid _crushVictim;
    Position _crushSpot;
    uint32 _now = 0;
    uint32 _tossAt = 0;
    uint32 _chainAt = 0;
    uint32 _crushAt = 0;
    uint32 _lustAt = 0;
    uint32 _crushLandAt = 0;
    uint32 _crushFixAt = 0;
    uint32 _lastChainStart = 0;
    uint32 _reassertMs = 0;
    uint32 _volleys = 0;
    uint32 _caught = 0;
    uint32 _dropped = 0;
    uint32 _bodies = 0;
    uint32 _chains = 0;
    uint32 _crushes = 0;
    uint32 _lusts = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _bodyCeilingLogged = false;
    bool _staticCeilingLogged = false;
};

namespace
{
    boss_hamhock_rework* HamhockAI(ChatHandler* handler)
    {
        Creature* boss = StockadeTest::FindBoss(handler, NPC_HAMHOCK);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_hamhock_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Hamhock does not run boss_hamhock_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_hamhock_rework* ai = HamhockAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Hamhock is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("hamhock {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return StockadeTest::ShowBossInfo(handler, NPC_HAMHOCK, BOSS_HAMHOCK);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_hamhock_rework* ai = HamhockAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("hamhock: {}", ai->DescribeState());
        return true;
    }

    bool HandleToss(ChatHandler* handler) { return Fire(handler, ACTION_TEST_TOSS, "toss"); }
    bool HandleChain(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CHAIN, "chain"); }
    bool HandleCrush(ChatHandler* handler) { return Fire(handler, ACTION_TEST_CRUSH, "crush"); }
    bool HandleBloodlust(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BLOODLUST, "bloodlust"); }
    bool HandleStatic(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STATIC, "static"); }
    bool HandleBody(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BODY, "body"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",      HandleInfo,      SEC_GAMEMASTER, Console::No },
            { "state",     HandleState,     SEC_GAMEMASTER, Console::No },
            { "toss",      HandleToss,      SEC_GAMEMASTER, Console::No },
            { "chain",     HandleChain,     SEC_GAMEMASTER, Console::No },
            { "crush",     HandleCrush,     SEC_GAMEMASTER, Console::No },
            { "bloodlust", HandleBloodlust, SEC_GAMEMASTER, Console::No },
            { "static",    HandleStatic,    SEC_GAMEMASTER, Console::No },
            { "body",      HandleBody,      SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_hamhock_rework()
{
    RegisterDungeonReworkCreatureAI(boss_hamhock_rework, StockadeRework::kInstanceScriptName);
    StockadeTest::RegisterBoss("hamhock", TestCommands());
}

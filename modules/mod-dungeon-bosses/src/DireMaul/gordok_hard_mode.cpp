/*
 * mod-dungeon-bosses, Dire Maul D15H: Da Court, King Gordok's heroic hard mode (spec N 1426-1570, Build spec N
 * 1640-1710 HM1-HM16; hub rulings 95, 99, 101-111; handoff section 3.5 D15H, 3.7, section 7 #26 A, #31; user rulings
 * R1 B and R2 B of section 10). The package D15 builds at an armed pull (GordokFight.h: RegisterGordokHardMode from
 * this AddSC_; boss_king_gordok_rework.cpp is never edited). The pure rules and numbers are GordokHardModeLogic.h
 * (DireMaulCourt); the henchmen's moves are theirs (HenchmanMoves.h: D10 Mol'dar, D11 Kreeg, D12 Fengus, D13
 * Slip'kik, D14 Kromcrush), run with this package's knights as their owners.
 *
 * D15 runs the pull itself (460,000 health, Cho'Rush the judge, the King's rotation with the hard mode values, Mortal
 * Strike and his melee) and gives the package the King's switches. The package adds:
 *
 *   the knights     five stand-ins for the yielded henchmen (301735-301739, npc_dm_court_knight; fight.Summon), made
 *                   at the pull where each henchman stands and walked to their posts round the circle. The yielded
 *                   henchmen are hidden for the pull and shown again in OnEnd. A knight is hostile (faction 45, so its
 *                   move's hits land), passive, takes no damage, never assists, and is not selectable or attackable,
 *                   except the Fengus knight in the rounds he chases (D12's contract: the players' slows, roots, stuns
 *                   and knockbacks reach him; his AI forwards SpellHit to FengusCourtSpellHit).
 *   HM1 the circle  a burning donut from the circle's 35 yd edge out past the hall (50% a second, the tank too;
 *                   fight-long, 5 s warning at the pull; tag 616); a player it burns is called out by Cho'Rush ("Out of
 *                   da circle! Dat is cheating!", at most every 10 s).
 *   the clock       each round is named by Cho'Rush 5 s before it starts (the King's rotation held from the call). In a
 *                   round the King cannot be targeted (ruling 110), Mortal Strike is off but in round 3 (ruling 108)
 *                   and the beats run the knights' moves and the King's (GordokHardModeLogic.h RoundSteps). At the end
 *                   he is targetable again, his rotation and Mortal Strike resume, and he gains the round's move:
 *                   Triple Charge, Aftershock, Royal Whirl (D15's GainMove).
 *   HM13 the Yank   round 2: the King's standing clear line to the farthest player from the start (BM-D3, the bots'
 *                   carrier keeps a line that crosses no trap or wire; tag 631), then on beats 5 to 8 a 1.5 s line to
 *                   the farthest player (tag 637, live only) and the drag to 2.5 yd in front of him: 30% times
 *                   KingDamageMult; every armed web trap on the drag is sprung on them (90% and D13's root each; the
 *                   trap detonated so D13 removes it and its wires). Wires crossed by the drag are D13's poll.
 *   HM16 sudden     from 365 s (R1 B: the spec's 245 s, retuned; the report's rule 18 numbers): "Da king not lose! Da
 *                   death       king get ANGRY!" and 10% more damage at once and every 10 s (fight.SetExtraDamagePct).
 *
 * Callbacks (rule 11): the burn's OnHit only queues; OnUpdate does the rest. Units come from fight.Summon (D15
 * despawns them); handles go to fight.Track (D15 cancels them); OnEnd cancels the henchmen's runs and shows the
 * yielded henchmen again (RB-1).
 *
 * `.dbtest diremaul court state|round <1-4>|yank|sudden` (the round called now, earlier rounds' moves gained quietly;
 * a Yank now; sudden death now). A command only queues a request; the map thread acts on it in OnUpdate.
 *
 * Cooldown API sites: none (every timer is the fight clock). Wings apart (ruling 12): nothing here reads East or West
 * state. Mirrored code (AGENTS.md credit rule): the Yank's standing line and drag follow this module's
 * boss_guard_slipkik_rework.cpp (D13, our code); the package shape follows the West wing's hard mode package (D9H,
 * our code).
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "FengusLogic.h"
#include "GameTime.h"
#include "GordokFight.h"
#include "GordokHardModeLogic.h"
#include "HenchmanMoves.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicClearLine.h"
#include "MechanicDescriptor.h"
#include "MechanicRegistry.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SlipkikLogic.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "WorldSession.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulCourt;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DireMaulGordok::GordokFight;
using DireMaulGordok::GordokHardMode;
using DireMaulHenchmen::HenchmanMove;
using DireMaulHenchmen::HenchmanMoveArgs;

namespace
{
    char constexpr kKey[] = "court";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    float FloorZ(WorldObject const* near, Vec2 p, float nearZ)
    {
        float const z = near->GetMap()->GetHeight(near->GetPhaseMask(), p.x, p.y, nearZ + 5.f, true, 15.f);
        return z > INVALID_HEIGHT + 1.f && std::fabs(z - nearZ) <= 8.f ? z : nearZ;
    }

    Position CircleMiddle(GordokFight& fight)
    {
        return fight.CircleCenter();
    }

    // A `.dbtest` request, applied on the map thread.
    enum class Request : uint8
    {
        Round, Yank, Sudden
    };

    struct TestRequest
    {
        Request what = Request::Round;
        uint32 round = 0;
    };

    enum class Phase : uint8
    {
        Waiting,    // between rounds: the next call at _callAt
        Called,     // named: the round starts at _startAt
        Running,    // the beats
        Over,       // the final round is done
    };

    char const* PhaseName(Phase p)
    {
        switch (p)
        {
            case Phase::Waiting:    return "waiting";
            case Phase::Called:     return "called";
            case Phase::Running:    return "running";
            case Phase::Over:       return "over";
        }
        return "?";
    }

    // A drag's landing: the traps it crossed hit the player there.
    struct Landing
    {
        ObjectGuid player;
        uint64 at = 0;
        uint32 traps = 0;
    };

    class DaCourt;

    // `.dbtest diremaul court` finds the running package by {instance id, the King's guid} (map threads register, the
    // command reads: one lock; RB-78).
    using RunKey = std::pair<uint32, uint64>;

    std::mutex& RunningLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::map<RunKey, DaCourt*>& Running()
    {
        static std::map<RunKey, DaCourt*> running;
        return running;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The package: one per armed pull (D15 owns it and destroys it after OnEnd)
    // ----------------------------------------------------------------------------------------------------------------
    class DaCourt final : public GordokHardMode
    {
    public:
        explicit DaCourt(GordokFight& fight)
        {
            if (Creature* boss = fight.Boss())
                _key = { boss->GetInstanceId(), boss->GetGUID().GetRawValue() };
            std::lock_guard<std::mutex> guard(RunningLock());
            Running()[_key] = this;
            _state = "engaging";
        }

        ~DaCourt() override
        {
            Unregister();
        }

        // ---- the hooks ----------------------------------------------------------------------------------------------

        void OnEngage(GordokFight& fight) override
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            _engaged = true;
            uint32 made = 0;
            for (uint32 favor = 0; favor < kKnightCount; ++favor)
                made += MakeKnight(fight, favor) ? 1 : 0;
            RegisterOutOfBounds(fight);
            _round = 0;
            _phase = Phase::Waiting;
            _callAt = RoundCallMs(0, 0);
            fight.Log("court-armed", Acore::StringFormat("knights={} hidden={} call={}s sudden={}s oob-tag={}", made,
                HiddenCount(), _callAt / 1000, Tune::kSuddenDeathMs / 1000, kTagOutOfBounds));
            PublishState(fight);
        }

        void OnUpdate(GordokFight& fight, uint32 diff) override
        {
            Creature* boss = fight.Boss();
            if (!_engaged || _ended || !boss)
                return;
            uint64 const now = fight.ClockMs();
            TakeRequests(fight, now);
            TakeCheats(fight, now);
            UpdateRounds(fight, now);
            UpdateYank(fight, now);
            UpdateLandings(fight, now);
            UpdateSudden(fight, now);
            _keepMs += diff;
            if (_keepMs >= Tune::kStateEveryMs)
            {
                _keepMs = 0;
                if (_phase != Phase::Running)
                    KeepKnights(fight);
            }
            _stateMs += diff;
            if (_stateMs >= Tune::kStateEveryMs)
            {
                _stateMs = 0;
                PublishState(fight);
            }
        }

        void OnKingMove(GordokFight& fight, uint32 move, bool fromRotation) override
        {
            if (_engaged && !_ended && !fromRotation && _phase == Phase::Running)
                fight.Log("court-king-move", Acore::StringFormat("move={} round={}",
                    move < DireMaulGordok::KING_MOVE_COUNT ? DireMaulGordok::kKingMoveNames[move] : "?", _round + 1));
        }

        void OnEnd(GordokFight& fight, bool won) override
        {
            if (_ended)
                return;
            _ended = true;
            Creature* boss = fight.Boss();
            fight.Log("court-end", Acore::StringFormat("won={} rounds={} round={} phase={} oob-hits={} cheating={} "
                "yanks={} drags={} traps-sprung={} sudden={} steps={}", won ? 1 : 0, _roundsDone, _round + 1,
                PhaseName(_phase), _oobHits, _cheatCalls, _yanks, _drags, _trapsSprung,
                _suddenAt ? Acore::StringFormat("{}s/{}", _suddenAt / 1000, _suddenSteps) : std::string("no"),
                _stepsRun));
            CancelRuns(fight);
            if (boss)
            {
                for (MechanicHandle h : { _yankLine, _yankMark, _outOfBounds })
                    if (h)
                        Mechanic::Cancel(boss, h);
            }
            _yankLine = {};
            _yankMark = {};
            _outOfBounds = {};
            if (InstanceScript* instance = fight.Instance())
                instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_YANK_MARK);
            ShowHenchmen(fight);
            _landings.clear();
            _cheats->clear();
            _engaged = false;
            {
                std::lock_guard<std::mutex> guard(RunningLock());
                _requests.clear();
                _state = "ended";
            }
            Unregister();
        }

        void DescribeExtra(GordokFight& /*fight*/, BossMechanics::Descriptor& d) override
        {
            // The knights are scenery to the bots (not selectable anyway), but for the Fengus knight: the bots'
            // controls reach him in his chases (an ignored unit is skipped by bot controls).
            for (uint32 entry : kKnightEntries)
                if (entry != NPC_KNIGHT_FENGUS)
                    d.ignores.emplace_back(entry);
        }

        std::string Describe() const override
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            return _state;
        }

        // ---- `.dbtest` (any thread: queue only) ---------------------------------------------------------------------

        void Queue(TestRequest r)
        {
            // Called under RunningLock by the command.
            _requests.push_back(r);
        }

        std::string StateLocked() const
        {
            return _state;
        }

    private:
        // ---- the knights --------------------------------------------------------------------------------------------

        Creature* Henchman(GordokFight& fight, uint32 favor)
        {
            InstanceScript* instance = fight.Instance();
            Creature* boss = fight.Boss();
            if (!instance || !boss)
                return nullptr;
            ObjectGuid const guid = instance->GetGuidData(DireMaulRework::kGuidBossBase
                + DireMaulRework::SlotOfFavor(favor));
            return guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*boss, guid);
        }

        Creature* Knight(GordokFight& fight, uint32 favor)
        {
            Creature* boss = fight.Boss();
            if (!boss || favor >= kKnightCount || _knights[favor].IsEmpty())
                return nullptr;
            Creature* c = ObjectAccessor::GetCreature(*boss, _knights[favor]);
            return c && c->IsAlive() && c->IsInWorld() ? c : nullptr;
        }

        // A knight where the yielded henchman stands (his post when he is not in the world), walked to the post; the
        // yielded henchman is hidden for the pull.
        bool MakeKnight(GordokFight& fight, uint32 favor)
        {
            Post const& post = kPosts[favor];
            Creature* real = Henchman(fight, favor);
            Position at(post.x, post.y, post.z, PostFacing(favor));
            if (real && real->IsInWorld() && real->IsAlive())
                at = real->GetPosition();
            Creature* c = fight.Summon(kKnightEntries[favor], at);
            if (!c)
            {
                fight.Log("court-knight-refused", Acore::StringFormat("favor={}", DireMaulRework::kFavorNames[favor]));
                return false;
            }
            _knights[favor] = c->GetGUID();
            c->SetReactState(REACT_PASSIVE);
            for (uint8 slot = 0; slot < 3; ++slot)
            {
                uint32 item = real ? real->GetUInt32Value(UNIT_VIRTUAL_ITEM_SLOT_ID + slot) : 0;
                if (!item)
                    item = kKnightEquipment[favor][slot];
                c->SetVirtualItem(slot, item);
            }
            c->SetHomePosition(post.x, post.y, post.z, PostFacing(favor));
            if (real && real->IsVisible())
            {
                real->SetVisible(false);
                _hidden[favor] = real->GetGUID();
            }
            WalkHome(c, favor);
            return true;
        }

        void WalkHome(Creature* c, uint32 favor)
        {
            Post const& post = kPosts[favor];
            c->SetWalk(false);
            c->GetMotionMaster()->Clear();
            c->GetMotionMaster()->MovePoint(Tune::kKnightWalkPoint, post.x, post.y, post.z);
        }

        // Between rounds: a knight away from his post (a lane's landing, the Door in the middle, a chase's end) walks
        // back; one already walking is left alone.
        void KeepKnights(GordokFight& fight)
        {
            for (uint32 favor = 0; favor < kKnightCount; ++favor)
            {
                Creature* c = Knight(fight, favor);
                if (!c)
                    continue;
                Post const& post = kPosts[favor];
                if (c->GetExactDist2d(post.x, post.y) <= Tune::kKnightHomeSlackYd)
                    continue;
                if (c->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
                    continue;
                WalkHome(c, favor);
            }
        }

        void SetFengusAttackable(GordokFight& fight, bool attackable)
        {
            Creature* c = Knight(fight, DireMaulRework::FAVOR_FENGUS);
            if (!c)
                return;
            UnitFlags const flags = UnitFlags(UNIT_FLAG_NOT_SELECTABLE | UNIT_FLAG_NON_ATTACKABLE);
            if (attackable)
                c->RemoveUnitFlag(flags);
            else
            {
                c->SetUnitFlag(flags);
                c->CombatStop(true);
            }
        }

        uint32 HiddenCount() const
        {
            uint32 n = 0;
            for (ObjectGuid const& g : _hidden)
                n += g.IsEmpty() ? 0 : 1;
            return n;
        }

        void ShowHenchmen(GordokFight& fight)
        {
            Creature* boss = fight.Boss();
            for (ObjectGuid& g : _hidden)
            {
                if (g.IsEmpty())
                    continue;
                if (Creature* real = boss ? ObjectAccessor::GetCreature(*boss, g) : nullptr)
                    real->SetVisible(true);
                g.Clear();
            }
        }

        // ---- HM1 the circle -----------------------------------------------------------------------------------------

        void RegisterOutOfBounds(GordokFight& fight)
        {
            Creature* boss = fight.Boss();
            Position const middle = CircleMiddle(fight);
            MechanicRef ref = Mechanic::Donut(boss, BossMechanics::Anchor(middle), fight.CircleRadius(),
                Tune::kOutOfBoundsOuterYd, Ms(Tune::kOutOfBoundsWarnMs));
            std::weak_ptr<std::vector<ObjectGuid>> const queue = _cheats;
            ref.Persistent(Ms(Tune::kFightLongMs), Ms(Tune::kOutOfBoundsTickMs)).Damage(Tune::kOutOfBoundsPct)
                .TankDamage(Tune::kOutOfBoundsPct).Spell(SPELL_OUT_OF_BOUNDS).ZTolerance(Tune::kOutOfBoundsZToleranceYd)
                .Within(DireMaulGordok::GordokCircleBounds()).Tag(kTagOutOfBounds)
                .OnHit([queue](Unit* hit)
                {
                    if (!hit || !hit->IsPlayer())
                        return;
                    if (auto q = queue.lock())
                        q->push_back(hit->GetGUID());
                });
            _outOfBounds = ref.Handle();
            fight.Track(_outOfBounds);
            if (!_outOfBounds)
                fight.Log("court-oob-refused");
        }

        // The burn's hits, after the registry's tick (rule 11): Cho'Rush calls the first one out, then at most every
        // 10 s.
        void TakeCheats(GordokFight& fight, uint64 now)
        {
            if (_cheats->empty())
                return;
            std::vector<ObjectGuid> hits;
            hits.swap(*_cheats);
            _oobHits += uint32(hits.size());
            if (_lastCheatAt && now < _lastCheatAt + Tune::kCheatingGapMs)
                return;
            Creature* boss = fight.Boss();
            Player* who = boss ? ObjectAccessor::GetPlayer(*boss, hits.front()) : nullptr;
            if (fight.ChoRushSay(DireMaulGordok::YELL_CHORUSH_CHEATING, who))
            {
                _lastCheatAt = std::max<uint64>(now, 1);
                ++_cheatCalls;
            }
            fight.Log("court-oob", Acore::StringFormat("hits={} player={} tag={}", hits.size(),
                who ? who->GetName() : "-", kTagOutOfBounds));
        }

        // ---- the clock ----------------------------------------------------------------------------------------------

        void UpdateRounds(GordokFight& fight, uint64 now)
        {
            if (_round >= kRoundCount)
                return;
            if (_phase == Phase::Waiting && now >= _callAt)
                Call(fight, now);
            if (_phase == Phase::Called && now >= _startAt)
                StartRound(fight, now);
            if (_phase != Phase::Running)
                return;
            std::span<Step const> const steps = RoundSteps(_round);
            while (_stepIdx < steps.size() && now >= _startAt + steps[_stepIdx].atMs)
                Do(fight, now, steps[_stepIdx++]);
            if (_pendingLaneBeat && now >= _laneFreeAt)
            {
                uint32 const beat = _pendingLaneBeat;
                _pendingLaneBeat = 0;
                RunLane(fight, now, beat);
            }
            if (_round == 2 && _waveTwoAt && !_waveTwoCalled && now >= _waveTwoAt)
            {
                _waveTwoCalled = true;
                uint32 const ms = RunMove(fight, DireMaulHenchmen::MOVE_KROMCRUSH_ORDERS,
                    DireMaulRework::FAVOR_KROMCRUSH, {}, kRoundThreeWaveTwoBeat);
                _endAt = now + (ms ? ms : Tune::kWaveTwoMs);
                LogStep(fight, Act::KromcrushWave, kRoundThreeWaveTwoBeat, ms);
            }
            if (_endAt && now >= _endAt)
                EndRound(fight, now);
        }

        void Call(GordokFight& fight, uint64 now)
        {
            fight.ChoRushSay(kRoundCalls[_round]);
            fight.HoldKing(true);
            _startAt = std::max<uint64>(now, _callAt) + Tune::kCallLeadMs;
            _phase = Phase::Called;
            fight.Log("court-call", Acore::StringFormat("round={} name={} start={}s", _round + 1, kRoundNames[_round],
                _startAt / 1000));
        }

        void StartRound(GordokFight& fight, uint64 now)
        {
            fight.SetKingTargetable(false);
            fight.SetMortalStrike(MortalStrikeIn(_round));
            fight.SetMelee(true);
            if (FengusChasesIn(_round))
                SetFengusAttackable(fight, true);
            for (uint32 favor = 0; favor < kKnightCount; ++favor)
                if (Creature* c = Knight(fight, favor))
                    if (c->GetMotionMaster()->GetCurrentMovementGeneratorType() == POINT_MOTION_TYPE)
                        c->GetMotionMaster()->Clear();  // a late walk ends where he is: the move starts from there
            _phase = Phase::Running;
            _stepIdx = 0;
            _laneFreeAt = 0;
            _pendingLaneBeat = 0;
            _waveTwoAt = 0;
            _waveTwoCalled = false;
            _endAt = _round == 2 ? 0 : now + RoundFixedMs(_round);
            fight.Log("court-round", Acore::StringFormat("round={} name={} beats={} ms={} mortal-strike={} players={}",
                _round + 1, kRoundNames[_round], Tune::kRoundBeats[_round], RoundNominalMs(_round),
                MortalStrikeIn(_round) ? 1 : 0, fight.FightPlayers().size()));
        }

        void EndRound(GordokFight& fight, uint64 now)
        {
            CancelRuns(fight);
            EndYank(fight);
            SetFengusAttackable(fight, false);
            fight.SetKingTargetable(true);
            fight.SetMortalStrike(true);
            fight.HoldKing(false);
            uint32 const gain = kRoundGains[_round];
            bool const gained = gain < DireMaulGordok::KING_MOVE_COUNT && fight.GainMove(gain);
            ++_roundsDone;
            fight.Log("court-round-end", Acore::StringFormat("round={} ms={} gained={} steps={}", _round + 1,
                now - _startAt, gained ? DireMaulGordok::kKingMoveNames[gain] : "-", _stepIdx));
            _prevEnd = now;
            ++_round;
            _phase = _round < kRoundCount ? Phase::Waiting : Phase::Over;
            _callAt = _round < kRoundCount ? RoundCallMs(_round, _prevEnd) : 0;
            _endAt = 0;
            KeepKnights(fight);
        }

        // Every run a knight may still have (a wipe, a round's end, a `.dbtest` jump). Mol'dar's and Kreeg's moves
        // keep only tracked handles (D15 cancels them) and events on their owner (gone with him).
        void CancelRuns(GordokFight& fight)
        {
            if (Creature* c = Knight(fight, DireMaulRework::FAVOR_FENGUS))
                FengusCourtCancel(c);
            if (Creature* c = Knight(fight, DireMaulRework::FAVOR_SLIPKIK))
                SlipkikCourtCancel(c);
            if (Creature* c = Knight(fight, DireMaulRework::FAVOR_KROMCRUSH))
                KromcrushCourtCancel(c);
        }

        // ---- the beats ----------------------------------------------------------------------------------------------

        uint32 RunMove(GordokFight& fight, HenchmanMove move, uint32 favor, std::vector<ObjectGuid> targets,
            uint32 beat)
        {
            Creature* owner = Knight(fight, favor);
            Creature* boss = fight.Boss();
            if (!owner || !boss)
            {
                fight.Log("court-knight-missing", Acore::StringFormat("favor={} move={}",
                    DireMaulRework::kFavorNames[favor], uint32(move)));
                return 0;
            }
            HenchmanMoveArgs args;
            args.owner = owner;
            args.anchor = CircleMiddle(fight);
            args.targets = std::move(targets);
            args.beat = beat;
            args.hardMode = true;
            Map* map = boss->GetMap();
            args.track = [map](MechanicHandle h)
            {
                if (GordokFight* f = DireMaulGordok::FindGordokFight(map))
                    f->Track(h);
            };
            return DireMaulHenchmen::RunHenchmanMove(move, args);
        }

        void Do(GordokFight& fight, uint64 now, Step const& step)
        {
            ++_stepsRun;
            uint32 ms = 0;
            switch (step.act)
            {
                case Act::FengusChase:
                    ms = RunMove(fight, DireMaulHenchmen::MOVE_FENGUS_CHASE, DireMaulRework::FAVOR_FENGUS,
                        ChaseTargets(fight), step.moveBeat);
                    break;
                case Act::MoldarLane:
                    if (now < _laneFreeAt)
                    {
                        _pendingLaneBeat = step.moveBeat;   // the last lane's charge has not landed: this one waits
                        fight.Log("court-lane-wait", Acore::StringFormat("beat={} wait={}ms", step.beat,
                            _laneFreeAt - now));
                        return;
                    }
                    RunLane(fight, now, step.moveBeat);
                    return;
                case Act::KingLeap:
                {
                    std::vector<ObjectGuid> target;
                    if (Player* p = LeapTarget(fight))
                        target.push_back(p->GetGUID());
                    ms = target.empty() ? 0 : fight.KingMove(DireMaulGordok::KING_MOVE_LEAP_STOMP, target);
                    break;
                }
                case Act::MoldarDoor:
                    _pendingLaneBeat = 0;
                    ms = RunMove(fight, DireMaulHenchmen::MOVE_MOLDAR_DOOR, DireMaulRework::FAVOR_MOLDAR, {},
                        step.moveBeat);
                    break;
                case Act::KingStompLook:
                    ms = fight.KingMove(DireMaulGordok::KING_MOVE_STOMP_LOOK);
                    break;
                case Act::SlipkikWeb:
                    ms = RunMove(fight, DireMaulHenchmen::MOVE_SLIPKIK_WEB, DireMaulRework::FAVOR_SLIPKIK, {},
                        step.moveBeat);
                    break;
                case Act::KreegRound:
                    ms = RunMove(fight, DireMaulHenchmen::MOVE_KREEG_ROUND, DireMaulRework::FAVOR_KREEG, {},
                        step.moveBeat);
                    break;
                case Act::YankLine:
                    _yankOn = true;
                    _yankLineAt = now;
                    _nextYankAt = _startAt + BeatAtMs(5);
                    ms = uint32(_nextYankAt > now ? _nextYankAt - now : 0);    // live until the first Yank
                    break;
                case Act::Yank:
                    ms = StartYank(fight, now) ? Tune::kYankMarkMs : 0;
                    _nextYankAt = step.beat < 8 ? _startAt + BeatAtMs(step.beat + 1) : 0;
                    break;
                case Act::KromcrushWave:
                    ms = RunMove(fight, DireMaulHenchmen::MOVE_KROMCRUSH_ORDERS, DireMaulRework::FAVOR_KROMCRUSH, {},
                        step.moveBeat);
                    if (_round == 2)
                        _waveTwoAt = now + (ms ? ms : Tune::kWaveOneMs);
                    break;
                case Act::KingTriple:
                    ms = fight.KingMove(DireMaulGordok::KING_MOVE_TRIPLE_CHARGE);
                    break;
            }
            LogStep(fight, step.act, step.beat, ms);
        }

        void RunLane(GordokFight& fight, uint64 now, uint32 beat)
        {
            uint32 const ms = RunMove(fight, DireMaulHenchmen::MOVE_MOLDAR_LANE, DireMaulRework::FAVOR_MOLDAR, {},
                beat);
            _laneFreeAt = now + ms;
            LogStep(fight, Act::MoldarLane, beat, ms);
        }

        void LogStep(GordokFight& fight, Act act, uint32 beat, uint32 ms)
        {
            fight.Log("court-beat", Acore::StringFormat("round={} beat={} act={} ms={}{}", _round + 1, beat,
                ActName(act), ms, ms ? "" : " refused"));
        }

        // Four players for Fengus's chases, in a random order (the tank included: "the tank runs too").
        std::vector<ObjectGuid> ChaseTargets(GordokFight& fight)
        {
            std::vector<Player*> pool = fight.FightPlayers();
            std::vector<ObjectGuid> out;
            while (!pool.empty() && out.size() < DireMaulFengus::Tune::kCourtChases)
            {
                std::size_t const i = urand(0, uint32(pool.size() - 1));
                out.push_back(pool[i]->GetGUID());
                pool.erase(pool.begin() + std::ptrdiff_t(i));
            }
            return out;
        }

        // HM9: a random player, never the chased one (Fengus's mark) while another is left.
        Player* LeapTarget(GordokFight& fight)
        {
            std::vector<Player*> const players = fight.FightPlayers();
            if (players.empty())
                return nullptr;
            std::vector<bool> marked;
            for (Player* p : players)
                marked.push_back(p->HasAura(DireMaulFengus::SPELL_MARK));
            std::vector<std::size_t> const pick = LeapCandidates(marked);
            return pick.empty() ? nullptr : players[pick[urand(0, uint32(pick.size() - 1))]];
        }

        // ---- HM13 the Yank ------------------------------------------------------------------------------------------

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

        Player* FarthestOf(GordokFight& fight, uint64 current, float stickYd) const
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return nullptr;
            std::vector<Player*> const players = fight.FightPlayers();
            BossMechanics::Geo::Vec3 const source{ boss->GetPositionX(), boss->GetPositionY(), boss->GetPositionZ() };
            uint64 const pick = BossMechanics::ClearLine::FarthestPick(source, YankCandidates(players), current,
                stickYd);
            for (Player* player : players)
                if (player->GetGUID().GetRawValue() == pick)
                    return player;
            return nullptr;
        }

        void CancelYankLine(GordokFight& fight)
        {
            if (_yankLine)
                if (Creature* boss = fight.Boss())
                    Mechanic::Cancel(boss, _yankLine);
            _yankLine = {};
            _yankCarrier.Clear();
        }

        // Each second from round 2's start until the last Yank: the standing line from the King to the farthest player
        // (3 yd stick), invisible, no damage, only its carrier eligible, live until the next Yank (BM-D3).
        void UpdateYank(GordokFight& fight, uint64 now)
        {
            if (!_yanked.IsEmpty() && now >= _dragAt)
                Drag(fight, now);
            if (!_yankOn || _phase != Phase::Running || !_yanked.IsEmpty() || now < _yankLineAt)
                return;
            _yankLineAt = now + Tune::kYankRepickMs;
            if (!_nextYankAt)
            {
                CancelYankLine(fight);
                return;
            }
            uint64 const leftMs = _nextYankAt > now ? _nextYankAt - now : 0;
            if (leftMs < Tune::kYankRepickMs)
                return;     // the Yank is about to mark: keep the line as it is
            Player* carrier = FarthestOf(fight, _yankCarrier.IsEmpty() ? 0 : _yankCarrier.GetRawValue(),
                Tune::kYankStickYd);
            if (!carrier)
            {
                CancelYankLine(fight);
                return;
            }
            if (_yankLine && carrier->GetGUID() == _yankCarrier)
                return;
            CancelYankLine(fight);
            Creature* boss = fight.Boss();
            BossMechanics::Eligibility only;
            only.carriers.insert(carrier->GetGUID());
            only.playersOnly = true;
            MechanicRef ref = Mechanic::Line(boss, BossMechanics::Anchor(boss), BossMechanics::Anchor(carrier), 2.f,
                Ms(leftMs));
            ref.NoTelegraph().Eligible(only).DropSpot(BossMechanics::DropSpotRule().ClearLine().KeepFarthest()
                .MaxRange(Tune::kYankMaxRangeYd).Within(DireMaulGordok::GordokCircleBounds())).Tag(kTagYank);
            _yankLine = ref.Handle();
            fight.Track(_yankLine);
            _yankCarrier = carrier->GetGUID();
            fight.Log("court-yank-line", Acore::StringFormat("carrier={} left={}ms tag={}", carrier->GetName(), leftMs,
                kTagYank));
        }

        // The 1.5 s mark and line on the farthest player (no stick); the drag follows.
        bool StartYank(GordokFight& fight, uint64 now)
        {
            Creature* boss = fight.Boss();
            if (!boss || !_yanked.IsEmpty())
                return false;
            Player* target = FarthestOf(fight, 0, 0.f);
            if (!target)
                return false;
            CancelYankLine(fight);
            boss->CastSpell(target, SPELL_YANK_MARK, true);
            MechanicRef ref = Mechanic::Line(boss, BossMechanics::Anchor(boss), BossMechanics::Anchor(target),
                Tune::kYankLineYd, Ms(Tune::kYankMarkMs));
            ref.NoFillTimer().Color(BossMechanics::Color::Orange).Within(DireMaulGordok::GordokCircleBounds())
                .Tag(kTagYankMark);
            _yankMark = ref.Handle();
            fight.Track(_yankMark);
            _yanked = target->GetGUID();
            _dragAt = now + Tune::kYankMarkMs;
            ++_yanks;
            fight.Log("court-yank", Acore::StringFormat("n={} player={} yd={:.1f} tag={}", _yanks, target->GetName(),
                boss->GetExactDist2d(target), kTagYankMark));
            return true;
        }

        // The web's armed traps on the floor (D13's mines, tag 626, any owner on this map).
        std::vector<FloorTrap> ArmedTraps(Map const* map) const
        {
            std::vector<FloorTrap> out;
            BossMechanics::Registry const* reg = Mechanic::Read(map);
            if (!reg)
                return out;
            reg->ForEachActive(GameTime::GetGameTimeMS(), [&out](BossMechanics::ActiveMechanic const& m)
            {
                if (m.tag != DireMaulSlipkik::kTagCourtTrap || !m.mine || !m.mine->armed || m.mine->spent)
                    return;
                out.push_back({ m.id, { m.anchor.point.GetPositionX(), m.anchor.point.GetPositionY() },
                    m.shape.radius });
            });
            return out;
        }

        // The drag: to 2.5 yd in front of the King, 30% times his multiplier; every armed trap on the way goes off
        // (detonated now, before the player reaches it, so it hits nobody else and D13 removes it with its wires) and
        // hits the player where they land.
        void Drag(GordokFight& fight, uint64 now)
        {
            Creature* boss = fight.Boss();
            if (_yankMark && boss)
                Mechanic::Cancel(boss, _yankMark);
            _yankMark = {};
            Player* player = boss && !_yanked.IsEmpty() ? ObjectAccessor::GetPlayer(*boss, _yanked) : nullptr;
            _yanked.Clear();
            _yankLineAt = now;
            std::vector<Player*> const players = fight.FightPlayers();
            if (!player || !CountsAsPlayer(player)
                || std::find(players.begin(), players.end(), player) == players.end())
            {
                fight.Log("court-yank-lost", "the player left or died");
                return;
            }
            Vec2 const king = DungeonKit::PlaneOf(boss);
            Vec2 const from = DungeonKit::PlaneOf(player);
            float const bearing = DungeonKit::BearingTo(king, from);
            Vec2 const landing = YankLanding(king, from);
            float const yd = DungeonKit::Distance(from, landing);
            std::vector<FloorTrap> const traps = ArmedTraps(boss->GetMap());
            std::vector<uint32> const crossed = TrapsOnDrag(from, landing, traps);
            for (uint32 id : crossed)
                Mechanic::Detonate(boss, MechanicHandle{ id });
            float const pct = Tune::kYankPct;
            int32 const amount = int32(std::max<float>(1.f, float(fight.RefFlatOn(player, pct))
                * fight.KingDamageMult()));
            boss->CastCustomSpell(player, SPELL_YANK_HIT, &amount, nullptr, nullptr, true);
            DungeonKit::JumpTo(player, Position(landing.x, landing.y, FloorZ(boss, landing, boss->GetPositionZ()),
                bearing + DungeonKit::kPi), Tune::kYankSpeedXY, Tune::kYankSpeedZ);
            if (!crossed.empty())
                _landings.push_back({ player->GetGUID(), now + YankFlightMs(yd) + Tune::kYankLandSlackMs,
                    uint32(crossed.size()) });
            ++_drags;
            fight.Log("court-yank-drag", Acore::StringFormat("player={} yd={:.1f} pct={:.0f} mult={:.2f} traps={}",
                player->GetName(), yd, pct, fight.KingDamageMult(), crossed.size()));
        }

        // The traps a drag crossed, on the player where they landed: one 90% hit and D13's root a trap.
        void UpdateLandings(GordokFight& fight, uint64 now)
        {
            if (_landings.empty())
                return;
            Creature* boss = fight.Boss();
            std::vector<Landing> keep;
            for (Landing const& l : _landings)
            {
                if (now < l.at)
                {
                    keep.push_back(l);
                    continue;
                }
                Player* player = boss ? ObjectAccessor::GetPlayer(*boss, l.player) : nullptr;
                if (!CountsAsPlayer(player))
                    continue;
                Creature* trapper = Knight(fight, DireMaulRework::FAVOR_SLIPKIK);
                Unit* caster = trapper ? static_cast<Unit*>(trapper) : static_cast<Unit*>(boss);
                for (uint32 i = 0; i < l.traps; ++i)
                {
                    int32 const amount = int32(std::max<uint32>(1u, fight.RefFlatOn(player, Tune::kYankTrapPct)));
                    caster->CastCustomSpell(player, SPELL_YANK_TRAP_HIT, &amount, nullptr, nullptr, true);
                    ++_trapsSprung;
                }
                caster->AddAura(DireMaulSlipkik::SPELL_ICE_ROOT, player);
                fight.Log("court-yank-traps", Acore::StringFormat("player={} traps={} pct={:.0f}", player->GetName(),
                    l.traps, Tune::kYankTrapPct));
            }
            _landings.swap(keep);
        }

        void EndYank(GordokFight& fight)
        {
            CancelYankLine(fight);
            if (_yankMark)
                if (Creature* boss = fight.Boss())
                    Mechanic::Cancel(boss, _yankMark);
            _yankMark = {};
            _yanked.Clear();
            _yankOn = false;
            _nextYankAt = 0;
        }

        // ---- HM16 sudden death --------------------------------------------------------------------------------------

        void UpdateSudden(GordokFight& fight, uint64 now)
        {
            if (!_suddenAt)
            {
                if (now < Tune::kSuddenDeathMs)
                    return;
                StartSudden(fight, now, "clock");
            }
            uint64 const since = now - _suddenAt;
            uint32 const steps = uint32(1 + since / Tune::kSuddenStepMs);
            if (steps == _suddenSteps)
                return;
            _suddenSteps = steps;
            float const pct = SuddenExtraPct(since);
            fight.SetExtraDamagePct(pct);
            if (steps > 1)
                if (Creature* boss = fight.Boss())
                    boss->CastSpell(boss, SPELL_SUDDEN_LOOK, true);
            fight.Log("court-sudden-step", Acore::StringFormat("step={} extra={:.0f}% mult={:.2f}", steps, pct,
                fight.KingDamageMult()));
        }

        void StartSudden(GordokFight& fight, uint64 now, char const* why)
        {
            if (_suddenAt)
                return;
            _suddenAt = std::max<uint64>(now, 1);
            _suddenSteps = 0;
            fight.Say(DireMaulGordok::YELL_KING_SUDDEN);
            if (Creature* boss = fight.Boss())
                boss->CastSpell(boss, SPELL_SUDDEN_LOOK, true);
            fight.Log("court-sudden", Acore::StringFormat("why={} at={}s spec={}s", why, now / 1000,
                Tune::kSuddenDeathSpecMs / 1000));
        }

        // ---- `.dbtest` ----------------------------------------------------------------------------------------------

        void TakeRequests(GordokFight& fight, uint64 now)
        {
            std::vector<TestRequest> requests;
            {
                std::lock_guard<std::mutex> guard(RunningLock());
                requests.swap(_requests);
            }
            for (TestRequest const& r : requests)
            {
                switch (r.what)
                {
                    case Request::Round:
                        JumpToRound(fight, now, r.round);
                        break;
                    case Request::Yank:
                        StartYank(fight, now);
                        break;
                    case Request::Sudden:
                        StartSudden(fight, now, "dbtest");
                        break;
                }
                fight.Log("court-dbtest", Acore::StringFormat("request={} round={}", uint32(r.what), r.round + 1));
            }
        }

        // The round `round` (0-based) is called now: a running round ends first; the rounds skipped teach the King
        // their moves quietly.
        void JumpToRound(GordokFight& fight, uint64 now, uint32 round)
        {
            if (round >= kRoundCount)
                return;
            if (_phase == Phase::Running || _phase == Phase::Called)
            {
                if (_phase == Phase::Called)
                {
                    _phase = Phase::Running;
                    _startAt = now;
                }
                EndRound(fight, now);
            }
            for (uint32 r = _round; r < round && r < kRoundCount; ++r)
                if (kRoundGains[r] < DireMaulGordok::KING_MOVE_COUNT)
                    fight.GainMove(kRoundGains[r], true);
            _round = round;
            _phase = Phase::Waiting;
            _callAt = now;
        }

        void PublishState(GordokFight& fight)
        {
            uint64 const now = fight.ClockMs();
            std::string gained;
            for (uint32 move : { uint32(DireMaulGordok::KING_MOVE_TRIPLE_CHARGE),
                uint32(DireMaulGordok::KING_MOVE_AFTERSHOCK), uint32(DireMaulGordok::KING_MOVE_ROYAL_WHIRL) })
                if (fight.Gained(move))
                    gained += Acore::StringFormat("{}{}", gained.empty() ? "" : ",",
                        DireMaulGordok::kKingMoveNames[move]);
            uint32 knights = 0;
            for (uint32 favor = 0; favor < kKnightCount; ++favor)
                knights += Knight(fight, favor) ? 1 : 0;
            std::string s = Acore::StringFormat("t={}s round={} phase={} next={} targetable={} held={} gained={} "
                "knights={} hidden={} oob-hits={} yanks={} drags={} traps-sprung={} sudden={}", now / 1000,
                std::min<uint32>(_round + 1, kRoundCount), PhaseName(_phase),
                _phase == Phase::Waiting ? Acore::StringFormat("call@{}s", _callAt / 1000)
                    : _phase == Phase::Called ? Acore::StringFormat("start@{}s", _startAt / 1000)
                    : _phase == Phase::Running ? Acore::StringFormat("step {}/{}", _stepIdx, RoundSteps(_round).size())
                    : std::string("kill-window"),
                fight.KingTargetable() ? 1 : 0, fight.KingHeld() ? 1 : 0, gained.empty() ? "-" : gained, knights,
                HiddenCount(), _oobHits, _yanks, _drags, _trapsSprung,
                _suddenAt ? Acore::StringFormat("+{:.0f}%", SuddenExtraPct(now - _suddenAt))
                    : Acore::StringFormat("@{}s", Tune::kSuddenDeathMs / 1000));
            std::lock_guard<std::mutex> guard(RunningLock());
            _state = std::move(s);
        }

        void Unregister()
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find(_key);
            if (it != Running().end() && it->second == this)
                Running().erase(it);
        }

        RunKey _key{ 0, 0 };
        std::array<ObjectGuid, kKnightCount> _knights{};
        std::array<ObjectGuid, kKnightCount> _hidden{};     // the yielded henchmen hidden for the pull
        std::shared_ptr<std::vector<ObjectGuid>> _cheats = std::make_shared<std::vector<ObjectGuid>>();
        std::vector<TestRequest> _requests;                 // under RunningLock
        std::string _state;                                 // under RunningLock
        std::vector<Landing> _landings;
        MechanicHandle _outOfBounds;
        MechanicHandle _yankLine;
        MechanicHandle _yankMark;
        ObjectGuid _yankCarrier;
        ObjectGuid _yanked;
        Phase _phase = Phase::Waiting;
        uint32 _round = 0;                                  // the next or current round (0-based; 4: all done)
        std::size_t _stepIdx = 0;
        uint64 _callAt = 0;
        uint64 _startAt = 0;
        uint64 _endAt = 0;                                  // 0: round 3 before its second wave
        uint64 _prevEnd = 0;
        uint64 _laneFreeAt = 0;                             // Mol'dar's last lane has landed
        uint32 _pendingLaneBeat = 0;
        uint64 _waveTwoAt = 0;
        bool _waveTwoCalled = false;
        bool _yankOn = false;
        uint64 _yankLineAt = 0;
        uint64 _nextYankAt = 0;
        uint64 _dragAt = 0;
        uint64 _lastCheatAt = 0;
        uint64 _suddenAt = 0;
        uint32 _suddenSteps = 0;
        uint32 _keepMs = 0;
        uint32 _stateMs = 0;
        uint32 _roundsDone = 0;
        uint32 _stepsRun = 0;
        uint32 _oobHits = 0;
        uint32 _cheatCalls = 0;
        uint32 _yanks = 0;
        uint32 _drags = 0;
        uint32 _trapsSprung = 0;
        bool _engaged = false;
        bool _ended = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul court <subcommand>`
    // ----------------------------------------------------------------------------------------------------------------

    char constexpr kNotRunning[] = "Da Court is not running (an armed heroic pull of King Gordok).";

    // Queues `r` on the running package of the King near the GM; false (with an error) when none runs.
    bool Send(ChatHandler* handler, TestRequest r, char const* what)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulRework::NPC_GORDOK);
        if (!boss)
            return false;
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find({ boss->GetInstanceId(), boss->GetGUID().GetRawValue() });
            if (it == Running().end())
            {
                handler->SendErrorMessage(kNotRunning);
                return false;
            }
            it->second->Queue(r);
        }
        handler->PSendSysMessage("court: {} (queued for the next update).", what);
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        if (!DireMaulTest::RequireDireMaul(handler))
            return false;
        Creature* boss = DireMaulTest::FindBoss(handler, DireMaulRework::NPC_GORDOK);
        if (!boss)
            return false;
        handler->PSendSysMessage("court: registered={} heroic={} sudden={}s (spec {}s)",
            DireMaulGordok::GordokHardModeRegistered() ? 1 : 0, DungeonKit::IsHeroicMap(boss) ? 1 : 0,
            Tune::kSuddenDeathMs / 1000, Tune::kSuddenDeathSpecMs / 1000);
        std::lock_guard<std::mutex> guard(RunningLock());
        auto it = Running().find({ boss->GetInstanceId(), boss->GetGUID().GetRawValue() });
        handler->PSendSysMessage("court: {}", it == Running().end() ? std::string(kNotRunning)
            : it->second->StateLocked());
        return true;
    }

    bool HandleRound(ChatHandler* handler, uint32 round)
    {
        if (round < 1 || round > kRoundCount)
        {
            handler->SendErrorMessage("A round is 1 to 4 (1 Door and Chase, 2 Traps and Drinks, 3 Orders, 4 Whole "
                "Court).");
            return false;
        }
        return Send(handler, { Request::Round, round - 1 },
            "that round called now (a running round ends first; skipped rounds' moves gained)");
    }

    bool HandleYank(ChatHandler* handler)
    {
        return Send(handler, { Request::Yank, 0 }, "a Yank now (HM13: the 1.5 s line, then the drag)");
    }

    bool HandleSudden(ChatHandler* handler)
    {
        return Send(handler, { Request::Sudden, 0 }, "sudden death now (HM16: +10% at once and every 10 s)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "round",  HandleRound,  SEC_GAMEMASTER, Console::No },
            { "yank",   HandleYank,   SEC_GAMEMASTER, Console::No },
            { "sudden", HandleSudden, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// The knights (301735-301739): passive, hostile, unhurt stand-ins; the package moves them and their moves drive them.
// ---------------------------------------------------------------------------------------------------------------------

struct npc_dm_court_knight : public ScriptedAI
{
    explicit npc_dm_court_knight(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*mask*/) override
    {
        damage = 0;     // "the knights cannot be attacked": the Fengus knight is hit only for his controls
    }

    void SpellHit(Unit* caster, SpellInfo const* spell) override
    {
        if (me->GetEntry() == NPC_KNIGHT_FENGUS)
            FengusCourtSpellHit(me, caster, spell);     // D12: Shrug It Off counts and pushes him
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        if (type == POINT_MOTION_TYPE && id == Tune::kKnightWalkPoint && IsKnight(me->GetEntry()))
            me->SetFacingTo(PostFacing(me->GetEntry() - kCreatureFirst));
    }

    void UpdateAI(uint32 /*diff*/) override
    {
        DireMaulRework::NoAssist(me);   // rule 29: every boss add, every tick
    }
};

void AddSC_gordok_hard_mode()
{
    // The package for every armed pull (D15 asks only at a heroic pull with the North flag; checked again here).
    DireMaulGordok::RegisterGordokHardMode([](GordokFight& fight) -> std::unique_ptr<GordokHardMode>
    {
        if (!fight.Boss() || !fight.Heroic() || !fight.HardMode())
            return nullptr;
        return std::make_unique<DaCourt>(fight);
    });
    RegisterDungeonReworkCreatureAI(npc_dm_court_knight, DireMaulRework::kInstanceScriptName);
    // "gordok" is D15's key (RegisterBoss refuses a duplicate): the hard mode's table is "court".
    DireMaulTest::RegisterBoss(kKey, TestCommands());
}

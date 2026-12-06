/*
 * mod-dungeon-bosses, Zul'Gurub D1H: High Priestess Jeklik's hard mode, The low flight (heroic only; HANDOFF section
 * 3.7.1 and rule 32; SPEC docs/dungeons/zul-gurub-rework.md "## High Priestess Jeklik", "### Hard mode", JK14, rulings
 * 27, 31, 32, 34-38). It fights on D1's AI (boss_jeklik_rework) through JeklikFight.h, without editing it. Every
 * number is JeklikHardModeLogic.h's.
 *
 * What S0 and the frame already do: the trigger (the offering at the altar of Hir'eek, go_zg_altar: heroic only, held
 * through wipes, ended by her death or a clean, its own log line); the pull latch (PullArmedData) that makes
 * RaidBossAI::HardMode(); the kill slot `jeklikhm` (HardModeKillSlot) DONE inside her DONE when the pull was armed;
 * the hard mode loot bit at the pull (RaidBossSpec::hardModeLoot); `.dbtest zg hardmode jeklik on|off`. D1 reads the
 * hard mode health (320,000 a player) at the pull. Bots never arm it (the altar has nothing for bots; DC never uses
 * `hardmode`).
 *
 *   100% to 30%   the heroic; every Liquid Fire patch lasts 5 min (FireLifeMs); Burning Wake stays 15 s.
 *   30% to dead   The low flight: once D1's mechanic in flight ends, TakeOver; she is the bat for good at head height,
 *                 attackable, no threat list and no taunt (ClearThreatAndFreeze), Hir'eek's Embrace on her and the
 *                 yell. Then one mechanic at a time (LowFlightClock): every 8 s she wheels up and Dives a 20 yd lane
 *                 from where she is toward a random player whose lane stays on the floor inside the leash circle,
 *                 Hir'eek's shade flying the crossing lane, both burning (D1's Dive with the shade and the wake); she
 *                 hovers at the far end. A Shriek with a full pack every 30 s (the count runs on from her last takeoff
 *                 Shriek), one more Bat Rider with each (6 at most); every rider bombs at the air pace (4 s); fire
 *                 dropped from the takeover burns 60 s, at most 225 patches at once, the oldest out first (GAP-1,
 *                 ruling 2 A). A Snatch after every third Dive: the full 10 s, no drop, double damage taken, the
 *                 heroic's 0.5% a second heal.
 *
 * Bots (SPEC Bots row): no tank on her; both tanks on the bats (the main tank named too), DPS on her over the bats,
 * the taunt swap off (she cannot be taunted).
 *
 * `.dbtest zg jeklikhm <info|state|flight|dive|shriek|snatch>`.
 *
 * Nothing mirrored from another core or the stock scripts.
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Containers.h"
#include "Creature.h"
#include "InstanceScript.h"
#include "JeklikFight.h"
#include "JeklikHardModeLogic.h"
#include "JeklikLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectGuid.h"
#include "Player.h"
#include "Random.h"
#include "StringFormat.h"
#include "ZulGurubKit.h"
#include "ZulGurubRework.h"
#include "ZulGurubTestCommand.h"
#include <cmath>
#include <list>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

using namespace Acore::ChatCommands;
using namespace ZulGurubRework;
using namespace ZgJeklikHardMode;
using ZgJeklik::JeklikFight;
using ZgJeklik::JeklikHardMode;
using ZgJeklik::Stage;

namespace
{
    // D1 forwards her movement points at and above kHardModePointBase.
    uint32 constexpr kPointRise = ZgJeklik::kHardModePointBase + 1;
    float constexpr kTwoPi = 6.28318530718f;

    // The floor under (x, y), searched from 8 yd above `refZ`; nothing when there is none within 40 yd.
    std::optional<float> FloorUnder(WorldObject const* o, float x, float y, float refZ)
    {
        float const z = o->GetMap()->GetHeight(o->GetPhaseMask(), x, y, refZ + 8.f, true, 40.f);
        if (z > INVALID_HEIGHT)
            return z;
        return std::nullopt;
    }

    class LowFlight;

    // The running pulls' hard modes by her guid (`.dbtest zg jeklikhm`); maps update on several threads.
    std::mutex& LiveLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::unordered_map<uint64, LowFlight*>& Live()
    {
        static std::unordered_map<uint64, LowFlight*> live;
        return live;
    }

    class LowFlight final : public JeklikHardMode
    {
    public:
        enum class Phase : uint8
        {
            Heroic,         // 100% to 30%: the heroic with lasting fire
            Waiting,        // at the threshold: D1's mechanic in flight finishes first
            LowFlight,      // 30% to dead
        };

        ~LowFlight() override
        {
            Unregister();
        }

        static char const* PhaseName(Phase p)
        {
            switch (p)
            {
                case Phase::Heroic:
                    return "heroic";
                case Phase::Waiting:
                    return "waiting";
                case Phase::LowFlight:
                    return "low-flight";
            }
            return "?";
        }

        // ---- JeklikHardMode ---------------------------------------------------------------------------------------

        void OnEngage(JeklikFight& fight) override
        {
            _fight = &fight;
            _boss = fight.Jeklik()->GetGUID();
            {
                std::lock_guard<std::mutex> guard(LiveLock());
                Live()[_boss.GetRawValue()] = this;
            }
            // Rule 32: the one line on arming (the offering's own line is the instance's).
            fight.Log("hardmode", Acore::StringFormat("armed the-low-flight health_pp={} fire={}s (cap {}) "
                "low_flight_fire={}s (cap {}) wake={}s threshold={:.0f}% dive_every={}s lane={:.0f}yd shriek_every={}s "
                "snatch_every={} snatch_taken={:.0f}% rider_pace={}s riders=+{}/shriek (max +{})",
                ZgJeklik::kHardModeHealthPerPlayer, Tune::kFireLifeMs / 1000, ZgJeklik::Tune::kMaxFirePatches,
                Tune::kLowFlightFireLifeMs / 1000, Tune::kLowFlightMaxFirePatches, Tune::kWakeLifeMs / 1000,
                Tune::kThresholdPct, Tune::kDiveEveryMs / 1000, Tune::kLaneLengthYd, Tune::kShriekEveryMs / 1000,
                Tune::kDivesPerSnatch, Tune::kSnatchDamageTakenPct, Tune::kRiderPaceMs / 1000, Tune::kRidersPerShriek,
                Tune::kMaxRiderJoins));
        }

        uint32 FireLifeMs(JeklikFight const& /*fight*/, uint32 /*normalMs*/) const override
        {
            return Tune::kFireLifeMs;
        }

        uint32 WakeLifeMs(JeklikFight const& /*fight*/, uint32 /*normalMs*/) const override
        {
            return Tune::kWakeLifeMs;
        }

        float ThresholdPct(JeklikFight const& /*fight*/) const override
        {
            return Tune::kThresholdPct;
        }

        void OnThreshold(JeklikFight& fight) override
        {
            RequestTakeover(fight, "threshold");
        }

        void OnUpdate(JeklikFight& fight, uint32 /*diff*/) override
        {
            Stage const stage = fight.CurrentStage();
            if (_phase != Phase::LowFlight && stage == Stage::Shriek && _lastStage != Stage::Shriek)
                _lastShriekAt = fight.FightMs();
            _lastStage = stage;

            if (_phase == Phase::Waiting)
            {
                if (fight.TakeOver("the low flight"))
                    Begin(fight);
                return;
            }
            if (_phase == Phase::LowFlight)
                Drive(fight);
        }

        void OnBeat(JeklikFight& fight) override
        {
            if (_phase != Phase::LowFlight)
                return;
            // Her mark is reasserted each second: nothing dispels it, but a strip must not end the tell.
            Creature* me = fight.Jeklik();
            if (!me->HasAura(SPELL_HIREEKS_EMBRACE))
                me->CastSpell(me, SPELL_HIREEKS_EMBRACE, true);
        }

        void OnSnatchEnd(JeklikFight& fight, char const* /*why*/) override
        {
            if (_phase == Phase::LowFlight)
                _clock.SnatchEnded(fight.FightMs());
        }

        void OnDiveStruck(JeklikFight& fight, Lane const& /*lane*/) override
        {
            if (_phase != Phase::LowFlight)
                return;
            ++_struck;
            _clock.Struck(fight.FightMs());
        }

        void OnMovementInform(JeklikFight& /*fight*/, uint32 /*type*/, uint32 id) override
        {
            if (id == kPointRise)
                _riseArrived = true;
        }

        void ConfigureDescriptor(JeklikFight& fight, BossMechanics::Descriptor& d) override
        {
            if (_phase != Phase::LowFlight && fight.CurrentStage() != Stage::HardMode)
                return;
            // No tank on her (she cannot be taunted): both tanks on the bats, DPS on her over the bats (SPEC Bots).
            d.tauntSwaps.clear();
            d.targets.emplace_back(ZgJeklik::NPC_JEKLIK_BAT, 2, BossMechanics::Who::MainTank);
            if (!fight.Snatching())     // D1 names her at 4 for the Snatch
                d.targets.emplace_back(ZgJeklik::kEntry, 3, BossMechanics::Who::Dps);
        }

        void OnEnd(JeklikFight& fight, bool died) override
        {
            fight.Jeklik()->RemoveAurasDueToSpell(SPELL_HIREEKS_EMBRACE);
            fight.Log("hardmode", Acore::StringFormat("end died={} phase={} takeover={}s dives={} struck={} shrieks={} "
                "snatches={} joins={} packs_skipped={} refused={} riders={} patches={}", died ? 1 : 0,
                PhaseName(_phase), _takeoverAt == kNever ? 0 : _takeoverAt / 1000, _dives, _struck, _shrieks,
                _snatches, _joins, _packsSkipped, _refused, fight.Riders(), fight.LiveFirePatches()));
            Unregister();
            _fight = nullptr;
        }

        // ---- `.dbtest zg jeklikhm` ---------------------------------------------------------------------------------

        bool TestFlight()
        {
            if (!_fight || _phase != Phase::Heroic)
                return false;
            RequestTakeover(*_fight, "test");
            return true;
        }

        bool TestNow(Action a)
        {
            if (!_fight || _phase != Phase::LowFlight)
                return false;
            uint32 const now = _fight->FightMs();
            switch (a)
            {
                case Action::Dive:
                    _clock.diveDueAt = now;
                    break;
                case Action::Shriek:
                    _clock.shriekDueAt = now;
                    break;
                case Action::Snatch:
                    _clock.snatchDueAt = now;
                    break;
                default:
                    return false;
            }
            return true;
        }

        void PrintState(ChatHandler* handler) const
        {
            if (!_fight)
            {
                handler->PSendSysMessage("{}", "jeklikhm: no fight");
                return;
            }
            uint32 const now = _fight->FightMs();
            auto in = [now](uint32 at) -> std::string
            {
                if (at == kNever)
                    return "-";
                return at <= now ? "due" : Acore::StringFormat("{}ms", at - now);
            };
            handler->PSendSysMessage("jeklikhm: phase {} (D1 stage {}), takeover {}, threshold {:.0f}%, rising {}",
                PhaseName(_phase), ZgJeklik::StageName(_fight->CurrentStage()),
                _takeoverAt == kNever ? std::string("-") : Acore::StringFormat("{}s", _takeoverAt / 1000),
                Tune::kThresholdPct, _rising ? 1 : 0);
            handler->PSendSysMessage("jeklikhm: next dive {}, shriek {}, snatch {} (dives since {}/{})",
                in(_clock.diveDueAt), in(_clock.shriekDueAt), in(_clock.snatchDueAt), _clock.divesSinceSnatch,
                Tune::kDivesPerSnatch);
            handler->PSendSysMessage("jeklikhm: dives {} struck {} shrieks {} (packs skipped {}) snatches {} "
                "joins {}/{} refused {} riders {} fire patches {}", _dives, _struck, _shrieks, _packsSkipped,
                _snatches, _joins, Tune::kMaxRiderJoins, _refused, _fight->Riders(), _fight->LiveFirePatches());
        }

    private:
        void Unregister()
        {
            if (_boss.IsEmpty())
                return;
            std::lock_guard<std::mutex> guard(LiveLock());
            auto it = Live().find(_boss.GetRawValue());
            if (it != Live().end() && it->second == this)
                Live().erase(it);
            _boss.Clear();
        }

        void RequestTakeover(JeklikFight& fight, char const* why)
        {
            if (_phase != Phase::Heroic)
                return;
            _phase = Phase::Waiting;
            fight.LogCycle("lowflight", Acore::StringFormat("threshold why={} stage={} waiting={}", why,
                ZgJeklik::StageName(fight.CurrentStage()), fight.InMechanic() ? 1 : 0));
        }

        // The takeover: Hir'eek takes her.
        void Begin(JeklikFight& fight)
        {
            _phase = Phase::LowFlight;
            uint32 const now = fight.FightMs();
            _takeoverAt = now;
            Creature* me = fight.Jeklik();
            fight.SetBatForm(true);
            fight.ClearThreatAndFreeze();
            fight.SetFireLifeMs(Tune::kLowFlightFireLifeMs);
            fight.SetMaxFirePatches(Tune::kLowFlightMaxFirePatches);
            fight.SetRiderPaceMs(Tune::kRiderPaceMs);
            me->CastSpell(me, SPELL_HIREEKS_EMBRACE, true);
            float const floor = FloorUnder(me, me->GetPositionX(), me->GetPositionY(), me->GetPositionZ())
                .value_or(me->GetPositionZ());
            fight.HoverAt(Position(me->GetPositionX(), me->GetPositionY(), floor + Tune::kHeadHeightYd,
                me->GetOrientation()));
            fight.Say(ZgJeklik::SAY_LOW_FLIGHT);
            _clock.Start(now, _lastShriekAt);
            fight.RefreshDescriptor();
            fight.LogCycle("lowflight", Acore::StringFormat("start riders={} patches={} shriek_in={}ms dive_in={}ms",
                fight.Riders(), fight.LiveFirePatches(), _clock.shriekDueAt - now, _clock.diveDueAt - now));
        }

        // One mechanic at a time (rule 23); a due Snatch first, then a Shriek, then a Dive.
        void Drive(JeklikFight& fight)
        {
            uint32 const now = fight.FightMs();
            if (_rising)
            {
                if (_riseArrived || now >= _riseBy)
                    CommitDive(fight, now);
                return;
            }
            if (fight.InMechanic())
                return;
            switch (_clock.Next(now))
            {
                case Action::Snatch:
                    DoSnatch(fight, now);
                    break;
                case Action::Shriek:
                    DoShriek(fight, now);
                    break;
                case Action::Dive:
                    StartRise(fight, now);
                    break;
                default:
                    break;
            }
        }

        void Refused(JeklikFight& fight, Action a, uint32 now, char const* why)
        {
            ++_refused;
            _clock.Refused(a, now);
            fight.LogCycle("lowflight", Acore::StringFormat("{} refused why={}", ActionName(a), why));
        }

        void DoSnatch(JeklikFight& fight, uint32 now)
        {
            std::vector<Player*> pool = fight.FightPlayers();
            if (pool.empty())
            {
                Refused(fight, Action::Snatch, now, "nobody");
                return;
            }
            ZgJeklik::SnatchRules rules;
            rules.maxMs = Tune::kSnatchMs;
            rules.dropPct = Tune::kSnatchDropPct;
            rules.damageTakenPct = Tune::kSnatchDamageTakenPct;
            rules.heal = true;      // the heroic's 0.5% a second stays
            if (!fight.Snatch(Acore::Containers::SelectRandomContainerElement(pool), rules))
            {
                Refused(fight, Action::Snatch, now, "d1");
                return;
            }
            ++_snatches;
            _clock.Snatched();
        }

        // Her pack bats alive near her (D1 tracks them; the hooks do not expose the list).
        static uint32 LiveBats(Creature* me)
        {
            std::list<Creature*> bats;
            me->GetCreatureListWithEntryInGrid(bats, ZgJeklik::NPC_JEKLIK_BAT, Tune::kBatCountYd);
            uint32 n = 0;
            for (Creature* bat : bats)
                if (bat->IsAlive())
                    ++n;
            return n;
        }

        void DoShriek(JeklikFight& fight, uint32 now)
        {
            uint32 const live = LiveBats(fight.Jeklik());
            bool const pack = PackAllowed(live, fight.Targets(ZgJeklik::Tune::kBatsPerK));
            if (!fight.Shriek(pack))
            {
                Refused(fight, Action::Shriek, now, "d1");
                return;
            }
            ++_shrieks;
            _clock.Shrieked(now);
            uint32 const before = fight.Riders();
            uint32 const after = RidersAfterShriek(before, _joins);
            if (after > before)
            {
                fight.SetRiders(after);
                ++_joins;
            }
            if (!pack)
                ++_packsSkipped;
            fight.LogCycle("lowflight", Acore::StringFormat("shriek n={} pack={} live_bats={} riders={}->{} "
                "joins={}/{} patches={}", _shrieks, pack ? 1 : 0, live, before, fight.Riders(), _joins,
                Tune::kMaxRiderJoins, fight.LiveFirePatches()));
        }

        // The wheel-up: she climbs to the hover height over where she is, then Dives (CommitDive).
        void StartRise(JeklikFight& fight, uint32 now)
        {
            Creature* me = fight.Jeklik();
            float const floor = FloorUnder(me, me->GetPositionX(), me->GetPositionY(), me->GetPositionZ())
                .value_or(me->GetPositionZ() - Tune::kHeadHeightYd);
            _rising = true;
            _riseArrived = false;
            _riseBy = now + Tune::kRiseTimeoutMs;
            _clock.Dove(now);
            me->GetMotionMaster()->Clear();
            me->GetMotionMaster()->MovePoint(kPointRise, me->GetPositionX(), me->GetPositionY(), floor + Tune::kRiseYd,
                FORCED_MOVEMENT_NONE, Tune::kRiseSpeed, 0.f, false);
        }

        // The Dive: a 20 yd lane from where she is toward a random fight player (rule 19: the far end on the floor,
        // inside the leash circle); the ground spot when nobody gives one.
        void CommitDive(JeklikFight& fight, uint32 now)
        {
            _rising = false;
            Creature* me = fight.Jeklik();
            Point2 const from{ me->GetPositionX(), me->GetPositionY() };
            std::optional<float> const floorFrom = FloorUnder(me, from.x, from.y, me->GetPositionZ());
            float const floor = floorFrom.value_or(me->GetPositionZ() - Tune::kRiseYd);
            if (me->GetPositionZ() < floor + Tune::kRiseMinYd)
            {
                // A stalled climb: D1's Dive reads the floor from up there (JeklikHardModeLogic.h kRiseYd).
                me->NearTeleportTo(from.x, from.y, floor + Tune::kRiseYd, me->GetOrientation());
                fight.LogCycle("lowflight", Acore::StringFormat("rise stalled z={:.1f} floor={:.1f}",
                    me->GetPositionZ(), floor));
            }

            Point2 const center{ kJeklikGroundSpot.x, kJeklikGroundSpot.y };
            std::vector<Player*> pool = fight.FightPlayers();
            Acore::Containers::RandomShuffle(pool);
            std::optional<Lane> lane;
            Player* aim = nullptr;
            for (Player* p : pool)
            {
                Point2 const at{ p->GetPositionX(), p->GetPositionY() };
                if (!AimOk(from, at))
                    continue;
                Lane const l = ZgJeklik::LaneToward(from, at, Tune::kLaneLengthYd);
                if (!LaneFits(l, center, ZgJeklik::Tune::kArenaRadiusYd))
                    continue;
                std::optional<float> const floorTo = FloorUnder(me, l.to.x, l.to.y, floor + Tune::kMaxLaneStepYd);
                if (!floorTo || std::fabs(*floorTo - floor) > Tune::kMaxLaneStepYd)
                    continue;
                lane = l;
                aim = p;
                break;
            }
            if (!lane)
                lane = FallbackLane(from, center, float(rand_norm()) * kTwoPi);
            if (!fight.Dive(*lane, true, true))
            {
                Refused(fight, Action::Dive, now, "d1");
                return;
            }
            ++_dives;
            fight.LogCycle("lowflight", Acore::StringFormat("dive n={} toward={} from=({:.1f}, {:.1f}) "
                "to=({:.1f}, {:.1f}) next_in={}ms", _dives, aim ? aim->GetName() : std::string("spot"), lane->from.x,
                lane->from.y, lane->to.x, lane->to.y, _clock.diveDueAt > now ? _clock.diveDueAt - now : 0));
        }

        JeklikFight* _fight = nullptr;
        ObjectGuid _boss;
        Phase _phase = Phase::Heroic;
        Stage _lastStage = Stage::Idle;
        uint32 _lastShriekAt = kNever;
        uint32 _takeoverAt = kNever;
        LowFlightClock _clock;
        bool _rising = false;
        bool _riseArrived = false;
        uint32 _riseBy = 0;
        uint32 _dives = 0;
        uint32 _struck = 0;
        uint32 _shrieks = 0;
        uint32 _snatches = 0;
        uint32 _joins = 0;
        uint32 _refused = 0;
        uint32 _packsSkipped = 0;
    };

    // ---- `.dbtest zg jeklikhm` -----------------------------------------------------------------------------------

    // The running pull's hard mode (an error and nullptr when there is none). Commands run between map updates.
    LowFlight* FindLowFlight(ChatHandler* handler)
    {
        Creature* boss = ZgTest::FindBoss(handler, ZgJeklik::kEntry);
        if (!boss)
            return nullptr;
        {
            std::lock_guard<std::mutex> guard(LiveLock());
            auto it = Live().find(boss->GetGUID().GetRawValue());
            if (it != Live().end())
                return it->second;
        }
        handler->SendErrorMessage("{}", "No hard mode pull is running (offer at the altar of Hir'eek, or `.dbtest zg "
            "hardmode jeklik on`, on heroic; then pull her).");
        return nullptr;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        InstanceScript* instance = ZgTest::GmInstance(handler);
        if (!instance)
            return false;
        uint32 const boss = ZgJeklikHardMode::kBossSlot;
        handler->PSendSysMessage("{}: boss {}, pull latch {}, kill slot {} {}; aspects in force {}",
            kBossNames[ZgJeklikHardMode::kKillSlot], DungeonTest::StateName(ZulGurubKit::SlotState(instance, boss)),
            instance->GetData(PullArmedData(boss)), ZgJeklikHardMode::kKillSlot,
            DungeonTest::StateName(ZulGurubKit::SlotState(instance, ZgJeklikHardMode::kKillSlot)),
            ZulGurubKit::AspectCount(instance));
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        LowFlight* lf = FindLowFlight(handler);
        if (!lf)
            return false;
        lf->PrintState(handler);
        return true;
    }

    template <class Fn>
    bool Act(ChatHandler* handler, char const* what, Fn&& fn)
    {
        LowFlight* lf = FindLowFlight(handler);
        if (!lf)
            return false;
        if (fn(lf))
            handler->PSendSysMessage("jeklikhm: {} now", what);
        else
            handler->PSendSysMessage("jeklikhm: {} refused (the wrong phase for it)", what);
        return true;
    }

    bool HandleFlight(ChatHandler* handler)
    {
        return Act(handler, "the low flight", [](LowFlight* lf) { return lf->TestFlight(); });
    }

    bool HandleDive(ChatHandler* handler)
    {
        return Act(handler, "dive", [](LowFlight* lf) { return lf->TestNow(Action::Dive); });
    }

    bool HandleShriek(ChatHandler* handler)
    {
        return Act(handler, "shriek", [](LowFlight* lf) { return lf->TestNow(Action::Shriek); });
    }

    bool HandleSnatch(ChatHandler* handler)
    {
        return Act(handler, "snatch", [](LowFlight* lf) { return lf->TestNow(Action::Snatch); });
    }

    ChatCommandTable const& JeklikHardModeTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "flight", HandleFlight, SEC_GAMEMASTER, Console::No },
            { "dive",   HandleDive,   SEC_GAMEMASTER, Console::No },
            { "shriek", HandleShriek, SEC_GAMEMASTER, Console::No },
            { "snatch", HandleSnatch, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_zg_jeklik_hard_mode()
{
    ZgJeklik::RegisterJeklikHardMode([](Creature* /*boss*/) { return std::make_unique<LowFlight>(); });
    ZgTest::RegisterBoss(ZgJeklikHardMode::kKey, JeklikHardModeTestCommands());
}

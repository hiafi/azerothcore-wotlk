/*
 * mod-dungeon-bosses, Dire Maul D14: Captain Kromcrush's move for Da Court (HenchmanMoves.h MOVE_KROMCRUSH_ORDERS; the
 * hard mode's round 3 "Da Orders" and the final round's beats 5 to 8; docs/dungeons/dire-maul-3-north.md HM14, HM15,
 * north doc 1426-1570; hub rulings 102, 103; handoff section 3.5 D14 / D15H, F77 CalledCombination). Pure numbers,
 * spots, orders and shapes: KromcrushLogic.h `namespace Court`. Registered from AddSC_boss_captain_kromcrush_rework
 * (boss_captain_kromcrush_rework.cpp) through RegisterKromcrushCourtMove().
 *
 * D15H's call (HenchmanMoveArgs): `owner` casts, registers and summons (the yielded Kromcrush at his post on the
 * circle's edge, or a stand-in; it must be able to hit players: hostile to them for the round, D15H's knight setup,
 * as for the other henchmen's moves); `anchor` is the circle's middle; `targets` is unused (the Reavers pick their own
 * spots); `track` receives every real registry Zone; `hardMode` true: 90% a beat (false: 70%). `beat`:
 *   - Court::kBeatWaveOne (1): round 3's first wave: three Reavers, three orders, then "Again!" or "Backwards!" and
 *     the same three once more. Returns 19,500 ms.
 *   - Court::kBeatWaveTwo (2): round 3's second wave: five Reavers (all four orders and one repeat), then the replay.
 *     Returns 29,500 ms.
 *   - Court::kBeatFinalRound (5): the final round's beat 5: three Reavers jump in and their orders are shouted; they
 *     carry them out on beats 6, 7 and 8 (no replay). Returns 12,000 ms.
 *   - any other beat: the first wave's form.
 *
 * The timeline (Court::ClockOf; every number in KromcrushLogic.h):
 *   t 0       the Reavers (NPC_COURT_REAVER, not attackable) appear at the owner and leap to their spots: a Charge
 *             Reaver to the circle's edge facing the middle, the others within 12 yd of the middle, 10 yd apart.
 *   t 1.5 s   the first chain (DungeonKit::CalledCombination, Sequential): the owner shouts each order in turn, 1 s
 *             apart, and its sign shows over its Reaver for that second (no floor drawing: the group remembers). Then
 *             the chain runs a strike every 2 s, each drawn 1.5 s before as it winds up (the bots see each punch one
 *             punch ahead, lookAheadPunches 1).
 *   then      1 s after the last strike: "Again!" or "Backwards!" (half and half) and the same chain once more, in the
 *             same order or reversed, with the wind-ups only (AllAtOnce, no calls). A Charge Reaver charges back.
 *   end       the Reavers leap out to the owner and vanish.
 * Shapes (HM14): Stomp a 10 yd circle on the Reaver; Close in a donut beyond 8 yd of it reaching past the circle;
 * Split two 60 degree, 15 yd cones (its front and back); Charge an 8 yd lane from it through the middle to the far
 * edge. Every beat is 90% on hard mode (the tank row on the tank), no Weakened (s7 #30 A: no Penalty column).
 *
 * KromcrushCourtCancel(owner) ends a run early (a wipe, the round's abort). A run lives on the owner's event queue
 * (it dies with the owner) and in a guarded table keyed by (instance, owner) for the cancel; a new call on the same
 * owner ends the old run first. It reads no other wing's state (ruling 12) and no flag at all.
 *
 * Mirrored code (AGENTS.md credit rule): none. The guarded run table follows D12's Fengus court moves (this build).
 */

#include "BossMechanics.h"
#include "Creature.h"
#include "CreatureTextMgr.h"
#include "DireMaulRework.h"
#include "DungeonKit.h"
#include "DungeonKitCombo.h"
#include "GameTime.h"
#include "HenchmanMoves.h"
#include "KromcrushLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Random.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

using namespace DireMaulKromcrush;
using BossMechanics::MechanicHandle;
using DireMaulHenchmen::HenchmanMoveArgs;

// Da Court's exports beside the registration (HenchmanMoves.h declarations: a shared-file request in the D14 report).
void KromcrushCourtCancel(Creature* owner);
void RegisterKromcrushCourtMove();

namespace
{
    char constexpr kCourtKey[] = "kromcrush-court";
    float constexpr kJumpSpeedZ = 12.f;
    float constexpr kChargeSpeed = 42.f;

    std::size_t RandomIndex(std::size_t n)
    {
        return n > 1 ? std::size_t(urand(0, uint32(n - 1))) : 0;
    }

    uint64 NowMs()
    {
        return uint64(GameTime::GetGameTimeMS().count());
    }

    void Log(Creature const* owner, char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(DireMaulRework::kLogDungeon, kCourtKey, mechanic, Acore::StringFormat("{} owner={}",
            detail, owner ? owner->GetEntry() : 0));
    }

    // The owner speaks: Kromcrush by his creature_text, a stand-in by a plain yell of the same words.
    void Shout(Creature* owner, uint8 group, char const* words)
    {
        if (owner->GetEntry() == NPC_KROMCRUSH)
            sCreatureTextMgr->SendChat(owner, group);
        else
            owner->Yell(words, LANG_UNIVERSAL);
    }

    struct CourtReaver
    {
        ObjectGuid guid;
        Court::ReaverSpot spot;
        float z = 0.f;
        bool farSide = false;       // a Charge Reaver after its first charge
    };

    enum class CourtPhase : uint8
    {
        Jump,
        First,
        Replay,
        Out,
        Done,
    };

    // One wave's state, shared by its tick (on the owner's event queue) and the cancel.
    struct CourtRun
    {
        Vec2 center;
        float z = 0.f;
        Position home;
        std::vector<CourtReaver> reavers;
        DungeonKit::CalledCombination first;
        DungeonKit::CalledCombination replay;
        std::vector<std::size_t> replayOrder;
        Court::Clock clock;
        Court::Wave wave;
        bool backwards = false;
        bool hardMode = true;
        uint32 beat = 0;
        uint64 startMs = 0;
        uint64 lastMs = 0;
        CourtPhase phase = CourtPhase::Jump;
        std::function<void(MechanicHandle)> track;
    };

    // ---- the guarded table (instance, owner) -> run ----------------------------------------------------------------

    using CourtKey = std::pair<uint32, uint64>;

    std::mutex& CourtLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::map<CourtKey, std::weak_ptr<CourtRun>>& CourtRuns()
    {
        static std::map<CourtKey, std::weak_ptr<CourtRun>> runs;
        return runs;
    }

    CourtKey KeyOf(Creature const* owner)
    {
        return { owner->GetInstanceId(), owner->GetGUID().GetRawValue() };
    }

    std::shared_ptr<CourtRun> FindCourtRun(Creature const* owner)
    {
        std::lock_guard<std::mutex> guard(CourtLock());
        auto& runs = CourtRuns();
        auto it = runs.find(KeyOf(owner));
        if (it == runs.end())
            return nullptr;
        std::shared_ptr<CourtRun> run = it->second.lock();
        if (!run)
            runs.erase(it);
        return run;
    }

    void StoreCourtRun(Creature const* owner, std::shared_ptr<CourtRun> const& run)
    {
        std::lock_guard<std::mutex> guard(CourtLock());
        CourtRuns()[KeyOf(owner)] = run;
    }

    void DropCourtRun(Creature const* owner, CourtRun const* run)
    {
        std::lock_guard<std::mutex> guard(CourtLock());
        auto& runs = CourtRuns();
        auto it = runs.find(KeyOf(owner));
        if (it == runs.end())
            return;
        std::shared_ptr<CourtRun> live = it->second.lock();
        if (!live || live.get() == run)
            runs.erase(it);
    }

    // ---- the Reavers -----------------------------------------------------------------------------------------------

    Creature* ReaverOf(Creature* owner, CourtRun const& run, std::size_t i)
    {
        if (i >= run.reavers.size() || run.reavers[i].guid.IsEmpty())
            return nullptr;
        return ObjectAccessor::GetCreature(*owner, run.reavers[i].guid);
    }

    float FloorZ(Creature const* owner, Vec2 p, float nearZ)
    {
        float const z = owner->GetMap()->GetHeight(owner->GetPhaseMask(), p.x, p.y, nearZ + 5.f, true, 15.f);
        return z > INVALID_HEIGHT && std::fabs(z - nearZ) <= Court::kZBandYd ? z : nearZ;
    }

    bool OnFloor(Creature const* owner, Vec2 p, float nearZ)
    {
        float const z = owner->GetMap()->GetHeight(owner->GetPhaseMask(), p.x, p.y, nearZ + 5.f, true, 15.f);
        return z > INVALID_HEIGHT && std::fabs(z - nearZ) <= Court::kZBandYd;
    }

    // A Reaver leaps from where it is to `to` in about `ms`.
    void Leap(Creature* reaver, Position const& to, uint32 ms)
    {
        float const d = reaver->GetExactDist2d(to.GetPositionX(), to.GetPositionY());
        float const speedXY = std::max(10.f, d / (std::max<uint32>(ms, 500) / 1000.f));
        reaver->GetMotionMaster()->Clear();
        reaver->GetMotionMaster()->MoveJump(to.GetPositionX(), to.GetPositionY(), to.GetPositionZ(), speedXY,
            kJumpSpeedZ);
    }

    void JumpIn(Creature* owner, CourtRun& run)
    {
        uint32 const life = run.clock.total + 3000;
        for (CourtReaver& r : run.reavers)
        {
            TempSummon* reaver = owner->SummonCreature(NPC_COURT_REAVER, owner->GetPosition(),
                TEMPSUMMON_TIMED_DESPAWN, life);
            if (!reaver)
                continue;
            reaver->SetReactState(REACT_PASSIVE);
            reaver->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
            reaver->SetUnitFlag(UNIT_FLAG_NOT_SELECTABLE);
            reaver->CastSpell(reaver, SPELL_COURT_JUMP_IN, true);
            Leap(reaver, Position(r.spot.at.x, r.spot.at.y, r.z, r.spot.facing), Court::kJumpMs - 300);
            r.guid = reaver->GetGUID();
        }
    }

    void JumpOut(Creature* owner, CourtRun& run)
    {
        for (std::size_t i = 0; i < run.reavers.size(); ++i)
            if (Creature* reaver = ReaverOf(owner, run, i))
            {
                reaver->CastSpell(reaver, SPELL_COURT_JUMP_OUT, true);
                Leap(reaver, run.home, Court::kJumpOutMs - 200);
                reaver->DespawnOrUnsummon(Milliseconds(Court::kJumpOutMs));
            }
    }

    void DespawnReavers(Creature* owner, CourtRun& run)
    {
        for (std::size_t i = 0; i < run.reavers.size(); ++i)
            if (Creature* reaver = ReaverOf(owner, run, i))
                reaver->DespawnOrUnsummon();
        for (CourtReaver& r : run.reavers)
            r.guid.Clear();
    }

    // A Reaver carries out its order at its strike (the look; the Zone does the hit).
    void Carry(Creature* owner, std::weak_ptr<CourtRun> const& weak, std::size_t i)
    {
        std::shared_ptr<CourtRun> run = weak.lock();
        if (!run)
            return;
        Creature* reaver = ReaverOf(owner, *run, i);
        if (!reaver)
            return;
        CourtReaver& r = run->reavers[i];
        switch (r.spot.order)
        {
            case Court::Order::Stomp:
                reaver->CastSpell(reaver, SPELL_COURT_STOMP_LOOK, true);
                break;
            case Court::Order::Split:
                reaver->CastSpell(reaver, SPELL_COURT_SPLIT_LOOK, true);
                break;
            case Court::Order::CloseIn:
                reaver->HandleEmoteCommand(EMOTE_ONESHOT_BATTLE_ROAR);
                break;
            case Court::Order::Charge:
            {
                Vec2 const to = r.farSide ? r.spot.at : Court::ChargeEnd(r.spot, run->center);
                reaver->GetMotionMaster()->Clear();
                reaver->GetMotionMaster()->MoveCharge(to.x, to.y, FloorZ(owner, to, run->z), kChargeSpeed);
                r.farSide = !r.farSide;
                break;
            }
        }
    }

    // ---- the chains ------------------------------------------------------------------------------------------------

    // One ComboShape a Reaver shape (Split gives two); punch i is Reaver i's shapes.
    DungeonKit::CalledCombinationSpec ChainSpec(CourtRun const& run, std::weak_ptr<CourtRun> const& weak, bool replay,
        std::vector<DungeonKit::ComboPunch>& punches)
    {
        DungeonKit::CalledCombinationSpec spec;
        spec.timing = replay ? Court::ReplayTiming() : Court::FirstChainTiming();
        spec.zTolerance = Court::kZBandYd;
        spec.lookAheadPunches = 1;
        spec.drawCalls = false;             // the order shows over its Reaver, not on the floor
        spec.drawLive = true;               // each beat is drawn as it winds up
        spec.tag = 0;                       // each shape carries its order's tag (configure)
        spec.dungeon = DireMaulRework::kLogDungeon;
        spec.boss = kCourtKey;
        spec.name = replay ? "replay" : "chain";

        BossMechanics::SpotBounds bounds;
        BossMechanics::SpotBounds::Area area;
        area.center = Position(run.center.x, run.center.y, run.z, 0.f);
        area.radius = Court::kBoundYd;
        area.zMin = run.z - Court::kZBandYd;
        area.zMax = run.z + Court::kZBandYd;
        bounds.areas.push_back(area);

        float const pct = run.hardMode ? Court::kHitPctHardMode : Court::kHitPctOther;
        std::function<void(MechanicHandle)> const track = run.track;
        std::vector<std::vector<uint8>> shapesOf(run.reavers.size());
        for (std::size_t i = 0; i < run.reavers.size(); ++i)
        {
            Court::Order const order = run.reavers[i].spot.order;
            uint32 const tag = Court::OrderTag(order);
            for (DungeonKit::ComboShapeDef const& def : Court::ShapesOf(run.reavers[i].spot, run.center))
            {
                DungeonKit::ComboShape shape;
                shape.def = def;
                shape.pct = pct;
                shape.tankPct = pct;
                shape.school = 0;
                shape.spellId = Court::OrderHitSpell(order);
                shape.weakened = false;
                shape.color = BossMechanics::Color::Red;
                shape.name = Court::OrderName(order);
                shape.configure = [tag, bounds, track](BossMechanics::MechanicRef& ref)
                {
                    ref.Tag(tag).Within(bounds);
                    if (track)
                        track(ref.Handle());
                };
                shapesOf[i].push_back(uint8(spec.shapes.size()));
                spec.shapes.push_back(std::move(shape));
            }
        }

        std::vector<std::size_t> const order = replay ? run.replayOrder : Court::ReplayOrder(run.reavers.size(), false);
        punches.clear();
        for (std::size_t p : order)
            punches.push_back({ shapesOf[p] });

        if (!replay)
            spec.onCall = [weak](Creature* owner, uint8 punch, std::vector<DungeonKit::PlacedShape> const&, uint32)
            {
                std::shared_ptr<CourtRun> run = weak.lock();
                if (!run || punch >= run->reavers.size())
                    return;
                Court::Order const o = run->reavers[punch].spot.order;
                Shout(owner, Court::OrderText(o), Court::OrderYell(o));
                if (Creature* reaver = ReaverOf(owner, *run, punch))
                    reaver->CastSpell(reaver, Court::OrderSignSpell(o), true);
            };
        spec.onStrike = [weak, order](Creature* owner, uint8 punch)
        {
            if (punch < order.size())
                Carry(owner, weak, order[punch]);
        };
        return spec;
    }

    bool StartChain(Creature* owner, std::shared_ptr<CourtRun> const& run, bool replay)
    {
        std::vector<DungeonKit::ComboPunch> punches;
        DungeonKit::CalledCombination& combo = replay ? run->replay : run->first;
        combo.Configure(ChainSpec(*run, run, replay, punches));
        return combo.Start(owner, Court::Frame(run->center, run->z), std::move(punches));
    }

    void FinishCourtRun(Creature* owner, std::shared_ptr<CourtRun> const& run, char const* why)
    {
        if (run->phase == CourtPhase::Done)
            return;
        run->phase = CourtPhase::Done;
        run->first.Stop(owner);
        run->replay.Stop(owner);
        if (std::string(why) != "done")
            DespawnReavers(owner, *run);
        DropCourtRun(owner, run.get());
        Log(owner, "court-orders-end", Acore::StringFormat("why={} reavers={} beat={} replay={} hardmode={}", why,
            run->reavers.size(), run->beat, !run->wave.replay ? "none" : (run->backwards ? "backwards" : "again"),
            run->hardMode ? 1 : 0));
    }

    // The run's clock: every Court::kTickMs on the owner's event queue until the Reavers are gone.
    void CourtTick(Creature* owner, std::shared_ptr<CourtRun> const& run)
    {
        if (run->phase == CourtPhase::Done)
            return;
        if (!owner->IsInWorld() || !owner->IsAlive())
        {
            FinishCourtRun(owner, run, "owner-gone");
            return;
        }
        uint64 const now = NowMs();
        uint32 const diff = uint32(now - run->lastMs);
        run->lastMs = now;
        uint32 const elapsed = uint32(now - run->startMs);

        run->first.Update(owner, diff);
        run->replay.Update(owner, diff);

        if (run->phase == CourtPhase::Jump && elapsed >= run->clock.firstStart)
        {
            for (std::size_t i = 0; i < run->reavers.size(); ++i)
                if (Creature* reaver = ReaverOf(owner, *run, i))
                {
                    reaver->GetMotionMaster()->Clear();
                    reaver->SetFacingTo(run->reavers[i].spot.facing);
                }
            bool const started = StartChain(owner, run, false);
            run->phase = CourtPhase::First;
            Log(owner, "court-orders-chain", Acore::StringFormat("started={} punches={}", started ? 1 : 0,
                run->reavers.size()));
        }
        if (run->phase == CourtPhase::First && run->wave.replay && elapsed >= run->clock.replayYell)
        {
            run->first.Stop(owner);     // every strike is past: nothing is left to cancel
            Shout(owner, run->backwards ? SAY_COURT_BACKWARDS : SAY_COURT_AGAIN,
                run->backwards ? "Backwards!" : "Again!");
            bool const started = StartChain(owner, run, true);
            run->phase = CourtPhase::Replay;
            Log(owner, "court-orders-replay", Acore::StringFormat("how={} started={}",
                run->backwards ? "backwards" : "again", started ? 1 : 0));
        }
        if ((run->phase == CourtPhase::First || run->phase == CourtPhase::Replay) && elapsed >= run->clock.jumpOut)
        {
            run->first.Stop(owner);
            run->replay.Stop(owner);
            JumpOut(owner, *run);
            run->phase = CourtPhase::Out;
        }
        if (run->phase == CourtPhase::Out && elapsed >= run->clock.total)
        {
            FinishCourtRun(owner, run, "done");
            return;
        }
        owner->m_Events.AddEventAtOffset([owner, run]()
        {
            CourtTick(owner, run);
        }, Milliseconds(Court::kTickMs));
    }

    uint32 KromcrushOrders(HenchmanMoveArgs const& args)
    {
        Creature* owner = args.owner;
        if (!owner || !owner->IsInWorld() || !owner->GetMap())
            return 0;
        if (std::shared_ptr<CourtRun> old = FindCourtRun(owner))
            FinishCourtRun(owner, old, "replaced");

        auto run = std::make_shared<CourtRun>();
        bool const anchored = args.anchor.GetPositionX() != 0.f || args.anchor.GetPositionY() != 0.f;
        Position const middle = anchored ? args.anchor : owner->GetPosition();
        run->center = { middle.GetPositionX(), middle.GetPositionY() };
        run->z = middle.GetPositionZ();
        run->home = owner->GetPosition();
        run->hardMode = args.hardMode;
        run->beat = args.beat;
        run->track = args.track;
        run->wave = Court::WaveOf(args.beat);
        run->backwards = run->wave.replay && urand(0, 1) == 1;
        run->clock = Court::ClockOf(run->wave.reavers, run->wave.replay);
        run->startMs = NowMs();
        run->lastMs = run->startMs;

        std::vector<Court::Order> const orders = Court::PickOrders(run->wave.reavers, RandomIndex);
        float const z = run->z;
        std::vector<Court::ReaverSpot> const spots = Court::PlaceReavers(run->center, orders, RandomIndex,
            [owner, z](Vec2 p) { return OnFloor(owner, p, z); });
        for (Court::ReaverSpot const& s : spots)
        {
            CourtReaver r;
            r.spot = s;
            r.z = FloorZ(owner, s.at, z);
            run->reavers.push_back(r);
        }
        run->replayOrder = Court::ReplayOrder(run->reavers.size(), run->backwards);

        JumpIn(owner, *run);
        StoreCourtRun(owner, run);
        owner->m_Events.AddEventAtOffset([owner, run]()
        {
            CourtTick(owner, run);
        }, Milliseconds(Court::kTickMs));

        std::string chain;
        for (CourtReaver const& r : run->reavers)
            chain += Acore::StringFormat("{}{}@({:.1f}, {:.1f})", chain.empty() ? "" : ",",
                Court::OrderName(r.spot.order), r.spot.at.x, r.spot.at.y);
        Log(owner, "court-orders", Acore::StringFormat("beat={} reavers={} chain={} replay={} ms={} pct={:.0f} "
            "hardmode={}", args.beat, run->reavers.size(), chain, !run->wave.replay ? "none"
            : (run->backwards ? "backwards" : "again"), run->clock.total,
            args.hardMode ? Court::kHitPctHardMode : Court::kHitPctOther, args.hardMode ? 1 : 0));
        return run->clock.total;
    }
}

// Ends a run early (D15H: a wipe or an aborted round): the chains' shapes, the Reavers.
void KromcrushCourtCancel(Creature* owner)
{
    if (!owner)
        return;
    if (std::shared_ptr<CourtRun> run = FindCourtRun(owner))
        FinishCourtRun(owner, run, "canceled");
}

// From AddSC_boss_captain_kromcrush_rework (boss_captain_kromcrush_rework.cpp declares it).
void RegisterKromcrushCourtMove()
{
    DireMaulHenchmen::RegisterHenchmanMove(DireMaulHenchmen::MOVE_KROMCRUSH_ORDERS, KromcrushOrders);
}

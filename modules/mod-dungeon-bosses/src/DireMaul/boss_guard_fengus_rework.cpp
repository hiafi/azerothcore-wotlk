/*
 * mod-dungeon-bosses, Dire Maul D12: Guard Fengus (14321), "Run Him Ragged" (hub rulings 75-79, 102, 112, 121, 124,
 * 130). Build spec docs/dungeons/dire-maul-3-north.md "Guard Fengus" (GF1-GF8, Build spec 643-688) and the favor frame
 * (north doc 45-84); Da Court HM6 / HM7 (north doc 1426-1570, 1682-1683); handoff section 3.5 D12 digest, 3.6, 3.8
 * (his courtyard, NAVMESH North 3), section 7 #25 A (his patrol trimmed to the courtyard) and section 10. Bound by
 * apps/dbc-tools source/npcs/dire_maul/guard_fengus.py (SmartAI off; this WP's rev drops his eight SmartAI rows).
 * Pure rules: FengusLogic.h.
 *
 * Da Court's moves (FIRST deliverable, HenchmanMoves.h; N 1426-1570, 1682-1683): AddSC_boss_guard_fengus_rework
 * registers them through RegisterFengusCourtMoves().
 *   MOVE_FENGUS_CHASE      HM6: four chases of 5 s each (20 s, the return value). Each chase marks one player
 *                          (SPELL_MARK 218080), who flees (a BM flee circle, tag 620; the tank runs too). The owner
 *                          runs at 90% of a player's speed plus 10% a whole second and strikes on a swing of
 *                          SwingMs(whole seconds) for 90% (hardMode false: 30% / 40%) of the player's reference
 *                          health. The last second of chases one to three is HM7's Whirlwind (the owner stops; 8 yd,
 *                          1 s warning, 90%, tag 621). Targets: args.targets in order (cycling), else a random living
 *                          player within 60 yd of args.anchor who was not the last one chased. A chased player who
 *                          dies or leaves is replaced for the rest of the chase. Controls on the owner count by Shrug
 *                          It Off (no taunt for the bots; a human taunt still turns him for its verdict's time).
 *   MOVE_FENGUS_WHIRLWIND  HM7 alone: the 1 s, 8 yd Whirlwind round the owner where he stands. Returns 1,000 ms.
 * D15H's contract: the owner is hostile to and attackable by the players for the round (the yielded Fengus is faction
 * 35); the owner's AI forwards SpellHit to FengusCourtSpellHit (the yielded Fengus's AI does it itself) so Shrug It
 * Off counts and pushes him; FengusCourtCancel(owner) ends a run early (a wipe, the round's end). A run lives on the
 * owner's event queue (it dies with the owner) and in a guarded table by (instance, owner) for the two exports; a new
 * MOVE_FENGUS_CHASE on the same owner ends the old run first.
 *
 * The fight:
 *   GF1 The Chase: at the pull, then back to back, a random living player on his floor (the tank included; not the
 *       one just chased while another qualifies) is marked (2 s, yell) and chased for 30 s; he attacks only that player
 *       and ignores threat. The bots' flee rule: a persistent circle on him (tag 568) with the mark's bearer as its
 *       only carrier, round the nine pillars and the block, toward the ranged; a marked tank stands (normal) or runs
 *       (heroic: Tank bots run too).
 *   GF2 Ferocity: a stack every 3 s of a chase (normal ten; heroic no cap), all dropped at each mark (heroic too: R20
 *       D, user 2026-12-08, CLEAR1); his run speed 70% of a player's plus 10% a stack, his swing 2 s at 10% more
 *       attack speed a stack, each blow 30% / 40% (Strike 218082: Physical, melee class, so dodge, parry, miss and
 *       armor apply).
 *   GF3 Shrug It Off (KT-DM's ControlCounter): per chase, slows, roots, stuns and knockbacks work in full (at most
 *       4 s), then half, then not at all ("Dat not work twice!"); the taunt turns him 3 s, then 1.5 s, then nothing. A
 *       knockback the core voids on a dungeon boss is pushed by the counter (F-1 QUEUE [BM-D2 -> D12]: the descriptor's
 *       ControlEntry is KnockbackByScript()).
 *   GF4 Shield Charge: the chased player over 20 yd away, at most every 10 s: a 2 s bar and a 4 yd lane from him to
 *       the player's spot (clipped 1.5 yd short of a pillar, the block or the edge; tag 569), 50% / 70%; he charges
 *       down it as the bar ends, then the chase goes on.
 *   GF5 Winded: a chase that runs its 30 s with no blow landed on a player stuns him 5 s with 50% more damage taken.
 *   GF6 heroic Blood in the Air: every blow that lands (not a dodge, parry or miss) gives one Ferocity stack (R20
 *       D: was two) and heals him 1% of his health ("More! MORE!").
 *   GF7 The yield: two Winded before 10% health: at 10% he yields (KT-DM's Yield: credit, favor, chest, no death).
 *       Crossing 10% with fewer: he fights to his death (the favor is lost for the pull).
 *   GF8 The chased player dies: the chase ends as if timed out, never Winded; the next mark at once.
 *
 * Every firing logs one INFO line "dire-maul-build fengus <mechanic> ... hp=<pct> t=<s>"; `.dbtest diremaul fengus
 * info|state|mark|charge|winded|yield|whirl` fires one on demand.
 *
 * Cooldown API sites: none (every timer is the fight's own clock or the run's GameTime stamps).
 * Mirrored code (AGENTS.md credit rule): none (the stock fight was eight SmartAI rows; the gossip buff keeps the stock
 * row 7's cast of 22817).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DireMaulTestCommand.h"
#include "DungeonKit.h"
#include "DungeonKitChase.h"
#include "DungeonKitControlCount.h"
#include "FengusLogic.h"
#include "GameTime.h"
#include "HenchmanMoves.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicFlee.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "ScriptedGossip.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "ThreatManager.h"
#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace DireMaulRework;
using namespace DireMaulFengus;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DireMaulHenchmen::HenchmanMoveArgs;
using DungeonKit::IsHeroicMap;

// Da Court's exports (HenchmanMoves.h declarations: a shared-file request in the D12 report).
void FengusCourtSpellHit(Creature* owner, Unit* caster, SpellInfo const* spell);
void FengusCourtCancel(Creature* owner);
void RegisterFengusCourtMoves();

namespace
{
    char constexpr kKey[] = "fengus";
    char constexpr kCourtKey[] = "fengus-court";
    float constexpr kCatchYd = 5.f;             // the flee circle on the chaser (BM-D2's example)
    uint32 constexpr kFleeTickMs = 500;
    uint32 constexpr kCourtFleeWarnMs = 500;
    uint32 constexpr kChargePointId = 0x46470001;   // "FG" 1: MovementInform for the Shield Charge
    uint32 constexpr kAuraSyncMs = 1000;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    uint64 NowMs()
    {
        return uint64(GameTime::GetGameTimeMS().count());
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::size_t RandomIndex(std::size_t n)
    {
        static thread_local std::mt19937 rng{ std::random_device{}() };
        return n > 1 ? std::uniform_int_distribution<std::size_t>(0, n - 1)(rng) : 0;
    }

    // The flee rule's blockers: the nine pillars and the block's three circles.
    std::vector<BossMechanics::Flee::Blocker> FleeBlockers()
    {
        std::vector<BossMechanics::Flee::Blocker> out;
        for (Obstacle const& o : kObstacles)
            out.push_back({ o.x, o.y, o.r });
        return out;
    }

    // The flee circle on `chaser` for `runner` (GF1 tag 568, HM6 tag 620).
    MechanicHandle RegisterFlee(Creature* chaser, Player* runner, uint32 warnMs, uint32 lastMs, bool tankStays,
        uint32 tag)
    {
        BossMechanics::Eligibility who;
        who.carriers.insert(runner->GetGUID());
        who.playersOnly = true;
        MechanicRef ref = Mechanic::Circle(chaser, BossMechanics::Anchor(chaser), kCatchYd, Ms(warnMs));
        ref.Persistent(Ms(lastMs), Ms(kFleeTickMs)).Eligible(who).NoTelegraph()
            .Flee(BossMechanics::Flee::Spec().Blockers(FleeBlockers()).TowardRoles(BossMechanics::Flee::kTowardRanged)
                .TankStays(tankStays))
            .Tag(tag);
        return ref.Handle();
    }

    // His run speed now: `runPct` of a player's, cut by the strongest slow on him (the counter already shortened it).
    void ApplyRunPct(Creature* unit, float runPct)
    {
        float const rate = SlowedRate(runPct, unit->GetMaxNegativeAuraModifier(SPELL_AURA_MOD_DECREASE_SPEED));
        if (std::fabs(unit->GetSpeedRate(MOVE_RUN) - rate) > 0.005f)
            unit->SetSpeed(MOVE_RUN, rate, true);
    }

    // A blow (Strike 218082, Physical, melee class: dodge, parry, miss and armor apply) for `pct` of the target's
    // reference health.
    void Strike(Creature* unit, Unit* target, float pct)
    {
        unit->SetFacingToObject(target);
        int32 const amount = int32(DungeonKit::RefFlatOn(unit, target, pct));
        unit->CastCustomSpell(target, SPELL_STRIKE, &amount, nullptr, nullptr, true);
    }

    bool Controlled(Creature const* unit)
    {
        return unit->HasUnitState(UNIT_STATE_LOST_CONTROL) || unit->HasUnitState(UNIT_STATE_CASTING);
    }

    DungeonKit::ChaserSpec ChaseSpec(bool fixate)
    {
        DungeonKit::ChaserSpec spec;
        spec.speed = 0.f;               // the script sets his speed every tick (Ferocity, Da Court's ramp)
        spec.honorSlows = false;        // ... slows included (ApplyRunPct)
        spec.reach = 1.5f;
        spec.pauseOnControl = Ms(1000);
        spec.repath = Ms(250);
        spec.endOnArrive = false;       // he stays on the player and swings
        spec.tauntImmune = false;       // a taunt must reach SpellHit (Shrug It Off turns him itself)
        spec.fixate = fixate;
        return spec;
    }

    // ---------------------------------------------------------------------------------------------------------------
    // Da Court (HM6, HM7): MOVE_FENGUS_CHASE and MOVE_FENGUS_WHIRLWIND
    // ---------------------------------------------------------------------------------------------------------------

    struct CourtRun
    {
        ObjectGuid owner;
        Position anchor;
        std::vector<ObjectGuid> targets;
        std::function<void(MechanicHandle)> track;
        bool hardMode = true;
        bool heroic = false;
        uint64 startMs = 0;
        uint64 lastTickMs = 0;
        uint32 chases = Tune::kCourtChases;
        std::optional<uint32> cycle;            // the chase now (0-based)
        bool whirled = false;                   // this cycle's Whirlwind is out
        ObjectGuid chased;
        ObjectGuid lastChased;
        ObjectGuid tauntBy;
        uint64 tauntUntilMs = 0;
        uint64 nextSwingMs = 0;
        uint64 lastShrugYellMs = 0;
        MechanicHandle flee;
        DungeonKit::Chaser chaser;
        DungeonKit::ControlCounter shrug;
        bool done = false;
        uint32 blows = 0;
        uint32 whirls = 0;
        uint32 replaced = 0;
    };

    using CourtKey = std::pair<uint32, uint64>;     // (instance id, owner raw guid)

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

    void CourtLog(Creature const* owner, char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(kLogDungeon, kCourtKey, mechanic, Acore::StringFormat("{} owner={}", detail,
            owner ? owner->GetEntry() : 0));
    }

    void CourtTrack(CourtRun const& run, MechanicHandle handle)
    {
        if (handle && run.track)
            run.track(handle);
    }

    // The bots' controls on the owner for the run (by guid; no taunt: the bots never taunt him on the court).
    uint8 constexpr kCourtControlKinds = DungeonKit::kControlKindAll
        & uint8(~DungeonKit::ControlKindBit(DungeonKit::ControlKindId::Taunt));

    void AddCourtControls(Creature* owner)
    {
        uint64 const guid = owner->GetGUID().GetRawValue();
        uint32 const entry = owner->GetEntry();
        Mechanic::EditDescriptor(owner, [guid, entry](BossMechanics::Descriptor& d)
        {
            d.controls.push_back(BossMechanics::ControlEntry::Kinds(entry, kCourtControlKinds).OnUnit(guid)
                .Protect(SPELL_MARK, Tune::kControlProtectYd).KnockbackByScript());
            d.holds.push_back(BossMechanics::HoldEntry::Controls(entry, 0, kCourtControlKinds).FreshOnly()
                .OnUnit(guid));
        });
    }

    void RemoveCourtControls(Creature* owner)
    {
        uint64 const guid = owner->GetGUID().GetRawValue();
        Mechanic::EditDescriptor(owner, [guid](BossMechanics::Descriptor& d)
        {
            d.controls.erase(std::remove_if(d.controls.begin(), d.controls.end(),
                [guid](BossMechanics::ControlEntry const& e) { return e.guid == guid; }), d.controls.end());
            d.holds.erase(std::remove_if(d.holds.begin(), d.holds.end(),
                [guid](BossMechanics::HoldEntry const& e)
                {
                    return e.guid == guid && e.action == BossMechanics::HoldEntry::Action::Controls;
                }), d.holds.end());
        });
    }

    Player* CourtPlayer(Creature* owner, ObjectGuid guid)
    {
        if (guid.IsEmpty())
            return nullptr;
        Player* player = ObjectAccessor::GetPlayer(*owner, guid);
        return CountsAsPlayer(player) && player->GetMap() == owner->GetMap() ? player : nullptr;
    }

    // The chase's player: args.targets in order (cycling past a dead one), else a random living player near the
    // anchor, not the last one chased while another qualifies (RB-70: one with no live mark first).
    Player* PickCourtTarget(Creature* owner, CourtRun const& run, uint32 cycle)
    {
        if (!run.targets.empty())
        {
            for (std::size_t k = 0; k < run.targets.size(); ++k)
            {
                ObjectGuid const guid = run.targets[(cycle + k) % run.targets.size()];
                if (guid == run.chased && run.targets.size() > 1)
                    continue;
                if (Player* player = CourtPlayer(owner, guid))
                    return player;
            }
            return nullptr;
        }
        std::vector<Player*> players;
        std::vector<MarkCandidate> candidates;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (!CountsAsPlayer(player) || player->GetExactDist2d(run.anchor.GetPositionX(),
                run.anchor.GetPositionY()) > Tune::kCourtPickRangeYd)
                continue;
            players.push_back(player);
            candidates.push_back({ player->GetGUID().GetRawValue(), true, player->HasAura(SPELL_MARK) });
        }
        uint64 const last = !run.chased.IsEmpty() ? run.chased.GetRawValue() : run.lastChased.GetRawValue();
        std::optional<std::size_t> const pick = PickMark(candidates, last, RandomIndex);
        return pick ? players[*pick] : nullptr;
    }

    void EndCourtChase(Creature* owner, CourtRun& run)
    {
        if (run.chaser.Active())
            run.chaser.Stop(owner);
        if (run.flee)
            Mechanic::Cancel(owner, run.flee);
        run.flee = MechanicHandle();
        if (Player* player = CourtPlayer(owner, run.chased))
            player->RemoveAurasDueToSpell(SPELL_MARK, owner->GetGUID());
        else if (!run.chased.IsEmpty())
            if (Player* gone = ObjectAccessor::GetPlayer(*owner, run.chased))
                gone->RemoveAurasDueToSpell(SPELL_MARK, owner->GetGUID());
        if (!run.chased.IsEmpty())
            run.lastChased = run.chased;
        run.chased.Clear();
        run.tauntBy.Clear();
        run.tauntUntilMs = 0;
    }

    // Marks and chases `player` for the rest of the cycle (`leftMs`).
    void StartCourtChase(Creature* owner, CourtRun& run, Player* player, uint32 leftMs)
    {
        EndCourtChase(owner, run);
        run.chased = player->GetGUID();
        if (Aura* mark = owner->AddAura(SPELL_MARK, player))
        {
            mark->SetMaxDuration(int32(leftMs));
            mark->SetDuration(int32(leftMs));
        }
        run.flee = RegisterFlee(owner, player, kCourtFleeWarnMs, std::max<uint32>(leftMs, kCourtFleeWarnMs), false,
            kTagCourtChase);
        CourtTrack(run, run.flee);
        run.shrug.NewChase(owner);
        run.nextSwingMs = 0;
        run.chaser.Start(owner, player, ChaseSpec(false));
    }

    void FinishCourtRun(Creature* owner, std::shared_ptr<CourtRun> const& run, char const* why)
    {
        if (run->done)
            return;
        run->done = true;
        EndCourtChase(owner, *run);
        run->shrug.Disarm();
        if (owner->IsInWorld())
        {
            RemoveCourtControls(owner);
            owner->UpdateSpeed(MOVE_RUN, true);
            owner->RemoveAurasDueToSpell(SPELL_COURT_WHIRL_LOOK);
        }
        DropCourtRun(owner, run.get());
        CourtLog(owner, "court-chase-end", Acore::StringFormat("why={} blows={} whirls={} replaced={} hardmode={}",
            why, run->blows, run->whirls, run->replaced, run->hardMode ? 1 : 0));
    }

    // HM7: the 8 yd Whirlwind round the owner where he stands, 1 s warning.
    MechanicHandle CourtWhirl(Creature* owner, bool hardMode, std::function<void(MechanicHandle)> const& track)
    {
        bool const heroic = IsHeroicMap(owner);
        float const pct = hardMode ? Tune::kCourtWhirlPct : Tune::kBlowPct(heroic);
        owner->StopMoving();
        owner->CastSpell(owner, SPELL_COURT_WHIRL_CAST, false);
        Position const at = owner->GetPosition();
        MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(at), Tune::kCourtWhirlRadiusYd,
            Ms(Tune::kCourtWhirlWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_COURT_WHIRL_HIT)
            .Color(BossMechanics::Color::Red).Tag(kTagCourtWhirl);
        MechanicHandle const handle = ref.Handle();
        if (handle && track)
            track(handle);
        owner->m_Events.AddEventAtOffset([owner]()
        {
            if (owner->IsInWorld() && owner->IsAlive())
                owner->CastSpell(owner, SPELL_COURT_WHIRL_LOOK, true);
        }, Ms(Tune::kCourtWhirlWarnMs));
        CourtLog(owner, "court-whirl", Acore::StringFormat("at=({:.1f}, {:.1f}) r={:.0f} pct={:.0f} tag={} hardmode={}",
            at.GetPositionX(), at.GetPositionY(), Tune::kCourtWhirlRadiusYd, pct, kTagCourtWhirl, hardMode ? 1 : 0));
        return handle;
    }

    // The run's clock: every kCourtTickMs on the owner's event queue until the last chase ends.
    void CourtTick(Creature* owner, std::shared_ptr<CourtRun> const& run)
    {
        if (run->done)
            return;
        if (!owner->IsInWorld() || !owner->IsAlive())
        {
            FinishCourtRun(owner, run, "owner-gone");
            return;
        }
        uint64 const now = NowMs();
        uint32 const diff = uint32(std::min<uint64>(now - run->lastTickMs, 1000));
        run->lastTickMs = now;
        uint32 const elapsed = uint32(std::min<uint64>(now - run->startMs, CourtTotalMs(run->chases)));
        CourtStep const step = CourtStepAt(elapsed, run->chases);
        if (step.phase == CourtPhase::Done)
        {
            FinishCourtRun(owner, run, "done");
            return;
        }

        if (!run->cycle || *run->cycle != step.index)
        {
            run->cycle = step.index;
            run->whirled = false;
            owner->RemoveAurasDueToSpell(SPELL_COURT_WHIRL_LOOK);
            uint32 const chaseMs = step.index + 1 == run->chases ? Tune::kCourtCycleMs
                : Tune::kCourtCycleMs - Tune::kCourtWhirlWarnMs;
            uint32 const leftMs = chaseMs > step.inCycleMs ? chaseMs - step.inCycleMs : 0;
            if (Player* player = PickCourtTarget(owner, *run, step.index))
            {
                StartCourtChase(owner, *run, player, leftMs);
                CourtLog(owner, "court-chase", Acore::StringFormat("chase={}/{} player={} ms={} tag={}",
                    step.index + 1, run->chases, player->GetName(), leftMs, kTagCourtChase));
            }
            else
            {
                EndCourtChase(owner, *run);
                CourtLog(owner, "court-chase-none", Acore::StringFormat("chase={}/{}", step.index + 1, run->chases));
            }
        }

        if (step.phase == CourtPhase::Whirl)
        {
            if (!run->whirled)
            {
                run->whirled = true;
                EndCourtChase(owner, *run);
                ++run->whirls;
                CourtWhirl(owner, run->hardMode, run->track);
            }
        }
        else if (!run->chased.IsEmpty())
        {
            Player* marked = CourtPlayer(owner, run->chased);
            if (!marked)
            {
                // GF8 on the court: the chased player died or left: a new one for the rest of this chase.
                uint32 const leftMs = step.index + 1 == run->chases ? Tune::kCourtCycleMs - step.inCycleMs
                    : Tune::kCourtCycleMs - Tune::kCourtWhirlWarnMs - std::min(step.inCycleMs,
                    Tune::kCourtCycleMs - Tune::kCourtWhirlWarnMs);
                Player* next = leftMs ? PickCourtTarget(owner, *run, step.index + 1) : nullptr;
                if (next)
                {
                    ++run->replaced;
                    StartCourtChase(owner, *run, next, leftMs);
                    CourtLog(owner, "court-chase-replaced", Acore::StringFormat("chase={}/{} player={} ms={}",
                        step.index + 1, run->chases, next->GetName(), leftMs));
                }
                else
                    EndCourtChase(owner, *run);
            }
            else
            {
                Unit* target = marked;
                if (!run->tauntBy.IsEmpty())
                {
                    Unit* taunter = ObjectAccessor::GetUnit(*owner, run->tauntBy);
                    if (now >= run->tauntUntilMs || !taunter || !taunter->IsAlive())
                    {
                        run->tauntBy.Clear();
                        run->chaser.Start(owner, marked, ChaseSpec(false));
                    }
                    else
                        target = taunter;
                }
                ApplyRunPct(owner, CourtRunPct(step.inCycleMs));
                run->chaser.Update(owner, diff);
                if (!Controlled(owner) && now >= run->nextSwingMs && owner->IsWithinMeleeRange(target))
                {
                    float const pct = run->hardMode ? Tune::kCourtBlowPct : Tune::kBlowPct(run->heroic);
                    Strike(owner, target, pct);
                    ++run->blows;
                    run->nextSwingMs = now + CourtSwingMs(step.inCycleMs);
                }
            }
        }

        owner->m_Events.AddEventAtOffset([owner, run]()
        {
            CourtTick(owner, run);
        }, Ms(Tune::kCourtTickMs));
    }

    uint32 FengusCourtChase(HenchmanMoveArgs const& args)
    {
        Creature* owner = args.owner;
        if (!owner || !owner->IsInWorld() || !owner->IsAlive() || !owner->GetMap())
            return 0;
        if (std::shared_ptr<CourtRun> old = FindCourtRun(owner))
            FinishCourtRun(owner, old, "replaced");

        auto run = std::make_shared<CourtRun>();
        run->owner = owner->GetGUID();
        run->anchor = args.anchor;
        run->targets = args.targets;
        run->track = args.track;
        run->hardMode = args.hardMode;
        run->heroic = IsHeroicMap(owner);
        run->startMs = NowMs();
        run->lastTickMs = run->startMs;

        AddCourtControls(owner);
        ObjectGuid const ownerGuid = owner->GetGUID();
        std::weak_ptr<CourtRun> weak = run;
        run->shrug.Arm(owner, DireMaulRework::ShrugItOff(owner->GetEntry(),
            [ownerGuid, weak](Unit* caster, DungeonKit::ControlVerdict const& verdict)
            {
                std::shared_ptr<CourtRun> live = weak.lock();
                if (!live || live->done || !caster)
                    return;
                Creature* o = ObjectAccessor::GetCreature(*caster, ownerGuid);
                if (!o)
                    return;
                if (verdict.tauntMs && !live->chased.IsEmpty())
                {
                    live->tauntBy = caster->GetGUID();
                    live->tauntUntilMs = NowMs() + verdict.tauntMs;
                    live->chaser.Start(o, caster, ChaseSpec(false));
                }
                if (verdict.AnyShrugged())
                {
                    o->CastSpell(o, SPELL_SHRUG_LOOK, true);
                    uint64 const now = NowMs();
                    if (o->GetEntry() == NPC_FENGUS && now >= live->lastShrugYellMs + Tune::kShrugYellGapMs)
                    {
                        live->lastShrugYellMs = now;
                        o->AI()->Talk(YELL_SHRUG);
                    }
                }
            }, kCourtKey, owner->GetGUID().GetRawValue(), kCourtControlKinds));
        StoreCourtRun(owner, run);

        CourtLog(owner, "court-chase-start", Acore::StringFormat("chases={} targets={} beat={} hardmode={} ms={}",
            run->chases, args.targets.size(), args.beat, args.hardMode ? 1 : 0, CourtTotalMs(run->chases)));
        CourtTick(owner, run);
        return CourtTotalMs(run->chases);
    }

    uint32 FengusCourtWhirlwind(HenchmanMoveArgs const& args)
    {
        Creature* owner = args.owner;
        if (!owner || !owner->IsInWorld() || !owner->IsAlive())
            return 0;
        CourtWhirl(owner, args.hardMode, args.track);
        return Tune::kCourtWhirlWarnMs;
    }
}

void FengusCourtSpellHit(Creature* owner, Unit* caster, SpellInfo const* spell)
{
    if (!owner)
        return;
    if (std::shared_ptr<CourtRun> run = FindCourtRun(owner))
        if (!run->done)
            run->shrug.OnSpellHit(owner, caster, spell);
}

void FengusCourtCancel(Creature* owner)
{
    if (!owner)
        return;
    if (std::shared_ptr<CourtRun> run = FindCourtRun(owner))
        FinishCourtRun(owner, run, "canceled");
}

void RegisterFengusCourtMoves()
{
    DireMaulHenchmen::RegisterHenchmanMove(DireMaulHenchmen::MOVE_FENGUS_CHASE, FengusCourtChase);
    DireMaulHenchmen::RegisterHenchmanMove(DireMaulHenchmen::MOVE_FENGUS_WHIRLWIND, FengusCourtWhirlwind);
}

// ---------------------------------------------------------------------------------------------------------------------
// Guard Fengus (14321): the fight (GF1-GF8) and, once yielded, his stock gossip buff and Da Court's control count.
struct boss_guard_fengus_rework : public BossAI
{
    enum class Phase : uint8
    {
        Idle,       // nobody to mark: he melees his victim and retries every second
        Mark,       // the 2 s mark
        Chase,
        ChargeBar,  // the 2 s Shield Charge bar
        Charging,   // down the lane
        Winded,
    };

    explicit boss_guard_fengus_rework(Creature* creature)
        : BossAI(creature, BOSS_FENGUS), _arena(CourtyardArena(), LeashOptions(kKey)),
          _blowsOnPlayers(std::make_shared<uint32>(0))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------

    void Reset() override
    {
        if (IsYielded(me))
            return;     // KT-DM: a yielded henchman's AI changes nothing (his Da Court run ends with FengusCourtCancel)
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
        _ferocity = FerocityCount(_heroic);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_FENGUS;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _shrug.Arm(me, DireMaulRework::ShrugItOff(NPC_FENGUS, [guid = me->GetGUID()](Unit* caster,
            DungeonKit::ControlVerdict const& verdict)
        {
            Creature* boss = caster ? ObjectAccessor::GetCreature(*caster, guid) : nullptr;
            if (auto* ai = boss && boss->IsAIEnabled ? dynamic_cast<boss_guard_fengus_rework*>(boss->AI()) : nullptr)
                ai->OnControl(caster, verdict);
        }, kKey));
        _arena.Engage(me);
        me->SetCombatMovement(false);   // the chase moves him (DungeonKit::Chaser); never threat
        Talk(YELL_AGGRO);
        OnBossPull(me, kKey);
        StartMark();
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
        Log("death", Acore::StringFormat("chases={} winded={} charges={} shrugs={} blood={} favor-lost={} killer={}",
            _chases, _winded, _charges, _shrugs, _bloodHeals, _favorLost ? 1 : 0, killer ? killer->GetName() : "none"));
        FengusCourtCancel(me);
        Cleanup();
        BossAI::JustDied(killer);
    }

    // GF7: the hit that crosses 10% with two Winded is clamped to the line; the yield runs next tick (KT-DM: never
    // from DamageTaken). With fewer Winded the favor is lost for the pull and he fights to his death.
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
        if (_yieldNow)
        {
            damage = ClampToYieldLine(me->GetHealth(), me->GetMaxHealth(), damage);
            return;
        }
        float const before = me->GetHealthPct();
        float const after = me->GetHealth() > damage
            ? float(me->GetHealth() - damage) * 100.f / float(me->GetMaxHealth()) : 0.f;
        switch (YieldOnHit(before, after, _winded, _favorLost))
        {
            case YieldCall::Yield:
                damage = ClampToYieldLine(me->GetHealth(), me->GetMaxHealth(), damage);
                _yieldNow = true;
                break;
            case YieldCall::Lose:
                _favorLost = true;
                Log("yield-lost", Acore::StringFormat("winded={} need={}", _winded, Tune::kYieldWinded));
                break;
            case YieldCall::None:
                break;
        }
    }

    void SpellHit(Unit* caster, SpellInfo const* spell) override
    {
        BossAI::SpellHit(caster, spell);
        if (IsYielded(me))
        {
            FengusCourtSpellHit(me, caster, spell);    // Da Court: the yielded Fengus is D15H's owner
            return;
        }
        if (me->IsEngaged())
            _shrug.OnSpellHit(me, caster, spell);
    }

    // A blow that landed (SpellHitTarget fires on a hit only: no dodge, parry or miss): it spoils Winded; heroic Blood
    // in the Air (queued: the heal and the stacks run in UpdateAI).
    void SpellHitTarget(Unit* target, SpellInfo const* spell) override
    {
        BossAI::SpellHitTarget(target, spell);
        if (!spell || spell->Id != SPELL_STRIKE || !target || !target->ToPlayer() || IsYielded(me))
            return;
        ++*_blowsOnPlayers;
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (spell && spell->Id == SPELL_CHARGE_CAST && _phase == Phase::ChargeBar)
            LaunchCharge();
    }

    // A lost Charge bar (a stun, a kick): the lane goes, the chase goes on, the next try in 1 s (rule 15).
    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (spell && spell->Id == SPELL_CHARGE_CAST && _phase == Phase::ChargeBar)
        {
            if (_lane)
                Mechanic::Cancel(me, _lane);
            _lane = MechanicHandle();
            _lastChargeAt = _clockMs + Tune::kRetryMs >= Tune::kChargeEveryMs
                ? _clockMs + Tune::kRetryMs - Tune::kChargeEveryMs : 0;
            Log("charge-lost", "the bar ended early");
            ResumeChase();
        }
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        BossAI::MovementInform(type, id);
        if (type == POINT_MOTION_TYPE && id == kChargePointId && _phase == Phase::Charging)
            ResumeChase();
    }

    // His stock gossip, once yielded: option 0 gives Fengus' Ferocity 22817 (the stock SmartAI row 7; the menu's
    // conditions stay stock).
    void sGossipSelect(Player* player, uint32 menuId, uint32 gossipListId) override
    {
        if (!player || !IsYielded(me) || menuId != kGossipMenu || gossipListId != kGossipOptionBuff)
            return;
        me->CastSpell(player, SPELL_STOCK_FEROCITY_BUFF, true);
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
            return;     // off his courtyard, or nobody in it for 10 s: evading

        HandleBlows();
        switch (_phase)
        {
            case Phase::Idle:
                if (_clockMs >= _phaseAt)
                    StartMark();
                if (_phase == Phase::Idle && !me->HasUnitState(UNIT_STATE_CASTING))
                    DoMeleeAttackIfReady();
                break;
            case Phase::Mark:
                if (_clockMs >= _phaseAt)
                    BeginChase();
                break;
            case Phase::Chase:
                UpdateChase(diff);
                break;
            case Phase::ChargeBar:
            case Phase::Charging:
                if (_clockMs >= _chaseStart + Tune::kChaseMs)
                    EndChase(ChaseEnd::TimedOut);
                else if (_phase == Phase::Charging && _clockMs >= _phaseAt)
                    ResumeChase();     // a charge that never reported its end (blocked): back to the chase
                break;
            case Phase::Winded:
                if (_clockMs >= _phaseAt)
                {
                    me->RemoveAurasDueToSpell(SPELL_WINDED);
                    StartMark();
                }
                break;
        }
        if (_clockMs >= _auraSyncAt)
        {
            _auraSyncAt = _clockMs + kAuraSyncMs;
            SyncFerocityAura();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GF1 The Chase, GF2 Ferocity, GF5 Winded, GF8
    // ----------------------------------------------------------------------------------------------------------------

    bool StartMark()
    {
        std::vector<Player*> players;
        std::vector<MarkCandidate> candidates;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Player* player = ref->GetVictim() ? ref->GetVictim()->ToPlayer() : nullptr;
            if (!CountsAsPlayer(player))
                continue;
            players.push_back(player);
            candidates.push_back({ player->GetGUID().GetRawValue(),
                InRoomBand(DungeonKit::PlaneOf(player), player->GetPositionZ()), player->HasAura(SPELL_MARK) });
        }
        std::optional<std::size_t> const pick = PickMark(candidates, _lastMarked, RandomIndex);
        if (!pick)
        {
            if (_phase != Phase::Idle)
                Log("mark-none", Acore::StringFormat("players={}", players.size()));
            _phase = Phase::Idle;
            _phaseAt = _clockMs + Tune::kNoMarkRetryMs;
            me->SetCombatMovement(true);
            if (Unit* victim = me->GetVictim())
                if (me->GetMotionMaster()->GetCurrentMovementGeneratorType() != CHASE_MOTION_TYPE)
                    me->GetMotionMaster()->MoveChase(victim);
            return false;
        }
        Player* player = players[*pick];
        me->SetCombatMovement(false);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetFacingToObject(player);

        _marked = player->GetGUID();
        _lastMarked = _marked.GetRawValue();
        if (Aura* mark = me->AddAura(SPELL_MARK, player))
        {
            int32 const ms = int32(Tune::kMarkWaitMs + Tune::kChaseMs);
            mark->SetMaxDuration(ms);
            mark->SetDuration(ms);
        }
        _ferocity.NewChase();
        _shrug.NewChase(me);
        if (_flee)
            Mechanic::Cancel(me, _flee);
        _flee = RegisterFlee(me, player, Tune::kMarkWaitMs, Tune::kChaseMs, !_heroic, kTagChase);
        Talk(YELL_CHASE, player);
        _phase = Phase::Mark;
        _phaseAt = _clockMs + Tune::kMarkWaitMs;
        ++_marks;
        Log("mark", Acore::StringFormat("n={} player={} kept={} heroic={} tag={}", _marks, player->GetName(),
            _ferocity.Stacks(), _heroic ? 1 : 0, kTagChase));
        SyncFerocityAura();
        return true;
    }

    void BeginChase()
    {
        Player* marked = MarkedPlayer();
        if (!marked)
        {
            EndChase(ChaseEnd::TargetLost);
            return;
        }
        _chaseStart = _clockMs;
        *_blowsOnPlayers = 0;
        _swings = 0;
        _nextSwingAt = 0;
        _tauntBy.Clear();
        _phase = Phase::Chase;
        ++_chases;
        _chaser.Start(me, marked, ChaseSpec(true));
        Log("chase", Acore::StringFormat("n={} player={} stacks={}", _chases, marked->GetName(), _ferocity.Stacks()));
    }

    void UpdateChase(uint32 diff)
    {
        Player* marked = MarkedPlayer();
        if (!marked)
        {
            Player* body = _marked.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _marked);
            EndChase(body && body->IsInWorld() && !body->IsAlive() ? ChaseEnd::TargetDied : ChaseEnd::TargetLost);
            return;
        }
        if (_clockMs >= _chaseStart + Tune::kChaseMs)
        {
            EndChase(ChaseEnd::TimedOut);
            return;
        }
        uint32 const elapsed = uint32(_clockMs - _chaseStart);
        _ferocity.SetElapsed(elapsed);
        if (_ferocity.CeilingHit() && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("ferocity-ceiling", Acore::StringFormat("stacks={}", _ferocity.Stacks()));
        }

        Unit* target = marked;
        if (!_tauntBy.IsEmpty())
        {
            Unit* taunter = ObjectAccessor::GetUnit(*me, _tauntBy);
            if (_clockMs >= _tauntUntil || !taunter || !taunter->IsAlive())
            {
                _tauntBy.Clear();
                _chaser.Start(me, marked, ChaseSpec(true));
            }
            else
                target = taunter;
        }

        // GF4: the chased player far away (never while a taunt turns him).
        if (_tauntBy.IsEmpty() && !Controlled(me)
            && ChargeDue(me->GetExactDist2d(marked), _clockMs, _lastChargeAt) && StartCharge(marked))
            return;

        ApplyRunPct(me, RunPct(_ferocity.Stacks()));
        _chaser.Update(me, diff);
        if (!Controlled(me) && _clockMs >= _nextSwingAt && me->IsWithinMeleeRange(target))
        {
            Strike(me, target, Tune::kBlowPct(_heroic));
            ++_swings;
            _nextSwingAt = _clockMs + SwingMs(_ferocity.Stacks());
        }
    }

    void EndChase(ChaseEnd why)
    {
        uint32 const blows = *_blowsOnPlayers;
        Player* marked = _marked.IsEmpty() ? nullptr : ObjectAccessor::GetPlayer(*me, _marked);
        if (marked)
            marked->RemoveAurasDueToSpell(SPELL_MARK, me->GetGUID());
        if (_chaser.Active())
            _chaser.Stop(me);
        if (_lane)
            Mechanic::Cancel(me, _lane);
        _lane = MechanicHandle();
        if (_flee)
            Mechanic::Cancel(me, _flee);
        _flee = MechanicHandle();
        _tauntBy.Clear();
        _marked.Clear();
        me->UpdateSpeed(MOVE_RUN, true);
        static char const* const kWhy[] = { "timed-out", "target-died", "target-lost" };
        Log("chase-end", Acore::StringFormat("n={} why={} blows={} swings={} stacks={}", _chases,
            kWhy[uint8(why)], blows, _swings, _ferocity.Stacks()));
        if (WindedAfter(why, blows))
        {
            StartWinded();
            return;
        }
        StartMark();
    }

    void StartWinded()
    {
        ++_winded;
        _phase = Phase::Winded;
        _phaseAt = _clockMs + Tune::kWindedMs;
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        if (Aura* aura = me->AddAura(SPELL_WINDED, me))
        {
            aura->SetMaxDuration(int32(Tune::kWindedMs));
            aura->SetDuration(int32(Tune::kWindedMs));
        }
        Talk(EMOTE_WINDED);
        Log("winded", Acore::StringFormat("n={} need={} favor-lost={}", _winded, Tune::kYieldWinded,
            _favorLost ? 1 : 0));
    }

    // GF3 (the counter's onUse): the taunt's turn and the "Dat not work twice!" yell.
    void OnControl(Unit* caster, DungeonKit::ControlVerdict const& verdict)
    {
        if (verdict.tauntMs && _phase == Phase::Chase && caster && caster->IsAlive())
        {
            _tauntBy = caster->GetGUID();
            _tauntUntil = _clockMs + verdict.tauntMs;
            _chaser.Start(me, caster, ChaseSpec(true));
        }
        if (verdict.AnyShrugged())
        {
            ++_shrugs;
            me->CastSpell(me, SPELL_SHRUG_LOOK, true);
            if (_clockMs >= _shrugYellAt)
            {
                _shrugYellAt = _clockMs + Tune::kShrugYellGapMs;
                Talk(YELL_SHRUG);
            }
        }
        Log("control", Acore::StringFormat("caster={} kinds={} shrugged={} taunt={}ms push={}%",
            caster ? caster->GetName() : "none", uint32(verdict.kinds), uint32(verdict.shrugged), verdict.tauntMs,
            uint32(verdict.knockbackPct)));
    }

    // GF6 heroic Blood in the Air (and the Ferocity it adds): every blow counted since the last tick.
    void HandleBlows()
    {
        uint32 const landed = *_blowsOnPlayers;
        if (landed <= _blowsSeen)
        {
            _blowsSeen = landed;
            return;
        }
        uint32 const fresh = landed - _blowsSeen;
        _blowsSeen = landed;
        if (!_heroic)
            return;
        for (uint32 k = 0; k < fresh; ++k)
        {
            _ferocity.OnBlow();
            int32 const heal = int32(std::max<uint32>(1, uint32(float(me->GetMaxHealth()) * Tune::kBloodHealPct
                / 100.f)));
            me->CastCustomSpell(me, SPELL_BLOOD_HEAL, &heal, nullptr, nullptr, true);
            ++_bloodHeals;
        }
        if (_clockMs >= _bloodYellAt)
        {
            _bloodYellAt = _clockMs + Tune::kBloodYellGapMs;
            Talk(YELL_BLOOD);
        }
        Log("blood", Acore::StringFormat("blows={} stacks={}", fresh, _ferocity.Stacks()));
        SyncFerocityAura();
    }

    void SyncFerocityAura()
    {
        uint32 const stacks = _ferocity.Stacks();
        if (!stacks || _phase == Phase::Idle)
        {
            me->RemoveAurasDueToSpell(SPELL_FEROCITY);
            return;
        }
        Aura* aura = me->GetAura(SPELL_FEROCITY);
        if (!aura)
            aura = me->AddAura(SPELL_FEROCITY, me);
        if (aura && aura->GetStackAmount() != std::min<uint32>(stacks, 255))
            aura->SetStackAmount(uint8(std::min<uint32>(stacks, 255)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GF4 Shield Charge
    // ----------------------------------------------------------------------------------------------------------------

    bool StartCharge(Player* marked)
    {
        Vec2 const from = DungeonKit::PlaneOf(me);
        std::optional<Vec2> const end = ChargeEnd(from, DungeonKit::PlaneOf(marked));
        if (!end)
        {
            // Rule 15: no clear lane now; the next try in 1 s.
            _lastChargeAt = _clockMs + Tune::kRetryMs >= Tune::kChargeEveryMs
                ? _clockMs + Tune::kRetryMs - Tune::kChargeEveryMs : 0;
            return false;
        }
        float const length = DungeonKit::Distance(from, *end);
        float const facing = DungeonKit::BearingTo(from, *end);
        if (_chaser.Active())
            _chaser.Stop(me);
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetFacingTo(facing);
        if (me->CastSpell(me, SPELL_CHARGE_CAST, false) != SPELL_CAST_OK)
        {
            _lastChargeAt = _clockMs + Tune::kRetryMs >= Tune::kChargeEveryMs
                ? _clockMs + Tune::kRetryMs - Tune::kChargeEveryMs : 0;
            ResumeChase();
            return false;
        }
        float const pct = Tune::kChargePct(_heroic);
        Position const start(from.x, from.y, me->GetPositionZ(), facing);
        MechanicRef ref = Mechanic::Line(me, BossMechanics::Anchor(start), facing, length, Tune::kChargeWidthYd,
            Ms(Tune::kChargeWarnMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NORMAL).Spell(SPELL_CHARGE_HIT).Tag(kTagShieldCharge);
        _lane = ref.Handle();
        _laneEnd = Position(end->x, end->y, FloorZ(*end), facing);
        _lastChargeAt = _clockMs;
        _phase = Phase::ChargeBar;
        ++_charges;
        Log("charge", Acore::StringFormat("n={} player={} length={:.1f} clipped={} pct={:.0f} tag={}", _charges,
            marked->GetName(), length, length + 0.5f < me->GetExactDist2d(marked) ? 1 : 0, pct, kTagShieldCharge));
        return true;
    }

    void LaunchCharge()
    {
        _lane = MechanicHandle();       // it resolves on its own at the warning's end
        _phase = Phase::Charging;
        float const travel = me->GetExactDist2d(_laneEnd.GetPositionX(), _laneEnd.GetPositionY());
        _phaseAt = _clockMs + uint64(travel / Tune::kChargeSpeed * 1000.f) + 1000;
        me->CastSpell(me, SPELL_CHARGE_LOOK, true);
        me->GetMotionMaster()->MoveCharge(_laneEnd.GetPositionX(), _laneEnd.GetPositionY(), _laneEnd.GetPositionZ(),
            Tune::kChargeSpeed, kChargePointId, nullptr, false, _laneEnd.GetOrientation());
    }

    void ResumeChase()
    {
        if (_phase != Phase::ChargeBar && _phase != Phase::Charging && _phase != Phase::Chase)
            return;
        _phase = Phase::Chase;
        if (Player* marked = MarkedPlayer())
            _chaser.Start(me, marked, ChaseSpec(true));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GF7 The yield (KT-DM's Yield only)
    // ----------------------------------------------------------------------------------------------------------------

    bool TryYield()
    {
        _yieldNow = false;
        if (_chaser.Active())
            _chaser.Stop(me);
        YieldSpec spec;
        spec.why = "run-him-ragged";
        spec.clearPlayerAuras = { SPELL_MARK };
        spec.summons = &summons;
        YieldResult const result = Yield(me, BOSS_FENGUS, spec);
        if (result != YieldResult::Yielded)
        {
            _favorLost = true;
            Log("yield-refused", Acore::StringFormat("result={} winded={}", uint32(result), _winded));
            ResumeChase();
            return false;
        }
        Talk(YELL_YIELD);
        Log("yield", Acore::StringFormat("winded={} chases={} charges={} shrugs={}", _winded, _chases, _charges,
            _shrugs));
        Cleanup();
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bots
    // ----------------------------------------------------------------------------------------------------------------

    // No interrupt, dispel or kill-order list (Build spec "Boss data"); the control rotation by kind (GF3: every kind
    // full while fresh, the mark's bearer never casts and he is due only within 8 yd of the mark; the push by
    // script); the stock casts held for the fresh kinds only.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(NPC_FENGUS, 1, BossMechanics::Who::Dps);
        d.controls.push_back(BossMechanics::ControlEntry::Kinds(NPC_FENGUS, BossMechanics::kAllControlBits)
            .Protect(SPELL_MARK, Tune::kControlProtectYd).KnockbackByScript());
        d.holds.push_back(BossMechanics::HoldEntry::Controls(NPC_FENGUS, 0, BossMechanics::kAllControlBits)
            .FreshOnly());
        Mechanic::Describe(me, std::move(d));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest diremaul fengus` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Mark,
        Charge,
        Winded,
        Yield,
        Whirl,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (mechanic == TestMechanic::Whirl)
        {
            HenchmanMoveArgs args;
            args.owner = me;
            args.anchor = me->GetPosition();
            args.hardMode = true;
            if (!FengusCourtWhirlwind(args))
                return "No Whirlwind (he must be alive).";
            return {};
        }
        if (IsYielded(me))
            return "Fengus has yielded.";
        if (!me->IsEngaged())
            return "Fengus must be in combat (the mark reads his threat list).";
        switch (mechanic)
        {
            case TestMechanic::Mark:
                me->RemoveAurasDueToSpell(SPELL_WINDED);
                EndChase(ChaseEnd::TargetLost);
                if (_phase != Phase::Mark)
                    return "Nobody to mark (no player on his floor).";
                break;
            case TestMechanic::Charge:
            {
                if (_phase != Phase::Chase)
                    return "He is not chasing (wait for the chase).";
                Player* marked = MarkedPlayer();
                if (!marked || !StartCharge(marked))
                    return "No Charge (no clear lane of 8 yd to the chased player, or the bar was refused).";
                break;
            }
            case TestMechanic::Winded:
                if (_phase == Phase::Winded)
                    return "He is Winded already.";
                if (_chaser.Active())
                    _chaser.Stop(me);
                if (Player* marked = MarkedPlayer())
                    marked->RemoveAurasDueToSpell(SPELL_MARK, me->GetGUID());
                if (_flee)
                    Mechanic::Cancel(me, _flee);
                _flee = MechanicHandle();
                _marked.Clear();
                StartWinded();
                break;
            case TestMechanic::Yield:
                _winded = std::max(_winded, Tune::kYieldWinded);
                _favorLost = false;
                _yieldNow = true;
                break;
            case TestMechanic::Whirl:
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        static char const* const kPhase[] = { "idle", "mark", "chase", "charge-bar", "charging", "winded" };
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} phase={} marked={} stacks={} raw={} run={:.0f}% "
            "swing={}ms chases={} blows={} winded={}/{} favor-lost={} charges={} shrugs={} blood={} yielded={}",
            _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(), kPhase[uint8(_phase)], _marked.IsEmpty() ? 0 : 1,
            _ferocity.Stacks(), _ferocity.Raw(), RunPct(_ferocity.Stacks()), SwingMs(_ferocity.Stacks()), _chases,
            *_blowsOnPlayers, _winded, Tune::kYieldWinded, _favorLost ? 1 : 0, _charges, _shrugs, _bloodHeals,
            IsYielded(me) ? 1 : 0);
    }

private:
    Player* MarkedPlayer() const
    {
        if (_marked.IsEmpty())
            return nullptr;
        Player* player = ObjectAccessor::GetPlayer(*me, _marked);
        if (!CountsAsPlayer(player) || player->GetMap() != me->GetMap()
            || !InRoomBand(DungeonKit::PlaneOf(player), player->GetPositionZ()))
            return nullptr;
        return player;
    }

    // The vmap floor under (x, y) inside his courtyard's z band (rule 51), else the DB floor.
    float FloorZ(Vec2 p) const
    {
        float const z = me->GetMap()->GetHeight(me->GetPhaseMask(), p.x, p.y, me->GetPositionZ() + 3.f, true, 6.f);
        return z >= kRoomZMin && z <= kRoomZMax ? z : me->GetPositionZ();
    }

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

    // RB-1: every aura, shape, latch and clock of a pull, in one place (reset, evade, death, the yield, a new pull).
    void Cleanup()
    {
        if (_chaser.Active())
            _chaser.Stop(me);
        _shrug.Disarm();
        if (_lane)
            Mechanic::Cancel(me, _lane);
        _lane = MechanicHandle();
        if (_flee)
            Mechanic::Cancel(me, _flee);
        _flee = MechanicHandle();
        // A yielded Fengus may own a Da Court mark (FengusCourtCancel ends that run): only the fight's are cleared.
        if (instance && !IsYielded(me))
            instance->DoRemoveAurasDueToSpellOnPlayers(SPELL_MARK);
        me->RemoveAurasDueToSpell(SPELL_FEROCITY);
        me->RemoveAurasDueToSpell(SPELL_WINDED);
        me->RemoveAurasDueToSpell(SPELL_SHRUG_LOOK);
        me->RemoveAurasDueToSpell(SPELL_CHARGE_LOOK);
        if (me->HasUnitState(UNIT_STATE_CASTING))
            me->InterruptNonMeleeSpells(false);
        if (me->IsAlive())
            me->UpdateSpeed(MOVE_RUN, true);
        me->SetCombatMovement(true);
        _ferocity = FerocityCount(_heroic);
        _phase = Phase::Idle;
        _phaseAt = 0;
        _clockMs = 0;
        _chaseStart = 0;
        _nextSwingAt = 0;
        _lastChargeAt.reset();
        _marked.Clear();
        _lastMarked = 0;
        _tauntBy.Clear();
        _tauntUntil = 0;
        *_blowsOnPlayers = 0;
        _blowsSeen = 0;
        _swings = 0;
        _winded = 0;
        _favorLost = false;
        _yieldNow = false;
        _shrugYellAt = 0;
        _bloodYellAt = 0;
        _auraSyncAt = 0;
        _marks = 0;
        _chases = 0;
        _charges = 0;
        _shrugs = 0;
        _bloodHeals = 0;
        _ceilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Chaser _chaser;
    DungeonKit::ControlCounter _shrug;
    FerocityCount _ferocity;
    std::shared_ptr<uint32> _blowsOnPlayers;    // blows landed on players this chase (SpellHitTarget)
    MechanicHandle _flee;
    MechanicHandle _lane;
    Position _laneEnd;
    Phase _phase = Phase::Idle;
    uint64 _phaseAt = 0;
    uint64 _clockMs = 0;                    // ms since the pull: every timer of the fight
    uint64 _chaseStart = 0;
    uint64 _nextSwingAt = 0;
    std::optional<uint64> _lastChargeAt;
    ObjectGuid _marked;
    uint64 _lastMarked = 0;
    ObjectGuid _tauntBy;
    uint64 _tauntUntil = 0;
    uint32 _blowsSeen = 0;
    uint32 _swings = 0;
    uint32 _winded = 0;
    bool _favorLost = false;
    bool _yieldNow = false;
    bool _heroic = false;
    bool _ceilingLogged = false;
    uint64 _shrugYellAt = 0;
    uint64 _bloodYellAt = 0;
    uint64 _auraSyncAt = 0;
    uint32 _marks = 0;
    uint32 _chases = 0;
    uint32 _charges = 0;
    uint32 _shrugs = 0;
    uint32 _bloodHeals = 0;
};

namespace
{
    boss_guard_fengus_rework* FindFengusAI(ChatHandler* handler)
    {
        Creature* boss = DireMaulTest::FindBoss(handler, NPC_FENGUS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_guard_fengus_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Fengus is not running boss_guard_fengus_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_guard_fengus_rework::TestMechanic mechanic, char const* what)
    {
        boss_guard_fengus_rework* ai = FindFengusAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Fengus: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return DireMaulTest::ShowBossInfo(handler, NPC_FENGUS, BOSS_FENGUS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_guard_fengus_rework* ai = FindFengusAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Fengus: {}", ai->TestState());
        return true;
    }

    bool HandleMark(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_fengus_rework::TestMechanic::Mark,
            "a new mark (GF1: the chase ends as lost, never Winded; 2 s mark, then 30 s)");
    }

    bool HandleCharge(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_fengus_rework::TestMechanic::Charge,
            "Shield Charge (GF4: 2 s bar, 4 yd lane to the chased player's spot, clipped at pillars)");
    }

    bool HandleWinded(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_fengus_rework::TestMechanic::Winded,
            "Winded (GF5: 5 s stunned, 50% more damage taken; counts toward the yield)");
    }

    bool HandleYield(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_fengus_rework::TestMechanic::Yield,
            "the yield (GF7: KT-DM's Yield next tick; commits the favor, credit and chest)");
    }

    bool HandleWhirl(ChatHandler* handler)
    {
        return Fire(handler, boss_guard_fengus_rework::TestMechanic::Whirl,
            "Da Court's Whirlwind (HM7: 8 yd round him, 1 s, 90%)");
    }

    ChatCommandTable const& FengusTestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "mark",   HandleMark,   SEC_GAMEMASTER, Console::No },
            { "charge", HandleCharge, SEC_GAMEMASTER, Console::No },
            { "winded", HandleWinded, SEC_GAMEMASTER, Console::No },
            { "yield",  HandleYield,  SEC_GAMEMASTER, Console::No },
            { "whirl",  HandleWhirl,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_guard_fengus_rework()
{
    RegisterDungeonReworkCreatureAI(boss_guard_fengus_rework, DireMaulRework::kInstanceScriptName);
    DireMaulTest::RegisterBoss("fengus", FengusTestCommands());
    RegisterFengusCourtMoves();
}

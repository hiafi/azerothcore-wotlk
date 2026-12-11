/*
 * mod-dungeon-bosses, Razorfen Kraul D9: The Tainted Blood (301898), the new mini boss of the lower caves (S0 declares
 * 301898; D9 owns its numbers, its spawn guid (in the rev) and the vial drop contract). Build spec
 * docs/dungeons/razorfen-kraul-rework.md (S:1173-1217); pure rules and numbers TaintedBloodLogic.h; data
 * apps/dbc-tools source/npcs/razorfen_kraul/the_tainted_blood.py; spawn, hides and texts in the D9 rev
 * (rev_the_tainted_blood_razorfen_kraul.sql). Slot 8 (no encounter row, section 7 #6).
 *
 *   TB1  Curse of Blood  a 2 s bar on the tank at 5 s, then every 20 s (DungeonKit::BarLatch, rule 86): more Physical
 *                        damage taken for 2 min, a Curse; the descriptor lists it for the dispellers (a reward)
 *   TB2  Clots           at 75, 50 and 25% he sheds a Clot (heroic two) 15 yd away on a bearing with floor the whole
 *                        way to him (section 7 #23 A), clear of every puddle (RazorfenKraulKit::CleanSpot, rule 89)
 *                        and in sight of him; the Clot (npc_rfk_clot, a RazorfenKraulKit::Walker) crawls back in 10 s
 *                        and, if it arrives, heals him 10% of his health; kill order: the Clots first
 *   TB3  Tainted puddle  heroic: where a Clot dies a 4 yd puddle stays for the fight (DungeonKit::PuddleField, rule
 *                        85), 20% of the reference row a second to anyone inside (spell_dungeon_refflat_damage)
 *
 * Every summon (Clots, puddle stalkers) is in a RazorfenKraulKit::SummonSet (rule 87) and in the boss's summon list;
 * BossAI::JustSummoned is not used (it would pull a Clot into combat). The vial and its loot row belong to D8H and L:
 * the contract is in the report. Mirrored stock code (AGENTS.md credit rule): none; Curse of Blood copies stock 8282's
 * look and kind, the Clot crawl follows the Ragefire Chasm globule.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "PassiveAI.h"
#include "Player.h"
#include "Random.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TaintedBloodLogic.h"
#include "TemporarySummon.h"
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulTaintedBlood;

namespace
{
    char constexpr kKey[] = "tainted";

    Milliseconds Ms(uint32 ms) { return Milliseconds(ms); }

    DungeonKit::BarSpec const kCurseBar{
        .spell = SPELL_CURSE_OF_BLOOD, .tag = TAG_CURSE, .name = "curse-of-blood", .kickable = false,
        .retryMs = Tune::kCurseRetryMs };

    // One bearing a Clot may be shed on: its step, and where the Clot stands (on the floor, 15 yd out).
    struct ShedSpot
    {
        uint32 step = 0;
        Position at;
    };
}

struct boss_the_tainted_blood_rework : public BossAI
{
    explicit boss_the_tainted_blood_rework(Creature* creature)
        : BossAI(creature, BOSS_TAINTED_BLOOD), _arena(TaintedBloodArena(), LeashOptions(kKey)),
          _bars(kLogDungeon, kKey), _field(Ms(Tune::kPuddleTickMs)), _clean(BOSS_TAINTED_BLOOD)
    {
    }

    void Reset() override
    {
        _Reset();
        _arena.Reset();
        Cleanup("reset", false);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded
        Cleanup("pull", false);     // a `.dbtest` mechanic out of combat may have left something behind
        _engaged = true;
        _nextCurseMs = Tune::kCurseFirstMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_TAINTED_BLOOD;
        Mechanic::BeginEncounter(me, options);
        Describe();
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("heroic={} who={} curse_first={}", Heroic() ? 1 : 0,
            who ? who->GetName() : "-", _nextCurseMs));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _arena.Reset();
        Cleanup("evade", false);
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Log("death", Acore::StringFormat("sheds={} absorbed={} killed={} puddles={} killer={}", _sheds, _absorbed,
            _clotsKilled, _field.Count(), killer ? killer->GetName() : "none"));
        _arena.Reset();
        Cleanup("death", true);
        BossAI::JustDied(killer);   // slot 8 DONE and saved; the summons despawn
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        _clockMs += diff;

        if (std::optional<DungeonKit::BarResult> const ended = _bars.Check(me))
            OnBarEnded(*ended);
        _field.Update(me, diff, [this](Player* player, uint32 /*msInside*/) { OnPuddleTick(player); });
        UpdateSheds(diff);

        if (!_bars.Busy(me))
            UpdateCurse();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (std::optional<DungeonKit::BarResult> const ended = _bars.OnSpellCast(me, spell))
            OnBarEnded(*ended);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (std::optional<DungeonKit::BarResult> const ended = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*ended);
    }

    // Rule 87: a Clot or a stalker joins the boss's lists and nothing else (BossAI's would put it in combat).
    void JustSummoned(Creature* summon) override
    {
        if (!summon)
            return;
        summons.Summon(summon);
        if (summon->GetEntry() == NPC_CLOT)
        {
            _clots.Add(summon);
            Mechanic::TrackUnit(me, summon);
        }
        else if (summon->GetEntry() == NPC_TAINTED_PUDDLE_STALKER)
            _stalkers.Add(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon)
        {
            _clots.Remove(summon->GetGUID());
            _stalkers.Remove(summon->GetGUID());
        }
        BossAI::SummonedCreatureDespawn(summon);
    }

    // TB3: a Clot that died (it never arrived) leaves its puddle on heroic, wherever it fell.
    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        BossAI::SummonedCreatureDies(summon, killer);
        if (!summon || summon->GetEntry() != NPC_CLOT)
            return;
        _clots.Remove(summon->GetGUID());
        ++_clotsKilled;
        summon->DespawnOrUnsummon(Ms(Tune::kClotCorpseMs));
        Log("clot-died", Acore::StringFormat("at=({:.1f}, {:.1f}) killed={} alive={} killer={}",
            summon->GetPositionX(), summon->GetPositionY(), _clotsKilled, _clots.CountAlive(me),
            killer ? killer->GetName() : "-"));
        if (Heroic())
            AddPuddle(summon->GetPosition(), "clot-death");
    }

    void DoAction(int32 action) override
    {
        switch (action)
        {
            case ACTION_CLOT_ARRIVED:
                OnClotArrived();
                break;
            case ACTION_TEST_SHED:
                Shed("test");
                break;
            case ACTION_TEST_CURSE:
                _nextCurseMs = _clockMs;
                break;
            case ACTION_TEST_PUDDLE:
                TestPuddle();
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 type) const override
    {
        switch (type)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_SHEDS:
                return _sheds;
            case DATA_TEST_CLOTS:
                return _clots.CountAlive(me);
            case DATA_TEST_PUDDLES:
                return static_cast<uint32>(_field.Count());
            case DATA_TEST_ABSORBED:
                return _absorbed;
            default:
                return 0;
        }
    }

private:
    bool Heroic() const { return DungeonKit::IsHeroicMap(me); }

    // One INFO line per firing: "razorfen-kraul-build tainted <mechanic> hp=<pct> t=<s> ...".
    void Log(char const* mechanic, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={:.0f} t={:.1f} {}",
            me->GetHealthPct(), static_cast<float>(_clockMs) / 1000.f, detail));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TB1 Curse of Blood
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateCurse()
    {
        if (_clockMs < _nextCurseMs)
            return;
        Unit* tank = me->GetVictim();
        if (!tank)
            return;
        if (_bars.Start(me, tank, kCurseBar) == DungeonKit::BarStart::Started)
        {
            _nextCurseMs = _clockMs + Tune::kCurseEveryMs;
            ++_curses;
            Log("curse", Acore::StringFormat("target={} n={}", tank->GetName(), _curses));
        }
        else
            _nextCurseMs = _clockMs + DungeonKit::BarLatch::RetryMs(kCurseBar);
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.Landed())
        {
            Log("curse-landed", Acore::StringFormat("n={}", _curses));
            return;
        }
        Log("curse-ended", Acore::StringFormat("end={} retry={}", static_cast<int>(r.end), r.retryMs));
        if (r.retryMs > 0)
            _nextCurseMs = _clockMs + r.retryMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TB2 Clots
    // ----------------------------------------------------------------------------------------------------------------

    void UpdateSheds(uint32 diff)
    {
        std::optional<uint32> const due = NextShedDue(_sheds, me->GetHealthPct());
        if (!due)
        {
            _shedBlockedMs = 0;
            return;
        }
        if (_shedWaitMs > diff)
        {
            _shedWaitMs -= diff;
            _shedBlockedMs += diff;
            return;
        }
        _shedWaitMs = 0;
        if (Shed("threshold"))
        {
            _shedBlockedMs = 0;
            return;
        }
        _shedWaitMs = Tune::kShedRetryMs;
        _shedBlockedMs += diff;
        if (_shedBlockedMs >= Tune::kShedGiveUpMs)
        {
            Log("shed-skipped", Acore::StringFormat("threshold={} blocked={}", Tune::kShedAtPct[*due],
                _shedBlockedMs));
            ++_sheds;
            _shedBlockedMs = 0;
        }
    }

    // The bearings with floor the whole way (section 7 #23 A), inside the room, clear of every puddle (rule 89) and in
    // his sight, each with the Clot's spot on the floor at its end.
    std::vector<ShedSpot> ShedSpots() const
    {
        std::vector<ShedSpot> spots;
        Vec2 const from = DungeonKit::PlaneOf(me);
        float const startZ = me->GetPositionZ();
        std::vector<float> const probes = ProbeDistances();
        for (uint32 step = 0; step < Tune::kBearingCount; ++step)
        {
            float const bearing = BearingOfStep(step);
            std::vector<std::optional<float>> floors;
            floors.reserve(probes.size());
            float lastZ = startZ;
            for (float const along : probes)
            {
                Vec2 const p = DungeonKit::Advance(from, bearing, along);
                float const h = me->GetMapHeight(p.x, p.y, lastZ + Tune::kFloorMaxStepZ);
                if (h > INVALID_HEIGHT + 1.f)
                {
                    floors.push_back(h);
                    lastZ = h;
                }
                else
                    floors.push_back(std::nullopt);
            }
            if (!FloorAllTheWay(startZ, floors))
                continue;
            Vec2 const end = DungeonKit::Advance(from, bearing, Tune::kShedYd);
            Position const at(end.x, end.y, *floors.back(), DungeonKit::BearingTo(end, from));
            if (!_clean.Clean(me, at) || !me->IsWithinLOS(end.x, end.y, at.GetPositionZ() + 1.f))
                continue;
            spots.push_back({ step, at });
        }
        return spots;
    }

    // One shed: true when it happened, false: no bearing, try again.
    bool Shed(char const* why)
    {
        std::vector<ShedSpot> const spots = ShedSpots();
        std::vector<uint32> valid;
        valid.reserve(spots.size());
        for (ShedSpot const& spot : spots)
            valid.push_back(spot.step);
        uint32 const count = Tune::kClotsPerShed.Get(Heroic());
        std::vector<uint32> const picks = PickBearings(valid, count, Tune::kBearingApartSteps,
            [](uint32 n) { return urand(0, n - 1); });
        if (picks.empty())
        {
            Log("shed-blocked", Acore::StringFormat("{} valid=0 of {}", why, Tune::kBearingCount));
            return false;
        }
        Talk(picks.size() > 1 ? EMOTE_SHED_TWO : EMOTE_SHED);
        uint32 raised = 0;
        for (uint32 const step : picks)
            for (ShedSpot const& spot : spots)
                if (spot.step == step && me->SummonCreature(NPC_CLOT, spot.at, TEMPSUMMON_MANUAL_DESPAWN))
                    ++raised;
        ++_sheds;
        Log("shed", Acore::StringFormat("{} n={} raised={} of {} valid={} of {} puddles={}", why, _sheds, raised,
            count, valid.size(), Tune::kBearingCount, _field.Count()));
        return true;
    }

    // The Clot reached him (its AI sends it): he mends 10% of his health.
    void OnClotArrived()
    {
        if (!me->IsAlive())
            return;
        uint32 const heal = ClotHeal(me->GetMaxHealth());
        me->CastCustomSpell(SPELL_CLOT_ABSORBED, SPELLVALUE_BASE_POINT0, static_cast<int32>(heal), me, true);
        Talk(EMOTE_ABSORB);
        ++_absorbed;
        Log("clot-arrived", Acore::StringFormat("heal={} absorbed={} alive={}", heal, _absorbed,
            _clots.CountAlive(me)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TB3 the tainted puddle
    // ----------------------------------------------------------------------------------------------------------------

    void AddPuddle(Position const& spot, char const* why)
    {
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kPuddleRadiusYd;
        spec.armAfter = Ms(Tune::kPuddleArmMs);
        spec.life = Milliseconds(0);        // the rest of the fight
        spec.merge = false;                 // every puddle is drawn; the union burns once (the field's tick)
        spec.tag = TAG_PUDDLE;
        DungeonKit::PuddleSet::AddResult const added = _field.Add(me, spot, spec);
        if (!added.id)
        {
            Log("puddle-refused", why);
            return;
        }
        _clean.AddCircle(spot, Tune::kPuddleRadiusYd + Tune::kPuddleCleanMarginYd, TAG_PUDDLE);
        if (TempSummon* stalker = me->SummonCreature(NPC_TAINTED_PUDDLE_STALKER, spot, TEMPSUMMON_MANUAL_DESPAWN))
            stalker->CastSpell(stalker, SPELL_PUDDLE_LOOK, true);
        Log("puddle", Acore::StringFormat("{} id={} at=({:.1f}, {:.1f}) r={:.0f} puddles={} touching={} floor={:.0f}",
            why, added.id, spot.GetPositionX(), spot.GetPositionY(), Tune::kPuddleRadiusYd, _field.Count(),
            _field.Neighbors(added.id, 2.f * Tune::kPuddleRadiusYd).size(), _field.CoveredArea(0.5f)));
    }

    // Once a second for each player inside the union of armed puddles.
    void OnPuddleTick(Player* player)
    {
        if (!player)
            return;
        me->CastSpell(player, SPELL_PUDDLE_TICK, true);
        ++_puddleTicks;
    }

    void TestPuddle()
    {
        Player* near = me->SelectNearestPlayer(60.f);
        AddPuddle(near ? near->GetPosition() : me->GetPosition(), "test");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The descriptor and the cleanup
    // ----------------------------------------------------------------------------------------------------------------

    // Boss data (S:1196 "Bots"): the Clots first, the tank stays on him; the Curse is cured by whoever can.
    void Describe()
    {
        using BossMechanics::DispelEntry;
        using BossMechanics::TargetEntry;
        using BossMechanics::Who;
        BossMechanics::Descriptor d;
        d.targets.push_back(TargetEntry(NPC_CLOT, kKillClotPriority, Who::Dps).AoeOk());
        d.targets.push_back(TargetEntry(NPC_CLOT, -1, Who::Tank));
        d.dispels.push_back(DispelEntry(SPELL_CURSE_OF_BLOOD, kDispelCursePriority));
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: everything the pull made, in one place (reset, evade, death): the bar, the puddles and their stalkers,
    // the Clots, every summon, the clocks. `death`: no interrupt of a dead caster's bar, no log (the death line is it).
    void Cleanup(char const* why, bool death)
    {
        if (death)
            _bars.Reset();
        else
            _bars.Cancel(me);
        _field.Clear(me);
        _clean.Clear();
        _stalkers.DespawnAll(me);
        _clots.DespawnAll(me);
        summons.DespawnAll();
        if (!death && (_engaged || _sheds || _absorbed || _clotsKilled))
            Log("cleanup", Acore::StringFormat("{} sheds={} absorbed={} killed={} ticks={}", why, _sheds, _absorbed,
                _clotsKilled, _puddleTicks));
        _engaged = false;
        _clockMs = 0;
        _nextCurseMs = 0;
        _curses = 0;
        _sheds = 0;
        _shedWaitMs = 0;
        _shedBlockedMs = 0;
        _absorbed = 0;
        _clotsKilled = 0;
        _puddleTicks = 0;
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::BarLatch _bars;
    DungeonKit::PuddleField _field;
    RazorfenKraulKit::CleanSpot _clean;
    RazorfenKraulKit::SummonSet _clots;
    RazorfenKraulKit::SummonSet _stalkers;
    bool _engaged = false;
    uint32 _clockMs = 0;
    uint32 _nextCurseMs = 0;
    uint32 _curses = 0;
    uint32 _sheds = 0;
    uint32 _shedWaitMs = 0;
    uint32 _shedBlockedMs = 0;
    uint32 _absorbed = 0;
    uint32 _clotsKilled = 0;
    uint32 _puddleTicks = 0;
};

// The Clot (301899): crawls from where he shed it to him and never fights. Arriving heals him (the boss does it when
// told); dying leaves the heroic puddle (the boss does that too). A stun, a root or a fear holds it, a slow slows it
// (RazorfenKraulKit::Walker honors slows). It never evades on its own (its fight is his; the boss's cleanup despawns
// it).
struct npc_rfk_clot : public ScriptedAI
{
    explicit npc_rfk_clot(Creature* creature) : ScriptedAI(creature) { }

    void InitializeAI() override
    {
        me->SetReactState(REACT_PASSIVE);
        ScriptedAI::InitializeAI();
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override { }
    void MoveInLineOfSight(Unit* /*who*/) override { }
    void EnterEvadeMode(EvadeReason /*why*/) override { }

    void JustDied(Unit* /*killer*/) override
    {
        _walker.Stop(me);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: no assistance calls on the add either
        if (!me->IsAlive())
            return;
        _ageMs += diff;
        if (!_started)
            Begin();
        CheckLine(diff);
        _walker.Update(me, diff);
        if (_started && !_arrived && _ageMs >= Tune::kClotSafetyMs)
            Arrive("safety");
    }

    // Walk to the summoner (the walker re-aims every half second, so a boss pulled across the room is followed).
    void Begin()
    {
        TempSummon* summon = me->ToTempSummon();
        Unit* boss = summon ? summon->GetSummonerUnit() : nullptr;
        if (!boss || !boss->IsAlive())
        {
            me->DespawnOrUnsummon();
            return;
        }
        _started = true;
        _boss = boss->GetGUID();
        _straight = StraightTo(boss);
        StartWalk(boss);
    }

    // R-1-B m5 (rule 91): the line from the Clot to him, cut by the navmesh raycast, reaches him.
    bool StraightTo(Unit* boss)
    {
        float const dist = me->GetExactDist2d(boss);
        Position const free = me->GetFirstCollisionPosition(dist, me->GetRelativeAngle(boss));
        return LineReaches(me->GetExactDist2d(free.GetPositionX(), free.GetPositionY()), dist);
    }

    // Every half second: the crawl stays straight while the line reaches him, and paths when it does not (he may have
    // been pulled across the room since the shed: the shed bearing was floored from where he stood then).
    void CheckLine(uint32 diff)
    {
        if (!_started || _arrived || !_walker.Active())
            return;
        _lineMs += diff;
        if (_lineMs < Tune::kClotLineCheckMs)
            return;
        _lineMs = 0;
        Unit* boss = ObjectAccessor::GetUnit(*me, _boss);
        if (!boss || !boss->IsAlive())
            return;
        bool const straight = StraightTo(boss);
        if (straight == _straight)
            return;
        _straight = straight;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "clot-line", straight ? "straight (the line reaches him)"
            : "pathing (the line to him is cut)");
        StartWalk(boss);
    }

    void StartWalk(Unit* boss)
    {
        RazorfenKraulKit::WalkSpec spec;
        spec.speed = CrawlSpeed();
        spec.honorSlows = true;
        spec.reach = Tune::kClotReachYd;
        spec.stuckMs = Tune::kClotStuckMs;
        spec.ignorePathfinding = _straight;    // W25: straight only while the raycast reaches him (m5)
        spec.onArrive = [](Creature* walker, WorldObject* /*target*/)
        {
            if (auto* ai = walker && walker->IsAIEnabled ? dynamic_cast<npc_rfk_clot*>(walker->AI()) : nullptr)
                ai->Arrive("walk");
        };
        spec.onTargetGone = [](Creature* walker)
        {
            if (walker)
                walker->DespawnOrUnsummon();    // he died, evaded or despawned: nothing to crawl to
        };
        spec.onStuck = [](Creature* walker)
        {
            // A root or a stun held it for 4 s: no progress is not a failure, aim again.
            if (auto* ai = walker && walker->IsAIEnabled ? dynamic_cast<npc_rfk_clot*>(walker->AI()) : nullptr)
                ai->Restart();
        };
        _walker.Start(me, boss, std::move(spec));
    }

    void Restart()
    {
        if (_arrived || !me->IsAlive())
            return;
        if (Unit* boss = ObjectAccessor::GetUnit(*me, _boss))
            if (boss->IsAlive())
            {
                StartWalk(boss);
                return;
            }
        me->DespawnOrUnsummon();
    }

    void Arrive(char const* how)
    {
        if (_arrived)
            return;
        _arrived = true;
        _walker.Stop(me);
        DungeonKit::LogMechanic(kLogDungeon, kKey, "clot-arrive", Acore::StringFormat("{} age={}", how, _ageMs));
        if (Creature* boss = ObjectAccessor::GetCreature(*me, _boss))
            if (boss->IsAlive() && boss->IsAIEnabled)
                boss->AI()->DoAction(ACTION_CLOT_ARRIVED);
        me->DespawnOrUnsummon();
    }

private:
    RazorfenKraulKit::Walker _walker;
    ObjectGuid _boss;
    uint32 _ageMs = 0;
    uint32 _lineMs = 0;
    bool _started = false;
    bool _arrived = false;
    bool _straight = false;
};

// The tainted puddle stalker (301900): an invisible prop that carries a puddle's look (220853). The boss's PuddleField
// draws the marker and deals the tick; this only wears the black pool.
struct npc_rfk_tainted_puddle : public NullCreatureAI
{
    explicit npc_rfk_tainted_puddle(Creature* creature) : NullCreatureAI(creature) { }
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul tainted <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    Creature* FindTainted(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_TAINTED_BLOOD);
        if (!boss)
            return nullptr;
        if (!boss->IsAIEnabled || !dynamic_cast<boss_the_tainted_blood_rework*>(boss->AI()))
        {
            handler->SendErrorMessage("{}", "The Tainted Blood is not running boss_the_tainted_blood_rework (check "
                "the ScriptName).");
            return nullptr;
        }
        return boss;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        Creature* boss = FindTainted(handler);
        if (!boss)
            return false;
        boss->AI()->DoAction(action);
        handler->PSendSysMessage("The Tainted Blood: {} fired.", what);
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_TAINTED_BLOOD, BOSS_TAINTED_BLOOD);
    }

    bool HandleShed(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_SHED, "a shed (TB2: the Clots, two on heroic, on floor bearings)");
    }

    bool HandleCurse(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_CURSE, "Curse of Blood (TB1: it casts on his next tick in combat)");
    }

    bool HandlePuddle(ChatHandler* handler)
    {
        return Fire(handler, ACTION_TEST_PUDDLE, "a tainted puddle (TB3) under the nearest player");
    }

    bool HandleState(ChatHandler* handler)
    {
        Creature* boss = FindTainted(handler);
        if (!boss)
            return false;
        CreatureAI* ai = boss->AI();
        handler->PSendSysMessage("The Tainted Blood: engaged={} sheds={} clots={} puddles={} absorbed={} hp={:.0f}%",
            ai->GetData(DATA_TEST_ENGAGED), ai->GetData(DATA_TEST_SHEDS), ai->GetData(DATA_TEST_CLOTS),
            ai->GetData(DATA_TEST_PUDDLES), ai->GetData(DATA_TEST_ABSORBED), boss->GetHealthPct());
        return true;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info", HandleInfo, SEC_GAMEMASTER, Console::No },
            { "shed", HandleShed, SEC_GAMEMASTER, Console::No },
            { "curse", HandleCurse, SEC_GAMEMASTER, Console::No },
            { "puddle", HandlePuddle, SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_the_tainted_blood_rework()
{
    RegisterDungeonReworkCreatureAI(boss_the_tainted_blood_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_clot, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_tainted_puddle, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("tainted", TestCommands());
}

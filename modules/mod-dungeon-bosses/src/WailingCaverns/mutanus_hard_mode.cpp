/*
 * mod-dungeon-bosses, Wailing Caverns D9H: Wake Him All at Once, Mutanus the Devourer's heroic hard mode (spec
 * docs/dungeons/wailing-caverns-rework.md "### Hard mode" S:1678-1707, Build spec S:1751-1776 HM rows; hub rulings 3,
 * 56-63; handoff section 3.5 D9H digest, 3.7, rules 76-84, s7 #9 A, #12 A; drill row 10). The package D9 builds at an
 * armed pull (MutanusFight.h: RegisterMutanusHardMode from this AddSC_; boss_mutanus_the_devourer_rework.cpp is never
 * edited). The pure rules and numbers are MutanusHardModeLogic.h (WailingCavernsWakeAll); the data
 * apps/dbc-tools source/npcs/wailing_caverns/mutanus_hard_mode.py.
 *
 * The arm, the loot bit and slot 9 are the instance's (S0): the Disciple's option 1 arms the flag (never a bot, rule
 * 34), D9 sends the armed verdict at the pull (the instance lights LootMode 2 on his heroic lootid then, never in
 * JustDied) and the instance writes slot 9 at his kill. D9 sets 800,000 and its own hard mode values. This package
 * adds:
 *
 *   the echoes      at 80 / 60 / 40 / 20% Anacondra's garden, Pythas's storm, Serpentis's Kill Command (a shade pet
 *                   at a named player) and Cobrahn's serpent strike join and stay, each on its own timer, staggered so
 *                   no two land inside the same 2 s (PlanFirstLanding). Awake players only in the waking fight (rule
 *                   78; a thorn dreamer is never hit), both worlds once the swallow starts.
 *   Swallowed Whole at 20% (and again at every later crossing): D9's SetSwallowed (portal, thorns and pile gone, him
 *                   at phase mask 3, s7 #9 A), his true size, the Disciple's yell and the 3 s pull (the chain look on
 *                   each player; the safe ring drawn in both worlds); then every fight player into the dream with no
 *                   time limit (a thorn dreamer is woken and taken in again without the thorn dream's limit), the
 *                   Disciple's 45 s channel (he is put in both worlds so the dreamers see it), the void floor, a 45 s
 *                   clock on each dreamer; each second the blue ring (a Decoy) and the burning donut outside it (30%,
 *                   the bots' strict bounds 1 yd inside the ring), 30 down to 8 yd; a player alive and in the fight but
 *                   not dreaming is taken in each second. Out of time: the Disciple's yell, 50% to each dreamer,
 *                   everyone woken, D9's SetSwallowed(false), he heals to 40% and keeps a stack of Gorged.
 *
 * Callbacks (rule 11): none of the registry's; every beat runs in OnUpdate on the fight's clock. Units come from his
 * SummonCreature (D9's JustSummoned keeps them passive and on his summon list); OnEnd despawns them, cancels every
 * handle, takes the clocks off the players and gives the Disciple and Mutanus their looks back (RB-1).
 *
 * The stand-down (HANDOFF s10 U8 B, 2026-12-09): after a wipe with the flag armed the Disciple's Waiting menu carries
 * "Stand down" (never shown to a bot or in combat; a confirm box). D9's AI builds that menu, so this file adds the
 * option through the core's AllCreatureScript gossip hooks, which run before his hello (the menu is built here, with
 * D9's option 1 kept, only while the stand-down is offered) and after his select (he ignores an action he does not
 * know). It clears the flag through the instance (DATA_HARD_MODE_STAND_DOWN, logged how=stand-down: refused while
 * Mutanus fights or is DONE); the next pull is plain heroic (D9's plain verdict: the loot bit stays off). The Fragments
 * stay counted, so "Wake him all at once." is offered again at once (a trivial re-arm; the report's shared-file
 * request names a "spent" field).
 *
 * `.dbtest wailing wakeall state|garden|storm|kc|strike|swallow|out|standdown` (state; one echo now; the swallow now;
 * out of time now; the stand-down as the gossip does it). A fight command only queues a request; the map thread acts
 * on it in OnUpdate.
 *
 * Sections apart (rule 76): nothing here reads a lord's state; the echoes read the lords' Logic header constants only.
 * Mirrored code (AGENTS.md credit rule): none. The package shape follows this module's Dire Maul alzzin_hard_mode.cpp
 * (our code); the lane is CobrahnLogic.h's StrikeLane, the Kill Command shapes D7's PetShapeAt (our code).
 */

#include "BossMechanics.h"
#include "Chat.h"
#include "ChatCommand.h"
#include "Creature.h"
#include "CreatureAI.h"
#include "DungeonKit.h"
#include "DungeonKitDream.h"
#include "FangLordDream.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MechanicRegistry.h"
#include "MutanusFight.h"
#include "MutanusHardModeLogic.h"
#include "NaralexAwakening.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptMgr.h"
#include "ScriptedGossip.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "WailingCavernsKit.h"
#include "WailingCavernsRework.h"
#include "WailingCavernsTestCommand.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace WailingCavernsRework;
using namespace WailingCavernsWakeAll;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using WailingCavernsMutanus::MutanusFight;
using WailingCavernsMutanus::MutanusHardMode;

namespace
{
    char constexpr kKey[] = "wakeall";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    Vec2 V(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    bool Counts(Player const* p)
    {
        return p && p->IsInWorld() && p->IsAlive() && !p->IsGameMaster();
    }

    uint32 RandBelow(std::size_t n)
    {
        return n ? urand(0, uint32(n) - 1) : 0;
    }

    // A `.dbtest` request, applied on the map thread.
    enum class Request : uint8
    {
        Fire, Swallow, Out
    };

    struct TestRequest
    {
        Request what = Request::Fire;
        Echo echo = Echo::Garden;
    };

    class WakeHimAllAtOnce;

    // `.dbtest wailing wakeall` finds the running package by {instance id, Mutanus's guid} (map threads register, the
    // command reads: one lock; RB-78).
    using RunKey = std::pair<uint32, uint64>;

    std::mutex& RunningLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::map<RunKey, WakeHimAllAtOnce*>& Running()
    {
        static std::map<RunKey, WakeHimAllAtOnce*> running;
        return running;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The package: one per armed pull (D9 owns it and destroys it after OnEnd)
    // ----------------------------------------------------------------------------------------------------------------
    class WakeHimAllAtOnce final : public MutanusHardMode
    {
    public:
        explicit WakeHimAllAtOnce(MutanusFight& fight) : _room(NaralexChamberArena())
        {
            if (Creature* boss = fight.Boss())
            {
                _boss = boss->GetGUID();
                _key = { boss->GetInstanceId(), _boss.GetRawValue() };
            }
            std::lock_guard<std::mutex> guard(RunningLock());
            Running()[_key] = this;
            _state = "engaging";
        }

        ~WakeHimAllAtOnce() override
        {
            Unregister();
        }

        // ---- the hooks ----------------------------------------------------------------------------------------------

        void OnEngage(MutanusFight& fight) override
        {
            Creature* boss = fight.Boss();
            _now = fight.ClockMs();
            _baseScale = boss ? boss->GetNativeObjectScale() : 1.f;
            InstanceScript* instance = fight.Instance();
            // The one INFO line on arming (the instance lit the loot bit at D9's armed verdict just before this).
            Log(fight, "armed", Acore::StringFormat("health={} fragments={} flag={} verdict-armed={} players={} "
                "echoes=80/60/40/20 swallow={:.0f}%", boss ? boss->GetMaxHealth() : 0,
                instance ? instance->GetData(DATA_FRAGMENT_COUNT) : 0, instance ? instance->GetData(DATA_HARD_MODE) : 0,
                boss && IsHardModePull(boss) ? 1 : 0, fight.FightPlayers().size(), Tune::kSwallowPct));
            Publish(fight);
        }

        std::vector<float> HealthThresholds() const override
        {
            return Thresholds();
        }

        bool RearmAbove(float pct) const override
        {
            return RearmsAbove(pct);
        }

        void OnHealthPct(MutanusFight& fight, float pct) override
        {
            _now = fight.ClockMs();
            for (EchoInfo const& info : kEchoes)
                if (info.thresholdPct == pct)
                    Join(fight, info.echo, "health");
            if (pct == Tune::kSwallowPct)
                BeginSwallow(fight, "health");
        }

        void OnUpdate(MutanusFight& fight, uint32 diff) override
        {
            if (_ended || !fight.Boss())
                return;
            _now = fight.ClockMs();
            TakeRequests(fight);
            UpdateSwallow(fight);
            UpdateEchoes(fight);
            UpdateStorms(fight);
            UpdateLooks(fight);
            PruneHandles();
            _publishMs += diff;
            if (_publishMs >= 1000)
            {
                _publishMs = 0;
                Publish(fight);
            }
        }

        void OnEnd(MutanusFight& fight, bool won) override
        {
            if (_ended)
                return;
            _now = fight.ClockMs();
            Log(fight, "end", Acore::StringFormat("won={} swallow={} swallows={} failed={} gorged={} garden={} "
                "storm={} kc={} strike={}", won ? 1 : 0, SwallowPhaseName(_swallow.phase), _swallows, _failed,
                Gorged(fight), Fired(Echo::Garden), Fired(Echo::Storm), Fired(Echo::KillCommand),
                Fired(Echo::Serpent)));
            _ended = true;
            EndSwallowLooks(fight);
            _swallow.End();
            for (auto const& [handle, until] : _handles)
                Mechanic::Cancel(fight.Boss(), handle);
            _handles.clear();
            _storms.clear();
            _looks.clear();
            Creature* boss = fight.Boss();
            for (ObjectGuid const& guid : { _shade, _serpent, _floor })
                if (Creature* c = boss && !guid.IsEmpty() ? ObjectAccessor::GetCreature(*boss, guid) : nullptr)
                    c->DespawnOrUnsummon();
            _shade.Clear();
            _serpent.Clear();
            _floor.Clear();
            if (boss)
            {
                for (auto const& ref : boss->GetMap()->GetPlayers())
                    if (Player* p = ref.GetSource())
                        p->RemoveAurasDueToSpell(SPELL_SWALLOWED_TIMER);
                boss->RemoveAurasDueToSpell(SPELL_GORGED);
            }
            std::lock_guard<std::mutex> guard(RunningLock());
            _state = "ended";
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
        struct EchoRun
        {
            bool joined = false;
            uint64 nextLanding = 0;
            uint32 fired = 0;
            bool forced = false;
            bool tight = false;
        };

        struct StormRun
        {
            uint64 firstRegAt = 0;      // circle i registers at firstRegAt + i x every
            uint32 next = 0;
            std::set<ObjectGuid> aimed;
        };

        struct Look
        {
            ObjectGuid unit;
            uint64 at = 0;
        };

        // ---- the log and the state line ----------------------------------------------------------------------------

        void Log(MutanusFight& fight, char const* mechanic, std::string const& detail = {}) const
        {
            Creature* boss = fight.Boss();
            DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={} t={}{}{}",
                boss ? uint32(boss->GetHealthPct()) : 0, fight.ClockMs() / 1000, detail.empty() ? "" : " ", detail));
        }

        uint32 Fired(Echo e) const
        {
            return _echoes[std::size_t(e)].fired;
        }

        uint32 Gorged(MutanusFight& fight) const
        {
            return fight.Boss() ? DungeonKit::Stacks(fight.Boss(), SPELL_GORGED) : 0;
        }

        std::string Until(uint64 at) const
        {
            return at > _now ? std::to_string((at - _now) / 1000) + "s" : std::string("0s");
        }

        void Publish(MutanusFight& fight)
        {
            std::string echoes;
            for (EchoInfo const& info : kEchoes)
            {
                EchoRun const& r = _echoes[std::size_t(info.echo)];
                echoes += Acore::StringFormat(" {}={}", info.name, r.joined ? Until(r.nextLanding) + "/" +
                    std::to_string(r.fired) : std::string("-"));
            }
            std::string s = Acore::StringFormat("wakeall: t={}s swallow={} r={:.1f} step={} out-in={} swallows={} "
                "failed={} gorged={} | echoes (next/fired):{} | shade={} serpent={} handles={}", _now / 1000,
                SwallowPhaseName(_swallow.phase), _swallow.phase == SwallowPhase::Idle ? 0.f
                : _swallow.RadiusNow(_now), _swallow.step, _swallow.phase == SwallowPhase::Swallowed
                ? Until(_swallow.outAt) : std::string("-"), _swallows, _failed, Gorged(fight), echoes,
                _shade.IsEmpty() ? 0 : 1, _serpent.IsEmpty() ? 0 : 1, _handles.size());
            std::lock_guard<std::mutex> guard(RunningLock());
            _state = std::move(s);
        }

        // ---- the floor and the players ------------------------------------------------------------------------------

        // The floor under `c` near `refZ`, inside his chamber (s7 #18 A: the rivers are floor).
        std::optional<Position> FloorAt(Map* map, Vec2 c, float refZ) const
        {
            float const h = map->GetHeight(kPhaseAwake, c.x, c.y, refZ + 3.f, true);
            if (h <= INVALID_HEIGHT + 1.f || std::fabs(h - refZ) > Tune::kFloorProbeYd)
                return std::nullopt;
            if (!_room.Contains(c, h))
                return std::nullopt;
            return Position(c.x, c.y, h, 0.f);
        }

        // A spot uniform over the floor of the annulus [r0, r1] round `center` (rule 82); nullopt: none found.
        std::optional<Position> PickFloor(Map* map, Vec2 center, float r0, float r1, float refZ) const
        {
            for (uint32 i = 0; i < Tune::kSpotTries; ++i)
            {
                Vec2 const c = AnnulusCandidate(center, r0, r1, float(rand_norm()), float(rand_norm()));
                if (std::optional<Position> const p = FloorAt(map, c, refZ))
                    return p;
            }
            return std::nullopt;
        }

        Position BedFloor(Map* map) const
        {
            if (std::optional<Position> const p = FloorAt(map, kNaralexBed.XY(), kMutanusStop.z))
                return *p;
            return Position(kNaralexBed.x, kNaralexBed.y, kMutanusStop.z, 0.f);
        }

        bool Swallowing() const
        {
            return _swallow.phase != SwallowPhase::Idle;
        }

        // The echoes' players: the awake fight players (rule 78: a thorn dreamer is never hit), everyone once the
        // swallow starts.
        std::vector<Player*> EchoPlayers(MutanusFight& fight) const
        {
            std::vector<Player*> out;
            for (Player* p : fight.FightPlayers())
                if (Swallowing() || !DungeonKit::IsDreaming(p))
                    out.push_back(p);
            return out;
        }

        DungeonKit::DreamSide EchoSide() const
        {
            return Swallowing() ? DungeonKit::DreamSide::Both : DungeonKit::DreamSide::Awake;
        }

        BossMechanics::SpotBounds const& EchoBounds(MutanusFight& fight) const
        {
            return Swallowing() ? _safeBounds : fight.Bounds();
        }

        void Track(MechanicHandle h, uint64 liveMs)
        {
            if (h)
                _handles.emplace_back(h, _now + liveMs + 1000);
        }

        void PruneHandles()
        {
            _handles.erase(std::remove_if(_handles.begin(), _handles.end(), [this](auto const& h)
            {
                return h.second <= _now;
            }), _handles.end());
        }

        // One echo shape: its lord's hit spell, the echo's damage, Weakened, the world of the moment (rule 78).
        MechanicHandle RegisterEcho(MutanusFight& fight, BossMechanics::ZoneSpec const& spec, EchoInfo const& info,
            uint32 spell, bool weakened)
        {
            MechanicRef ref = Mechanic::Zone(fight.Boss(), spec, Ms(info.warnMs));
            if (!ref.IsValid())
                return {};
            ref.Damage(info.pct).TankDamage(info.pct).School(SPELL_SCHOOL_NATURE).Spell(spell)
                .Within(EchoBounds(fight)).Tag(info.tag);
            if (weakened)
                ref.Weakened();
            ApplyDreamSide(ref, EchoSide());
            MechanicHandle const h = ref.Handle();
            Track(h, info.warnMs);
            return h;
        }

        // ---- layer 1, the echoes ------------------------------------------------------------------------------------

        void Join(MutanusFight& fight, Echo e, char const* why)
        {
            EchoRun& run = _echoes[std::size_t(e)];
            if (run.joined)
                return;
            EchoInfo const& info = InfoOf(e);
            std::vector<Window> taken;
            std::vector<Echo> rest;     // still to join: the plan leaves each a slot
            for (EchoInfo const& other : kEchoes)
            {
                EchoRun const& o = _echoes[std::size_t(other.echo)];
                if (!o.joined)
                {
                    if (other.echo != e)
                        rest.push_back(other.echo);
                    continue;
                }
                for (Window const& w : WindowsOf(other.echo, o.nextLanding))
                    taken.push_back(w);
            }
            Planned const plan = PlanFirstLanding(e, _now + info.warnMs, taken, rest);
            run.joined = true;
            run.nextLanding = plan.landingMs;
            run.forced = plan.forced;
            run.tight = plan.tight;
            if (e == Echo::KillCommand)
                SpawnShade(fight);
            if (e == Echo::Serpent)
                SpawnSerpent(fight);
            Log(fight, "echo-join", Acore::StringFormat("echo={} why={} first-landing-in={}ms every={}ms tight={} "
                "forced={} windows-taken={}", info.name, why, plan.landingMs - _now, info.everyMs, plan.tight ? 1 : 0,
                plan.forced ? 1 : 0, taken.size()));
        }

        void UpdateEchoes(MutanusFight& fight)
        {
            for (EchoInfo const& info : kEchoes)
            {
                EchoRun& run = _echoes[std::size_t(info.echo)];
                if (!run.joined || _now + info.warnMs < run.nextLanding)
                    continue;
                Fire(fight, info.echo, "timer");
                // The slot stays on its planned cycle (no drift from the ticks); a long stall skips, never bursts.
                do
                    run.nextLanding += info.everyMs;
                while (run.nextLanding < _now + info.warnMs);
            }
        }

        void Fire(MutanusFight& fight, Echo e, char const* why)
        {
            ++_echoes[std::size_t(e)].fired;
            switch (e)
            {
                case Echo::Garden:
                    FireGarden(fight, why);
                    break;
                case Echo::Storm:
                    FireStorm(fight, why);
                    break;
                case Echo::KillCommand:
                    FireKillCommand(fight, why);
                    break;
                case Echo::Serpent:
                    FireStrike(fight, why);
                    break;
            }
        }

        // Echo 1 (80%): three sprouts under players, 5 yd, 2 s (distinct players when there are three).
        void FireGarden(MutanusFight& fight, char const* why)
        {
            EchoInfo const& info = InfoOf(Echo::Garden);
            std::vector<Player*> const players = EchoPlayers(fight);
            std::vector<std::size_t> const picks = PickDistinct(players.size(), kGardenEcho.count, RandBelow);
            uint32 n = 0;
            std::string names;
            for (std::size_t i : picks)
            {
                Player* p = players[i];
                if (RegisterEcho(fight, BossMechanics::Shapes::Circle(BossMechanics::Anchor(p->GetPosition()),
                    kGardenEcho.radiusYd), info, kGardenEcho.spellId, kGardenEcho.weakened))
                {
                    ++n;
                    names += " " + p->GetName();
                }
            }
            Log(fight, "echo-garden", Acore::StringFormat("why={} sprouts={} players={}{} side={}", why, n,
                players.size(), names, Swallowing() ? "both" : "awake"));
        }

        // Echo 2 (60%): six circles, one each 0.5 s, 5 yd, 2 s each (UpdateStorms registers them).
        void FireStorm(MutanusFight& fight, char const* why)
        {
            StormRun run;
            run.firstRegAt = _now;
            _storms.push_back(run);
            Log(fight, "echo-storm", Acore::StringFormat("why={} circles={} every={}ms side={}", why, kStormEcho.count,
                kStormEcho.everyMs, Swallowing() ? "both" : "awake"));
        }

        void UpdateStorms(MutanusFight& fight)
        {
            for (auto it = _storms.begin(); it != _storms.end();)
            {
                while (it->next < kStormEcho.count && _now >= it->firstRegAt + uint64(it->next) * kStormEcho.everyMs)
                {
                    StormCircle(fight, *it, it->next);
                    ++it->next;
                }
                if (it->next >= kStormEcho.count)
                    it = _storms.erase(it);
                else
                    ++it;
            }
        }

        // Even circles at a player's feet (one not yet aimed at in this storm first), odd ones uniform over the floor
        // within 20 yd of him (swallowed: inside the safe ring), as Pythas's storm mixes them (rule 82).
        void StormCircle(MutanusFight& fight, StormRun& run, uint32 i)
        {
            Creature* boss = fight.Boss();
            std::optional<Position> spot;
            char const* how = "random";
            if (StormCircleAimed(i))
            {
                std::vector<Player*> const players = EchoPlayers(fight);
                std::vector<Player*> fresh;
                for (Player* p : players)
                    if (!run.aimed.count(p->GetGUID()))
                        fresh.push_back(p);
                std::vector<Player*> const& from = fresh.empty() ? players : fresh;
                if (!from.empty())
                {
                    Player* p = from[RandBelow(from.size())];
                    run.aimed.insert(p->GetGUID());
                    spot = p->GetPosition();
                    how = "aimed";
                }
            }
            if (!spot)
            {
                Vec2 const center = Swallowing() ? kNaralexBed.XY() : V(boss->GetPosition());
                float const r = Swallowing() ? std::max(1.f, _swallow.RadiusNow(_now) - Tune::kBoundsInsetYd)
                    : Tune::kStormAwayYd;
                spot = PickFloor(boss->GetMap(), center, 0.f, r, kMutanusStop.z);
                if (!spot)
                {
                    how = "fallback";
                    spot = boss->GetPosition();
                    Log(fight, "floor-fallback", Acore::StringFormat("what=storm-circle r={:.0f}", r));
                }
            }
            MechanicHandle const h = RegisterEcho(fight, BossMechanics::Shapes::Circle(BossMechanics::Anchor(*spot),
                kStormEcho.radiusYd), InfoOf(Echo::Storm), kStormEcho.spellId, kStormEcho.weakened);
            if (i == 0 || !h)
                Log(fight, "echo-storm-circle", Acore::StringFormat("i={} how={} at=({:.1f}, {:.1f}) ok={}", i, how,
                    spot->GetPositionX(), spot->GetPositionY(), h ? 1 : 0));
        }

        // Echo 3 (40%): the shade blinks 8-12 yd from a named player (uniform, the tank included, s7 #30 h) and
        // answers with the cone, the circle or the lane in turn (D7's three Kill Command shapes).
        void FireKillCommand(MutanusFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            Creature* shade = _shade.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*boss, _shade);
            if (!shade)
                shade = SpawnShade(fight);
            std::vector<Player*> const players = EchoPlayers(fight);
            if (!shade || players.empty())
            {
                Log(fight, "echo-kc-none", Acore::StringFormat("shade={} players={}", shade ? 1 : 0, players.size()));
                return;
            }
            Player* target = players[RandBelow(players.size())];
            Position const to = target->GetPosition();
            std::optional<Position> spot = PickFloor(boss->GetMap(), V(to), Tune::kShadeMinYd, Tune::kShadeMaxYd,
                to.GetPositionZ());
            if (!spot)
            {
                Log(fight, "floor-fallback", "what=shade (it attacks from where it stands)");
                spot = shade->GetPosition();
            }
            float const facing = DungeonKit::BearingTo(V(*spot), V(to));
            shade->NearTeleportTo(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ(), facing);
            Position const from(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ(), facing);
            uint32 const n = _kcShapes++;
            std::size_t const slot = n % WailingCavernsSerpentis::kPetCount;
            BossMechanics::ZoneSpec spec;
            char const* shapeName = "cone";
            switch (KillCommandShape(n))
            {
                case WailingCavernsSerpentis::PetShape::Cone:
                    spec = BossMechanics::Shapes::Cone(BossMechanics::Anchor(from), kKillCommandEcho.coneDeg,
                        kKillCommandEcho.coneYd);
                    break;
                case WailingCavernsSerpentis::PetShape::Circle:
                    spec = BossMechanics::Shapes::Circle(BossMechanics::Anchor(to), kKillCommandEcho.circleYd);
                    shapeName = "circle";
                    break;
                case WailingCavernsSerpentis::PetShape::Lane:
                    spec = BossMechanics::Shapes::LineFacing(BossMechanics::Anchor(from), facing,
                        kKillCommandEcho.laneYd, kKillCommandEcho.laneWidthYd);
                    shapeName = "lane";
                    break;
            }
            MechanicHandle const h = RegisterEcho(fight, spec, InfoOf(Echo::KillCommand),
                kKillCommandEcho.spellIds[slot], kKillCommandEcho.weakened);
            _looks.push_back({ shade->GetGUID(), _now + kKillCommandEcho.warnMs });
            Log(fight, "echo-kc", Acore::StringFormat("why={} shape={} target={} bot={} shade-at=({:.1f}, {:.1f}) "
                "ok={} side={}", why, shapeName, target->GetName(), IsBotPlayer(target) ? 1 : 0, spot->GetPositionX(),
                spot->GetPositionY(), h ? 1 : 0, Swallowing() ? "both" : "awake"));
        }

        // Echo 4 (20%, with the swallow): the serpent rears 20-28 yd from the bed (uniform floor) and strikes an 8 yd
        // lane through a random player to the chamber's wall (Cobrahn's StrikeLane, the wall clip).
        void FireStrike(MutanusFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            Creature* serpent = _serpent.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*boss, _serpent);
            if (!serpent)
                serpent = SpawnSerpent(fight);
            std::vector<Player*> const players = EchoPlayers(fight);
            if (!serpent || players.empty())
            {
                Log(fight, "echo-strike-none", Acore::StringFormat("serpent={} players={}", serpent ? 1 : 0,
                    players.size()));
                return;
            }
            Player* target = players[RandBelow(players.size())];
            std::optional<Position> spot = PickFloor(boss->GetMap(), kNaralexBed.XY(), Tune::kSerpentMinYd,
                Tune::kSerpentMaxYd, kMutanusStop.z);
            if (!spot)
            {
                Log(fight, "floor-fallback", "what=serpent (it strikes from where it stands)");
                spot = serpent->GetPosition();
            }
            DungeonKit::LinePath const lane = WailingCavernsCobrahn::StrikeLane(V(*spot), spot->GetPositionZ(),
                V(target->GetPosition()), serpent->GetOrientation(), _room);
            serpent->NearTeleportTo(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ(), lane.facing);
            Position const from(spot->GetPositionX(), spot->GetPositionY(), spot->GetPositionZ(), lane.facing);
            MechanicHandle const h = RegisterEcho(fight, BossMechanics::Shapes::LineFacing(BossMechanics::Anchor(from),
                lane.facing, lane.length, kSerpentEcho.widthYd), InfoOf(Echo::Serpent), kSerpentEcho.spellId,
                kSerpentEcho.weakened);
            _looks.push_back({ serpent->GetGUID(), _now + kSerpentEcho.warnMs });
            Log(fight, "echo-strike", Acore::StringFormat("why={} target={} bot={} lane={:.1f} clipped={} ok={} "
                "side={}", why, target->GetName(), IsBotPlayer(target) ? 1 : 0, lane.length, lane.clipped ? 1 : 0,
                h ? 1 : 0, Swallowing() ? "both" : "awake"));
        }

        // The set pieces: passive, nobody targets them (KIT_HELPER: not selectable, not attackable), in the world of
        // the moment.
        Creature* SpawnPiece(MutanusFight& fight, uint32 entry, Position const& at)
        {
            Creature* boss = fight.Boss();
            TempSummon* c = boss->SummonCreature(entry, at, TEMPSUMMON_MANUAL_DESPAWN);
            if (!c)
            {
                Log(fight, "summon-failed", Acore::StringFormat("entry={}", entry));
                return nullptr;
            }
            c->SetReactState(REACT_PASSIVE);
            c->SetPhaseMask(Swallowing() ? kPhaseBoth : kPhaseAwake, true);
            return c;
        }

        Creature* SpawnShade(MutanusFight& fight)
        {
            if (!_shade.IsEmpty())
                if (Creature* c = ObjectAccessor::GetCreature(*fight.Boss(), _shade))
                    return c;
            Creature* boss = fight.Boss();
            Position at = boss->GetPosition();
            if (std::optional<Position> const p = PickFloor(boss->GetMap(), V(at), 4.f, 8.f, at.GetPositionZ()))
                at = *p;
            Creature* shade = SpawnPiece(fight, NPC_NIGHTMARE_SHADE, at);
            _shade = shade ? shade->GetGUID() : ObjectGuid::Empty;
            return shade;
        }

        Creature* SpawnSerpent(MutanusFight& fight)
        {
            if (!_serpent.IsEmpty())
                if (Creature* c = ObjectAccessor::GetCreature(*fight.Boss(), _serpent))
                    return c;
            Creature* boss = fight.Boss();
            Position at = BedFloor(boss->GetMap());
            if (std::optional<Position> const p = PickFloor(boss->GetMap(), kNaralexBed.XY(), Tune::kSerpentMinYd,
                Tune::kSerpentMaxYd, kMutanusStop.z))
                at = *p;
            Creature* serpent = SpawnPiece(fight, NPC_NIGHTMARE_SERPENT, at);
            if (serpent)
                serpent->CastSpell(serpent, SPELL_ECHO_GHOST, true);
            _serpent = serpent ? serpent->GetGUID() : ObjectGuid::Empty;
            return serpent;
        }

        // The set pieces' attack at their shape's landing.
        void UpdateLooks(MutanusFight& fight)
        {
            for (auto it = _looks.begin(); it != _looks.end();)
            {
                if (_now < it->at)
                {
                    ++it;
                    continue;
                }
                if (Creature* c = ObjectAccessor::GetCreature(*fight.Boss(), it->unit))
                    c->HandleEmoteCommand(EMOTE_ONESHOT_ATTACK_UNARMED);
                it = _looks.erase(it);
            }
        }

        void SetPiecesPhase(MutanusFight& fight, uint32 mask)
        {
            for (ObjectGuid const& guid : { _shade, _serpent })
                if (Creature* c = guid.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*fight.Boss(), guid))
                    c->SetPhaseMask(mask, true);
        }

        // ---- layer 2, Swallowed Whole -------------------------------------------------------------------------------

        void BeginSwallow(MutanusFight& fight, char const* why)
        {
            if (Swallowing())
                return;
            Creature* boss = fight.Boss();
            _swallow.Begin(_now);
            ++_swallows;
            // D9 (s7 #9 A): portal, thorn dream and pile gone without their stakes, him at phase mask 3, his
            // Nightmare, spills and Devour stopped, Thundercrack and Terrify in both worlds.
            fight.SetSwallowed(true, "wake-all");
            boss->SetObjectScale(_baseScale * Tune::kTrueSizeScale);
            boss->SetEmoteState(Emote(WailingCavernsMutanus::kEmoteStateJaws));
            SetPiecesPhase(fight, kPhaseBoth);
            if (Creature* disciple = FindDisciple(boss))
            {
                disciple->SetPhaseMask(kPhaseBoth, true);   // the dreamers see him hold the way
                if (disciple->IsAlive() && disciple->IsAIEnabled)
                    disciple->AI()->Talk(WailingCavernsMutanus::SAY_DISCIPLE_SWALLOWED);
            }
            uint32 pulled = 0;
            for (Player* p : fight.FightPlayers())
            {
                boss->CastSpell(p, SPELL_SWALLOW_PULL, true);
                ++pulled;
            }
            Log(fight, "swallow", Acore::StringFormat("n={} why={} players={} pull={}ms hold={}ms", _swallows, why,
                pulled, Tune::kPullMs, Tune::kHoldMs));
        }

        void UpdateSwallow(MutanusFight& fight)
        {
            if (!Swallowing())
                return;
            if (_swallow.EntryDue(_now))
                EnterDream(fight);
            if (_swallow.StepDue(_now))
                Step(fight);
            if (_swallow.phase == SwallowPhase::Swallowed)
            {
                if (_now >= _nextTakeInAt)
                {
                    _nextTakeInAt = _now + Tune::kEnterPollMs;
                    TakeIn(fight, "late");
                }
            }
            if (_swallow.OutDue(_now))
                PullOut(fight);
        }

        // The pull's end: every fight player into the dream, no time limit (rule 77: only DreamWorld phases a player).
        void EnterDream(MutanusFight& fight)
        {
            Creature* boss = fight.Boss();
            _swallow.Enter(_now);
            _nextTakeInAt = _now + Tune::kEnterPollMs;
            boss->SetEmoteState(EMOTE_ONESHOT_NONE);
            // A thorn dreamer still carries the thorn dream's limit: woken and taken in again without one.
            uint32 rewoken = 0;
            for (ObjectGuid const& guid : fight.Dream().Dreamers())
                if (Player* p = ObjectAccessor::GetPlayer(*boss, guid))
                    if (fight.Dream().Wake(boss, p, DungeonKit::DreamWake::Script))
                        ++rewoken;
            uint32 const entered = TakeIn(fight, "swallow");
            if (Creature* disciple = FindDisciple(boss))
                if (disciple->IsAlive())
                    disciple->CastSpell(disciple, SPELL_HOLD_THE_WAY, true);
            Position const bed = BedFloor(boss->GetMap());
            if (TempSummon* floor = boss->SummonCreature(NPC_DEVOURED_DREAM, bed, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kHoldMs + 2000))
            {
                floor->SetReactState(REACT_PASSIVE);
                floor->SetPhaseMask(kPhaseDream, true);
                _floor = floor->GetGUID();
            }
            Log(fight, "swallow-enter", Acore::StringFormat("entered={} rewoken={} dreamers={} floor={}", entered,
                rewoken, fight.Dream().Count(), _floor.IsEmpty() ? 0 : 1));
        }

        // Every fight player not dreaming goes in (the swallow's entry, then a battle res or a late arrival each
        // second), with the hold's clock.
        uint32 TakeIn(MutanusFight& fight, char const* why)
        {
            Creature* boss = fight.Boss();
            uint32 entered = 0;
            uint64 const left = _swallow.outAt > _now ? _swallow.outAt - _now : 0;
            for (Player* p : fight.FightPlayers())
            {
                if (DungeonKit::IsDreaming(p))
                    continue;
                if (fight.Dream().Enter(boss, p, Ms(0)) != DungeonKit::DreamEnter::Entered)
                    continue;
                ++entered;
                if (Aura* clock = boss->AddAura(SPELL_SWALLOWED_TIMER, p))
                    if (left < uint64(Tune::kHoldMs))
                    {
                        clock->SetDuration(int32(left));
                        clock->SetMaxDuration(int32(left));
                    }
                if (std::string(why) != "swallow")
                    Log(fight, "swallow-take-in", Acore::StringFormat("player={} bot={} why={}", p->GetName(),
                        IsBotPlayer(p) ? 1 : 0, why));
            }
            return entered;
        }

        // Each second: the blue ring on the bed (a Decoy: drawn, never posts; both worlds while the pull runs, the
        // dream after) and, in the dream, the undrawn burning donut outside it with the bots' strict bounds 1 yd
        // inside (drill row 10's inside=R-1).
        void Step(MutanusFight& fight)
        {
            Creature* boss = fight.Boss();
            float const r = _swallow.RadiusNow(_now);
            bool const dream = _swallow.phase == SwallowPhase::Swallowed;
            Position const bed = BedFloor(boss->GetMap());
            _safeBounds = BossMechanics::SpotBounds();
            _safeBounds.Circle(bed, r - Tune::kBoundsInsetYd, kMutanusStop.z - Tune::kBurnZToleranceYd,
                kMutanusStop.z + Tune::kBurnZToleranceYd).Strict();
            MechanicRef ring = Mechanic::Circle(boss, BossMechanics::Anchor(bed), r, Ms(Tune::kStepMs));
            MechanicHandle ringHandle;
            if (ring.IsValid())
            {
                ring.Decoy().Color(BossMechanics::Color::Blue).NoFillTimer().Tag(TAG_SAFE_RING);
                ApplyDreamSide(ring, dream ? DungeonKit::DreamSide::Dream : DungeonKit::DreamSide::Both);
                ringHandle = ring.Handle();
                Track(ringHandle, Tune::kStepMs);
            }
            MechanicHandle burnHandle;
            if (dream)
            {
                MechanicRef burn = Mechanic::Donut(boss, BossMechanics::Anchor(bed), r, Tune::kBurnOuterYd,
                    Ms(Tune::kStepMs));
                if (burn.IsValid())
                {
                    burn.Damage(Tune::kBurnPct).TankDamage(Tune::kBurnPct).School(SPELL_SCHOOL_SHADOW)
                        .Spell(SPELL_DEVOURED_FLOOR).ZTolerance(Tune::kBurnZToleranceYd).NoTelegraph()
                        .Within(_safeBounds).Tag(TAG_DEVOURED);
                    ApplyDreamSide(burn, DungeonKit::DreamSide::Dream);
                    burnHandle = burn.Handle();
                    Track(burnHandle, Tune::kStepMs);
                }
            }
            Log(fight, dream ? "devoured" : "swallow-ring", Acore::StringFormat("step={} r={:.1f} ring={} burn={} "
                "dreamers={}", _swallow.step, r, ringHandle ? 1 : 0, dream ? (burnHandle ? 1 : 0) : 0,
                fight.Dream().Count()));
        }

        // Out of time (S:1696): the Disciple pulls everyone out (50% each), Mutanus spits Naralex out, heals to 40%
        // and keeps a stack of Gorged; the fight goes on awake and the swallow comes again at 20% (RearmAbove).
        void PullOut(MutanusFight& fight)
        {
            Creature* boss = fight.Boss();
            if (Creature* disciple = FindDisciple(boss))
                if (disciple->IsAlive() && disciple->IsAIEnabled)
                    disciple->AI()->Talk(WailingCavernsMutanus::SAY_DISCIPLE_OUT_OF_TIME);
            // The hit lands while they still dream (he is in both worlds), then everyone wakes.
            uint32 hit = 0;
            for (ObjectGuid const& guid : fight.Dream().Dreamers())
            {
                Player* p = ObjectAccessor::GetPlayer(*boss, guid);
                if (!Counts(p))
                    continue;
                int32 const amount = int32(std::max<uint32>(1u, DungeonKit::RefFlatOn(boss, p, Tune::kPullOutPct)));
                boss->CastCustomSpell(p, SPELL_PULLED_OUT, &amount, nullptr, nullptr, true);
                ++hit;
            }
            fight.Dream().WakeAll(boss, DungeonKit::DreamWake::Script);
            fight.SetSwallowed(false, "out-of-time");
            float const before = boss->GetHealthPct();
            float const after = HealToPct(before);
            if (after > before)
                boss->SetHealth(boss->CountPctFromMaxHealth(int32(after)));
            DungeonKit::AddStacks(boss, SPELL_GORGED, 1, boss, Tune::kGorgedCeiling);
            ++_failed;
            EndSwallowLooks(fight);
            _swallow.End();
            Log(fight, "swallow-out", Acore::StringFormat("pulled={} hp-before={:.1f} healed-to={:.1f} gorged={} "
                "failed={}", hit, before, boss->GetHealthPct(), Gorged(fight), _failed));
        }

        // The swallow's looks undone (its end, his death, a wipe): his size, the Disciple's world and channel, the
        // void floor, the clocks, the set pieces back in the waking world, the ring and the burn cancelled.
        void EndSwallowLooks(MutanusFight& fight)
        {
            Creature* boss = fight.Boss();
            if (!boss)
                return;
            if (Swallowing())
            {
                boss->SetObjectScale(_baseScale);
                boss->SetEmoteState(EMOTE_ONESHOT_NONE);
            }
            if (Creature* disciple = FindDisciple(boss))
            {
                disciple->RemoveAurasDueToSpell(SPELL_HOLD_THE_WAY);
                if (disciple->HasUnitState(UNIT_STATE_CASTING))
                    disciple->InterruptNonMeleeSpells(false);
                if (disciple->GetPhaseMask() != kPhaseAwake)
                    disciple->SetPhaseMask(kPhaseAwake, true);
            }
            if (Creature* floor = _floor.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*boss, _floor))
                floor->DespawnOrUnsummon();
            _floor.Clear();
            for (auto const& ref : boss->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    p->RemoveAurasDueToSpell(SPELL_SWALLOWED_TIMER);
            SetPiecesPhase(fight, kPhaseAwake);
            _safeBounds = BossMechanics::SpotBounds();
        }

        // ---- `.dbtest` ----------------------------------------------------------------------------------------------

        void TakeRequests(MutanusFight& fight)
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
                    case Request::Fire:
                        if (r.echo == Echo::KillCommand)
                            SpawnShade(fight);
                        if (r.echo == Echo::Serpent)
                            SpawnSerpent(fight);
                        Fire(fight, r.echo, "test");
                        break;
                    case Request::Swallow:
                        if (Swallowing())
                            Log(fight, "test-refused", "swallow: already swallowing");
                        else
                            BeginSwallow(fight, "test");
                        break;
                    case Request::Out:
                        if (_swallow.phase == SwallowPhase::Swallowed)
                            _swallow.outAt = _now;
                        else
                            Log(fight, "test-refused", "out: nobody is swallowed");
                        break;
                }
            }
        }

        void Unregister()
        {
            std::lock_guard<std::mutex> guard(RunningLock());
            auto it = Running().find(_key);
            if (it != Running().end() && it->second == this)
                Running().erase(it);
        }

        Arena const _room;
        ObjectGuid _boss;
        RunKey _key{ 0, 0 };
        std::array<EchoRun, kEchoCount> _echoes{};
        std::vector<StormRun> _storms;
        std::vector<Look> _looks;
        std::vector<std::pair<MechanicHandle, uint64>> _handles;    // (handle, its end): cancelled at OnEnd
        SwallowClock _swallow;
        BossMechanics::SpotBounds _safeBounds;
        ObjectGuid _shade;
        ObjectGuid _serpent;
        ObjectGuid _floor;
        std::vector<TestRequest> _requests;     // under RunningLock
        std::string _state;                     // under RunningLock
        uint64 _now = 0;
        uint64 _nextTakeInAt = 0;
        uint32 _publishMs = 0;
        uint32 _kcShapes = 0;
        uint32 _swallows = 0;
        uint32 _failed = 0;
        float _baseScale = 1.f;
        bool _ended = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The stand-down (s10 U8 B): the Disciple's option after a wipe
    // ----------------------------------------------------------------------------------------------------------------

    uint32 constexpr kActionWakeAll = GOSSIP_ACTION_INFO_DEF + kActionWakeAllOffset;   // D9's kActionWakeAll
    uint32 constexpr kActionStandDown = GOSSIP_ACTION_INFO_DEF + kActionStandDownOffset;
    char constexpr kStandDownText[] = "Stand down. Wake him as before.";
    char constexpr kStandDownBox[] = "Stand down Wake Him All at Once? The next fight is the heroic Mutanus. The "
        "Fragments stay with you: you can wake him all at once again.";

    bool IsDisciple(Creature const* creature)
    {
        return creature && creature->GetEntry() == NPC_DISCIPLE && creature->GetMapId() == kMapWailingCaverns;
    }

    // Offered to `player` now (a GM's command passes bot false and its own combat state).
    bool StandDownOfferedNow(Creature const* disciple, Player const* player)
    {
        InstanceScript* instance = disciple ? WailingInstance(disciple) : nullptr;
        if (!instance || !player)
            return false;
        return StandDownOffered(DungeonKit::IsHeroicMap(disciple), instance->GetData(DATA_HARD_MODE),
            AwakeningStateOf(disciple), SlotState(instance, BOSS_MUTANUS), IsBotPlayer(player), player->IsInCombat());
    }

    // The flag off through the instance (DATA_HARD_MODE_STAND_DOWN; refused while Mutanus fights or once he is DONE).
    // True when it is off now.
    bool StandDown(Creature* disciple, Player* who, char const* how)
    {
        InstanceScript* instance = WailingInstance(disciple);
        if (!instance)
            return false;
        instance->SetData(DATA_HARD_MODE_STAND_DOWN, 1);
        bool const off = instance->GetData(DATA_HARD_MODE) == 0;
        DungeonKit::LogMechanic(kLogDungeon, kKey, "stand-down", Acore::StringFormat("player={} bot={} how={} off={} "
            "fragments={} wake-all-offered-again={}", who ? who->GetName() : "-", who && IsBotPlayer(who) ? 1 : 0, how,
            off ? 1 : 0, instance->GetData(DATA_FRAGMENT_COUNT), HardModeOfferedNow(disciple) ? 1 : 0));
        return off;
    }

    // The core's gossip hooks round D9's Disciple AI: hello runs first (true: his own hello is skipped), select runs
    // after his (he ignores an action he does not know).
    class wc_wake_all_stand_down : public AllCreatureScript
    {
    public:
        wc_wake_all_stand_down() : AllCreatureScript("wc_wake_all_stand_down") { }

        bool CanCreatureGossipHello(Player* player, Creature* creature) override
        {
            if (!IsDisciple(creature) || !StandDownOfferedNow(creature, player))
                return false;
            // D9's Waiting menu while the flag is armed (no plain "Wake him.": PlainWakeOffered), plus the stand-down.
            ClearGossipMenuFor(player);
            player->PlayerTalkClass->GetGossipMenu().SetMenuId(kGossipMenuWaiting);
            if (HardModeOfferedNow(creature))
                AddGossipItemFor(player, kGossipMenuWaiting, kGossipOptionWakeAll, GOSSIP_SENDER_MAIN, kActionWakeAll);
            AddGossipItemFor(player, GOSSIP_ICON_CHAT, std::string(kStandDownText), GOSSIP_SENDER_MAIN,
                kActionStandDown, std::string(kStandDownBox), 0, false);
            SendGossipMenuFor(player, kNpcTextWaiting, creature->GetGUID());
            return true;
        }

        bool CanCreatureGossipSelect(Player* player, Creature* creature, uint32 /*sender*/, uint32 action) override
        {
            if (!IsDisciple(creature) || action != kActionStandDown)
                return false;
            CloseGossipMenuFor(player);
            // Rule 34 / U8 B: never a bot (never shown one either), never in combat, only while it is offered.
            if (!StandDownOfferedNow(creature, player))
            {
                DungeonKit::LogMechanic(kLogDungeon, kKey, "stand-down-refused", Acore::StringFormat("player={} "
                    "bot={}", player->GetName(), IsBotPlayer(player) ? 1 : 0));
                return true;
            }
            StandDown(creature, player, "gossip");
            return true;
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest wailing wakeall <subcommand>`
    // ----------------------------------------------------------------------------------------------------------------

    char constexpr kNotRunning[] = "Wake Him All at Once is not running (an armed heroic pull of Mutanus: `.dbtest "
        "wailing hardmode arm`, then `.dbtest wailing mutanus ritual`).";

    // Queues `r` on the running package of the Mutanus near the GM; false (with an error) when none runs.
    bool Send(ChatHandler* handler, TestRequest r, char const* what)
    {
        if (!WailingCavernsTest::RequireWailingCaverns(handler))
            return false;
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_MUTANUS);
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
        handler->PSendSysMessage("wakeall: {} (queued for the next update).", what);
        return true;
    }

    bool HandleState(ChatHandler* handler)
    {
        InstanceScript* instance = WailingCavernsTest::GmInstance(handler);
        if (!instance)
            return false;
        Player* gm = handler->GetPlayer();
        Creature* disciple = gm ? FindDisciple(gm) : nullptr;
        handler->PSendSysMessage("wakeall: registered={} heroic={} flag={} fragments={} offered={} verdict={} "
            "killed={} stand-down-offered={}", WailingCavernsMutanus::MutanusHardModeRegistered() ? 1 : 0,
            gm && DungeonKit::IsHeroicMap(gm) ? 1 : 0, instance->GetData(DATA_HARD_MODE),
            instance->GetData(DATA_FRAGMENT_COUNT), instance->GetData(DATA_HARD_MODE_OFFERED),
            instance->GetData(DATA_HARD_MODE_VERDICT), instance->GetData(DATA_HARD_MODE_KILLED),
            StandDownOfferedNow(disciple, gm) ? 1 : 0);
        Creature* boss = WailingCavernsTest::FindBoss(handler, NPC_MUTANUS);
        if (!boss)
            return true;
        std::lock_guard<std::mutex> guard(RunningLock());
        auto it = Running().find({ boss->GetInstanceId(), boss->GetGUID().GetRawValue() });
        handler->PSendSysMessage("{}", it == Running().end() ? std::string(kNotRunning) : it->second->StateLocked());
        return true;
    }

    bool HandleGarden(ChatHandler* handler)
    {
        return Send(handler, { Request::Fire, Echo::Garden }, "Anacondra's garden now (echo 1)");
    }

    bool HandleStorm(ChatHandler* handler)
    {
        return Send(handler, { Request::Fire, Echo::Storm }, "Pythas's storm now (echo 2)");
    }

    bool HandleKillCommand(ChatHandler* handler)
    {
        return Send(handler, { Request::Fire, Echo::KillCommand }, "the shade's Kill Command now (echo 3)");
    }

    bool HandleStrike(ChatHandler* handler)
    {
        return Send(handler, { Request::Fire, Echo::Serpent }, "Cobrahn's serpent strike now (echo 4)");
    }

    bool HandleSwallow(ChatHandler* handler)
    {
        return Send(handler, { Request::Swallow, Echo::Garden }, "Swallowed Whole now (the 3 s pull, then 45 s)");
    }

    bool HandleOut(ChatHandler* handler)
    {
        return Send(handler, { Request::Out, Echo::Garden }, "out of time now (the pull-out, 40%, Gorged)");
    }

    // The stand-down as the Disciple's option does it (the same rule: armed, Waiting, Mutanus neither fighting nor
    // DONE, the GM out of combat).
    bool HandleStandDown(ChatHandler* handler)
    {
        if (!WailingCavernsTest::GmInstance(handler))
            return false;
        Player* gm = handler->GetPlayer();
        Creature* disciple = gm ? FindDisciple(gm) : nullptr;
        if (!StandDownOfferedNow(disciple, gm))
        {
            handler->SendErrorMessage("The stand-down is not offered now (heroic, the flag armed, the awakening "
                "Waiting, Mutanus neither fighting nor dead, you out of combat).");
            return false;
        }
        bool const off = StandDown(disciple, gm, "gm");
        handler->PSendSysMessage("wakeall standdown: flag {}.", off ? "off (the next pull is plain heroic)"
            : "still armed (refused by the instance)");
        return off;
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "state",   HandleState,       SEC_GAMEMASTER, Console::No },
            { "garden",  HandleGarden,      SEC_GAMEMASTER, Console::No },
            { "storm",   HandleStorm,       SEC_GAMEMASTER, Console::No },
            { "kc",      HandleKillCommand, SEC_GAMEMASTER, Console::No },
            { "strike",  HandleStrike,      SEC_GAMEMASTER, Console::No },
            { "swallow", HandleSwallow,     SEC_GAMEMASTER, Console::No },
            { "out",     HandleOut,         SEC_GAMEMASTER, Console::No },
            { "standdown", HandleStandDown, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_mutanus_hard_mode()
{
    // The package for every armed pull (D9 asks only at a heroic pull with the flag armed; heroic checked again here.
    // D9 sets its own hard mode answer only after this returns, so that is not read here).
    WailingCavernsMutanus::RegisterMutanusHardMode([](MutanusFight& fight) -> std::unique_ptr<MutanusHardMode>
    {
        if (!fight.Boss() || !fight.Heroic())
            return nullptr;
        return std::make_unique<WakeHimAllAtOnce>(fight);
    });
    // The stand-down's gossip hooks on the Disciple (s10 U8 B).
    new wc_wake_all_stand_down();
    // "mutanus" is D9's key; the hard mode's own is "wakeall" (WailingCavernsRework.h kBossKeys).
    WailingCavernsTest::RegisterBoss("wakeall", TestCommands());
}

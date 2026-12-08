/*
 * mod-dungeon-bosses, Dire Maul D13: Guard Slip'kik's move for Da Court (HenchmanMoves.h MOVE_SLIPKIK_WEB; the hard
 * mode's round 2 "Da Traps and da Drinks" beats 1 to 9 and the final round's beats 3, 4 and 11; docs/dungeons/
 * dire-maul-3-north.md HM11, north doc 1426-1570 and 1687; handoff section 3.5 D13 / D15H). Pure numbers and the
 * triangle rules: SlipkikLogic.h (namespace Court, SpringsOnPath). Registered from AddSC_boss_guard_slipkik_rework
 * (boss_guard_slipkik_rework.cpp) through RegisterSlipkikCourtMove().
 *
 * D15H's call (HenchmanMoveArgs): `owner` casts, registers and summons (the yielded Slip'kik at his post on the
 * circle's edge, or a stand-in; it must be able to hit players: hostile to them for the round, D15H's knight setup, as
 * for Mol'dar's and Kreeg's moves); `anchor` is the circle's middle; `targets` the players the triangles are thrown
 * round, in order (empty: a living player within 50 yd of the middle not yet picked by this run, at random); `track`
 * keeps the handles on D15H's fight. `beat`:
 *   - Court::kBeatFinalRound (3, the final round's beat 3): two triangles, on beats 3 and 4, sprung on beat 11.
 *   - anything else (round 2's beat 1): three triangles, on beats 1, 2 and 3, sprung on beat 9.
 * Both return Court::kSpringMs (20 s: eight 2.5 s beats from the call to the spring).
 *
 *   each triangle  three Ice Traps of 4 yd, 8 yd round the picked player's spot (pulled in so every trap's circle is
 *                  inside the 35 yd circle; turned so it keeps clear of the traps already down), each joined to the
 *                  last by a 1 yd wire, the third to the first (a closed triangle: "stay out of the triangles"). The
 *                  traps arm after 2 s (registry Mines, tag 626: 90%, the tank too, and the 6 s root 218142); the wires
 *                  show from the throw and go live as the traps arm (persistent judge Lines, tag 627, the bots' keep
 *                  out). A player who crosses a live wire (on foot, thrown by Kreeg's stomp, dragged by the King's
 *                  Yank) springs its two traps on themselves: one 90% hit (218165) and the root; both traps and their
 *                  wires are gone. A trap can be taken apart: a human's 3 s use of an armed trap (218158, the kit's job
 *                  object; bots never do it, ruling 105) removes it and its wires (no Trap Parts at court).
 *   the call       one beat before the spring the owner yells "Watch your feet. Heh." and every trap still standing
 *                  shows an 8 yd circle (tag 628, 2.5 s warning).
 *   the spring     every trap still standing goes off: 8 yd round each, 90% (218164), the tank included. Everything the
 *                  run made is gone.
 *
 * Everything the move starts dies with it: the traps' objects despawn at the spring (or by their own timer), the
 * registry handles go to `track` and are canceled at the spring, the timeline runs on the owner's event queue (gone
 * with the owner). SlipkikCourtCancel(owner) ends a run early (a wipe, the round's end; a shared-file request for its
 * declaration in HenchmanMoves.h). A run is kept by (instance, owner) (rule 62). It reads no other wing's state
 * (ruling 12) and no flag at all. With hardMode false the hits use his own fight's Ice Trap numbers (30% / 40%).
 *
 * Mirrored code (AGENTS.md credit rule): none.
 */

#include "BossMechanics.h"
#include "Creature.h"
#include "DireMaulKit.h"
#include "DireMaulRework.h"
#include "DungeonKit.h"
#include "DungeonKitObjectJobs.h"
#include "GameObject.h"
#include "HenchmanMoves.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "SlipkikLogic.h"
#include "StringFormat.h"
#include <algorithm>
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

using namespace DireMaulSlipkik;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DireMaulHenchmen::HenchmanMoveArgs;

// Exports (declarations: a shared-file request for HenchmanMoves.h in the D13 report).
void RegisterSlipkikCourtMove();
void SlipkikCourtCancel(Creature* owner);

namespace
{
    char constexpr kCourtKey[] = "slipkik-court";
    char constexpr kCallLine[] = "Watch your feet. Heh.";      // creature_text 14323 group 3 (a stand-in may lack it)
    float constexpr kZBandYd = 10.f;
    float constexpr kWireTouchYd = Tune::kWireWidthYd / 2.f;

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    void Log(Creature const* owner, char const* mechanic, std::string const& detail)
    {
        DungeonKit::LogMechanic(DireMaulRework::kLogDungeon, kCourtKey, mechanic, Acore::StringFormat("{} owner={}",
            detail, owner ? owner->GetEntry() : 0));
    }

    float FloorZ(Creature const* owner, Vec2 p, float nearZ)
    {
        float const z = owner->GetMap()->GetHeight(owner->GetPhaseMask(), p.x, p.y, nearZ + 5.f, true, 15.f);
        return z > INVALID_HEIGHT + 1.f && std::fabs(z - nearZ) <= 8.f ? z : nearZ;
    }

    // ---- one run's state (shared by its timed events; all on the owner's event queue) -----------------------------

    struct WebTrap
    {
        uint32 id = 0;
        Vec2 at;
        float z = 0.f;
        ObjectGuid go;
        MechanicHandle mine;
        MechanicHandle sprung;      // the last beat's 8 yd circle (from the call)
        uint32 job = 0;             // the disarm job (0: none open)
        bool armed = false;
        bool gone = false;
    };

    struct WebWire
    {
        uint32 id = 0;
        uint32 a = 0;
        uint32 b = 0;
        MechanicHandle line;
        bool gone = false;
    };

    struct WebRun
    {
        ObjectGuid owner;
        Vec2 middle;
        float z = 0.f;
        bool hardMode = true;
        uint32 triangles = 0;
        uint32 beat = 0;
        std::vector<ObjectGuid> targets;
        std::vector<ObjectGuid> picked;
        std::vector<WebTrap> traps;
        std::vector<WebWire> wires;
        DungeonKit::ObjectJobs jobs;
        std::map<ObjectGuid, Vec2> last;
        std::shared_ptr<std::vector<uint32>> tripped = std::make_shared<std::vector<uint32>>();
        std::function<void(MechanicHandle)> track;
        BossMechanics::SpotBounds bounds;
        uint32 nextTrap = 1;
        uint32 nextWire = 1;
        uint32 elapsedMs = 0;
        uint32 wiresCrossed = 0;
        uint32 disarmed = 0;
        uint32 stepped = 0;
        bool over = false;
    };

    // Rule 62: runs keyed by map instance and owner.
    using RunKey = std::pair<uint32, ObjectGuid>;

    std::mutex& RunsLock()
    {
        static std::mutex lock;
        return lock;
    }

    std::map<RunKey, std::weak_ptr<WebRun>>& Runs()
    {
        static std::map<RunKey, std::weak_ptr<WebRun>> runs;
        return runs;
    }

    RunKey KeyOf(Creature const* owner)
    {
        return { owner->GetInstanceId(), owner->GetGUID() };
    }

    void Track(WebRun& run, MechanicHandle h)
    {
        if (h && run.track)
            run.track(h);
    }

    WebTrap* FindTrap(WebRun& run, uint32 id)
    {
        for (WebTrap& t : run.traps)
            if (t.id == id)
                return &t;
        return nullptr;
    }

    std::vector<Player*> CourtPlayers(Creature* owner, WebRun const& run)
    {
        std::vector<Player*> out;
        for (auto const& ref : owner->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && player->GetExactDist2d(run.middle.x, run.middle.y) <= Court::kReachYd
                && std::fabs(player->GetPositionZ() - run.z) <= kZBandYd)
                out.push_back(player);
        }
        return out;
    }

    // A trap leaves the floor: its mine, its last-beat circle, its object, its job and every wire on it go.
    void RemoveTrap(Creature* owner, WebRun& run, WebTrap& trap, char const* how)
    {
        if (trap.gone)
            return;
        trap.gone = true;
        if (trap.mine)
            Mechanic::Cancel(owner, trap.mine);
        if (trap.sprung)
            Mechanic::Cancel(owner, trap.sprung);
        trap.mine = {};
        trap.sprung = {};
        if (trap.job)
            run.jobs.Close(owner, trap.job);
        trap.job = 0;
        if (GameObject* go = trap.go.IsEmpty() ? nullptr : owner->GetMap()->GetGameObject(trap.go))
            go->DespawnOrUnsummon();
        trap.go.Clear();
        for (WebWire& wire : run.wires)
            if (!wire.gone && (wire.a == trap.id || wire.b == trap.id))
            {
                wire.gone = true;
                if (wire.line)
                    Mechanic::Cancel(owner, wire.line);
                wire.line = {};
            }
        Log(owner, "court-trap-gone", Acore::StringFormat("trap={} how={}", trap.id, how));
    }

    // A live wire crossed by `player`: its two traps are sprung on them (one 90% hit and the root), both gone.
    void SpringWire(Creature* owner, WebRun& run, WebWire& wire, Player* player)
    {
        if (wire.gone)
            return;
        float const pct = run.hardMode ? Court::kWirePct : Tune::kIcePct(DungeonKit::IsHeroicMap(owner));
        int32 const amount = int32(DungeonKit::RefFlatOn(owner, player, pct));
        owner->CastCustomSpell(player, SPELL_COURT_WIRE_HIT, &amount, nullptr, nullptr, true);
        owner->AddAura(SPELL_ICE_ROOT, player);
        ++run.wiresCrossed;
        uint32 const a = wire.a;
        uint32 const b = wire.b;
        if (WebTrap* t = FindTrap(run, a))
            RemoveTrap(owner, run, *t, "wire");
        if (WebTrap* t = FindTrap(run, b))
            RemoveTrap(owner, run, *t, "wire");
        Log(owner, "court-wire", Acore::StringFormat("wire={} traps={}+{} player={} pct={:.0f}", wire.id, a, b,
            player->GetName(), pct));
    }

    // Every poll: the mines that went off, the disarms, the wires crossed since the last poll.
    void Poll(Creature* owner, std::shared_ptr<WebRun> const& run)
    {
        if (run->over || !owner->IsInWorld())
            return;
        run->elapsedMs += Tune::kPollMs;
        // Mines set off (queued by their OnResolve: never touch the registry inside its callback, rule 11).
        std::vector<uint32> tripped;
        tripped.swap(*run->tripped);
        for (uint32 id : tripped)
            if (WebTrap* t = FindTrap(*run, id))
            {
                t->mine = {};   // resolved: the registry dropped it
                ++run->stepped;
                RemoveTrap(owner, *run, *t, "stepped");
            }
        run->jobs.Update(owner, Tune::kPollMs);

        // The wires: a step (or a throw, or a drag) from the last poll's spot to now that crosses a live wire.
        std::vector<TrapOnFloor> none;
        std::vector<WireOnFloor> live;
        for (WebWire const& w : run->wires)
        {
            if (w.gone)
                continue;
            WebTrap const* a = FindTrap(*run, w.a);
            WebTrap const* b = FindTrap(*run, w.b);
            if (!a || !b || a->gone || b->gone || !a->armed || !b->armed)
                continue;
            live.push_back({ w.id, w.a, w.b, a->at, b->at, true });
        }
        std::vector<Player*> const players = CourtPlayers(owner, *run);
        // F-1e (R-1-N Minor 10): a player not counted this poll (dead, gone) loses the last spot, so a return is never
        // judged as one step from the old spot across live wires.
        for (auto it = run->last.begin(); it != run->last.end();)
        {
            bool const seen = std::any_of(players.begin(), players.end(),
                [&it](Player const* p) { return p->GetGUID() == it->first; });
            it = seen ? std::next(it) : run->last.erase(it);
        }
        for (Player* player : players)
        {
            Vec2 const now = DungeonKit::PlaneOf(player);
            auto it = run->last.find(player->GetGUID());
            Vec2 const from = it == run->last.end() ? now : it->second;
            run->last[player->GetGUID()] = now;
            if (live.empty())
                continue;
            PathSprings const springs = SpringsOnPath(from, now, none, live, Tune::kTrapRadiusYd, kWireTouchYd);
            if (springs.wires.empty())
                continue;
            for (WebWire& w : run->wires)
                if (w.id == springs.wires.front())
                {
                    SpringWire(owner, *run, w, player);
                    break;
                }
            // One wire a poll a player: the next poll sees the rest (their traps are likely gone with this one).
            live.erase(std::remove_if(live.begin(), live.end(), [&run](WireOnFloor const& w)
            {
                for (WebWire const& x : run->wires)
                    if (x.id == w.id)
                        return x.gone;
                return true;
            }), live.end());
        }

        if (run->elapsedMs + Tune::kPollMs > Court::kSpringMs)
            return;
        std::weak_ptr<WebRun> weak = run;
        owner->m_Events.AddEventAtOffset([owner, weak]()
        {
            if (std::shared_ptr<WebRun> r = weak.lock())
                Poll(owner, r);
        }, Ms(Tune::kPollMs));
    }

    // The triangle's center: round the beat's target, else a court player this run has not picked yet.
    Player* PickTriangleTarget(Creature* owner, WebRun& run, uint32 k)
    {
        if (!run.targets.empty())
        {
            for (std::size_t i = 0; i < run.targets.size(); ++i)
            {
                ObjectGuid const guid = run.targets[(k + i) % run.targets.size()];
                if (Player* player = ObjectAccessor::GetPlayer(*owner, guid))
                    if (CountsAsPlayer(player) && player->GetMap() == owner->GetMap())
                        return player;
            }
        }
        std::vector<Player*> fresh;
        std::vector<Player*> all = CourtPlayers(owner, run);
        for (Player* player : all)
            if (std::find(run.picked.begin(), run.picked.end(), player->GetGUID()) == run.picked.end())
                fresh.push_back(player);
        std::vector<Player*> const& pool = fresh.empty() ? all : fresh;
        if (pool.empty())
            return nullptr;
        return pool[urand(0, uint32(pool.size() - 1))];
    }

    void ThrowTriangle(Creature* owner, std::shared_ptr<WebRun> const& run, uint32 k)
    {
        if (run->over || !owner->IsInWorld())
            return;
        Player* target = PickTriangleTarget(owner, *run, k);
        Vec2 const want = target ? DungeonKit::PlaneOf(target) : run->middle;
        if (target)
            run->picked.push_back(target->GetGUID());
        std::vector<Vec2> down;
        for (WebTrap const& t : run->traps)
            if (!t.gone)
                down.push_back(t.at);
        Vec2 center = Court::ClampCenter(run->middle, want);
        float rotation = frand(0.f, kTwoPi);
        bool fits = Court::TriangleFits(center, rotation, down);
        for (uint32 i = 0; i < Court::kPlacementTries && !fits; ++i)
        {
            rotation = frand(0.f, kTwoPi);
            // Every other try also slides the center a little toward the middle.
            if (i % 2)
            {
                float const d = DungeonKit::Distance(run->middle, center);
                if (d > 2.f)
                    center = DungeonKit::Advance(run->middle, DungeonKit::BearingTo(run->middle, center), d - 2.f);
            }
            fits = Court::TriangleFits(center, rotation, down);
        }

        float const heroicPct = Tune::kIcePct(DungeonKit::IsHeroicMap(owner));
        float const pct = run->hardMode ? Court::kTrapPct : heroicPct;
        uint32 const lifeMs = Court::kSpringMs - std::min(Court::kSpringMs, Court::ThrowAtMs(k));
        std::array<Vec2, 3> const points = Court::TrianglePoints(center, rotation);
        std::array<uint32, 3> ids{};
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            WebTrap trap;
            trap.id = run->nextTrap++;
            trap.at = points[i];
            trap.z = FloorZ(owner, points[i], run->z);
            if (GameObject* go = owner->SummonGameObject(TrapObjectOf(TrapKind::Ice), trap.at.x, trap.at.y, trap.z,
                frand(0.f, kTwoPi), 0.f, 0.f, 0.f, 0.f, Court::kObjectLifeSec))
                trap.go = go->GetGUID();
            Position const pos(trap.at.x, trap.at.y, trap.z, 0.f);
            MechanicRef ref = Mechanic::Mine(owner, pos, Court::kTrapRadiusYd, Ms(Court::kArmMs),
                Ms(Tune::kTrapGraceMs));
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_COURT_TRAP_HIT).Rider(SPELL_ICE_ROOT)
                .Color(BossMechanics::Color::Blue).Within(run->bounds).Tag(kTagCourtTrap);
            std::weak_ptr<std::vector<uint32>> queue = run->tripped;
            uint32 const id = trap.id;
            ref.OnResolve([queue, id](BossMechanics::ResolveResult const& r)
            {
                if (r.fizzled)
                    return;
                if (std::shared_ptr<std::vector<uint32>> q = queue.lock())
                    q->push_back(id);
            });
            trap.mine = ref.Handle();
            Track(*run, trap.mine);
            ids[i] = trap.id;
            run->traps.push_back(trap);
        }
        for (auto const& [ia, ib] : Court::TriangleWires())
        {
            WebTrap const* a = FindTrap(*run, ids[ia]);
            WebTrap const* b = FindTrap(*run, ids[ib]);
            if (!a || !b)
                continue;
            WebWire wire;
            wire.id = run->nextWire++;
            wire.a = a->id;
            wire.b = b->id;
            MechanicRef ref = Mechanic::Line(owner, BossMechanics::Anchor(Position(a->at.x, a->at.y, a->z, 0.f)),
                BossMechanics::Anchor(Position(b->at.x, b->at.y, b->z, 0.f)), Tune::kWireWidthYd, Ms(Court::kArmMs));
            ref.Persistent(Ms(std::max<uint32>(lifeMs, Court::kArmMs + Tune::kWireTickMs) - Court::kArmMs),
                Ms(Tune::kWireTickMs)).NoFillTimer().Color(BossMechanics::Color::White).Within(run->bounds)
                .Tag(kTagCourtWire);
            wire.line = ref.Handle();
            Track(*run, wire.line);
            run->wires.push_back(wire);
        }
        owner->CastSpell(owner, SPELL_TRAP_THROW_LOOK, true);

        // The traps arm: their wires go live and a human may take them apart.
        std::weak_ptr<WebRun> weak = run;
        owner->m_Events.AddEventAtOffset([owner, weak, ids]()
        {
            std::shared_ptr<WebRun> r = weak.lock();
            if (!r || r->over || !owner->IsInWorld())
                return;
            for (uint32 id : ids)
            {
                WebTrap* t = FindTrap(*r, id);
                if (!t || t->gone)
                    continue;
                t->armed = true;
                GameObject* go = t->go.IsEmpty() ? nullptr : owner->GetMap()->GetGameObject(t->go);
                if (!go)
                    continue;
                DungeonKit::ObjectJobSpec spec;
                spec.useSpell = SPELL_DISARM;
                spec.doneAura = SPELL_DISARMED;
                spec.useRangeYd = Tune::kDisarmRangeYd;
                spec.anchorEntry = 0;          // ruling 105: bots never take a trap apart
                spec.dungeon = DireMaulRework::kLogDungeon;
                spec.boss = kCourtKey;
                spec.name = "disarm";
                std::weak_ptr<WebRun> inner = r;
                spec.onDone = [owner, inner, id](Player* taker, GameObject* /*object*/)
                {
                    std::shared_ptr<WebRun> rr = inner.lock();
                    if (!rr || rr->over)
                        return;
                    if (WebTrap* trap = FindTrap(*rr, id))
                    {
                        trap->job = 0;  // closed by the job itself
                        ++rr->disarmed;
                        RemoveTrap(owner, *rr, *trap, "disarmed");
                        Log(owner, "court-disarm", Acore::StringFormat("trap={} by={}", id,
                            taker ? taker->GetName() : "-"));
                    }
                };
                t->job = r->jobs.Open(owner, go, std::move(spec));
            }
        }, Ms(Court::kArmMs));

        Log(owner, "court-triangle", Acore::StringFormat("k={} target={} center=({:.1f}, {:.1f}) fits={} pct={:.0f}",
            k, target ? target->GetName() : "-", center.x, center.y, fits ? 1 : 0, pct));
    }

    // One beat before the spring: the call and the 8 yd circles on every trap still standing.
    void Call(Creature* owner, std::shared_ptr<WebRun> const& run)
    {
        if (run->over || !owner->IsInWorld())
            return;
        owner->Yell(kCallLine, LANG_UNIVERSAL);
        float const pct = run->hardMode ? Court::kSprungPct : Tune::kIcePct(DungeonKit::IsHeroicMap(owner));
        uint32 standing = 0;
        for (WebTrap& t : run->traps)
        {
            if (t.gone)
                continue;
            MechanicRef ref = Mechanic::Circle(owner, BossMechanics::Anchor(Position(t.at.x, t.at.y, t.z, 0.f)),
                Court::kSprungRadiusYd, Ms(Court::kSpringMs - Court::kCallMs));
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_COURT_SPRUNG_HIT).Within(run->bounds).Tag(kTagCourtSprung);
            t.sprung = ref.Handle();
            Track(*run, t.sprung);
            ++standing;
        }
        Log(owner, "court-call", Acore::StringFormat("standing={} pct={:.0f}", standing, pct));
    }

    // Everything the run made goes (the last beat's circles resolve on their own; `keepSprung` leaves them).
    void EndRun(Creature* owner, WebRun& run, bool keepSprung, char const* why)
    {
        if (run.over)
            return;
        run.over = true;
        uint32 standing = 0;
        for (WebTrap& t : run.traps)
        {
            if (t.gone)
                continue;
            ++standing;
            if (keepSprung)
                t.sprung = {};  // the registry resolves and drops it
            RemoveTrap(owner, run, t, why);
        }
        for (WebWire& w : run.wires)
            if (!w.gone && w.line)
            {
                Mechanic::Cancel(owner, w.line);
                w.line = {};
                w.gone = true;
            }
        run.jobs.Clear(owner);
        {
            std::lock_guard<std::mutex> guard(RunsLock());
            Runs().erase(KeyOf(owner));
        }
        Log(owner, "court-web-end", Acore::StringFormat("why={} traps={} sprung-standing={} stepped={} "
            "wires-crossed={} disarmed={} hardmode={}", why, run.traps.size(), standing, run.stepped, run.wiresCrossed,
            run.disarmed, run.hardMode ? 1 : 0));
    }

    uint32 SlipkikWeb(HenchmanMoveArgs const& args)
    {
        Creature* owner = args.owner;
        if (!owner || !owner->IsInWorld() || !owner->GetMap())
            return 0;
        SlipkikCourtCancel(owner);      // a new web on the same owner ends the old one first

        auto run = std::make_shared<WebRun>();
        run->owner = owner->GetGUID();
        run->middle = { args.anchor.GetPositionX(), args.anchor.GetPositionY() };
        run->z = args.anchor.GetPositionZ();
        run->hardMode = args.hardMode;
        run->beat = args.beat;
        run->triangles = Court::TrianglesFor(args.beat);
        run->targets = args.targets;
        run->track = args.track;
        BossMechanics::SpotBounds::Area area;
        area.center = args.anchor;
        area.radius = Court::kCircleRadiusYd - 1.f;
        area.zMin = run->z - kZBandYd;
        area.zMax = run->z + kZBandYd;
        run->bounds.areas.push_back(area);
        {
            std::lock_guard<std::mutex> guard(RunsLock());
            Runs()[KeyOf(owner)] = run;
        }

        ThrowTriangle(owner, run, 0);
        for (uint32 k = 1; k < run->triangles; ++k)
            owner->m_Events.AddEventAtOffset([owner, run, k]()
            {
                ThrowTriangle(owner, run, k);
            }, Ms(Court::ThrowAtMs(k)));
        owner->m_Events.AddEventAtOffset([owner, run]()
        {
            Call(owner, run);
        }, Ms(Court::kCallMs));
        owner->m_Events.AddEventAtOffset([owner, run]()
        {
            EndRun(owner, *run, true, "sprung");
        }, Ms(Court::kSpringMs));
        Poll(owner, run);

        Log(owner, "court-web", Acore::StringFormat("beat={} triangles={} hardmode={} targets={} spring={}ms",
            args.beat, run->triangles, args.hardMode ? 1 : 0, args.targets.size(), Court::kSpringMs));
        return Court::kSpringMs;
    }
}

void SlipkikCourtCancel(Creature* owner)
{
    if (!owner)
        return;
    std::shared_ptr<WebRun> run;
    {
        std::lock_guard<std::mutex> guard(RunsLock());
        auto it = Runs().find(KeyOf(owner));
        if (it == Runs().end())
            return;
        run = it->second.lock();
        if (!run)
        {
            Runs().erase(it);
            return;
        }
    }
    if (owner->IsInWorld())
        EndRun(owner, *run, false, "canceled");
}

// From AddSC_boss_guard_slipkik_rework (boss_guard_slipkik_rework.cpp declares it).
void RegisterSlipkikCourtMove()
{
    DireMaulHenchmen::RegisterHenchmanMove(DireMaulHenchmen::MOVE_SLIPKIK_WEB, SlipkikWeb);
}

/*
 * mod-dungeon-bosses, Blackfathom Deeps D3: Lady Sarevess (4831), the naga sea witch whose Cold Arrows plant
 * lightning rods where players stand and whose Forked Lightning runs through them. Moved by the S0 rev to the island's
 * main body (kSarevessSpot, ruling 2); her two Sea Witches hidden (section 7 #18). Build spec
 * docs/dungeons/blackfathom-deeps-rework.md "Lady Sarevess" (S:472-606, Build spec 579-606), rulings 20-25; handoff
 * section 3.5 D3 digest, 3.6, 3.8, 3.9 row 4, section 10. Bound by apps/dbc-tools
 * source/npcs/blackfathom_deeps/lady_sarevess.py; pure rules LadySarevessLogic.h
 * (tests/blackfathom_deeps_lady_sarevess_test.cpp).
 *
 *   A 20 s cycle from the pull (Tune): the mark at 3 s, the arrows at 6 s, the cast at 10 s, the strike at 13 s.
 *   SA1 Cold Arrows: 3 marked (heroic 5), the tank included, for 3 s (a timer debuff); a registry Spread of 8 yd on
 *       them (tag 940): anyone else within 8 yd of a landing takes 20% / 40% Frost, Chilled (50% slow, Magic, 6 s /
 *       until dispelled) and Weakened. At the landing each marked player takes 10% / 15% Frost (a script hit, not
 *       avoidable) and a Lightning Rod (301930) stands at their feet.
 *   SA2 Forked Lightning: a 3 s bar (copy of 8435's look, must land, never kickable) and the boss emote; 3 yd lines
 *       drawn for the whole cast: her to the nearest rod, then normal that rod to each other rod (tag 942), heroic
 *       every node to every other (943; 944 for a line with a tornado end, live length). On a line at the strike: 45%
 *       / 80% Nature and Weakened, one line hit a strike (the 1 s Struck rider). The thunder: 8% / 10% Nature to
 *       everyone in the fight (a script hit). The rods shatter at the strike.
 *   SA3 heroic Tornado: two (301931) at the pull and one more every second cycle (no cap in the design; ceiling 8,
 *       logged), roaming floor points within 30 yd of her at 4 yd a second. A 4 yd registry Circle on each (tag 945):
 *       40% Nature, a 1.5 s knock up and Weakened, once per 2 s per player. Each tornado is a fork node.
 *   Bots: the Spread, the lines and the circles are the registry's, their spots on the island's floor less its pool
 *   (SarevessFloorArena, R-1 ruling 3 A; the tornadoes roam the same floor); the dispel list holds Chilled (normal
 *   priority 1, heroic 2); no interrupt list, no kill order (the rods and tornadoes are not attackable).
 *
 * Every firing logs one INFO line "blackfathom-deeps-build sarevess <mechanic> hp=<pct> t=<s> ..."; `.dbtest bfd
 * sarevess info|state|arrows|fork|tornado` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI rows of 4831, Shoot, Forked Lightning, Frost
 * Nova and Slow, are dropped by the S0 rev and replaced here; the two stock yells are reused by group).
 */

#include "ArenaGuard.h"
#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsShared.h"
#include "BlackfathomDeepsTestCommand.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFields.h"
#include "LadySarevessLogic.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace LadySarevess;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using LadySarevess::kKey;

namespace
{
    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The Forked Lightning bar (must land: InterruptFlags 0; rule 86: the kit's latch).
    constexpr DungeonKit::BarSpec kForkBar{ .spell = SPELL_SA_FORK_CAST, .tag = TAG_SA_FORK_BAR,
        .name = "forked-lightning" };

    // The rod's floor under a landing (RodZ, R-1-A n-1): the ground under the player, a tossed one too (up to 8 yd
    // below); a swimmer's own height (the water's surface, never the pool's or the lake's bed). Swimming is the
    // engine's liquid read, not Player::IsInWater (the client's swim flag, never set for a playerbot; RF-1 RF-n2).
    float LandingZ(Player const* p)
    {
        float const z = p->GetPositionZ();
        float const ground = p->GetMapHeight(p->GetPositionX(), p->GetPositionY(), z + 2.f);
        bool const swimming = (p->GetLiquidData().Status & MAP_LIQUID_STATUS_SWIMMING) != 0;
        return RodZ(z, ground, ground > INVALID_HEIGHT, swimming);
    }

    // The bots' hard bounds on every shape of hers (R-1-A m-1, R-1 ruling 3 A): the island's floor less its pool.
    BossMechanics::SpotBounds IslandFloorBounds()
    {
        return BoundsOf(SarevessFloorArena());
    }
}

struct boss_lady_sarevess_rework : public BossAI
{
    explicit boss_lady_sarevess_rework(Creature* creature)
        : BossAI(creature, SLOT_SAREVESS), _arena(ArenaFor(SLOT_SAREVESS), LeashOptions(kKey)),
        _room(SarevessFloorArena())
    {
    }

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

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup();      // a `.dbtest` firing out of combat may have left something behind
        _fightMs = 0;
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_SAREVESS;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        Talk(YELL_SA_AGGRO);
        _cycleDue = 0;      // cycle 0 starts on the first tick (heroic: the two tornadoes at the pull)
        OnBossPull(me, kKey);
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
        Talk(YELL_SA_DEATH);
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("cycles={} volleys={} rods={} casts={} "
            "lines={} links={} tornadoes={} killer={}", _cycle, _volleys, _rodsPlanted, _casts, _linesDrawn,
            _linksDrawn, _tornadoesSummoned, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        uint32 const entry = summon->GetEntry();
        if (entry != NPC_SA_ROD && entry != NPC_SA_TORNADO)
        {
            BossAI::JustSummoned(summon);
            return;
        }
        // W15: the helpers live in their own SummonSet only (Cleanup despawns them); never zoned into combat.
        summon->SetReactState(REACT_PASSIVE);
        if (entry == NPC_SA_ROD)
            _rods.Add(summon);
        else
            _tornadoes.Add(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        _rods.Remove(guid);
        if (_tornadoes.Remove(guid))
        {
            auto const it = _tornadoZones.find(guid);
            if (it != _tornadoZones.end())
            {
                Mechanic::Cancel(me, it->second);
                _tornadoZones.erase(it);
            }
            _roamAt.erase(guid);
        }
        BossAI::SummonedCreatureDespawn(summon);
    }

    void OnSpellCast(SpellInfo const* spell) override
    {
        BossAI::OnSpellCast(spell);
        if (auto r = _bars.OnSpellCast(me, spell))
            OnBarEnded(*r);
    }

    void OnSpellFailed(SpellInfo const* spell) override
    {
        BossAI::OnSpellFailed(spell);
        if (auto r = _bars.OnSpellFailed(me, spell))
            OnBarEnded(*r);
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))     // every tick, before any gate (rule 86, W14)
            OnBarEnded(*r);

        if (_fightMs >= _cycleDue)
            StartCycle();
        if (_markDue && _fightMs >= *_markDue)
            Mark();
        if (_landDue && _fightMs >= *_landDue)
            Land();
        if (_strikeDue && _fightMs >= *_strikeDue)
            Strike();

        _roamMs += diff;
        if (_roamMs >= Tune::kRoamCheckMs)
        {
            _roamMs = 0;
            Roam();
        }

        if (_bars.Busy(me))
            return;     // she stands still for the cast
        if (_castDue && _fightMs >= *_castDue)
            StartCast();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The cycle
    // ----------------------------------------------------------------------------------------------------------------

    void StartCycle()
    {
        uint32 const k = _cycle++;
        _cycleDue = CycleStart(_cycle);
        if (_castDue)
            Log("cast-skipped", Acore::StringFormat("cycle={} (the last cycle's bar never started)", k - 1));
        _markDue = MarkAt(k);
        _castDue = CastAt(k);
        _castDeadline = CastDeadline(k);
        if (_heroic)
            EnsureTornadoes(k);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SA1 Cold Arrows
    // ----------------------------------------------------------------------------------------------------------------

    // The mark: 3 (heroic 5) random players, the tank included (rule 93), each with a 3 s timer debuff and the
    // registry's 8 yd Spread on them (the burst's damage, Chilled and Weakened; the carrier is never hit by its own).
    bool Mark()
    {
        _markDue.reset();
        std::vector<Player*> const players = FightPlayers();
        uint32 const want = MarkCount(_heroic, uint32(players.size()));
        std::vector<Player*> const picks = DungeonKit::PickPlayers(me, RandomPlayerRule(), want);
        if (picks.empty())
        {
            Log("arrows-none", "nobody to mark (the volley is skipped)");
            return false;
        }
        if (_spread)
            Mechanic::Cancel(me, _spread);
        _spread = MechanicHandle();
        _marked.clear();
        GuidSet targets;
        std::string names;
        for (Player* p : picks)
        {
            me->CastSpell(p, SPELL_SA_MARK, true);
            targets.insert(p->GetGUID());
            _marked.push_back(p->GetGUID());
            names += Acore::StringFormat("{}{}{}", names.empty() ? "" : ",", p->GetName(),
                p == me->GetVictim() ? "(tank)" : "");
        }
        float const burst = Tune::kBurstPct(_heroic);
        MechanicRef ref = Mechanic::Spread(me, Tune::kArrowRadiusYd, Ms(Tune::kMarkMs));
        if (ref.IsValid())
        {
            ref.Targets(targets).Damage(burst).TankDamage(burst).Spell(SPELL_SA_BURST).Rider(ChilledSpell())
                .Weakened().Within(IslandFloorBounds()).Tag(TAG_SA_ARROWS);
            _spread = ref.Handle();
        }
        _landDue = _fightMs + Tune::kMarkMs;
        ++_volleys;
        Log("arrows", Acore::StringFormat("n={} of={} targets={} burst={:.0f} own={:.0f} spread={} tag={}",
            picks.size(), want, names, burst, Tune::kOwnPct(_heroic), _spread ? 1 : 0, uint32(TAG_SA_ARROWS)));
        return true;
    }

    // The landing: each marked player takes the own hit and a rod stands at their feet (a dead or departed mark
    // plants nothing).
    void Land()
    {
        _landDue.reset();
        _spread = MechanicHandle();     // resolved at its own timer (the registry): nothing left to withdraw
        uint32 planted = 0;
        uint32 missed = 0;
        for (ObjectGuid const& guid : _marked)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!CountsAsPlayer(p) || !p->IsInMap(me))
            {
                ++missed;
                continue;
            }
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, Tune::kOwnPct(_heroic)));
            me->CastCustomSpell(p, SPELL_SA_ARROW, &amount, nullptr, nullptr, true);
            if (PlantRod(p))
                ++planted;
        }
        _marked.clear();
        _rodsPlanted += planted;
        Log("rods", Acore::StringFormat("planted={} missed={} standing={}", planted, missed, _rods.CountAlive(me)));
    }

    bool PlantRod(Player* p)
    {
        Position const at(p->GetPositionX(), p->GetPositionY(), LandingZ(p), frand(0.f, 2.f * float(M_PI)));
        return me->SummonCreature(NPC_SA_ROD, at, TEMPSUMMON_TIMED_DESPAWN, Tune::kRodLifeMs) != nullptr;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SA2 Forked Lightning
    // ----------------------------------------------------------------------------------------------------------------

    void StartCast()
    {
        if (_fightMs > _castDeadline)
        {
            _castDue.reset();
            Log("cast-skipped", "the bar could not start before the cycle's deadline");
            return;
        }
        DungeonKit::BarStart const start = _bars.Start(me, nullptr, kForkBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _castDue = _fightMs + DungeonKit::BarLatch::RetryMs(kForkBar);
            return;
        }
        _castDue.reset();
        ++_casts;
        Talk(EMOTE_SA_FORK);
        DrawFork();
        _strikeDue = _fightMs + Tune::kCastMs;
    }

    // A lost bar (rule 86): the lines are the registry's and strike on their own timer; nothing to redo.
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != TAG_SA_FORK_BAR || r.Landed())
            return;
        Log("bar-ended", Acore::StringFormat("end={} (the lines strike anyway)", uint32(r.end)));
    }

    // The fork's lines, drawn for the whole cast (registry Zones; Line from a point or a unit to a point or a unit).
    void DrawFork()
    {
        std::vector<Creature*> const rods = _rods.Alive(me);
        std::vector<Creature*> const tornadoes = _heroic ? _tornadoes.Alive(me) : std::vector<Creature*>();
        std::vector<Vec2> rodAt;
        std::vector<Vec2> tornadoAt;
        for (Creature* c : rods)
            rodAt.push_back(DungeonKit::PlaneOf(c));
        for (Creature* c : tornadoes)
            tornadoAt.push_back(DungeonKit::PlaneOf(c));
        std::optional<std::size_t> const trunk = TrunkNode(DungeonKit::PlaneOf(me), rodAt, tornadoAt);
        std::vector<Edge> const edges = ForkEdges(rods.size(), tornadoes.size(), trunk, _heroic);

        auto nodeUnit = [&](int i) -> Creature*
        {
            if (i == kHer)
                return me;
            return std::size_t(i) < rods.size() ? rods[i] : tornadoes[std::size_t(i) - rods.size()];
        };
        auto anchorOf = [&](int i) -> BossMechanics::Anchor
        {
            if (i == kHer || std::size_t(i) < rods.size())
                return BossMechanics::Anchor(nodeUnit(i)->GetPosition());   // she stands still for the cast
            return BossMechanics::Anchor(nodeUnit(i));                       // a tornado: the line follows it
        };

        float const pct = Tune::kLinePct(_heroic);
        BossMechanics::Eligibility notStruck;
        notStruck.excludeAuras = { SPELL_SA_STRUCK };
        uint32 drawn = 0;
        uint32 links = 0;
        uint32 skipped = 0;
        for (Edge const& e : edges)
        {
            if (nodeUnit(e.a)->GetExactDist2d(nodeUnit(e.b)) < Tune::kLineMinYd)
            {
                ++skipped;
                continue;
            }
            bool const link = IsLink(e, rods.size());
            MechanicRef ref = Mechanic::Line(me, anchorOf(e.a), anchorOf(e.b), Tune::kLineWidthYd, Ms(Tune::kCastMs));
            if (!ref.IsValid())
            {
                ++skipped;
                continue;
            }
            ref.Damage(pct).TankDamage(pct).Spell(SPELL_SA_FORK_LINE).Rider(SPELL_SA_STRUCK).Weakened()
                .Eligible(notStruck).Within(IslandFloorBounds())
                .Tag(link ? TAG_SA_LINK : (_heroic ? TAG_SA_FORK_H : TAG_SA_FORK));
            if (link)
                ref.LiveLength();
            _lines.push_back(ref.Handle());
            ++drawn;
            links += link ? 1 : 0;
        }
        _linesDrawn += drawn;
        _linksDrawn += links;
        float const trunkYd = trunk ? me->GetExactDist2d(nodeUnit(int(*trunk))) : 0.f;
        Log("fork", Acore::StringFormat("rods={} tornadoes={} lines={} links={} skipped={} expected={} trunk={:.1f} "
            "pct={:.0f} tag={}", rods.size(), tornadoes.size(), drawn, links, skipped,
            LineCount(uint32(rods.size()), uint32(tornadoes.size()), _heroic), trunkYd, pct,
            uint32(_heroic ? TAG_SA_FORK_H : TAG_SA_FORK)));
    }

    // The strike: the thunder to everyone in the fight, and the rods shatter (the lines hit by the registry).
    void Strike()
    {
        _strikeDue.reset();
        _lines.clear();     // resolved at their own timer
        float const pct = Tune::kThunderPct(_heroic);
        std::vector<Player*> const players = FightPlayers();
        for (Player* p : players)
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, pct));
            me->CastCustomSpell(p, SPELL_SA_THUNDER, &amount, nullptr, nullptr, true);
        }
        std::vector<Creature*> const rods = _rods.Alive(me);
        for (Creature* rod : rods)
            rod->CastSpell(rod, SPELL_SA_ROD_SHATTER, true);
        _rods.DespawnAll(me, Ms(Tune::kShatterDespawnMs));
        Log("strike", Acore::StringFormat("thunder={} pct={:.0f} shattered={}", players.size(), pct, rods.size()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // SA3 heroic Tornado
    // ----------------------------------------------------------------------------------------------------------------

    void EnsureTornadoes(uint32 cycle)
    {
        bool capped = false;
        uint32 const want = TornadoesFor(cycle, &capped);
        if (capped && !_ceilingLogged)
        {
            _ceilingLogged = true;
            Log("tornado-ceiling", Acore::StringFormat("want={} ceiling={} (rule 48: a technical ceiling)",
                TornadoesWanted(cycle), Tune::kTornadoCeiling));
        }
        uint32 alive = _tornadoes.CountAlive(me);
        while (alive < want && SummonTornado())
            ++alive;
    }

    Creature* SummonTornado()
    {
        Position const at = TornadoSpot(me->GetPosition());
        Creature* t = me->SummonCreature(NPC_SA_TORNADO, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!t)
        {
            Log("tornado-failed", "the summon was refused");
            return nullptr;
        }
        t->SetWalk(false);
        t->SetSpeed(MOVE_RUN, Tune::kTornadoRunRate, true);     // the bots read the drift from the run speed
        t->CastSpell(t, SPELL_SA_TORNADO_LOOK, true);
        BossMechanics::Eligibility notTossed;
        notTossed.excludeAuras = { SPELL_SA_TORNADO_TOSS };
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(t), Tune::kTornadoRadiusYd,
            Ms(Tune::kTornadoWarnMs));
        if (ref.IsValid())
        {
            ref.Persistent(Ms(Tune::kTornadoLifeMs), Ms(Tune::kTornadoTickMs)).Damage(Tune::kTornadoPct)
                .TankDamage(Tune::kTornadoPct).Spell(SPELL_SA_TORNADO_HIT).Rider(SPELL_SA_TORNADO_TOSS).Weakened()
                .Eligible(notTossed).Within(IslandFloorBounds()).Tag(TAG_SA_TORNADO);
            _tornadoZones[t->GetGUID()] = ref.Handle();
        }
        _roamAt[t->GetGUID()] = _fightMs + Tune::kTornadoWarnMs;
        ++_tornadoesSummoned;
        Log("tornado", Acore::StringFormat("n={} alive={} at=({:.1f}, {:.1f}) zone={} tag={}", _tornadoesSummoned,
            _tornadoes.CountAlive(me), at.GetPositionX(), at.GetPositionY(), _tornadoZones.count(t->GetGUID()),
            uint32(TAG_SA_TORNADO)));
        return t;
    }

    // Each tornado walks to a fresh floor point within 30 yd of her, away from the others' aims, and picks the next
    // when it gets there.
    void Roam()
    {
        if (!_heroic && _tornadoes.Empty())
            return;
        std::vector<Creature*> const tornadoes = _tornadoes.Alive(me);
        for (Creature* t : tornadoes)
        {
            auto it = _roamAt.find(t->GetGUID());
            if (it != _roamAt.end() && _fightMs < it->second)
                continue;
            Position const to = TornadoSpot(t->GetPosition());
            float const yd = t->GetExactDist2d(to.GetPositionX(), to.GetPositionY());
            t->GetMotionMaster()->MovePoint(0, to, FORCED_MOVEMENT_NONE, Tune::kTornadoSpeedYdS);
            _aims[t->GetGUID()] = { to.GetPositionX(), to.GetPositionY() };
            _roamAt[t->GetGUID()] = _fightMs + uint64(yd / Tune::kTornadoSpeedYdS * 1000.f) + Tune::kRoamCheckMs;
        }
    }

    // A dry floor point within 30 yd of her (never the island's pool), away from the other tornadoes' aims.
    Position TornadoSpot(Position const& from)
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = DungeonKit::PlaneOf(me);
        rules.minRange = 0.f;
        rules.maxRange = Tune::kTornadoRoamYd;
        for (auto const& [guid, aim] : _aims)
            rules.awayFrom.push_back(aim);
        rules.minFromAway = Tune::kTornadoMinApartYd;
        DungeonKit::FloorProbe probe;
        probe.z = me->GetPositionZ();
        for (uint32 attempt = 0; attempt < 4; ++attempt)
        {
            std::optional<Position> const spot = DungeonKit::PickFloorSpot(me, &_room, rules, probe);
            if (spot && !me->GetMap()->IsInWater(me->GetPhaseMask(), spot->GetPositionX(), spot->GetPositionY(),
                spot->GetPositionZ(), 2.f))
                return *spot;
        }
        return from;    // nothing dry found: stay (the next check tries again)
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest bfd sarevess` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Arrows,
        Fork,
        Tornado,
    };

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "Lady Sarevess must be in combat.";
        switch (mechanic)
        {
            case TestMechanic::Arrows:
                if (_landDue)
                    return "A volley is already in the air.";
                if (!Mark())
                    return "Nobody to mark.";
                break;
            case TestMechanic::Fork:
                if (_bars.Busy(me) || _strikeDue)
                    return "A cast is already under way.";
                _castDeadline = _fightMs + Tune::kCastMs;
                _castDue = _fightMs;
                StartCast();
                if (!_strikeDue)
                    return "The bar could not start (busy or locked); it retries on its own.";
                break;
            case TestMechanic::Tornado:
                if (!SummonTornado())
                    return "The summon failed.";
                break;
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        auto due = [this](std::optional<uint64> const& t)
        {
            return t ? Acore::StringFormat("{:.1f}s", *t > _fightMs ? double(*t - _fightMs) / 1000.0 : 0.0)
                : std::string("-");
        };
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} cycle={} next-cycle={:.1f}s mark={} land={} cast={} "
            "strike={} marked={} rods={} tornadoes={} zones={} lines={} bar={} volleys={} casts={} drawn={} links={}",
            _fightMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(), _cycle,
            _cycleDue > _fightMs ? double(_cycleDue - _fightMs) / 1000.0 : 0.0, due(_markDue), due(_landDue),
            due(_castDue), due(_strikeDue), _marked.size(), _rods.CountAlive(me), _tornadoes.CountAlive(me),
            _tornadoZones.size(), _lines.size(), _bars.Busy(me) ? 1 : 0, _volleys, _casts, _linesDrawn, _linksDrawn);
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    uint32 ChilledSpell() const { return _heroic ? SPELL_SA_CHILLED_H : SPELL_SA_CHILLED; }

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

    // The bots: Chilled is the dispel (rewarded on normal, expected on heroic: it never fades). No interrupt list (the
    // bar is the fight), no targets (rods and tornadoes cannot be attacked).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.dispels.emplace_back(ChilledSpell(), uint8(_heroic ? 2 : 1));
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        if (_spread)
            Mechanic::Cancel(me, _spread);
        _spread = MechanicHandle();
        for (MechanicHandle const& h : _lines)
            if (h)
                Mechanic::Cancel(me, h);
        _lines.clear();
        std::map<ObjectGuid, MechanicHandle> zones;
        zones.swap(_tornadoZones);
        for (auto const& [guid, h] : zones)
            if (h)
                Mechanic::Cancel(me, h);
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _rods.DespawnAll(me);           // W15: the set is swapped out before the first despawn
        _tornadoes.DespawnAll(me);
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    for (uint32 spell : { uint32(SPELL_SA_MARK), uint32(SPELL_SA_CHILLED), uint32(SPELL_SA_CHILLED_H),
                        uint32(SPELL_SA_STRUCK), uint32(SPELL_SA_TORNADO_TOSS) })
                        p->RemoveAurasDueToSpell(spell);
        _marked.clear();
        _roamAt.clear();
        _aims.clear();
        _markDue.reset();
        _landDue.reset();
        _castDue.reset();
        _strikeDue.reset();
        _cycleDue = 0;
        _castDeadline = 0;
        _cycle = 0;
        _roamMs = 0;
        _volleys = 0;
        _rodsPlanted = 0;
        _casts = 0;
        _linesDrawn = 0;
        _linksDrawn = 0;
        _tornadoesSummoned = 0;
        _ceilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _room;                  // the tornadoes' floor (SarevessFloorArena: no pool)
    BlackfathomDeepsShared::SummonSet _rods;        // W15
    BlackfathomDeepsShared::SummonSet _tornadoes;   // W15
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    MechanicHandle _spread;
    std::vector<MechanicHandle> _lines;
    std::map<ObjectGuid, MechanicHandle> _tornadoZones;
    std::map<ObjectGuid, uint64> _roamAt;           // a tornado's next aim time
    std::map<ObjectGuid, Vec2> _aims;               // each tornado's current aim (the others keep away from it)
    std::vector<ObjectGuid> _marked;
    std::optional<uint64> _markDue;
    std::optional<uint64> _landDue;
    std::optional<uint64> _castDue;
    std::optional<uint64> _strikeDue;
    uint64 _fightMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _cycleDue = 0;
    uint64 _castDeadline = 0;
    uint32 _cycle = 0;                              // cycles started
    uint32 _roamMs = 0;
    uint32 _volleys = 0;
    uint32 _rodsPlanted = 0;
    uint32 _casts = 0;
    uint32 _linesDrawn = 0;
    uint32 _linksDrawn = 0;
    uint32 _tornadoesSummoned = 0;
    bool _heroic = false;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd sarevess <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_lady_sarevess_rework* FindSarevessAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_SAREVESS);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_lady_sarevess_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Lady Sarevess is not running boss_lady_sarevess_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_lady_sarevess_rework::TestMechanic mechanic, char const* what)
    {
        boss_lady_sarevess_rework* ai = FindSarevessAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Lady Sarevess: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_SAREVESS, SLOT_SAREVESS);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_lady_sarevess_rework* ai = FindSarevessAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Lady Sarevess: {}", ai->TestState());
        return true;
    }

    bool HandleArrows(ChatHandler* handler)
    {
        return Fire(handler, boss_lady_sarevess_rework::TestMechanic::Arrows,
            "Cold Arrows (SA1: a volley now; rods land in 3 s)");
    }

    bool HandleFork(ChatHandler* handler)
    {
        return Fire(handler, boss_lady_sarevess_rework::TestMechanic::Fork,
            "Forked Lightning (SA2: the bar now, through the standing rods and tornadoes)");
    }

    bool HandleTornado(ChatHandler* handler)
    {
        return Fire(handler, boss_lady_sarevess_rework::TestMechanic::Tornado,
            "a Tornado (SA3: one more, on any difficulty)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "arrows",  HandleArrows,  SEC_GAMEMASTER, Console::No },
            { "fork",    HandleFork,    SEC_GAMEMASTER, Console::No },
            { "tornado", HandleTornado, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_lady_sarevess_rework()
{
    RegisterDungeonReworkCreatureAI(boss_lady_sarevess_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}

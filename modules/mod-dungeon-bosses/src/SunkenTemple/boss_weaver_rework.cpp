/*
 * mod-dungeon-bosses, Sunken Temple D2: Weaver (5720), from the stub WP-S0 pre-wired (handoff section 3.2). Build spec
 * docs/dungeons/sunken-temple-rework.md S:598-756 (Build spec 741), handoff section 3.5 D2 digest; the pure half (ids,
 * Tune, the rotation, the Lance's shares and helpers, the throw's length, the emote, the summary) is WeaverLogic.h.
 *
 *   slot      SLOT_WEAVER; ScriptName boss_weaver_rework (bound by source/npcs/sunken_temple/weaver.py)
 *   numbers   SunkenTempleRework::Health::kWeaver (section 3.6; HealthModifier::kWeaver)
 *   spells    kSpellsWeaver 223680-223693; creatures 302130 (the pool's look), 302131 (the Fate Stalker)
 *   notes     the ring's end boss (LFG 341, last_encounter 487); spawn 239021 moved by the S0 rev to kWeaverSpot (phase
 *             1, no path, no formation); her room is WeaverArena; immunity -325 kept (no kick, no dispel)
 *
 * The fight (normal / heroic; WeaverLogic.h has the numbers):
 *   Bound Fates   at the pull and every 15 s: one pair (heroic two pairs and a free player), a debuff on both and the
 *                 thread (a Fate Stalker kept on one of them channels SV 7859 at the other). The boss emote names them.
 *   The casts     at 3 and 9 s of each thread, Spit, Lance, Buffet in turn (heroic: both pairs at once, the second
 *                 pair the next spell). The bar is the kit's BarLatch (rule 86), never kickable; each cast's circles
 *                 are registered at its start (the target's at the bar's end, the partner's echo 2 s later), and the
 *                 script's own landings (the carrier's 15%, the pools, the Lance's shares) run on the same clock. A bar
 *                 that ends without landing takes its circles and landings with it (rule 13).
 *   Acid Spit     two 5 yd Spreads (tag 1430), 40% / 50% + Weakened to the others inside; the carrier 15%; a 4 yd pool
 *                 where each carrier stood, in one ZoneSet (tag 1431, 5% a second, 45 s / the fight, heroic ceiling
 *                 40).
 *   Dream Lance   the emote; two count-1 helper Soaks (tag 1432; a heroic crossed helper's tag 1434 with a
 *                 ClaimWindow) on the target and then the partner, helpers = everyone but the pair (heroic: the free
 *                 player first and the other pair's target for the echo; with nobody free the other pair's target
 *                 first and its partner for the echo), Lanced barred, one claim a bot. The target is the pair member
 *                 not Lanced at the landing (ruling #10 A). The landing splits 50% among everyone within 5 yd (alone
 *                 50% / 75%), x6 on a Lanced player, then Lanced (5 s) on everyone hit.
 *   Wing Buffet   two 8 yd Spreads (tag 1433), 40% / 50% + Weakened; everyone hit is thrown 15 yd away from that
 *                 circle's carrier along the hall (ruling #5 A: BuffetThrowBearing, toward the center line; S0's
 *                 ThrowFrom, cut short of a wall), in the next UpdateAI (RB-64); the carrier takes 15% and stays.
 *                 Each echo's circle (Spit, Buffet) is registered with the first, so it shows from the cast's start
 *                 (more warning than the spec's "fills over the next 2 sec", GA-n4: kept on purpose).
 *   Lines         the aggro yell, the Lance emote, "One thread, pulled twice." when a player dies Lanced, the death
 *                 yell (creature_text 5720, the D2 rev); the Bound Fates emote is built here (two names).
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock SmartAI of 5720 (Wing Flap, Acid Breath, the phase
 * flip, the call for help) and its one condition are dropped by the D2 rev and replaced here.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "InstanceScript.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "SunkenTempleRework.h"
#include "SunkenTempleShared.h"
#include "SunkenTempleTestCommand.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include "WeaverLogic.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace SunkenTempleRework;
using namespace Weaver;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using Weaver::kKey;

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

    // The bars (rule 86: the kit's latch). None is kickable: her immunity set -325 keeps INTERRUPT and SILENCE, and
    // the circles are the warning.
    constexpr DungeonKit::BarSpec kSpitBar{ .spell = SPELL_SPIT_BAR, .tag = TAG_BAR_SPIT, .name = "spit",
        .kickable = false };
    constexpr DungeonKit::BarSpec kLanceBar{ .spell = SPELL_LANCE_BAR, .tag = TAG_BAR_LANCE, .name = "lance",
        .kickable = false };
    constexpr DungeonKit::BarSpec kBuffetBar{ .spell = SPELL_BUFFET_BAR, .tag = TAG_BAR_BUFFET, .name = "buffet",
        .kickable = false };

    DungeonKit::BarSpec const& BarSpecFor(Cast c)
    {
        return c == Cast::Lance ? kLanceBar : (c == Cast::Spit ? kSpitBar : kBuffetBar);
    }
}

struct boss_weaver_rework : public BossAI
{
    explicit boss_weaver_rework(Creature* creature)
        : BossAI(creature, SLOT_WEAVER), _arena(ArenaFor(SLOT_WEAVER), LeashOptions(kKey)),
        _bounds(FloorBounds(SLOT_WEAVER)), _floor(FloorPolygon(SLOT_WEAVER))
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
    void Reset() override
    {
        _Reset();
        _bars.Cancel(me);
        Cleanup();
        _bars.Reset();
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
        _c = Counters{};
        _fighting = true;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_WEAVER;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        OnBossPull(me, kKey);
        RegisterPools();
        Talk(YELL_WV_AGGRO);
        Bind("pull");
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        _bars.Cancel(me);
        EndFight("evade");
        Cleanup();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(YELL_WV_DEATH);
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("killer={}",
            killer ? killer->GetName() : "none"));
        EndFight("death");
        _bars.Reset();
        Cleanup();
        BossAI::JustDied(killer);
    }

    // A player who dies Lanced (her Lance's second share, or anything of hers while Lanced): the line.
    void KilledUnit(Unit* victim) override
    {
        Player* player = victim ? victim->ToPlayer() : nullptr;
        if (!player || !IsLanced(player->GetGUID()))
            return;
        ++_c.lancedDeaths;
        Log("lanced-death", Acore::StringFormat("player={}", player->GetName()));
        if (_fightMs >= _lancedYellAt)
        {
            _lancedYellAt = _fightMs + Tune::kLancedMs;
            Talk(YELL_WV_LANCED_DEATH);
        }
    }

    // The looks live in their own sets (Cleanup despawns them); never zoned into combat.
    void JustSummoned(Creature* summon) override
    {
        switch (summon->GetEntry())
        {
            case NPC_ACID_POOL:
            case NPC_FATE_STALKER:
                summon->SetReactState(REACT_PASSIVE);
                _looks.Add(summon);
                return;
            default:
                BossAI::JustSummoned(summon);
                return;
        }
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        switch (summon->GetEntry())
        {
            case NPC_ACID_POOL:
            case NPC_FATE_STALKER:
                _looks.Remove(summon->GetGUID());
                return;
            default:
                BossAI::SummonedCreatureDespawn(summon);
                return;
        }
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
        SunkenTempleRework::NoAssist(me);   // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))       // rule 86: every tick, before any gate
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        HandleThrows();
        UpdateLandings();
        UpdateThreads(diff);
        PrunePools();
        if (_fightMs - _threadAt >= Tune::kThreadMs)
            Bind("timer");
        else if (CastDue(uint32(_fightMs - _threadAt), _castsDone) && !_pairs.empty())
            StartCast(std::nullopt, "timer");

        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest sunk weaver`
    // ----------------------------------------------------------------------------------------------------------------
    bool HeroicNumbers() const { return _heroic; }

    std::string TestBind()
    {
        if (!me->IsEngaged())
            return "Weaver is not in combat: pull her first (Bound Fates picks the fight's players).";
        return Bind("test") ? "" : "no pair: fewer than two players in the fight.";
    }

    std::string TestCast(Cast c)
    {
        if (!me->IsEngaged())
            return "Weaver is not in combat: pull her first (her casts land on a bound pair).";
        if (_pairs.empty() && !Bind("test"))
            return "no pair: fewer than two players in the fight.";
        if (_bars.Busy(me))
            return "a cast is already running.";
        return StartCast(c, "test") ? "" : "the cast did not start (no living pair, or the bar was busy).";
    }

    std::string TestState() const
    {
        std::string pairs;
        for (Pair const& p : _pairs)
            pairs += Acore::StringFormat("{}[{}+{}]", pairs.empty() ? "" : " ", p.aName, p.bName);
        return Acore::StringFormat("t={}s heroic={} pairs={} thread at={}s casts={} next cast={} pools={} landings={} "
            "lanced={} | {}", _fightMs / 1000, _heroic ? 1 : 0, pairs.empty() ? "none" : pairs, _threadAt / 1000,
            _castsDone, CastName(CastFor(_castIndex)), _pools.size(), _landings.size(), _lancedUntil.size(),
            SummaryLine(_c));
    }

private:
    struct Pair
    {
        ObjectGuid a;
        ObjectGuid b;
        std::string aName;
        std::string bName;
        ObjectGuid stalker;                 // the thread's Fate Stalker, kept on `a`
    };

    struct Landing
    {
        uint32 castId = 0;
        uint64 at = 0;
        Cast kind = Cast::Spit;
        ObjectGuid on;                      // the circle's carrier
        ObjectGuid partner;                 // the echo's carrier (empty on the echo itself)
        bool echo = false;
    };

    struct CastRecord
    {
        uint32 id = 0;
        uint64 doneAt = 0;                  // its last landing
        std::vector<MechanicHandle> handles;
    };

    struct Picked
    {
        Pair const* pair = nullptr;
        Cast kind = Cast::Spit;
        Player* target = nullptr;
        Player* partner = nullptr;
    };

    struct Pool
    {
        uint32 circle = 0;
        ObjectGuid look;
        uint64 expireAt = 0;                // 0: the fight
    };

    void Log(char const* what, std::string const& detail) const
    {
        LogFiring(me, kKey, what, uint32(_fightMs), detail);
    }

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (ThreatReference const* ref : me->GetThreatMgr().GetUnsortedThreatList())
        {
            Unit* unit = ref->GetVictim();
            Player* player = unit ? unit->ToPlayer() : nullptr;
            if (CountsAsPlayer(player) && player->IsInMap(me) && me->IsWithinDist2d(player, Tune::kFightRangeYd))
                out.push_back(player);
        }
        return out;
    }

    Player* FightPlayer(ObjectGuid guid) const
    {
        if (guid.IsEmpty())
            return nullptr;
        Player* p = ObjectAccessor::GetPlayer(*me, guid);
        return CountsAsPlayer(p) && p->IsInMap(me) ? p : nullptr;
    }

    bool IsLanced(ObjectGuid guid) const
    {
        return IsLanced(guid, _fightMs);
    }

    // Lanced at fight time `atMs` (the script's clock; ruling #10 A reads it at a Lance's landing).
    bool IsLanced(ObjectGuid guid, uint64 atMs) const
    {
        auto it = _lancedUntil.find(guid);
        return it != _lancedUntil.end() && it->second > atMs;
    }

    // ---- Bound Fates -----------------------------------------------------------------------------------------------

    // A new thread: the old one's debuffs and thread go, then one pair (heroic two and a free player) from the fight's
    // players, the tank included (rule 16). Normal prefers players other than the last pair when four or more fight
    // (RB-70); heroic binds as it falls (one player in five is bound twice running, S:704).
    bool Bind(char const* why)
    {
        Unbind();
        _threadAt = _fightMs;
        _castsDone = 0;
        std::vector<Player*> players = FightPlayers();
        Acore::Containers::RandomShuffle(players);
        uint32 const count = PairsFor(uint32(players.size()), _heroic);
        if (!_heroic && count == 1 && players.size() >= 4)
            std::stable_partition(players.begin(), players.end(), [this](Player* p)
            {
                return std::find(_lastBound.begin(), _lastBound.end(), p->GetGUID()) == _lastBound.end();
            });
        _lastBound.clear();
        if (!count)
        {
            Log("bind-none", Acore::StringFormat("why={} players={}", why, players.size()));
            return false;
        }

        std::vector<std::pair<std::string, std::string>> names;
        for (uint32 i = 0; i < count; ++i)
        {
            Player* a = players[2 * i];
            Player* b = players[2 * i + 1];
            Pair p;
            p.a = a->GetGUID();
            p.b = b->GetGUID();
            p.aName = a->GetName();
            p.bName = b->GetName();
            me->CastSpell(a, SPELL_BOUND_FATES, true);
            me->CastSpell(b, SPELL_BOUND_FATES, true);
            if (Creature* s = me->SummonCreature(NPC_FATE_STALKER, a->GetPosition(), TEMPSUMMON_TIMED_DESPAWN,
                Tune::kThreadMs + 500))
            {
                s->CastSpell(b, SPELL_FATE_THREAD, true);
                p.stalker = s->GetGUID();
            }
            _lastBound.push_back(p.a);
            _lastBound.push_back(p.b);
            names.emplace_back(p.aName, p.bName);
            _pairs.push_back(std::move(p));
        }
        _free = (_heroic && count == 2 && players.size() >= 5) ? players[4]->GetGUID() : ObjectGuid::Empty;
        ++_c.threads;
        _c.pairs += count;
        me->TextEmote(BindEmote(names), nullptr, true);
        std::string who;
        for (Pair const& p : _pairs)
            who += Acore::StringFormat("{}{}+{}", who.empty() ? "" : ",", p.aName, p.bName);
        Log("bound-fates", Acore::StringFormat("why={} thread={} pairs={} free={} tag={}", why, _c.threads, who,
            _free.IsEmpty() ? "none" : FreeName(), uint32(TAG_BOUND)));
        return true;
    }

    std::string FreeName() const
    {
        Player* p = FightPlayer(_free);
        return p ? p->GetName() : "gone";
    }

    // The thread ends: the debuffs and the stalkers go. Landings already scheduled still land (the echo is a timer).
    void Unbind()
    {
        for (Pair const& p : _pairs)
        {
            for (ObjectGuid g : { p.a, p.b })
                if (Player* player = ObjectAccessor::GetPlayer(*me, g))
                    player->RemoveAurasDueToSpell(SPELL_BOUND_FATES, me->GetGUID());
            if (Creature* s = ObjectAccessor::GetCreature(*me, p.stalker))
                s->DespawnOrUnsummon();
        }
        _pairs.clear();
        _free = ObjectGuid::Empty;
    }

    // The thread's stalker stays on its first player (KT-ST's stand-in rule: a snap past 1 yd, 250 ms poll); a dead
    // or gone player ends that thread's look (the casts still pick the living one).
    void UpdateThreads(uint32 diff)
    {
        if (_snapMs > diff)
        {
            _snapMs -= diff;
            return;
        }
        _snapMs = Tune::kThreadSnapMs;
        for (Pair& p : _pairs)
        {
            Creature* s = ObjectAccessor::GetCreature(*me, p.stalker);
            if (!s)
                continue;
            Player* a = FightPlayer(p.a);
            if (!a || !FightPlayer(p.b))
            {
                s->DespawnOrUnsummon();
                p.stalker = ObjectGuid::Empty;
                continue;
            }
            if (s->GetExactDist(a) > Tune::kThreadSnapYd)
                s->NearTeleportTo(a->GetPositionX(), a->GetPositionY(), a->GetPositionZ(), a->GetOrientation());
        }
    }

    // ---- the casts -------------------------------------------------------------------------------------------------

    // The thread's next cast (or `forced`, a `.dbtest` firing): each living pair gets its spell; the bar shows the
    // Lance's when one is a Lance. Busy or locked: try again next tick (nothing advances).
    bool StartCast(std::optional<Cast> forced, char const* why)
    {
        std::vector<Picked> plan;
        for (uint32 i = 0; i < _pairs.size(); ++i)
        {
            Pair const& p = _pairs[i];
            if (!FightPlayer(p.a) && !FightPlayer(p.b))
                continue;
            plan.push_back(PickFor(p, forced ? *forced : CastFor(_castIndex, i)));
        }
        if (plan.empty())
        {
            ++_castsDone;           // nobody left to cast on: the slot passes
            ++_castIndex;
            Log("cast-none", Acore::StringFormat("why={} the bound players are gone", why));
            return false;
        }
        Cast const bar = BarFor(plan[0].kind, plan.size() > 1 ? plan[1].kind : plan[0].kind, plan.size() > 1);
        DungeonKit::BarStart const started = _bars.Start(me, nullptr, BarSpecFor(bar));
        if (started == DungeonKit::BarStart::Busy || started == DungeonKit::BarStart::Locked)
            return false;
        if (started == DungeonKit::BarStart::Refused)
            Log("bar-refused", Acore::StringFormat("cast={} (the circles still land)", CastName(bar)));

        CastRecord rec;
        rec.id = ++_castSerial;
        std::string detail;
        for (Picked const& pick : plan)
        {
            Picked const* other = nullptr;
            for (Picked const& q : plan)
                if (&q != &pick)
                    other = &q;
            detail += Acore::StringFormat("{}{}", detail.empty() ? "" : " ", RegisterCast(rec, pick, other));
        }
        if (started == DungeonKit::BarStart::Started)
            _barCast = rec.id;
        if (bar == Cast::Lance || std::any_of(plan.begin(), plan.end(), [](Picked const& e)
            { return e.kind == Cast::Lance; }))
            Talk(EMOTE_WV_LANCE);
        _records.push_back(std::move(rec));
        ++_castsDone;
        ++_castIndex;
        Log("cast", Acore::StringFormat("why={} n={} bar={} {}", why, _castIndex, CastName(bar), detail));
        return true;
    }

    // One pair's target (one of the pair at random; the living one when the other is gone; a Lance's the member not
    // Lanced at its landing, ruling #10 A) and the partner for the echo. Every pair is picked before any registers,
    // so a crossed Lance knows the other pair's target (GA-m4).
    Picked PickFor(Pair const& pair, Cast kind)
    {
        Picked out;
        out.pair = &pair;
        out.kind = kind;
        Player* a = FightPlayer(pair.a);
        Player* b = FightPlayer(pair.b);
        bool onA = a && !b;
        if (a && b)
        {
            bool const random = urand(0, 1) == 0;
            uint64 const lands = _fightMs + CastMs(kind);
            onA = kind == Cast::Lance ? LanceOnFirst(IsLanced(pair.a, lands), IsLanced(pair.b, lands), random) : random;
        }
        out.target = onA ? a : b;
        out.partner = onA ? b : a;
        return out;
    }

    // One pair's spell: on the picked target, the echo on the partner. The circles are registered now (the target's
    // at the bar's end, the echo 2 s later); the script's landings are queued on the fight clock.
    std::string RegisterCast(CastRecord& rec, Picked const& pick, Picked const* other)
    {
        Pair const& pair = *pick.pair;
        Cast const kind = pick.kind;
        Player* target = pick.target;
        Player* partner = pick.partner;
        uint32 const warn = CastMs(kind);
        uint32 const echoWarn = EchoWarnMs(kind);

        switch (kind)
        {
            case Cast::Spit:
                ++_c.spits;
                Track(rec, SpitSpread(target, warn));
                if (partner)
                    Track(rec, SpitSpread(partner, echoWarn));
                break;
            case Cast::Buffet:
                ++_c.buffets;
                Track(rec, BuffetSpread(target, warn));
                if (partner)
                    Track(rec, BuffetSpread(partner, echoWarn));
                break;
            case Cast::Lance:
            {
                ++_c.lances;
                std::vector<uint64> fight;
                for (Player* p : FightPlayers())
                    fight.push_back(p->GetGUID().GetRawValue());
                uint64 const otherTarget = other && other->target ? other->target->GetGUID().GetRawValue() : 0;
                uint64 const otherPartner = other && other->partner ? other->partner->GetGUID().GetRawValue() : 0;
                LanceCarriers const helpers = LanceCarriersFor(fight, pair.a.GetRawValue(), pair.b.GetRawValue(),
                    otherTarget, otherPartner, other ? other->kind : Cast::Spit, _free.GetRawValue(), _heroic);
                Track(rec, LanceSoak(target, helpers.first, warn, helpers.firstLeadMs));
                if (partner)
                    Track(rec, LanceSoak(partner, helpers.echo, echoWarn, helpers.echoLeadMs));
                Beam(me->GetPosition(), target, warn);
                break;
            }
        }

        Landing first;
        first.castId = rec.id;
        first.at = _fightMs + warn;
        first.kind = kind;
        first.on = target->GetGUID();
        first.partner = partner ? partner->GetGUID() : ObjectGuid::Empty;
        _landings.push_back(first);
        rec.doneAt = std::max<uint64>(rec.doneAt, first.at);
        if (partner)
        {
            Landing echo = first;
            echo.at = _fightMs + echoWarn;
            echo.on = partner->GetGUID();
            echo.partner = ObjectGuid::Empty;
            echo.echo = true;
            _landings.push_back(echo);
            rec.doneAt = std::max<uint64>(rec.doneAt, echo.at);
        }
        return Acore::StringFormat("{}:{}->{}", CastName(kind), target->GetName(), partner ? partner->GetName()
            : "none");
    }

    static void Track(CastRecord& rec, MechanicHandle h)
    {
        if (h)
            rec.handles.push_back(h);
    }

    MechanicHandle SpitSpread(Player* carrier, uint32 warnMs)
    {
        float const pct = Tune::kSpitPct(_heroic);
        MechanicRef ref = Mechanic::Spread(me, Tune::kSpitRadiusYd, Ms(warnMs));
        if (!ref.IsValid())
            return {};
        ref.Targets(GuidSet{ carrier->GetGUID() }).Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE)
            .Spell(SPELL_SPIT).Weakened().Within(_bounds).Tag(TAG_SPIT);
        return ref.Handle();
    }

    // Everyone the carrier's circle hits is queued for the throw (RB-64: it runs in the next UpdateAI, from where the
    // carrier stands then).
    MechanicHandle BuffetSpread(Player* carrier, uint32 warnMs)
    {
        float const pct = Tune::kBuffetPct(_heroic);
        std::shared_ptr<std::vector<std::pair<ObjectGuid, ObjectGuid>>> throws = _throws;
        ObjectGuid const from = carrier->GetGUID();
        MechanicRef ref = Mechanic::Spread(me, Tune::kBuffetRadiusYd, Ms(warnMs));
        if (!ref.IsValid())
            return {};
        ref.Targets(GuidSet{ from }).Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_BUFFET)
            .Weakened().Within(_bounds).Tag(TAG_BUFFET)
            .OnHit([throws, from](Unit* hit)
            {
                if (hit && hit->IsPlayer())
                    throws->emplace_back(hit->GetGUID(), from);
            });
        return ref.Handle();
    }

    // A count-1 helper Soak on a bound player (the anchor is never eligible: it carries the circle). Helpers are the
    // given players, never a Lanced one (excluded and kept out), one claim a bot; a heroic crossed helper's is a timed
    // get-in, `leadMs` before the landing (it arrives after its own spell landed; 0: a plain Soak). No helpers left:
    // no Soak (an empty carrier list means everyone).
    MechanicHandle LanceSoak(Player* anchor, std::vector<uint64> const& helpers, uint32 warnMs, uint32 leadMs)
    {
        if (helpers.empty())
            return {};
        BossMechanics::Eligibility who;
        for (uint64 g : helpers)
            who.carriers.insert(ObjectGuid(g));
        who.excludeAuras = { SPELL_LANCED };
        MechanicRef ref = Mechanic::Soak(me, BossMechanics::Anchor(anchor), Tune::kLanceRadiusYd,
            Tune::kLanceHelpers, Ms(warnMs));
        if (!ref.IsValid())
            return {};
        ref.Eligible(who).KeepOutIneligible().OneClaimPerBot().Color(BossMechanics::Color::Green).Within(_bounds);
        if (leadMs)
            ref.ClaimWindow(Ms(leadMs), Ms(Tune::kCrossedStayMs)).Tag(TAG_LANCE_CROSSED);
        else
            ref.Tag(TAG_LANCE);
        return ref.Handle();
    }

    // The Lance's look: a Fate Stalker at `from` channels the thick green beam at the target through `ms`.
    void Beam(Position const& from, Unit* to, uint32 ms)
    {
        if (!to)
            return;
        if (Creature* s = me->SummonCreature(NPC_FATE_STALKER, from, TEMPSUMMON_TIMED_DESPAWN, ms + 500))
            s->CastSpell(to, SPELL_LANCE_BEAM, true);
    }

    // A bar that ended without landing (lost; never kicked: not kickable) takes its circles and landings (rule 13).
    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        uint32 const cast = _barCast;
        _barCast = 0;
        if (r.Landed() || r.end == DungeonKit::BarEnd::Died || !cast)
            return;
        ++_c.barsLost;
        for (CastRecord& rec : _records)
            if (rec.id == cast)
            {
                for (MechanicHandle const& h : rec.handles)
                    Mechanic::Cancel(me, h);
                rec.handles.clear();
            }
        _landings.erase(std::remove_if(_landings.begin(), _landings.end(), [cast](Landing const& l)
        {
            return l.castId == cast;
        }), _landings.end());
        Log("bar-lost", Acore::StringFormat("cast={} end={} (its circles and landings go)", cast, uint32(r.end)));
    }

    // ---- the landings ----------------------------------------------------------------------------------------------

    void UpdateLandings()
    {
        std::vector<Landing> due;
        for (auto it = _landings.begin(); it != _landings.end();)
        {
            if (_fightMs >= it->at)
            {
                due.push_back(*it);
                it = _landings.erase(it);
            }
            else
                ++it;
        }
        for (Landing const& l : due)
            Land(l);
        _records.erase(std::remove_if(_records.begin(), _records.end(), [this](CastRecord const& rec)
        {
            return _fightMs > rec.doneAt + 1000;
        }), _records.end());
    }

    void Land(Landing const& l)
    {
        if (l.echo)
            ++_c.echoes;
        Player* on = FightPlayer(l.on);
        if (!on)
        {
            Log("land-none", Acore::StringFormat("cast={} {} echo={}: the carrier is gone", l.castId, CastName(l.kind),
                l.echo ? 1 : 0));
            return;
        }
        switch (l.kind)
        {
            case Cast::Spit:
                Splash(on, SPELL_SPIT_SPLASH);
                AddPool(on);
                break;
            case Cast::Buffet:
                Splash(on, SPELL_BUFFET_SPLASH);
                break;
            case Cast::Lance:
                LandLance(on, l.echo);
                if (!l.echo)
                    if (Player* partner = FightPlayer(l.partner))
                        Beam(on->GetPosition(), partner, Tune::kEchoDelayMs);
                break;
        }
    }

    // The carrier's own 15% (unavoidable: no Weakened, no ledger), the tank row on the tank.
    void Splash(Player* on, uint32 spell)
    {
        int32 const amount = int32(DungeonKit::RefFlatOn(me, on, Tune::kTargetPct));
        if (amount > 0)
            me->CastCustomSpell(on, spell, &amount, nullptr, nullptr, true);
    }

    // The Lance lands: everyone within 5 yd of its anchor (the anchor included) shares it; a Lanced player takes x6;
    // then everyone hit is Lanced for 5 s.
    void LandLance(Player* anchor, bool echo)
    {
        std::vector<Player*> inside;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (CountsAsPlayer(p) && p->IsInMap(me) && p->GetExactDist2d(anchor) <= Tune::kLanceRadiusYd
                && std::abs(p->GetPositionZ() - anchor->GetPositionZ()) <= 6.f)
                inside.push_back(p);
        }
        uint32 const n = uint32(inside.size());
        if (n <= 1)
            ++_c.lanceAlone;
        else
            ++_c.lanceShared;
        std::string who;
        for (Player* p : inside)
        {
            bool const lanced = IsLanced(p->GetGUID());
            float const pct = LanceSharePct(n, _heroic, lanced);
            if (lanced)
                ++_c.lancedDoubles;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, pct));
            if (amount > 0)
                me->CastCustomSpell(p, SPELL_LANCE, &amount, nullptr, nullptr, true);
            who += Acore::StringFormat("{}{}{}:{:.0f}", who.empty() ? "" : ",", p->GetName(), lanced ? "(lanced)" : "",
                pct);
        }
        for (Player* p : inside)
        {
            if (!p->IsAlive())
                continue;
            _lancedUntil[p->GetGUID()] = _fightMs + Tune::kLancedMs;
            me->CastSpell(p, SPELL_LANCED, true);
        }
        Log("lance", Acore::StringFormat("echo={} anchor={} inside={} shares={} tag={}", echo ? 1 : 0,
            anchor->GetName(), n, who, uint32(echo && _heroic && _pairs.size() > 1 ? TAG_LANCE_CROSSED : TAG_LANCE)));
    }

    // ---- Wing Buffet's throw ---------------------------------------------------------------------------------------

    // Each player the Buffet hit flies 15 yd away from that circle's carrier along the hall (ruling #5 A:
    // BuffetThrowBearing, toward the center line, never across toward the ring's edge; S0's ThrowFrom over the
    // room's floor), cut short of a wall; one on the carrier's spot flies away from her.
    void HandleThrows()
    {
        if (_throws->empty())
            return;
        std::vector<std::pair<ObjectGuid, ObjectGuid>> const throws = std::move(*_throws);
        _throws->clear();
        for (auto const& [hitGuid, fromGuid] : throws)
        {
            Player* hit = FightPlayer(hitGuid);
            Player* from = ObjectAccessor::GetPlayer(*me, fromGuid);
            if (!hit || !from || hit == from)
                continue;
            Vec2 const origin = DungeonKit::PlaneOf(from);
            Vec2 const at = DungeonKit::PlaneOf(hit);
            float const onPoint = DungeonKit::BearingTo(DungeonKit::PlaneOf(me), origin);
            float const bearing = BuffetThrowBearing(at, ThrowBearing(origin, at, onPoint), Tune::kBuffetThrowYd,
                DungeonKit::PlaneOf(me));
            float x = hit->GetPositionX() + Tune::kBuffetThrowYd * std::cos(bearing);
            float y = hit->GetPositionY() + Tune::kBuffetThrowYd * std::sin(bearing);
            float z = hit->GetPositionZ();
            me->GetMap()->CheckCollisionAndGetValidCoords(hit, hit->GetPositionX(), hit->GetPositionY(),
                hit->GetPositionZ(), x, y, z, false);
            float const yd = ThrowYd(DungeonKit::Distance(at, Vec2{ x, y }));
            if (yd <= 0.f)
            {
                ++_c.throwBlocked;
                Log("buffet-throw-blocked", Acore::StringFormat("player={} from={}", hit->GetName(), from->GetName()));
                continue;
            }
            // ThrowFrom throws straight away from its point: a point 1 yd behind the player on the hall's bearing.
            Vec2 const behind = DungeonKit::Advance(at, bearing + DungeonKit::kPi, 1.f);
            DungeonKit::EdgePushResult const r = ThrowFrom(hit, behind, yd, _floor, bearing);
            if (r.pushed)
                ++_c.thrown;
            Log("buffet-throw", Acore::StringFormat("player={} from={} yd={:.1f} pushed={} over={}", hit->GetName(),
                from->GetName(), yd, r.pushed ? 1 : 0, r.overEdge ? 1 : 0));
        }
    }

    // ---- the pools -------------------------------------------------------------------------------------------------

    // One ZoneSet for every pool (rule 154): 5% a second, the tank row on the tank, no Weakened.
    void RegisterPools()
    {
        MechanicRef ref = Mechanic::ZoneSet(me, BossMechanics::ZoneSets::Spec().Tick(Ms(Tune::kPoolTickMs)));
        if (!ref.IsValid())
            return;
        ref.Damage(Tune::kPoolPct).TankDamage(Tune::kPoolPct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SPIT_POOL)
            .Within(_bounds).Tag(TAG_SPIT_POOL);
        _poolSet = ref.Handle();
    }

    // A pool where the carrier stands: the circle in the set and its look (a helper wearing the goo State).
    void AddPool(Player* at)
    {
        if (!_poolSet)
            return;
        uint32 const life = PoolLifeMs(_heroic);
        Position const pos = at->GetPosition();
        uint32 const circle = Mechanic::ZoneSetAdd(me, _poolSet, pos, Tune::kPoolRadiusYd, Ms(0), Ms(life));
        if (!circle)
            return;
        Pool pool;
        pool.circle = circle;
        pool.expireAt = life ? _fightMs + life : 0;
        TempSummonType const type = life ? TEMPSUMMON_TIMED_DESPAWN : TEMPSUMMON_MANUAL_DESPAWN;
        if (Creature* look = me->SummonCreature(NPC_ACID_POOL, pos, type, life))
        {
            look->CastSpell(look, SPELL_SPIT_POOL_LOOK, true);
            pool.look = look->GetGUID();
        }
        _pools.push_back(pool);
        ++_c.pools;
        Log("spit-pool", Acore::StringFormat("player={} live={} life={}ms tag={}", at->GetName(), _pools.size(), life,
            uint32(TAG_SPIT_POOL)));
        // Heroic pools last the fight: past the ceiling the oldest goes (RB-121: a ceiling, a log line, a look cap).
        while (PoolOverCeiling(_pools.size()))
        {
            Pool const old = _pools.front();
            _pools.erase(_pools.begin());
            Mechanic::ZoneSetRemove(me, _poolSet, old.circle);
            if (Creature* look = ObjectAccessor::GetCreature(*me, old.look))
                look->DespawnOrUnsummon();
            ++_c.poolsRetired;
            if (!_ceilingLogged)
            {
                _ceilingLogged = true;
                Log("pool-ceiling", Acore::StringFormat("ceiling={} the oldest pool goes from here on",
                    Tune::kPoolCeiling));
            }
        }
    }

    // Normal pools end on their own (the set's duration, the look's timer); forget them.
    void PrunePools()
    {
        _pools.erase(std::remove_if(_pools.begin(), _pools.end(), [this](Pool const& p)
        {
            return p.expireAt && _fightMs >= p.expireAt;
        }), _pools.end());
    }

    // ---- the end ---------------------------------------------------------------------------------------------------

    // Rule 156: the summary line, once a fight.
    void EndFight(char const* why)
    {
        if (!_fighting)
            return;
        _fighting = false;
        LogSummary(me, kKey, Acore::StringFormat("end={} t={}s {}", why, _fightMs / 1000, SummaryLine(_c)));
    }

    // Rule 6: every circle, aura, look and queue ends on reset, wipe, death and evade.
    void Cleanup()
    {
        for (CastRecord const& rec : _records)
            for (MechanicHandle const& h : rec.handles)
                Mechanic::Cancel(me, h);
        _records.clear();
        if (_poolSet)
            Mechanic::Cancel(me, _poolSet);
        _poolSet = {};
        _pools.clear();
        _looks.DespawnAll(me);
        _pairs.clear();
        _free = ObjectGuid::Empty;
        _lastBound.clear();
        _landings.clear();
        _throws->clear();
        _lancedUntil.clear();
        if (Map* map = me->GetMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* p = ref.GetSource())
                {
                    p->RemoveAurasDueToSpell(SPELL_BOUND_FATES, me->GetGUID());
                    p->RemoveAurasDueToSpell(SPELL_LANCED, me->GetGUID());
                }
        _threadAt = 0;
        _castsDone = 0;
        _castIndex = 0;
        _barCast = 0;
        _snapMs = 0;
        _lancedYellAt = 0;
        _ceilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    BossMechanics::SpotBounds const _bounds;        // FloorBounds(SLOT_WEAVER): every shape's bot bounds (rule 12)
    std::vector<Vec2> const _floor;                 // WeaverArena's outline: the throw's floor
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    SunkenTempleShared::SummonSet _looks;           // the pools' looks and the Fate Stalkers
    std::vector<Pair> _pairs;                       // the current thread
    std::vector<ObjectGuid> _lastBound;             // RB-70: normal prefers others next thread
    ObjectGuid _free;                               // heroic: the unbound fifth player
    std::vector<Landing> _landings;
    std::vector<CastRecord> _records;
    std::vector<Pool> _pools;                       // the oldest first
    MechanicHandle _poolSet;
    std::shared_ptr<std::vector<std::pair<ObjectGuid, ObjectGuid>>> _throws =
        std::make_shared<std::vector<std::pair<ObjectGuid, ObjectGuid>>>();     // (hit, carrier)
    std::map<ObjectGuid, uint64> _lancedUntil;      // the script's own Lanced clock (the aura is the look and the bar)
    Counters _c;
    uint64 _fightMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _threadAt = 0;
    uint64 _lancedYellAt = 0;
    uint32 _castsDone = 0;                          // in this thread
    uint32 _castIndex = 0;                          // the rotation's position since the pull
    uint32 _castSerial = 0;
    uint32 _barCast = 0;                            // the cast the running bar belongs to
    uint32 _snapMs = 0;
    bool _heroic = false;
    bool _fighting = false;
    bool _ceilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest sunk weaver <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_weaver_rework* FindWeaverAI(ChatHandler* handler)
    {
        Creature* boss = SunkenTempleTest::FindBoss(handler, Weaver::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_weaver_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Weaver is not running boss_weaver_rework (check the ScriptName).");
        return ai;
    }

    bool Report(ChatHandler* handler, boss_weaver_rework* ai, std::string const& error, char const* what)
    {
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Weaver: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return SunkenTempleTest::ShowBossInfo(handler, Weaver::kEntry, SLOT_WEAVER);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_weaver_rework* ai = FindWeaverAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Weaver: {}", ai->TestState());
        return true;
    }

    bool HandleBind(ChatHandler* handler)
    {
        boss_weaver_rework* ai = FindWeaverAI(handler);
        return ai && Report(handler, ai, ai->TestBind(), "Bound Fates (a new thread)");
    }

    bool HandleSpit(ChatHandler* handler)
    {
        boss_weaver_rework* ai = FindWeaverAI(handler);
        return ai && Report(handler, ai, ai->TestCast(Cast::Spit), "Acid Spit on the bound pair");
    }

    bool HandleLance(ChatHandler* handler)
    {
        boss_weaver_rework* ai = FindWeaverAI(handler);
        return ai && Report(handler, ai, ai->TestCast(Cast::Lance), "Dream Lance on the bound pair");
    }

    bool HandleBuffet(ChatHandler* handler)
    {
        boss_weaver_rework* ai = FindWeaverAI(handler);
        return ai && Report(handler, ai, ai->TestCast(Cast::Buffet), "Wing Buffet on the bound pair");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,   SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,  SEC_GAMEMASTER, Console::No },
            { "bind",   HandleBind,   SEC_GAMEMASTER, Console::No },
            { "spit",   HandleSpit,   SEC_GAMEMASTER, Console::No },
            { "lance",  HandleLance,  SEC_GAMEMASTER, Console::No },
            { "buffet", HandleBuffet, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_weaver_rework()
{
    RegisterDungeonReworkCreatureAI(boss_weaver_rework, SunkenTempleRework::kInstanceScriptName);
    SunkenTempleTest::RegisterBoss(kKey, TestCommands());
}

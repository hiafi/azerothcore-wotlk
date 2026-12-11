/*
 * mod-dungeon-bosses, Razorfen Kraul D3: Aggem Thorncurse (4424), the thornweaver whose curse cuts both ways, moved
 * off his ledge onto the trunk (ruling 15; spawn 87357 moved by rev_aggem_thorncurse_razorfen_kraul.sql), and his Boar
 * Spirits (6021, npc_rfk_boar_spirit_rework, bound in place by the S0 rev). Build spec
 * docs/dungeons/razorfen-kraul-rework.md "Aggem Thorncurse" (S:413-548, Build spec 527-548), rulings 13-16; handoff
 * section 3.5 D3 digest, 3.6, 3.8, 3.9 drill row 4, section 10 (every s7 decision A). Bound by apps/dbc-tools
 * source/npcs/razorfen_kraul/aggem_thorncurse.py; pure rules AggemLogic.h (tests/razorfen_kraul_aggem_test.cpp).
 *
 *   AG1 Thorncurse: first at 8 s, then every 20 s, he curses a random player (normal: never the tank; heroic: anyone),
 *       two at a time from 50% health. A Curse (dispellable: a trade). Every second each carrier's thorns (5 yd) hit
 *       every other player in reach, other carriers too (8% / 10% + 2% a stack), and every Boar Spirit in reach (20%
 *       / 20% + 5% a stack of its own health). Normal: 12 s. Heroic: never ends; a stack every 4 s (1% a stack a
 *       second to the carrier); a friend in reach two ticks in a row is cursed too; a boar the thorns kill cleanses
 *       every carrier whose thorns were on it. No cap (ruling 16).
 *   AG2 Summon Boar Spirit: a 1.5 s bar (copy of 8286, must land), one at the pull and every 15 / 12 s, at the room's
 *       edge (CleanSpot); normal at most 3 alive, heroic no cap (a technical ceiling, logged).
 *   AG3 the boar's lane: 2 s after it appears, then 8 s after its last mark, a 4 yd lane through a random player (the
 *       tank included; RazorfenKraulKit::LaneCharge: the room clip and the navmesh raycast, W24, rule 91), 2.5 s, 40% /
 *       60% and Weakened; it charges to the lane's end and stands dazed 3 s there.
 *   AG4 Hoofbeats: each charge's end, 3% / 5% to everyone in the fight (unavoidable, no Weakened).
 *   AG5 heroic: a Boar Spirit takes 75% less from anything but thorns (60,000 health is H's template).
 *   Bots: a 6 yd Spread on every carrier (SelfTrigger, no damage; tag 780), the carriers' 4 yd Stack on the standing
 *   boar nearest the first carrier (eligibility: the curse; tag 782), the lanes are registry Zones (tag 781); target
 *   priority Aggem over the boars; no bot cures the curse (a held dispel entry); no interrupt list.
 *
 * Every firing logs one INFO line "razorfen-kraul-build aggem <mechanic> ... hp=<pct> t=<s>"; `.dbtest kraul aggem
 * info|state|curse|boar|lane` fires one on demand.
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI row, Summon Boar Spirit every 30 s, is dropped
 * by the S0 rev and replaced here).
 */

#include "AggemLogic.h"
#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "InstanceScript.h"
#include "Map.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulAggem;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using DungeonKit::Vec2;

namespace
{
    char constexpr kKey[] = "aggem";
    char constexpr kBoarKey[] = "aggem-boar";

    Milliseconds Ms(uint64 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // The summon's bar (must land: InterruptFlags 0, rule 86: the kit's latch).
    constexpr DungeonKit::BarSpec kSummonBar{ .spell = SPELL_AG_SUMMON_CAST, .tag = TAG_AG_SUMMON_BAR,
        .name = "summon-boar" };
}

struct boss_aggem_thorncurse_rework;

// The Boar Spirit (6021): charges only, no melee. Its lane clock is its own; the boss picks the aim, owns the lane's
// registry shape (rule 2: the boss is the owner of every percent hit) and pulses Hoofbeats.
struct npc_rfk_boar_spirit_rework : public ScriptedAI
{
    enum class Phase : uint8
    {
        Rising,     // just summoned; its first lane in 2 s
        Marking,    // a lane drawn, the charge in 2.5 s
        Charging,   // running down the lane
        Dazed,      // 3 s where it stopped
        Waiting,    // standing until its next mark
    };

    explicit npc_rfk_boar_spirit_rework(Creature* creature) : ScriptedAI(creature), _room(AggemArena())
    {
    }

    void IsSummonedBy(WorldObject* summoner) override
    {
        _boss = summoner ? summoner->GetGUID() : ObjectGuid::Empty;
        _heroic = IsHeroicMap(me);
        me->SetCombatMovement(false);       // no chase, no melee: it only charges
        _clockMs = 0;
        _phase = Phase::Rising;
        _markAt = BoarCycle::FirstMark(0);
        if (_heroic)
        {
            me->CastSpell(me, SPELL_AG_SPIRIT_HIDE, true);
            if (me->GetMaxHealth() < Health::kBoarSpirit.heroic / 2)
                Log("boar-health", Acore::StringFormat("max={} want={} (the heroic template is WP-H's)",
                    me->GetMaxHealth(), Health::kBoarSpirit.heroic));
        }
    }

    void EnterEvadeMode(EvadeReason /*why*/) override
    {
        Stop();
        me->DespawnOrUnsummon();    // the boss's wipe despawns the set anyway (W15)
    }

    void JustDied(Unit* /*killer*/) override
    {
        Stop();
    }

    void MovementInform(uint32 type, uint32 id) override
    {
        _charge.MovementInform(type, id);
    }

    // AG5: heroic, 75% less from anything but thorns; the thorns' exact amount (announced by the boss) passes whole.
    void DamageTaken(Unit* /*attacker*/, uint32& damage, DamageEffectType /*type*/, SpellSchoolMask /*school*/) override
    {
        damage = BoarTaken(_heroic, damage, _thornBudget);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29: every boss add, every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        switch (_phase)
        {
            case Phase::Rising:
            case Phase::Waiting:
                if (_clockMs >= _markAt)
                    Mark();
                break;
            case Phase::Dazed:
                if (_clockMs >= _dazeEnd)
                    _phase = Phase::Waiting;
                if (_clockMs >= _markAt)
                    Mark();
                break;
            case Phase::Marking:
                if (_clockMs >= _launchAt)
                    Launch();
                break;
            case Phase::Charging:
            {
                RazorfenKraulKit::ChargeStep const step = _charge.Update(me, diff);
                if (step == RazorfenKraulKit::ChargeStep::Arrived || step == RazorfenKraulKit::ChargeStep::TimedOut)
                    Arrive(step == RazorfenKraulKit::ChargeStep::TimedOut);
                break;
            }
        }
        // never DoMeleeAttackIfReady: the Build spec's "charges only, no melee"
    }

    // ---- for the boss ----

    void AddThornBudget(uint32 amount) { _thornBudget += amount; }
    bool Standing() const { return _phase == Phase::Rising || _phase == Phase::Dazed || _phase == Phase::Waiting; }
    bool Marking() const { return _phase == Phase::Marking; }
    ObjectGuid Aim() const { return _aim; }
    uint64 MsToNextMark() const { return _markAt > _clockMs ? _markAt - _clockMs : 0; }
    DungeonKit::Arena const* Room() const { return &_room; }

    char const* PhaseName() const
    {
        static char const* const kNames[] = { "rising", "marking", "charging", "dazed", "waiting" };
        return kNames[uint8(_phase)];
    }

    // `.dbtest kraul aggem lane`: mark now (a standing boar only).
    bool ForceMark()
    {
        if (!Standing())
            return false;
        _markAt = _clockMs;
        Mark();
        return _phase == Phase::Marking;
    }

private:
    boss_aggem_thorncurse_rework* BossAIOf() const;
    void Mark();
    void Launch();
    void Arrive(bool timedOut);

    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kBoarKey, what, Acore::StringFormat("{} boar={} t={}", detail,
            me->GetGUID().GetCounter(), _clockMs / 1000));
    }

    // Every exit: the run stops (the kit clears its no-pathfinding flag), the lane is withdrawn (rule 31: its owner is
    // the boss, so a boar that dies in its wind-up takes its lane with it).
    void Stop();

    DungeonKit::Arena const _room;
    RazorfenKraulKit::LaneCharge _charge;
    MechanicHandle _lane;
    ObjectGuid _boss;
    ObjectGuid _aim;
    Phase _phase = Phase::Rising;
    uint64 _clockMs = 0;
    uint64 _markAt = 0;
    uint64 _lastMarkAt = 0;
    uint64 _launchAt = 0;
    uint64 _dazeEnd = 0;
    uint32 _thornBudget = 0;
    uint32 _lanes = 0;
    bool _heroic = false;
};

struct boss_aggem_thorncurse_rework : public BossAI
{
    explicit boss_aggem_thorncurse_rework(Creature* creature)
        : BossAI(creature, BOSS_AGGEM), _arena(AggemArena(), LeashOptions(kKey)), _clean(BOSS_AGGEM)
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
        _heroic = IsHeroicMap(me);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_AGGEM;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
        Talk(YELL_AG_AGGRO);
        _curseDue = Tune::kCurseFirstMs;
        _summonDue = 0;     // "one at the pull"
        Mechanic::NoteNextCastIn(me, SPELL_AG_SUMMON_CAST, Ms(0));
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("by={} at=({:.1f}, {:.1f}, {:.1f})", who ? who->GetName() : "none",
            me->GetPositionX(), me->GetPositionY(), me->GetPositionZ()));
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
        Talk(YELL_AG_DEATH);
        Log("death", Acore::StringFormat("curses={} spread={} boars={} lanes={} thorn-kills={} cleansed={} killer={}",
            _curses, _spreads, _summoned, _lanes, _thornKills, _cleansed, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        if (summon->GetEntry() != NPC_BOAR_SPIRIT)
        {
            BossAI::JustSummoned(summon);
            return;
        }
        _boars.Add(summon);         // W15: the boars live in the SummonSet only (Cleanup despawns them)
        if (me->IsEngaged())
            DoZoneInCombat(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        _boars.Remove(summon->GetGUID());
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
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        _clockMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading

        if (auto r = _bars.Check(me))     // every tick, before the gate (rule 86)
            OnBarEnded(*r);

        if (!_twoCarriers && CursesPerCast(me->GetHealthPct()) == 2)
        {
            _twoCarriers = true;
            Log("two-carriers", "from 50%: two carriers at a time");
        }

        _tickMs += diff;
        if (_tickMs >= Tune::kThornTickMs)
        {
            _tickMs = 0;
            TickThorns();
            RefreshStack();
        }
        _spreadMs += diff;
        if (_spreadMs >= Tune::kSpreadRefreshMs)
        {
            _spreadMs = 0;
            RefreshSpread();
        }

        if (_clockMs >= _curseDue)
            CurseBeat();

        if (_bars.Busy(me))
            return;     // he stops only to summon
        if (_clockMs >= _summonDue)
            StartSummon();
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AG1 Thorncurse
    // ----------------------------------------------------------------------------------------------------------------

    // The 20 s beat: one carrier, two from 50%; normal never the tank (the spec's one exemption), heroic anyone. A
    // player already cursed is never picked again (rule 46).
    void CurseBeat()
    {
        uint32 const want = CursesPerCast(me->GetHealthPct());
        uint32 const cursed = Curse(want, nullptr);
        _curseDue = cursed ? NextBeat(_curseDue, _clockMs, Tune::kCurseEveryMs) : _clockMs + Tune::kCurseRetryMs;
    }

    uint32 Curse(uint32 count, Player* forced)
    {
        std::vector<Player*> picks;
        if (CountsAsPlayer(forced))
            picks.push_back(forced);
        else
        {
            DungeonKit::PickRule rule = RandomPlayerRule();
            rule.nonTank = !_heroic;    // normal: never the tank (no fallback: a tank-only group gets no curse)
            GuidSet carriers;
            for (Player* p : FightPlayers())
                if (IsCarrier(p))
                    carriers.insert(p->GetGUID());
            DungeonKit::ExcludeGuids(rule, carriers);
            picks = DungeonKit::PickPlayers(me, rule, count);
        }
        if (picks.empty())
        {
            Log("curse-none", "nobody to curse (rule 15: again in 1 s)");
            return 0;
        }
        for (Player* p : picks)
        {
            Apply(p);
            Talk(EMOTE_AG_CURSE, p);
            Log("curse", Acore::StringFormat("target={} tank={} n={} of={} heroic={}", p->GetName(),
                p == me->GetVictim() ? 1 : 0, ++_curses, count, _heroic ? 1 : 0));
        }
        RefreshSpread();
        return uint32(picks.size());
    }

    void Apply(Player* p)
    {
        me->CastSpell(p, ThornSpell(_heroic), true);
        _cursedAt[p->GetGUID()] = _clockMs;
    }

    bool IsCarrier(Player const* p) const
    {
        return p && p->HasAura(ThornSpell(_heroic));
    }

    // One thorn tick (every second): the pure ResolveThorns, then the hits (the boss is the owner of every percent:
    // rule 2), the boars' thorn kills, heroic cleanses, stacks and spread.
    void TickThorns()
    {
        std::vector<Player*> const players = FightPlayers();
        std::vector<ThornPlayer> in;
        std::map<uint64, Player*> byId;
        for (Player* p : players)
        {
            ThornPlayer tp;
            tp.id = p->GetGUID().GetRawValue();
            tp.at = DungeonKit::PlaneOf(p);
            tp.z = p->GetPositionZ();
            tp.carrier = IsCarrier(p);
            if (tp.carrier)
            {
                auto const it = _cursedAt.find(p->GetGUID());
                if (it == _cursedAt.end())
                    _cursedAt[p->GetGUID()] = _clockMs;     // cursed another way (a GM): stacks from now
                tp.gained = GainedStacks(_heroic, _clockMs - _cursedAt[p->GetGUID()]);
            }
            in.push_back(tp);
            byId[tp.id] = p;
        }
        for (auto it = _cursedAt.begin(); it != _cursedAt.end();)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, it->first);
            it = IsCarrier(p) ? std::next(it) : _cursedAt.erase(it);    // expired, dispelled, cleansed, dead, gone
        }

        std::vector<Creature*> const boars = _boars.Alive(me);
        std::vector<ThornBoar> boarIn;
        std::map<uint64, Creature*> boarById;
        for (Creature* b : boars)
        {
            ThornBoar tb;
            tb.id = b->GetGUID().GetRawValue();
            tb.at = DungeonKit::PlaneOf(b);
            tb.z = b->GetPositionZ();
            tb.health = b->GetHealth();
            tb.maxHealth = b->GetMaxHealth();
            boarIn.push_back(tb);
            boarById[tb.id] = b;
        }

        ThornTick const tick = ResolveThorns(_heroic, in, boarIn);
        uint32 friends = 0;
        uint32 boarHits = 0;
        for (ThornHit const& hit : tick.hits)
        {
            if (hit.kind == ThornKind::Boar)
            {
                auto const b = boarById.find(hit.target);
                auto const c = byId.find(hit.carrier);
                if (b == boarById.end() || c == byId.end() || !b->second->IsAlive())
                    continue;
                if (auto* ai = BoarAI(b->second))
                    ai->AddThornBudget(hit.amount);
                if (hit.lethal)
                    b->second->CastSpell(b->second, SPELL_AG_FREED_LOOK, true);
                int32 const amount = int32(hit.amount);
                c->second->CastCustomSpell(b->second, SPELL_AG_THORNS_BOAR, &amount, nullptr, nullptr, true);
                ++boarHits;
                continue;
            }
            auto const t = byId.find(hit.target);
            if (t == byId.end() || !t->second->IsAlive())
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, t->second, hit.pct));
            uint32 const spell = hit.kind == ThornKind::Self ? SPELL_AG_THORNS_SELF : SPELL_AG_THORNS_FRIEND;
            me->CastCustomSpell(t->second, spell, &amount, nullptr, nullptr, true);
            if (hit.kind == ThornKind::Friend)
                ++friends;
        }
        if (!tick.hits.empty())
            Log("thorns", Acore::StringFormat("carriers={} friends={} boars={} kills={}", _cursedAt.size(), friends,
                boarHits, tick.kills.size()));

        for (ThornKill const& kill : tick.kills)
        {
            ++_thornKills;
            Log("thorn-kill", Acore::StringFormat("boar={} carriers={} cleanse={}", ObjectGuid(kill.boar).GetCounter(),
                kill.carriers.size(), _heroic ? 1 : 0));
            if (_clockMs >= _killYellAt)
            {
                Talk(YELL_AG_THORN_KILL);
                _killYellAt = _clockMs + Tune::kKillYellCooldownMs;
            }
        }

        if (!_heroic)
            return;
        // AG1 heroic: a thorn kill cleanses its carriers (the way out without a dispel, ruling 16)
        for (uint64 id : tick.cleansed)
        {
            auto const p = byId.find(id);
            if (p == byId.end())
                continue;
            p->second->RemoveAurasDueToSpell(SPELL_AG_THORNCURSE_H);
            _cursedAt.erase(p->second->GetGUID());
            ++_cleansed;
            Log("cleanse", Acore::StringFormat("target={}", p->second->GetName()));
        }
        // the spread: two ticks in a row in a carrier's reach
        for (uint64 id : StepContact(_contact, tick.touched))
        {
            auto const p = byId.find(id);
            if (p == byId.end() || !CountsAsPlayer(p->second) || IsCarrier(p->second))
                continue;
            Apply(p->second);
            ++_spreads;
            Log("spread", Acore::StringFormat("target={} tank={} n={}", p->second->GetName(),
                p->second == me->GetVictim() ? 1 : 0, _spreads));
        }
        // the stacks (rule 25: reasserted every second from the curse's own clock; the counter shows 1 + gained)
        for (auto const& [guid, at] : _cursedAt)
        {
            Player* p = ObjectAccessor::GetPlayer(*me, guid);
            if (!IsCarrier(p))
                continue;
            uint32 const want = AuraCount(GainedStacks(true, _clockMs - at));
            uint32 const have = DungeonKit::Stacks(p, SPELL_AG_THORNCURSE_H, me->GetGUID());
            if (have && have != want)
                DungeonKit::AddStacks(p, SPELL_AG_THORNCURSE_H, int32(want) - int32(have), me,
                    Tune::kAuraStackCeiling);
            if (want == Tune::kAuraStackCeiling && have != want)
                Log("stack-ceiling", Acore::StringFormat("target={} (rule 48: the client's counter, the damage "
                    "keeps growing)", p->GetName()));
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The bots: the carriers' Spread (tag 780) and their Stack on a standing boar (tag 782)
    // ----------------------------------------------------------------------------------------------------------------

    void RefreshSpread()
    {
        if (_spread)
            Mechanic::Cancel(me, _spread);
        _spread = MechanicHandle();
        bool any = false;
        for (Player* p : FightPlayers())
            if (IsCarrier(p))
            {
                any = true;
                break;
            }
        if (!any)
            return;
        MechanicRef ref = Mechanic::Spread(me, Tune::kSpreadBotYd, Ms(Tune::kSpreadWarnMs));
        if (!ref.IsValid())
            return;
        ref.SelfTrigger(ThornSpell(_heroic), 1).NoTelegraph().Within(FloorBounds(BOSS_AGGEM)).Tag(TAG_AG_THORNS);
        _spread = ref.Handle();
    }

    void RefreshStack()
    {
        std::vector<Vec2> carriers;
        for (Player* p : FightPlayers())
            if (IsCarrier(p))
                carriers.push_back(DungeonKit::PlaneOf(p));
        std::vector<Creature*> const boars = _boars.Alive(me);
        std::vector<StackBoar> cands;
        for (Creature* b : boars)
        {
            auto* ai = BoarAI(b);
            cands.push_back({ DungeonKit::PlaneOf(b), ai && ai->Standing() && ai->MsToNextMark() > 0 });
        }
        std::optional<std::size_t> const pick = PickStackBoar(cands, carriers);
        ObjectGuid const want = pick ? boars[*pick]->GetGUID() : ObjectGuid::Empty;
        if (want == _stackBoar && (_stack || want.IsEmpty()))
            return;
        if (_stack)
            Mechanic::Cancel(me, _stack);
        _stack = MechanicHandle();
        _stackBoar = want;
        if (!pick)
            return;
        Creature* boar = boars[*pick];
        uint64 const warn = std::max<uint64>(BoarAI(boar)->MsToNextMark(), Tune::kWarningFloorMs);
        BossMechanics::Eligibility cursed;
        cursed.auraSpell = ThornSpell(_heroic);
        cursed.minStacks = 1;
        MechanicRef ref = Mechanic::Stack(me, BossMechanics::Anchor(boar), Tune::kStackBotYd, Ms(warn));
        if (!ref.IsValid())
            return;
        ref.Eligible(cursed).NoTelegraph().Within(FloorBounds(BOSS_AGGEM)).Tag(TAG_AG_ON_BOAR);
        _stack = ref.Handle();
        Log("on-boar", Acore::StringFormat("boar={} carriers={} warn={}ms", boar->GetGUID().GetCounter(),
            carriers.size(), warn));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // AG2 Summon Boar Spirit, AG3 the lanes, AG4 Hoofbeats
    // ----------------------------------------------------------------------------------------------------------------

    void StartSummon()
    {
        uint32 const alive = _boars.CountAlive(me);
        if (!SummonAllowed(_heroic, alive))
        {
            if (_heroic)
                Log("boar-ceiling", Acore::StringFormat("alive={} (rule 48: a technical ceiling)", alive));
            _summonDue = _clockMs + Tune::kSummonRetryMs;
            return;
        }
        DungeonKit::BarStart const start = _bars.Start(me, me, kSummonBar);
        if (start != DungeonKit::BarStart::Started)
        {
            _summonDue = _clockMs + DungeonKit::BarLatch::RetryMs(kSummonBar);
            return;
        }
        _summonDue = NextBeat(_summonDue, _clockMs, Tune::kSummonEveryMs(_heroic));
        Mechanic::NoteNextCastIn(me, SPELL_AG_SUMMON_CAST, Ms(_summonDue - _clockMs));
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != TAG_AG_SUMMON_BAR)
            return;
        if (r.Landed())
        {
            SummonBoar();
            return;
        }
        if (r.retryMs)
            _summonDue = _clockMs + r.retryMs;     // a lost or stopped bar: again soon (no kick: it must land)
    }

    Creature* SummonBoar()
    {
        float const bearing = frand(0.f, DungeonKit::kTwoPi);
        Position near(me->GetPositionX() + Tune::kSummonRingYd * std::cos(bearing),
            me->GetPositionY() + Tune::kSummonRingYd * std::sin(bearing), me->GetPositionZ(), bearing);
        std::optional<Position> spot = _clean.Pick(me, near, Tune::kSummonSearchYd);
        if (!spot)
            spot = _clean.Pick(me, me->GetPosition(), Tune::kSummonRingYd);
        Position const at = spot ? *spot : me->GetPosition();
        Creature* boar = me->SummonCreature(NPC_BOAR_SPIRIT, at, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000);
        Log("boar", Acore::StringFormat("n={} alive={} at=({:.1f}, {:.1f}) edge={} ok={}", ++_summoned,
            _boars.CountAlive(me), at.GetPositionX(), at.GetPositionY(), spot ? 1 : 0, boar ? 1 : 0));
        return boar;
    }

    // A boar marks its lane: the aim is a random player, the tank included (rule 93), the ones no other boar is aiming
    // at first (rule 46), the first whose lane reaches (W24); the boss owns the shape.
    bool MarkLane(Creature* boar, RazorfenKraulKit::LaneCharge& charge, DungeonKit::Arena const* room,
        MechanicHandle& out, ObjectGuid& aimOut)
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return false;
        Acore::Containers::RandomShuffle(players);
        std::set<ObjectGuid> aimed;
        for (Creature* b : _boars.Alive(me))
            if (auto* ai = BoarAI(b))
                if (b != boar && ai->Marking())
                    aimed.insert(ai->Aim());
        std::stable_partition(players.begin(), players.end(), [&aimed](Player* p)
        {
            return !aimed.count(p->GetGUID());
        });
        std::vector<Unit*> const cands(players.begin(), players.end());
        RazorfenKraulKit::LaneChargeSpec const spec = LaneSpec(room);
        RazorfenKraulKit::LanePlan plan;
        bool reached = false;
        Unit* aim = charge.PickAim(boar, cands, spec, plan, &reached);
        if (!aim)
        {
            Log("lane-none", "no valid lane (rule 15: again in 1 s)");
            return false;
        }
        out = charge.Mark(me, boar, plan, spec);
        aimOut = aim->GetGUID();
        ++_lanes;
        Log("lane", Acore::StringFormat("boar={} aim={} tank={} dist={:.1f} lane={:.1f} reach={} clipped={} pct={:.0f} "
            "drawn={} tag={}", boar->GetGUID().GetCounter(), aim->GetName(), aim == me->GetVictim() ? 1 : 0,
            plan.aimDist, plan.length, reached ? 1 : 0, plan.clipped ? 1 : 0, Tune::kLanePct(_heroic), out ? 1 : 0,
            uint32(TAG_AG_LANE)));
        return true;
    }

    RazorfenKraulKit::LaneChargeSpec LaneSpec(DungeonKit::Arena const* room) const
    {
        RazorfenKraulKit::LaneChargeSpec spec;
        spec.strike.width = Tune::kLaneWidthYd;
        spec.strike.overrun = Tune::kLaneOverrunYd;
        spec.strike.warn = Ms(Tune::kLaneWarnMs);
        spec.strike.pct = Tune::kLanePct(_heroic);
        spec.strike.tankPct = Tune::kLanePct(_heroic);
        spec.strike.school = SPELL_SCHOOL_NORMAL;
        spec.strike.spellId = SPELL_AG_CHARGE_HIT;
        spec.strike.weakened = true;
        spec.strike.tag = TAG_AG_LANE;
        spec.strike.color = BossMechanics::Color::Red;
        spec.room = room;
        spec.rayYd = Tune::kLaneRayYd;
        spec.speed = Tune::kChargeSpeed;
        return spec;
    }

    // AG4: a charge's end shakes the ground under everyone in the fight.
    void Hoofbeats(Creature* boar, bool timedOut)
    {
        std::vector<Player*> const players = FightPlayers();
        for (Player* p : players)
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, p, Tune::kHoofPct(_heroic)));
            me->CastCustomSpell(p, SPELL_AG_HOOFBEATS, &amount, nullptr, nullptr, true);
        }
        Log("hoofbeats", Acore::StringFormat("boar={} hit={} pct={:.0f} timed-out={} at=({:.1f}, {:.1f})",
            boar->GetGUID().GetCounter(), players.size(), Tune::kHoofPct(_heroic), timedOut ? 1 : 0,
            boar->GetPositionX(), boar->GetPositionY()));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest kraul aggem` entry points
    // ----------------------------------------------------------------------------------------------------------------

    enum class TestMechanic : uint8
    {
        Curse,
        Boar,
        Lane,
    };

    std::string TestFire(TestMechanic mechanic, Player* who)
    {
        if (!me->IsEngaged())
            return "Aggem must be in combat.";
        switch (mechanic)
        {
            case TestMechanic::Curse:
                if (!Curse(1, CountsAsPlayer(who) ? who : nullptr))
                    return "Nobody to curse.";
                break;
            case TestMechanic::Boar:
                if (!SummonBoar())
                    return "The summon failed.";
                break;
            case TestMechanic::Lane:
            {
                uint32 marked = 0;
                for (Creature* b : _boars.Alive(me))
                    if (auto* ai = BoarAI(b))
                        marked += ai->ForceMark() ? 1 : 0;
                if (!marked)
                    return "No standing boar marked a lane (summon one first: `boar`).";
                break;
            }
        }
        return {};
    }

    bool HeroicNumbers() const { return _heroic; }

    std::string TestState() const
    {
        std::string boars;
        for (Creature* b : _boars.Alive(me))
            if (auto* ai = BoarAI(b))
                boars += Acore::StringFormat("{}{}:{}:{:.0f}%", boars.empty() ? "" : " ", b->GetGUID().GetCounter(),
                    ai->PhaseName(), b->GetHealthPct());
        return Acore::StringFormat("t={}s heroic={} hp={:.1f} carriers={} two={} curses={} spread={} boars={} [{}] "
            "summoned={} lanes={} thorn-kills={} cleansed={} next-curse={}s next-boar={}s spread-bot={} stack-bot={}",
            _clockMs / 1000, _heroic ? 1 : 0, me->GetHealthPct(), _cursedAt.size(), _twoCarriers ? 1 : 0, _curses,
            _spreads, _boars.CountAlive(me), boars.empty() ? "-" : boars, _summoned, _lanes, _thornKills, _cleansed,
            _curseDue > _clockMs ? (_curseDue - _clockMs) / 1000 : 0,
            _summonDue > _clockMs ? (_summonDue - _clockMs) / 1000 : 0, _spread ? 1 : 0, _stack ? 1 : 0);
    }

    static npc_rfk_boar_spirit_rework* BoarAI(Creature* boar)
    {
        if (!boar || !boar->IsAIEnabled)
            return nullptr;
        return dynamic_cast<npc_rfk_boar_spirit_rework*>(boar->AI());
    }

private:
    void Log(char const* what, std::string const& detail) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, what, Acore::StringFormat("{} hp={:.1f} t={}", detail,
            me->GetHealthPct(), _clockMs / 1000));
    }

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

    // The bots: no target below him but the boars, and the curse is held (no bot cures it: the trade is the
    // players', and on heroic the boars are the way out, ruling 16). No interrupt list (nothing kickable).
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.targets.emplace_back(uint32(NPC_BOAR_SPIRIT), int8(-1), BossMechanics::Who::Dps);
        d.dispels.emplace_back(ThornSpell(_heroic), uint8(1), false, Ms(0), BossMechanics::Condition::AnyOf({}));
        Mechanic::Describe(me, std::move(d));
    }

    // RB-1: every aura, shape, unit, latch and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        if (_spread)
            Mechanic::Cancel(me, _spread);
        if (_stack)
            Mechanic::Cancel(me, _stack);
        _spread = MechanicHandle();
        _stack = MechanicHandle();
        _stackBoar.Clear();
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        _boars.DespawnAll(me);      // W15: the set is swapped out before the first despawn
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                {
                    p->RemoveAurasDueToSpell(SPELL_AG_THORNCURSE);
                    p->RemoveAurasDueToSpell(SPELL_AG_THORNCURSE_H);
                }
        _cursedAt.clear();
        _contact.clear();
        _clockMs = 0;
        _curseDue = 0;
        _summonDue = 0;
        _tickMs = 0;
        _spreadMs = 0;
        _killYellAt = 0;
        _curses = 0;
        _spreads = 0;
        _summoned = 0;
        _lanes = 0;
        _thornKills = 0;
        _cleansed = 0;
        _twoCarriers = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    RazorfenKraulKit::CleanSpot _clean;             // W23: his one cover filter (the room and the floor)
    RazorfenKraulKit::SummonSet _boars;             // W15
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    MechanicHandle _spread;
    MechanicHandle _stack;
    ObjectGuid _stackBoar;
    std::map<ObjectGuid, uint64> _cursedAt;         // each carrier's curse time (heroic stacks)
    std::map<uint64, uint32> _contact;              // heroic: thorn ticks in a row (StepContact)
    uint64 _clockMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _curseDue = 0;
    uint64 _summonDue = 0;
    uint64 _killYellAt = 0;
    uint32 _tickMs = 0;
    uint32 _spreadMs = 0;
    uint32 _curses = 0;
    uint32 _spreads = 0;
    uint32 _summoned = 0;
    uint32 _lanes = 0;
    uint32 _thornKills = 0;
    uint32 _cleansed = 0;
    bool _heroic = false;
    bool _twoCarriers = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// The Boar Spirit's calls into the boss
// ---------------------------------------------------------------------------------------------------------------------

boss_aggem_thorncurse_rework* npc_rfk_boar_spirit_rework::BossAIOf() const
{
    Creature* boss = _boss.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, _boss);
    if (!boss || !boss->IsAlive() || !boss->IsAIEnabled)
        return nullptr;
    return dynamic_cast<boss_aggem_thorncurse_rework*>(boss->AI());
}

void npc_rfk_boar_spirit_rework::Mark()
{
    boss_aggem_thorncurse_rework* boss = BossAIOf();
    MechanicHandle lane;
    ObjectGuid aim;
    if (!boss || !boss->MarkLane(me, _charge, Room(), lane, aim))
    {
        _markAt = _clockMs + Tune::kLaneRetryMs;   // rule 15
        return;
    }
    _lane = lane;
    _aim = aim;
    ++_lanes;
    _lastMarkAt = _clockMs;
    _launchAt = BoarCycle::LaunchAt(_clockMs);
    _phase = Phase::Marking;
    me->SetFacingTo(_charge.Kept().bearing);
    me->CastSpell(me, SPELL_AG_WINDUP_LOOK, true);     // the roar on the boar itself (V: never a charge)
}

void npc_rfk_boar_spirit_rework::Launch()
{
    _lane = MechanicHandle();       // landed at its own timer (the registry): nothing left to withdraw
    _aim.Clear();
    if (!_charge.Launch(me))
    {
        Arrive(false);
        return;
    }
    _phase = Phase::Charging;
    me->CastSpell(me, SPELL_AG_CHARGE_LOOK, true);
}

void npc_rfk_boar_spirit_rework::Arrive(bool timedOut)
{
    _phase = Phase::Dazed;
    _dazeEnd = BoarCycle::DazeEnd(_clockMs);
    _markAt = BoarCycle::NextMark(_lastMarkAt, _clockMs);
    me->CastSpell(me, SPELL_AG_DAZED, true);
    me->CastSpell(me, SPELL_AG_HOOF_LOOK, true);
    if (boss_aggem_thorncurse_rework* boss = BossAIOf())
        boss->Hoofbeats(me, timedOut);
}

void npc_rfk_boar_spirit_rework::Stop()
{
    _charge.Stop(me);
    if (_lane)
    {
        Creature* boss = _boss.IsEmpty() ? nullptr : ObjectAccessor::GetCreature(*me, _boss);
        if (boss)
            Mechanic::Cancel(boss, _lane);
    }
    _lane = MechanicHandle();
    _aim.Clear();
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul aggem <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_aggem_thorncurse_rework* FindAggemAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_AGGEM);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_aggem_thorncurse_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}",
                "Aggem is not running boss_aggem_thorncurse_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_aggem_thorncurse_rework::TestMechanic mechanic, char const* what)
    {
        boss_aggem_thorncurse_rework* ai = FindAggemAI(handler);
        if (!ai)
            return false;
        Player* who = handler->GetSession() ? handler->getSelectedPlayerOrSelf() : nullptr;
        std::string const error = ai->TestFire(mechanic, who);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Aggem: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_AGGEM, BOSS_AGGEM);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_aggem_thorncurse_rework* ai = FindAggemAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Aggem: {}", ai->TestState());
        return true;
    }

    bool HandleCurse(ChatHandler* handler)
    {
        return Fire(handler, boss_aggem_thorncurse_rework::TestMechanic::Curse,
            "Thorncurse (AG1: on the selected player, else a random pick)");
    }

    bool HandleBoar(ChatHandler* handler)
    {
        return Fire(handler, boss_aggem_thorncurse_rework::TestMechanic::Boar,
            "a Boar Spirit (AG2: at the room's edge, no bar, no cap)");
    }

    bool HandleLane(ChatHandler* handler)
    {
        return Fire(handler, boss_aggem_thorncurse_rework::TestMechanic::Lane,
            "a lane from every standing boar (AG3)");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "curse", HandleCurse, SEC_GAMEMASTER, Console::No },
            { "boar",  HandleBoar,  SEC_GAMEMASTER, Console::No },
            { "lane",  HandleLane,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_aggem_thorncurse_rework()
{
    RegisterDungeonReworkCreatureAI(boss_aggem_thorncurse_rework, RazorfenKraulRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_rfk_boar_spirit_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("aggem", TestCommands());
}

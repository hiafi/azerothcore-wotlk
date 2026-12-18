/*
 * mod-dungeon-bosses, Maraudon D2: Razorlash (12258), from the stub WP-S0 pre-wired (handoff section 3.2). Build spec
 * docs/dungeons/maraudon-rework.md (Razorlash), handoff section 3.5 D2 digest; the pure half (ids, Tune, the same-line
 * widen, the touch, the Lash and Reap spacing, the beat, the body slots, Bristle's sum, the cutters) is
 * RazorlashLogic.h.
 *
 *   slot      SLOT_RAZORLASH (1); ScriptName boss_razorlash_rework (bound by
 *             source/npcs/maraudon/razorlash.py)
 *   numbers   MaraudonRework::Health::kRazorlash (section 3.6; HealthModifier::kRazorlash)
 *   spells    kSpellsRazorlash 222370-222379; creatures 302038 (Hedgeroot, npc_razorlash_hedgeroot), 302039 (the
 *             hedge body), 302040 (the Lash stalker)
 *   notes     Orange's end boss (LFG 26); spawn 54474 (kRazorlashSpawn); the instance summons Q's Orange end dryad
 *             302112 where he fell at his DONE (normal only, rule 142)
 *
 * The fight (normal / heroic):
 *   Lash        every 10 s (first at 6 s) a random player (the tank included, rule 93), a 3 yd registry Line from his
 *               spot through theirs, 45 yd or to the wall, 2 s warning, 40% / 70% + Weakened. The look: a stalker at
 *               each end, the near one channeling the vine (SV 94006) at the far one through the warning.
 *   Razor Hedge as the Lash lands, its line from 6 yd out to the first wall, at most 39 yd (the kit's wall ray and
 *               SegmentOnChord, section 10 #21 A), becomes a hedge: a persistent, not-Crossable registry Line (the
 *               bots route round it; boxed in, the registry's Fallback, F30), a Hedgeroot (302038) at its middle and
 *               a row of hedge bodies (CDI 28634, one per 6 yd). A touch (a player's move since the last 200 ms poll
 *               within the half width, Touches) adds a Lacerated stack, at most one a second (standing inside: one a
 *               second): 20% / 40% of the reference row over 6 s a stack. A Lash on a living hedge's line widens it 2
 *               yd (9 yd at most; heroic the 15 yd ceiling, logged) and restarts its 45 s. Normal: it wilts at 45 s;
 *               heroic never, and every 10 s each end grows 5 yd toward its wall, stopped at another hedge (the kit's
 *               GrowSegment). The Hedgeroot's death wilts its hedge.
 *   Bristle     every 5 s: one hit on every fight player of 1.5% / 2% per living hedge (no cap), each Hedgeroot
 *               flinging the thorns look (SV 6159).
 *   Reap        every 25 s (first at 15 s): a 3 s bar with the emote, a 120 degree 25 yd cone (locked on its aim)
 *               toward a random player, 50% / 90%, no Weakened. Reap never starts within 3 s of a Lash (Clashes: no
 *               Lash lands from 3 s before a Reap's start to 3 s after it lands).
 *   Cleave      the stock 40504's copy on his victim every 7 to 11 s.
 *   Bots        normal: never cut a Hedgeroot (an ignore entry). Heroic: the kit's KillOrderBook lists the Hedgeroot
 *               nearest the group while more than 4 hedges live, for the ranged damage dealers (every damage dealer
 *               in a group with none).
 *
 * Mirrored stock code (AGENTS.md credit rule): none (the stock SmartAI row of 12258 is dropped by the D2 rev and
 * replaced here; the stock template spells and the Puncture 21911 addon aura are dropped by the D2 rev).
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitBarLatch.h"
#include "DungeonKitFlex.h"
#include "DungeonKitKillOrder.h"
#include "DungeonKitRoamers.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Random.h"
#include "RazorlashLogic.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "ThreatManager.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Razorlash;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;
using DungeonKit::IsHeroicMap;
using Razorlash::kKey;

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

    enum RazorlashTexts : uint8
    {
        EMOTE_REAP = 0,             // "%s rears back, every lash spread wide!"
        EMOTE_GROWTH = 1,           // heroic, the first growth: "%s's hedges are growing."
    };

    // Reap's bar (rule 86: the kit's latch). Not kickable: the cone is the warning.
    constexpr DungeonKit::BarSpec kReapBar{ .spell = SPELL_REAP_BAR, .tag = TAG_REAP, .name = "reap",
        .kickable = false };
}

// ---------------------------------------------------------------------------------------------------------------------
// Hedgeroot (302038): rooted at its hedge's middle, never attacks; its death wilts the hedge (the boss's
// SummonedCreatureDies).
// ---------------------------------------------------------------------------------------------------------------------

struct npc_razorlash_hedgeroot : public ScriptedAI
{
    explicit npc_razorlash_hedgeroot(Creature* creature) : ScriptedAI(creature) { }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
        me->SetControlled(true, UNIT_STATE_ROOT);
        if (me->IsAlive() && !me->IsEngaged())
            DungeonKit::Flex::SetHealth(me, Tune::kRootHealth(IsHeroicMap(me)), true);
        if (me->IsAlive() && !me->HasAura(SPELL_ROOT_LOOK))
            me->CastSpell(me, SPELL_ROOT_LOOK, true);
    }

    void AttackStart(Unit* /*who*/) override { }        // no attacks (DamageModifier 0, no melee)

    void MoveInLineOfSight(Unit* /*who*/) override { }

    void UpdateAI(uint32 /*diff*/) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick
    }
};

// ---------------------------------------------------------------------------------------------------------------------
// Razorlash
// ---------------------------------------------------------------------------------------------------------------------

struct boss_razorlash_rework : public BossAI
{
    explicit boss_razorlash_rework(Creature* creature)
        : BossAI(creature, SLOT_RAZORLASH), _arena(ArenaFor(SLOT_RAZORLASH), LeashOptions(kKey)),
        _room(RazorlashArena()), _bounds(FloorBounds(SLOT_RAZORLASH))
    {
    }

    enum class TestMechanic : uint8
    {
        Lash,
        Reap,
        Grow,
        Bristle,
    };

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
        _lashAt = Tune::kLashFirstMs;
        _reapAt = Tune::kReapFirstMs;
        _bristleAt = Tune::kBristleEveryMs;
        _cleaveAt = urand(Tune::kCleaveMinMs, Tune::kCleaveMaxMs);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_RAZORLASH;
        Mechanic::BeginEncounter(me, options);
        _arena.Engage(me);
        Describe();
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
        LogFiring(me, kKey, "death", uint32(_fightMs), Acore::StringFormat("lashes={} hedges={} widened={} wilted={} "
            "cut={} grown={} standing={} stacks={} bristles={} reaps={} killer={}", _lashes, _hedgesMade, _widened,
            _wilted, _cut, _grown, _hedges.size(), _stacks, _bristles, _reaps, killer ? killer->GetName() : "none"));
        Cleanup();
        BossAI::JustDied(killer);
    }

    void JustSummoned(Creature* summon) override
    {
        // The hedge's units live in their own SummonSets only (Cleanup despawns them); never zoned into combat.
        switch (summon->GetEntry())
        {
            case NPC_HEDGEROOT:
                _roots.Add(summon);
                if (_heroic)
                    _cuts.Add(summon->GetGUID());
                return;
            case NPC_HEDGE_BODY:
                summon->SetReactState(REACT_PASSIVE);
                _bodies.Add(summon);
                return;
            case NPC_LASH_STALKER:
                summon->SetReactState(REACT_PASSIVE);
                _stalkers.Add(summon);
                return;
            default:
                BossAI::JustSummoned(summon);
                return;
        }
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        ObjectGuid const guid = summon->GetGUID();
        switch (summon->GetEntry())
        {
            case NPC_HEDGEROOT:
                _roots.Remove(guid);
                _cuts.Remove(guid);
                return;
            case NPC_HEDGE_BODY:
                _bodies.Remove(guid);
                return;
            case NPC_LASH_STALKER:
                _stalkers.Remove(guid);
                return;
            default:
                BossAI::SummonedCreatureDespawn(summon);
                return;
        }
    }

    // A Hedgeroot cut: its hedge wilts at once.
    void SummonedCreatureDies(Creature* summon, Unit* killer) override
    {
        if (summon->GetEntry() != NPC_HEDGEROOT)
            return;
        ObjectGuid const guid = summon->GetGUID();
        _cuts.Remove(guid);
        for (std::size_t i = 0; i < _hedges.size(); ++i)
            if (_hedges[i].root == guid)
            {
                ++_cut;
                Log("cut", Acore::StringFormat("hedge={} by={}", _hedges[i].serial,
                    killer ? killer->GetName() : "none"));
                Wilt(i, "cut");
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
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (auto r = _bars.Check(me))       // rule 86: every tick, before any gate
            OnBarEnded(*r);
        if (!UpdateVictim())
            return;
        _fightMs += diff;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading

        UpdateLash();
        PollTouches();
        UpdateHedges();
        if (_heroic)
        {
            _cuts.SetGateCount(uint32(_hedges.size()));
            _cuts.Update(me, diff);
        }
        if (_fightMs >= _bristleAt)
        {
            _bristleAt = NextBeat(_bristleAt, _fightMs, Tune::kBristleEveryMs);
            Bristle();
        }
        if (!_lash && _fightMs >= _lashAt && SpacedLashStart(_fightMs, ReapLands()) == _fightMs)
        {
            _lashAt = NextBeat(_lashAt, _fightMs, Tune::kLashEveryMs);
            StartLash(nullptr, "timer");
        }
        if (!_reapLandAt && !_bars.Busy(me) && _fightMs >= _reapAt
            && SpacedReapStart(_fightMs, LashLands()) == _fightMs)
        {
            if (StartReap(nullptr))
                _reapAt = NextBeat(_reapAt, _fightMs, Tune::kReapEveryMs);
            else
                _reapAt = _fightMs + DungeonKit::BarLatch::RetryMs(kReapBar);
        }

        if (_bars.Busy(me))
            return;
        if (_fightMs >= _cleaveAt)
            if (Unit* victim = me->GetVictim())
                if (me->IsWithinMeleeRange(victim))
                {
                    DoCastVictim(SPELL_CLEAVE);
                    _cleaveAt = _fightMs + urand(Tune::kCleaveMinMs, Tune::kCleaveMaxMs);
                }
        DoMeleeAttackIfReady();
    }

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mara razorlash`
    // ----------------------------------------------------------------------------------------------------------------
    bool HeroicNumbers() const { return _heroic; }

    std::string TestFire(TestMechanic mechanic)
    {
        if (!me->IsEngaged())
            return "Razorlash is not in combat: pull him first (the Lash and the Reap pick the fight's players).";
        switch (mechanic)
        {
            case TestMechanic::Lash:
                if (_lash)
                    return "a Lash is already pending.";
                return StartLash(nullptr, "test") ? "" : "no Lash: no player to aim at, or no wall chord.";
            case TestMechanic::Reap:
                if (_reapLandAt || _bars.Busy(me))
                    return "a Reap is already casting.";
                return StartReap(nullptr) ? "" : "no Reap: no player to aim at, or the bar was refused.";
            case TestMechanic::Grow:
                if (_hedges.empty())
                    return "no hedge to grow: fire a Lash first.";
                for (std::size_t i = 0; i < _hedges.size(); ++i)
                    Grow(i);
                return "";
            case TestMechanic::Bristle:
                if (_hedges.empty())
                    return "no hedge: Bristle needs one.";
                Bristle();
                return "";
        }
        return "unknown mechanic.";
    }

    std::string TestState() const
    {
        float widest = 0.f;
        for (Hedge const& h : _hedges)
            widest = std::max(widest, h.width);
        return Acore::StringFormat("t={}s heroic={} hedges={} (widest {:.0f} yd) bodies={} lashes={} made={} "
            "widened={} wilted={} cut={} grown={} stacks={} bristles={} reaps={} lash pending={} reap pending={} "
            "next lash={}s reap={}s cut list={}", _fightMs / 1000, _heroic ? 1 : 0, _hedges.size(), widest,
            _bodyCount, _lashes, _hedgesMade, _widened, _wilted, _cut, _grown, _stacks, _bristles, _reaps,
            _lash ? 1 : 0, _reapLandAt ? 1 : 0, _lashAt / 1000, _reapAt / 1000, _cuts.Listed().size());
    }

private:
    struct Hedge
    {
        uint32 serial = 0;
        DungeonKit::WallSegment seg;
        float width = Tune::kHedgeWidthYd;
        float z = 0.f;                          // the floor at its middle (the touch's height band)
        MechanicHandle line;
        ObjectGuid root;
        std::map<int32, ObjectGuid> bodies;     // by slot (BodySlots)
        uint64 expireAt = 0;                    // normal: the wilt; heroic: 0 (never)
        uint64 growAt = 0;                      // heroic: the next growth
    };

    struct PendingLash
    {
        uint64 landAt = 0;
        DungeonKit::WallSegment hedge;          // the stretch that becomes a hedge (invalid: a wall within 9 yd)
        MechanicHandle zone;
        ObjectGuid stalkerA;
        ObjectGuid stalkerB;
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
            if (CountsAsPlayer(player) && player->IsInMap(me))
                out.push_back(player);
        }
        return out;
    }

    // A random player, the tank included (rule 93), never one off his hall's floor (rule 133); the last one this
    // mechanic aimed at only when nobody else qualifies (RB-70).
    Player* PickRandom(ObjectGuid last) const
    {
        DungeonKit::PickRule rule = RandomPlayerRule();
        for (Player* p : FightPlayers())
            if (!_room.Contains(DungeonKit::PlaneOf(p), p->GetPositionZ()))
                rule.exclude.push_back(p->GetGUID().GetRawValue());
        DungeonKit::PickRule fresh = rule;
        if (!last.IsEmpty())
            fresh.exclude.push_back(last.GetRawValue());
        std::vector<Player*> picks = DungeonKit::PickPlayers(me, fresh, 1);
        if (picks.empty())
            picks = DungeonKit::PickPlayers(me, rule, 1);
        return picks.empty() ? nullptr : picks.front();
    }

    std::vector<uint64> ReapLands() const
    {
        std::vector<uint64> out;
        if (_reapLandAt)
            out.push_back(*_reapLandAt);
        if (_lastReapLand)
            out.push_back(*_lastReapLand);
        return out;
    }

    std::vector<uint64> LashLands() const
    {
        std::vector<uint64> out;
        if (_lash)
            out.push_back(_lash->landAt);
        if (_lastLashLand)
            out.push_back(*_lastLashLand);
        return out;
    }

    // The bots: normal never cut a Hedgeroot; heroic the kill order book lists the nearest one while more than 4
    // hedges live (its own target entries). No interrupts, no dispels.
    void Describe()
    {
        BossMechanics::Descriptor d;
        if (!_heroic)
            d.ignores.emplace_back(uint32(NPC_HEDGEROOT));
        Mechanic::Describe(me, std::move(d));
        if (!_heroic)
            return;

        uint32 ranged = 0;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* p = ref.GetSource();
            if (!CountsAsPlayer(p))
                continue;
            BossMechanics::Role const role = BossMechanics::GetRoleProvider().Get(me, p);
            if (role != BossMechanics::Role::Tank && role != BossMechanics::Role::Healer
                && !BossMechanics::IsMeleeDamageDealer(p))
                ++ranged;
        }
        Cutters const cutters = CuttersFor(ranged);
        DungeonKit::KillOrderSpec spec;
        spec.rule.top = Tune::kCutPriority;
        spec.rule.floor = 1;
        spec.rule.gateAbove = Tune::kCutGateAbove;
        spec.rule.maxListed = 1;
        spec.who = cutters == Cutters::Ranged ? BossMechanics::Who::Ranged : BossMechanics::Who::Dps;
        spec.score = DungeonKit::KillOrderScore::NearGroup;
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        _cuts.Configure(spec);
        Log("cutters", Acore::StringFormat("who={} ranged={}", cutters == Cutters::Ranged ? "ranged" : "dps", ranged));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lash
    // ----------------------------------------------------------------------------------------------------------------
    bool StartLash(Player* forced, char const* why)
    {
        Player* target = forced ? forced : PickRandom(_lastLashTarget);
        if (!target)
            return false;
        _lastLashTarget = target->GetGUID();
        Vec2 const from = DungeonKit::PlaneOf(me);
        Vec2 const to = DungeonKit::PlaneOf(target);
        float const bearing = DungeonKit::Distance(from, to) > 0.5f ? DungeonKit::BearingTo(from, to)
            : me->GetOrientation();
        Position const origin(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), bearing);

        // One wall ray for both: the Lash (0 to 45 yd) and the hedge stretch (6 yd out, at most 39 yd).
        DungeonKit::WallRaySpec ray;
        ray.maxYd = Tune::kWallRayYd;
        ray.inset = Tune::kWallInsetYd;
        ray.room = &_room;
        DungeonKit::WallChord const chord = DungeonKit::WallRay(me, origin, bearing, ray);
        DungeonKit::WallSegment const lash = DungeonKit::SegmentOnChord(chord, 0.f, Tune::kLashLengthYd);
        if (!lash.valid)
        {
            Log("lash-refused", Acore::StringFormat("why={} player={} front={:.1f}", why, target->GetName(),
                chord.frontYd));
            return false;
        }
        Position const a = DungeonKit::SegmentPoint(me, lash, lash.lo);
        Position const b = DungeonKit::SegmentPoint(me, lash, lash.hi);
        MechanicRef ref = Mechanic::Line(me, a, b, Tune::kLashWidthYd, Ms(Tune::kLashWarnMs));
        if (!ref.IsValid())
            return false;
        ref.Damage(Tune::kLashPct(_heroic)).TankDamage(Tune::kLashPct(_heroic)).Spell(SPELL_LASH).Weakened()
            .ZTolerance(Tune::kHedgeZToleranceYd).Within(_bounds).Tag(TAG_LASH);

        PendingLash pl;
        pl.landAt = _fightMs + Tune::kLashWarnMs;
        pl.hedge = DungeonKit::SegmentOnChord(chord, Tune::kHedgeStartYd, Tune::kHedgeLengthYd, Tune::kHedgeMinYd);
        pl.zone = ref.Handle();
        uint32 const lookMs = Tune::kLashWarnMs + 500;
        Creature* sa = me->SummonCreature(NPC_LASH_STALKER, a, TEMPSUMMON_TIMED_DESPAWN, lookMs);
        Creature* sb = me->SummonCreature(NPC_LASH_STALKER, b, TEMPSUMMON_TIMED_DESPAWN, lookMs);
        if (sa && sb)
            sa->CastSpell(sb, SPELL_LASH_BEAM, true);       // the vine over the line (V LASH, SV 94006)
        pl.stalkerA = sa ? sa->GetGUID() : ObjectGuid::Empty;
        pl.stalkerB = sb ? sb->GetGUID() : ObjectGuid::Empty;
        _lash = pl;
        Log("lash", Acore::StringFormat("why={} player={} bearing={:.2f} len={:.1f} hedge={:.1f}", why,
            target->GetName(), bearing, lash.Length(), pl.hedge.valid ? pl.hedge.Length() : 0.f));
        return true;
    }

    // The Lash landed (the registry resolved it): its stretch widens the living hedge on its line, or becomes one.
    void UpdateLash()
    {
        if (!_lash || _fightMs < _lash->landAt)
            return;
        PendingLash const pl = *_lash;
        _lash.reset();
        _lastLashLand = pl.landAt;
        ++_lashes;
        if (!pl.hedge.valid)
        {
            Log("hedge-none", "a wall within 9 yd of him on the line");
            return;
        }
        std::vector<HedgeLine> lines;
        for (Hedge const& h : _hedges)
            lines.push_back(HedgeLine{ h.seg.A(), h.seg.B(), h.width });
        if (std::optional<std::size_t> const same = SameLineHedge(lines, pl.hedge.A(), pl.hedge.B()))
        {
            Widen(*same);
            return;
        }
        AddHedge(pl.hedge);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Razor Hedge
    // ----------------------------------------------------------------------------------------------------------------
    void AddHedge(DungeonKit::WallSegment const& seg)
    {
        if (_hedges.size() >= Tune::kHedgeCeiling)
        {
            if (!_hedgeCeilingLogged)
                Log("hedge-ceiling", Acore::StringFormat("standing={}", _hedges.size()));
            _hedgeCeilingLogged = true;
            return;
        }
        Hedge h;
        h.serial = ++_hedgesMade;
        h.seg = seg;
        Position const mid = DungeonKit::SegmentMid(me, seg);
        h.z = mid.GetPositionZ();
        h.expireAt = _heroic ? 0 : _fightMs + Tune::kHedgeLifeMs;
        h.growAt = _heroic ? _fightMs + Tune::kGrowEveryMs : 0;
        if (Creature* root = me->SummonCreature(NPC_HEDGEROOT, mid, TEMPSUMMON_CORPSE_TIMED_DESPAWN, 5000))
            h.root = root->GetGUID();
        RegisterLine(h);
        PlaceBodies(h);
        _hedges.push_back(h);
        Log("hedge", Acore::StringFormat("n={} len={:.1f} a=({:.1f}, {:.1f}) b=({:.1f}, {:.1f}) standing={} bodies={}",
            h.serial, seg.Length(), seg.A().x, seg.A().y, seg.B().x, seg.B().y, _hedges.size(), _bodyCount));
    }

    // The hedge's registry line: persistent, not Crossable, no damage (the script's touch lays the stacks). Re-
    // registered under the same tag after a widen or a growth.
    void RegisterLine(Hedge& h)
    {
        if (h.line)
            Mechanic::Cancel(me, h.line);
        h.line = MechanicHandle();
        uint64 const lasts = h.expireAt ? h.expireAt - std::min(h.expireAt, _fightMs) + 1000 : Tune::kHedgeForeverMs;
        Position const a = DungeonKit::SegmentPoint(me, h.seg, h.seg.lo);
        Position const b = DungeonKit::SegmentPoint(me, h.seg, h.seg.hi);
        MechanicRef ref = Mechanic::Line(me, a, b, h.width, Ms(0));
        if (!ref.IsValid())
        {
            Log("hedge-line-refused", Acore::StringFormat("n={}", h.serial));
            return;
        }
        ref.Persistent(Ms(lasts), Ms(0)).ZTolerance(Tune::kHedgeZToleranceYd).Color(BossMechanics::Color::Green)
            .NoFillTimer().Within(_bounds).Tag(TAG_HEDGE);
        h.line = ref.Handle();
    }

    // A body per slot not yet standing (rule 121: the visual ceiling, logged once).
    void PlaceBodies(Hedge& h)
    {
        float const facing = BodyFacing(h.seg.bearing);
        for (int32 slot : BodySlots(h.seg.lo, h.seg.hi))
        {
            if (h.bodies.count(slot))
                continue;
            if (_bodyCount >= Tune::kBodyCeiling)
            {
                if (!_bodyCeilingLogged)
                    Log("body-ceiling", Acore::StringFormat("standing={}", _bodyCount));
                _bodyCeilingLogged = true;
                return;
            }
            Position spot = DungeonKit::SegmentPoint(me, h.seg, BodySpotT(slot));
            spot.SetOrientation(facing);
            if (Creature* body = me->SummonCreature(NPC_HEDGE_BODY, spot, TEMPSUMMON_MANUAL_DESPAWN))
            {
                h.bodies[slot] = body->GetGUID();
                ++_bodyCount;
            }
        }
    }

    void Widen(std::size_t index)
    {
        Hedge& h = _hedges[index];
        float const was = h.width;
        h.width = WidenedWidth(h.width, _heroic);
        if (h.width <= was && _heroic && !_widthCeilingLogged)
        {
            Log("width-ceiling", Acore::StringFormat("n={} width={:.0f}", h.serial, h.width));
            _widthCeilingLogged = true;
        }
        if (!_heroic)
            h.expireAt = _fightMs + Tune::kHedgeLifeMs;     // its 45 s start again
        RegisterLine(h);
        ++_widened;
        Log("widen", Acore::StringFormat("n={} width={:.0f}", h.serial, h.width));
    }

    void Wilt(std::size_t index, char const* why)
    {
        if (index >= _hedges.size())
            return;
        Hedge const h = _hedges[index];
        _hedges.erase(_hedges.begin() + std::ptrdiff_t(index));
        if (h.line)
            Mechanic::Cancel(me, h.line);
        _cuts.Remove(h.root);
        _roots.Remove(h.root);
        if (Creature* root = ObjectAccessor::GetCreature(*me, h.root))
            if (root->IsAlive())
                root->DespawnOrUnsummon();
        for (auto const& [slot, guid] : h.bodies)
        {
            _bodies.Remove(guid);
            if (Creature* body = ObjectAccessor::GetCreature(*me, guid))
                body->DespawnOrUnsummon();
        }
        _bodyCount -= std::min<uint32>(_bodyCount, uint32(h.bodies.size()));
        if (std::string_view(why) != "cleanup")
        {
            ++_wilted;
            Log("wilt", Acore::StringFormat("why={} n={} standing={}", why, h.serial, _hedges.size()));
        }
    }

    // Normal: the 45 s wilt. Heroic: each hedge's growth every 10 s.
    void UpdateHedges()
    {
        for (std::size_t i = _hedges.size(); i-- > 0;)
            if (_hedges[i].expireAt && _fightMs >= _hedges[i].expireAt)
                Wilt(i, "time");
        if (!_heroic)
            return;
        for (std::size_t i = 0; i < _hedges.size(); ++i)
            if (_hedges[i].growAt && _fightMs >= _hedges[i].growAt)
            {
                _hedges[i].growAt = NextBeat(_hedges[i].growAt, _fightMs, Tune::kGrowEveryMs);
                Grow(i);
            }
    }

    // Both ends 5 yd toward their walls, each stopped at another hedge's line (the kit's GrowSegment).
    void Grow(std::size_t index)
    {
        std::vector<DungeonKit::WallSegment> others;
        for (std::size_t j = 0; j < _hedges.size(); ++j)
            if (j != index)
                others.push_back(_hedges[j].seg);
        Hedge& h = _hedges[index];
        DungeonKit::SegmentGrowth const g = DungeonKit::GrowSegment(h.seg, Tune::kGrowYd, others, Tune::kGrowGapYd);
        if (g.Grew() <= 0.01f)
            return;
        RegisterLine(h);
        PlaceBodies(h);
        ++_grown;
        if (!_growthAnnounced)
        {
            Talk(EMOTE_GROWTH);
            _growthAnnounced = true;
        }
        Log("grow", Acore::StringFormat("n={} len={:.1f} grew={:.1f} stopped={} bodies={}", h.serial, h.seg.Length(),
            g.Grew(), g.Stopped() ? 1 : 0, _bodyCount));
    }

    // Every 200 ms: a player whose move since the last poll touched a hedge gains a Lacerated stack, at most one a
    // second (standing inside: one a second). A player who was not a living fight player at the last poll starts
    // over; a step longer than a charge is a point check only (SweepFrom).
    void PollTouches()
    {
        if (_fightMs < _pollAt)
            return;
        _pollAt = _fightMs + Tune::kTouchPollMs;
        std::map<ObjectGuid, Vec2> seen;
        for (Player* p : FightPlayers())
        {
            Vec2 const cur = DungeonKit::PlaneOf(p);
            auto const it = _lastPos.find(p->GetGUID());
            Vec2 const prev = SweepFrom(it != _lastPos.end() ? std::optional<Vec2>(it->second) : std::nullopt, cur);
            seen[p->GetGUID()] = cur;
            auto const last = _lastStack.find(p->GetGUID());
            if (!LaceratedDue(last != _lastStack.end() ? std::optional<uint64>(last->second) : std::nullopt,
                _fightMs))
                continue;
            for (Hedge const& h : _hedges)
            {
                if (std::fabs(p->GetPositionZ() - h.z) > Tune::kHedgeZToleranceYd)
                    continue;
                if (TouchesHedge(h.seg.A(), h.seg.B(), h.width, prev, cur))
                {
                    me->CastSpell(p, SPELL_LACERATED, true);
                    _lastStack[p->GetGUID()] = _fightMs;
                    ++_stacks;
                    break;
                }
            }
        }
        _lastPos = std::move(seen);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Bristle
    // ----------------------------------------------------------------------------------------------------------------
    void Bristle()
    {
        uint32 const hedges = uint32(_hedges.size());
        if (!hedges)
            return;
        float const pct = BristlePct(hedges, _heroic);
        uint32 hit = 0;
        for (Player* p : FightPlayers())
        {
            me->CastCustomSpell(SPELL_BRISTLE, SPELLVALUE_BASE_POINT0, int32(DungeonKit::RefFlatOn(me, p, pct)), p,
                TRIGGERED_FULL_MASK);
            ++hit;
        }
        for (Creature* root : _roots.Alive(me))
            root->CastSpell(root, SPELL_BRISTLE_LOOK, true);
        ++_bristles;
        Log("bristle", Acore::StringFormat("hedges={} pct={:.1f} players={}", hedges, pct, hit));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Reap
    // ----------------------------------------------------------------------------------------------------------------
    bool StartReap(Player* forced)
    {
        Player* target = forced ? forced : PickRandom(_lastReapTarget);
        if (!target)
            return false;
        float const facing = me->GetAngle(target);
        if (_bars.Start(me, me, kReapBar) != DungeonKit::BarStart::Started)
            return false;
        _lastReapTarget = target->GetGUID();
        me->SetFacingTo(facing);
        Talk(EMOTE_REAP);
        Position const apex(me->GetPositionX(), me->GetPositionY(), me->GetPositionZ(), facing);
        MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(apex),
            Tune::kReapConeDeg, Tune::kReapLengthYd), Ms(Tune::kReapCastMs));
        ref.Damage(Tune::kReapPct(_heroic)).TankDamage(Tune::kReapPct(_heroic)).Spell(SPELL_REAP)
            .ZTolerance(Tune::kHedgeZToleranceYd).Within(_bounds).Tag(TAG_REAP);
        _reapZone = ref.Handle();
        _reapLandAt = _fightMs + Tune::kReapCastMs;
        ++_reaps;
        Log("reap", Acore::StringFormat("player={} facing={:.2f}", target->GetName(), facing));
        return true;
    }

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.Landed())
        {
            me->CastSpell(me, SPELL_REAP_LOOK, true);
            _lastReapLand = _fightMs;
        }
        else if (_reapZone)
        {
            Mechanic::Cancel(me, _reapZone);    // the bar did not land: neither does the cone
            Log("reap-lost", "");
        }
        _reapZone = MechanicHandle();
        _reapLandAt.reset();
    }

    // RB-1: every aura, shape, unit and clock of a pull, in one place (reset, evade, death, a new pull).
    void Cleanup()
    {
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        while (!_hedges.empty())
            Wilt(_hedges.size() - 1, "cleanup");
        if (_lash && _lash->zone)
            Mechanic::Cancel(me, _lash->zone);
        _lash.reset();
        if (_reapZone)
            Mechanic::Cancel(me, _reapZone);
        _reapZone = MechanicHandle();
        _reapLandAt.reset();
        _cuts.Clear(me);
        _roots.DespawnAll(me);          // W15: the set is swapped out before the first despawn
        _bodies.DespawnAll(me);
        _stalkers.DespawnAll(me);
        if (me->IsInWorld())
            for (auto const& ref : me->GetMap()->GetPlayers())
                if (Player* p = ref.GetSource())
                    p->RemoveAurasDueToSpell(SPELL_LACERATED);
        _lastPos.clear();
        _lastStack.clear();
        _lastLashLand.reset();
        _lastReapLand.reset();
        _lastLashTarget = ObjectGuid::Empty;
        _lastReapTarget = ObjectGuid::Empty;
        _lashAt = 0;
        _reapAt = 0;
        _bristleAt = 0;
        _cleaveAt = 0;
        _pollAt = 0;
        _bodyCount = 0;
        _lashes = 0;
        _hedgesMade = 0;
        _widened = 0;
        _wilted = 0;
        _cut = 0;
        _grown = 0;
        _stacks = 0;
        _bristles = 0;
        _reaps = 0;
        _growthAnnounced = false;
        _hedgeCeilingLogged = false;
        _bodyCeilingLogged = false;
        _widthCeilingLogged = false;
        _arena.Reset();
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Arena const _room;                  // his hall (the wall ray's clip, the floor filter)
    BossMechanics::SpotBounds const _bounds;        // FloorBounds(SLOT_RAZORLASH): every shape's bot bounds
    DungeonKit::BarLatch _bars{ kLogDungeon, kKey };
    DungeonKit::KillOrderBook _cuts;                // heroic: the Hedgeroot cut order
    MaraudonShared::SummonSet _roots;               // W15
    MaraudonShared::SummonSet _bodies;
    MaraudonShared::SummonSet _stalkers;
    std::vector<Hedge> _hedges;                     // the oldest first
    std::optional<PendingLash> _lash;
    MechanicHandle _reapZone;
    std::optional<uint64> _reapLandAt;              // the casting Reap's landing
    std::optional<uint64> _lastLashLand;
    std::optional<uint64> _lastReapLand;
    std::map<ObjectGuid, Vec2> _lastPos;            // each player's plane spot at the last touch poll
    std::map<ObjectGuid, uint64> _lastStack;        // each player's last Lacerated stack
    ObjectGuid _lastLashTarget;                     // RB-70: the next Lash prefers another player
    ObjectGuid _lastReapTarget;
    uint64 _fightMs = 0;                            // ms since the pull: every timer of the fight
    uint64 _lashAt = 0;
    uint64 _reapAt = 0;
    uint64 _bristleAt = 0;
    uint64 _cleaveAt = 0;
    uint64 _pollAt = 0;
    uint32 _bodyCount = 0;
    uint32 _lashes = 0;
    uint32 _hedgesMade = 0;
    uint32 _widened = 0;
    uint32 _wilted = 0;
    uint32 _cut = 0;
    uint32 _grown = 0;
    uint32 _stacks = 0;
    uint32 _bristles = 0;
    uint32 _reaps = 0;
    bool _heroic = false;
    bool _growthAnnounced = false;
    bool _hedgeCeilingLogged = false;
    bool _bodyCeilingLogged = false;
    bool _widthCeilingLogged = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara razorlash <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_razorlash_rework* FindRazorlashAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Razorlash::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_razorlash_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("{}", "Razorlash is not running boss_razorlash_rework (check the ScriptName).");
        return ai;
    }

    bool Fire(ChatHandler* handler, boss_razorlash_rework::TestMechanic mechanic, char const* what)
    {
        boss_razorlash_rework* ai = FindRazorlashAI(handler);
        if (!ai)
            return false;
        std::string const error = ai->TestFire(mechanic);
        if (!error.empty())
        {
            handler->SendErrorMessage("{}", error);
            return false;
        }
        handler->PSendSysMessage("Razorlash: {} fired ({}).", what, ai->HeroicNumbers() ? "heroic numbers"
            : "normal numbers");
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Razorlash::kEntry, SLOT_RAZORLASH);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_razorlash_rework* ai = FindRazorlashAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("Razorlash: {}", ai->TestState());
        return true;
    }

    bool HandleLash(ChatHandler* handler)
    {
        return Fire(handler, boss_razorlash_rework::TestMechanic::Lash, "a Lash (through a random player, 2 s)");
    }

    bool HandleReap(ChatHandler* handler)
    {
        return Fire(handler, boss_razorlash_rework::TestMechanic::Reap, "Reap (the 3 s bar and the cone)");
    }

    bool HandleGrow(ChatHandler* handler)
    {
        return Fire(handler, boss_razorlash_rework::TestMechanic::Grow, "a growth step on every hedge");
    }

    bool HandleBristle(ChatHandler* handler)
    {
        return Fire(handler, boss_razorlash_rework::TestMechanic::Bristle, "Bristle");
    }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "lash",    HandleLash,    SEC_GAMEMASTER, Console::No },
            { "reap",    HandleReap,    SEC_GAMEMASTER, Console::No },
            { "grow",    HandleGrow,    SEC_GAMEMASTER, Console::No },
            { "bristle", HandleBristle, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_razorlash_rework()
{
    RegisterDungeonReworkCreatureAI(boss_razorlash_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_razorlash_hedgeroot, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}

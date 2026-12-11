/*
 * mod-dungeon-bosses, Razorfen Kraul D1: Roogug (6168), slot 0 (encounter 438), the teaching boss, moved onto the trunk
 * (2018.5, 1508.9) o 1.93 by rev_roogug_razorfen_kraul.sql (rule 95; Geomancer 87289, Handler 87286 and Defenders
 * 87294, 87351 hidden, s7 #15 A, #16 A). Normal at 26, heroic at 60. Build spec: docs/dungeons/razorfen-kraul-rework.md
 * "Roogug" (S:89-244, Build spec 220-244), rulings 4-7; HANDOFF s3.5 D1 and its kick table, s3.6, s3.8, s3.9 rows 1
 * and 2, s7 #9 A, s10. Bound by apps/dbc-tools source/npcs/razorfen_kraul/roogug.py (S0's binding, his spells and the
 * slick stalker 301880); numbers and rules in RoogugLogic.h; health RazorfenKraulRework.h Health::kRoogug.
 *
 *   Pour        first at 6 s, every 12 s: the thrown vial (look) and a 5 yd slick at a random player's feet, the tank
 *               included (two under two players after the Swig). A slick is a telegraph-only zone of the one
 *               PuddleField (rule 85; tag 750, yellow, its fill timed to the Spark's landing) with the amber quad on
 *               a stalker. Unlit it does nothing; it evaporates after 8 s on normal and stays on heroic until lit.
 *   Spark       1 s after the Pour: a 3 s Nature bar at the Pour's first slick, on the kit latch (rule 86). Kickable:
 *               the descriptor's interrupt, the reward on normal; on heroic its priority is switched per cast
 *               (F17, BM-R1 README): 3 when a slick of the Pour would light a chain of 2 or more, else 0 (do not
 *               kick). Landed, it lights the Pour's slicks (heroic: each with every unlit slick it touches, centers
 *               within 10 yd, through unlit slicks only). Kicked, nothing lights.
 *   Lighting    each lighting slick: 40% (heroic 60%) and Weakened to every player inside (tag 755 for the Spark's
 *               own slicks, 756 for those lit by touch, 757 for those the Belch lit), a Flash of 5% (heroic 8%) to
 *               everyone per slick lit (unavoidable, one summed script hit), then a burning pool for 10 s (heroic
 *               20 s) at 5% (heroic 20%) a second inside, no Weakened (tag 751, red).
 *   Swig        at 50%: a 2 s Physical bar that must land, the yell and the emote; Fire-Belly for the fight: Heartburn
 *               3% (heroic 5%) to everyone every 3 s (unavoidable). The Belch first 6 s after it, then every 12 s;
 *               the Pours resume 12 s after it (a Belch falls between two Pours).
 *   Belch       a 2 s Fire bar that must land, at a random player (tank included), and a registry cone of 60 degrees,
 *               20 yd from him toward that player: 30% (heroic 50%) and Weakened (tag 760). Heroic: the cone lights
 *               every unlit slick it crosses, each with its chain; its carrier is given Avoid circles at every live
 *               slick (s7 #9 A, F18; G1 row 2's drop=avoid,clear) so the bot turns the cone off the slicks.
 *   Bolt        the stock filler kept as a copy (rule 84): a 3 s Nature bar at his victim that never runs into a timed
 *               bar, not kickable (Spark is his one kick); 5% (heroic 8%) of the tank row.
 *   Heroic      bots Spread 10 yd 1.5 s before each Pour (tag 754).
 *   Tank        while he stands in a slick, a tank-only ParkTogether circle on a clean spot (one CleanSpot, rules 89,
 *               92; tag 758) leads him out.
 *
 * Every firing logs one INFO line "razorfen-kraul-build roogug <mechanic> hp=<pct> t=<s> ..."; `.dbtest kraul roogug
 * <mechanic>` fires one (pour, swig, belch, bolt) and `state` prints the fight. Mirrored stock code (AGENTS.md credit
 * rule): none.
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
#include "Player.h"
#include "RazorfenKraulKit.h"
#include "RazorfenKraulRework.h"
#include "RazorfenKraulTestCommand.h"
#include "RoogugLogic.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace RazorfenKraulRework;
using namespace RazorfenKraulRoogug;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "roogug";
    uint32 constexpr kEvaporateDespawnMs = 1500;    // the dust plays before the stalker goes

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    uint32 RandomIndex(std::size_t n)
    {
        return n == 0 ? 0 : urand(0, uint32(n - 1));
    }

    DungeonKit::BarSpec constexpr kSparkBar{ .spell = SPELL_SPARK, .tag = BAR_SPARK, .name = "spark", .kickable = true,
        .retryMs = Tune::kBarRetryMs };
    DungeonKit::BarSpec constexpr kSwigBar{ .spell = SPELL_SWIG, .tag = BAR_SWIG, .name = "swig",
        .retryMs = Tune::kBarRetryMs };
    DungeonKit::BarSpec constexpr kBelchBar{ .spell = SPELL_BELCH, .tag = BAR_BELCH, .name = "belch",
        .retryMs = Tune::kBarRetryMs };
    DungeonKit::BarSpec constexpr kBoltBar{ .spell = SPELL_LIGHTNING_BOLT, .tag = BAR_BOLT, .name = "bolt",
        .retryMs = Tune::kBarRetryMs };
}

// Roogug 6168
struct boss_roogug_rework : public BossAI
{
    explicit boss_roogug_rework(Creature* creature)
        : BossAI(creature, BOSS_ROOGUG), _arena(RoogugArena(), LeashOptions(kKey)), _room(RoogugArena()),
          _bounds(FloorBounds(BOSS_ROOGUG)), _clean(BOSS_ROOGUG), _slicks(Ms(Tune::kBurnTickMs)),
          _bars(kLogDungeon, kKey)
    {
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
        _arena.Reset();
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _pourAt = Tune::kPourFirstMs;
        _spreadAt = _heroic ? Tune::kPourFirstMs - Tune::kSpreadLeadMs : 0;
        _boltAt = Tune::kBoltFirstMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_ROOGUG;
        Mechanic::BeginEncounter(me, options);
        Describe();
        Mechanic::NoteNextCastIn(me, SPELL_SPARK, Ms(Tune::kPourFirstMs + Tune::kSparkDelayMs));
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Talk(TEXT_AGGRO);
        Log("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} pours={} lit={} kicked={}", uint32(why), _pours, _lit, _kicked));
        Cleanup("evade");
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        Talk(TEXT_DEATH);
        Log("death", Acore::StringFormat("killer={} pours={} slicks={} lit={} kicked={} belches={} bolts={}",
            killer ? killer->GetName() : "-", _pours, _slicksMade, _lit, _kicked, _belches, _bolts));
        _arena.Reset();
        _bars.Reset();
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // The slick stalkers are scenery: never zoned into the fight (BossAI::JustSummoned would); the SummonSet keeps
    // them (rule 87).
    void JustSummoned(Creature* /*summon*/) override
    {
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon)
            _stalkers.Remove(summon->GetGUID());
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

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_POUR:
                _pourAt = _now;
                break;
            case ACTION_TEST_SWIG:
                _forceSwig = true;
                break;
            case ACTION_TEST_BELCH:
                if (_swigged)
                    _belchAt = _now;
                break;
            case ACTION_TEST_BOLT:
                _boltAt = _now;
                _forceBolt = true;
                break;
            default:
                break;
        }
    }

    uint32 GetData(uint32 id) const override
    {
        switch (id)
        {
            case DATA_TEST_ENGAGED:
                return _engaged ? 1 : 0;
            case DATA_TEST_POURS:
                return _pours;
            case DATA_TEST_SLICKS:
                return uint32(_slickRecs.size());
            case DATA_TEST_LIT:
                return _lit;
            case DATA_TEST_KICKED:
                return _kicked;
            case DATA_TEST_SWIGGED:
                return _swigged ? 1 : 0;
            case DATA_TEST_BELCHES:
                return _belches;
            default:
                return 0;
        }
    }

    // `.dbtest kraul roogug state`.
    std::string DescribeState() const
    {
        uint32 burning = 0;
        for (SlickRec const& s : _slickRecs)
            burning += s.lit ? 1 : 0;
        return Acore::StringFormat("engaged={} heroic={} now={} swigged={} | pour in {} spark {} belch in {} "
            "bolt in {} | pours={} slicks={} (burning {}) lit={} kicked={} belches={} bolts={} heartburns={} park={}",
            _engaged ? 1 : 0, _heroic ? 1 : 0, _now, _swigged ? 1 : 0, Until(_pourAt),
            _spark.active ? Until(_spark.at) : std::string("-"), _swigged ? Until(_belchAt) : std::string("-"),
            Until(_boltAt), _pours, _slickRecs.size(), burning, _lit, _kicked, _belches, _bolts, _heartburns,
            _park ? 1 : 0);
    }

    void UpdateAI(uint32 diff) override
    {
        RazorfenKraulRework::NoAssist(me);     // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        // The clock, the slicks, the pulses and the park move every tick, cast bar or not.
        _now += diff;
        UpdateSlicks(diff);
        UpdateHeartburn();
        UpdatePark(diff);
        if (_heroic && _spreadAt && _now >= _spreadAt && !_swigging)
            Spread();
        if (_now >= _pourAt && !_swigging)
            Pour();

        if (auto r = _bars.Check(me))      // every tick, before the gate (rule 86)
            OnBarEnded(*r);
        if (_bars.Busy(me))
            return;

        if (_spark.active && _now >= _spark.at && StartSpark())
            return;
        if (!_swigged && !_swigging && !SparkSoon() && (_forceSwig || me->HealthBelowPct(int32(Tune::kSwigAtPct)))
            && StartSwig())
            return;
        if (_swigged && _now >= _belchAt && StartBelch())
            return;
        if (_now >= _boltAt && (_forceBolt || BoltFits(_now, NextTimedBarAt())) && StartBolt())
            return;
        if (!_bars.Busy(me))
            DoMeleeAttackIfReady();
    }

private:
    struct SlickRec
    {
        uint32 puddle = 0;          // the PuddleField id (it changes when the slick lights)
        uint32 pour = 0;            // the Pour that threw it
        Vec2 at;
        float z = 0.f;
        bool lit = false;
        ObjectGuid stalker;
    };

    struct PendingSpark
    {
        bool active = false;
        uint32 pour = 0;
        uint32 at = 0;
    };

    // ---- logs ------------------------------------------------------------------------------------------------------

    void Log(char const* mechanic, std::string const& detail = {}) const
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, Acore::StringFormat("hp={:.0f} t={:.1f} {}",
            me->GetHealthPct(), float(_now) / 1000.f, detail));
    }

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    // ---- picks (rule 5: on his room's floor, in its z band; rule 93: the tank included) ---------------------------

    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player))
                out.push_back(player);
        }
        return out;
    }

    std::vector<Player*> RoomPlayers() const
    {
        std::vector<Player*> out;
        for (Player* player : FightPlayers())
            if (_room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        return out;
    }

    // `n` distinct players picked uniformly (rule 27), fewer when fewer stand in the room.
    std::vector<Player*> PickPlayers(uint32 n) const
    {
        std::vector<Player*> pool = RoomPlayers();
        std::vector<Player*> out;
        while (out.size() < n && !pool.empty())
        {
            std::size_t const i = RandomIndex(pool.size());
            out.push_back(pool[i]);
            pool.erase(pool.begin() + i);
        }
        return out;
    }

    bool InSlick(SlickRec const& s, WorldObject const* o) const
    {
        return DungeonKit::Distance(s.at, DungeonKit::PlaneOf(o)) <= Tune::kSlickRadiusYd
            && std::fabs(o->GetPositionZ() - s.z) <= Tune::kSlickZBandYd;
    }

    // ---- the slicks (rule 85: one PuddleField) ---------------------------------------------------------------------

    std::vector<SlickPoint> Points() const
    {
        std::vector<SlickPoint> out;
        out.reserve(_slickRecs.size());
        for (SlickRec const& s : _slickRecs)
            out.push_back({ s.at, s.z, s.lit });
        return out;
    }

    DungeonKit::PuddleSpec UnlitSpec(uint32 armMs) const
    {
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kSlickRadiusYd;
        spec.armAfter = Ms(armMs);
        uint32 const unlit = Tune::kSlickUnlitMs(_heroic);
        spec.life = unlit ? Ms(std::max(unlit, armMs + 1)) : Milliseconds(0);
        spec.color = BossMechanics::Color::Yellow;     // amber ground, never the lit red (s7 #34 A)
        spec.tag = TAG_POUR;
        return spec;
    }

    DungeonKit::PuddleSpec LitSpec() const
    {
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kSlickRadiusYd;
        spec.armAfter = Ms(250);
        spec.life = Ms(Tune::kBurnMs(_heroic));
        spec.color = BossMechanics::Color::Red;
        spec.fillTimer = false;
        spec.tag = TAG_BURN;
        return spec;
    }

    void Pour()
    {
        _pourAt = NextDue(_pourAt, Tune::kPourEveryMs, _now);
        if (_heroic)
            _spreadAt = _pourAt - Tune::kSpreadLeadMs;
        std::vector<Player*> const targets = PickPlayers(PourCount(_swigged));
        if (targets.empty())
        {
            Log("pour-none", "no player in the room");
            return;
        }
        ++_pours;
        // The cap (RB-57): the oldest unlit slicks evaporate first.
        for (uint32 over = SlicksOverCap(uint32(_slickRecs.size()), uint32(targets.size())); over > 0; --over)
        {
            auto it = std::find_if(_slickRecs.begin(), _slickRecs.end(), [](SlickRec const& s) { return !s.lit; });
            if (it == _slickRecs.end())
                break;
            Log("slick-capped", Acore::StringFormat("max={}", Tune::kMaxSlicks));
            EndSlick(*it, true);
            _slickRecs.erase(it);
        }

        uint32 const armMs = Tune::kSparkDelayMs + Tune::kSparkCastMs;     // the fill runs to the Spark's landing
        std::string names;
        for (Player* target : targets)
        {
            me->CastSpell(target, SPELL_POUR, true);
            Position const spot = target->GetPosition();
            DungeonKit::PuddleSet::AddResult const added = _slicks.Add(me, spot, UnlitSpec(armMs));
            if (!added.id)
                continue;
            SlickRec rec;
            rec.puddle = added.id;
            rec.pour = _pours;
            rec.at = DungeonKit::PlaneOf(target);
            rec.z = spot.GetPositionZ();
            if (TempSummon* stalker = me->SummonCreature(NPC_ROOGUG_SLICK, spot, TEMPSUMMON_MANUAL_DESPAWN))
            {
                stalker->SetReactState(REACT_PASSIVE);
                stalker->CastSpell(stalker, SPELL_SLICK_LOOK, true);
                _stalkers.Add(stalker);
                rec.stalker = stalker->GetGUID();
            }
            _slickRecs.push_back(rec);
            ++_slicksMade;
            Talk(TEXT_POUR, target);
            names += Acore::StringFormat(" {}", target->GetName());
        }
        _spark = { true, _pours, _now + Tune::kSparkDelayMs };
        Mechanic::NoteNextCastIn(me, SPELL_SPARK, Ms(Tune::kSparkDelayMs));
        Log("pour", Acore::StringFormat("count={} slicks={} live={} under:{}", _pours, targets.size(),
            _slickRecs.size(), names));
    }

    // Normal's evaporation and every burn-out: a slick whose puddle is gone ends; the burning ones tick.
    void UpdateSlicks(uint32 diff)
    {
        GuidSet burning;
        _slicks.Update(me, diff, [this, &burning](Player* player, uint32 /*msInside*/)
        {
            for (SlickRec const& s : _slickRecs)
                if (s.lit && InSlick(s, player))
                {
                    burning.insert(player->GetGUID());
                    return;
                }
        });
        if (!burning.empty())
            Track(DungeonKit::RegistryHit(me, burning, HitSpec(Tune::kBurnPct(_heroic), SPELL_BURN, TAG_BURN,
                false)));

        for (std::size_t i = _slickRecs.size(); i-- > 0;)
        {
            SlickRec& s = _slickRecs[i];
            if (_slicks.Find(s.puddle))
                continue;
            Log(s.lit ? "burn-out" : "evaporate", Acore::StringFormat("pour={} at=({:.1f}, {:.1f})", s.pour, s.at.x,
                s.at.y));
            EndSlick(s, !s.lit);
            _slickRecs.erase(_slickRecs.begin() + i);
        }
        if (_spark.active && !PourHasUnlit(_spark.pour))
            _spark.active = false;      // its slicks evaporated (or the cap took them) before the Spark
    }

    // Removes the slick's puddle (if live) and its stalker (`dust`: the evaporation look first).
    void EndSlick(SlickRec const& s, bool dust)
    {
        if (_slicks.Find(s.puddle))
            _slicks.Remove(me, s.puddle);
        if (Creature* stalker = ObjectAccessor::GetCreature(*me, s.stalker))
        {
            if (dust)
            {
                stalker->RemoveAurasDueToSpell(SPELL_SLICK_LOOK);
                stalker->CastSpell(stalker, SPELL_EVAPORATE_LOOK, true);
                stalker->DespawnOrUnsummon(Ms(kEvaporateDespawnMs));
            }
            else
                stalker->DespawnOrUnsummon();
        }
    }

    bool PourHasUnlit(uint32 pour) const
    {
        for (SlickRec const& s : _slickRecs)
            if (s.pour == pour && !s.lit)
                return true;
        return false;
    }

    std::vector<std::size_t> PourSeeds(uint32 pour) const
    {
        std::vector<std::size_t> seeds;
        for (std::size_t i = 0; i < _slickRecs.size(); ++i)
            if (_slickRecs[i].pour == pour && !_slickRecs[i].lit)
                seeds.push_back(i);
        return seeds;
    }

    // Lights the slicks at `seeds` (heroic: each with its unlit chain). `seedTag` is the hit tag of the seeds
    // themselves (755 for the Spark, 757 for the Belch); the slicks lit by touch take 756 (the Belch's chain keeps
    // 757). One Flash per slick lit, summed, to everyone.
    void Light(std::vector<std::size_t> const& seeds, uint32 seedTag, char const* source)
    {
        std::vector<SlickPoint> const points = Points();
        std::vector<std::size_t> const lit = _heroic ? UnlitChain(points, seeds, Tune::kChainTouchYd)
            : UnlitChain(points, seeds, -1.f);     // normal: no touch, the seeds alone
        if (lit.empty())
            return;
        std::vector<bool> isSeed(_slickRecs.size(), false);
        for (std::size_t s : seeds)
            if (s < isSeed.size())
                isSeed[s] = true;

        GuidSet seedHit;
        GuidSet chainHit;
        std::vector<Player*> const players = FightPlayers();
        for (std::size_t i : lit)
        {
            SlickRec& s = _slickRecs[i];
            for (Player* player : players)
                if (InSlick(s, player))
                {
                    if (isSeed[i] || seedTag == TAG_CHAIN_BELCH)
                        seedHit.insert(player->GetGUID());
                    else
                        chainHit.insert(player->GetGUID());
                }
            _slicks.Remove(me, s.puddle);
            DungeonKit::PuddleSet::AddResult const added = _slicks.Add(me, Position(s.at.x, s.at.y, s.z),
                LitSpec());
            s.puddle = added.id;
            s.lit = true;
            if (Creature* stalker = ObjectAccessor::GetCreature(*me, s.stalker))
            {
                stalker->RemoveAurasDueToSpell(SPELL_SLICK_LOOK);
                stalker->CastSpell(stalker, SPELL_BURN_LOOK, true);
            }
        }
        for (ObjectGuid const& guid : seedHit)
            chainHit.erase(guid);   // one lighting hit a player, the seed's tag first
        float const pct = Tune::kSparkPct(_heroic);
        if (!seedHit.empty())
            Track(DungeonKit::RegistryHit(me, seedHit, HitSpec(pct, SPELL_SPARK_HIT, seedTag, true)));
        if (!chainHit.empty())
            Track(DungeonKit::RegistryHit(me, chainHit, HitSpec(pct, SPELL_SPARK_HIT, TAG_CHAIN, true)));

        float const flash = FlashTotalPct(_heroic, lit.size());
        for (Player* player : players)
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, flash));
            if (amount > 0)
                me->CastCustomSpell(player, SPELL_FLASH, &amount, nullptr, nullptr, true);
        }
        _lit += uint32(lit.size());
        Log("light", Acore::StringFormat("by={} seeds={} lit={} chained={} inside={} flash={:.0f} live={}", source,
            seeds.size(), lit.size(), lit.size() - std::min(lit.size(), seeds.size()), seedHit.size() + chainHit.size(),
            flash, _slickRecs.size()));
    }

    // ---- Spark (the kit latch, rule 86; F17) -----------------------------------------------------------------------

    bool SparkSoon() const
    {
        return _spark.active && _spark.at <= _now + Tune::kSwigCastMs;
    }

    bool StartSpark()
    {
        std::vector<std::size_t> const seeds = PourSeeds(_spark.pour);
        if (seeds.empty())
        {
            _spark.active = false;
            return false;
        }
        std::size_t const chain = LargestSeedChain(Points(), seeds, Tune::kChainTouchYd);
        uint8 const kick = SparkKickPriority(_heroic, chain);
        if (_heroic)
            Mechanic::EditDescriptor(me, [kick](BossMechanics::Descriptor& d)
            {
                for (BossMechanics::InterruptEntry& e : d.interrupts)
                    if (e.spellId == SPELL_SPARK)
                        e.priority = kick;
            });
        Unit* target = ObjectAccessor::GetCreature(*me, _slickRecs[seeds.front()].stalker);
        if (!target)
            target = me;
        DungeonKit::BarStart const started = _bars.Start(me, target, kSparkBar);
        if (started != DungeonKit::BarStart::Started)
        {
            _spark.at = _now + DungeonKit::BarLatch::RetryMs(kSparkBar);
            return false;
        }
        _sparkCasting = _spark.pour;
        Log("spark", Acore::StringFormat("pour={} slicks={} chain={} kick={}", _spark.pour, seeds.size(), chain,
            uint32(kick)));
        return true;
    }

    // ---- Swig, Fire-Belly, Heartburn --------------------------------------------------------------------------------

    bool StartSwig()
    {
        if (_bars.Start(me, me, kSwigBar) != DungeonKit::BarStart::Started)
            return false;
        _swigging = true;
        Talk(TEXT_SWIG);
        Talk(TEXT_SWIG_EMOTE);
        Log("swig", Acore::StringFormat("forced={}", me->HealthAbovePct(int32(Tune::kSwigAtPct)) ? 1 : 0));
        return true;
    }

    void OnSwigLanded()
    {
        _swigging = false;
        _swigged = true;
        _forceSwig = false;
        me->CastSpell(me, SPELL_FIRE_BELLY, true);
        AfterSwig const beats = BeatsAfterSwig(_now);
        _belchAt = beats.belchAt;
        _pourAt = beats.pourAt;
        if (_heroic)
            _spreadAt = _pourAt - Tune::kSpreadLeadMs;
        _heartburnAt = _now + Tune::kHeartburnEveryMs;
        Log("fire-belly", Acore::StringFormat("belch_in={} pour_in={}", _belchAt - _now, _pourAt - _now));
    }

    void UpdateHeartburn()
    {
        if (!_swigged || _now < _heartburnAt)
            return;
        _heartburnAt = NextDue(_heartburnAt, Tune::kHeartburnEveryMs, _now);
        if (!me->HasAura(SPELL_FIRE_BELLY))
            me->CastSpell(me, SPELL_FIRE_BELLY, true);      // reasserted (rule 25)
        float const pct = Tune::kHeartburnPct(_heroic);
        uint32 hit = 0;
        for (Player* player : FightPlayers())
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            if (amount > 0)
            {
                me->CastCustomSpell(player, SPELL_HEARTBURN, &amount, nullptr, nullptr, true);
                ++hit;
            }
        }
        ++_heartburns;
        if (_heartburns == 1 || _heartburns % 10 == 0)
            Log("heartburn", Acore::StringFormat("count={} players={} pct={:.0f}", _heartburns, hit, pct));
    }

    // ---- Phlogiston Belch -------------------------------------------------------------------------------------------

    bool StartBelch()
    {
        std::vector<Player*> const picked = PickPlayers(1);
        if (picked.empty())
        {
            _belchAt = _now + Tune::kBarRetryMs;
            return false;
        }
        Player* target = picked.front();
        if (_bars.Start(me, target, kBelchBar) != DungeonKit::BarStart::Started)
        {
            _belchAt = _now + DungeonKit::BarLatch::RetryMs(kBelchBar);
            return false;
        }
        _belchAt = NextDue(_belchAt, Tune::kBelchEveryMs, _now);
        ++_belches;
        _belchTarget = target->GetGUID();

        // RB-36: one shape for the registry cone and the heroic slick query at the landing.
        BossMechanics::ZoneSpec zone = BossMechanics::Shapes::Cone(BossMechanics::Anchor(me), Tune::kBelchAngleDeg,
            Tune::kBelchLengthYd);
        zone.to = BossMechanics::Anchor(target);
        _belchShape = zone.shape;
        float const pct = Tune::kBelchPct(_heroic);
        MechanicRef ref = Mechanic::Zone(me, zone, Ms(Tune::kBelchCastMs));
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_BELCH_HIT).Weakened().Within(_bounds)
            .Tag(TAG_BELCH);
        std::size_t avoided = 0;
        if (_heroic)
        {
            // s7 #9 A (F18), G1 row 2 `drop=avoid,clear`: the carrier stands so the cone misses every live slick.
            BossMechanics::DropSpotRule rule;
            for (SlickRec const& s : _slickRecs)
            {
                rule.Avoid(Position(s.at.x, s.at.y, s.z), Tune::kSlickRadiusYd);
                ++avoided;
            }
            rule.ClearLine().Within(_bounds);
            ref.DropSpot(rule);
        }
        Track(ref.Handle());
        Log("belch", Acore::StringFormat("count={} target={} tank={} avoid={} pct={:.0f}", _belches, target->GetName(),
            target == me->GetVictim() ? 1 : 0, avoided, pct));
        return true;
    }

    // Heroic: the landed Belch lights every unlit slick its cone crosses, each with its chain.
    void LightByBelch()
    {
        if (!_heroic)
            return;
        Position pose = me->GetPosition();
        if (Unit* target = ObjectAccessor::GetUnit(*me, _belchTarget))
            pose.SetOrientation(me->GetAbsoluteAngle(target));
        std::vector<std::size_t> seeds;
        for (uint32 puddle : _slicks.Touching(_belchShape, pose))
            for (std::size_t i = 0; i < _slickRecs.size(); ++i)
                if (_slickRecs[i].puddle == puddle && !_slickRecs[i].lit)
                    seeds.push_back(i);
        if (seeds.empty())
            return;
        Light(seeds, TAG_CHAIN_BELCH, "belch");
    }

    // ---- Lightning Bolt (the filler) --------------------------------------------------------------------------------

    // The next timed bar: the next Pour's Spark, a pending Spark, the Belch; with the Swig near (within 5% of his
    // health) the filler waits, so the Swig is never held behind a bolt.
    uint32 NextTimedBarAt() const
    {
        if (!_swigged && me->HealthBelowPct(int32(Tune::kSwigAtPct) + 5))
            return _now;
        uint32 next = _pourAt + Tune::kSparkDelayMs;
        if (_spark.active)
            next = std::min(next, _spark.at);
        if (_swigged)
            next = std::min(next, _belchAt);
        return next;
    }

    bool StartBolt()
    {
        Unit* victim = me->GetVictim();
        _forceBolt = false;
        if (!victim || !victim->IsPlayer())
        {
            _boltAt = _now + Tune::kBarRetryMs;
            return false;
        }
        if (_bars.Start(me, victim, kBoltBar) != DungeonKit::BarStart::Started)
        {
            _boltAt = _now + DungeonKit::BarLatch::RetryMs(kBoltBar);
            return false;
        }
        _boltAt = NextDue(_boltAt, Tune::kBoltEveryMs, _now);
        ++_bolts;
        return true;
    }

    void BoltLanded(ObjectGuid target)
    {
        Player* player = ObjectAccessor::GetPlayer(*me, target);
        if (!CountsAsPlayer(player))
            return;
        int32 const amount = int32(DungeonKit::RefFlatOn(me, player, Tune::kBoltPct(_heroic)));
        if (amount > 0)
            me->CastCustomSpell(player, SPELL_LIGHTNING_BOLT_HIT, &amount, nullptr, nullptr, true);
        Log("bolt", Acore::StringFormat("count={} target={} amount={}", _bolts, player->GetName(), amount));
    }

    // ---- the latch's results (rule 86) ------------------------------------------------------------------------------

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        switch (r.tag)
        {
            case BAR_SPARK:
            {
                // The Pour this bar was cast for (a new Pour may have come while it ran).
                bool const current = _spark.active && _spark.pour == _sparkCasting;
                if (r.Landed())
                {
                    if (current)
                        _spark.active = false;
                    Light(PourSeeds(_sparkCasting), TAG_LIGHT, "spark");
                    return;
                }
                if (r.CountsAsKick())
                {
                    if (current)
                        _spark.active = false;
                    ++_kicked;
                    Log("spark-kicked", Acore::StringFormat("pour={} end={} kicked={}", _sparkCasting, uint32(r.end),
                        _kicked));
                    return;
                }
                if (r.end == DungeonKit::BarEnd::Died)
                {
                    _spark.active = false;
                    return;
                }
                if (r.retryMs && current)
                    _spark.at = _now + r.retryMs;
                return;
            }
            case BAR_SWIG:
                if (r.Landed())
                    OnSwigLanded();
                else if (r.end != DungeonKit::BarEnd::Died)
                    _swigging = false;      // tried again on the next free tick (must land, rule 15)
                return;
            case BAR_BELCH:
                // The registry cone resolves on its own (it is drawn, so it lands); the heroic lighting follows it.
                if (r.end != DungeonKit::BarEnd::Died)
                    LightByBelch();
                _belchTarget.Clear();
                return;
            case BAR_BOLT:
                if (r.Landed())
                    BoltLanded(ObjectGuid(r.target));
                else if (r.retryMs)
                    _boltAt = _now + r.retryMs;
                return;
            default:
                return;
        }
    }

    // ---- heroic Spread ----------------------------------------------------------------------------------------------

    void Spread()
    {
        _spreadAt = 0;      // set again by the next Pour
        MechanicRef ref = Mechanic::Spread(me, Tune::kSpreadYd, Ms(Tune::kSpreadLeadMs));
        ref.Within(_bounds).Tag(TAG_SPREAD);
        Track(ref.Handle());
    }

    // ---- the tank's park (rules 89, 92) -----------------------------------------------------------------------------

    void UpdatePark(uint32 diff)
    {
        _parkCheckMs += diff;
        if (_parkCheckMs < Tune::kParkCheckMs)
            return;
        _parkCheckMs = 0;
        bool inSlick = false;
        for (SlickRec const& s : _slickRecs)
            if (InSlick(s, me))
                inSlick = true;
        if (!inSlick)
        {
            CancelPark();
            return;
        }
        _clean.Clear();
        for (SlickRec const& s : _slickRecs)
            _clean.AddCircle(Position(s.at.x, s.at.y, s.z), Tune::kSlickRadiusYd);
        bool const fresh = _park && _now < _parkUntil && _parkAt
            && _clean.Clean(me, *_parkAt, me->GetCombatReach());
        if (fresh)
            return;
        CancelPark();
        std::optional<Position> const spot = _clean.Pick(me, me->GetPosition(), Tune::kParkSearchYd, 2.f, 12,
            me->GetCombatReach());
        if (!spot)
        {
            Log("park-none", "no clean spot within reach");
            return;
        }
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(*spot), Tune::kParkYd, Ms(Tune::kParkLifeMs));
        ref.ParkTogether(me).ParkClear().NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        _parkAt = *spot;
        _parkUntil = _now + Tune::kParkLifeMs;
        Log("park", Acore::StringFormat("at=({:.1f}, {:.1f})", spot->GetPositionX(), spot->GetPositionY()));
    }

    void CancelPark()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
        _parkAt.reset();
    }

    // ---- descriptor, bookkeeping, cleanup ---------------------------------------------------------------------------

    // Boss data (S "Bots"; the kick table): Spark is the interrupt (normal: the reward; heroic: switched per cast,
    // F17). Nothing is dispelled. No kill order.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.interrupts.emplace_back(0u, uint32(SPELL_SPARK), _heroic ? Tune::kKickPriorityHold : Tune::kKickPriority,
            Ms(Tune::kPourEveryMs));
        Mechanic::Describe(me, std::move(d));
    }

    DungeonKit::RegistryHitSpec HitSpec(float pct, uint32 spellId, uint32 tag, bool weakened) const
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;         // rule 17: the tank row on the tank
        spec.school = SPELL_SCHOOL_FIRE;
        spec.spellId = spellId;
        spec.weakened = weakened;
        spec.tag = tag;
        return spec;
    }

    void Track(MechanicHandle handle)
    {
        if (handle)
            _live.push_back(handle);
    }

    // RB-1: everything of the pull in one place: the bars, the registry handles, the slicks and their stalkers, the
    // park, Fire-Belly, the clocks and the counters.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        CancelPark();
        _slicks.Clear(me);
        _slickRecs.clear();
        _stalkers.DespawnAll(me);
        _clean.Clear();
        me->RemoveAurasDueToSpell(SPELL_FIRE_BELLY);
        _engaged = false;
        _swigged = false;
        _swigging = false;
        _forceSwig = false;
        _forceBolt = false;
        _spark = {};
        _sparkCasting = 0;
        _belchTarget.Clear();
        _now = 0;
        _pourAt = 0;
        _spreadAt = 0;
        _belchAt = 0;
        _boltAt = 0;
        _heartburnAt = 0;
        _parkCheckMs = 0;
        _parkUntil = 0;
        _pours = 0;
        _slicksMade = 0;
        _lit = 0;
        _kicked = 0;
        _belches = 0;
        _bolts = 0;
        _heartburns = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    Arena const _room;
    BossMechanics::SpotBounds const _bounds;
    RazorfenKraulKit::CleanSpot _clean;
    DungeonKit::PuddleField _slicks;
    DungeonKit::BarLatch _bars;
    RazorfenKraulKit::SummonSet _stalkers;
    std::vector<SlickRec> _slickRecs;
    std::vector<MechanicHandle> _live;
    PendingSpark _spark;
    uint32 _sparkCasting = 0;      // the Pour of the Spark on the bar
    BossMechanics::Shape _belchShape;
    ObjectGuid _belchTarget;
    MechanicHandle _park;
    std::optional<Position> _parkAt;
    uint32 _parkUntil = 0;
    uint32 _parkCheckMs = 0;
    uint32 _now = 0;
    uint32 _pourAt = 0;
    uint32 _spreadAt = 0;
    uint32 _belchAt = 0;
    uint32 _boltAt = 0;
    uint32 _heartburnAt = 0;
    uint32 _pours = 0;
    uint32 _slicksMade = 0;
    uint32 _lit = 0;
    uint32 _kicked = 0;
    uint32 _belches = 0;
    uint32 _bolts = 0;
    uint32 _heartburns = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _swigged = false;
    bool _swigging = false;
    bool _forceSwig = false;
    bool _forceBolt = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest kraul roogug <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_roogug_rework* RoogugAI(ChatHandler* handler)
    {
        Creature* boss = RazorfenKraulTest::FindBoss(handler, NPC_ROOGUG);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_roogug_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Roogug does not run boss_roogug_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_roogug_rework* ai = RoogugAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Roogug is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("roogug {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return RazorfenKraulTest::ShowBossInfo(handler, NPC_ROOGUG, BOSS_ROOGUG);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_roogug_rework* ai = RoogugAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("roogug: {}", ai->DescribeState());
        return true;
    }

    bool HandlePour(ChatHandler* handler) { return Fire(handler, ACTION_TEST_POUR, "pour"); }
    bool HandleSwig(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SWIG, "swig"); }
    bool HandleBelch(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BELCH, "belch (after the swig)"); }
    bool HandleBolt(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOLT, "bolt"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "pour",  HandlePour,  SEC_GAMEMASTER, Console::No },
            { "swig",  HandleSwig,  SEC_GAMEMASTER, Console::No },
            { "belch", HandleBelch, SEC_GAMEMASTER, Console::No },
            { "bolt",  HandleBolt,  SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_roogug_rework()
{
    RegisterDungeonReworkCreatureAI(boss_roogug_rework, RazorfenKraulRework::kInstanceScriptName);
    RazorfenKraulTest::RegisterBoss("roogug", TestCommands());
}

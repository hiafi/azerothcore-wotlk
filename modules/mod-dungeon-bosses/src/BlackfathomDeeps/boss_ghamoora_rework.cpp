/*
 * mod-dungeon-bosses, Blackfathom Deeps D2: Ghamoo-ra (4887), slot SLOT_GHAMOORA (0), the giant turtle on his island
 * (guid 25732). Normal at 23 (40,000), heroic at 60 (205,000, the heroic copy). Build spec:
 * docs/dungeons/blackfathom-deeps-rework.md "Ghamoo-ra" (S:303-471, Build spec 436-471), rulings 13-19; HANDOFF s3.5
 * D2, s3.6, s3.8, s3.9 rows 2 and 3, s7 #22 A, #24 A, s10. Bound by apps/dbc-tools
 * source/npcs/blackfathom_deeps/ghamoora.py (S0's binding, his spells, the jet stalker 301926, the Water Orb 301927 and
 * the geyser stalker 301928); numbers and rules in GhamooraLogic.h; health BlackfathomDeepsRework.h Health::kGhamoora.
 *
 *   Spout       first at 15 s, every 40 s: he crawls to the island's center (kGhamooraSpoutCenter), roots, emotes
 *               (line 0) and casts a 3 s Frost bar that must land; the jet (a kit line light, 45 by 4 yd from him,
 *               F24) shows dark through the bar, then turns one full circle in 16 s (22.5 degrees a second),
 *               counter-clockwise first and alternating. It starts toward a random player. Its swept floor 1.5 s
 *               ahead is drawn (rule 103) and, with the jet, is Lethal for the bots inside the strict 5-17.8 yd orbit
 *               band (s7 #24 A, F25). A player the jet catches (once a Spout, the kit latch) takes 45% (heroic 70%)
 *               and Weakened (tag 920), gains a Drenched stack (60 s; +50% on the next Spout hit a stack; normal
 *               holds one, heroic no cap) and is thrown 15 yd out, behind the jet, onto a dry spot of the island
 *               (s7 #22 A: never into the lake). He faces the jet (his breath wears the look).
 *   Shell Spin  while the jet turns: a 5 yd persistent circle on him, 10% (heroic 25%) a second, Physical (tag 922).
 *   Spray       while the jet turns: 3% (heroic 5%) to everyone every 2 s (unavoidable).
 *   Water Orb   from 4 s, every 6 s: a 3 yd circle follows a random player (the tank included) for 4 s with the
 *               bubble on them and the emote (line 1); it drops where they stand as a lasting 3 yd orb. The drop
 *               splashes everyone for 5% (heroic 8%). A touch bursts the orb: 20% (heroic 40%), Weakened and a short
 *               knockback. Normal: orbs only between Spouts (an orb that would land in the next wind-up waits for the
 *               jet's end + 4 s), and the jet bursts every orb it sweeps, harmlessly. Heroic: orbs every 6 s always,
 *               lasting the fight; bots drop them past 18 yd between Spouts (tags 924, 925) and at the band's outer
 *               edge while the jet turns (tags 929, 930).
 *   Geysers     heroic, while the jet turns: a batch every 0.5 s of 2 (then 3, 4 ... one more each Spout) 4 yd
 *               circles at random spots within 25 yd, 2 s markers: 40%, Weakened and a 1.5 s knock up (tag 923).
 *   Bite        his melee (BaseAttackTime 2400) between Spouts.
 *
 * Every firing logs one INFO line "blackfathom-deeps-build ghamoora <mechanic> ..." (LogFiring); `.dbtest bfd ghamoora
 * <subcommand>` fires one (spout, orb) and `state` prints the fight.
 *
 * Mirrored stock code (AGENTS.md credit rule): the Spout's stand-still (REACT_PASSIVE, the target cleared, the facing
 * set by the script, then resetAttackTimer, REACT_AGGRESSIVE and the victim again) follows AzerothCore's
 * boss_lurker_below.cpp (src/server/scripts/Outland/CoilfangReservoir/SerpentShrine), authors Andrew (Nyeriah)
 * <47818697+Nyeriah@users.noreply.github.com> (a84a56536d and later) and Dan (elthehablo) (8ea3d81d69).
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
#include "DungeonKitLights.h"
#include "GhamooraLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellInfo.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace Acore::ChatCommands;
using namespace BlackfathomDeepsRework;
using namespace Ghamoora;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    uint32 constexpr kCrawlPointId = 1;
    uint32 constexpr kSyncMs = DungeonKit::TurningLights::kSyncMs;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Position CenterPos()
    {
        return Position(kGhamooraSpoutCenter.x, kGhamooraSpoutCenter.y, kGhamooraSpoutCenter.z);
    }

    Vec2 Center()
    {
        return kGhamooraSpoutCenter.XY();
    }

    // The strict orbit band (F25): the jet's, its floor's, the shell's and the geysers' bounds. BFD CLEAR2
    // (2026-12-13) bug 2: normal's bots orbit within kOrbitOuterYd (OrbitOuterYd); bot spots only.
    BossMechanics::SpotBounds Band(bool heroic)
    {
        BossMechanics::SpotBounds bounds;
        bounds.Donut(CenterPos(), Tune::kBandInnerYd, OrbitOuterYd(heroic), Tune::kIslandZMin, Tune::kIslandZMax)
            .Strict();
        return bounds;
    }

    // The heroic jet carrier's drop bounds (F28): the full 5-17.8 yd band, whatever the bots' orbit band.
    BossMechanics::SpotBounds DropBand()
    {
        BossMechanics::SpotBounds bounds;
        bounds.Donut(CenterPos(), Tune::kBandInnerYd, Tune::kBandOuterYd, Tune::kIslandZMin, Tune::kIslandZMax)
            .Strict();
        return bounds;
    }

    // The island's floor (NAVMESH 5.2: all floor within 30 yd; the throw and the geysers stay within 25).
    BossMechanics::SpotBounds Island()
    {
        BossMechanics::SpotBounds bounds;
        bounds.Circle(CenterPos(), Tune::kIslandYd, Tune::kIslandZMin, Tune::kIslandZMax);
        return bounds;
    }

    DungeonKit::BarSpec constexpr kWindupBar{ .spell = SPELL_SPOUT_WINDUP, .tag = BAR_WINDUP, .name = "spout",
        .retryMs = 500 };

    char const* PhaseName(GhamooraPhase phase)
    {
        switch (phase)
        {
            case GhamooraPhase::Crawl:
                return "crawl";
            case GhamooraPhase::Windup:
                return "windup";
            case GhamooraPhase::Jet:
                return "jet";
            default:
                return "tank";
        }
    }
}

// Ghamoo-ra 4887 (and the heroic copy)
struct boss_ghamoora_rework : public BossAI
{
    explicit boss_ghamoora_rework(Creature* creature)
        : BossAI(creature, SLOT_GHAMOORA), _arena(ArenaFor(SLOT_GHAMOORA), LeashOptions(kKey)),
          _orbs(Ms(Tune::kOrbTickMs)), _bars(kLogDungeon, kKey)
    {
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Encounter
    // ----------------------------------------------------------------------------------------------------------------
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

        Cleanup("pull");    // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _spoutAt = Tune::kSpoutFirstMs;
        _orbAt = Tune::kOrbFirstMs;
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_GHAMOORA;
        Mechanic::BeginEncounter(me, options);
        Mechanic::Describe(me, BossMechanics::Descriptor{});   // S: no kill order, no interrupt, no dispel
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} spouts={} hits={} orbs={} bursts={}", uint32(why), _spouts,
            _jetHits, _orbsMade, _bursts));
        Cleanup("evade");
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", _now, Acore::StringFormat("killer={} spouts={} hits={} orbs={} bursts={} "
            "geysers={}", killer ? killer->GetName() : "none", _spouts, _jetHits, _orbsMade, _bursts, _geysers));
        _arena.Reset();
        _bars.Reset();
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // The jet stalker, the orbs and the geyser stalkers are scenery: never zoned into the fight (BossAI::JustSummoned
    // would); the SummonSet and the lights keep them.
    void JustSummoned(Creature* /*summon*/) override
    {
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (summon)
            _helpers.Remove(summon->GetGUID());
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
            case ACTION_TEST_SPOUT:
                if (_phase == GhamooraPhase::Tank)
                    _spoutAt = _now;
                break;
            case ACTION_TEST_ORB:
                ThrowOrb(true);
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
            case DATA_TEST_SPOUTS:
                return _spouts;
            case DATA_TEST_ORBS:
                return uint32(_orbRecs.size());
            case DATA_TEST_PHASE:
                return uint32(_phase);
            default:
                return 0;
        }
    }

    // `.dbtest bfd ghamoora state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} now={} phase={} | spout in {} orb in {} | spouts={} hits={} "
            "orbs={} (live {}) bursts={} swept={} geysers={} sprays={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now,
            PhaseName(_phase), Until(_spoutAt), Until(_orbAt), _spouts, _jetHits, _orbsMade, _orbRecs.size(),
            _bursts, _swept, _geysers, _sprays);
    }

    void UpdateAI(uint32 diff) override
    {
        BlackfathomDeepsRework::NoAssist(me);      // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        // The clock and the orbs move every tick, whatever the phase.
        _now += diff;
        UpdateOrbs(diff);
        if (auto r = _bars.Check(me))      // every tick (rule 86)
            OnBarEnded(*r);
        if (_now >= _orbAt && (_heroic || _phase == GhamooraPhase::Tank))
            ThrowOrb(false);

        switch (_phase)
        {
            case GhamooraPhase::Tank:
                if (_now >= _spoutAt)
                {
                    StartCrawl();
                    return;
                }
                if (!_bars.Busy(me))
                    DoMeleeAttackIfReady();
                return;
            case GhamooraPhase::Crawl:
                UpdateCrawl();
                return;
            case GhamooraPhase::Windup:
            case GhamooraPhase::Jet:
                UpdateSpout(diff);
                return;
        }
    }

private:
    struct OrbRec
    {
        uint32 puddle = 0;          // the PuddleField id
        Vec2 at;
        float z = 0.f;
        bool jet = false;           // dropped while the jet turned (heroic; tag 930)
        ObjectGuid unit;            // the orb's look (301927)
    };

    // ---- logs ------------------------------------------------------------------------------------------------------

    void Log(char const* mechanic, std::string const& detail = {}) const
    {
        LogFiring(me, kKey, mechanic, _now, Acore::StringFormat("hp={:.0f} {}", me->GetHealthPct(), detail));
    }

    std::string Until(uint32 at) const
    {
        return at > _now ? std::to_string(at - _now) : std::string("0");
    }

    // ---- picks ------------------------------------------------------------------------------------------------------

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

    static boss_ghamoora_rework* AIOf(Creature* boss)
    {
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_ghamoora_rework*>(boss->AI());
    }

    static boss_ghamoora_rework* From(Map* map, ObjectGuid guid)
    {
        return map ? AIOf(map->GetCreature(guid)) : nullptr;
    }

    // ---- the Spout: crawl, wind-up, jet (the stand-still after boss_lurker_below.cpp) ------------------------------

    void StartCrawl()
    {
        _spoutAt = NextDue(_spoutAt, Tune::kSpoutEveryMs, _now);
        _phase = GhamooraPhase::Crawl;
        _crawlAt = _now;
        me->AttackStop();
        me->SetReactState(REACT_PASSIVE);
        me->SetTarget();
        me->GetMotionMaster()->Clear();
        me->GetMotionMaster()->MovePoint(kCrawlPointId, CenterPos());
        Log("crawl", Acore::StringFormat("spout={} from=({:.1f}, {:.1f}) next_in={}", _spouts + 1,
            me->GetPositionX(), me->GetPositionY(), _spoutAt - _now));
    }

    void UpdateCrawl()
    {
        bool const there = DungeonKit::Distance(DungeonKit::PlaneOf(me), Center()) <= Tune::kCrawlArriveYd;
        if (!there && _now < _crawlAt + Tune::kCrawlTimeoutMs)
            return;
        if (!there)
        {
            Log("crawl-timeout", Acore::StringFormat("at=({:.1f}, {:.1f})", me->GetPositionX(), me->GetPositionY()));
            me->NearTeleportTo(kGhamooraSpoutCenter.x, kGhamooraSpoutCenter.y, kGhamooraSpoutCenter.z,
                me->GetOrientation());
        }
        StartWindup();
    }

    void StartWindup()
    {
        me->GetMotionMaster()->Clear();
        me->StopMoving();
        me->SetControlled(true, UNIT_STATE_ROOT);
        _direction = SpoutDirection(_spouts);
        _spoutIndex = _spouts;
        ++_spouts;

        float bearing = me->GetOrientation();
        Player* toward = RandomPlayer(me);
        if (toward)
            bearing = DungeonKit::BearingTo(Center(), DungeonKit::PlaneOf(toward));
        me->SetFacingTo(bearing);

        if (_bars.Start(me, me, kWindupBar) != DungeonKit::BarStart::Started)
            Log("windup-refused", "the jet turns anyway");
        Talk(TEXT_SPOUT);
        me->CastSpell(me, SPELL_SHELL_LOOK, true);

        float const shell = Tune::kShellPct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(me), Tune::kShellRadiusYd, Ms(Tune::kWindupMs));
        ref.Persistent(Ms(Tune::kJetMs), Ms(Tune::kShellTickMs)).Damage(shell).TankDamage(shell)
            .School(SPELL_SCHOOL_NORMAL).Spell(SPELL_SHELL_SPIN_HIT).Within(Band(_heroic)).Tag(TAG_SHELL);
        _shell = ref.Handle();

        if (!StartJet(bearing))
            Log("jet-refused", "no stalker: the Spout ends at once");
        _phase = GhamooraPhase::Windup;
        _windupAt = _now;
        _jetEndAt = _now + SpoutLengthMs();
        _sprayAt = _now + Tune::kWindupMs + Tune::kSprayEveryMs;
        _geyserAt = _now + Tune::kWindupMs;
        _syncLeftMs = 0;
        Log("spout", Acore::StringFormat("count={} dir={} bearing={:.0f}deg toward={} pct={:.0f}", _spouts, _direction,
            bearing * 180.f / DungeonKit::kPi, toward ? toward->GetName() : "-", Tune::kSpoutPct(_heroic)));
    }

    bool StartJet(float bearing)
    {
        BossMechanics::SpotBounds const band = Band(_heroic);
        DungeonKit::TurningLightsSpec spec;
        spec.anchorUnit = me->GetGUID();
        spec.anchorPoint = CenterPos();
        spec.stalkerEntry = NPC_JET_STALKER;
        spec.count = 1;
        spec.startBearing = bearing;
        spec.degPerSec = Tune::kJetDegPerSec;
        spec.direction = _direction;
        spec.widthYd = Tune::kJetWidthYd;
        spec.lengthYd = Tune::kJetLengthYd;
        spec.zBand = Tune::kJetZBandYd;
        spec.litAfter = Ms(Tune::kWindupMs);
        spec.life = Ms(SpoutLengthMs());
        spec.latch = Ms(Tune::kJetMs);              // one hit a player a Spout
        spec.lookAhead = Ms(Tune::kLookAheadMs);
        spec.lookAheadStep = Ms(Tune::kLookAheadStepMs);
        spec.drawLookAhead = true;                  // S: the path projected
        spec.color = BossMechanics::Color::Red;
        spec.lookAheadColor = BossMechanics::Color::Yellow;
        spec.eligible = [](Player* who) { return who->IsInCombat(); };
        spec.onSpotted = [](Creature* owner, Player* who, uint8 /*light*/)
        {
            if (boss_ghamoora_rework* ai = AIOf(owner))
                ai->OnJetHit(who);
        };
        spec.onEnd = [](Creature* owner)
        {
            if (boss_ghamoora_rework* ai = AIOf(owner))
                ai->_jetEnded = true;
        };
        // s7 #24 A: Lethal for the bots, inside the strict orbit band (F25); 920 the line, 921 its floor ahead.
        // BFD CLEAR2 (2026-12-13) bug 1: ExactFacing, the bots see the jet at its facing alone. The +-15 deg facing
        // fan left a bot in the line no way out (every exit read deeper in a side pose); the jet turns at a fixed
        // rate and its future is already the look-ahead below.
        spec.configureLight = [band](MechanicRef& ref) { ref.Lethal().ExactFacing().Within(band).Tag(TAG_SPOUT); };
        spec.configureLookAhead = [band](MechanicRef& ref) { ref.Lethal().Within(band).Tag(TAG_SPOUT_FLOOR); };
        spec.dungeon = kLogDungeon;
        spec.boss = kKey;
        spec.name = "jet";
        _jetEnded = false;
        return _jet.Start(me, std::move(spec));
    }

    void UpdateSpout(uint32 diff)
    {
        _jet.Update(me, diff);
        if (_phase == GhamooraPhase::Windup && _jet.Lit())
        {
            _phase = GhamooraPhase::Jet;
            me->CastSpell(me, SPELL_SPOUT_LOOK, true);
            Log("jet", Acore::StringFormat("count={} dir={}", _spouts, _direction));
        }
        if (_phase == GhamooraPhase::Jet && _jet.Active())
        {
            if (_syncLeftMs <= diff)
            {
                _syncLeftMs = kSyncMs;
                me->SetFacingTo(_jet.BearingOf(0));     // his breath wears the jet's look
            }
            else
                _syncLeftMs -= diff;
            if (!_heroic)
                SweepOrbs(_jet.BearingOf(0));
            if (_now >= _sprayAt)
                Spray();
            if (_heroic && _now >= _geyserAt)
                GeyserBatch();
        }
        if (_jetEnded || !_jet.Active() || _now >= _jetEndAt + 1000)
            EndSpout();
    }

    // A player the jet caught (the kit latch: once a Spout).
    void OnJetHit(Player* who)
    {
        if (!CountsAsPlayer(who))
            return;
        uint32 const stacks = DungeonKit::Stacks(who, SPELL_DRENCHED);
        float const pct = SpoutPct(_heroic, stacks);
        GuidSet targets;
        targets.insert(who->GetGUID());
        Track(DungeonKit::RegistryHit(me, targets, HitSpec(pct, SPELL_SCHOOL_FROST, SPELL_SPOUT_HIT, TAG_SPOUT,
            true)));
        uint32 const drenched = DungeonKit::AddStacks(who, SPELL_DRENCHED, 1, me, Tune::kDrenchedMaxStacks(_heroic));
        ++_jetHits;
        std::string landed = "-";
        if (who->IsAlive())
            if (std::optional<Point3> spot = ThrowLanding(Center(), DungeonKit::PlaneOf(who), _direction))
                if (BlackfathomDeepsShared::Fling(who, *spot, Tune::kThrowSpeedXY, Tune::kThrowSpeedZ))
                    landed = Acore::StringFormat("({:.1f}, {:.1f})", spot->x, spot->y);
        Log("spout-hit", Acore::StringFormat("player={} stacks={} pct={:.1f} drenched={} thrown={}", who->GetName(),
            stacks, pct, drenched, landed));
    }

    void Spray()
    {
        _sprayAt = NextDue(_sprayAt, Tune::kSprayEveryMs, _now);
        float const pct = Tune::kSprayPct(_heroic);
        uint32 hit = 0;
        for (Player* player : FightPlayers())
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            if (amount > 0)
            {
                me->CastCustomSpell(player, SPELL_SPRAY, &amount, nullptr, nullptr, true);
                ++hit;
            }
        }
        ++_sprays;
        if (_sprays == 1 || _sprays % 10 == 0)
            Log("spray", Acore::StringFormat("count={} players={} pct={:.0f}", _sprays, hit, pct));
    }

    // Heroic: one batch of geysers at random spots within 25 yd (ruling 19: 2, then one more each Spout).
    void GeyserBatch()
    {
        _geyserAt = NextDue(_geyserAt, Tune::kGeyserBatchMs, _now);
        uint32 const count = GeyserCount(_spoutIndex);
        Map* map = me->GetMap();
        BossMechanics::SpotBounds const band = Band(_heroic);
        float const z = kGhamooraSpoutCenter.z;
        for (uint32 i = 0; i < count; ++i)
        {
            Vec2 const at = GeyserSpot(Center(), frand(0.f, 1.f), frand(0.f, 1.f));
            Position const spot(at.x, at.y, z);
            ObjectGuid stalker;
            if (TempSummon* look = me->SummonCreature(NPC_GEYSER_STALKER, spot, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kGeyserWarnMs + Tune::kGeyserLookMs))
            {
                look->SetReactState(REACT_PASSIVE);
                stalker = look->GetGUID();
                _helpers.Add(look);
            }
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(spot), Tune::kGeyserRadiusYd,
                Ms(Tune::kGeyserWarnMs));
            if (!ref.IsValid())
                continue;
            ref.Damage(Tune::kGeyserPct).TankDamage(Tune::kGeyserPct).School(SPELL_SCHOOL_FROST)
                .Spell(SPELL_GEYSER_HIT).Weakened().Within(band).Tag(TAG_GEYSER)
                .OnHit([](Unit* hit)
                {
                    // The knock up: straight up for 1.5 s, about 5 yd (no fall damage).
                    if (hit && hit->IsAlive())
                        hit->KnockbackFrom(hit->GetPositionX(), hit->GetPositionY(), 0.f, Tune::kGeyserKnockUpZ);
                })
                .OnResolve([map, stalker](BossMechanics::ResolveResult const& /*result*/)
                {
                    if (Creature* look = map ? map->GetCreature(stalker) : nullptr)
                        look->CastSpell(look, SPELL_GEYSER_LOOK, true);
                });
            Track(ref.Handle());
            ++_geysers;
        }
        ++_geyserBatches;
        if (_geyserBatches == 1 || _geyserBatches % 8 == 0)
            Log("geysers", Acore::StringFormat("spout={} batch={} count={} total={}", _spouts, _geyserBatches, count,
                _geysers));
    }

    void EndSpout()
    {
        if (_jet.Active())
            _jet.Stop(me);
        _jetEnded = false;
        if (_shell)
            Mechanic::Cancel(me, _shell);
        _shell = {};
        me->RemoveAurasDueToSpell(SPELL_SPOUT_LOOK);
        me->RemoveAurasDueToSpell(SPELL_SHELL_LOOK);
        me->SetControlled(false, UNIT_STATE_ROOT);
        me->SetReactState(REACT_AGGRESSIVE);
        me->resetAttackTimer();
        if (Unit* victim = me->SelectVictim())
            AttackStart(victim);
        _phase = GhamooraPhase::Tank;
        if (!_heroic)
            _orbAt = NextOrbAfterJet(_now);
        Log("spout-end", Acore::StringFormat("count={} hits={} next_in={} orb_in={}", _spouts, _jetHits,
            Until(_spoutAt), Until(_orbAt)));
    }

    // ---- Water Orb -------------------------------------------------------------------------------------------------

    BossMechanics::DropSpotRule OrbDropRule(bool jet) const
    {
        BossMechanics::DropSpotRule rule;
        if (jet)
            rule.Room(CenterPos(), Tune::kBandOuterYd).Edge().Within(DropBand());   // F28: the band's outer edge
        else
            rule.Room(CenterPos(), Tune::kOrbDropRoomYd).Edge().Within(Island());   // past 18 yd
        for (OrbRec const& o : _orbRecs)
            rule.Avoid(Position(o.at.x, o.at.y, o.z), Tune::kOrbRadiusYd + 1.f);
        return rule;
    }

    // `forced`: `.dbtest`, whatever the beat.
    void ThrowOrb(bool forced)
    {
        if (!forced)
        {
            _orbAt = NextDue(_orbAt, Tune::kOrbEveryMs, _now);
            if (!OrbFits(_heroic, _now, _spoutAt))
            {
                _orbAt = _spoutAt + SpoutLengthMs() + Tune::kOrbFirstMs;   // set again at the jet's end
                return;
            }
        }
        Player* target = RandomPlayer(me);
        if (!target)
        {
            Log("orb-none", "no player");
            return;
        }
        bool const jet = _phase != GhamooraPhase::Tank;
        DungeonKit::ImpactSpec impact;
        impact.pct = 0.f;           // telegraph only: the carrier walks it out, the orb lands with the script
        impact.tankPct = 0.f;
        impact.school = SPELL_SCHOOL_FROST;
        impact.weakened = false;
        impact.tag = jet ? TAG_ORB_CARRIER_JET : TAG_ORB_CARRIER;
        Map* map = me->GetMap();
        ObjectGuid const bossGuid = me->GetGUID();
        ObjectGuid const carrier = target->GetGUID();
        uint32 const gen = _generation;
        MechanicRef ref = DungeonKit::FollowThenLand(me, target, Tune::kOrbRadiusYd, Ms(Tune::kOrbWarnMs), impact,
            [map, bossGuid, carrier, gen, jet](Creature* /*owner*/, Position const& spot,
                BossMechanics::ResolveResult const& result)
            {
                if (result.fizzled)
                    return;
                if (boss_ghamoora_rework* ai = From(map, bossGuid))
                    if (ai->_generation == gen)
                        ai->OrbLanded(carrier, spot, jet);
            });
        if (!ref.IsValid())
        {
            Log("orb-refused", target->GetName());
            return;
        }
        ref.DropSpot(OrbDropRule(jet));
        Track(ref.Handle());
        me->CastSpell(target, SPELL_ORB_BUBBLE, true);
        Talk(TEXT_ORB, target);
        ++_orbsThrown;
        Log("orb", Acore::StringFormat("count={} carrier={} tank={} jet={} forced={}", _orbsThrown, target->GetName(),
            target == me->GetVictim() ? 1 : 0, jet ? 1 : 0, forced ? 1 : 0));
    }

    void OrbLanded(ObjectGuid carrier, Position const& spot, bool jet)
    {
        while (_orbRecs.size() >= Tune::kOrbCap)
        {
            Log("orb-capped", Acore::StringFormat("max={}", Tune::kOrbCap));
            EndOrb(_orbRecs.front());
            _orbRecs.erase(_orbRecs.begin());
        }
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kOrbRadiusYd;
        spec.armAfter = Ms(Tune::kOrbArmMs);
        spec.life = Milliseconds(0);        // until a touch (or, normal, the jet) bursts it
        spec.color = BossMechanics::Color::Red;
        spec.tag = jet ? TAG_ORB_JET : TAG_ORB;
        DungeonKit::PuddleSet::AddResult const added = _orbs.Add(me, spot, spec);
        if (!added.id)
            return;
        OrbRec rec;
        rec.puddle = added.id;
        rec.at = { spot.GetPositionX(), spot.GetPositionY() };
        rec.z = spot.GetPositionZ();
        rec.jet = jet;
        if (TempSummon* orb = me->SummonCreature(NPC_WATER_ORB, spot, TEMPSUMMON_MANUAL_DESPAWN))
        {
            orb->SetReactState(REACT_PASSIVE);
            orb->CastSpell(orb, SPELL_ORB_PATCH_LOOK, true);
            _helpers.Add(orb);
            rec.unit = orb->GetGUID();
        }
        _orbRecs.push_back(rec);
        ++_orbsMade;

        // The drop splashes everyone (unavoidable).
        float const pct = Tune::kOrbSplashPct(_heroic);
        for (Player* player : FightPlayers())
        {
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            if (amount > 0)
                me->CastCustomSpell(player, SPELL_ORB_SPLASH, &amount, nullptr, nullptr, true);
        }
        Player* who = ObjectAccessor::GetPlayer(*me, carrier);
        Log("orb-drop", Acore::StringFormat("carrier={} at=({:.1f}, {:.1f}) r={:.1f} jet={} live={}",
            who ? who->GetName() : "-", rec.at.x, rec.at.y, DungeonKit::Distance(rec.at, Center()), jet ? 1 : 0,
            _orbRecs.size()));
    }

    // A touch bursts the orb (both difficulties): every player inside it at the tick.
    void UpdateOrbs(uint32 diff)
    {
        std::vector<std::pair<ObjectGuid, uint32>> touched;
        _orbs.Update(me, diff, [this, &touched](Player* player, uint32 /*msInside*/)
        {
            if (std::optional<uint32> id = _orbs.PuddleAt(player->GetPosition()))
                touched.emplace_back(player->GetGUID(), *id);
        });
        if (touched.empty())
            return;
        float const pct = Tune::kOrbTouchPct(_heroic);
        for (std::size_t i = _orbRecs.size(); i-- > 0;)
        {
            OrbRec const rec = _orbRecs[i];
            GuidSet hit;
            for (auto const& [guid, id] : touched)
                if (id == rec.puddle)
                    hit.insert(guid);
            if (hit.empty())
                continue;
            Track(DungeonKit::RegistryHit(me, hit, HitSpec(pct, SPELL_SCHOOL_FROST, SPELL_ORB_BURST_HIT,
                rec.jet ? TAG_ORB_JET : TAG_ORB, true)));
            for (ObjectGuid const& guid : hit)
                if (Player* player = ObjectAccessor::GetPlayer(*me, guid))
                    if (player->IsAlive())
                        player->KnockbackFrom(rec.at.x, rec.at.y, Tune::kOrbKnockSpeedXY, Tune::kOrbKnockSpeedZ);
            ++_bursts;
            Log("orb-burst", Acore::StringFormat("at=({:.1f}, {:.1f}) players={} pct={:.0f} live={}", rec.at.x,
                rec.at.y, hit.size(), pct, _orbRecs.size() - 1));
            EndOrb(rec);
            _orbRecs.erase(_orbRecs.begin() + i);
        }
    }

    // Normal: the jet bursts every orb it sweeps, harmlessly.
    void SweepOrbs(float bearing)
    {
        for (std::size_t i = _orbRecs.size(); i-- > 0;)
        {
            OrbRec const rec = _orbRecs[i];
            if (!OrbSwept(Center(), bearing, rec.at))
                continue;
            ++_swept;
            Log("orb-swept", Acore::StringFormat("at=({:.1f}, {:.1f}) live={}", rec.at.x, rec.at.y,
                _orbRecs.size() - 1));
            EndOrb(rec);
            _orbRecs.erase(_orbRecs.begin() + i);
        }
    }

    void EndOrb(OrbRec const& rec)
    {
        if (_orbs.Find(rec.puddle))
            _orbs.Remove(me, rec.puddle);
        if (Creature* orb = ObjectAccessor::GetCreature(*me, rec.unit))
            orb->DespawnOrUnsummon();
    }

    // ---- the latch's result (rule 86) -------------------------------------------------------------------------------

    void OnBarEnded(DungeonKit::BarResult const& r)
    {
        if (r.tag != BAR_WINDUP)
            return;
        if (!r.Landed() && r.end != DungeonKit::BarEnd::Died)
            Log("windup-lost", Acore::StringFormat("end={} (the jet turns anyway)", uint32(r.end)));
    }

    // ---- bookkeeping, cleanup ---------------------------------------------------------------------------------------

    DungeonKit::RegistryHitSpec HitSpec(float pct, uint8 school, uint32 spellId, uint32 tag, bool weakened) const
    {
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;         // rule 17: the tank row on the tank
        spec.school = school;
        spec.spellId = spellId;
        spec.weakened = weakened;
        spec.tag = tag;
        return spec;
    }

    void Track(MechanicHandle handle)
    {
        PruneTracked(_live, _now);      // R-1-A n-3: ended mechanics leave the list
        if (handle)
            _live.push_back({ handle, _now });
    }

    // RB-1: everything of the pull in one place: the bar, the jet and its stalker, the registry handles, the orbs and
    // their units, the geyser stalkers, the root and the passive state, the looks, Drenched on every player of the
    // map, the clocks and the counters.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        ++_generation;
        if (me->IsAlive())
            _bars.Cancel(me);
        _bars.Reset();
        if (_jet.Active())
            _jet.Stop(me);
        if (_shell)
            Mechanic::Cancel(me, _shell);
        _shell = {};
        for (Tracked<MechanicHandle> const& tracked : _live)
            Mechanic::Cancel(me, tracked.handle);
        _live.clear();
        _orbs.Clear(me);
        _orbRecs.clear();
        _helpers.DespawnAll(me);
        me->RemoveAurasDueToSpell(SPELL_SPOUT_LOOK);
        me->RemoveAurasDueToSpell(SPELL_SHELL_LOOK);
        if (me->HasUnitState(UNIT_STATE_ROOT))
            me->SetControlled(false, UNIT_STATE_ROOT);
        if (me->IsAlive() && me->HasReactState(REACT_PASSIVE))
            me->SetReactState(REACT_AGGRESSIVE);
        if (Map* map = me->GetMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    player->RemoveAurasDueToSpell(SPELL_DRENCHED);
        _engaged = false;
        _jetEnded = false;
        _phase = GhamooraPhase::Tank;
        _direction = 1;
        _now = 0;
        _spoutAt = 0;
        _orbAt = 0;
        _crawlAt = 0;
        _windupAt = 0;
        _jetEndAt = 0;
        _sprayAt = 0;
        _geyserAt = 0;
        _syncLeftMs = 0;
        _spouts = 0;
        _spoutIndex = 0;
        _jetHits = 0;
        _orbsThrown = 0;
        _orbsMade = 0;
        _bursts = 0;
        _swept = 0;
        _geysers = 0;
        _geyserBatches = 0;
        _sprays = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::PuddleField _orbs;
    DungeonKit::BarLatch _bars;
    DungeonKit::TurningLights _jet;
    BlackfathomDeepsShared::SummonSet _helpers;
    std::vector<OrbRec> _orbRecs;
    std::vector<Tracked<MechanicHandle>> _live;    // the fight's registry handles, pruned at kTrackKeepMs
    MechanicHandle _shell;
    GhamooraPhase _phase = GhamooraPhase::Tank;
    int _direction = 1;
    uint32 _now = 0;                        // ms since the pull: every timer of the fight
    uint32 _spoutAt = 0;
    uint32 _orbAt = 0;
    uint32 _crawlAt = 0;
    uint32 _windupAt = 0;
    uint32 _jetEndAt = 0;
    uint32 _sprayAt = 0;
    uint32 _geyserAt = 0;
    uint32 _syncLeftMs = 0;
    uint32 _spouts = 0;
    uint32 _spoutIndex = 0;                 // the Spout turning now (0-based)
    uint32 _jetHits = 0;
    uint32 _orbsThrown = 0;
    uint32 _orbsMade = 0;
    uint32 _bursts = 0;
    uint32 _swept = 0;
    uint32 _geysers = 0;
    uint32 _geyserBatches = 0;
    uint32 _sprays = 0;
    uint32 _generation = 0;                 // a landing from an older pull is dropped (the Doan precedent)
    bool _heroic = false;
    bool _engaged = false;
    bool _jetEnded = false;
};

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest bfd ghamoora <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_ghamoora_rework* GhamooraAI(ChatHandler* handler)
    {
        Creature* boss = BlackfathomDeepsTest::FindBoss(handler, NPC_GHAMOORA);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_ghamoora_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Ghamoo-ra does not run boss_ghamoora_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_ghamoora_rework* ai = GhamooraAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Ghamoo-ra is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("ghamoora {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return BlackfathomDeepsTest::ShowBossInfo(handler, NPC_GHAMOORA, SLOT_GHAMOORA);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_ghamoora_rework* ai = GhamooraAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("ghamoora: {}", ai->DescribeState());
        return true;
    }

    bool HandleSpout(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SPOUT, "spout (between Spouts)"); }
    bool HandleOrb(ChatHandler* handler) { return Fire(handler, ACTION_TEST_ORB, "orb"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",  HandleInfo,  SEC_GAMEMASTER, Console::No },
            { "state", HandleState, SEC_GAMEMASTER, Console::No },
            { "spout", HandleSpout, SEC_GAMEMASTER, Console::No },
            { "orb",   HandleOrb,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_ghamoora_rework()
{
    RegisterDungeonReworkCreatureAI(boss_ghamoora_rework, BlackfathomDeepsRework::kInstanceScriptName);
    BlackfathomDeepsTest::RegisterBoss(kKey, TestCommands());
}

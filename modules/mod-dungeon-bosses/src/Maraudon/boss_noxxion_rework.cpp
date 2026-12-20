/*
 * mod-dungeon-bosses, Maraudon D1: Noxxion (13282), slot SLOT_NOXXION (0), the slime in Foulspore Cavern's pond
 * (guid 54445, kNoxxionSpawn; a 0.6 yd wade). Normal at 46 (132,000), heroic (225,000, H's heroic copy). Build spec
 * docs/dungeons/maraudon-rework.md "Noxxion" (S:232-404, Build spec 368-403); handoff section 3.5 D1 digest, 3.6, 3.8,
 * 3.11 (P2 floor filter, P3 KillOrderBook, P4 Feast, P5 PuddleField, P7 Chaser ramp), section 10 (#20 A). Bound by
 * apps/dbc-tools source/npcs/maraudon/noxxion.py (S0's binding, his spells 222300-222307, the Slime Puddle stalker
 * 302030 and the Spawn's script); numbers and rules in NoxxionLogic.h; health MaraudonRework.h Health::kNoxxion.
 *
 *   Shed        every 5% of his maximum health he TAKES (DamageTaken, counted, not a health line) a Spawn tears off:
 *               a 5 yd circle 18-22 yd out on the line to a random player beyond 15 yd (never the tank's spot), else
 *               at a random point; 2 s warning, 35% (heroic 60%) and Weakened (tag 1200). The glob flies so it lands
 *               as the warning ends; the Spawn (13456, npc_noxxion_spawn) appears there and crawls at him. A point off
 *               the floor slides inward on its line to the last floor cell at least 10 yd out (rule 133, s10 #20 A).
 *   Rupture     once, the first time he is at or below 50%: the emote (line 0) and five circles evenly spaced 20 yd
 *               round him at a random rotation, 3 s, the same hit (tag 1201), five Spawns; always five (each slid
 *               inward to floor). The next owed Shed goes into it ("its fifth is the 50% Shed"). He stays attackable.
 *   Crawl       a Spawn runs at him at 2.5 yd/s, 15% faster a second alive (KT-MAR's Chaser ramp, compound, no
 *               design cap); slows, roots, stuns and knockbacks work on it (no immunity).
 *   Reabsorb    a Spawn within 3 yd is pulled in (the kit's Feast, FoodPulled, 0.5 s, still killable): he heals 4%
 *               (heroic 2.5%) and gains Engorged (+10% damage dealt a stack, larger; cap 5, heroic none: the spell's
 *               255 is the ceiling, logged; the size caps at x1.25). The first one's emote is line 1. One Spawn at a
 *               time: the others wait beside him (killable).
 *   Puddle      a Spawn that dies leaves a 4 yd Slime Puddle for 20 s (the PuddleField; 5% a second, heroic 20%, no
 *               Weakened; tag 1202) on the floor where it died. Heroic: after 30 s it gathers into a Spawn at full
 *               health where it lay and crawls again (line 2 the first time); only his death removes slime. Past
 *               kPuddleCeiling live puddles the oldest ends early (heroic: re-forms), logged.
 *   Volley      Toxic Volley at 4-8 s, then every 13 s: everyone in the fight within 45 yd, the tank included, 12% and
 *               a Poison of 10% over 10 s (heroic 20% and 20%), each raised 10% an Engorged stack. The Poison is the
 *               descriptor's dispel list (priority 1, a reward).
 *   Uppercut    the stock 10966 on his target at 9-14 s, then every 13 s (Engorged's damage done raises it).
 *   Kill order  the Spawns above him, the nearest him first (KT-MAR's KillOrderBook: NearOwner, top 5, floor 1).
 *
 * Every firing logs one INFO line "maraudon-build noxxion <mechanic> ..." (LogFiring); `.dbtest mara noxxion
 * <subcommand>` fires one (shed, rupture, volley, uppercut, reform) and `state` prints the fight.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock SmartAI (Toxic Volley 21687 and Uppercut 10966 on its
 * timers, the 50% split into Spawns) is replaced, not copied; only its timers are kept as numbers.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitChase.h"
#include "DungeonKitFeast.h"
#include "DungeonKitFields.h"
#include "DungeonKitKillOrder.h"
#include "Map.h"
#include "MaraudonRework.h"
#include "MaraudonShared.h"
#include "MaraudonTestCommand.h"
#include "MechanicDescriptor.h"
#include "NoxxionLogic.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include <algorithm>
#include <cmath>
#include <deque>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace MaraudonRework;
using namespace Noxxion;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    uint32 constexpr kSpawnCorpseMs = 3000;     // a dead Spawn's corpse (the puddle is the mark that stays)

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    // Defined after npc_noxxion_spawn: starts a fresh Spawn's crawl at `boss` (false: the unit runs another script).
    bool StartSpawnCrawl(Creature* spawn, Creature* boss, bool reformed);
}

// Noxxion 13282 (and the heroic copy)
struct boss_noxxion_rework : public BossAI
{
    explicit boss_noxxion_rework(Creature* creature)
        : BossAI(creature, SLOT_NOXXION), _arena(ArenaFor(SLOT_NOXXION), LeashOptions(kKey)),
          _puddles(Ms(Tune::kPuddleTickMs)), _bounds(FloorBounds(SLOT_NOXXION))
    {
    }

    static boss_noxxion_rework* AIOf(Creature* boss)
    {
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_noxxion_rework*>(boss->AI());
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

        Cleanup("pull");      // a `.dbtest` firing out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _volleyAt = urand(Tune::kVolleyFirstMinMs, Tune::kVolleyFirstMaxMs);
        _uppercutAt = urand(Tune::kUppercutFirstMinMs, Tune::kUppercutFirstMaxMs);
        BossMechanics::EncounterOptions options;
        options.bossStateId = SLOT_NOXXION;
        Mechanic::BeginEncounter(me, options);
        Describe();
        ConfigureOrder();
        ParkTank();
        _arena.Engage(me);
        OnBossPull(me, kKey);
        Log("engage", Acore::StringFormat("heroic={} shed_step={} who={}", _heroic ? 1 : 0,
            ShedMeter::Step(me->GetMaxHealth()), who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        Log("evade", Acore::StringFormat("reason={} {}", uint32(why), Counts()));
        Cleanup("evade");
        _arena.Reset();
        BossAI::EnterEvadeMode(why);
        if (me->IsAlive())
            me->SetFullHealth();    // rule 47 (RB-71)
    }

    void JustDied(Unit* killer) override
    {
        LogFiring(me, kKey, "death", _now, Acore::StringFormat("killer={} {}", killer ? killer->GetName() : "none",
            Counts()));
        _arena.Reset();
        BossAI::JustDied(killer);   // the summons (the Spawns) despawn: no puddle comes of them
        Cleanup("death");
    }

    // The Spawns join the fight (BossAI's summons, zoned in); the puddles' stalkers are scenery (their SummonSet).
    void JustSummoned(Creature* summon) override
    {
        if (summon && summon->GetEntry() == kSpawnEntry)
            BossAI::JustSummoned(summon);
    }

    void SummonedCreatureDespawn(Creature* summon) override
    {
        if (!summon)
            return;
        BossAI::SummonedCreatureDespawn(summon);
        _stalkers.Remove(summon->GetGUID());
    }

    // Shed's meter: the damage he takes (after absorbs: the engine calls this from DealDamage), at most his health.
    void DamageTaken(Unit* attacker, uint32& damage, DamageEffectType type, SpellSchoolMask mask) override
    {
        BossAI::DamageTaken(attacker, damage, type, mask);
        if (!_engaged || !me->IsAlive() || !damage)
            return;
        uint32 const counted = std::min<uint32>(damage, me->GetHealth());
        _shedOwed += _meter.Add(counted, me->GetMaxHealth());
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_SHED:
                FireShed();
                break;
            case ACTION_TEST_RUPTURE:
                StartRupture(true);
                break;
            case ACTION_TEST_VOLLEY:
                Volley(true);
                break;
            case ACTION_TEST_UPPERCUT:
                Uppercut(true);
                break;
            case ACTION_TEST_REFORM:
                if (!_puddleRecs.empty())
                    EndPuddle(0, _heroic ? PuddleEnd::Reforms : PuddleEnd::Dries, "forced");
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
            case DATA_TEST_SPAWNS:
                return uint32(_spawnGuids.size());
            case DATA_TEST_PUDDLES:
                return uint32(_puddleRecs.size());
            case DATA_TEST_SHEDS:
                return _sheds;
            case DATA_TEST_ABSORBED:
                return _absorbed;
            default:
                return 0;
        }
    }

    // `.dbtest mara noxxion state`.
    std::string DescribeState() const
    {
        return Acore::StringFormat("engaged={} heroic={} now={} hp={:.1f} | owed={} carried={} rupture={} credit={} "
            "landings={} | volley in {} uppercut in {} | engorged={} feast={} queue={} | {}", _engaged ? 1 : 0,
            _heroic ? 1 : 0, _now, me->GetHealthPct(), _shedOwed, _meter.Carried(), _ruptureFired ? 1 : 0,
            _ruptureCredit, _landings.size(), Until(_volleyAt), Until(_uppercutAt),
            DungeonKit::Stacks(me, SPELL_ENGORGED), _feast.Active() ? 1 : 0, _absorbQueue.size(), Counts());
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off the arena, or nobody on it for 10 s: evading
        if (!_engaged)
            return;

        _now += diff;
        // Engine order (M16): Rupture before the owed Sheds (its credit takes the 50% one), the landings, the meal,
        // the puddles (ticks, then their ends), the kill order last (it sees this tick's Spawns).
        if (RuptureDue(me->GetHealthPct(), _ruptureFired))
            StartRupture(false);
        UpdateSheds();
        UpdateLandings();
        UpdateAbsorb(diff);
        UpdatePuddles(diff);
        _order.Update(me, diff);
        if (_now >= _parkRenewAt)
            ParkTank();
        if (_now >= _volleyAt)
            Volley(false);
        if (_now >= _uppercutAt)
            Uppercut(false);
        DoMeleeAttackIfReady();
    }

    // ---- called by the Spawns ---------------------------------------------------------------------------------------

    // A Spawn's crawl reached him: it waits beside him for its turn (killable meanwhile).
    void OnSpawnArrive(Creature* spawn)
    {
        if (!_engaged || !spawn || !spawn->IsAlive())
            return;
        ObjectGuid const guid = spawn->GetGUID();
        if (std::find(_absorbQueue.begin(), _absorbQueue.end(), guid) != _absorbQueue.end())
            return;
        _absorbQueue.push_back(guid);
        Log("arrive", Acore::StringFormat("reformed={} spawn_hp={:.0f} queue={}", IsReformed(guid) ? 1 : 0,
            spawn->GetHealthPct(), _absorbQueue.size()));
    }

    // A Spawn died (not absorbed, not despawned): its puddle where it fell.
    void OnSpawnDied(Creature* spawn)
    {
        if (!spawn)
            return;
        ObjectGuid const guid = spawn->GetGUID();
        // Absorbed already (ForgetSpawn ran) but still attackable for its 200 ms despawn: no kill, no puddle under him
        // (Maraudon CLEAR1 DIAG, twice in one run).
        if (std::find(_spawnGuids.begin(), _spawnGuids.end(), guid) == _spawnGuids.end())
            return;
        bool const reformed = IsReformed(guid);
        ForgetSpawn(guid);
        // Killed while it is the meal: the meal ends now. Its corpse stays kSpawnCorpseMs (3 s), longer than the
        // 500 ms meal, so the Feast would still heal him and stack Engorged on it.
        if (_feast.Active() && _feast.Food() == guid)
        {
            _feast.Stop();
            Log("reabsorb-missed", Acore::StringFormat("food={} (killed in the meal)", guid.GetCounter()));
        }
        if (!_engaged || !me->IsAlive())
            return;
        ++_killed;
        Position at = spawn->GetPosition();
        if (std::optional<Position> const cell = FloorAt(me, Filter(), DungeonKit::PlaneOf(spawn)))
            at.m_positionZ = cell->GetPositionZ();
        else
            Log("puddle-off-floor", Acore::StringFormat("at=({:.1f}, {:.1f}, {:.1f}) (laid where it fell)",
                at.GetPositionX(), at.GetPositionY(), at.GetPositionZ()));
        AddPuddle(at, reformed);
    }

private:
    struct Landing
    {
        Position at;
        MechanicHandle handle;
        uint32 lobAt = 0;
        uint32 landAt = 0;
        bool lobbed = false;
        bool rupture = false;
    };

    struct PuddleRec
    {
        uint32 id = 0;
        ObjectGuid stalker;
        Position at;
        uint32 bornAt = 0;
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

    std::string Counts() const
    {
        return Acore::StringFormat("sheds={} ruptures={} spawned={} reformed={} killed={} absorbed={} alive={} "
            "puddles={} volleys={} uppercuts={}", _sheds, _ruptures, _spawned, _reforms, _killed, _absorbed,
            _spawnGuids.size(), _puddleRecs.size(), _volleys, _uppercuts);
    }

    // ---- picks and places -------------------------------------------------------------------------------------------

    FloorFilter Filter() const
    {
        return FloorFilterFor(SLOT_NOXXION, me->GetPositionZ());
    }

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

    // Rule 108: the floor circles drawn, or telegraph-only until the GM water check says they show.
    static void FloorMarker(MechanicRef& ref)
    {
        if (!Tune::kDrawFloorMarkers)
            ref.NoTelegraph();
    }

    void Describe()
    {
        // The bots: the Poison is a dispel reward; the kill order is the book's (ConfigureOrder). No interrupt.
        BossMechanics::Descriptor d;
        d.dispels.emplace_back(uint32(SPELL_TOXIC_VOLLEY), Tune::kVolleyDispelPriority);
        Mechanic::Describe(me, d);
    }

    // Maraudon CLEAR2 (fix 4): the bot tank holds him in a circle off the Corruption Spewer (Tune::kTankPark), so
    // BM's escapes and fallbacks no longer leave him inside the hollow shell, out of the healer's and ranged's sight.
    // Renewed on a timer like Lethtendris's; a spot that fails the floor filter posts nothing (logged).
    void ParkTank()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = MechanicHandle();
        _parkRenewAt = _now + Tune::kTankParkRenewMs;
        std::optional<Position> const at = FloorAt(me, Filter(), Tune::kTankPark);
        if (!at)
        {
            Log("tank-park-off-floor", Acore::StringFormat("at=({:.1f}, {:.1f})", Tune::kTankPark.x,
                Tune::kTankPark.y));
            return;
        }
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(*at), Tune::kTankParkRadiusYd,
            Ms(Tune::kTankParkMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_TANK_PARK);
        _park = ref.Handle();
    }

    void ConfigureOrder()
    {
        DungeonKit::KillOrderSpec spec;
        spec.rule.top = int8(Tune::kOrderTop);
        spec.rule.floor = int8(Tune::kOrderFloor);
        spec.score = DungeonKit::KillOrderScore::NearOwner;
        spec.aoeOk = true;              // cleaving them down beside him is legal (spec "lazy play")
        spec.periodMs = Tune::kOrderPeriodMs;
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        _order.Configure(spec);
    }

    // ---- Shed ------------------------------------------------------------------------------------------------------

    // One owed Shed every kShedGapMs; Rupture's credit takes the first one owed after it.
    void UpdateSheds()
    {
        if (!_shedOwed || _now < _nextShedAt)
            return;
        --_shedOwed;
        _nextShedAt = _now + Tune::kShedGapMs;
        if (_ruptureCredit)
        {
            --_ruptureCredit;
            Log("shed-into-rupture", Acore::StringFormat("owed={}", _shedOwed));
            return;
        }
        FireShed();
    }

    // The landing: on the line to a random player beyond 15 yd (18-22 yd out), else a random point; slid inward to
    // the floor (rule 133). False when no floor cell was found (logged; the Shed is spent).
    bool FireShed()
    {
        Vec2 const center = DungeonKit::PlaneOf(me);
        FloorFilter const filter = Filter();
        std::optional<Position> spot;
        std::string aimed = "-";
        DungeonKit::PickRule rule = RandomPlayerRule();
        rule.minRange = Tune::kShedAimBeyondYd;
        if (Player* aim = DungeonKit::PickPlayer(me, rule))
        {
            Vec2 const to = DungeonKit::PlaneOf(aim);
            float const playerYd = DungeonKit::Distance(center, to);
            if (ShedAimable(playerYd))
            {
                Vec2 const wanted = DungeonKit::Advance(center, DungeonKit::BearingTo(center, to),
                    ShedDistance(playerYd));
                spot = SlideToFloor(me, filter, center, wanted);
                if (spot)
                    aimed = aim->GetName();
            }
        }
        for (uint32 i = 0; !spot && i < Tune::kShedRetries; ++i)
        {
            Vec2 const wanted = DungeonKit::Advance(center, frand(0.f, DungeonKit::kTwoPi),
                RandomShedDistance(frand(0.f, 1.f)));
            spot = SlideToFloor(me, filter, center, wanted);
        }
        if (!spot)
        {
            Log("shed-none", "no floor cell in the ring (rule 133)");
            return false;
        }
        ++_sheds;
        AddLanding(*spot, Tune::kLandWarnMs, false);
        Log("shed", Acore::StringFormat("count={} aim={} at=({:.1f}, {:.1f}) yd={:.1f} owed={} pct={:.0f}", _sheds,
            aimed, spot->GetPositionX(), spot->GetPositionY(), me->GetExactDist2d(spot->GetPositionX(),
                spot->GetPositionY()), _shedOwed, Tune::kLandPct(_heroic)));
        return true;
    }

    // ---- Rupture ---------------------------------------------------------------------------------------------------

    // Five circles evenly spaced 20 yd round him at a random rotation, each slid inward to the floor (always five,
    // s10 #20 A). `forced` (`.dbtest`): no credit, and it may repeat.
    void StartRupture(bool forced)
    {
        if (!forced)
        {
            _ruptureFired = true;
            _ruptureCredit += Tune::kRuptureCredit;
        }
        ++_ruptures;
        Talk(TEXT_RUPTURE);
        Vec2 const center = DungeonKit::PlaneOf(me);
        FloorFilter const filter = Filter();
        float const step = Tune::kRuptureRetryStepDeg * DungeonKit::kPi / 180.f;
        uint32 placed = 0;
        std::string points;
        for (float const bearing : RuptureBearings(frand(0.f, DungeonKit::kTwoPi)))
        {
            std::optional<Position> spot = FloorAtBearing(me, filter, center, bearing, Tune::kRuptureYd);
            for (uint32 k = 1; !spot && float(k) * step < DungeonKit::kTwoPi; ++k)
                spot = FloorAtBearing(me, filter, center, bearing + float(k) * step, Tune::kRuptureYd);
            if (!spot)
            {
                Log("rupture-point-none", Acore::StringFormat("bearing={:.2f}", bearing));
                continue;
            }
            AddLanding(*spot, Tune::kRuptureWarnMs, true);
            ++placed;
            points += Acore::StringFormat("{}{:.1f}", points.empty() ? "" : ",",
                me->GetExactDist2d(spot->GetPositionX(), spot->GetPositionY()));
        }
        Log("rupture", Acore::StringFormat("placed={} yd=[{}] forced={} credit={}", placed, points, forced ? 1 : 0,
            _ruptureCredit));
    }

    // ---- the landings ----------------------------------------------------------------------------------------------

    void AddLanding(Position const& at, uint32 warnMs, bool rupture)
    {
        Landing l;
        l.at = at;
        l.rupture = rupture;
        l.landAt = _now + warnMs;
        l.lobAt = _now + LobLaunchDelayMs(me->GetExactDist2d(at.GetPositionX(), at.GetPositionY()), warnMs);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kLandRadiusYd, Ms(warnMs));
        if (ref.IsValid())
        {
            float const pct = Tune::kLandPct(_heroic);
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE)
                .Spell(rupture ? SPELL_RUPTURE_HIT : SPELL_SHED_HIT).Weakened().Within(_bounds)
                .Tag(rupture ? TAG_RUPTURE : TAG_SHED);
            FloorMarker(ref);
            l.handle = ref.Handle();
        }
        else
            Log("landing-refused", "the registry refused the circle; the Spawn still lands");
        _landings.push_back(l);
    }

    // The glob leaves so it lands as the warning ends; at the end the Spawn is there (the registry resolves the hit).
    void UpdateLandings()
    {
        for (auto it = _landings.begin(); it != _landings.end();)
        {
            if (!it->lobbed && _now >= it->lobAt)
            {
                it->lobbed = true;
                me->CastSpell(it->at.GetPositionX(), it->at.GetPositionY(), it->at.GetPositionZ(), SPELL_SHED_LOB,
                    true);
            }
            if (_now < it->landAt)
            {
                ++it;
                continue;
            }
            Position const at = it->at;
            it = _landings.erase(it);
            SummonSpawn(at, false);
        }
    }

    void SummonSpawn(Position const& at, bool reformed)
    {
        Position spot = at;
        spot.SetOrientation(me->GetAbsoluteAngle(at.GetPositionX(), at.GetPositionY()) + DungeonKit::kPi);
        TempSummon* spawn = me->SummonCreature(kSpawnEntry, spot, TEMPSUMMON_CORPSE_TIMED_DESPAWN, kSpawnCorpseMs);
        if (!spawn)
        {
            Log("spawn-refused", Acore::StringFormat("reformed={}", reformed ? 1 : 0));
            return;
        }
        if (!reformed)
            spawn->CastSpell(spawn, SPELL_SHED_LAND_LOOK, true);
        if (!StartSpawnCrawl(spawn, me, reformed))
            Log("spawn-unscripted", "13456 does not run npc_noxxion_spawn: it stands (noxxion.py binds the script)");
        ObjectGuid const guid = spawn->GetGUID();
        _spawnGuids.push_back(guid);
        if (reformed)
            _reformedGuids.push_back(guid);
        _order.Add(guid);
        ++_spawned;
        if (_spawnGuids.size() % Tune::kSpawnLogEvery == 0)
            Log("spawns-alive", Acore::StringFormat("alive={} (heroic: no cap; the re-forms are the enrage)",
                _spawnGuids.size()));
    }

    bool IsReformed(ObjectGuid guid) const
    {
        return std::find(_reformedGuids.begin(), _reformedGuids.end(), guid) != _reformedGuids.end();
    }

    void ForgetSpawn(ObjectGuid guid)
    {
        _spawnGuids.erase(std::remove(_spawnGuids.begin(), _spawnGuids.end(), guid), _spawnGuids.end());
        _reformedGuids.erase(std::remove(_reformedGuids.begin(), _reformedGuids.end(), guid), _reformedGuids.end());
        _absorbQueue.erase(std::remove(_absorbQueue.begin(), _absorbQueue.end(), guid), _absorbQueue.end());
        _order.Remove(guid);
    }

    // ---- Reabsorb (the kit's Feast, FoodPulled) ---------------------------------------------------------------------

    DungeonKit::FeastSpec FeastSpecFor() const
    {
        DungeonKit::FeastSpec spec;
        spec.tuning.mealMs = Tune::kReabsorbMs;
        spec.tuning.healPct = Tune::kReabsorbHealPct(_heroic);
        spec.tuning.stackCap = Tune::kEngorgedCap(_heroic);
        spec.tuning.reachYd = Tune::kReachYd;
        spec.tuning.approachMs = Tune::kReabsorbApproachMs;
        spec.how = DungeonKit::FeastHow::FoodPulled;
        spec.stackSpell = SPELL_ENGORGED;
        spec.logDungeon = kLogDungeon;
        spec.logPrefix = kKey;
        spec.onMeal = [](Creature* boss, Creature* food)
        {
            if (boss_noxxion_rework* ai = AIOf(boss))
                ai->OnReabsorb(food);
        };
        spec.onFail = [](Creature* boss, ObjectGuid food)
        {
            if (boss_noxxion_rework* ai = AIOf(boss))
            {
                ai->Log("reabsorb-missed", Acore::StringFormat("food={} (gone, or pulled too long)",
                    food.GetCounter()));
                ai->Recrawl(food, "missed");
            }
        };
        return spec;
    }

    // R-1-A m1: a Spawn whose meal failed (or never began) crawls at him again and re-queues on arrival; its crawl
    // ended on the first arrival, so without this it stood where it was for the rest of the fight. The ramp starts
    // over from the base crawl speed.
    void Recrawl(ObjectGuid guid, char const* why)
    {
        Creature* spawn = ObjectAccessor::GetCreature(*me, guid);
        bool const alive = spawn && spawn->IsInWorld() && spawn->IsAlive();
        bool const tracked = std::find(_spawnGuids.begin(), _spawnGuids.end(), guid) != _spawnGuids.end();
        if (AfterMissedMeal(_engaged && me->IsAlive(), alive, tracked) != MissedMeal::Recrawl)
            return;
        spawn->StopMoving();
        if (!StartSpawnCrawl(spawn, me, IsReformed(guid)))
        {
            Log("spawn-unscripted", "13456 does not run npc_noxxion_spawn: it stands (noxxion.py binds the script)");
            return;
        }
        Log("recrawl", Acore::StringFormat("why={} spawn={} dist={:.1f}", why, guid.GetCounter(),
            me->GetDistance2d(spawn)));
    }

    // Engine order (M16): Feast::Update first (a meal ends this tick), then the next Spawn in the queue begins.
    void UpdateAbsorb(uint32 diff)
    {
        _feast.Update(me, diff);
        while (!_feast.Active() && !_absorbQueue.empty())
        {
            ObjectGuid const guid = _absorbQueue.front();
            _absorbQueue.pop_front();
            Creature* food = ObjectAccessor::GetCreature(*me, guid);
            if (!food || !food->IsInWorld() || !food->IsAlive())
                continue;
            if (_feast.Begin(me, food, FeastSpecFor()))
                break;
            // A guard only (RF-1 n2): Begin refuses a food out of world or a second meal, and this loop already skips
            // both, so today this never runs; a future Begin refusal still sends the Spawn crawling again.
            Recrawl(guid, "not-begun");
        }
    }

    // The meal: Feast healed him and cast Engorged (below the cap); the Spawn sinks in and is gone (no puddle).
    void OnReabsorb(Creature* food)
    {
        if (!food)
            return;
        ObjectGuid const guid = food->GetGUID();
        bool const reformed = IsReformed(guid);
        ForgetSpawn(guid);
        food->CastSpell(food, SPELL_SHED_LAND_LOOK, true);
        food->DespawnOrUnsummon(Milliseconds(200));
        ++_absorbed;
        uint32 const stacks = DungeonKit::Stacks(me, SPELL_ENGORGED);
        me->SetObjectScale(me->GetNativeObjectScale() * EngorgedScale(stacks));
        if (_absorbed == 1)
            Talk(TEXT_FIRST_REABSORB);
        if (stacks >= Tune::kEngorgedCeiling)
            Log("engorged-ceiling", Acore::StringFormat("stacks={} (the spell's CumulativeAura)", stacks));
        Log("reabsorb", Acore::StringFormat(
            "count={} tag={} reformed={} heal_pct={:.0f} engorged={} cap={} scale={:.2f}", _absorbed,
            uint32(reformed ? TAG_REFORM_REABSORB : TAG_REABSORB), reformed ? 1 : 0,
            Tune::kReabsorbHealPct(_heroic), stacks, Tune::kEngorgedCap(_heroic), EngorgedScale(stacks)));
    }

    // ---- Slime Puddle ----------------------------------------------------------------------------------------------

    void AddPuddle(Position const& at, bool fromReformed)
    {
        if (PuddleOverCeiling(uint32(_puddleRecs.size())))
        {
            Log("puddle-ceiling", Acore::StringFormat("live={} max={}: the oldest ends early", _puddleRecs.size(),
                Tune::kPuddleCeiling));
            EndPuddle(0, _heroic ? PuddleEnd::Reforms : PuddleEnd::Dries, "ceiling");
        }
        DungeonKit::PuddleSpec spec;
        spec.radius = Tune::kPuddleRadiusYd;
        spec.armAfter = Ms(Tune::kPuddleArmMs);
        spec.color = BossMechanics::Color::Green;
        spec.tag = TAG_PUDDLE;
        DungeonKit::PuddleSet::AddResult const added = _puddles.Add(me, at, spec);
        if (!added.id)
        {
            Log("puddle-refused");
            return;
        }
        PuddleRec rec;
        rec.id = added.id;
        rec.at = at;
        rec.bornAt = _now;
        if (TempSummon* look = me->SummonCreature(NPC_SLIME_PUDDLE, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            look->SetReactState(REACT_PASSIVE);
            look->CastSpell(look, SPELL_PUDDLE_LOOK, true);
            _stalkers.Add(look);
            rec.stalker = look->GetGUID();
        }
        _puddleRecs.push_back(rec);
        Log("puddle", Acore::StringFormat("at=({:.1f}, {:.1f}) live={} from_reformed={} life={}", at.GetPositionX(),
            at.GetPositionY(), _puddleRecs.size(), fromReformed ? 1 : 0, Tune::kPuddleLifeMs(_heroic)));
    }

    // The ticks (5% / 20% a second to each player inside, no Weakened), then the puddles whose time is up.
    void UpdatePuddles(uint32 diff)
    {
        float const pct = Tune::kPuddlePct(_heroic);
        _puddles.Update(me, diff, [this, pct](Player* player, uint32 /*msInside*/)
        {
            if (!me->IsInCombatWith(player))
                return;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, pct));
            if (amount > 0)
                me->CastCustomSpell(player, SPELL_PUDDLE_HIT, &amount, nullptr, nullptr, true);
        });
        for (std::size_t i = 0; i < _puddleRecs.size();)
        {
            PuddleEnd const end = PuddleStep(_now - _puddleRecs[i].bornAt, _heroic);
            if (end == PuddleEnd::Stays)
            {
                ++i;
                continue;
            }
            EndPuddle(i, end, "time");     // erases index i
        }
    }

    // Puddle `index` ends: it dries (normal) or gathers into a Spawn at full health where it lay (heroic).
    void EndPuddle(std::size_t index, PuddleEnd end, char const* why)
    {
        if (index >= _puddleRecs.size())
            return;
        PuddleRec const rec = _puddleRecs[index];
        _puddleRecs.erase(_puddleRecs.begin() + std::ptrdiff_t(index));
        _puddles.Remove(me, rec.id);
        _stalkers.Remove(rec.stalker);
        if (Creature* look = ObjectAccessor::GetCreature(*me, rec.stalker))
            look->DespawnOrUnsummon();
        if (end != PuddleEnd::Reforms)
        {
            Log("puddle-dry", Acore::StringFormat("why={} live={}", why, _puddleRecs.size()));
            return;
        }
        ++_reforms;
        if (_reforms == 1)
            Talk(TEXT_REFORM);
        SummonSpawn(rec.at, true);
        Log("reform", Acore::StringFormat("count={} why={} at=({:.1f}, {:.1f}) live_puddles={}", _reforms, why,
            rec.at.GetPositionX(), rec.at.GetPositionY(), _puddleRecs.size()));
    }

    // ---- Toxic Volley, Uppercut ------------------------------------------------------------------------------------

    void Volley(bool forced)
    {
        if (!forced)
            _volleyAt = uint32(NextDue(_volleyAt, Tune::kVolleyEveryMs, _now));
        uint32 const stacks = DungeonKit::Stacks(me, SPELL_ENGORGED);
        float const hitPct = VolleyPct(_heroic, stacks);
        float const tickPct = VolleyPoisonTickPct(_heroic, stacks);
        uint32 hit = 0;
        for (Player* player : FightPlayers())
        {
            if (!me->IsWithinDistInMap(player, Tune::kVolleyYd))
                continue;
            int32 const amount = int32(DungeonKit::RefFlatOn(me, player, hitPct));
            int32 const tick = int32(DungeonKit::RefFlatOn(me, player, tickPct));
            me->CastCustomSpell(player, SPELL_TOXIC_VOLLEY, &amount, &tick, nullptr, true);
            ++hit;
        }
        ++_volleys;
        Log("volley", Acore::StringFormat("count={} tag={} hit={} pct={:.1f} tick_pct={:.2f} engorged={} forced={}",
            _volleys, uint32(TAG_VOLLEY), hit, hitPct, tickPct, stacks, forced ? 1 : 0));
    }

    void Uppercut(bool forced)
    {
        Unit* victim = me->GetVictim();
        if (!victim || !me->IsWithinMeleeRange(victim))
        {
            if (!forced)
                _uppercutAt = _now + 1000;      // rule 15: again in 1 s
            return;
        }
        if (!forced)
            _uppercutAt = uint32(NextDue(_uppercutAt, Tune::kUppercutEveryMs, _now));
        me->CastSpell(victim, kSpellUppercut, true);
        ++_uppercuts;
        Log("uppercut", Acore::StringFormat("count={} target={} engorged={}", _uppercuts, victim->GetName(),
            DungeonKit::Stacks(me, SPELL_ENGORGED)));
    }

    // ---- cleanup ---------------------------------------------------------------------------------------------------

    void ClearPlayers()
    {
        if (Map* map = me->GetMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    player->RemoveAurasDueToSpell(SPELL_TOXIC_VOLLEY, me->GetGUID());
    }

    // RB-1: everything of the pull in one place: the meal and its queue, the kill order, the puddles and their
    // stalkers, the landings and their circles, the Spawns, Engorged and the size, the Poison on the players, the
    // meter, the clocks and the counters.
    void Cleanup(char const* why)
    {
        bool const was = _engaged;
        _feast.Stop();
        _feast.ResetStacks();
        _order.Clear(me);
        _puddles.Clear(me);
        for (Landing const& l : _landings)
            if (l.handle)
                Mechanic::Cancel(me, l.handle);
        _landings.clear();
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = MechanicHandle();
        _parkRenewAt = 0;
        _stalkers.DespawnAll(me);
        _puddleRecs.clear();
        _absorbQueue.clear();
        _spawnGuids.clear();
        _reformedGuids.clear();
        summons.DespawnAll();
        me->RemoveAurasDueToSpell(SPELL_ENGORGED);
        me->SetObjectScale(me->GetNativeObjectScale());     // death drops the aura first: the size always resets
        ClearPlayers();
        _meter.Reset();
        _engaged = false;
        _ruptureFired = false;
        _ruptureCredit = 0;
        _shedOwed = 0;
        _now = 0;
        _nextShedAt = 0;
        _volleyAt = 0;
        _uppercutAt = 0;
        _sheds = 0;
        _ruptures = 0;
        _spawned = 0;
        _reforms = 0;
        _killed = 0;
        _absorbed = 0;
        _volleys = 0;
        _uppercuts = 0;
        if (was)
            DungeonKit::LogMechanic(kLogDungeon, kKey, "cleanup", why);
    }

    DungeonKit::ArenaGuard _arena;
    DungeonKit::Feast _feast;
    DungeonKit::KillOrderBook _order;
    DungeonKit::PuddleField _puddles;
    MaraudonShared::SummonSet _stalkers;        // the puddles' stalkers
    BossMechanics::SpotBounds _bounds;
    ShedMeter _meter;
    std::vector<Landing> _landings;
    std::vector<PuddleRec> _puddleRecs;         // in birth order (the oldest first)
    std::deque<ObjectGuid> _absorbQueue;        // Spawns beside him, waiting for the meal
    std::vector<ObjectGuid> _spawnGuids;        // the living Spawns
    std::vector<ObjectGuid> _reformedGuids;     // ... those re-formed from a puddle (heroic; tag 1204)
    MechanicHandle _park;                       // the bot tank's Park circle (CLEAR2, tag 1206)
    uint32 _now = 0;                            // ms since the pull: every timer of the fight
    uint32 _parkRenewAt = 0;
    uint32 _nextShedAt = 0;
    uint32 _volleyAt = 0;
    uint32 _uppercutAt = 0;
    uint32 _shedOwed = 0;
    uint32 _ruptureCredit = 0;
    uint32 _sheds = 0;
    uint32 _ruptures = 0;
    uint32 _spawned = 0;
    uint32 _reforms = 0;
    uint32 _killed = 0;
    uint32 _absorbed = 0;
    uint32 _volleys = 0;
    uint32 _uppercuts = 0;
    bool _heroic = false;
    bool _engaged = false;
    bool _ruptureFired = false;
};

// Noxxion's Spawn 13456 (summon only; the stock entry with a new script): it never attacks; it crawls at Noxxion on
// the Chaser ramp until it reaches him (he pulls it in) or dies (a puddle).
struct npc_noxxion_spawn : public ScriptedAI
{
    explicit npc_noxxion_spawn(Creature* creature) : ScriptedAI(creature)
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void Reset() override
    {
        me->SetReactState(REACT_PASSIVE);
    }

    void AttackStart(Unit* /*who*/) override
    {
    }

    void Begin(Creature* boss, bool reformed)
    {
        _boss = boss->GetGUID();
        _reformed = reformed;
        DungeonKit::ChaserSpec spec;
        spec.speed = Tune::kCrawlSpeed;
        spec.honorSlows = true;
        spec.reach = Tune::kReachYd;
        spec.pauseOnControl = Ms(Tune::kCrawlControlMs);
        spec.endOnArrive = true;
        spec.fixate = false;            // it runs at its own boss: no threat on him
        spec.onArrive = [](Creature* chaser, Unit* target)
        {
            if (boss_noxxion_rework* ai = boss_noxxion_rework::AIOf(target ? target->ToCreature() : nullptr))
                ai->OnSpawnArrive(chaser);
        };
        spec.ramp.pctPerSec = Tune::kCrawlRampPct(DungeonKit::IsHeroicMap(me));
        spec.ramp.compound = true;
        spec.ramp.stepMs = Tune::kCrawlRampStepMs;
        _chase.Start(me, boss, spec);
    }

    void UpdateAI(uint32 diff) override
    {
        MaraudonRework::NoAssist(me);       // rule 29: boss adds too, every tick
        _chase.Update(me, diff);
    }

    void JustDied(Unit* /*killer*/) override
    {
        _chase.Stop(me);
        if (boss_noxxion_rework* ai = boss_noxxion_rework::AIOf(ObjectAccessor::GetCreature(*me, _boss)))
            ai->OnSpawnDied(me);
    }

private:
    DungeonKit::Chaser _chase;
    ObjectGuid _boss;
    bool _reformed = false;
};

namespace
{
    bool StartSpawnCrawl(Creature* spawn, Creature* boss, bool reformed)
    {
        auto* ai = spawn && boss && spawn->IsAIEnabled ? dynamic_cast<npc_noxxion_spawn*>(spawn->AI()) : nullptr;
        if (!ai)
            return false;
        ai->Begin(boss, reformed);
        return true;
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// `.dbtest mara noxxion <subcommand>`
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
    boss_noxxion_rework* NoxxionAI(ChatHandler* handler)
    {
        Creature* boss = MaraudonTest::FindBoss(handler, Noxxion::kEntry);
        if (!boss)
            return nullptr;
        auto* ai = boss_noxxion_rework::AIOf(boss);
        if (!ai)
            handler->SendErrorMessage("Noxxion does not run boss_noxxion_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_noxxion_rework* ai = NoxxionAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Noxxion is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("noxxion {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return MaraudonTest::ShowBossInfo(handler, Noxxion::kEntry, SLOT_NOXXION);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_noxxion_rework* ai = NoxxionAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("noxxion: {}", ai->DescribeState());
        return true;
    }

    bool HandleShed(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SHED, "shed"); }
    bool HandleRupture(ChatHandler* handler) { return Fire(handler, ACTION_TEST_RUPTURE, "rupture (no credit)"); }
    bool HandleVolley(ChatHandler* handler) { return Fire(handler, ACTION_TEST_VOLLEY, "toxic volley"); }
    bool HandleUppercut(ChatHandler* handler) { return Fire(handler, ACTION_TEST_UPPERCUT, "uppercut"); }
    bool HandleReform(ChatHandler* handler) { return Fire(handler, ACTION_TEST_REFORM, "oldest puddle ends"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",     HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",    HandleState,    SEC_GAMEMASTER, Console::No },
            { "shed",     HandleShed,     SEC_GAMEMASTER, Console::No },
            { "rupture",  HandleRupture,  SEC_GAMEMASTER, Console::No },
            { "volley",   HandleVolley,   SEC_GAMEMASTER, Console::No },
            { "uppercut", HandleUppercut, SEC_GAMEMASTER, Console::No },
            { "reform",   HandleReform,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_noxxion_rework()
{
    RegisterDungeonReworkCreatureAI(boss_noxxion_rework, MaraudonRework::kInstanceScriptName);
    RegisterDungeonReworkCreatureAI(npc_noxxion_spawn, MaraudonRework::kInstanceScriptName);
    MaraudonTest::RegisterBoss(kKey, TestCommands());
}

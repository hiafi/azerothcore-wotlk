/*
 * mod-dungeon-bosses, Uldaman D6: Galgann Firehammer (7291), the third boss of section 2, normal and heroic. Build
 * spec: docs/dungeons/uldaman-rework.md "## Galgann Firehammer" (GF0-GF5, Build spec 1804), rulings 21, 22, 23 and 36;
 * handoff section 3.5 row D6, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (his cave), 3.9 row 7,
 * section 7 #10 A, #21 A, #24 A, #25 A, #26 (h) A, #27 A, section 10. Replaces SmartAI 7291 rows 0-4 (dropped by
 * rev_galgann_firehammer_uldaman.sql: Amplify Flames 9482, Fire Nova 11969, Flame Lash 3356 and Flame Shock 8053 are
 * no longer cast; the aggro line 0 is said here). Bound by apps/dbc-tools source/npcs/uldaman/galgann_firehammer.py;
 * numbers in GalgannLogic.h, health in UldamanRework.h Health; the texts in the rev.
 *
 *   GF0        Melee: stock on normal; heroic about 10% of the tank row a hit (WP-H's DamageModifier override).
 *   GF1        Fire in the Hole: from 15 s, every 30 s (heroic 22 s; heroic two at once from the second lighting). The
 *              yell, then a burning head (301236 with embers) runs from his feet along the floor to a live Blasting
 *              Charge (301235, one of four at the section 7 #21 A spots) at 3 yd/s (heroic 4): the kit's CrawlPickups,
 *              a touch Soak for the bots that any player without Amplify Flames takes (section 7 #24 A). The touch
 *              snuffs it: 15% (heroic 25%) Fire to that player, no Weakened; the charge stays live.
 *   GF2        Cave-in: an 8 yd half circle at the charge facing into the cave, registered with the fuse (the run is
 *              its warning) and cancelled on the snuff; an arriving head detonates it: 50% (heroic 75%) inside, 10%
 *              (heroic 15%) to everyone in the cave, the emote, the keg broken, and Burning Rubble for the rest of the
 *              fight (10% / 20% a second, -50% speed). Each charge blows once: four at most, then no more fuses.
 *   GF3        Firebombs: from 8 s, every 15 s (heroic 12 s): 3 (heroic 5) players' spots, one each, the tank
 *              included, a 5 yd circle and a 2 s lob, 30% (heroic 45%) and Weakened. Normal: a volley never starts
 *              while a head burns, and a lighting waits for the bombs to land.
 *   GF4        Amplify Flames: from 5 s, every 20 s, a random player in the cave (the tank included): Magic, 15 s,
 *              +50% Fire taken. The bots' dispel list (section 7 #10 A); nobody with it can take a fuse.
 *   GF5        Choking Smoke (heroic): a stack on everyone per blown charge for the rest of the fight, 1% a second a
 *              stack (Fire), reasserted every second (rule 25); the emote at each cave-in.
 *
 * The bots' tank holds him in the cave's middle (a tank-only Park, no marker), so every fuse runs 12 to 17 yd. Every
 * firing logs one INFO line "uldaman-build galgann <mechanic> ..."; `.dbtest uldaman galgann <mechanic>` fires one
 * (fuse, fuse2, blow, bombs, amplify) and `state` prints the clocks and the charges.
 */

#include "ArenaGuard.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitChase.h"
#include "DungeonKitFields.h"
#include "GalgannLogic.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanGalgann;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "galgann";

    // Registered once bound (R-1-FW m-4): galgann_firehammer.py binds 7291 to this script in the same change.
    bool constexpr kBound = true;

    // V (_visuals.py DISPLAY_KEG_BROKEN = GF_KEG_BROKEN): the blown charge's display (a swap, scale KEG_BROKEN_SCALE).
    uint32 constexpr kBrokenKegDisplay = 90876;
    // The oldest transient handles (long resolved) are dropped past this; the rubble and the cave-ins are held apart.
    std::size_t constexpr kLiveHandleCap = 48;
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogGf(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "never";
        return at > now ? std::to_string(at - now) : std::string("0");
    }
}

// Galgann Firehammer 7291
struct boss_galgann_firehammer_rework : public BossAI
{
    explicit boss_galgann_firehammer_rework(Creature* creature)
        : BossAI(creature, BOSS_GALGANN), _arena(GalgannArena(), LeashOptions(kKey)), _room(GalgannArena()),
        _bounds(GalgannFloorBounds())
    {
    }

    static boss_galgann_firehammer_rework* From(Map* map, ObjectGuid guid)
    {
        Creature* boss = map ? map->GetCreature(guid) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_galgann_firehammer_rework*>(boss->AI());
    }

    void Reset() override
    {
        Cleanup("reset");
        _Reset();
    }

    void JustEngagedWith(Unit* who) override
    {
        BossAI::JustEngagedWith(who);
        if (!me->IsEngaged())
            return;     // BossAI evaded

        Cleanup("pull");    // a `.dbtest` mechanic out of combat may have left something behind
        _heroic = DungeonKit::IsHeroicMap(me);
        _engaged = true;
        _amplifyAt = Tune::kAmplifyFirstMs;
        _bombAt = Tune::kBombFirstMs;
        _fuseAt = Tune::kFuseFirstMs;
        _smokeAt = Tune::kSmokeTickMs;

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_GALGANN;
        Mechanic::BeginEncounter(me, options);
        Describe();
        SpawnCharges();
        Park();
        _arena.Engage(me);
        LogGf("engage", Acore::StringFormat("heroic={} who={} charges={}", _heroic ? 1 : 0,
            who ? who->GetName() : "-", LiveCharges()));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogGf("evade", Acore::StringFormat("reason={} lightings={} blown={} snuffed={}", uint32(why), _lightings,
            CountOf(BlownMask()), _snuffed));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogGf("death", Acore::StringFormat("killer={} lightings={} fuses={} snuffed={} blown={} volleys={} amplify={}",
            killer ? killer->GetName() : "-", _lightings, _fusesLit, _snuffed, CountOf(BlownMask()), _volleys,
            _amplifies));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // His kit units (the charges, the fuse heads, the look stalkers) are tracked for the cleanup and kept passive: no
    // zone in combat (BossAI's default would put them in it).
    void JustSummoned(Creature* summon) override
    {
        summons.Summon(summon);
        summon->SetReactState(REACT_PASSIVE);
    }

    void DoAction(int32 action) override
    {
        if (!_engaged)
            return;
        switch (action)
        {
            case ACTION_TEST_FUSE:
                _fuseAt = _now;
                break;
            case ACTION_TEST_FUSE_TWO:
                LightFuses(2, "test");
                break;
            case ACTION_TEST_BLOW:
                for (std::size_t i = 0; i < kChargeCount; ++i)
                    if (!_charges[i].blown && !_charges[i].busy)
                    {
                        Blow(i, {}, "test");
                        break;
                    }
                break;
            case ACTION_TEST_BOMBS:
                Volley("test");
                break;
            case ACTION_TEST_AMPLIFY:
                CastAmplify();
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
            case DATA_TEST_LIGHTINGS:
                return _lightings;
            case DATA_TEST_BLOWN:
                return CountOf(BlownMask());
            case DATA_TEST_SNUFFED:
                return _snuffed;
            case DATA_TEST_LIVE_FUSES:
                return uint32(_burning.size());
            case DATA_TEST_VOLLEYS:
                return _volleys;
            default:
                return 0;
        }
    }

    // `.dbtest uldaman galgann state`.
    std::string DescribeState() const
    {
        std::string charges;
        for (std::size_t i = 0; i < kChargeCount; ++i)
            charges += Acore::StringFormat(" {}:{}", i, _charges[i].blown ? "blown" : (_charges[i].busy ? "lit"
                : (_charges[i].guid ? "live" : "-")));
        return Acore::StringFormat("engaged={} heroic={} now={} | fuse in {} bombs in {} amplify in {} | charges{} | "
            "burning={} lightings={} fuses={} snuffed={} blown={} volleys={} amplify={} smoke={}", _engaged ? 1 : 0,
            _heroic ? 1 : 0, _now, Until(_fuseAt, _now), Until(_bombAt, _now), Until(_amplifyAt, _now), charges,
            _burning.size(), _lightings, _fusesLit, _snuffed, CountOf(BlownMask()), _volleys, _amplifies,
            SmokeStacks(_heroic, BlownMask()));
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his cave, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the fuses, the lobs and the smoke move every tick, cast or not (L8).
        _now += diff;
        _fuses.Update(me, diff);
        UpdateThrows();
        UpdateSmoke();
        if (_now >= _parkRenewAt)
            Park();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;     // he has no cast bar of his own (every cast is triggered); kept for a stray one

        if (_now >= _amplifyAt)
            CastAmplify();
        if (_now >= _fuseAt)
            TryLight();
        if (_now >= _bombAt)
            TryVolley();
        DoMeleeAttackIfReady();
    }

    // ---- CrawlPickups callbacks (from _fuses.Update, never a registry callback) -----------------------------------

    // GF1: a player without Amplify Flames touched the head: the burn, the cave-in cancelled, the charge stays live.
    void Snuffed(uint32 serial, Player* taker, Position const& at)
    {
        auto it = std::find_if(_burning.begin(), _burning.end(),
            [serial](Fuse const& f) { return f.serial == serial; });
        if (it == _burning.end())
            return;
        Fuse const fuse = *it;
        _burning.erase(it);
        if (fuse.caveIn)
            Mechanic::Cancel(me, fuse.caveIn);
        _charges[fuse.charge].busy = false;
        ++_snuffed;
        float const pct = Tune::kSnuffPct(_heroic);
        if (taker)
        {
            DungeonKit::RegistryHitSpec spec;
            spec.pct = pct;
            spec.tankPct = pct;
            spec.school = SPELL_SCHOOL_FIRE;
            spec.spellId = SPELL_FUSE_SNUFF;
            spec.weakened = false;      // a soak (SP GF1 Penalty: none)
            spec.tag = TAG_SNUFF;
            Track(DungeonKit::RegistryHit(me, GuidSet{ taker->GetGUID() }, spec));
        }
        LogGf("snuff", Acore::StringFormat("charge={} by={} at=({:.1f},{:.1f}) ran_ms={} pct={:.1f} snuffed={}",
            fuse.charge, taker ? taker->GetName() : "-", at.GetPositionX(), at.GetPositionY(), _now - fuse.litAt, pct,
            _snuffed));
    }

    // GF2: the head reached its charge (or its life ran out: a stalled head blows when its zone resolves).
    void FuseArrived(uint32 serial, Position const& at, char const* why)
    {
        auto it = std::find_if(_burning.begin(), _burning.end(),
            [serial](Fuse const& f) { return f.serial == serial; });
        if (it == _burning.end())
            return;
        Fuse const fuse = *it;
        _burning.erase(it);
        LogGf("fuse-end", Acore::StringFormat("charge={} why={} at=({:.1f},{:.1f}) ran_ms={}", fuse.charge, why,
            at.GetPositionX(), at.GetPositionY(), _now - fuse.litAt));
        Blow(fuse.charge, fuse.caveIn, why);
    }

private:
    struct Charge
    {
        ObjectGuid guid;
        Position at;
        bool blown = false;
        bool busy = false;      // a head is running at it
    };

    struct Fuse
    {
        uint32 serial = 0;
        uint32 pickup = 0;
        std::size_t charge = 0;
        MechanicHandle caveIn;
        uint32 litAt = 0;
    };

    struct Throw
    {
        ObjectGuid stalker;
        uint32 at = 0;
    };

    // ---- picks ---------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his cave (rule 5: a corpse runner the combat
    // pulse pulled in is never picked or struck).
    std::vector<Player*> FightPlayers() const
    {
        std::vector<Player*> out;
        for (auto const& ref : me->GetMap()->GetPlayers())
        {
            Player* player = ref.GetSource();
            if (CountsAsPlayer(player) && me->IsInCombatWith(player)
                && _room.Contains(DungeonKit::PlaneOf(player), player->GetPositionZ()))
                out.push_back(player);
        }
        return out;
    }

    static GuidSet GuidsOf(std::vector<Player*> const& players)
    {
        GuidSet out;
        for (Player* p : players)
            out.insert(p->GetGUID());
        return out;
    }

    uint8 BlownMask() const
    {
        uint8 mask = 0;
        for (std::size_t i = 0; i < kChargeCount; ++i)
            if (_charges[i].blown)
                mask = uint8(mask | BitOf(i));
        return mask;
    }

    uint8 BusyMask() const
    {
        uint8 mask = 0;
        for (std::size_t i = 0; i < kChargeCount; ++i)
            if (_charges[i].busy)
                mask = uint8(mask | BitOf(i));
        return mask;
    }

    uint32 LiveCharges() const
    {
        return uint32(kChargeCount) - CountOf(BlownMask());
    }

    // A charge's floor spot (the wall spots of s7 #21 A; the floor height read at the summon), facing into the cave.
    Position ChargeSpot(std::size_t i) const
    {
        Vec2 const p = kChargeSpots[i];
        float z = me->GetMapHeight(p.x, p.y, kGalgannSpawn.z + 4.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - kGalgannSpawn.z) > 6.f)
            z = kGalgannSpawn.z;
        return Position(p.x, p.y, z, ChargeFacing(i));
    }

    // ---- the charges ---------------------------------------------------------------------------------------------

    void SpawnCharges()
    {
        for (std::size_t i = 0; i < kChargeCount; ++i)
        {
            Charge& c = _charges[i];
            c = Charge{};
            c.at = ChargeSpot(i);
            if (TempSummon* keg = me->SummonCreature(NPC_BLASTING_CHARGE, c.at, TEMPSUMMON_MANUAL_DESPAWN))
                c.guid = keg->GetGUID();
            else
                LogGf("charge-refused", Acore::StringFormat("charge={} the summon failed", i));
        }
    }

    Creature* ChargeUnit(std::size_t i) const
    {
        ObjectGuid const guid = _charges[i].guid;
        return guid ? me->GetMap()->GetCreature(guid) : nullptr;
    }

    // ---- the park (the bots' tank holds him in the cave's middle) --------------------------------------------------

    void Park()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        Position const middle(kCaveMiddle.x, kCaveMiddle.y, kGalgannSpawn.z, 0.f);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(middle), kParkYd, Ms(Tune::kParkMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        _parkRenewAt = _now + Tune::kParkRenewMs;
    }

    // ---- GF1 Fire in the Hole ------------------------------------------------------------------------------------

    void TryLight()
    {
        if (!CanLight(BlownMask(), BusyMask()))
        {
            if (BlownMask() == kAllCharges)
            {
                _fuseAt = kNever;   // GF2 cap: four cave-ins, no more fuses
                LogGf("fuse-cap", "every charge has blown");
            }
            else
                _fuseAt = _now + Tune::kHoldGapMs;  // every live charge has a head on it: soon again
            return;
        }
        if (HoldFuse(_heroic, _now, _bombsLandAt))
            return;     // normal: the bombs land first (SP: fuses and bombs never overlap)
        if (!LightFuses(FuseCount(_heroic, _lightings), "timer"))
        {
            _fuseAt = _now + Tune::kHoldGapMs;
            return;
        }
        _fuseAt = NextDue(_fuseAt, Tune::kFuseEveryMs(_heroic), _now);
    }

    bool LightFuses(uint32 count, char const* why)
    {
        std::vector<std::size_t> const picks = PickCharges(BlownMask(), BusyMask(), _lastMask, DungeonKit::PlaneOf(me),
            count, urand(0, 0xFFFF));
        uint32 lit = 0;
        uint8 aimed = 0;
        std::string names;
        for (std::size_t i : picks)
            if (StartFuse(i))
            {
                ++lit;
                aimed = uint8(aimed | BitOf(i));
                names += Acore::StringFormat(" {}", i);
            }
        if (!lit)
        {
            LogGf("fuse-refused", Acore::StringFormat("why={} wanted={} picks={}", why, count, picks.size()));
            return false;
        }
        _lastMask = aimed;
        ++_lightings;
        Talk(SAY_FUSE);
        LogGf("fuse", Acore::StringFormat("why={} lighting={} count={} charges:{} speed={:.1f} burning={}", why,
            _lightings, lit, names, Tune::kFuseSpeed(_heroic), _burning.size()));
        return true;
    }

    // One head from beside him to charge `i`, with its cave-in registered beside it (the run is the warning). The
    // head starts kFuseStartYd out along its line (R-2-S2B M1: heroic's two heads never lie on one spot at his feet).
    bool StartFuse(std::size_t i)
    {
        Creature* keg = ChargeUnit(i);
        if (!keg || _charges[i].blown)
            return false;
        Position const& spot = _charges[i].at;
        Vec2 const from = DungeonKit::PlaneOf(me);
        Vec2 const out = FuseStart(from, Vec2{ spot.GetPositionX(), spot.GetPositionY() });
        float z = me->GetMapHeight(out.x, out.y, me->GetPositionZ() + 4.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - me->GetPositionZ()) > 6.f)
            z = me->GetPositionZ();
        Position const start(out.x, out.y, z, DungeonKit::BearingTo(from, Vec2{ spot.GetPositionX(),
            spot.GetPositionY() }));
        float const speed = Tune::kFuseSpeed(_heroic);
        float const run = start.GetExactDist2d(spot.GetPositionX(), spot.GetPositionY());
        uint32 const warnMs = CaveInWarnMs(run, speed);
        float const blast = Tune::kBlastPct(_heroic);

        MechanicHandle caveIn;
        {
            MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(spot),
                Tune::kCaveInDeg, Tune::kCaveInYd), Ms(warnMs));
            ref.Damage(blast).TankDamage(blast).School(SPELL_SCHOOL_FIRE).Spell(SPELL_CAVE_IN_BLAST).Within(_bounds)
                .Tag(TAG_CAVE_IN);
            caveIn = ref.Handle();
        }

        uint32 const serial = ++_fuseSerial;
        Map* map = me->GetMap();
        ObjectGuid const boss = me->GetGUID();
        BossMechanics::SpotBounds const bounds = _bounds;
        DungeonKit::CrawlPickupSpec spec;
        spec.entry = NPC_FUSE_HEAD;
        spec.radius = Tune::kFuseTouchYd;
        spec.zBand = Tune::kFuseZBandYd;
        spec.dwell = Milliseconds(0);
        spec.crawl = true;
        spec.wait = Ms(FuseWaitMs(run, speed));    // a run under the warning floor lies still first
        spec.crawlSpeed = speed;
        spec.reach = Tune::kFuseReachYd;
        spec.repath = Ms(Tune::kFuseRepathMs);
        spec.life = Ms(warnMs);
        // s7 #24 A: any player without Amplify Flames may stomp it (the touch and the bots' claim alike).
        spec.who.auraSpell = SPELL_AMPLIFY_FLAMES;
        spec.who.maxStacks = 0;
        BossMechanics::Ordering order;
        // R-2-S2B m2: the tank and the healer claim one only when nobody else can (rule 20; the tank stays in the
        // park, and still snuffs a head on touch). HasRole is a mask test.
        order.roleLast = BossMechanics::Role::Tank | BossMechanics::Role::Healer;
        spec.order = order;
        spec.count = 1;
        spec.oneClaimPerBot = true;     // heroic's two heads: two stompers
        spec.retakeGap = Ms(Tune::kFuseRetakeMs);   // R-2-S2B M1: and one player never snuffs both
        spec.tag = TAG_FUSE;
        spec.configure = [bounds](MechanicRef& ref) { ref.Within(bounds); };
        spec.onPick = [map, boss, serial](Player* taker, Position const& at)
        {
            if (boss_galgann_firehammer_rework* ai = From(map, boss))
                ai->Snuffed(serial, taker, at);
        };
        spec.onReach = [map, boss, serial](ObjectGuid /*goal*/, Position const& at)
        {
            if (boss_galgann_firehammer_rework* ai = From(map, boss))
                ai->FuseArrived(serial, at, "arrived");
        };
        spec.onExpire = [map, boss, serial](Position const& at)
        {
            if (boss_galgann_firehammer_rework* ai = From(map, boss))
                ai->FuseArrived(serial, at, "expired");
        };
        DungeonKit::CrawlGoal goal;
        goal.unit = keg->GetGUID();
        goal.point = spot;
        uint32 const id = _fuses.Add(me, start, std::move(spec), goal);
        if (!id)
        {
            Mechanic::Cancel(me, caveIn);
            LogGf("fuse-refused", Acore::StringFormat("charge={} the head did not summon", i));
            return false;
        }
        if (Creature* head = map->GetCreature(_fuses.UnitOf(id)))
            head->CastSpell(head, SPELL_FUSE_EMBERS, true);
        _burning.push_back(Fuse{ serial, id, i, caveIn, _now });
        _charges[i].busy = true;
        ++_fusesLit;
        LogGf("fuse-lit", Acore::StringFormat("charge={} run={:.1f} wait_ms={} warn_ms={} serial={}", i, run,
            FuseWaitMs(run, speed), warnMs, serial));
        return true;
    }

    // ---- GF2 Cave-in -----------------------------------------------------------------------------------------------

    // Charge `i` blows: the half circle resolves now (a test blow registers one first), the shake, the emote, the
    // broken keg, Burning Rubble for the fight, heroic's smoke.
    void Blow(std::size_t i, MechanicHandle caveIn, char const* why)
    {
        Charge& c = _charges[i];
        if (c.blown)
            return;
        c.blown = true;
        c.busy = false;
        Position const spot = c.at;
        if (!caveIn)
        {
            MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(spot),
                Tune::kCaveInDeg, Tune::kCaveInYd), Ms(kWarningFloorMs));
            float const blast = Tune::kBlastPct(_heroic);
            ref.Damage(blast).TankDamage(blast).School(SPELL_SCHOOL_FIRE).Spell(SPELL_CAVE_IN_BLAST).Within(_bounds)
                .Tag(TAG_CAVE_IN);
            caveIn = ref.Handle();
        }
        Mechanic::Detonate(me, caveIn);     // resolves on the registry's next tick
        Track(caveIn);

        if (Creature* keg = ChargeUnit(i))
        {
            keg->CastSpell(keg, SPELL_BLAST_LOOK, true);
            keg->CastSpell(keg, SPELL_FALL_LOOK, true);
            keg->CastSpell(keg, SPELL_FALL_RING_LOOK, true);
            keg->SetDisplayId(kBrokenKegDisplay, Tune::kBrokenKegScale);    // rule 4: one call
        }
        Talk(EMOTE_BLAST);

        // The shake: everyone in the cave (the group failure, capped by the four charges).
        std::vector<Player*> const players = FightPlayers();
        float const shake = Tune::kShakePct(_heroic);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = shake;
        spec.tankPct = shake;
        spec.school = SPELL_SCHOOL_FIRE;
        spec.spellId = SPELL_CAVE_IN_SHAKE;
        spec.weakened = false;
        spec.tag = TAG_SHAKE;
        Track(DungeonKit::RegistryHit(me, GuidsOf(players), spec));

        // Burning Rubble: the same half circle, lasting (Lingering: no Weakened).
        float const rubble = Tune::kRubblePct(_heroic);
        {
            MechanicRef ref = Mechanic::Zone(me, BossMechanics::Shapes::Cone(BossMechanics::Anchor(spot),
                Tune::kCaveInDeg, Tune::kCaveInYd), Ms(Tune::kRubbleTickMs));
            ref.Persistent(Ms(Tune::kRubbleLifeMs), Ms(Tune::kRubbleTickMs)).Damage(rubble).TankDamage(rubble)
                .School(SPELL_SCHOOL_FIRE).Spell(SPELL_BURNING_RUBBLE).Rider(SPELL_RUBBLE_SLOW).NoFillTimer()
                .Within(_bounds).Tag(TAG_RUBBLE);
            if (ref.Handle())
                _rubble.push_back(ref.Handle());    // lasting: cancelled by name (Cleanup), not through _live
        }
        Vec2 const look = DungeonKit::Advance(Vec2{ spot.GetPositionX(), spot.GetPositionY() }, spot.GetOrientation(),
            Tune::kRubbleLookAheadYd);
        if (TempSummon* stalker = me->SummonCreature(NPC_FUSE_HEAD, Position(look.x, look.y, spot.GetPositionZ(),
            spot.GetOrientation()), TEMPSUMMON_MANUAL_DESPAWN))
            stalker->CastSpell(stalker, SPELL_RUBBLE_LOOK, true);

        uint32 const stacks = SmokeStacks(_heroic, BlownMask());
        if (stacks)
        {
            Talk(EMOTE_SMOKE);
            _smokeAt = _now;    // the new stack lands now, then every second
        }
        LogGf("cave-in", Acore::StringFormat("charge={} why={} blast={:.1f} shake={:.1f} players={} rubble={:.1f} "
            "blown={} smoke={}", i, why, Tune::kBlastPct(_heroic), shake, players.size(), rubble, CountOf(BlownMask()),
            stacks));
    }

    // ---- GF3 Firebombs ---------------------------------------------------------------------------------------------

    void TryVolley()
    {
        if (HoldBombs(_heroic, !_burning.empty()))
            return;     // normal: a head burns; the volley waits for it (SP: fuses and bombs never overlap)
        Volley("timer");
        _bombAt = NextDue(_bombAt, Tune::kBombEveryMs(_heroic), _now);
    }

    void Volley(char const* why)
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return;
        Acore::Containers::RandomShuffle(players);
        uint32 const count = BombCount(_heroic, uint32(players.size()));
        float const pct = Tune::kBombPct(_heroic);
        std::string names;
        for (uint32 n = 0; n < count; ++n)
        {
            Player* target = players[n];
            Position const at = target->GetPosition();
            MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(at), Tune::kBombYd, Ms(Tune::kBombFlightMs));
            ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_FIRE).Spell(SPELL_FIREBOMB_HIT).Weakened()
                .Within(_bounds).Tag(TAG_FIREBOMB);
            Track(ref.Handle());
            if (TempSummon* stalker = me->SummonCreature(NPC_FUSE_HEAD, at, TEMPSUMMON_TIMED_DESPAWN,
                Tune::kBombStalkerMs))
            {
                uint32 const delay = ThrowDelayMs(me->GetExactDist2d(at.GetPositionX(), at.GetPositionY()));
                if (delay)
                    _throws.push_back(Throw{ stalker->GetGUID(), _now + delay });
                else
                    me->CastSpell(stalker, SPELL_FIREBOMB_THROW, true);
            }
            names += Acore::StringFormat(" {}", target->GetName());
        }
        _bombsLandAt = _now + Tune::kBombFlightMs;
        ++_volleys;
        Talk(SAY_FIREBOMBS);
        LogGf("firebombs", Acore::StringFormat("why={} volley={} count={} pct={:.1f}:{}", why, _volleys, count, pct,
            names));
    }

    // The lobs leave so they land with their circles (look only: the circles own the hits).
    void UpdateThrows()
    {
        for (auto it = _throws.begin(); it != _throws.end();)
        {
            if (_now < it->at)
            {
                ++it;
                continue;
            }
            if (Creature* stalker = me->GetMap()->GetCreature(it->stalker))
                me->CastSpell(stalker, SPELL_FIREBOMB_THROW, true);
            it = _throws.erase(it);
        }
    }

    // ---- GF4 Amplify Flames ----------------------------------------------------------------------------------------

    void CastAmplify()
    {
        _amplifyAt = NextDue(_amplifyAt, Tune::kAmplifyEveryMs, _now);
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return;
        Player* target = Acore::Containers::SelectRandomContainerElement(players);
        // Triggered: it always lands (no bar, no school lockout; the kick table has no kick on him).
        SpellCastResult const result = me->CastSpell(target, SPELL_AMPLIFY_FLAMES, true);
        if (result == SPELL_CAST_OK)
            ++_amplifies;
        LogGf("amplify", Acore::StringFormat("target={} tank={} result={} count={}", target->GetName(),
            target == me->GetVictim() ? 1 : 0, uint32(result), _amplifies));
    }

    // ---- GF5 Choking Smoke (heroic) --------------------------------------------------------------------------------

    // Every second while a charge has blown: everyone in the cave carries one stack per blown charge and takes 1% a
    // second a stack (Fire, so an amplified player takes half again). Rule 25: the stacks are reasserted each time.
    void UpdateSmoke()
    {
        uint32 const stacks = SmokeStacks(_heroic, BlownMask());
        if (!stacks || _now < _smokeAt)
            return;
        _smokeAt = _now + Tune::kSmokeTickMs;
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
            return;
        for (Player* player : players)
        {
            uint32 const have = DungeonKit::Stacks(player, SPELL_CHOKING_SMOKE);
            if (have != stacks)
                DungeonKit::AddStacks(player, SPELL_CHOKING_SMOKE, int32(stacks) - int32(have), me,
                    Tune::kSmokeStackLimit);
        }
        float const pct = SmokePct(stacks);
        DungeonKit::RegistryHitSpec spec;
        spec.pct = pct;
        spec.tankPct = pct;
        spec.school = SPELL_SCHOOL_FIRE;
        spec.spellId = SPELL_CHOKING_SMOKE_HIT;
        spec.weakened = false;      // SP: never on the smoke
        spec.tag = TAG_SMOKE;
        Track(DungeonKit::RegistryHit(me, GuidsOf(players), spec));
    }

    // ---- descriptor, bookkeeping, cleanup --------------------------------------------------------------------------

    // Boss data (SP "Boss data"; the kick and dispel table): kill order Galgann only; no interrupt; Amplify Flames is
    // the expected Magic dispel (s7 #10 A). Choking Smoke is not dispellable.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.dispels.emplace_back(uint32(SPELL_AMPLIFY_FLAMES), Tune::kAmplifyDispelPriority);
        Mechanic::Describe(me, std::move(d));
    }

    void Track(MechanicHandle handle)
    {
        if (!handle)
            return;
        if (_live.size() >= kLiveHandleCap)
            _live.erase(_live.begin());
        _live.push_back(handle);
    }

    // RB-1: everything of the pull, in one place: the registry handles (the cave-ins, the rubble, the park), the
    // fuses, the charges and the look stalkers (his summons), the pending lobs, every player's Amplify Flames and
    // Choking Smoke, the clocks and counters, the leash.
    void Cleanup(char const* why)
    {
        _fuses.Clear(me);
        for (Fuse const& fuse : _burning)
            if (fuse.caveIn)
                Mechanic::Cancel(me, fuse.caveIn);
        _burning.clear();
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (MechanicHandle const& handle : _rubble)
            Mechanic::Cancel(me, handle);
        _rubble.clear();
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
        _throws.clear();
        summons.DespawnAll();
        for (Charge& c : _charges)
            c = Charge{};
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_AMPLIFY_FLAMES) || player->HasAura(SPELL_CHOKING_SMOKE))
                    {
                        player->RemoveAurasDueToSpell(SPELL_AMPLIFY_FLAMES);
                        player->RemoveAurasDueToSpell(SPELL_CHOKING_SMOKE);
                        ++cleared;
                    }
        bool const was = _engaged;
        _engaged = false;
        _now = 0;
        _fuseAt = 0;
        _bombAt = 0;
        _amplifyAt = 0;
        _smokeAt = 0;
        _parkRenewAt = 0;
        _bombsLandAt = 0;
        _lastMask = 0;
        _lightings = 0;
        _fusesLit = 0;
        _snuffed = 0;
        _volleys = 0;
        _amplifies = 0;
        _arena.Reset();
        if (was || cleared)
            LogGf("cleanup", Acore::StringFormat("why={} auras-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    DungeonKit::CrawlPickups _fuses;
    std::array<Charge, kChargeCount> _charges{};
    std::vector<Fuse> _burning;
    std::vector<Throw> _throws;
    std::vector<MechanicHandle> _live;
    std::vector<MechanicHandle> _rubble;
    MechanicHandle _park;
    uint32 _now = 0;            // the fight clock
    uint32 _fuseAt = 0;
    uint32 _bombAt = 0;
    uint32 _amplifyAt = 0;
    uint32 _smokeAt = 0;
    uint32 _parkRenewAt = 0;
    uint32 _bombsLandAt = 0;
    uint32 _fuseSerial = 0;     // never reset: a callback from a cleared pull finds no fuse
    uint32 _lightings = 0;
    uint32 _fusesLit = 0;
    uint32 _snuffed = 0;
    uint32 _volleys = 0;
    uint32 _amplifies = 0;
    uint8 _lastMask = 0;        // the last lighting's charges (SP "never the last one")
    bool _heroic = false;
    bool _engaged = false;
};

namespace
{
    boss_galgann_firehammer_rework* GalgannAI(ChatHandler* handler)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_GALGANN);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_galgann_firehammer_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("Galgann Firehammer does not run boss_galgann_firehammer_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_galgann_firehammer_rework* ai = GalgannAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("Galgann Firehammer is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("galgann {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_GALGANN, BOSS_GALGANN);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_galgann_firehammer_rework* ai = GalgannAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("galgann: {}", ai->DescribeState());
        return true;
    }

    bool HandleFuse(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FUSE, "fuse"); }
    bool HandleFuseTwo(ChatHandler* handler) { return Fire(handler, ACTION_TEST_FUSE_TWO, "fuse2"); }
    bool HandleBlow(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BLOW, "blow"); }
    bool HandleBombs(ChatHandler* handler) { return Fire(handler, ACTION_TEST_BOMBS, "bombs"); }
    bool HandleAmplify(ChatHandler* handler) { return Fire(handler, ACTION_TEST_AMPLIFY, "amplify"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",    HandleInfo,    SEC_GAMEMASTER, Console::No },
            { "state",   HandleState,   SEC_GAMEMASTER, Console::No },
            { "fuse",    HandleFuse,    SEC_GAMEMASTER, Console::No },
            { "fuse2",   HandleFuseTwo, SEC_GAMEMASTER, Console::No },
            { "blow",    HandleBlow,    SEC_GAMEMASTER, Console::No },
            { "bombs",   HandleBombs,   SEC_GAMEMASTER, Console::No },
            { "amplify", HandleAmplify, SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_galgann_firehammer_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_galgann_firehammer_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("galgann", TestCommands());
}

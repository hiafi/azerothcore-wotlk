/*
 * mod-dungeon-bosses, Uldaman D5: the Ancient Stone Keeper (7206), the second boss of section 2, normal and heroic.
 * Build spec: docs/dungeons/uldaman-rework.md "## Ancient Stone Keeper" (AK0-AK4, Build spec 1555), rulings 19 and 36;
 * handoff section 3.5 row D5, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (his hall), 3.9 row 6,
 * section 7 #10 A, #19 A, #23 A, #24 A, #25 A, #26 (h), (i) A, #27 A, section 10. Replaces SmartAI 7206 rows 0-2
 * (dropped by rev_ancient_stone_keeper_uldaman.sql: Sand Storms 10132 and 10094 are no longer cast, the storm's random
 * move is the script's; his patrol 275530 stays out of combat). Bound by apps/dbc-tools
 * source/npcs/uldaman/ancient_stone_keeper.py; numbers in AncientStoneKeeperLogic.h, health in UldamanRework.h Health;
 * the texts in the rev.
 *
 *   AK0        Melee: stock on normal; heroic about 10% of the tank row a hit (WP-H's DamageModifier override).
 *   AK1        Dust Gale: from 20 s, every 30 s (heroic 25 s). He turns the wind: the emote names the side, a wall of
 *              sand (wind stalkers 301230 with the cyclone) rises along it and he casts for 5 s; at the end everyone
 *              the side's source (1 yd inside its middle, s7 #23 A) can see takes 60% (heroic 90%) Nature. A
 *              registry Hide with the six pillars as bare blockers (the judge is real line of sight); the side is
 *              random, never the side the last gale ended on.
 *   AK1b       Veering Gale (heroic): from the second gale the wind veers, one more side each gale (ruling 36: no
 *              cap; a safety ceiling of 12, logged), each 90 degrees on the same way and landing 3 s after the last.
 *              Every side's Hide is registered at the bar's start with InTurn (BM-U: bots take each lee in turn)
 *              and WatchZones (a storm drifting into a lee moves the spots); each side's wall rises 5 s before it
 *              lands; the emote names the first two sides.
 *   AK2        Sand Storms: from 8 s, every 15 s, 1 (heroic 2) at random players' spots, the tank included. A stock
 *              Sand Storm 7226 (made not attackable; its stock aura stripped) carries a lasting 5 yd zone for 30 s:
 *              3% (heroic 5%) Nature a second and Harsh Winds (-50% speed, a 1 s silence). It wanders within 10 yd of
 *              where it settled and drifts downwind at 2 yd/s while a gale blows (the bar, then each veer's 3 s).
 *   AK3        Scouring Sands: from 6 s, every 12 s, never during a gale: a 2 s bar and a 10 yd, 60 degree Frontal at
 *              his target: anyone else in it 40% (heroic 60%), his target 20% of the tank row (Nature).
 *   AK4        Dust Devil: from 12 s, every 20 s, 1 (heroic 2) random players, the tank included: Magic, 10 s, 3%
 *              (heroic 5%) Nature every 2 s, the bots' dispel. Dispelled: gone. Expired: a Sand Storm rises there.
 *
 * The bots' tank pulls him to the hall's middle and holds him there between gales (a tank-only Park, no marker,
 * cancelled while a gale blows). Every firing logs one INFO line "uldaman-build stonekeeper <mechanic> ...";
 * `.dbtest uldaman stonekeeper <mechanic>` fires one (gale, gale2, gale4, storm, sands, devil, expire) and `state`
 * prints the clocks.
 */

#include "ArenaGuard.h"
#include "AncientStoneKeeperLogic.h"
#include "BossMechanics.h"
#include "Chat.h"
#include "Containers.h"
#include "Creature.h"
#include "DungeonKit.h"
#include "DungeonKitFields.h"
#include "Map.h"
#include "MechanicDescriptor.h"
#include "MotionMaster.h"
#include "MoveSpline.h"
#include "MovementTypedefs.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "ScriptedCreature.h"
#include "SpellAuras.h"
#include "StringFormat.h"
#include "TemporarySummon.h"
#include "UldamanKit.h"
#include "UldamanRework.h"
#include "UldamanTestCommand.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <string>
#include <vector>

using namespace Acore::ChatCommands;
using namespace UldamanRework;
using namespace UldamanStoneKeeper;
using BossMechanics::MechanicHandle;
using BossMechanics::MechanicRef;

namespace
{
    char constexpr kKey[] = "stonekeeper";

    // Registered once bound (R-1-FW m-4): ancient_stone_keeper.py binds 7206 to this script in the same change.
    bool constexpr kBound = true;

    // The oldest transient handles (long resolved) are dropped past this; the storms and the gale's Hides are held
    // apart.
    std::size_t constexpr kLiveHandleCap = 48;
    uint32 constexpr kNever = std::numeric_limits<uint32>::max();
    uint32 constexpr kMovePointStorm = 1;
    uint32 constexpr kMovePointSweep = 2;
    uint32 constexpr kFloorTries = 8;

    Milliseconds Ms(uint32 ms)
    {
        return Milliseconds(ms);
    }

    void LogAk(char const* mechanic, std::string const& detail = {})
    {
        DungeonKit::LogMechanic(kLogDungeon, kKey, mechanic, detail);
    }

    bool CountsAsPlayer(Player const* player)
    {
        return player && player->IsInWorld() && player->IsAlive() && !player->IsGameMaster();
    }

    Vec2 XY(Position const& p)
    {
        return { p.GetPositionX(), p.GetPositionY() };
    }

    std::string Until(uint32 at, uint32 now)
    {
        if (at == kNever)
            return "never";
        return at > now ? std::to_string(at - now) : std::string("0");
    }
}

// Ancient Stone Keeper 7206
struct boss_ancient_stone_keeper_rework : public BossAI
{
    explicit boss_ancient_stone_keeper_rework(Creature* creature)
        : BossAI(creature, BOSS_ANCIENT_STONE_KEEPER), _arena(StoneKeeperArena(), LeashOptions(kKey)),
        _room(StoneKeeperArena()), _bounds(StoneKeeperFloorBounds())
    {
    }

    static boss_ancient_stone_keeper_rework* From(Map* map, ObjectGuid guid)
    {
        Creature* boss = map ? map->GetCreature(guid) : nullptr;
        if (!boss || !boss->IsAIEnabled)
            return nullptr;
        return dynamic_cast<boss_ancient_stone_keeper_rework*>(boss->AI());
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
        _galeAt = Tune::kGaleFirstMs;
        _stormAt = Tune::kStormFirstMs;
        _sandsAt = Tune::kSandsFirstMs;
        _devilAt = Tune::kDevilFirstMs;

        Talk(SAY_AGGRO);
        OnBossPull(me, kKey);
        BossMechanics::EncounterOptions options;
        options.bossStateId = BOSS_ANCIENT_STONE_KEEPER;
        Mechanic::BeginEncounter(me, options);
        Describe();
        Park();
        _arena.Engage(me);
        LogAk("engage", Acore::StringFormat("heroic={} who={}", _heroic ? 1 : 0, who ? who->GetName() : "-"));
    }

    void EnterEvadeMode(EvadeReason why) override
    {
        LogAk("evade", Acore::StringFormat("reason={} gales={} storms={} devils={}", uint32(why), _gales, _stormsMade,
            _devilsCast));
        Cleanup("evade");
        BossAI::EnterEvadeMode(why);
    }

    void JustDied(Unit* killer) override
    {
        Talk(SAY_DEATH);
        LogAk("death", Acore::StringFormat("killer={} gales={} sides={} storms={} sands={} devils={} expired={}",
            killer ? killer->GetName() : "-", _gales, _sidesBlown, _stormsMade, _sandsCast, _devilsCast,
            _devilsExpired));
        BossAI::JustDied(killer);
        Cleanup("death");
    }

    // His kit units (the storms, their discs, the wind stalkers) are tracked for the cleanup and kept passive: no zone
    // in combat (BossAI's default would put them in it).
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
            case ACTION_TEST_GALE:
                if (!_gale.active)
                    _galeAt = _now;
                break;
            case ACTION_TEST_GALE_TWO:
                if (!_gale.active)
                    StartGale(2, "test");
                break;
            case ACTION_TEST_GALE_FOUR:
                if (!_gale.active)
                    StartGale(4, "test");
                break;
            case ACTION_TEST_STORM:
                StormsOnPlayers(1, "test");
                break;
            case ACTION_TEST_SANDS:
                if (!_gale.active && !me->HasUnitState(UNIT_STATE_CASTING))
                    StartSands("test");
                break;
            case ACTION_TEST_DEVIL:
                CastDevils("test");
                break;
            case ACTION_TEST_EXPIRE:
                ExpireDevils();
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
            case DATA_TEST_GALES:
                return _gales;
            case DATA_TEST_STORMS:
                return uint32(_storms.size());
            case DATA_TEST_DEVILS:
                return uint32(_devils.size());
            case DATA_TEST_IN_GALE:
                return _gale.active ? 1 : 0;
            default:
                return 0;
        }
    }

    // `.dbtest uldaman stonekeeper state`.
    std::string DescribeState() const
    {
        std::string sides;
        for (uint32 k = 0; k < _gale.count; ++k)
            sides += Acore::StringFormat("{}{}", k ? ">" : "", SideName(_gale.sides[k]));
        return Acore::StringFormat("engaged={} heroic={} now={} | gale in {} storm in {} sands in {} devil in {} | "
            "gale={} sides={} landed={} | storms={} devils={} | gales={} sides_blown={} storms_made={} sands={} "
            "devils={} expired={}", _engaged ? 1 : 0, _heroic ? 1 : 0, _now, Until(_galeAt, _now),
            Until(_stormAt, _now), Until(_sandsAt, _now), Until(_devilAt, _now), _gale.active ? 1 : 0,
            sides.empty() ? std::string("-") : sides, _gale.landed, _storms.size(), _devils.size(), _gales,
            _sidesBlown, _stormsMade, _sandsCast, _devilsCast, _devilsExpired);
    }

    void UpdateAI(uint32 diff) override
    {
        UldamanRework::NoAssist(me);    // rule 29, LESSONS L1: every tick, before UpdateVictim
        if (!UpdateVictim())
            return;
        if (!_arena.Update(me, diff))
            return;     // off his hall, or nobody in it for 10 s: evading
        if (!_engaged)
            return;

        // The fight clock, the gale's walls and landings, the storms, the Dust Devils and the sands' landing move
        // every tick, cast or not (L8). Storms and devils are script summons and triggered casts: no bar to wait on.
        _now += diff;
        UpdateGale();
        UpdateSweeps();
        UpdateStorms(diff);
        UpdateDevils();
        UpdateSands();
        if (_now >= _stormAt)
        {
            StormsOnPlayers(Tune::kStormCount(_heroic), "timer");
            _stormAt = NextDue(_stormAt, Tune::kStormEveryMs, _now);
        }
        if (_now >= _devilAt)
        {
            CastDevils("timer");
            _devilAt = NextDue(_devilAt, Tune::kDevilEveryMs, _now);
        }
        if (!_gale.active && _now >= _parkRenewAt)
            Park();
        if (me->HasUnitState(UNIT_STATE_CASTING))
            return;     // the gale's or the sands' bar: the other waits for it

        if (!_gale.active && _now >= _galeAt)
            StartGale(GaleSides(_heroic, _gales), "timer");
        else if (_now >= _sandsAt && !_gale.active)
        {
            if (SandsHeld(_now, _galeEnd))
                _sandsAt = _galeEnd + Tune::kHoldGapMs;     // just after a gale: soon, on the same cadence below
            else
            {
                if (StartSands("timer"))
                    _sandsAt = NextDue(_sandsAt, Tune::kSandsEveryMs, _now);
                else
                    _sandsAt = _now + Tune::kRetryMs;   // rule 15: a refused bar (or no target) tries again in 1 s
            }
        }
        DoMeleeAttackIfReady();
    }

private:
    struct Gale
    {
        bool active = false;
        uint32 startAt = 0;
        uint32 count = 0;                       // sides this gale blows from
        uint32 risen = 0;                       // walls risen so far
        uint32 landed = 0;                      // sides landed so far
        int32 dir = 1;
        std::array<uint8, Tune::kSideCeiling> sides{};
        std::vector<MechanicHandle> hides;
        std::vector<std::vector<ObjectGuid>> walls;
    };

    struct Sweep
    {
        std::vector<ObjectGuid> stalkers;
        uint32 endAt = 0;
    };

    struct Storm
    {
        ObjectGuid guid;
        ObjectGuid disc;
        MechanicHandle zone;
        Vec2 home;
        uint32 endAt = 0;
        uint32 legAt = 0;
    };

    struct Devil
    {
        ObjectGuid player;
        uint32 lastRemaining = Tune::kDevilMs;
        uint32 tickAt = 0;
    };

    // ---- picks -----------------------------------------------------------------------------------------------------

    // The players of the fight: alive, not GMs, in combat with him, in his hall (rule 5: a corpse runner the combat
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

    // A floor point `yd` from `from` along `bearing`, stopped short of a wall or a pillar the collision probe meets;
    // nullopt off his hall or off the floor.
    std::optional<Position> ProbeFloor(WorldObject const* from, float bearing, float yd) const
    {
        float const x0 = from->GetPositionX();
        float const y0 = from->GetPositionY();
        float const z0 = from->GetPositionZ();
        float x = x0 + std::cos(bearing) * yd;
        float y = y0 + std::sin(bearing) * yd;
        float z = z0;
        from->GetMap()->CanReachPositionAndGetValidCoords(from, x, y, z, false, false);
        float dist = std::hypot(x - x0, y - y0);
        if (dist < yd - 0.5f)
            dist = std::max(0.f, dist - 1.f);   // a wall or a pillar stopped it: stop a yard short
        dist = std::min(dist, yd);
        x = x0 + std::cos(bearing) * dist;
        y = y0 + std::sin(bearing) * dist;
        z = from->GetMapHeight(x, y, z0 + 2.f);
        if (z <= INVALID_HEIGHT || std::fabs(z - z0) > 4.f)
            return std::nullopt;
        if (!_room.Contains({ x, y }, z))
            return std::nullopt;
        return Position(x, y, z, bearing);
    }

    // A player's spot on the floor (a jumping or falling player's z is not the storm's).
    Position FloorUnder(Player const* player) const
    {
        Position at = player->GetPosition();
        float const z = me->GetMapHeight(at.GetPositionX(), at.GetPositionY(), at.GetPositionZ() + 2.f);
        if (z > INVALID_HEIGHT && std::fabs(z - at.GetPositionZ()) <= 6.f)
            at.m_positionZ = z;
        return at;
    }

    // The floor's z at a side's source (the map's, else the measured fallback).
    float SourceZ(uint8 side) const
    {
        Vec2 const p = kGaleSources[side];
        float const fallback = kGaleSourceZ[side];
        float const z = me->GetMapHeight(p.x, p.y, fallback + 4.f);
        return (z <= INVALID_HEIGHT || std::fabs(z - fallback) > 3.f) ? fallback : z;
    }

    // ---- the park (the bots' tank holds him in the hall's middle between gales) ------------------------------------

    void Park()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        BossMechanics::Eligibility tankOnly;
        tankOnly.roles = BossMechanics::Role::Tank;
        Position const middle(kParkSpot.x, kParkSpot.y, kParkZ, 0.f);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(middle), kParkYd, Ms(Tune::kParkMs));
        ref.Park(me).NoTelegraph().Eligible(tankOnly).Within(_bounds).Tag(TAG_PARK);
        _park = ref.Handle();
        _parkRenewAt = _now + Tune::kParkRenewMs;
    }

    void Unpark()
    {
        if (_park)
            Mechanic::Cancel(me, _park);
        _park = {};
    }

    // ---- AK1 Dust Gale and AK1b the Veering Gale -------------------------------------------------------------------

    // The bar, the emote and every side's Hide at once (InTurn, WatchZones); the walls rise and the storms drift on
    // the gale's own clock (UpdateGale).
    void StartGale(uint32 wanted, char const* why)
    {
        uint32 const count = std::clamp<uint32>(wanted, 1, Tune::kSideCeiling);
        if (CeilingReached(_heroic, _gales) && !_ceilingLogged)
        {
            LogAk("veer-ceiling", Acore::StringFormat("gale={} sides={} (rule 44: a safety net, not a design cap)",
                _gales + 1, count));
            _ceilingLogged = true;
        }
        std::vector<Player*> const players = FightPlayers();
        if (players.empty())
        {
            _galeAt = _now + Tune::kHoldGapMs;
            return;
        }
        // Rule 15: the bar first; refused (nothing registered yet), the gale tries again in 1 s.
        SpellCastResult const bar = me->CastSpell(me, SPELL_DUST_GALE_CAST, false);
        if (bar != SPELL_CAST_OK)
        {
            _galeAt = _now + Tune::kRetryMs;
            LogAk("gale-bar-refused", Acore::StringFormat("result={} why={} (retry in {} ms)", uint32(bar), why,
                Tune::kRetryMs));
            return;
        }

        _gale = Gale{};
        _gale.active = true;
        _gale.startAt = _now;
        _gale.count = count;
        _gale.dir = VeerDirection(urand(0, 1));
        uint8 const first = PickFirstSide(_lastSide, urand(0, 0xFFFF));
        for (uint32 k = 0; k < count; ++k)
            _gale.sides[k] = SideAt(first, _gale.dir, k);
        _gale.walls.resize(count);
        ++_gales;
        Unpark();   // the tank takes him to a pillar like everyone else

        // Rule 5: only the fight's players are judged (a corpse runner in the doorway is not).
        BossMechanics::Eligibility fight;
        fight.carriers = GuidsOf(players);
        float const pct = Tune::kGalePct(_heroic);
        std::string names;
        for (uint32 k = 0; k < count; ++k)
        {
            uint8 const side = _gale.sides[k];
            Vec2 const src = kGaleSources[side];
            BossMechanics::HideSpec spec(BossMechanics::Anchor(Position(src.x, src.y, SourceZ(side), Downwind(side))));
            for (Vec2 const& pillar : kPillars)
                spec.Blocker(Position(pillar.x, pillar.y, FloorZAt(pillar), 0.f), kPillarHalfYd);
            spec.Range(Tune::kGaleRangeYd).Eye(Tune::kGaleEyeYd).WatchZones();
            uint32 const tag = k == 0 ? uint32(TAG_GALE) : uint32(TAG_VEER);
            Map* map = me->GetMap();
            ObjectGuid const boss = me->GetGUID();
            uint32 const gale = _gales;
            MechanicRef ref = Mechanic::Hide(me, spec, Ms(LandMs(k)));
            ref.InTurn().Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_DUST_GALE)
                .Eligible(fight).Within(_bounds).Tag(tag)
                .OnResolve([map, boss, gale, k, side](BossMechanics::ResolveResult const& r)
                {
                    // Log only (rule 11: nothing registers inside the registry's own callback).
                    if (From(map, boss))
                        LogAk("gale-hit", Acore::StringFormat("gale={} side={} k={} seen={} hidden={}", gale,
                            SideName(side), k, r.hits.size(), r.cleared.size()));
                });
            if (ref.IsValid())
                _gale.hides.push_back(ref.Handle());
            else
                LogAk("gale-refused", Acore::StringFormat("gale={} side={} k={}", _gales, SideName(side), k));
            names += Acore::StringFormat("{}{}", k ? ">" : "", SideName(side));
        }

        Talk(count > 1 ? VeerText(first, _gale.dir) : GaleText(first));
        _galeEnd = _now + GaleWindowMs(count);
        UpdateGale();   // the first wall rises and the storms start drifting with the bar
        LogAk("gale", Acore::StringFormat("why={} gale={} sides={} dir={} pct={:.0f} ends_in={} players={}", why,
            _gales, names, _gale.dir, pct, GaleWindowMs(count), players.size()));
    }

    // The gale's clock: each side's wall rises kWallLeadMs before it lands; at each landing the wall sweeps across
    // the hall and the storms turn to the next side's wind; the last landing ends the gale.
    void UpdateGale()
    {
        if (!_gale.active)
            return;
        uint32 const t = _now - _gale.startAt;
        while (_gale.risen < _gale.count && t >= WallRiseMs(_gale.risen))
        {
            RaiseWall(_gale.risen);
            if (_gale.risen == 0)
                DriftStorms(_gale.sides[0], LandMs(0));
            ++_gale.risen;
        }
        while (_gale.landed < _gale.count && t >= LandMs(_gale.landed))
        {
            uint32 const k = _gale.landed;
            SweepWall(k);
            _lastSide = _gale.sides[k];
            ++_sidesBlown;
            ++_gale.landed;
            if (_gale.landed < _gale.count)
                DriftStorms(_gale.sides[_gale.landed], Tune::kVeerGapMs);
        }
        if (_gale.landed >= _gale.count)
            EndGale("landed");
    }

    void EndGale(char const* why)
    {
        if (!_gale.active)
            return;
        uint32 const sides = _gale.landed;
        _gale.active = false;
        _galeEnd = _now;
        _galeAt = NextGaleAt(_galeAt, Tune::kGaleEveryMs(_heroic), _now, _galeEnd);
        for (Storm& s : _storms)
            s.legAt = _now + Tune::kWanderPauseMs;  // they settle where the wind left them, then wander again
        if (_engaged)
            Park();
        LogAk("gale-end", Acore::StringFormat("why={} gale={} sides={} next_in={}", why, _gales, sides,
            Until(_galeAt, _now)));
    }

    // A row of wind stalkers with the cyclone along side k's line through its source (points off the floor skipped).
    void RaiseWall(uint32 k)
    {
        uint8 const side = _gale.sides[k];
        Vec2 const src = kGaleSources[side];
        float const z0 = SourceZ(side);
        float const along = AlongSide(side);
        float const half = kWallHalfSpanYd[side];
        std::vector<ObjectGuid>& wall = _gale.walls[k];
        for (float off = -half; off <= half + 0.01f; off += kWallStepYd)
        {
            Vec2 const p = DungeonKit::Advance(src, along, off);
            float const z = me->GetMapHeight(p.x, p.y, z0 + 4.f);
            if (z <= INVALID_HEIGHT || std::fabs(z - z0) > 4.f || !_room.Contains(p, z))
                continue;
            if (TempSummon* stalker = me->SummonCreature(NPC_WIND_STALKER, Position(p.x, p.y, z, Downwind(side)),
                TEMPSUMMON_TIMED_DESPAWN, Tune::kWallBackstopMs))
            {
                stalker->CastSpell(stalker, SPELL_WALL_OF_SAND, true);
                wall.push_back(stalker->GetGUID());
            }
        }
        LogAk("wall", Acore::StringFormat("gale={} side={} k={} stalkers={}", _gales, SideName(side), k,
            wall.size()));
    }

    // Side k landed: its wall runs downwind across the hall (a look; the Hide owned the hit), the dust ring at the end.
    void SweepWall(uint32 k)
    {
        uint8 const side = _gale.sides[k];
        float const run = kSweepRunYd[side];
        float const speed = run * 1000.f / float(Tune::kSweepMs);
        Sweep sweep;
        sweep.endAt = _now + Tune::kSweepMs;
        for (ObjectGuid const& guid : _gale.walls[k])
            if (Creature* stalker = me->GetMap()->GetCreature(guid))
            {
                Vec2 const to = DungeonKit::Advance(DungeonKit::PlaneOf(stalker), Downwind(side), run);
                stalker->GetMotionMaster()->MovePoint(kMovePointSweep, Position(to.x, to.y, stalker->GetPositionZ(),
                    Downwind(side)), FORCED_MOVEMENT_NONE, speed, false);
                sweep.stalkers.push_back(guid);
            }
        _gale.walls[k].clear();
        if (!sweep.stalkers.empty())
            _sweeps.push_back(std::move(sweep));
        LogAk("landing", Acore::StringFormat("gale={} side={} k={} of={}", _gales, SideName(side), k + 1,
            _gale.count));
    }

    void UpdateSweeps()
    {
        for (auto it = _sweeps.begin(); it != _sweeps.end();)
        {
            if (_now < it->endAt)
            {
                ++it;
                continue;
            }
            for (ObjectGuid const& guid : it->stalkers)
                if (Creature* stalker = me->GetMap()->GetCreature(guid))
                {
                    stalker->CastSpell(stalker, SPELL_GALE_SWEEP_LOOK, true);
                    stalker->DespawnOrUnsummon(Ms(1000));
                }
            it = _sweeps.erase(it);
        }
    }

    // ---- AK2 Sand Storms --------------------------------------------------------------------------------------------

    void StormsOnPlayers(uint32 count, char const* why)
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return;
        Acore::Containers::RandomShuffle(players);
        std::string names;
        uint32 made = 0;
        for (uint32 n = 0; n < count && n < players.size(); ++n)
            if (SpawnStorm(FloorUnder(players[n]), why))
            {
                ++made;
                names += Acore::StringFormat(" {}", players[n]->GetName());
            }
        LogAk("storms", Acore::StringFormat("why={} count={}:{} live={}", why, made, names, _storms.size()));
    }

    // One storm at `at`: the stock Sand Storm 7226 (not attackable, its stock aura stripped) with the cyclone, its
    // sand disc on a wind stalker beside it, and the lasting 5 yd zone (the registry's tick and the Harsh Winds rider).
    bool SpawnStorm(Position const& at, char const* why)
    {
        TempSummon* storm = me->SummonCreature(NPC_SAND_STORM, at, TEMPSUMMON_MANUAL_DESPAWN);
        if (!storm)
        {
            LogAk("storm-refused", Acore::StringFormat("why={} the summon failed", why));
            return false;
        }
        storm->RemoveAurasDueToSpell(kStockStormAura);
        storm->SetUnitFlag(UnitFlags(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE));
        storm->CastSpell(storm, SPELL_SAND_STORM_LOOK, true);

        Storm s;
        s.guid = storm->GetGUID();
        s.home = DungeonKit::PlaneOf(storm);
        s.endAt = _now + Tune::kStormLifeMs;
        s.legAt = _now + Tune::kStormWarnMs;
        if (TempSummon* disc = me->SummonCreature(NPC_WIND_STALKER, at, TEMPSUMMON_MANUAL_DESPAWN))
        {
            disc->SetDisplayId(Tune::kStormDiscDisplay, Tune::kStormDiscScale);    // rule 4: one call
            s.disc = disc->GetGUID();
        }
        float const pct = Tune::kStormPct(_heroic);
        MechanicRef ref = Mechanic::Circle(me, BossMechanics::Anchor(storm), Tune::kStormYd, Ms(Tune::kStormWarnMs));
        ref.Persistent(Ms(Tune::kStormLifeMs - Tune::kStormWarnMs), Ms(Tune::kStormTickMs)).Damage(pct)
            .TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SAND_STORM).Rider(SPELL_HARSH_WINDS)
            .Within(_bounds).Tag(TAG_STORM);
        s.zone = ref.Handle();
        _storms.push_back(s);   // its lasting zone is cancelled by name (UpdateStorms, Cleanup), not through _live
        ++_stormsMade;
        if (_gale.active && _gale.landed < _gale.count)
        {
            // born into a blowing gale: it drifts with the rest for what is left of this side's wind
            uint32 const t = _now - _gale.startAt;
            uint32 const land = LandMs(_gale.landed);
            if (land > t)
                DriftStorm(_storms.back(), _gale.sides[_gale.landed], land - t);
        }
        LogAk("storm", Acore::StringFormat("why={} at=({:.1f},{:.1f}) pct={:.0f} live={}", why, at.GetPositionX(),
            at.GetPositionY(), pct, _storms.size()));
        return true;
    }

    // Move a storm and its disc together along one straight floor leg.
    void MoveStorm(Storm const& s, Position const& to, float speed)
    {
        if (Creature* storm = me->GetMap()->GetCreature(s.guid))
            storm->GetMotionMaster()->MovePoint(kMovePointStorm, to, FORCED_MOVEMENT_NONE, speed, false);
        if (s.disc)
            if (Creature* disc = me->GetMap()->GetCreature(s.disc))
                disc->GetMotionMaster()->MovePoint(kMovePointStorm, to, FORCED_MOVEMENT_NONE, speed, false);
    }

    // During a gale every storm drifts downwind of `side` at 2 yd/s for `ms` (stopped by a wall or a pillar, so a
    // storm beside a pillar slides into its lee); it settles where it ends.
    void DriftStorms(uint8 side, uint32 ms)
    {
        for (Storm& s : _storms)
            DriftStorm(s, side, ms);
    }

    void DriftStorm(Storm& s, uint8 side, uint32 ms)
    {
        Creature* storm = me->GetMap()->GetCreature(s.guid);
        if (!storm)
            return;
        std::optional<Position> to = ProbeFloor(storm, Downwind(side), DriftYd(ms));
        if (!to)
            return;
        MoveStorm(s, *to, Tune::kDriftSpeed);
        s.home = XY(*to);
        s.legAt = _now + ms + Tune::kWanderPauseMs;
    }

    // Storms end after 30 s; between gales each wanders within 10 yd of where it settled (rule 32: MovePoint legs).
    void UpdateStorms(uint32 diff)
    {
        _stormPoll += diff;
        if (_stormPoll < Tune::kStormPollMs || _storms.empty())
            return;
        _stormPoll = 0;
        for (auto it = _storms.begin(); it != _storms.end();)
        {
            Creature* storm = me->GetMap()->GetCreature(it->guid);
            if (!storm || _now >= it->endAt)
            {
                EndStorm(*it, storm);
                it = _storms.erase(it);
                continue;
            }
            if (!_gale.active && _now >= it->legAt && storm->movespline->Finalized())
            {
                for (uint32 i = 0; i < kFloorTries; ++i)
                {
                    float const leg = frand(Tune::kWanderLegMinYd, Tune::kWanderLegMaxYd);
                    std::optional<Position> to = ProbeFloor(storm, frand(0.f, DungeonKit::kTwoPi), leg);
                    if (to && DungeonKit::Distance(XY(*to), it->home) <= Tune::kWanderYd)
                    {
                        MoveStorm(*it, *to, Tune::kWanderSpeed);
                        it->legAt = _now + uint32(leg / Tune::kWanderSpeed * 1000.f) + Tune::kWanderPauseMs;
                        break;
                    }
                }
                if (_now >= it->legAt)
                    it->legAt = _now + Tune::kWanderPauseMs;    // no floor leg found: try again later
            }
            ++it;
        }
    }

    void EndStorm(Storm const& s, Creature* storm)
    {
        if (s.zone)
            Mechanic::Cancel(me, s.zone);
        if (storm)
            storm->DespawnOrUnsummon();
        if (s.disc)
            if (Creature* disc = me->GetMap()->GetCreature(s.disc))
                disc->DespawnOrUnsummon();
    }

    // ---- AK3 Scouring Sands -----------------------------------------------------------------------------------------

    // The bar at his target and the Frontal (everyone but his target); his target's share lands with it (UpdateSands).
    // False when the bar was refused: the cone is cancelled and nothing lands (rule 15: the caller retries in 1 s).
    bool StartSands(char const* why)
    {
        Unit* victim = me->GetVictim();
        if (!victim)
            return false;
        float const pct = Tune::kSandsPct(_heroic);
        MechanicRef ref = Mechanic::Cone(me, me, Tune::kSandsDeg, Tune::kSandsYd, Ms(Tune::kSandsCastMs),
            BossMechanics::TankExempt::Yes);
        ref.Damage(pct).TankDamage(pct).School(SPELL_SCHOOL_NATURE).Spell(SPELL_SCOURING_SANDS).Within(_bounds)
            .Tag(TAG_SCOURING);
        SpellCastResult const bar = me->CastSpell(victim, SPELL_SCOURING_SANDS_CAST, false);
        if (bar != SPELL_CAST_OK)
        {
            Mechanic::Cancel(me, ref.Handle());
            LogAk("sands-bar-refused", Acore::StringFormat("result={} why={} (retry in {} ms)", uint32(bar), why,
                Tune::kRetryMs));
            return false;
        }
        Track(ref.Handle());
        _sandsLandAt = _now + Tune::kSandsCastMs;
        _sandsTarget = victim->GetGUID();
        ++_sandsCast;
        LogAk("sands", Acore::StringFormat("why={} target={} pct={:.0f} tank_pct={:.0f}", why, victim->GetName(), pct,
            Tune::kSandsTankPct));
        return true;
    }

    // The sand blast and his target's 20% of the tank row (rule 17: the Frontal spares his target; this is its share).
    void UpdateSands()
    {
        if (_sandsLandAt == kNever || _now < _sandsLandAt)
            return;
        _sandsLandAt = kNever;
        me->CastSpell(me, SPELL_SCOURING_SANDS_LOOK, true);
        Unit* target = ObjectAccessor::GetUnit(*me, _sandsTarget);
        _sandsTarget.Clear();
        if (!target || !target->IsAlive() || !target->IsPlayer())
            return;
        if (!DungeonKit::InFrontalCone(DungeonKit::PlaneOf(me), me->GetOrientation(), DungeonKit::PlaneOf(target),
            Tune::kSandsDeg, Tune::kSandsYd, me->GetCombatReach()))
            return;     // his target stepped out of it
        DungeonKit::RegistryHitSpec spec;
        spec.pct = Tune::kSandsTankPct;
        spec.tankPct = Tune::kSandsTankPct;
        spec.school = SPELL_SCHOOL_NATURE;
        spec.spellId = SPELL_SCOURING_SANDS;
        spec.weakened = false;      // SP AK3 Penalty: none (the hit)
        spec.tag = TAG_SCOURING_TANK;
        Track(DungeonKit::RegistryHit(me, GuidSet{ target->GetGUID() }, spec));
    }

    // ---- AK4 Dust Devil ---------------------------------------------------------------------------------------------

    void CastDevils(char const* why)
    {
        std::vector<Player*> players = FightPlayers();
        if (players.empty())
            return;
        Acore::Containers::RandomShuffle(players);
        // players without one first (a fresh cast on a carrier only refreshes it)
        std::stable_partition(players.begin(), players.end(),
            [](Player const* p) { return !p->HasAura(SPELL_DUST_DEVIL); });
        uint32 const count = std::min<uint32>(Tune::kDevilCount(_heroic), uint32(players.size()));
        std::string names;
        for (uint32 n = 0; n < count; ++n)
        {
            Player* target = players[n];
            // Triggered: it always lands (no bar, no school lockout; the kick table has no kick on him).
            if (me->CastSpell(target, SPELL_DUST_DEVIL, true) != SPELL_CAST_OK)
                continue;
            ++_devilsCast;
            auto it = std::find_if(_devils.begin(), _devils.end(),
                [target](Devil const& d) { return d.player == target->GetGUID(); });
            if (it == _devils.end())
                _devils.push_back(Devil{ target->GetGUID(), Tune::kDevilMs, _now + Tune::kDevilTickMs });
            else
                it->lastRemaining = Tune::kDevilMs;
            names += Acore::StringFormat(" {}", target->GetName());
        }
        LogAk("devil", Acore::StringFormat("why={} count={}:{} pct={:.0f}", why, count, names,
            Tune::kDevilPct(_heroic)));
    }

    // Every tick: each carrier's 2 s hit while the aura holds; gone with almost nothing left it expired (a storm
    // rises at the player), gone sooner it was dispelled, stripped or its carrier died (nothing).
    void UpdateDevils()
    {
        for (auto it = _devils.begin(); it != _devils.end();)
        {
            Player* player = ObjectAccessor::GetPlayer(*me, it->player);
            Aura const* aura = player ? player->GetAura(SPELL_DUST_DEVIL, me->GetGUID()) : nullptr;
            if (aura)
            {
                it->lastRemaining = uint32(std::max(0, aura->GetDuration()));
                if (_now >= it->tickAt)
                {
                    it->tickAt = _now + Tune::kDevilTickMs;
                    float const pct = Tune::kDevilPct(_heroic);
                    DungeonKit::RegistryHitSpec spec;
                    spec.pct = pct;
                    spec.tankPct = pct;
                    spec.school = SPELL_SCHOOL_NATURE;
                    spec.spellId = SPELL_DUST_DEVIL_TICK;
                    spec.weakened = false;      // a DoT (SP: no Weakened)
                    spec.tag = TAG_DUST_DEVIL;
                    Track(DungeonKit::RegistryHit(me, GuidSet{ it->player }, spec));
                }
                ++it;
                continue;
            }
            bool const expired = DevilExpired(it->lastRemaining);
            if (expired && CountsAsPlayer(player) && _room.Contains(DungeonKit::PlaneOf(player),
                player->GetPositionZ()))
            {
                ++_devilsExpired;
                LogAk("devil-expired", Acore::StringFormat("player={}", player->GetName()));
                SpawnStorm(FloorUnder(player), "devil");
            }
            else
                LogAk("devil-cleared", Acore::StringFormat("player={} left_ms={}",
                    player ? player->GetName() : std::string("-"), it->lastRemaining));
            it = _devils.erase(it);
        }
    }

    // `.dbtest`: every live Dust Devil expires now (its storm rises on the next tick).
    void ExpireDevils()
    {
        for (Devil& d : _devils)
            if (Player* player = ObjectAccessor::GetPlayer(*me, d.player))
            {
                d.lastRemaining = 0;
                player->RemoveAurasDueToSpell(SPELL_DUST_DEVIL, me->GetGUID());
            }
    }

    // ---- descriptor, bookkeeping, cleanup --------------------------------------------------------------------------

    // Boss data (SP "Boss data"; the kick and dispel table): kill order the Keeper only (the storms are not
    // attackable); no interrupt; Dust Devil is the expected Magic dispel (s7 #10 A). Harsh Winds is not dispellable.
    void Describe()
    {
        BossMechanics::Descriptor d;
        d.dispels.emplace_back(uint32(SPELL_DUST_DEVIL), Tune::kDevilDispelPriority);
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

    // RB-1: everything of the pull, in one place: the registry handles (the gale's Hides, the storms' zones, the
    // sands, the devils' ticks, the park), the storms, their discs and the wind stalkers (his summons), every player's
    // Dust Devil and Harsh Winds, the clocks and counters, the leash.
    void Cleanup(char const* why)
    {
        for (MechanicHandle const& handle : _live)
            Mechanic::Cancel(me, handle);
        _live.clear();
        for (MechanicHandle const& handle : _gale.hides)
            Mechanic::Cancel(me, handle);
        for (Storm const& s : _storms)
            if (s.zone)
                Mechanic::Cancel(me, s.zone);
        _storms.clear();
        Unpark();
        _gale = Gale{};
        _sweeps.clear();
        _devils.clear();
        summons.DespawnAll();
        uint32 cleared = 0;
        if (Map* map = me->FindMap())
            for (auto const& ref : map->GetPlayers())
                if (Player* player = ref.GetSource())
                    if (player->HasAura(SPELL_DUST_DEVIL) || player->HasAura(SPELL_HARSH_WINDS))
                    {
                        player->RemoveAurasDueToSpell(SPELL_DUST_DEVIL);
                        player->RemoveAurasDueToSpell(SPELL_HARSH_WINDS);
                        ++cleared;
                    }
        bool const was = _engaged;
        _engaged = false;
        _now = 0;
        _galeAt = 0;
        _galeEnd = 0;
        _stormAt = 0;
        _sandsAt = 0;
        _sandsLandAt = kNever;
        _sandsTarget.Clear();
        _devilAt = 0;
        _parkRenewAt = 0;
        _stormPoll = 0;
        _lastSide = kNoSide;
        _gales = 0;
        _sidesBlown = 0;
        _stormsMade = 0;
        _sandsCast = 0;
        _devilsCast = 0;
        _devilsExpired = 0;
        _ceilingLogged = false;
        _arena.Reset();
        if (was || cleared)
            LogAk("cleanup", Acore::StringFormat("why={} auras-cleared={}", why, cleared));
    }

    DungeonKit::ArenaGuard _arena;
    Arena _room;
    BossMechanics::SpotBounds _bounds;
    Gale _gale;
    std::vector<Sweep> _sweeps;
    std::vector<Storm> _storms;
    std::vector<Devil> _devils;
    std::vector<MechanicHandle> _live;
    MechanicHandle _park;
    ObjectGuid _sandsTarget;
    uint32 _now = 0;            // the fight clock
    uint32 _galeAt = 0;
    uint32 _galeEnd = 0;        // the last gale's final landing (the sands' hold, the next gale's gap)
    uint32 _stormAt = 0;
    uint32 _sandsAt = 0;
    uint32 _sandsLandAt = kNever;
    uint32 _devilAt = 0;
    uint32 _parkRenewAt = 0;
    uint32 _stormPoll = 0;
    uint32 _gales = 0;
    uint32 _sidesBlown = 0;
    uint32 _stormsMade = 0;
    uint32 _sandsCast = 0;
    uint32 _devilsCast = 0;
    uint32 _devilsExpired = 0;
    uint8 _lastSide = kNoSide;  // the side the last gale ended on (SP: never the same twice in a row)
    bool _heroic = false;
    bool _engaged = false;
    bool _ceilingLogged = false;
};

namespace
{
    boss_ancient_stone_keeper_rework* KeeperAI(ChatHandler* handler)
    {
        Creature* boss = UldamanTest::FindBoss(handler, NPC_ANCIENT_STONE_KEEPER);
        if (!boss)
            return nullptr;
        auto* ai = boss->IsAIEnabled ? dynamic_cast<boss_ancient_stone_keeper_rework*>(boss->AI()) : nullptr;
        if (!ai)
            handler->SendErrorMessage("The Ancient Stone Keeper does not run boss_ancient_stone_keeper_rework.");
        return ai;
    }

    bool Fire(ChatHandler* handler, int32 action, char const* what)
    {
        boss_ancient_stone_keeper_rework* ai = KeeperAI(handler);
        if (!ai)
            return false;
        if (!ai->GetData(DATA_TEST_ENGAGED))
        {
            handler->SendErrorMessage("The Ancient Stone Keeper is not in combat: pull him first.");
            return false;
        }
        ai->DoAction(action);
        handler->PSendSysMessage("stonekeeper {}: fired. {}", what, ai->DescribeState());
        return true;
    }

    bool HandleInfo(ChatHandler* handler)
    {
        return UldamanTest::ShowBossInfo(handler, NPC_ANCIENT_STONE_KEEPER, BOSS_ANCIENT_STONE_KEEPER);
    }

    bool HandleState(ChatHandler* handler)
    {
        boss_ancient_stone_keeper_rework* ai = KeeperAI(handler);
        if (!ai)
            return false;
        handler->PSendSysMessage("stonekeeper: {}", ai->DescribeState());
        return true;
    }

    bool HandleGale(ChatHandler* handler) { return Fire(handler, ACTION_TEST_GALE, "gale"); }
    bool HandleGaleTwo(ChatHandler* handler) { return Fire(handler, ACTION_TEST_GALE_TWO, "gale2"); }
    bool HandleGaleFour(ChatHandler* handler) { return Fire(handler, ACTION_TEST_GALE_FOUR, "gale4"); }
    bool HandleStorm(ChatHandler* handler) { return Fire(handler, ACTION_TEST_STORM, "storm"); }
    bool HandleSands(ChatHandler* handler) { return Fire(handler, ACTION_TEST_SANDS, "sands"); }
    bool HandleDevil(ChatHandler* handler) { return Fire(handler, ACTION_TEST_DEVIL, "devil"); }
    bool HandleExpire(ChatHandler* handler) { return Fire(handler, ACTION_TEST_EXPIRE, "expire"); }

    ChatCommandTable const& TestCommands()
    {
        static ChatCommandTable const commands =
        {
            { "info",   HandleInfo,     SEC_GAMEMASTER, Console::No },
            { "state",  HandleState,    SEC_GAMEMASTER, Console::No },
            { "gale",   HandleGale,     SEC_GAMEMASTER, Console::No },
            { "gale2",  HandleGaleTwo,  SEC_GAMEMASTER, Console::No },
            { "gale4",  HandleGaleFour, SEC_GAMEMASTER, Console::No },
            { "storm",  HandleStorm,    SEC_GAMEMASTER, Console::No },
            { "sands",  HandleSands,    SEC_GAMEMASTER, Console::No },
            { "devil",  HandleDevil,    SEC_GAMEMASTER, Console::No },
            { "expire", HandleExpire,   SEC_GAMEMASTER, Console::No },
        };
        return commands;
    }
}

void AddSC_boss_ancient_stone_keeper_rework()
{
    if (kBound)
        RegisterDungeonReworkCreatureAI(boss_ancient_stone_keeper_rework, UldamanRework::kInstanceScriptName);
    UldamanTest::RegisterBoss("stonekeeper", TestCommands());
}

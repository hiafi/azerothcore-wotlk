/*
 * mod-dungeon-bosses, Dire Maul D1: Zevrim Thornhoof (11490), pure half (no engine headers;
 * tests/dire_maul_zevrim_test.cpp). Build spec docs/dungeons/dire-maul-1-east.md "Zevrim Thornhoof" (ZT1-ZT7, Build
 * spec 184-235), hub rulings 14-16; handoff section 3.5 D1 digest, 3.6 (numbers), 3.8 (his room, NAVMESH East 1),
 * section 7 #33 (a) and section 10 (every section 7 recommendation taken).
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsZevrim; apps/dbc-tools
 * source/npcs/dire_maul/zevrim_thornhoof.py declares the same ids), his creatures (301630-301634), his text groups, the
 * drill tags G1-E's row 1 reads, every percent and timer (`namespace Tune`, rule 24), the beat clock (rule 11, RB-17),
 * his room (the leash polygon, the bots' bounds, the prop), the altar, the pool spot rule (ZT2: at least 8 yd from the
 * altar, a whole 4 yd disc on floor, so at least 4 yd inside the west ledge, off the prop), the pool growth, the root
 * lane from the altar through a player to the wall (ZT3), the strip rule (a lane through him outside every pool and
 * older wall), Stolen Bark's cap and technical ceiling (ZT4), the Intense Pain cadence and heroic ramp (ZT6) and the
 * Sacrifice's phase machine (ZT1).
 *
 * Frame: WoW's map axes (+x north, +y west); NAVMESH East 1 ("east_zevrim.out").
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_ZEVRIM_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_ZEVRIM_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace DireMaulZevrim
{
    using DireMaulRework::kSpellsZevrim;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::Box2;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217250-217266; zevrim_thornhoof.py). 217267-217309 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum ZevrimSpells : std::uint32_t
    {
        SPELL_SACRIFICE_CAST    = kSpellsZevrim.first + 0,      // ZT1 the 2 s bar at the altar (Shadow, must land)
        SPELL_SACRIFICE_PULL    = kSpellsZevrim.first + 1,      // ZT1 the pull onto the stone (look, SV 263)
        SPELL_THORN_BINDINGS    = kSpellsZevrim.first + 2,      // ZT1 the victim's root (cast by the bindings, SV 38)
        SPELL_LEECH             = kSpellsZevrim.first + 3,      // ZT1 5% a second on the victim (Shadow, refflat)
        SPELL_LEECH_HEAL        = kSpellsZevrim.first + 4,      // ZT1 the same amount on him (script amount)
        SPELL_LEECH_BEAM        = kSpellsZevrim.first + 5,      // ZT1 the bindings' drain beam to him (SV 12655)
        SPELL_KNIFE             = kSpellsZevrim.first + 6,      // ZT1 normal: 40% to the victim at 8 s (SV 121)
        SPELL_KNIFE_LETHAL      = kSpellsZevrim.first + 7,      // ZT1 heroic: the knife kills (lethal strike)
        SPELL_BLOOD_HIT         = kSpellsZevrim.first + 8,      // ZT2 the pool's tick (resolve copy, Shadow)
        SPELL_BLOODFED          = kSpellsZevrim.first + 9,      // ZT2 on him while he stands in blood (SV 90554)
        SPELL_BLOODFED_HEAL     = kSpellsZevrim.first + 10,     // ZT2 1% of his health a second (script amount)
        SPELL_ROOTS_HIT         = kSpellsZevrim.first + 11,     // ZT3 the lane's hit (resolve copy, Nature)
        SPELL_ROOTS_ROOT        = kSpellsZevrim.first + 12,     // ZT3 the 3 s root rider (SV 38)
        SPELL_STOLEN_BARK       = kSpellsZevrim.first + 13,     // ZT4 5% less damage taken a stack (SV 6662)
        SPELL_BLOODROOT_HIT     = kSpellsZevrim.first + 14,     // ZT5 heroic: the wall's tick (resolve copy, Nature)
        SPELL_INTENSE_PAIN      = kSpellsZevrim.first + 15,     // ZT6 his own Intense Pain (Magic, the heroic ramp)
        SPELL_LEAP_LOOK         = kSpellsZevrim.first + 16,     // ZT1 his leap's landing dust (SV 12500)
    };
    std::uint32_t constexpr kSpellsUsed = 17;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (handoff section 3.3: 301630-301634 are D1's). 301632-301634 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum ZevrimCreatures : std::uint32_t
    {
        NPC_THORN_BINDINGS      = 301630,   // ZT1 the kill target on the victim (4,000 / 4,800, Iron Roots CDI 28634)
        NPC_BLOOD_POOL          = 301631,   // ZT2 the pool's look (CDI 90980, scale = radius / 6.5): a kit helper
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; he had none in stock). Yells, type 14.
    // ----------------------------------------------------------------------------------------------------------------
    enum ZevrimTexts : std::uint8_t
    {
        YELL_AGGRO      = 0,    // "More blood for the stone."
        YELL_SACRIFICE  = 1,    // "Onto the altar with you!" (ZT1)
        YELL_ROOTS      = 2,    // "Rise, Ironbark! Your roots are mine!" (ZT3)
        YELL_KNIFE      = 3,    // "It drinks. It drinks deep." (the knife falls)
        YELL_DEATH      = 4,    // "The chain... is broken..."
    };

    // The drill tags of G1-E's `dire-maul-east-shapes` row 1 (handoff section 3.9: tags 480 on; mod-boss-mechanics
    // src/MechanicDrill.h names them after G1-E reports): the registry shapes carry them so a sweep reads the boss's
    // pools, lanes and walls as the drill's.
    std::uint32_t constexpr kTagPool = 480;     // ZT2 the growing persistent circle
    std::uint32_t constexpr kTagLane = 481;     // ZT3 the lane from the altar (the parked one carries Park+ParkClear)
    std::uint32_t constexpr kTagLaneTank = 482; // ZT3 the lane through the tank (G1-E RootsTank: reported, eaten)
    std::uint32_t constexpr kTagWall = 483;     // ZT5 heroic: the persistent Bloodroot wall (G1-E Wall, gated 2)

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Section 3.6 (the spec's health; the heroic body is WP-H's template, the bindings' set by script). The
        // bindings are retuned to bot throughput (R1 B, was 12,000 / 20,000): about 700 add DPS frees the victim in
        // 5.7 s / 6.9 s of the 8 s bind (heroic margin about 16%).
        inline constexpr NH<std::uint32_t> kBossHealth{ 175000, 250000 };
        inline constexpr NH<std::uint32_t> kBindingsHealth{ 4000, 4800 };

        // ZT1 Sacrifice
        std::uint32_t constexpr kSacrificeFirstMs = 10000;
        inline constexpr NH<std::uint32_t> kSacrificeEveryMs{ 25000, 12500 };   // ruling 16: twice as fast
        std::uint32_t constexpr kSacrificeCastMs = 2000;
        std::uint32_t constexpr kBoundMs = 8000;                // the knife falls 8 s after the bind
        float constexpr kLeechPct = 5.f;                        // a second, the victim's row; he heals the same
        std::uint32_t constexpr kLeechTickMs = 1000;
        float constexpr kKnifePct = 40.f;                       // normal; heroic the knife kills
        std::uint32_t constexpr kKnifeBark = 3;                 // a completed Sacrifice
        float constexpr kAltarStandYd = 3.5f;                   // he lands this far off the stone, on his side
        float constexpr kNoLeapYd = 2.f;                        // already this close to that spot: no leap
        float constexpr kLeapSpeedXY = 20.f;
        float constexpr kLeapMinSpeedZ = 6.f;
        std::uint32_t constexpr kLeapTimeoutMs = 2500;          // RB-4: a blocked leap casts where he stands
        float constexpr kLandedYd = 1.5f;
        std::uint32_t constexpr kCastRetryMs = 1000;            // rule 15: a refused bar tries again in 1 s ...
        std::uint32_t constexpr kCastGiveUpMs = 3000;           // ... and the round is stopped after 3 s
        std::uint32_t constexpr kRetryMs = 1000;                // a beat with no target tries again in 1 s

        // ZT2 Blood on the Stone
        float constexpr kPoolFromYd = 4.f;
        float constexpr kPoolGrowYdPerSec = 0.75f;              // while the victim is bound (10 yd at the knife)
        std::uint32_t constexpr kPoolGrowStepMs = 1000;
        std::uint32_t constexpr kPoolStepWarnMs = 1000;         // each grown ring's warning (the old one keeps ticking)
        inline constexpr NH<float> kPoolPct{ 5.f, 25.f };       // a second, every player inside (the tank included)
        std::uint32_t constexpr kPoolTickMs = 1000;
        float constexpr kPoolMinFromAltarYd = 8.f;              // the stone stays reachable (a starting value)
        float constexpr kPoolEdgeClearYd = 4.f;                 // a whole 4 yd disc on floor: 4 yd inside the ledge
        float constexpr kPoolPropClearYd = 4.f;                 // off the prop at (-27.7, -467.5)
        // Rule 48: the heroic pool has no design cap; a radius past this means nothing in a 54 yd room (logged).
        float constexpr kPoolRadiusCeilingYd = 30.f;
        float constexpr kFedHealPct = 1.f;                      // of his max health a second while he stands in blood
        std::uint32_t constexpr kFedTickMs = 1000;

        // ZT3 Ironbark's Roots
        inline constexpr NH<std::uint32_t> kRootsFirstMs{ 22000, 16000 };
        std::uint32_t constexpr kRootsEveryMs = 25000;
        std::uint32_t constexpr kRootsWarnMs = 2000;
        std::uint32_t constexpr kRootsTargets = 2;
        float constexpr kLaneWidthYd = 3.f;
        inline constexpr NH<float> kRootsPct{ 50.f, 60.f };
        std::uint32_t constexpr kRootsRootMs = 3000;            // ruling 15: over the 2 s limit
        float constexpr kLaneInsetYd = 0.5f;                    // the lane stops this short of the wall, ledge or prop
        // The stone itself (the bound victim's spot) is not part of a lane: an unruled switch (designer question 2).
        float constexpr kAltarSafeYd = 2.f;
        // A lane strips his bark when his center is this close to its side (his body is about 1.5 yd round).
        float constexpr kStripReachYd = 1.f;
        // Rule 42 (RB-66): Roots due while he leaps or casts the Sacrifice wait for the bar to end, then this long.
        std::uint32_t constexpr kRootsRestartAfterSacrificeMs = 1000;

        // ZT4 Stolen Bark
        std::uint32_t constexpr kBarkEveryMs = 8000;
        float constexpr kBarkPctPerStack = 5.f;
        inline constexpr NH<std::uint32_t> kBarkCap{ 10, 0 };   // 0: no design cap (heroic)
        // Rule 48: 19 stacks is 95% less damage taken; a 20th would make him immune (rule: no immunity). Logged.
        std::uint32_t constexpr kBarkTechnicalCeiling = 19;

        // ZT5 heroic Bloodroot wall
        float constexpr kWallPct = 30.f;                        // a second, Nature
        std::uint32_t constexpr kWallTickMs = 1000;
        std::uint32_t constexpr kWallHotAfterLaneMs = 1000;     // a player rooted in the lane takes 3 s of the wall

        // ZT6 Intense Pain
        std::uint32_t constexpr kPainTargets = 2;
        float constexpr kPainPctPerTick = 8.f;
        std::uint32_t constexpr kPainTickMs = 3000;
        std::uint32_t constexpr kPainDurationMs = 15000;
        float constexpr kPainHeroicGrowth = 1.5f;               // each heroic tick 50% larger than the last
        inline constexpr NH<std::uint32_t> kPainEverySacrifices{ 1, 2 };

        std::uint32_t constexpr kReassertMs = 1000;            // rule 25: the bark's stacks every second

        static_assert(kSacrificeCastMs >= DireMaulRework::kWarningFloorMs, "ZT1 warning under the 1.5 s floor");
        static_assert(kRootsWarnMs >= DireMaulRework::kWarningFloorMs, "ZT3 warning under the 1.5 s floor");
        static_assert(kSacrificeCastMs >= DireMaulRework::kWarningFloorMs, "ZT2 pool warning under the 1.5 s floor");
        static_assert(kPainDurationMs / kPainTickMs == 5, "ZT6: five ticks (40% on normal over its run)");
        static_assert(kRootsRootMs == 3000, "ruling 15: the Roots root for 3 s");
        static_assert(kLeapTimeoutMs + kCastGiveUpMs + kSacrificeCastMs + kBoundMs < kSacrificeEveryMs.heroic + 6000,
            "a heroic Sacrifice round fits its period with the leap");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His room (NAVMESH East 1; handoff section 3.8, s7 #33 (a))
    // ----------------------------------------------------------------------------------------------------------------

    struct Spot
    {
        float x;
        float y;
        float z;
    };

    Spot constexpr kSpawn{ -34.983f, -448.0f, -37.8785f };     // creature 248429
    // The stock Sacrifice target (spell_target_position 22651), its top 1.87 yd above the vmap floor: the victim lands
    // on the stone (s7 #33 (a): z -36.0) and the bindings stand on the floor under him.
    Spot constexpr kAltar{ -25.98f, -448.24f, -36.0f };
    float constexpr kFloorZ = -37.88f;                          // the vmap / DB floor (rule 51), not the mesh's
    float constexpr kRoomZMin = -40.5f;                         // the floor -37.96 to the altar top -36.0, with slack
    float constexpr kRoomZMax = -33.5f;
    float constexpr kLedgeY = -420.2f;                          // the open west ledge (a 16 to 24 yd drop)

    // The room: an elongated octagon, core x -42..11 by y -474.2..-420.2 (the west side the open ledge), with the
    // alcove ends at x 22.8 and x -54.2 (curb, then a 20.6 yd drop) narrowed by the diagonal walls.
    inline std::array<Vec2, 8> constexpr kRoom{ {
        { -42.0f, -474.2f }, { 11.0f, -474.2f }, { 22.8f, -464.0f }, { 22.8f, -436.0f },
        { 9.0f, -420.2f }, { -42.0f, -420.2f }, { -54.2f, -436.0f }, { -54.2f, -464.0f },
    } };
    // The bots' bounds: the room pulled 2.3 yd off the ledge and 1.5 yd off both alcove ends (every drop).
    inline std::array<Vec2, 8> constexpr kBotRoom{ {
        { -42.0f, -474.2f }, { 11.0f, -474.2f }, { 21.3f, -464.0f }, { 21.3f, -436.0f },
        { 7.6f, -422.5f }, { -42.0f, -422.5f }, { -52.7f, -436.0f }, { -52.7f, -464.0f },
    } };
    // The solid 3 yd prop in the east of the room (NAVMESH: a mesh hole of 52 sq yd, part of the WMO).
    Box2 constexpr kProp{ -33.25f, -21.75f, -470.75f, -463.75f };
    // The bots keep this circle round the prop (a keep-out of the bounds).
    float constexpr kPropKeepOutYd = 6.5f;

    inline Arena ZevrimArena()
    {
        return Arena(ArenaRegion::Polygon(std::vector<Vec2>(kRoom.begin(), kRoom.end()), kRoomZMin, kRoomZMax));
    }

    inline Arena ZevrimBotArena()
    {
        return Arena(ArenaRegion::Polygon(std::vector<Vec2>(kBotRoom.begin(), kBotRoom.end()), kRoomZMin,
            kRoomZMax));
    }

    inline Vec2 PlaneOf(Spot s)
    {
        return { s.x, s.y };
    }

    inline bool InRoom(Vec2 p)
    {
        return DungeonKit::PointInPolygon(kRoom, p);
    }

    inline bool InRoomBand(Vec2 p, float z)
    {
        return z >= kRoomZMin && z <= kRoomZMax && InRoom(p);
    }

    // The nearest distance from `p` to the room's outline.
    inline float DistanceToRoomEdge(Vec2 p)
    {
        float best = 1e9f;
        for (std::size_t i = 0, j = kRoom.size() - 1; i < kRoom.size(); j = i++)
            best = std::min(best, DungeonKit::SegmentDistance(kRoom[j], kRoom[i], p));
        return best;
    }

    // The nearest distance from `p` to the prop's box (0 inside it).
    inline float DistanceToProp(Vec2 p)
    {
        Vec2 const c = kProp.Clamp(p);
        return DungeonKit::Distance(c, p);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT1: where he lands beside the stone
    // ----------------------------------------------------------------------------------------------------------------

    // kAltarStandYd off the stone toward where he stands now (his side of it); straight south (toward his spawn) when
    // he stands on it, or when that spot is off the floor.
    inline Vec2 AltarStandSpot(Vec2 boss)
    {
        Vec2 const altar = PlaneOf(kAltar);
        Vec2 const fallback = DungeonKit::Advance(altar, DungeonKit::BearingTo(altar, PlaneOf(kSpawn)),
            Tune::kAltarStandYd);
        if (DungeonKit::Distance(altar, boss) < 0.5f)
            return fallback;
        Vec2 const spot = DungeonKit::Advance(altar, DungeonKit::BearingTo(altar, boss), Tune::kAltarStandYd);
        if (!InRoom(spot) || DistanceToProp(spot) < 1.f || DistanceToRoomEdge(spot) < 1.f)
            return fallback;
        return spot;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT2: the pool's spot and size
    // ----------------------------------------------------------------------------------------------------------------

    // A pool center: on floor with a whole 4 yd disc (at least 4 yd inside every edge, the west ledge included), at
    // least 8 yd from the stone, and 4 yd off the prop.
    inline bool PoolSpotValid(Vec2 p)
    {
        return InRoom(p) && DistanceToRoomEdge(p) >= Tune::kPoolEdgeClearYd
            && DungeonKit::Distance(p, PlaneOf(kAltar)) >= Tune::kPoolMinFromAltarYd
            && DistanceToProp(p) >= Tune::kPoolPropClearYd;
    }

    // Spots the host test proves valid: the pick's last resort when the draws all miss.
    inline std::array<Vec2, 6> constexpr kPoolFallbacks{ {
        { 0.f, -445.f }, { 10.f, -450.f }, { -10.f, -432.f }, { -10.f, -462.f }, { -45.f, -450.f }, { -36.f, -433.f },
    } };
    std::uint32_t constexpr kPoolDraws = 64;

    // A random valid spot: uniform draws over the room's box (`rand01()` in [0, 1)), the first valid one; after
    // kPoolDraws misses, one of the fallbacks (picked by one more draw).
    template <class Rand01>
    Vec2 PickPoolSpot(Rand01&& rand01)
    {
        float constexpr minX = -54.2f;
        float constexpr maxX = 22.8f;
        float constexpr minY = -474.2f;
        float constexpr maxY = -420.2f;
        for (std::uint32_t i = 0; i < kPoolDraws; ++i)
        {
            Vec2 const p{ minX + (maxX - minX) * float(rand01()), minY + (maxY - minY) * float(rand01()) };
            if (PoolSpotValid(p))
                return p;
        }
        std::size_t const n = kPoolFallbacks.size();
        std::size_t const i = std::min(n - 1, std::size_t(float(rand01()) * float(n)));
        return kPoolFallbacks[i];
    }

    struct PoolSize
    {
        float radius = Tune::kPoolFromYd;
        bool ceilingHit = false;    // rule 48: log it
    };

    // The pool's radius after its victim has been bound `boundMs`: 4 yd plus 0.75 yd for every whole second.
    constexpr PoolSize PoolRadiusAfter(std::uint32_t boundMs)
    {
        float const r = Tune::kPoolFromYd + Tune::kPoolGrowYdPerSec * float(boundMs / Tune::kPoolGrowStepMs);
        if (r >= Tune::kPoolRadiusCeilingYd)
            return { Tune::kPoolRadiusCeilingYd, true };
        return { r, false };
    }

    struct PoolShape
    {
        Vec2 center;
        float radius = 0.f;
    };

    inline bool InAnyPool(Vec2 p, std::span<PoolShape const> pools)
    {
        for (PoolShape const& pool : pools)
            if (DungeonKit::Distance(pool.center, p) <= pool.radius)
                return true;
        return false;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT3 / ZT5: the lanes
    // ----------------------------------------------------------------------------------------------------------------

    struct Lane
    {
        Vec2 from;
        Vec2 end;
        float facing = 0.f;
        float length = 0.f;
    };

    // From the stone through `target` to the wall, the ledge or the prop, whichever comes first (kLaneInsetYd short of
    // it). A target on the stone takes `fallbackFacing`.
    inline Lane LaneThrough(Vec2 target, float fallbackFacing)
    {
        Vec2 const altar = PlaneOf(kAltar);
        Lane lane;
        lane.from = altar;
        lane.facing = DungeonKit::Distance(altar, target) > 0.5f ? DungeonKit::BearingTo(altar, target)
                                                                 : fallbackFacing;
        float length = DungeonKit::RayToPolygonEdge(kRoom, altar, lane.facing).value_or(0.f);
        std::array<Vec2, 4> const prop{ {
            { kProp.minX, kProp.minY }, { kProp.maxX, kProp.minY }, { kProp.maxX, kProp.maxY },
            { kProp.minX, kProp.maxY },
        } };
        if (std::optional<float> const hit = DungeonKit::RayToPolygonEdge(prop, altar, lane.facing))
            length = std::min(length, *hit);
        lane.length = std::max(0.f, length - Tune::kLaneInsetYd);
        lane.end = DungeonKit::Advance(altar, lane.facing, lane.length);
        return lane;
    }

    // `p` within `reach` of the lane's side, past the stone's spared end.
    inline bool OnLane(Lane const& lane, Vec2 p, float reach)
    {
        float along = 0.f;
        float const d = DungeonKit::SegmentDistance(lane.from, lane.end, p, &along);
        return d <= Tune::kLaneWidthYd * 0.5f + reach && along >= Tune::kAltarSafeYd;
    }

    inline bool OnAnyLane(std::span<Lane const> lanes, Vec2 p, float reach)
    {
        for (Lane const& lane : lanes)
            if (OnLane(lane, p, reach))
                return true;
        return false;
    }

    enum class StripVerdict : std::uint8_t
    {
        Stripped,
        NoLane,         // no lane of this cast passed through him
        InBlood,        // ZT2: he stood in a pool
        InWall,         // ZT5: he stood in an older Bloodroot wall
        NoBark,         // nothing to strip
    };

    inline char const* StripVerdictName(StripVerdict v)
    {
        switch (v)
        {
            case StripVerdict::Stripped:
                return "stripped";
            case StripVerdict::NoLane:
                return "no-lane";
            case StripVerdict::InBlood:
                return "in-blood";
            case StripVerdict::InWall:
                return "in-wall";
            case StripVerdict::NoBark:
                return "no-bark";
        }
        return "?";
    }

    // ZT3's reward: a lane of this cast through him strips all his bark, unless he stands in blood (ZT2) or in a wall
    // an earlier cast left (ZT5; this cast's own walls are not hot yet).
    inline StripVerdict StripCheck(Vec2 boss, std::uint32_t bark, std::span<Lane const> lanes,
        std::span<PoolShape const> pools, std::span<Lane const> olderWalls)
    {
        if (!OnAnyLane(lanes, boss, Tune::kStripReachYd))
            return StripVerdict::NoLane;
        if (InAnyPool(boss, pools))
            return StripVerdict::InBlood;
        if (OnAnyLane(olderWalls, boss, 0.f))
            return StripVerdict::InWall;
        if (!bark)
            return StripVerdict::NoBark;
        return StripVerdict::Stripped;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT4: Stolen Bark
    // ----------------------------------------------------------------------------------------------------------------

    struct BarkStep
    {
        std::uint32_t stacks = 0;
        bool ceilingHit = false;    // rule 48: log it (heroic only)
    };

    // `add` stacks on top of `stacks`: capped at 10 on normal; on heroic no design cap, held at the technical ceiling
    // (ceilingHit: the heroic count reached it; the script logs that once a pull).
    constexpr BarkStep BarkAfter(std::uint32_t stacks, std::uint32_t add, bool heroic)
    {
        std::uint32_t const cap = Tune::kBarkCap(heroic);
        std::uint32_t const limit = cap ? cap : Tune::kBarkTechnicalCeiling;
        std::uint32_t const want = stacks + add;
        if (want >= limit)
            return { limit, !cap };
        return { want, false };
    }

    constexpr float BarkDamageTakenPct(std::uint32_t stacks)
    {
        return Tune::kBarkPctPerStack * float(stacks);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT6: Intense Pain
    // ----------------------------------------------------------------------------------------------------------------

    // Normal: with every Sacrifice; heroic: every other one (the first, third ...). `index` counts from 0.
    constexpr bool PainDue(bool heroic, std::uint32_t sacrificeIndex)
    {
        return sacrificeIndex % Tune::kPainEverySacrifices(heroic) == 0;
    }

    // A tick's percent: 8% on normal; on heroic 8% x 1.5^n for the n-th tick (from 0) until dispelled.
    inline float PainTickPct(bool heroic, std::uint32_t tickIndex)
    {
        if (!heroic)
            return Tune::kPainPctPerTick;
        return Tune::kPainPctPerTick * float(std::pow(double(Tune::kPainHeroicGrowth), double(tickIndex)));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Beats (rule 11, RB-17): the next due time never starves another beat
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint32_t periodMs, std::uint64_t nowMs)
    {
        return std::max<std::uint64_t>(dueMs + periodMs, nowMs + periodMs / 2);
    }

    // Rule 42: Roots held through a Sacrifice's leap and bar come no sooner than kRootsRestartAfterSacrificeMs after.
    constexpr std::uint64_t RootsDueAfterSacrifice(std::uint64_t dueMs, std::uint64_t barEndMs)
    {
        return std::max<std::uint64_t>(dueMs, barEndMs + Tune::kRootsRestartAfterSacrificeMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // ZT1: the Sacrifice's phase machine (the engine half is boss_zevrim_thornhoof_rework.cpp)
    //
    //   Idle -> Leap (he jumps beside the stone; RB-4: a 2.5 s timeout casts where he stands) -> Cast (the 2 s bar; a
    //   refused bar retries each second and gives up after 3 s: Idle) -> Bound (the victim on the stone, the bindings
    //   alive; he melees the tank) -> Idle, by the bindings' death (Freed), the victim's death (VictimDied) or the
    //   knife at 8 s (Knife). A cast end with nobody to pull goes straight to Idle (NoVictim). Stop from any phase.
    // ----------------------------------------------------------------------------------------------------------------
    enum class SacPhase : std::uint8_t
    {
        Idle,
        Leap,
        Cast,
        Bound,
    };

    inline char const* SacPhaseName(SacPhase p)
    {
        switch (p)
        {
            case SacPhase::Idle:
                return "idle";
            case SacPhase::Leap:
                return "leap";
            case SacPhase::Cast:
                return "cast";
            case SacPhase::Bound:
                return "bound";
        }
        return "?";
    }

    enum class SacTick : std::uint8_t
    {
        None,
        LeapTimedOut,   // Leap -> cast where he stands
        RetryCast,      // Cast, the bar not up yet: try again now
        CastGaveUp,     // Cast -> Idle
        CastDone,       // Cast: the bar is over, pull the victim (Bind or NoVictim)
        LeechTick,      // Bound: a second of leech and growth
        Knife,          // Bound -> Idle: 8 s
    };

    class SacrificeFlow
    {
    public:
        SacPhase Phase() const { return _phase; }
        bool Running() const { return _phase != SacPhase::Idle; }
        // He leaps or casts: no melee, no other beat.
        bool Busy() const { return _phase == SacPhase::Leap || _phase == SacPhase::Cast; }
        std::uint64_t PhaseStartMs() const { return _phaseStartMs; }
        std::uint64_t BarStartMs() const { return _barStartMs; }
        std::uint64_t BarEndMs() const { return _barStartMs + Tune::kSacrificeCastMs; }
        std::uint64_t BoundStartMs() const { return _boundStartMs; }
        std::uint32_t BoundForMs(std::uint64_t now) const
        {
            return _phase == SacPhase::Bound ? std::uint32_t(std::min<std::uint64_t>(now - _boundStartMs,
                0xFFFFFFFFu)) : 0;
        }
        bool BarUp() const { return _barUp; }

        // False: already running.
        bool Start(std::uint64_t now, bool leap)
        {
            if (Running())
                return false;
            Enter(leap ? SacPhase::Leap : SacPhase::Cast, now);
            _barUp = false;
            _nextTryMs = now;
            return true;
        }

        // Leap -> Cast once he stands beside the stone.
        bool Landed(std::uint64_t now)
        {
            if (_phase != SacPhase::Leap)
                return false;
            Enter(SacPhase::Cast, now);
            _nextTryMs = now;
            return true;
        }

        // Cast: the bar took (the pool and Intense Pain go with it).
        bool BarTook(std::uint64_t now)
        {
            if (_phase != SacPhase::Cast || _barUp)
                return false;
            _barUp = true;
            _barStartMs = now;
            return true;
        }

        // Cast: the bar was refused; the next try in kCastRetryMs.
        void BarRefused(std::uint64_t now)
        {
            if (_phase == SacPhase::Cast && !_barUp)
                _nextTryMs = now + Tune::kCastRetryMs;
        }

        // CastDone -> the victim is on the stone and bound.
        bool Bind(std::uint64_t now)
        {
            if (_phase != SacPhase::Cast || !_barUp)
                return false;
            Enter(SacPhase::Bound, now);
            _boundStartMs = now;
            _nextLeechMs = now + Tune::kLeechTickMs;
            return true;
        }

        SacTick Update(std::uint64_t now)
        {
            switch (_phase)
            {
                case SacPhase::Leap:
                    if (now >= _phaseStartMs + Tune::kLeapTimeoutMs)
                    {
                        Enter(SacPhase::Cast, now);
                        _nextTryMs = now;
                        return SacTick::LeapTimedOut;
                    }
                    return SacTick::None;
                case SacPhase::Cast:
                    if (_barUp)
                        return now >= BarEndMs() ? SacTick::CastDone : SacTick::None;
                    if (now >= _phaseStartMs + Tune::kCastGiveUpMs)
                    {
                        Enter(SacPhase::Idle, now);
                        return SacTick::CastGaveUp;
                    }
                    return now >= _nextTryMs ? SacTick::RetryCast : SacTick::None;
                case SacPhase::Bound:
                    if (now >= _boundStartMs + Tune::kBoundMs)
                    {
                        Enter(SacPhase::Idle, now);
                        return SacTick::Knife;
                    }
                    if (now >= _nextLeechMs)
                    {
                        _nextLeechMs += Tune::kLeechTickMs;
                        return SacTick::LeechTick;
                    }
                    return SacTick::None;
                default:
                    return SacTick::None;
            }
        }

        void Stop(std::uint64_t now)
        {
            Enter(SacPhase::Idle, now);
            _barUp = false;
        }

    private:
        void Enter(SacPhase p, std::uint64_t now)
        {
            _phase = p;
            _phaseStartMs = now;
        }

        SacPhase _phase = SacPhase::Idle;
        std::uint64_t _phaseStartMs = 0;
        std::uint64_t _barStartMs = 0;
        std::uint64_t _boundStartMs = 0;
        std::uint64_t _nextLeechMs = 0;
        std::uint64_t _nextTryMs = 0;
        bool _barUp = false;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers: how long the bindings live under a group's damage
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float SecondsToKill(std::uint32_t health, float dps)
    {
        return dps > 0.f ? float(health) / dps : 1e9f;
    }
}

#endif

/*
 * mod-dungeon-bosses, Maraudon D7: Landslide (12203), pure half (no engine headers;
 * tests/mara_landslide_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D7 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Landslide), handoff section 3.5 D7 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsLandslide (222690-222759), declared in apps/dbc-tools
 *             source/npcs/maraudon/landslide.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsLandslide (1320-1339): the same
 *             numbers G1 registers for the same mechanics (G1-TAGS-READY.txt, BM MechanicDrill.h kMaraTagLs*)
 *   Tune      every percent and cadence (rule 24)
 *   Frame     the lane frame (section 10 #19 A, cut from the user's `.gps` corners, GM-TASKS part b) and each lane's
 *             and row's boulder path (the navmesh floor inside the lane, stopped at the bay or the rock)
 *   Rules     the slide's axes, the open-lane patterns, the debris closes and their split, the cells left, Knock
 *             Away's slides, the Shardlings per boulder and their cap, Compacted, the Trample choice, the beat
 *
 *   Creatures kCreaturesLandslide 302076-302083: the Shardling, the boulder, the dust stalker (302079-302083 spare)
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_LANDSLIDE_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_LANDSLIDE_LOGIC_H

#include "MaraudonRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace Landslide
{
    using MaraudonRework::NH;

    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsLandslide;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsLandslide;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesLandslide;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_LANDSLIDE;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_LANDSLIDE;
    inline constexpr char kKey[] = "landslide";             // the log key and `.dbtest mara landslide`

    enum LandslideSpells : std::uint32_t
    {
        SPELL_AVALANCHE_BAR = kSpellSlice.first + 0,    // the 3 s bar facing the north wall (SV 94177)
        SPELL_BOULDER_HIT   = kSpellSlice.first + 1,    // a lane's hit (resolve copy, Physical): 40% / 80%
        SPELL_KNOCKDOWN     = kSpellSlice.first + 2,    // the lane's rider: a 2 s stun (it stands in for Weakened)
        SPELL_TREMOR        = kSpellSlice.first + 3,    // the first break of a slide: 6% / 12% to everyone
        SPELL_ROLL_BACK_IN  = kSpellSlice.first + 4,    // a Shardling riding the slide: 3 s, SV 12187
        SPELL_COMPACTED     = kSpellSlice.first + 5,    // H a Shardling that rode: x2 health and damage a stack
        SPELL_TRAMPLE_BAR   = kSpellSlice.first + 6,    // the 2 s bar, head lowered
        SPELL_TRAMPLE_HIT   = kSpellSlice.first + 7,    // the line's and the circle's hit (resolve copy, Physical)
        SPELL_TRAMPLE_LOOK  = kSpellSlice.first + 8,    // the charge trail (SV 867)
        SPELL_KNOCK_AWAY    = kSpellSlice.first + 9,    // a copy of Knock Away 10101: 15% / 30% and a 25 yd throw
        SPELL_STRIKE        = kSpellSlice.first + 10,   // a Shardling's swing (rule 84, after Strike 13584)
        SPELL_BOULDER_BODY  = kSpellSlice.first + 11,   // the boulder's body: a State on the stalker (SV 94179)
        SPELL_LANE_DUST     = kSpellSlice.first + 12,   // the dust along a rolling lane through the cast (SV 94178)
        SPELL_ROCK_THROW    = kSpellSlice.first + 13,   // the rock he tears loose, a missile to each lane head
        SPELL_BREAK         = kSpellSlice.first + 14,   // a boulder breaking (SV 12200)
    };
    inline constexpr std::uint32_t kSpellsUsed = 15;
    static_assert(SPELL_BREAK <= kSpellSlice.last, "Landslide's spells overflow kSpellsLandslide");
    static_assert(SPELL_BREAK == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");

    enum LandslideCreatures : std::uint32_t
    {
        NPC_THERADRIM_SHARDLING = kCreatureSlice.first + 0,     // 302076 the Debris (CDI 12310): 1,000 / 3,000
        NPC_AVALANCHE_BOULDER   = kCreatureSlice.first + 1,     // 302077 a rolling boulder (a stalker, State 94179)
        NPC_LANE_DUST           = kCreatureSlice.first + 2,     // 302078 the dust stalker along a rolling lane
    };
    static_assert(NPC_LANE_DUST <= kCreatureSlice.last, "Landslide's creatures overflow kCreaturesLandslide");

    // The registry and drill tags: G1's numbers (G1-TAGS-READY.txt, D7 row 7).
    enum LandslideTags : std::uint32_t
    {
        TAG_LANE            = kTagBlock.first + 0,      // 1320 Avalanche, the north-south lanes (gated)
        TAG_CROSS           = kTagBlock.first + 1,      // 1321 H From Every Wall, the west-east rows (gated)
        TAG_SHARD           = kTagBlock.first + 2,      // 1322 a Shardling still standing (group, drill only)
        TAG_TRAMPLE         = kTagBlock.first + 3,      // 1323 Trample's line (gated)
        TAG_TRAMPLE_IN      = kTagBlock.first + 4,      // 1324 Trample in place (gated)
        TAG_TREMOR          = kTagBlock.first + 5,      // 1325 Tremor and Knock Away (live-only)
    };
    static_assert(TAG_TREMOR <= kTagBlock.last, "Landslide's tags overflow kDrillTagsLandslide");

    // ----------------------------------------------------------------------------------------------------------------
    // The lane frame (designer question 1; section 10 #19 A). The user's `.gps` corners (GM-TASKS part b): NW (362.28,
    // -177.37), NE (363.04, -207.56), SW (306.55, -173.14), SE (310.85, -220.08), z -59.90; the west wall at his row
    // y -172.50 (x 354.86). The navmesh agrees with every reading within 1-4 yd and has floor outside that box (a
    // west strip to y -163.8, the east pocket to y -233.8, the north bulge to x 371): the frame covers it all, so no
    // floor is a permanent shelter. North x 371, south x 300, west y -164, east y -234: five lanes of 14.0 yd north to
    // south (his spawn y -185.46 in lane 2, index 1) and, heroic, five rows of 14.2 yd west to east (his spawn x 356.68
    // in row 2, index 1). The registry frame: origin the north-west corner, angle pi (frame X runs south), so frame Y
    // runs east and index 0 is the west lane and the north row.
    // ----------------------------------------------------------------------------------------------------------------
    namespace Frame
    {
        inline constexpr float kNorthX = 371.f;
        inline constexpr float kSouthX = 300.f;
        inline constexpr float kWestY = -164.f;
        inline constexpr float kEastY = -234.f;
        inline constexpr float kFloorZ = -59.9f;            // the `.gps` floor (level within 1.5 yd)
        inline constexpr float kLengthNs = kNorthX - kSouthX;   // 71: the frame's X size (a lane's length)
        inline constexpr float kWidthWe = kWestY - kEastY;      // 70: the frame's Y size (a row's length)
        inline constexpr std::uint32_t kLanes = 5;
        inline constexpr float kLaneWidthYd = kWidthWe / float(kLanes);     // 14.0
        inline constexpr float kRowWidthYd = kLengthNs / float(kLanes);     // 14.2
        inline constexpr float kAngle = 3.14159265358979f;  // frame X = world -x (south)
    }

    enum class Axis : std::uint8_t
    {
        Ns,     // the lanes: boulders roll north to south, tiled west to east
        We,     // H the rows: boulders roll west to east, tiled north to south
    };

    // The lane (Ns) or row (We) index of a world point, or -1 off the frame.
    inline int IndexOf(Axis axis, float x, float y)
    {
        if (x > Frame::kNorthX || x < Frame::kSouthX || y > Frame::kWestY || y < Frame::kEastY)
            return -1;
        float const along = axis == Axis::Ns ? (Frame::kWestY - y) / Frame::kLaneWidthYd
            : (Frame::kNorthX - x) / Frame::kRowWidthYd;
        return std::min(int(Frame::kLanes) - 1, int(std::floor(along)));
    }

    // A boulder's path: its head (point 0) and each point it rolls to; `bound` marks a leg it jumps (over a rock).
    struct PathPoint
    {
        float x = 0.f;
        float y = 0.f;
        bool bound = false;
    };

    using Path = std::vector<PathPoint>;

    // The navmesh floor inside each lane, simplified (RDP 1 yd), from the north wall to where the lane's floor ends:
    // lane 2 at the bay, lane 3 at the rock (no floor behind it), the rest at the south wall. Lane 1's tail is the
    // `.gps` SW corner (the mesh erodes there).
    inline Path const& LanePath(std::uint32_t lane)
    {
        static std::array<Path, Frame::kLanes> const paths =
        { {
            { { 363.0f, -176.8f }, { 350.0f, -173.2f }, { 342.0f, -175.0f }, { 335.0f, -174.5f }, { 329.0f, -171.0f },
              { 321.0f, -171.0f }, { 314.0f, -173.8f }, { 307.0f, -173.5f } },
            { { 370.0f, -190.0f }, { 364.0f, -187.0f }, { 363.0f, -185.0f }, { 328.0f, -185.0f }, { 326.0f, -181.0f },
              { 320.0f, -178.8f } },
            { { 370.0f, -199.2f }, { 369.0f, -197.8f }, { 367.0f, -199.0f }, { 327.0f, -199.0f }, { 323.0f, -205.0f } },
            { { 366.0f, -207.0f }, { 341.0f, -213.0f }, { 318.0f, -214.0f }, { 307.0f, -213.0f }, { 301.0f, -207.5f } },
            { { 341.0f, -221.8f }, { 334.0f, -226.5f }, { 323.0f, -227.0f }, { 316.0f, -225.2f }, { 308.0f, -220.8f } },
        } };
        return paths[std::min<std::uint32_t>(lane, Frame::kLanes - 1)];
    }

    // H the rows, west to east; rows 4 and 5 bound over the rock (row 4's meander straightened to keep the chain).
    inline Path const& RowPath(std::uint32_t row)
    {
        static std::array<Path, Frame::kLanes> const paths =
        { {
            { { 359.5f, -175.0f }, { 361.0f, -183.0f }, { 364.0f, -189.0f }, { 364.0f, -200.0f }, { 362.5f, -206.0f },
              { 357.8f, -213.0f } },
            { { 349.8f, -170.0f }, { 348.8f, -172.0f }, { 350.6f, -215.0f }, { 344.6f, -216.0f }, { 343.6f, -218.0f } },
            { { 329.4f, -165.0f }, { 331.6f, -171.0f }, { 335.6f, -173.0f }, { 335.6f, -221.0f }, { 331.4f, -233.0f } },
            { { 324.4f, -164.0f }, { 321.4f, -171.0f }, { 321.4f, -179.0f }, { 321.4f, -206.5f, true },
              { 321.4f, -229.0f }, { 326.1f, -234.0f } },
            { { 308.0f, -173.5f }, { 303.4f, -204.0f, true }, { 305.2f, -208.0f }, { 307.7f, -209.0f },
              { 313.4f, -227.0f } },
        } };
        return paths[std::min<std::uint32_t>(row, Frame::kLanes - 1)];
    }

    inline Path const& PathOf(Axis axis, std::uint32_t index)
    {
        return axis == Axis::Ns ? LanePath(index) : RowPath(index);
    }

    inline float LegLength(PathPoint const& a, PathPoint const& b)
    {
        return std::hypot(b.x - a.x, b.y - a.y);
    }

    inline float PathLength(Path const& path)
    {
        float total = 0.f;
        for (std::size_t i = 1; i < path.size(); ++i)
            total += LegLength(path[i - 1], path[i]);
        return total;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kLandslide;

        // Avalanche: every 15 s (first at 8 s), a 3 s bar facing the north wall with the emote; 3 of 5 lanes roll
        // (open lanes 1+4, 2+4 or 2+5); a boulder per rolling lane at 15 yd/s, 40% (heroic 80%) and a 2 s knockdown.
        inline constexpr std::uint32_t kAvalancheFirstMs = 8000;
        inline constexpr std::uint32_t kAvalancheEveryMs = 15000;
        inline constexpr std::uint32_t kAvalancheCastMs = 3000;
        inline constexpr float kBoulderSpeed = 15.f;
        inline constexpr NH<float> kBoulderPct{ 40.f, 80.f };
        inline constexpr std::uint32_t kKnockdownMs = 2000;
        inline constexpr float kLaneZToleranceYd = 4.f;     // the floor is level within 1.5 yd
        // The registry's nominal sweep speed (expiry only: the tracked boulder sets the hits; the lane finishes when
        // the boulder breaks). Slower than the boulder so every run fits inside the lane's life.
        inline constexpr float kRegistrySpeed = 12.f;
        inline constexpr std::uint32_t kLegSlackMs = 1000;  // a leg that does not arrive: a teleport to its end
        inline constexpr float kBoundSpeedZ = 9.f;          // the bound's arc over the rock
        static_assert(kAvalancheCastMs >= kWarnFloorMs, "the Avalanche warning is under the floor");

        // Tremor: the first break of each slide, 6% (heroic 12%) to everyone.
        inline constexpr NH<float> kTremorPct{ 6.f, 12.f };

        // Debris: 2 Shardlings per boulder (normal), at most 12 alive; heroic six a slide split across the boulders
        // (no design cap: 30 alive is the technical ceiling, logged, rule 48).
        inline constexpr std::uint32_t kShardsPerBoulder = 2;
        inline constexpr std::uint32_t kShardsPerSlideHeroic = 6;
        inline constexpr std::uint32_t kShardCapNormal = 12;
        inline constexpr std::uint32_t kShardCeiling = 30;
        // Normal: 3 or more alive at a cast close one more lane (four at most). Heroic: every 2 alive close one, no
        // cap.
        inline constexpr std::uint32_t kDebrisAliveNormal = 3;
        inline constexpr std::uint32_t kDebrisPerLaneHeroic = 2;
        inline constexpr std::uint32_t kMaxClosedNormal = 4;
        inline constexpr std::uint32_t kRollBackMs = 3000;  // the ride: the Avalanche bar

        // The Shardling: 1,000 / 3,000; its swing every 2 s, 1.5% (heroic 3%) of the reference row.
        inline constexpr NH<std::uint32_t> kShardHealth{ 1000, 3000 };
        inline constexpr std::uint32_t kShardSwingMs = 2000;
        inline constexpr NH<float> kShardSwingPct{ 1.5f, 3.f };
        inline constexpr float kShardReachYd = 5.f;
        // H Compacted: x2 health and damage a ride, no design cap; 5 stacks (x32) is the technical ceiling (logged,
        // rule 48; RB-121), the scale +15% a stack up to it (the visual cap).
        inline constexpr std::uint32_t kCompactedCeiling = 5;
        inline constexpr std::int32_t kCompactedScalePct = 15;

        // Trample: 10 s after each Avalanche cast, the farthest player beyond 15 yd: an 8 yd line from him to them, a
        // 2 s bar with the emote, 35% (heroic 70%) and Weakened, then the charge; Shardlings on the line are crushed.
        // Nobody beyond 15 yd: a 10 yd circle round him, the same hit.
        inline constexpr std::uint32_t kTrampleAfterMs = 10000;
        inline constexpr std::uint32_t kTrampleCastMs = 2000;
        inline constexpr float kTrampleMinYd = 15.f;
        inline constexpr float kTrampleWidthYd = 8.f;
        inline constexpr float kTrampleInYd = 10.f;
        inline constexpr NH<float> kTramplePct{ 35.f, 70.f };
        inline constexpr float kTrampleSpeed = 24.f;
        inline constexpr float kTrampleRayYd = 100.f;       // past the frame's diagonal (99 yd)
        static_assert(kTrampleCastMs >= kWarnFloorMs, "the Trample warning is under the floor");

        // Knock Away: as the Avalanche bar starts, every second slide (heroic every slide): 15% (heroic 30%) and a
        // 25 yd throw (misc value 200, base points 120: 20 yd/s across, 12 up).
        inline constexpr NH<float> kKnockPct{ 15.f, 30.f };
        inline constexpr std::int32_t kKnockMiscValue = 200;
        inline constexpr std::int32_t kKnockBasePoints = 120;

        // The dust along each rolling lane through the cast: a stalker every 14 yd of its path; 40 standing is the
        // visual ceiling (rule 121, logged).
        inline constexpr float kDustSpacingYd = 14.f;
        inline constexpr std::uint32_t kDustCeiling = 40;

        // The kill order (section 3.5 boss data): Shardlings above him, the one nearest him first; cleaving them
        // down is legal.
        inline constexpr std::int8_t kOrderTop = 5;
        inline constexpr std::int8_t kOrderFloor = 1;
        inline constexpr std::uint32_t kOrderPeriodMs = 1000;
    }

    // The three open-lane patterns (0-based; the design's 1+4, 2+4, 2+5): an open lane is always the next one over.
    inline std::array<std::pair<std::uint32_t, std::uint32_t>, 3> const& OpenPatterns()
    {
        static std::array<std::pair<std::uint32_t, std::uint32_t>, 3> const patterns =
            { { { 0, 3 }, { 1, 3 }, { 1, 4 } } };
        return patterns;
    }

    // Every closed lane of a pattern has an open neighbour.
    inline bool NextOneOver(std::vector<std::uint32_t> const& open)
    {
        for (std::uint32_t i = 0; i < Frame::kLanes; ++i)
        {
            if (std::find(open.begin(), open.end(), i) != open.end())
                continue;
            bool const left = i > 0 && std::find(open.begin(), open.end(), i - 1) != open.end();
            bool const right = std::find(open.begin(), open.end(), i + 1) != open.end();
            if (!left && !right)
                return false;
        }
        return true;
    }

    // The axes slide `n` (1-based) rolls: normal north to south; heroic From Every Wall: slide 1 north to south,
    // slide 2 west to east, every slide from the third both.
    struct SlideAxes
    {
        bool ns = false;
        bool we = false;

        bool Double() const { return ns && we; }
    };

    inline SlideAxes AxesOf(std::uint32_t slide, bool heroic)
    {
        if (!heroic || slide <= 1)
            return { true, false };
        if (slide == 2)
            return { false, true };
        return { true, true };
    }

    // The lanes the debris closes: normal one when 3 or more are alive; heroic one per 2 alive (no cap).
    inline std::uint32_t DebrisCloses(std::uint32_t alive, bool heroic)
    {
        if (heroic)
            return alive / Tune::kDebrisPerLaneHeroic;
        return alive >= Tune::kDebrisAliveNormal ? 1 : 0;
    }

    // The closes per axis (north to south first, then west to east, alternating on a double slide), each held to the
    // open lanes the axis has; normal keeps one lane open (four rolling at most).
    inline std::pair<std::uint32_t, std::uint32_t> SplitCloses(std::uint32_t closes, SlideAxes axes,
        std::uint32_t openNs, std::uint32_t openWe, bool heroic)
    {
        std::uint32_t ns = 0;
        std::uint32_t we = 0;
        if (axes.Double())
        {
            ns = (closes + 1) / 2;
            we = closes / 2;
        }
        else if (axes.ns)
            ns = closes;
        else
            we = closes;
        std::uint32_t const keep = heroic ? 0 : Frame::kLanes - Tune::kMaxClosedNormal;
        ns = std::min(ns, openNs > keep ? openNs - keep : 0);
        we = std::min(we, openWe > keep ? openWe - keep : 0);
        return { ns, we };
    }

    // H the safe cells of a double slide with `alive` Shardlings at the cast (open north-south x open west-east):
    // 4 with none or one, 2 with two or three, 1 with four or five, none with six.
    inline std::uint32_t CellsLeft(std::uint32_t alive)
    {
        std::pair<std::uint32_t, std::uint32_t> const c = SplitCloses(DebrisCloses(alive, true), { true, true }, 2, 2,
            true);
        return (2 - c.first) * (2 - c.second);
    }

    // Knock Away: every second slide (2, 4, ...); heroic every slide.
    inline bool KnockThisSlide(std::uint32_t slide, bool heroic)
    {
        return heroic || (slide > 0 && slide % 2 == 0);
    }

    // The Shardlings boulder `index` of `boulders` breaks into: normal 2; heroic six a slide, round robin.
    inline std::uint32_t ShardsFor(std::uint32_t index, std::uint32_t boulders, bool heroic)
    {
        if (!heroic)
            return Tune::kShardsPerBoulder;
        if (!boulders)
            return 0;
        std::uint32_t const base = Tune::kShardsPerSlideHeroic / boulders;
        return base + (index < Tune::kShardsPerSlideHeroic % boulders ? 1 : 0);
    }

    // Held to the cap: normal 12 alive, heroic the 30 ceiling.
    inline std::uint32_t ShardsAllowed(std::uint32_t wanted, std::uint32_t alive, bool heroic)
    {
        std::uint32_t const cap = heroic ? Tune::kShardCeiling : Tune::kShardCapNormal;
        return alive >= cap ? 0 : std::min(wanted, cap - alive);
    }

    // H Compacted: x2 a ride, held at the ceiling.
    inline std::uint32_t CompactedStacks(std::uint32_t stacks)
    {
        return std::min(stacks, Tune::kCompactedCeiling);
    }

    inline std::uint32_t CompactedMultiplier(std::uint32_t stacks)
    {
        return 1u << CompactedStacks(stacks);
    }

    // A Shardling's swing in percent of the reference row.
    inline float SwingPct(bool heroic, std::uint32_t stacks)
    {
        return Tune::kShardSwingPct(heroic) * float(CompactedMultiplier(stacks));
    }

    // Trample: the line when the farthest player is beyond 15 yd, else in place.
    enum class TrampleKind : std::uint8_t
    {
        Line,
        InPlace,
    };

    inline TrampleKind TrampleFor(float farthestYd)
    {
        return farthestYd > Tune::kTrampleMinYd ? TrampleKind::Line : TrampleKind::InPlace;
    }

    // A boulder's run in ms along its path at 15 yd/s.
    inline std::uint32_t RunMs(Path const& path)
    {
        return std::uint32_t(std::ceil(PathLength(path) / Tune::kBoulderSpeed * 1000.f));
    }

    // The registry lane's life past its resolve at the nominal speed (BM ProjectileDuration: length + half width).
    inline std::uint32_t LaneLifeMs(Axis axis)
    {
        float const length = axis == Axis::Ns ? Frame::kLengthNs : Frame::kWidthWe;
        float const half = (axis == Axis::Ns ? Frame::kLaneWidthYd : Frame::kRowWidthYd) / 2.f;
        return std::uint32_t((length + half) / Tune::kRegistrySpeed * 1000.f);
    }

    // The dust spots along a path: its head, then one every kDustSpacingYd of the path.
    inline std::vector<PathPoint> DustSpots(Path const& path)
    {
        std::vector<PathPoint> out;
        if (path.empty())
            return out;
        out.push_back(path.front());
        float next = Tune::kDustSpacingYd;
        float walked = 0.f;
        for (std::size_t i = 1; i < path.size(); ++i)
        {
            PathPoint const& a = path[i - 1];
            PathPoint const& b = path[i];
            float const leg = LegLength(a, b);
            while (leg > 0.f && next <= walked + leg)
            {
                float const f = (next - walked) / leg;
                out.push_back({ a.x + (b.x - a.x) * f, a.y + (b.y - a.y) * f, false });
                next += Tune::kDustSpacingYd;
            }
            walked += leg;
        }
        return out;
    }

    // Rule 11 (RB-17): the next beat after one due at `due` fired at `now`: on the period, never sooner than half a
    // period after a late firing.
    inline std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint32_t period)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }
}

#endif

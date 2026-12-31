/*
 * mod-dungeon-bosses, Sunken Temple D1: Dreamscythe (5721), pure half (no engine headers;
 * tests/sunk_dreamscythe_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md "Dreamscythe" (S:435-597), handoff
 * section 3.5 D1 digest, 3.6, 3.8, 3.9, 3.11 and section 10; NAVMESH 5.1 (the hall), VISUALS-REPORT Dreamscythe.
 *
 *   Spells    the WP's ids, inside kSpellsDreamscythe (223600-223679), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/dreamscythe.py (lib/test_sunk_dreamscythe.py pins both sides)
 *   Tags      the WP's drill and registry tags, inside kDrillTagsDreamscythe (1410-1429), G1-TAGS-READY's numbers
 *   Tune      every percent and cadence (rule 24)
 *   Frames    the runway: two fixed frames (rule 158), the north door (the group came up stair B, the default) and the
 *             south door (it came round from the pair); only which one is read at the pull, from the first attacker.
 *             The north runway follows the hall's bend: two legs, his spot to kRunwayBend to the mist line
 *   Hall      the ring's east straight round his spot as one floor polygon (NAVMESH probe 2026-12-19, 4 yd slices):
 *             the throws land on it, the bots' bounds are it cut at the mist line
 *
 *   Creatures kCreaturesDreamscythe 302125-302129 (302125 the Dream Stalker; 302126-302129 spare)
 *
 * Frame as SunkenTempleRework.h: +x north, +y west. Along a frame: s is the distance from his spawn toward the door
 * along the runway's middle (the line is at s = lineS), lateral is positive to the left of the leg's bearing.
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DREAMSCYTHE_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_DREAMSCYTHE_LOGIC_H

#include "SunkenTempleRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace Dreamscythe
{
    using SunkenTempleRework::Vec2;

    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsDreamscythe;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsDreamscythe;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesDreamscythe;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_DREAMSCYTHE;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_DREAMSCYTHE;
    inline constexpr char kKey[] = "dreamscythe";           // the log key and `.dbtest sunk dreamscythe`

    // SPELL_<NAME> = kSpellSlice.first + n (dreamscythe.py declares the same ids).
    enum DreamscytheSpells : std::uint32_t
    {
        SPELL_ACID_BREATH       = kSpellSlice.first + 0,    // the 2 s bar (SV 2619, the stock breath's look)
        SPELL_ACID_BREATH_HIT   = kSpellSlice.first + 1,    // the lane's hit: resolve copy (Nature; tag 1411)
        SPELL_ACID_LANE_HIT     = kSpellSlice.first + 2,    // the lingering lane: resolve copy (Nature; 1412)
        SPELL_ACID_BATH_HIT     = kSpellSlice.first + 3,    // the bath: resolve copy (Nature; 1410)
        SPELL_TURN_BACK         = kSpellSlice.first + 4,    // the 3 s bar (SV 94210, V's Wing Buffet copy)
        SPELL_TURN_BACK_HIT     = kSpellSlice.first + 5,    // the shared hit: script hit (Nature, base point 0)
        SPELL_GALE              = kSpellSlice.first + 6,    // the 6 s channel (look; the gusts are the script's)
        SPELL_GALE_GUST_HIT     = kSpellSlice.first + 7,    // a gust: script hit (Nature; SV 9801 on the target)
        SPELL_DRIVEN_OUT_LOOK   = kSpellSlice.first + 8,    // on a cast-out player as it leaves (SV 263)
        SPELL_DRIVEN_OUT_HEAL   = kSpellSlice.first + 9,    // his 3% heal: script heal on himself (base point 0)
        SPELL_ACID_BATH_LOOK    = kSpellSlice.first + 10,   // the goo on a bath stalker (SV 90505, 12 yd)
        SPELL_MIST_LOOK         = kSpellSlice.first + 11,   // the mist line on a stalker (SV 90558, the 6 yd fog)
        SPELL_ACID_POOL_LOOK    = kSpellSlice.first + 12,   // heroic: the goo on a pool stalker (SV 94225, 3 yd)
        SPELL_ACID_POOL_HIT     = kSpellSlice.first + 13,   // heroic: the pools' ZoneSet: resolve copy (Nature; 1417)
        SPELL_PULL_BREATH       = kSpellSlice.first + 14,   // the pull: he breathes down the hall behind him (SV 2619)
        SPELL_NO_WAY_BACK       = kSpellSlice.first + 15,   // heroic: a stack a cycle (the visual cap of the ceiling)
    };
    inline constexpr std::uint32_t kSpellsUsed = 16;
    static_assert(SPELL_NO_WAY_BACK <= kSpellSlice.last, "Dreamscythe's spells overflow 223600-223679");
    static_assert(SPELL_NO_WAY_BACK - kSpellSlice.first + 1 == kSpellsUsed, "kSpellsUsed counts every spell");

    // The Dream Stalker: every look on the floor (the bath, the mist line, the heroic pools). Invisible, no target.
    inline constexpr std::uint32_t NPC_DREAM_STALKER = kCreatureSlice.first + 0;
    static_assert(NPC_DREAM_STALKER <= kCreatureSlice.last, "Dreamscythe's creatures overflow 302125-302129");

    // TAG_<NAME> = kTagBlock.first + n (G1-TAGS-READY: one tag per mechanic on both difficulties).
    enum DreamscytheTags : std::uint32_t
    {
        TAG_ACID_BATH       = kTagBlock.first + 0,  // 1410 the bath behind him and the lost floor (lasting)
        TAG_ACID_BREATH     = kTagBlock.first + 1,  // 1411 the 7 x 15 yd lane on the tank's half
        TAG_ACID_LANE       = kTagBlock.first + 2,  // 1412 the lane lingering (lasting)
        TAG_TURN_BACK       = kTagBlock.first + 3,  // 1413 the 5 yd Stack on the tank
        TAG_TURN_BACK_ALONE = kTagBlock.first + 4,  // 1414 a thrown member alone (the drill's judge; live: logged)
        TAG_GALE            = kTagBlock.first + 5,  // 1415 the 10 yd Stack on him through the gusts
        TAG_GALE_FAR        = kTagBlock.first + 6,  // 1416 a member past 10 yd at the end (the drill's; live: logged)
        TAG_ACID_POOL       = kTagBlock.first + 7,  // 1417 heroic: the pools (one ZoneSet, lasting)
        TAG_DRIVEN_OUT      = kTagBlock.first + 8,  // 1418 live-only: a cast out (logged)
        TAG_ADVANCE         = kTagBlock.first + 9,  // 1419 live-only: his advance, No Way Back (logged)
    };
    static_assert(TAG_ADVANCE <= kTagBlock.last, "Dreamscythe's tags overflow 1410-1429");

    // creature_text groups (0 and 1 are the stock lines, kept; 2-6 are D1's rev).
    enum DreamscytheTexts : std::uint8_t
    {
        TEXT_TURN_BACK_YELL = 0,    // stock: "Turn back! Do not wake the dreamer!" (moved from the aggro)
        TEXT_AGGRO = 1,             // stock: "You know not what you do! ..."
        TEXT_TURN_BACK_EMOTE = 2,
        TEXT_GALE = 3,
        TEXT_DRIVEN_OUT = 4,
        TEXT_LINE_LOST = 5,
        TEXT_DEATH = 6,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using SunkenTempleRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kDreamscythe;

        // The 30 s cycle (spec): Acid Breath at 3 and 10, Turn Back cast at 15 landing at 18, Gale 23 to 29.
        inline constexpr std::uint32_t kCycleMs = 30000;
        inline constexpr std::uint32_t kBreathFirstMs = 3000;
        inline constexpr std::uint32_t kBreathSecondMs = 10000;
        inline constexpr std::uint32_t kBreathCastMs = 2000;
        inline constexpr std::uint32_t kTurnBackMs = 15000;
        inline constexpr std::uint32_t kTurnBackCastMs = 3000;
        inline constexpr std::uint32_t kGaleMs = 23000;
        inline constexpr std::uint32_t kGaleChannelMs = 6000;
        inline constexpr std::uint32_t kGustCount = 4;
        inline constexpr std::uint32_t kGustGapMs = 1500;     // gusts at +0, +1.5, +3, +4.5 s; the judge at +6 s
        inline constexpr std::uint32_t kBarRetryMs = 500;     // a bar that could not start tries again after this

        // The Acid Bath (persistent Zone, the fight): the fixed bath behind his spawn and the lost floor he leaves.
        inline constexpr NH<float> kBathPct{ 25.f, 50.f };    // per second
        inline constexpr std::uint32_t kBathTickMs = 1000;
        inline constexpr float kBathDepthYd = 30.f;
        inline constexpr float kBathBehindYd = 2.f;           // the fixed bath starts 2 yd behind his spawn
        inline constexpr float kLostGapYd = 2.f;              // the lost floor stops 2 yd behind him
        inline constexpr float kLostMinYd = 1.f;              // a shorter strip is not registered
        inline constexpr float kLostBendGapYd = 2.f;          // the first leg's strip ends this far before the bend
        inline constexpr float kLostBendBackYd = 6.f;         // ... and the second leg's starts this far before it
        inline constexpr float kLookSpacingYd = 10.f;         // a goo stalker every 10 yd (VR: three on the 30 yd)

        // Acid Breath: a 7 x 15 yd lane on the tank's half, 8 yd throw, he advances 3 yd a player hit.
        inline constexpr NH<float> kBreathPct{ 40.f, 50.f };
        inline constexpr float kLaneWidthYd = 7.f;
        inline constexpr float kLaneLengthYd = 15.f;
        inline constexpr float kLaneOffsetYd = 3.5f;          // the lane's middle off the runway's middle
        inline constexpr float kLaneCenterDeadYd = 0.5f;      // a tank this near the middle: a random half
        inline constexpr float kBreathThrowYd = 8.f;
        inline constexpr float kBreathAdvanceYd = 3.f;
        inline constexpr NH<float> kLanePct{ 5.f, 25.f };     // per second
        inline constexpr NH<std::uint32_t> kLaneMs{ 6000, 6000 };   // heroic "until he walks over it": s10 question
        inline constexpr std::uint32_t kLaneTickMs = 1000;

        // Turn Back: a 5 yd Stack on the tank; the shared hit and throw by cluster count (index c - 1, 5+ the last).
        inline constexpr float kStackYd = 5.f;
        inline constexpr float kClusterYd = 5.f;
        inline constexpr std::array<float, 5> kTurnBackPct{ { 50.f, 35.f, 25.f, 20.f, 15.f } };
        inline constexpr float kTurnBackAlonePctHeroic = 75.f;
        inline constexpr std::array<float, 5> kTurnBackThrowYd{ { 15.f, 11.f, 7.f, 4.f, 2.f } };

        // Gale: a 10 yd Stack on him through four 5 yd gusts (3% each); 2 yd a player past 10 yd at the end, 10 most.
        inline constexpr float kGaleStackYd = 10.f;
        inline constexpr float kGustYd = 5.f;
        inline constexpr float kGustPct = 3.f;
        inline constexpr float kGaleFarYd = 10.f;
        inline constexpr float kGaleAdvancePerYd = 2.f;
        inline constexpr float kGaleAdvanceMaxYd = 10.f;

        // Throws: on the hall's floor, stopped short of a wall (the hall is narrow; JumpTo has no collision).
        inline constexpr float kWallMarginYd = 1.5f;
        inline constexpr float kMinThrowYd = 0.5f;
        inline constexpr float kThrowBehindYd = 1.f;          // the throw's point: this far on the player's deep side

        // His advance (rooted, script MovePoint, never back) and the reach rule (F27: the tank in reach). A cast that
        // stops the walk ends it short; the walk is sent again (GA-m1), at most this often an advance.
        inline constexpr float kArriveYd = 0.75f;
        inline constexpr std::uint32_t kWalkRelaunches = 4;
        inline constexpr std::uint32_t kReachGraceMs = 4000;  // his victim out of melee this long: he steps up
        inline constexpr float kReachStandoffYd = 3.f;        // ... to this far short of the victim (along the runway)

        // Driven Out: the teleport always; his 3% heal at most 5 a fight (heroic: no design cap, a logged ceiling).
        inline constexpr float kDrivenOutHealPct = 3.f;
        inline constexpr NH<std::uint32_t> kDrivenOutHeals{ 5, 0 };     // 0: no cap (the ceiling below)
        inline constexpr std::uint32_t kDrivenOutHealCeiling = 30;     // RB-121: a heroic fight's technical ceiling
        inline constexpr std::uint32_t kCastOutAfterLandMs = 250;      // the teleport this long after the landing
        inline constexpr std::uint32_t kDrivenOutYellGapMs = 8000;

        // No Way Back (heroic): every throw x1.5 a cycle, no design cap; the technical ceiling (RB-121) is the eighth
        // cycle (x25.6, 240 s: past any kill), logged, and SPELL_NO_WAY_BACK's stack limit (its visual cap).
        inline constexpr float kNoWayBackFactor = 1.5f;
        inline constexpr std::uint32_t kNoWayBackCeilingSteps = 8;

        // Rain Behind the Line (heroic): a 3 yd pool 10 yd behind the player farthest from him with each breath.
        inline constexpr float kPoolPct = 25.f;               // per second
        inline constexpr float kPoolRadiusYd = 3.f;
        inline constexpr float kPoolBehindYd = 10.f;
        inline constexpr std::uint32_t kPoolTickMs = 1000;

        // The bots' hard bounds: the hall, cut this far short of the line.
        inline constexpr float kBoundsLineMarginYd = 1.f;
        inline constexpr std::uint32_t kFightLongMs = 1800000;     // a lasting Zone's life: the fight
        inline constexpr std::uint32_t kMistStalkers = 3;
        inline constexpr float kMistSpacingYd = 4.5f;
    }

    static_assert(Tune::kBreathCastMs >= Tune::kWarnFloorMs && Tune::kTurnBackCastMs >= Tune::kWarnFloorMs,
        "rule 7: every warning at least 1.5 s");
    static_assert(Tune::kBreathFirstMs + Tune::kBreathCastMs <= Tune::kBreathSecondMs
        && Tune::kBreathSecondMs + Tune::kBreathCastMs <= Tune::kTurnBackMs
        && Tune::kTurnBackMs + Tune::kTurnBackCastMs <= Tune::kGaleMs
        && Tune::kGaleMs + Tune::kGaleChannelMs <= Tune::kCycleMs, "rule 20: the cycle's casts never overlap");
    static_assert((Tune::kGustCount - 1) * Tune::kGustGapMs < Tune::kGaleChannelMs, "every gust inside the channel");

    // ----------------------------------------------------------------------------------------------------------------
    // The hall and the frames
    // ----------------------------------------------------------------------------------------------------------------

    // The ring's east straight round his spot (NAVMESH probe 2026-12-19, the walkable cells of each 4 yd x slice at z
    // -54): from the bend south of him (x -542) to stair B's top (x -406), with the west alcove (x -514..-494, y
    // 19.5..31.5) that opens on the hall at x -518. The west wall south to north, then the east wall north to south.
    inline constexpr std::array<Vec2, 73> kHall{ {
        { -542.f, 39.5f }, { -538.f, 39.5f }, { -534.f, 39.5f }, { -530.f, 35.5f }, { -526.f, 30.5f },
        { -522.f, 28.5f }, { -518.f, 30.5f }, { -514.f, 31.5f }, { -494.f, 31.5f }, { -494.f, 19.5f },
        { -510.f, 19.5f }, { -510.f, 15.5f }, { -506.f, 14.5f }, { -502.f, 13.5f }, { -498.f, 12.5f },
        { -494.f, 11.5f }, { -490.f, 8.5f }, { -486.f, 8.5f }, { -482.f, 8.5f }, { -478.f, 7.5f },
        { -474.f, 5.5f }, { -470.f, 4.5f }, { -466.f, 2.5f }, { -462.f, 5.5f }, { -458.f, 6.5f },
        { -454.f, 7.5f }, { -450.f, 8.5f }, { -446.f, 9.5f }, { -442.f, 10.5f }, { -438.f, 11.5f },
        { -434.f, 12.5f }, { -430.f, 13.5f }, { -426.f, 14.5f }, { -422.f, 15.5f }, { -418.f, 20.5f },
        { -414.f, 24.5f }, { -410.f, 28.5f }, { -406.f, 30.5f },
        { -406.f, 9.5f }, { -410.f, 5.5f }, { -414.f, 4.5f }, { -418.f, 1.5f }, { -422.f, 0.5f },
        { -426.f, -0.5f }, { -430.f, -1.5f }, { -434.f, -2.5f }, { -438.f, -3.5f }, { -442.f, -4.5f },
        { -446.f, -5.5f }, { -450.f, -6.5f }, { -454.f, -8.5f }, { -458.f, -9.5f }, { -462.f, -10.5f },
        { -466.f, -9.5f }, { -470.f, -10.5f }, { -474.f, -9.5f }, { -478.f, -8.5f }, { -482.f, -7.5f },
        { -486.f, -6.5f }, { -490.f, -5.5f }, { -494.f, -2.5f }, { -498.f, -3.5f }, { -502.f, -1.5f },
        { -506.f, -0.5f }, { -510.f, 0.5f }, { -514.f, 1.5f }, { -518.f, 2.5f }, { -522.f, 5.5f },
        { -526.f, 7.5f }, { -530.f, 11.5f }, { -534.f, 16.5f }, { -538.f, 19.5f }, { -542.f, 24.5f },
    } };

    inline std::span<Vec2 const> Hall()
    {
        return std::span<Vec2 const>(kHall);
    }

    // The south door's line: 41 yd from his spawn down the bend toward the pair (the north line is kMistLine, NM 5.1).
    inline constexpr SunkenTempleRework::Point3 kSouthLine{ -538.7f, 30.0f, -53.95f, 0.f };
    // A south pull's cast-out (GA-m3): the pair's spot only once both are dead (slots 5 and 6 DONE); while they live
    // it is R2's re-home spot, the hall between him and the pair (its pack fell on the way round), 67 yd from him.
    inline constexpr SunkenTempleRework::Point3 kSouthCastOutShort = SunkenTempleRework::kRingRehomes[1];

    // The west alcove (x -514..-494, y 19.5..31.5) opens on the hall's bend 13.5 yd behind him on a north pull, past
    // the fixed bath's side (GA-m2): a third bath strip covers it and its mouth on that frame, so no group stands
    // there unthrown. A Line from the bend north (+x) to the alcove's end wall.
    inline constexpr Vec2 kAlcoveStripStart{ -517.f, 25.5f };
    inline constexpr float kAlcoveStripBearing = 0.f;
    inline constexpr float kAlcoveStripLengthYd = 23.f;   // to x -494
    inline constexpr float kAlcoveStripWidthYd = 14.f;    // y 18.5..32.5

    inline constexpr bool InAlcoveStrip(Vec2 p)
    {
        return p.x >= kAlcoveStripStart.x && p.x <= kAlcoveStripStart.x + kAlcoveStripLengthYd
            && p.y >= kAlcoveStripStart.y - kAlcoveStripWidthYd / 2.f
            && p.y <= kAlcoveStripStart.y + kAlcoveStripWidthYd / 2.f;
    }
    // The fixed bath behind him on a north pull runs down the hall's bend (toward x -530, y 16), not straight back.
    inline constexpr Vec2 kNorthDeepToward{ -530.f, 16.f };
    inline constexpr float kNorthDeepWidthYd = 24.f;      // the bend is 24 yd across at x -530
    inline constexpr float kSouthDeepWidthYd = 18.f;      // the straight north of him (15.5 yd at his spot)
    inline constexpr float kNorthLostWidthYd = 18.f;
    inline constexpr float kSouthLostWidthYd = 24.f;

    // A runway frame (rule 158: fixed; the pull picks one).
    struct Frame
    {
        bool north = true;          // the door is north (stair B); else south (the pair)
        Vec2 origin;                // his spawn
        float bearing = 0.f;        // toward the door (the first leg)
        bool bent = false;          // a second leg from `bend` (the north runway)
        Vec2 bend;
        float bendS = 0.f;          // the bend, along the runway
        float bearing2 = 0.f;       // the second leg's bearing
        float lineS = 0.f;          // the mist line, along the runway
        float deepBearing = 0.f;    // the fixed bath's direction behind him
        float deepWidth = 0.f;
        float lostWidth = 0.f;
        SunkenTempleRework::Point3 castOut;     // Driven Out's landing (the side the group pulled from)
    };

    inline Frame NorthFrame()
    {
        Vec2 const spot = SunkenTempleRework::kDreamscytheSpot.XY();
        Vec2 const bend = SunkenTempleRework::kRunwayBend.XY();
        Vec2 const line = SunkenTempleRework::kMistLine.XY();
        Frame f;
        f.north = true;
        f.origin = spot;
        f.bearing = DungeonKit::BearingTo(spot, bend);
        f.bent = true;
        f.bend = bend;
        f.bendS = DungeonKit::Distance(spot, bend);
        f.bearing2 = DungeonKit::BearingTo(bend, line);
        f.lineS = f.bendS + DungeonKit::Distance(bend, line);
        f.deepBearing = DungeonKit::BearingTo(spot, kNorthDeepToward);
        f.deepWidth = kNorthDeepWidthYd;
        f.lostWidth = kNorthLostWidthYd;
        f.castOut = SunkenTempleRework::kStairBTop;
        return f;
    }

    // `pairDone`: Morphaz and Hazzas are both dead (slots 5 and 6 DONE): the cast-out goes to their spot.
    inline Frame SouthFrame(bool pairDone = false)
    {
        Vec2 const spot = SunkenTempleRework::kDreamscytheSpot.XY();
        Frame f;
        f.north = false;
        f.origin = spot;
        f.bearing = DungeonKit::BearingTo(spot, kSouthLine.XY());
        f.lineS = DungeonKit::Distance(spot, kSouthLine.XY());
        f.deepBearing = NorthFrame().bearing;
        f.deepWidth = kSouthDeepWidthYd;
        f.lostWidth = kSouthLostWidthYd;
        f.castOut = pairDone ? SunkenTempleRework::kPairSpot : kSouthCastOutShort;
        return f;
    }

    // `p` seen from `origin` facing `bearing`: how far ahead, and how far to the left.
    inline float Ahead(Vec2 origin, float bearing, Vec2 p)
    {
        return (p.x - origin.x) * std::cos(bearing) + (p.y - origin.y) * std::sin(bearing);
    }

    inline float Leftward(Vec2 origin, float bearing, Vec2 p)
    {
        return Ahead(origin, bearing + DungeonKit::kPi / 2.f, p);
    }

    // Past the bend: on the door side of the bisector of the two legs.
    inline bool OnSecondLeg(Frame const& f, Vec2 p)
    {
        return f.bent && Ahead(f.bend, f.bearing, p) + Ahead(f.bend, f.bearing2, p) > 0.f;
    }

    inline float AlongS(Frame const& f, Vec2 p)
    {
        return OnSecondLeg(f, p) ? f.bendS + Ahead(f.bend, f.bearing2, p) : Ahead(f.origin, f.bearing, p);
    }

    inline float Lateral(Frame const& f, Vec2 p)
    {
        return OnSecondLeg(f, p) ? Leftward(f.bend, f.bearing2, p) : Leftward(f.origin, f.bearing, p);
    }

    inline Vec2 PointAt(Frame const& f, float s, float lateral = 0.f)
    {
        bool const second = f.bent && s > f.bendS;
        float const bearing = second ? f.bearing2 : f.bearing;
        Vec2 const on = second ? DungeonKit::Advance(f.bend, bearing, s - f.bendS)
                               : DungeonKit::Advance(f.origin, bearing, s);
        return DungeonKit::Advance(on, bearing + DungeonKit::kPi / 2.f, lateral);
    }

    // Toward the door from `s`, over the next `yd` of the runway's middle: a leg's own bearing, between the two when
    // the stretch crosses the bend. Every throw, lane and pool runs along it.
    inline float DoorBearing(Frame const& f, float s, float yd)
    {
        if (!f.bent || s + yd <= f.bendS)
            return f.bearing;
        if (s >= f.bendS)
            return f.bearing2;
        return DungeonKit::BearingTo(PointAt(f, s), PointAt(f, s + yd));
    }

    // The deep side, read once at the pull from the first attacker (spec "Implementation"): on the north frame's door
    // side (s >= 0) the group came up stair B; behind him it came round from the pair.
    inline Frame FrameForPull(Vec2 firstAttacker, bool pairDone = false)
    {
        return AlongS(NorthFrame(), firstAttacker) >= 0.f ? NorthFrame() : SouthFrame(pairDone);
    }

    inline bool PastLine(Frame const& f, Vec2 p)
    {
        return AlongS(f, p) > f.lineS;
    }

    // GA-M1: the fight reaches only the runway (his side of the line). A player past it (cast out, or walked out)
    // takes no Turn Back or gust, is never thrown or cast out again, counts in no cluster and no far count, and is
    // never the heroic pool's farthest player.
    inline bool OnRunway(Frame const& f, Vec2 p)
    {
        return !PastLine(f, p);
    }

    // A throw casts out only when it starts on the runway and lands past the line.
    inline bool CastOutDue(Frame const& f, Vec2 from, Vec2 landing)
    {
        return OnRunway(f, from) && PastLine(f, landing);
    }

    // GA-m1: his walk ended this far from its point: stopped short (a cast), so it is sent again.
    inline bool StoppedShort(Vec2 at, Vec2 target)
    {
        return DungeonKit::Distance(at, target) > Tune::kArriveYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The cycle
    // ----------------------------------------------------------------------------------------------------------------
    enum class Beat : std::uint8_t
    {
        BreathFirst,
        BreathSecond,
        TurnBack,
        Gale,
    };
    inline constexpr std::array<Beat, 4> kBeats{ { Beat::BreathFirst, Beat::BreathSecond, Beat::TurnBack,
        Beat::Gale } };

    constexpr std::uint32_t BeatOffsetMs(Beat beat)
    {
        switch (beat)
        {
            case Beat::BreathFirst:
                return Tune::kBreathFirstMs;
            case Beat::BreathSecond:
                return Tune::kBreathSecondMs;
            case Beat::TurnBack:
                return Tune::kTurnBackMs;
            case Beat::Gale:
                return Tune::kGaleMs;
        }
        return 0;
    }

    constexpr std::uint32_t CycleOf(std::uint32_t fightMs)
    {
        return fightMs / Tune::kCycleMs;
    }

    // The fight time of `beat` in cycle `cycle`.
    constexpr std::uint32_t BeatAtMs(std::uint32_t cycle, Beat beat)
    {
        return cycle * Tune::kCycleMs + BeatOffsetMs(beat);
    }

    // No Way Back: a throw's length factor in `cycle` (0-based): 1 on normal; heroic x1.5 a cycle up to the ceiling.
    constexpr float ThrowFactor(std::uint32_t cycle, bool heroic)
    {
        return heroic ? SunkenTempleRework::GrowthFactor(cycle, Tune::kNoWayBackFactor, Tune::kNoWayBackCeilingSteps)
                      : 1.f;
    }

    constexpr bool NoWayBackAtCeiling(std::uint32_t cycle)
    {
        return cycle >= Tune::kNoWayBackCeilingSteps;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Turn Back, Gale, Acid Breath: the counts
    // ----------------------------------------------------------------------------------------------------------------

    // The members within `radius` (2D) of each one, itself included, counted before anyone moves.
    inline std::vector<std::uint32_t> ClusterCounts(std::span<Vec2 const> members, float radius = Tune::kClusterYd)
    {
        std::vector<std::uint32_t> out(members.size(), 0);
        for (std::size_t i = 0; i < members.size(); ++i)
            for (std::size_t j = 0; j < members.size(); ++j)
                if (DungeonKit::Distance(members[i], members[j]) <= radius)
                    ++out[i];
        return out;
    }

    constexpr std::size_t ClusterIndex(std::uint32_t count)
    {
        return count == 0 ? 0 : std::min<std::size_t>(count, Tune::kTurnBackPct.size()) - 1;
    }

    constexpr float TurnBackPct(std::uint32_t count, bool heroic)
    {
        std::size_t const i = ClusterIndex(count);
        return (heroic && i == 0) ? Tune::kTurnBackAlonePctHeroic : Tune::kTurnBackPct[i];
    }

    constexpr float TurnBackThrowYd(std::uint32_t count)
    {
        return Tune::kTurnBackThrowYd[ClusterIndex(count)];
    }

    constexpr float GaleAdvanceYd(std::uint32_t farPlayers)
    {
        return std::min(float(farPlayers) * Tune::kGaleAdvancePerYd, Tune::kGaleAdvanceMaxYd);
    }

    constexpr float BreathAdvanceYd(std::uint32_t hits)
    {
        return float(hits) * Tune::kBreathAdvanceYd;
    }

    // The breath's half: the side of the runway the tank stands on (+1 left of the door bearing, -1 right); a tank
    // on the middle gets `randomSide`.
    constexpr int LaneSide(float tankLateral, int randomSide)
    {
        if (tankLateral > Tune::kLaneCenterDeadYd)
            return 1;
        if (tankLateral < -Tune::kLaneCenterDeadYd)
            return -1;
        return randomSide >= 0 ? 1 : -1;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The advance and Driven Out
    // ----------------------------------------------------------------------------------------------------------------

    // Where he stands after stepping `yd` forward from `s`: never back, never past the line.
    constexpr float AdvanceTo(float s, float yd, float lineS)
    {
        float const next = s + (yd > 0.f ? yd : 0.f);
        return next > lineS ? lineS : next;
    }

    // The reach rule's step: up to `standoff` short of the victim along the runway (0: no step).
    constexpr float ReachStepYd(float bossS, float victimS, float standoff = Tune::kReachStandoffYd)
    {
        float const step = victimS - bossS - standoff;
        return step > 0.f ? step : 0.f;
    }

    // Driven Out's heal is due for the `done`-th (0-based) cast out this fight: normal 5 at most; heroic no design
    // cap, the technical ceiling.
    constexpr bool DrivenOutHeals(std::uint32_t done, bool heroic)
    {
        std::uint32_t const cap = Tune::kDrivenOutHeals(heroic);
        return done < (cap ? cap : Tune::kDrivenOutHealCeiling);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Throws and places on the hall's floor
    // ----------------------------------------------------------------------------------------------------------------

    // A throw of `yd` from `at` along `bearing`, stopped `margin` short of the hall's wall. 0 when `at` is off the
    // hall (no throw: PushAlong would carry it over an edge).
    inline float ClampThrow(std::span<Vec2 const> hall, Vec2 at, float bearing, float yd,
        float margin = Tune::kWallMarginYd)
    {
        if (yd <= 0.f || !DungeonKit::PointInPolygon(hall, at))
            return 0.f;
        std::optional<float> const edge = DungeonKit::RayToPolygonEdge(hall, at, bearing);
        if (!edge)
            return 0.f;
        float const room = *edge - margin;
        return room <= 0.f ? 0.f : std::min(yd, room);
    }

    // The heroic pool: kPoolBehindYd past the farthest player along the door bearing, kept on the floor.
    inline Vec2 PoolSpot(Frame const& f, std::span<Vec2 const> hall, Vec2 farthest)
    {
        float const bearing = DoorBearing(f, AlongS(f, farthest), Tune::kPoolBehindYd);
        float const yd = ClampThrow(hall, farthest, bearing, Tune::kPoolBehindYd, Tune::kPoolRadiusYd);
        return DungeonKit::Advance(farthest, bearing, yd);
    }

    // `p` along the last leg's axis: a straight cut across the hall there (AlongS steps at the bend).
    inline float AlongLastLeg(Frame const& f, Vec2 p)
    {
        return f.bent ? f.bendS + Ahead(f.bend, f.bearing2, p) : AlongS(f, p);
    }

    // The polygon's part with s <= sMax, sMax on the last leg (one Sutherland-Hodgman pass against the half-plane).
    inline std::vector<Vec2> ClipToS(std::span<Vec2 const> poly, Frame const& f, float sMax)
    {
        std::vector<Vec2> out;
        std::size_t const n = poly.size();
        for (std::size_t i = 0; i < n; ++i)
        {
            Vec2 const a = poly[i];
            Vec2 const b = poly[(i + 1) % n];
            float const sa = AlongLastLeg(f, a) - sMax;
            float const sb = AlongLastLeg(f, b) - sMax;
            if (sa <= 0.f)
                out.push_back(a);
            if ((sa < 0.f && sb > 0.f) || (sa > 0.f && sb < 0.f))
            {
                float const t = sa / (sa - sb);
                out.push_back({ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t });
            }
        }
        return out;
    }

    // The bots' hard bounds: the hall on his side of the line.
    inline std::vector<Vec2> BoundsPolygon(Frame const& f)
    {
        return ClipToS(Hall(), f, f.lineS - Tune::kBoundsLineMarginYd);
    }

    // The lost floor: from kBathBehindYd behind his spawn to kLostGapYd behind him (0: none yet).
    constexpr float LostStripLength(float bossS)
    {
        float const length = bossS - Tune::kLostGapYd + Tune::kBathBehindYd;
        return length >= Tune::kLostMinYd ? length : 0.f;
    }

    // The lost floor as straight strips, one a leg (length 0: none yet). The first stops kLostBendGapYd short of the
    // bend, so its inside corner never reaches ahead of him; the second starts kLostBendBackYd before the bend, which
    // covers the outside corner between the two.
    struct LostStrip
    {
        Vec2 start;
        float bearing = 0.f;
        float length = 0.f;
    };

    inline std::array<LostStrip, 2> LostStrips(Frame const& f, float bossS)
    {
        std::array<LostStrip, 2> out;
        float const firstS = f.bent ? std::min(bossS, f.bendS - Tune::kLostBendGapYd + Tune::kLostGapYd) : bossS;
        out[0] = { PointAt(f, -Tune::kBathBehindYd), f.bearing, LostStripLength(firstS) };
        float const past = f.bent ? bossS - Tune::kLostGapYd - f.bendS : 0.f;
        if (past > 0.f)
            out[1] = { DungeonKit::Advance(f.bend, f.bearing2, -Tune::kLostBendBackYd), f.bearing2,
                past + Tune::kLostBendBackYd };
        return out;
    }
}

#endif

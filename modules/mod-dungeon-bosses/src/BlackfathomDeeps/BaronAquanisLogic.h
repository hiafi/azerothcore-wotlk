/*
 * mod-dungeon-bosses, Blackfathom Deeps D1: Baron Aquanis (12876), pure half (no engine headers;
 * tests/blackfathom_deeps_baron_aquanis_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2), filled by WP-D1.
 * Build spec docs/dungeons/blackfathom-deeps-rework.md (Baron Aquanis's section), handoff section 3.5 D1 digest,
 * 3.6, 3.8, 3.9 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsBaron (221000-221059), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/baron_aquanis.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsBaron (900-919): the same numbers G1
 *             registers for the same mechanics (BM MechanicDrill.h kBfdTagBa*: 900-905); 906 and 907 are D1's own
 *   Tune      every percent and cadence (rule 24)
 *   Rocks     the three rocks of the first pool (NAVMESH 5.1 components 44, 45 and 51): BM-B1's island boxes
 *             (MechanicLinks.h BlackfathomDeepsRocks; the host test pins the parity), the dry spots a fling lands on
 *             and the wash points a flooded rock throws a player to (both measured on the B0 navmesh, mesh z)
 *   Rules     the slot schedule (normal and the heroic shrinking gap), the rock picks (Swell's flooded rock, the
 *             heroic dry rock, Surge's calm rock), the fling's candidate rocks and the Waterlogged surcharge
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_BARON_AQUANIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_BARON_AQUANIS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace BaronAquanis
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsBaron;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 900, 919 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_BARON;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_BARON;
    inline constexpr char kKey[] = "baron";     // the log key and `.dbtest bfd baron`

    using DungeonKit::NH;
    using BlackfathomDeepsRework::Point3;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids
    // ----------------------------------------------------------------------------------------------------------------
    enum BaronAquanisSpells : std::uint32_t
    {
        SPELL_SWELL_HIT             = kSpellSlice.first + 0,    // Swell's hit: resolve copy (Frost)
        SPELL_FLOOD_LOOK            = kSpellSlice.first + 1,    // a flooded rock's look on its stalker (V BA_SWELL)
        SPELL_SURGE_BAR             = kSpellSlice.first + 2,    // the 6 s Surge bar (Physical: must land)
        SPELL_SURGE_HIT             = kSpellSlice.first + 3,    // Surge's hit: resolve copy (Frost)
        SPELL_CALM_LOOK             = kSpellSlice.first + 4,    // the calm rock's look on its stalker (V BA_CALM)
        SPELL_FROSTBOLT             = kSpellSlice.first + 5,    // the 3 s bar at a player (kickable, Frost)
        SPELL_FROSTBOLT_HIT         = kSpellSlice.first + 6,    // its landing: a script hit (Frost)
        SPELL_FROSTBOLT_SLOW        = kSpellSlice.first + 7,    // the 4 s slow (Magic)
        SPELL_FROSTBOLT_SLOW_HEROIC = kSpellSlice.first + 8,    // heroic: the slow until dispelled (Magic)
        SPELL_SPAT_BACK             = kSpellSlice.first + 9,    // the fling's splash, cast by the flung body on itself
        SPELL_WATERLOGGED           = kSpellSlice.first + 10,   // heroic: a stack per fling, for the fight
        SPELL_WATERLOGGED_HIT       = kSpellSlice.first + 11,   // heroic: the stacks' surcharge on a Swell or Surge hit
    };
    inline constexpr std::uint32_t kSpellsUsed = 12;
    static_assert(SPELL_WATERLOGGED_HIT <= kSpellSlice.last, "the spells stay in the slice");
    static_assert(SPELL_WATERLOGGED_HIT - kSpellSlice.first + 1 == kSpellsUsed, "kSpellsUsed counts the enum");

    enum BaronAquanisCreatures : std::uint32_t
    {
        NPC_ROCK_STALKER            = 301922,   // "Baron's Rock": one per rock, carries the flood and calm looks
    };
    static_assert(BlackfathomDeepsRework::kCreaturesBaron.Contains(NPC_ROCK_STALKER),
        "the creatures stay in the slice");

    enum BaronAquanisTags : std::uint32_t
    {
        TAG_SWELL_RIDGE             = kTagBlock.first + 0,      // 900: Swell on the ridge (live and drill)
        TAG_SWELL_SMALL             = kTagBlock.first + 1,      // 901: Swell on the small island (live and drill)
        TAG_SWELL_BIG               = kTagBlock.first + 2,      // 902: Swell on the big island (live and drill)
        TAG_SURGE                   = kTagBlock.first + 3,      // 903: Surge's Stack on the calm rock (live and drill)
        TAG_SLOWED                  = kTagBlock.first + 4,      // 904: the slowed member (drill only)
        TAG_FROSTBOLT               = kTagBlock.first + 5,      // 905: a Frostbolt nobody kicked (drill only)
        TAG_SURGE_HIT               = kTagBlock.first + 6,      // 906: Surge's hit on every other rock (live only)
        TAG_FLOOD                   = kTagBlock.first + 7,      // 907: a flooded rock's wash-off (live only)
    };
    static_assert(TAG_FLOOD <= kTagBlock.last, "the tags stay in the block");

    // creature_text groups (the spec's Text table, 0-based; rule 33).
    enum BaronAquanisTexts : std::uint8_t
    {
        TEXT_AGGRO                  = 0,        // yell
        TEXT_SWELL                  = 1,        // boss emote (type 41) as a Swell is marked
        TEXT_SURGE_YELL             = 2,        // yell as the Surge bar starts
        TEXT_SURGE_EMOTE            = 3,        // boss emote (type 41) with it
        TEXT_DEATH                  = 4,        // yell
    };

    // The BarLatch tags (DungeonKit::BarSpec::tag).
    enum BaronAquanisBars : std::uint32_t
    {
        BAR_SURGE                   = 1,
        BAR_FROSTBOLT               = 2,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24: every percent and cadence; the spec's Build spec table)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // The body (ruling 8, section 7 #26 A): scale 5, a set combat reach of 15 (melee range about 17.8 yd).
        inline constexpr float kScale = 5.f;
        inline constexpr float kCombatReach = 15.f;

        // The slots: the first at 8 s, then every 15 s (heroic: 15 s less 1 s a slot, no design floor); every third
        // slot (index 2, 5, 8 and on) is a Surge, the rest Swells. A slot's time is when its telegraph starts.
        inline constexpr std::uint32_t kFirstSlotMs = 8000;
        inline constexpr std::uint32_t kGapMs = 15000;
        inline constexpr std::uint32_t kHeroicGapStepMs = 1000;
        inline constexpr std::uint32_t kSurgeEvery = 3;
        inline constexpr std::uint32_t kSurgeSlot = 2;              // slot index % kSurgeEvery

        // Swell: a 3 s warning on the whole rock, 30% (heroic 60%) Frost and Weakened, then the player is washed off.
        // The flood holds 10 s (heroic: until the next Swell lands; its dry rock clears as that Swell is marked).
        inline constexpr std::uint32_t kSwellWarnMs = 3000;
        inline constexpr NH<float> kSwellPct{ 30.f, 60.f };
        inline constexpr NH<std::uint32_t> kFloodMs{ 10000, 0 };     // 0: until the next Swell
        inline constexpr std::uint32_t kFloodTickMs = 500;
        inline constexpr std::uint32_t kFloodFightLongMs = 3600000; // the registry's length of a heroic flood

        // Rule 48: the heroic gap shrinks with no design floor; its technical floor is the Swell's own warning (a
        // Swell is never marked before the last one landed: one beat at a time, rule 11). Logged once when reached.
        inline constexpr std::uint32_t kGapTechnicalFloorMs = kSwellWarnMs;

        // Surge: a 6 s bar (yell and emote), a Stack on the calm rock; 50% (heroic 150%) Frost on every other rock, no
        // Weakened, washed off.
        inline constexpr std::uint32_t kSurgeBarMs = 6000;
        inline constexpr NH<float> kSurgePct{ 50.f, 150.f };

        // Frostbolt: a 3 s kickable bar at a random player (the tank included), 25% (heroic 40%) Frost and a 50% slow
        // for 4 s (heroic until dispelled; Magic). Normal: one started after each Swell or Surge lands. Heroic: every
        // 12 s from 12 s whatever Swell is doing. Also the filler at his victim while nobody is in his reach.
        inline constexpr std::uint32_t kFrostboltCastMs = 3000;
        inline constexpr NH<float> kFrostboltPct{ 25.f, 40.f };
        inline constexpr std::int32_t kSlowPct = 50;
        inline constexpr NH<std::uint32_t> kSlowMs{ 4000, 0 };      // 0: until dispelled
        inline constexpr std::uint32_t kAfterLandingMs = 500;       // normal: the cycle's bolt after a landing
        inline constexpr std::uint32_t kHeroicFrostboltFirstMs = 12000;
        inline constexpr std::uint32_t kHeroicFrostboltEveryMs = 12000;
        inline constexpr std::uint32_t kFillerGapMs = 500;
        inline constexpr float kFrostboltRangeYd = 100.f;

        // Spat Back: a body under the pool's surface (S0's water box) for 1.5 s is flung onto the nearest dry spot of
        // the nearest rock that is not flooded (nor about to be hit, when one is); heroic: one Waterlogged a fling.
        inline constexpr std::uint32_t kSpatDwellMs = 1500;
        inline constexpr std::uint32_t kSpatGraceMs = 1000;         // a bob to the surface keeps the dwell
        inline constexpr float kSpatUnderYd = 0.5f;
        inline constexpr float kPoolFloorZ = -73.f;                 // NAVMESH 5.1: comp 43 reaches -72.5
        inline constexpr float kFlingSpeedXY = 20.f;
        inline constexpr float kFlingSpeedZ = 10.f;
        inline constexpr float kFlingSpacingYd = 2.5f;
        inline constexpr std::uint32_t kFlingRepeatMs = 2000;       // one fling a body in this long

        // The wash: a hit (or a step onto a flooded rock) throws the player into the water off that rock, no damage.
        inline constexpr float kWashSpeedXY = 14.f;
        inline constexpr float kWashSpeedZ = 8.f;
        inline constexpr std::uint32_t kWashRepeatMs = 1500;        // one wash a player in this long

        // Waterlogged (heroic): each stack is 50% more Swell and Surge damage, no design cap; the aura counter (255)
        // is the technical ceiling (rule 48, logged once a pull).
        inline constexpr float kWaterloggedPerStack = 0.5f;
        inline constexpr std::uint32_t kWaterloggedCeiling = 255;

        // The rocks' z band (BM-B1's islands: above the water, below every rock top) and the shapes' height band.
        inline constexpr float kRockZMin = -56.f;
        inline constexpr float kRockZMax = -50.f;
        inline constexpr float kRockZToleranceYd = 3.f;

        // Boss data.
        inline constexpr NH<std::uint8_t> kKickPriority{ 1, 2 };   // a reward on normal, expected on heroic
        inline constexpr NH<std::uint8_t> kDispelPriority{ 1, 2 };
        inline constexpr std::uint32_t kRetryMs = 1000;
        inline constexpr std::uint32_t kBodyCheckMs = 1000;         // rule 25: the hover and the reach re-asserted

        static_assert(kSwellWarnMs >= kWarnFloorMs, "rule 7: the warning floor");
        static_assert(kSurgeBarMs >= kWarnFloorMs && kFrostboltCastMs >= kWarnFloorMs, "bars are at least the floor");
        static_assert(kGapTechnicalFloorMs >= kSwellWarnMs, "a Swell never starts before the last one landed");
        static_assert(kSwellPct.heroic >= kSwellPct.normal && kSurgePct.heroic >= kSurgePct.normal
            && kFrostboltPct.heroic >= kFrostboltPct.normal, "value order: heroic at or above normal");
        static_assert(kKickPriority.heroic >= kKickPriority.normal && kDispelPriority.heroic >= kDispelPriority.normal,
            "value order");
        static_assert(kFloodMs.normal + kSwellWarnMs <= kGapMs, "a normal flood is gone before the next Swell");
        static_assert(kSurgeSlot < kSurgeEvery, "the Surge's slot index");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rocks
    // ----------------------------------------------------------------------------------------------------------------
    enum Rock : std::uint8_t
    {
        ROCK_RIDGE      = 0,
        ROCK_SMALL      = 1,
        ROCK_BIG        = 2,
        ROCK_COUNT      = 3,
        ROCK_NONE       = 0xFF,
    };

    struct RockBox
    {
        float minX;
        float minY;
        float maxX;
        float maxY;

        constexpr bool ContainsPlane(float x, float y) const
        {
            return x >= minX && x <= maxX && y >= minY && y <= maxY;
        }
        constexpr float MidY() const { return (minY + maxY) * 0.5f; }
        constexpr float Length() const { return maxX - minX; }      // along +x (north)
        constexpr float Width() const { return maxY - minY; }
    };

    inline constexpr std::size_t kDrySpotsPerRock = 8;
    inline constexpr std::size_t kWashPointsPerRock = 3;

    struct RockDef
    {
        char const* name;
        RockBox box;                                    // BM-B1's island box (MechanicLinks.h)
        Point3 center;                                  // the stalker's spot (G1's drill centers, the rock top)
        std::uint32_t swellTag;
        std::array<Point3, kDrySpotsPerRock> dry;       // 2 yd or more from the edge, within 15.5 yd of him [navmesh]
        std::array<Point3, kWashPointsPerRock> wash;    // in the water 3 to 4.5 yd off the rock [navmesh]
    };

    // NAVMESH 5.1 (the B0 mesh cache, mesh z: the real ground is about 0.5 yd lower; a fling lands on the mesh).
    inline constexpr float kWaterZ = BlackfathomDeepsRework::kFirstPoolSurfaceZ;
    inline constexpr std::array<RockDef, ROCK_COUNT> kRocks{ {
        { "ridge", { -355.3f, 31.7f, -331.3f, 44.3f }, { -343.3f, 38.0f, -53.13f, 0.f }, TAG_SWELL_RIDGE,
          { { { -333.5f, 36.0f, -52.76f, 0.f }, { -342.0f, 37.5f, -52.91f, 0.f }, { -338.5f, 42.0f, -52.63f, 0.f },
              { -338.5f, 38.5f, -52.20f, 0.f }, { -336.0f, 35.5f, -52.76f, 0.f }, { -340.0f, 40.0f, -52.25f, 0.f },
              { -340.0f, 41.5f, -52.54f, 0.f }, { -338.5f, 40.0f, -52.25f, 0.f } } },
          { { { -340.f, 28.f, kWaterZ, 0.f }, { -355.f, 42.f, kWaterZ, 0.f }, { -328.f, 34.f, kWaterZ, 0.f } } } },
        { "small island", { -345.3f, 47.3f, -328.7f, 61.7f }, { -336.0f, 55.2f, -53.13f, 0.f }, TAG_SWELL_SMALL,
          { { { -331.0f, 49.5f, -52.85f, 0.f }, { -338.0f, 55.0f, -52.76f, 0.f }, { -331.0f, 57.0f, -53.20f, 0.f },
              { -335.5f, 51.0f, -52.87f, 0.f }, { -334.0f, 54.5f, -53.02f, 0.f }, { -331.0f, 53.0f, -53.03f, 0.f },
              { -333.5f, 57.5f, -52.49f, 0.f }, { -337.5f, 52.5f, -52.84f, 0.f } } },
          { { { -339.f, 65.f, kWaterZ, 0.f }, { -346.f, 49.f, kWaterZ, 0.f }, { -349.f, 60.f, kWaterZ, 0.f } } } },
        { "big island", { -324.2f, 33.3f, -298.3f, 63.3f }, { -311.2f, 46.7f, -53.13f, 0.f }, TAG_SWELL_BIG,
          { { { -322.0f, 49.5f, -52.76f, 0.f }, { -316.0f, 35.5f, -52.76f, 0.f }, { -314.0f, 44.5f, -52.76f, 0.f },
              { -320.5f, 56.0f, -52.76f, 0.f }, { -316.0f, 51.5f, -52.76f, 0.f }, { -315.0f, 40.0f, -52.98f, 0.f },
              { -320.5f, 36.0f, -52.76f, 0.f }, { -319.5f, 52.5f, -52.76f, 0.f } } },
          { { { -296.f, 45.f, kWaterZ, 0.f }, { -324.f, 65.f, kWaterZ, 0.f }, { -326.f, 32.f, kWaterZ, 0.f } } } },
    } };

    // The flooded rock's fill (V's DISPLAY_ROCK_FLOOD_DISC: the shipped Zul'Farrak water disc, 4.8 yd in radius at
    // scale 1): a rock's stalker shows it while the rock is flooded, scaled to the rock's disc (about half the box's
    // mean side) [unconfirmed look].
    inline constexpr std::uint32_t kFloodDiscDisplay = 90830;
    inline constexpr float kFloodDiscUnitRadiusYd = 4.8f;
    inline constexpr std::array<float, ROCK_COUNT> kFloodDiscRadiusYd{ { 9.2f, 7.8f, 14.f } };

    constexpr bool ValidRock(std::uint8_t rock) { return rock < ROCK_COUNT; }

    // ----------------------------------------------------------------------------------------------------------------
    // The fight's arena (R-1-A M-2, R-1 ruling 2 A): the spec's "reset when no living player is on a rock or in the
    // pool". The rocks (their boxes, from the water's surface up past a hop's arc) and the pool's water (S0's pool
    // plane, from the floor up to just over the surface); the shore round the pool (comp 0: the DC take-off, the
    // pocket top, the far corner, all at z -57.0 or higher [navmesh]) is neither, so a group that stands only there for
    // the leash's 10 s resets him (no Swell or Surge covers the shore). His own leash keeps S0's box (ArenaFor): he
    // hovers over the water between the rocks, above the surface and off every rock.
    // ----------------------------------------------------------------------------------------------------------------
    inline constexpr float kArenaWaterTopZ = BlackfathomDeepsRework::kFirstPoolSurfaceZ + 0.5f;  // -57.6
    inline constexpr float kArenaRockTopZ = -45.f;      // a hop's arc over the highest top (-51.7 + 1.6), with room
    inline constexpr float kArenaPoolFloorZ = -74.5f;   // S0's box: the pool floor comp 43 reaches -72.5
    inline constexpr std::array<BlackfathomDeepsRework::Vec2, 4> kPoolPlane{ {
        { -364.f, -40.f }, { -270.f, -40.f }, { -270.f, 77.f }, { -364.f, 77.f } } };     // S0's BaronArena() plane
    static_assert(kArenaWaterTopZ < -57.f, "the shore's lowest edge (-57.0) stays out of the water region");
    static_assert(kArenaWaterTopZ <= Tune::kRockZMin, "the rock columns start where the water ends");

    inline BlackfathomDeepsRework::Arena BaronFightArena()
    {
        using BlackfathomDeepsRework::ArenaRegion;
        BlackfathomDeepsRework::Arena arena;
        for (RockDef const& def : kRocks)
            arena.Add(ArenaRegion::Polygon({ { def.box.minX, def.box.minY }, { def.box.maxX, def.box.minY },
                { def.box.maxX, def.box.maxY }, { def.box.minX, def.box.maxY } }, kArenaWaterTopZ, kArenaRockTopZ));
        arena.Add(ArenaRegion::Polygon({ kPoolPlane.begin(), kPoolPlane.end() }, kArenaPoolFloorZ, kArenaWaterTopZ));
        return arena;
    }

    // The rock a body stands on (its box and the rocks' z band), else ROCK_NONE (in the water, in the air between).
    constexpr std::uint8_t RockAt(float x, float y, float z)
    {
        if (z < Tune::kRockZMin || z > Tune::kRockZMax)
            return ROCK_NONE;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            if (kRocks[r].box.ContainsPlane(x, y))
                return r;
        return ROCK_NONE;
    }

    // The rocks are a line, ridge - small island - big island (the ridge to the big island is no hop: 9.4 yd).
    constexpr bool Neighbors(std::uint8_t a, std::uint8_t b)
    {
        return ValidRock(a) && ValidRock(b) && (a > b ? a - b : b - a) == 1;
    }

    // The far end of the line from `rock` (ridge <-> big island); none from the middle.
    constexpr std::uint8_t FarEnd(std::uint8_t rock)
    {
        if (rock == ROCK_RIDGE)
            return ROCK_BIG;
        if (rock == ROCK_BIG)
            return ROCK_RIDGE;
        return ROCK_NONE;
    }

    // The rock the most players stand on; a tie goes to the tank's rock (ruling 7), then the lower index. Nobody on a
    // rock: the tank's rock (ROCK_NONE when he is on none either).
    constexpr std::uint8_t MostPopulated(std::array<std::uint32_t, ROCK_COUNT> const& counts, std::uint8_t tankRock)
    {
        std::uint32_t best = 0;
        for (std::uint32_t c : counts)
            best = std::max(best, c);
        if (!best)
            return ValidRock(tankRock) ? tankRock : std::uint8_t(ROCK_NONE);
        if (ValidRock(tankRock) && counts[tankRock] == best)
            return tankRock;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            if (counts[r] == best)
                return r;
        return ROCK_NONE;
    }

    // `roll` in [0, 1) picks one of `n` (the last when roll reaches 1).
    constexpr std::size_t PickIndex(std::size_t n, float roll)
    {
        if (n <= 1)
            return 0;
        std::size_t const i = static_cast<std::size_t>(std::max(0.f, roll) * static_cast<float>(n));
        return std::min(i, n - 1);
    }

    // Heroic Swell's dry rock: a neighbor of the most populated rock `group` that was not the last dry rock; when that
    // leaves none (the group stands on an end while the middle was dry), the neighbor anyway: the group still moves.
    // `group` ROCK_NONE: any rock but the last dry one.
    constexpr std::uint8_t HeroicDryRock(std::uint8_t group, std::uint8_t lastDry, float roll)
    {
        std::array<std::uint8_t, ROCK_COUNT> pick{};
        std::size_t n = 0;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            bool const fits = ValidRock(group) ? Neighbors(group, r) : true;
            if (fits && r != lastDry)
                pick[n++] = r;
        }
        if (!n)
            for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
                if (Neighbors(group, r))
                    pick[n++] = r;
        return n ? pick[PickIndex(n, roll)] : std::uint8_t(ROCK_RIDGE);
    }

    // Surge's calm rock: never the group's rock; heroic the far end of the line when there is one; otherwise one of
    // the others at random (`group` ROCK_NONE: any rock).
    constexpr std::uint8_t CalmRock(bool heroic, std::uint8_t group, float roll)
    {
        if (heroic && ValidRock(FarEnd(group)))
            return FarEnd(group);
        std::array<std::uint8_t, ROCK_COUNT> pick{};
        std::size_t n = 0;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            if (r != group)
                pick[n++] = r;
        return pick[PickIndex(n, roll)];
    }

    // The rocks a Swell hits: normal the group's rock; heroic every rock but `dry`.
    constexpr std::array<bool, ROCK_COUNT> SwellRocks(bool heroic, std::uint8_t group, std::uint8_t dry)
    {
        std::array<bool, ROCK_COUNT> hit{};
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            hit[r] = heroic ? r != dry : r == group;
        return hit;
    }

    // The floods that stay up while a Surge bar casts (R-1-A M-1, R-1 ruling 1 A): none. Every held flood lifts as the
    // bar starts, so the way to the calm rock never crosses a flooded rock (heroic floods hold until a Swell lands, and
    // after two Swells the middle rock can be flooded between the group's end and the far end). The Surge's Zones on
    // the other rocks are the bar's punishment; the next Swell floods again as built. On normal no flood is up at a
    // Surge (a flood is gone before the next slot, Tune's static_assert), so this only changes heroic.
    constexpr std::array<bool, ROCK_COUNT> FloodsDuringSurge(std::array<bool, ROCK_COUNT> const& /*flooded*/,
        std::uint8_t /*calm*/)
    {
        return { { false, false, false } };
    }

    // The calm rock is reachable from `from` by hops (the rocks are a line) with no flooded rock to cross between
    // them: `from` itself is where the group stands and `calm` is lifted, so only the rocks strictly between count.
    constexpr bool CalmReachable(std::array<bool, ROCK_COUNT> const& flooded, std::uint8_t from, std::uint8_t calm)
    {
        if (!ValidRock(from) || !ValidRock(calm))
            return true;    // nobody on a rock: they come from the water (Spat Back lands them on the calm rock)
        std::uint8_t const lo = std::min(from, calm);
        std::uint8_t const hi = std::max(from, calm);
        for (std::uint8_t r = lo + 1; r < hi; ++r)
            if (flooded[r])
                return false;
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The slots
    // ----------------------------------------------------------------------------------------------------------------
    enum class SlotKind : std::uint8_t
    {
        Swell,
        Surge,
    };

    constexpr SlotKind KindOfSlot(std::uint32_t slot)
    {
        return slot % Tune::kSurgeEvery == Tune::kSurgeSlot ? SlotKind::Surge : SlotKind::Swell;
    }

    // The design gap after slot `slot` (heroic: 15 s less 1 s a slot, no design floor; may reach 0).
    constexpr std::uint32_t DesignGapMs(bool heroic, std::uint32_t slot)
    {
        if (!heroic)
            return Tune::kGapMs;
        std::uint64_t const cut = std::uint64_t(Tune::kHeroicGapStepMs) * slot;
        return cut >= Tune::kGapMs ? 0u : Tune::kGapMs - std::uint32_t(cut);
    }

    // The gap the fight uses: the design gap held at the technical floor (rule 48).
    constexpr std::uint32_t GapMs(bool heroic, std::uint32_t slot)
    {
        return std::max(DesignGapMs(heroic, slot), Tune::kGapTechnicalFloorMs);
    }

    constexpr bool GapAtFloor(bool heroic, std::uint32_t slot)
    {
        return DesignGapMs(heroic, slot) <= Tune::kGapTechnicalFloorMs;
    }

    // When slot `slot` is due (ms since the pull).
    constexpr std::uint64_t SlotAtMs(bool heroic, std::uint32_t slot)
    {
        std::uint64_t at = Tune::kFirstSlotMs;
        for (std::uint32_t k = 0; k < slot; ++k)
            at += GapMs(heroic, k);
        return at;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The fling and the wash
    // ----------------------------------------------------------------------------------------------------------------

    // The rocks a fling may land on: neither flooded nor about to be hit; else not flooded; else any rock.
    constexpr std::array<bool, ROCK_COUNT> FlingRocks(std::array<bool, ROCK_COUNT> const& flooded,
        std::array<bool, ROCK_COUNT> const& pending)
    {
        std::array<bool, ROCK_COUNT> ok{};
        bool any = false;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            ok[r] = !flooded[r] && !pending[r];
            any = any || ok[r];
        }
        if (any)
            return ok;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
        {
            ok[r] = !flooded[r];
            any = any || ok[r];
        }
        if (any)
            return ok;
        return { { true, true, true } };
    }

    // The dry spots of the rocks in `rocks`, in rock order (the list PickDrySpot reads).
    inline std::vector<Point3> DrySpotsOf(std::array<bool, ROCK_COUNT> const& rocks)
    {
        std::vector<Point3> spots;
        for (std::uint8_t r = 0; r < ROCK_COUNT; ++r)
            if (rocks[r])
                spots.insert(spots.end(), kRocks[r].dry.begin(), kRocks[r].dry.end());
        return spots;
    }

    // The wash point of `rock` nearest (x, y).
    constexpr Point3 WashPoint(std::uint8_t rock, float x, float y)
    {
        RockDef const& def = kRocks[ValidRock(rock) ? rock : std::uint8_t(ROCK_RIDGE)];
        Point3 best = def.wash[0];
        float bestD = -1.f;
        for (Point3 const& p : def.wash)
        {
            float const d = (p.x - x) * (p.x - x) + (p.y - y) * (p.y - y);
            if (bestD < 0.f || d < bestD)
            {
                best = p;
                bestD = d;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Waterlogged
    // ----------------------------------------------------------------------------------------------------------------

    // The stacks after a fling (held at the ceiling).
    constexpr std::uint32_t WaterloggedAfter(std::uint32_t have)
    {
        return have >= Tune::kWaterloggedCeiling ? Tune::kWaterloggedCeiling : have + 1;
    }

    // A hit's whole percent with `stacks` Waterlogged: base x (1 + 0.5 x stacks) (60, 90, 120 for a heroic Swell).
    constexpr float WaterloggedPct(float basePct, std::uint32_t stacks)
    {
        return basePct * (1.f + Tune::kWaterloggedPerStack * static_cast<float>(stacks));
    }

    // The surcharge the script adds on top of the registry's hit (the registry deals the base percent).
    constexpr float WaterloggedSurchargePct(float basePct, std::uint32_t stacks)
    {
        return WaterloggedPct(basePct, stacks) - basePct;
    }
}

#endif

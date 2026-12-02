/*
 * mod-dungeon-bosses, Uldaman D5: the Ancient Stone Keeper (7206), the pure, host-testable part (no engine headers;
 * tests/uldaman_keeper_test.cpp). The spell ids of kSpellsStoneKeeper (214910-214949), the registry tags (the
 * uldaman-shapes drill's Keeper block 70-79, LESSONS A.3 #4), the text groups, the hall (the six pillars, the four
 * gale sources 1 yd inside the middle of each side, the bots' park; section 7 #23 A), the tuning (`namespace Tune`,
 * handoff section 3.5 rule 24) and the rules a host test pins: the gale's sides (random, never the last side again,
 * heroic veering one more side each gale with no cap and a safety ceiling: ruling 36, section 7 #26 (i) A), its text
 * lines, the landing and wall times, the downwind drift, the beat clocks (rule 11), the Dust Devil expiry judge, the
 * Scouring Sands cone and a 2D lee check the bots' Hide spots follow.
 *
 * Build spec: docs/dungeons/uldaman-rework.md "## Ancient Stone Keeper" (AK0-AK4, Build spec 1555), rulings 19 and 36;
 * handoff section 3.5 row D5, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (his hall), 3.9 row 6,
 * section 7 #10 A (Dust Devil a Magic dispel), #19 A (the Stewards stand still: the S0 rev), #23 A, #24 A (the tank in
 * every pick), #25 A, #26 (h), (i) A, #27 A, section 10. Health is UldamanRework.h Health: never restated here.
 *
 * No stock code is mirrored: the stock unit ran SmartAI 7206 (Sand Storms 10132 / 10094 and a random move on the
 * summoned storm; dropped by rev_ancient_stone_keeper_uldaman.sql); every spell is a new row in the slice (rule 16,
 * rule 40: Harsh Winds 10093 is shared with the Swirling Vortex 9377, so the rider is a copy).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_ANCIENTSTONEKEEPER_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_ANCIENTSTONEKEEPER_LOGIC_H

#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace UldamanStoneKeeper
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kSpellsStoneKeeper;
    using UldamanRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (UldamanRework.h; ids.yaml reservation `uldaman`).
    inline constexpr UldamanRework::IdSlice kSpellSlice = kSpellsStoneKeeper;

    // Declared in apps/dbc-tools source/npcs/uldaman/ancient_stone_keeper.py (same ids; lib/test_uldaman_keeper.py
    // pins each name to its offset).
    enum StoneKeeperSpells : std::uint32_t
    {
        SPELL_DUST_GALE_CAST        = kSpellSlice.first + 0,    // AK1: the 5 s bar (no kick: InterruptFlags 0)
        SPELL_DUST_GALE             = kSpellSlice.first + 1,    // AK1 / AK1b: the sweep, resolve copy (Nature)
        SPELL_WALL_OF_SAND          = kSpellSlice.first + 2,    // AK1: the cyclone (SV 1803) on each wind stalker
        SPELL_GALE_SWEEP_LOOK       = kSpellSlice.first + 3,    // AK1: the dust ring (SV 13495) where a stalker ends
        SPELL_SAND_STORM_LOOK       = kSpellSlice.first + 4,    // AK2: the storm's cyclone (SV 1803) on 7226
        SPELL_SAND_STORM            = kSpellSlice.first + 5,    // AK2: the storm's tick, resolve copy (Nature)
        SPELL_HARSH_WINDS           = kSpellSlice.first + 6,    // AK2: the rider, -50% speed and a 1 s silence
        SPELL_SCOURING_SANDS_CAST   = kSpellSlice.first + 7,    // AK3: the 2 s bar (no kick: InterruptFlags 0)
        SPELL_SCOURING_SANDS        = kSpellSlice.first + 8,    // AK3: the cone and the tank's hit, resolve copy
        SPELL_SCOURING_SANDS_LOOK   = kSpellSlice.first + 9,    // AK3: the sand blast (SV 7431) at the resolve
        SPELL_DUST_DEVIL            = kSpellSlice.first + 10,   // AK4: Magic, 10 s (SV 90813), the bots' dispel
        SPELL_DUST_DEVIL_TICK       = kSpellSlice.first + 11,   // AK4: 3% / 5% every 2 s, resolve copy (Nature)
        // kSpellSlice.first + 12 .. kSpellSlice.last (214922-214949): spare
    };
    std::uint32_t constexpr kSpellCount = 12;
    static_assert(kSpellSlice.Contains(SPELL_DUST_GALE_CAST) && kSpellSlice.Contains(SPELL_DUST_DEVIL_TICK),
        "the Ancient Stone Keeper's spells sit in the slice");

    // The stock storm's own aura (Sand Storm 10092: Harsh Winds 10093 every second and the 10134 confuse proc). The
    // rev clears it from 7226's addon row; the script also strips it from each storm it summons (a DB without the rev).
    std::uint32_t constexpr kStockStormAura = 10092;

    // Registry tags: the uldaman-shapes drill's Keeper block 70-79 (BM MechanicDrill.h, WP-G2 row 6; change both
    // together, LESSONS A.3 #4). 74 and 75 are the Dust Devil's ticks and his target's Scouring Sands (not drilled as
    // gates); 76 is the bots' park (no damage). 77-79: spare.
    enum StoneKeeperTags : std::uint32_t
    {
        TAG_GALE            = 70,   // AK1: a gale's first Hide
        TAG_VEER            = 71,   // AK1b (heroic): each veering Hide, 90 degrees on and 3 s after the last
        TAG_STORM           = 72,   // AK2: a Sand Storm's lasting 5 yd zone (also the storm a missed Dust Devil adds)
        TAG_SCOURING        = 73,   // AK3: the 60 degree frontal (everyone but his target)
        TAG_DUST_DEVIL      = 74,   // AK4: the debuff's tick
        TAG_SCOURING_TANK   = 75,   // AK3: his target's share
        TAG_PARK            = 76,   // the bots' tank holds him in the hall's middle between gales (no damage)
    };

    // The drill's names for the gated tags (lib/test_uldaman_keeper.py diffs them against MechanicDrill.h with BM_SRC).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 4> kDrillTags{ {
        { TAG_GALE, "kUlTagGale" },
        { TAG_VEER, "kUlTagVeer" },
        { TAG_STORM, "kUlTagStorm" },
        { TAG_SCOURING, "kUlTagScouring" },
    } };

    // Texts (creature_text 7206, all new: SP "Text"; rev_ancient_stone_keeper_uldaman.sql).
    enum StoneKeeperTexts : std::uint8_t
    {
        SAY_AGGRO           = 0,    // yell
        EMOTE_GALE_NORTH    = 1,    // 41, AK1 (lines 1-4: north, south, east, west, SP's order)
        EMOTE_GALE_SOUTH    = 2,
        EMOTE_GALE_EAST     = 3,
        EMOTE_GALE_WEST     = 4,
        EMOTE_VEER_FIRST    = 5,    // 41, AK1b heroic: 5-12, each side with each of its two veers (VeerText)
        EMOTE_VEER_LAST     = 12,
        SAY_DEATH           = 13,   // yell
    };

    // `.dbtest uldaman stonekeeper <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum StoneKeeperActions : std::int32_t
    {
        ACTION_TEST_GALE        = 1,    // the next gale now (its side count by the rules)
        ACTION_TEST_GALE_TWO    = 2,    // a gale of two sides now (any difficulty)
        ACTION_TEST_GALE_FOUR   = 3,    // a gale of four sides now (any difficulty)
        ACTION_TEST_STORM       = 4,    // one Sand Storm on a random player now
        ACTION_TEST_SANDS       = 5,    // Scouring Sands now
        ACTION_TEST_DEVIL       = 6,    // Dust Devil now (the count by the rules)
        ACTION_TEST_EXPIRE      = 7,    // every live Dust Devil expires now (its storm rises)
    };

    enum StoneKeeperData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_GALES         = 2,
        DATA_TEST_STORMS        = 3,    // live storms
        DATA_TEST_DEVILS        = 4,    // live Dust Devils
        DATA_TEST_IN_GALE       = 5,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The hall (section 7 #23 A; handoff section 3.8; NAVMESH 5). Frame: +x north, +y west.
    // ----------------------------------------------------------------------------------------------------------------
    // The four wind sides in bearing order (bearing 0 is +x, north; 90 is +y, west), so a veer is a step of +1 or -1.
    enum Side : std::uint8_t
    {
        SIDE_NORTH  = 0,
        SIDE_WEST   = 1,
        SIDE_SOUTH  = 2,
        SIDE_EAST   = 3,
    };
    std::uint8_t constexpr kSideCount = 4;
    std::uint8_t constexpr kNoSide = 0xFF;

    // Each gale's point source, 1 yd inside the floor edge at the middle of its side (NAVMESH 5, the Hide check).
    inline constexpr std::array<Vec2, kSideCount> kGaleSources{ {
        { -35.2f, 221.8f },     // north, by his spawn
        { -64.0f, 241.8f },     // west (+y)
        { -83.2f, 221.8f },     // south
        { -64.0f, 204.2f },     // east (-y)
    } };
    // The floor's z at each source (NAVMESH: -47.6 to -48.4 north of the 2.1 yd step at x -60, -49.7 south of it):
    // the fallback when the map height cannot be read.
    inline constexpr std::array<float, kSideCount> kGaleSourceZ{ { -48.4f, -49.7f, -49.7f, -49.7f } };

    // The six pillars [vmap + mesh holes]: 3.8 by 3.8 yd solid, 15.4 to 16.9 yd tall; the bots' blockers (bare
    // positions: the pillars are map geometry, the judge is real line of sight).
    std::size_t constexpr kPillarCount = 6;
    inline constexpr std::array<Vec2, kPillarCount> kPillars{ {
        { -49.2f, 210.0f }, { -49.2f, 231.2f }, { -66.8f, 210.0f }, { -66.8f, 231.3f }, { -81.0f, 210.0f },
        { -81.0f, 231.2f },
    } };
    float constexpr kPillarHalfYd = 1.9f;       // half of the 3.8 yd solid: the blocker's radius

    // The 2.1 yd step across the hall's middle (NAVMESH 5: its face at x -60.3, y 213.8 to 227.8): the floor is
    // -47.6 north of it and -49.7 south of it.
    float constexpr kStepX = -60.3f;
    float constexpr kUpperFloorZ = -47.6f;
    float constexpr kLowerFloorZ = -49.7f;

    constexpr float FloorZAt(Vec2 p)
    {
        return p.x > kStepX ? kUpperFloorZ : kLowerFloorZ;
    }

    // Section 7 #23 A: the tank pulls him off the north end to the hall's middle (-61, 221). That spot is the 2.1 yd
    // step's face (the mesh hole 2.5 by 14.5 yd at (-60.3, 220.8)), so the park sits on the upper floor 6 yd north of
    // it, inside the four nearest pillars (12 to 16 yd from each of them).
    inline constexpr Vec2 kHallMiddle{ -61.0f, 221.0f };
    inline constexpr Vec2 kParkSpot{ -55.0f, 220.8f };
    float constexpr kParkZ = kUpperFloorZ;
    float constexpr kParkYd = 3.f;

    // The wall of sand: wind stalkers on the side's line through its source, every kWallStepYd, across the side's
    // width (the hall is 47 yd east to west, 60 yd north to south; a point off the floor is skipped at the summon).
    float constexpr kWallStepYd = 5.f;
    inline constexpr std::array<float, kSideCount> kWallHalfSpanYd{ { 20.f, 25.f, 20.f, 25.f } };
    // The sweep: each stalker runs downwind across the hall at the landing (a look; the Hide owns the hit).
    inline constexpr std::array<float, kSideCount> kSweepRunYd{ { 50.f, 38.f, 45.f, 38.f } };

    // The bearing a side's wind blows from (radians, the source as seen from the hall's middle).
    constexpr float SideBearing(std::uint8_t side)
    {
        return static_cast<float>(side % kSideCount) * DungeonKit::kPi / 2.f;
    }

    // The way a side's wind blows (downwind).
    inline float Downwind(std::uint8_t side)
    {
        float b = SideBearing(side) + DungeonKit::kPi;
        if (b >= DungeonKit::kTwoPi)
            b -= DungeonKit::kTwoPi;
        return b;
    }

    // The way along a side's wall (its stalker row): 90 degrees off the wind.
    inline float AlongSide(std::uint8_t side)
    {
        return SideBearing(side) + DungeonKit::kPi / 2.f;
    }

    inline char const* SideName(std::uint8_t side)
    {
        switch (side)
        {
            case SIDE_NORTH:
                return "north";
            case SIDE_WEST:
                return "west";
            case SIDE_SOUTH:
                return "south";
            case SIDE_EAST:
                return "east";
            default:
                return "-";
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SP Build spec 1555 and "Tuning starting points"; ruling 36; section 7 #25 A: the guesses as written;
    // rule 24)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // AK1 Dust Gale: first at 20 s, every 30 s (heroic 25 s). The emote and the 5 s bar; at its end everyone the
        // side's source can see takes 60% (heroic 90%) Nature, no Weakened (SP: over 50% on heroic; the hit is the
        // penalty). The Keeper is not hit; the tank brings him to a pillar like everyone else.
        std::uint32_t constexpr kGaleFirstMs = 20000;
        inline constexpr NH<std::uint32_t> kGaleEveryMs{ 30000, 25000 };
        std::uint32_t constexpr kGaleCastMs = 5000;
        static_assert(kGaleCastMs >= kWarningFloorMs, "the gale's bar meets the warning floor");
        inline constexpr NH<float> kGalePct{ 60.f, 90.f };
        // AK1b Veering Gale (heroic): from the second gale, one more side each gale (the second two, the third three,
        // ruling 36: no cap), each 90 degrees on from the last and landing 3 s after it. The ceiling is a technical
        // safety net (rule 44, s7 #26 (i) A: logged once when reached), never a design cap: 12 sides is a 38 s gale,
        // past any fight the health allows (about 88 s heroic: four gales, the fourth of four sides).
        std::uint32_t constexpr kVeerGapMs = 3000;
        static_assert(kVeerGapMs >= kWarningFloorMs + 500, "each veer is its own warning");
        std::uint32_t constexpr kHeroicVeerFrom = 1;       // the gale index (0-based) from which heroic veers
        std::uint32_t constexpr kSideCeiling = 12;
        // A gale never starts before the last one's final landing plus this (a long heroic gale pushes the next).
        std::uint32_t constexpr kGaleMinGapMs = 3000;
        // The Hide's judge: real line of sight from the source's eye. 4 yd above the floor so the ray clears the 2.1 yd
        // step at x -60 (an eye at 2 yd grazes its edge from the north); the pillars stand 15 yd and more.
        float constexpr kGaleEyeYd = 4.f;
        float constexpr kGaleRangeYd = 75.f;                // the hall's far corner is about 61 yd from a source
        // The wall of sand rises on a side this long before that side's gale lands (the first with the bar).
        std::uint32_t constexpr kWallLeadMs = kGaleCastMs;
        std::uint32_t constexpr kSweepMs = 1500;            // the stalkers' run across the hall at the landing
        std::uint32_t constexpr kWallBackstopMs = kWallLeadMs + kSweepMs + 2000;

        // AK2 Sand Storms: first at 8 s, every 15 s; 1 (heroic 2) at random players' spots, the tank included (s7 #24
        // A). 5 yd, 30 s, 3% (heroic 5%) Nature a second with the Harsh Winds rider (-50% speed, a 1 s silence a
        // pulse); no Weakened (lingering). It wanders within 10 yd of where it settled and drifts downwind at 2 yd/s
        // while a gale blows (the bar and each veer's 3 s).
        std::uint32_t constexpr kStormFirstMs = 8000;
        std::uint32_t constexpr kStormEveryMs = 15000;
        inline constexpr NH<std::uint32_t> kStormCount{ 1, 2 };
        float constexpr kStormYd = 5.f;
        std::uint32_t constexpr kStormWarnMs = 2000;        // the storm rising: its first tick
        static_assert(kStormWarnMs >= kWarningFloorMs, "the storm's rise meets the warning floor");
        std::uint32_t constexpr kStormLifeMs = 30000;
        std::uint32_t constexpr kStormTickMs = 1000;
        inline constexpr NH<float> kStormPct{ 3.f, 5.f };
        float constexpr kHarshWindsSlowPct = 50.f;
        std::uint32_t constexpr kHarshWindsMs = 1000;       // the stock pulse's silence; the slow rides with it
        float constexpr kWanderYd = 10.f;                   // stock: wanders within 10 yd
        float constexpr kWanderLegMinYd = 3.f;
        float constexpr kWanderLegMaxYd = 7.f;
        float constexpr kWanderSpeed = 1.5f;                // yd/s
        std::uint32_t constexpr kWanderPauseMs = 1500;
        float constexpr kDriftSpeed = 2.f;                  // yd/s downwind during a gale
        std::uint32_t constexpr kStormPollMs = 250;
        // The storm's sand disc (V: _visuals.py AK_STORM_DISC = DISPLAY_SAND_DISC, scale disc_scale(5) = 5 / 4.8) on a
        // wind stalker moved with it; test_uldaman_keeper.py diffs both against _visuals.py.
        std::uint32_t constexpr kStormDiscDisplay = 90873;
        float constexpr kStormDiscScale = 1.04f;

        // AK3 Scouring Sands: first at 6 s, every 12 s; a 2 s bar; a 10 yd, 60 degree cone at his target. His target
        // takes 20% of the tank row; anyone else in it 40% (heroic 60%); no Weakened (SP: the hit). Never during a
        // gale (from its bar to its last landing); a gale due during the bar waits for it.
        std::uint32_t constexpr kSandsFirstMs = 6000;
        std::uint32_t constexpr kSandsEveryMs = 12000;
        std::uint32_t constexpr kSandsCastMs = 2000;
        static_assert(kSandsCastMs >= kWarningFloorMs, "the bar meets the warning floor");
        float constexpr kSandsDeg = 60.f;
        float constexpr kSandsYd = 10.f;
        inline constexpr NH<float> kSandsPct{ 40.f, 60.f };
        float constexpr kSandsTankPct = 20.f;
        std::uint32_t constexpr kHoldGapMs = 500;           // a held beat goes this long after the gale ends
        std::uint32_t constexpr kRetryMs = 1000;            // a refused gale or sands bar is retried (rule 15)

        // AK4 Dust Devil: first at 12 s, every 20 s; 1 (heroic 2) random players, the tank included: Magic, 10 s, 3%
        // (heroic 5%) Nature every 2 s. Dispelled: gone. Expired: a Sand Storm rises at the player's spot.
        std::uint32_t constexpr kDevilFirstMs = 12000;
        std::uint32_t constexpr kDevilEveryMs = 20000;
        inline constexpr NH<std::uint32_t> kDevilCount{ 1, 2 };
        std::uint32_t constexpr kDevilMs = 10000;
        std::uint32_t constexpr kDevilTickMs = 2000;
        inline constexpr NH<float> kDevilPct{ 3.f, 5.f };
        std::uint8_t constexpr kDevilDispelPriority = 2;
        // The aura gone with at most this much left counts as expired (a storm), more as dispelled (or its carrier
        // died: no storm). The boss reads the auras every tick (about 50 to 100 ms).
        std::uint32_t constexpr kDevilExpireSlackMs = 400;

        // The park: the bots' tank brings him to the hall's middle at the pull and after every gale (re-registered
        // before it ends; cancelled while a gale blows so the tank takes him to a pillar).
        std::uint32_t constexpr kParkMs = 120000;
        std::uint32_t constexpr kParkRenewMs = 110000;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11: no beat starves another; a beat due during a hold keeps its cadence.
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // AK1 / AK1b: how many sides gale `galeIndex` (0-based) blows from: normal one; heroic one, then the index + 1
    // (ruling 36), up to the safety ceiling.
    constexpr std::uint32_t GaleSides(bool heroic, std::uint32_t galeIndex)
    {
        if (!heroic || galeIndex < Tune::kHeroicVeerFrom)
            return 1;
        return std::min(galeIndex + 1, Tune::kSideCeiling);
    }

    // The ceiling cut a heroic gale short (logged once).
    constexpr bool CeilingReached(bool heroic, std::uint32_t galeIndex)
    {
        return heroic && galeIndex >= Tune::kHeroicVeerFrom && galeIndex + 1 > Tune::kSideCeiling;
    }

    // The k-th side of a gale that starts on `first` and veers by `dir` (+1: bearing +90, north then west; -1: north
    // then east).
    constexpr std::uint8_t SideAt(std::uint8_t first, std::int32_t dir, std::uint32_t k)
    {
        std::uint32_t const step = (dir >= 0 ? 1u : 3u) * (k % kSideCount);
        return static_cast<std::uint8_t>((first + step) % kSideCount);
    }

    // SP "never the same twice in a row": the first side of a gale is any but the side the last gale ended on.
    constexpr std::uint8_t PickFirstSide(std::uint8_t lastSide, std::uint32_t roll)
    {
        if (lastSide >= kSideCount)
            return static_cast<std::uint8_t>(roll % kSideCount);
        std::uint8_t const pick = static_cast<std::uint8_t>(roll % (kSideCount - 1));
        return pick >= lastSide ? static_cast<std::uint8_t>(pick + 1) : pick;
    }

    // Which way a gale veers (both 90 degree veers of a side have a line, SP 5 to 12).
    constexpr std::int32_t VeerDirection(std::uint32_t roll)
    {
        return (roll & 1u) ? 1 : -1;
    }

    // The k-th side's landing after the bar's start, and when its wall of sand rises (the first with the bar).
    constexpr std::uint32_t LandMs(std::uint32_t k)
    {
        return Tune::kGaleCastMs + k * Tune::kVeerGapMs;
    }

    constexpr std::uint32_t WallRiseMs(std::uint32_t k)
    {
        return LandMs(k) > Tune::kWallLeadMs ? LandMs(k) - Tune::kWallLeadMs : 0u;
    }

    // A gale of `sides` lasts from its bar's start to its last landing.
    constexpr std::uint32_t GaleWindowMs(std::uint32_t sides)
    {
        return LandMs(sides > 0 ? sides - 1 : 0);
    }

    // The next gale: the cadence (rule 11) but never before the last one ended plus the gap.
    constexpr std::uint32_t NextGaleAt(std::uint32_t due, std::uint32_t period, std::uint32_t now,
        std::uint32_t lastEnd)
    {
        return std::max(NextDue(due, period, now), lastEnd + Tune::kGaleMinGapMs);
    }

    // AK1: the emote line of a one-side gale (SP lines 1 to 4: north, south, east, west).
    constexpr std::uint8_t GaleText(std::uint8_t side)
    {
        switch (side)
        {
            case SIDE_NORTH:
                return EMOTE_GALE_NORTH;
            case SIDE_SOUTH:
                return EMOTE_GALE_SOUTH;
            case SIDE_EAST:
                return EMOTE_GALE_EAST;
            default:
                return EMOTE_GALE_WEST;
        }
    }

    // AK1b: the emote line naming a veering gale's first two sides (SP lines 5 to 12: each side in SP's order with
    // its +90 veer first, then its -90 veer). Its text reads "from the <SideName(side)>, then the
    // <SideName(SideAt(side, dir, 1))>" (lib/test_uldaman_keeper.py reads the rev's rows against this).
    constexpr std::uint8_t VeerText(std::uint8_t side, std::int32_t dir)
    {
        std::uint8_t const spIndex = static_cast<std::uint8_t>(GaleText(side) - EMOTE_GALE_NORTH);
        return static_cast<std::uint8_t>(EMOTE_VEER_FIRST + 2 * spIndex + (dir >= 0 ? 0 : 1));
    }

    // The yards a storm drifts downwind over `ms` of wind.
    constexpr float DriftYd(std::uint32_t ms)
    {
        return Tune::kDriftSpeed * static_cast<float>(ms) / 1000.f;
    }

    // Scouring Sands is held from a gale's bar to its last landing (and a little after).
    constexpr bool SandsHeld(std::uint32_t now, std::uint32_t galeEnd)
    {
        return now < galeEnd + Tune::kHoldGapMs;
    }

    // AK4: a Dust Devil that left its carrier with this much known left expired (its storm rises), else it was
    // dispelled, stripped or its carrier died.
    constexpr bool DevilExpired(std::uint32_t lastRemainingMs)
    {
        return lastRemainingMs <= Tune::kDevilExpireSlackMs;
    }

    // AK3: is `p` in the cone from `origin` facing `facing` (the hit set the registry's Frontal draws; RB-36)?
    inline bool InSands(Vec2 origin, float facing, Vec2 p)
    {
        return DungeonKit::InFrontalCone(origin, facing, p, Tune::kSandsDeg, Tune::kSandsYd);
    }

    // A 2D lee check (the bots' Hide spots follow the same source-through-center line, BM MechanicHide.h): is `p`
    // shadowed from `source` by any pillar (a disc of kPillarHalfYd; the solid is a 3.8 yd square, so its corners shade
    // a little more than this)?
    inline bool InLee(Vec2 source, Vec2 p)
    {
        float const total = DungeonKit::Distance(source, p);
        for (Vec2 const& pillar : kPillars)
        {
            float along = 0.f;
            float const off = DungeonKit::SegmentDistance(source, p, pillar, &along);
            if (off < kPillarHalfYd && along > 0.f && along < total)
                return true;
        }
        return false;
    }
}

#endif

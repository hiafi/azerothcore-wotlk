/*
 * mod-dungeon-bosses, Uldaman D1: Revelosh (6910), the pure, host-testable part (no engine headers;
 * tests/uldaman_revelosh_test.cpp). The spell ids of kSpellsRevelosh (214740-214779), the registry tags (the
 * uldaman-shapes drill's Revelosh block 1-19, LESSONS A.3 #4), the text groups, the tuning (`namespace Tune`, handoff
 * section 3.5 rule 24) and the rules a host test pins: the surge colors (never one twice in a row, two or three when
 * Overcharged), the Wild Bolt's school reroll off a locked school, the Arc Lattice pairs, the Grounded Shaft's arc
 * target (the nearest within 10 yd, else everyone) and its Static multiplier, the Shaft throw's landing (section 7
 * #26 (a)), the beat clocks (rule 11) and the heroic spark ceiling (rule 44).
 *
 * Build spec: docs/dungeons/uldaman-rework.md "## Revelosh" (RV1-RV8, Build spec 462), rulings 7, 10, 11 and 36;
 * handoff section 3.5 row D1, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (his hall), 3.9 rows 1-2,
 * section 7 #9 A, #10 A, #19 A, #24 A, #25 A, #26 (a) A, #27 A, section 10. Health is UldamanRework.h Health:
 * never restated here.
 *
 * No stock code is mirrored: the stock unit ran SmartAI 6910 (Lightning Bolt 15801, Chain Lightning 16006; dropped by
 * rev_skeleton_uldaman.sql); every spell is a new row in the slice (rule 16).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_REVELOSH_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_REVELOSH_LOGIC_H

#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace UldamanRevelosh
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kSpellsRevelosh;
    using UldamanRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (UldamanRework.h; ids.yaml reservation `uldaman`).
    inline constexpr UldamanRework::IdSlice kSpellSlice = kSpellsRevelosh;

    // Declared in apps/dbc-tools source/npcs/uldaman/revelosh.py (same ids; lib/test_uldaman_revelosh.py pins each
    // name to its offset).
    enum ReveloshSpells : std::uint32_t
    {
        SPELL_WILD_BOLT_ARCANE      = kSpellSlice.first + 0,    // RV1: 2.5 s at his target, InterruptFlags 0
        SPELL_WILD_BOLT_FIRE        = kSpellSlice.first + 1,
        SPELL_WILD_BOLT_FROST       = kSpellSlice.first + 2,
        SPELL_WILD_BOLT_NATURE      = kSpellSlice.first + 3,
        SPELL_WILD_SURGE            = kSpellSlice.first + 4,    // RV2-RV4: the 3 s bar, Physical, InterruptFlags 0
        SPELL_ARC_LATTICE_HIT       = kSpellSlice.first + 5,    // RV2 Blue: an arc, resolve copy (Nature)
        SPELL_ARC_LATTICE_BEAM      = kSpellSlice.first + 6,    // RV2 Blue: the beam between a pair (a stalker casts)
        SPELL_RUNE_FLOOR_HIT        = kSpellSlice.first + 7,    // RV3 Gold: a rune, resolve copy (Arcane)
        SPELL_RUNE_FLOOR_LOOK       = kSpellSlice.first + 8,    // RV3 Gold: the gold rune under a player (stalker)
        SPELL_RECOIL_HIT            = kSpellSlice.first + 9,    // RV4 Red: the 10 yd blast, resolve copy (Fire)
        SPELL_SHAFT_GLOW_BLUE       = kSpellSlice.first + 10,   // the color on his Shaft, a spark body, the Shaft
        SPELL_SHAFT_GLOW_GOLD       = kSpellSlice.first + 11,
        SPELL_SHAFT_GLOW_RED        = kSpellSlice.first + 12,
        SPELL_COMMAND_THE_SHAFT     = kSpellSlice.first + 13,   // RV5: 3 s, Shadow, kickable (section 7 #9 A)
        SPELL_BACKFIRE              = kSpellSlice.first + 14,   // RV5 kicked: 6 s on him, +25% damage taken
        SPELL_BACKLASH_LOOK         = kSpellSlice.first + 15,   // RV5 / RV6: the shadow puff (look only)
        SPELL_OVERCHARGED           = kSpellSlice.first + 16,   // RV5 missed: the marker on him until the next surge
        SPELL_OVERCHARGED_PULSE     = kSpellSlice.first + 17,   // RV5 missed, heroic: 25% to everyone (Arcane)
        SPELL_SHAFT_STUN            = kSpellSlice.first + 18,   // RV6: the 3 s stun's look (the stun is scripted)
        SPELL_EMPTY_HANDED          = kSpellSlice.first + 19,   // RV6b: on him, +20% damage taken
        SPELL_SHAFT_ARC_HIT         = kSpellSlice.first + 20,   // RV6: an arc, resolve copy (Nature)
        SPELL_SHAFT_ARC_LOOK        = kSpellSlice.first + 21,   // RV6: the Shaft's beam to the arc's target
        SPELL_STATIC                = kSpellSlice.first + 22,   // RV7 heroic: stacks on a soaker, 10 s
        SPELL_SPARK_TOUCH_BLUE      = kSpellSlice.first + 23,   // RV8 heroic: a spark's touch, resolve copy (Nature)
        SPELL_SPARK_TOUCH_GOLD      = kSpellSlice.first + 24,   // (Arcane)
        SPELL_SPARK_TOUCH_RED       = kSpellSlice.first + 25,   // (Fire)
        // kSpellSlice.first + 26 .. kSpellSlice.last (214766-214779): spare
    };
    std::uint32_t constexpr kSpellCount = 26;
    static_assert(kSpellSlice.Contains(SPELL_WILD_BOLT_ARCANE) && kSpellSlice.Contains(SPELL_SPARK_TOUCH_RED),
        "Revelosh's spells sit in the slice");

    // Registry tags: the uldaman-shapes drill's Revelosh block (BM MechanicDrill.h kUlTag* 1-6, WP-G1; change both
    // together, LESSONS A.3 #4). 5 (a Command nobody kicked) is the drill's own judge: the live fight registers
    // nothing under it. 8-19: spare.
    enum ReveloshTags : std::uint32_t
    {
        TAG_BLUE                = 1,    // RV2: the Arc Lattice, Spread 7 (and its arcs)
        TAG_GOLD                = 2,    // RV3: a rune, 4 yd under a player
        TAG_RED                 = 3,    // RV4: the Recoil, 10 yd on him
        TAG_SPARK               = 4,    // RV8 heroic: a drifting Wild Spark, 3 yd
        TAG_COMMAND             = 5,    // drill only
        TAG_SHAFT               = 6,    // RV6 / RV7: the Grounded Shaft's Soak and its arcs
        TAG_OVERCHARGED_PULSE   = 7,    // RV5 heroic: the 25% pulse (unavoidable; not drilled)
    };

    // The tag table the drill shares (lib/test_uldaman_revelosh.py diffs it against MechanicDrill.h when BM_SRC is
    // set).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 6> kDrillTags{ {
        { TAG_BLUE, "kUlTagBlue" },
        { TAG_GOLD, "kUlTagGold" },
        { TAG_RED, "kUlTagRed" },
        { TAG_SPARK, "kUlTagSpark" },
        { TAG_COMMAND, "kUlTagCommand" },
        { TAG_SHAFT, "kUlTagShaft" },
    } };

    // Texts (creature_text 6910, SP's lines as they are: he has no stock rows; rev_revelosh_uldaman.sql).
    enum ReveloshTexts : std::uint8_t
    {
        SAY_AGGRO               = 0,    // yell
        EMOTE_SURGE_BLUE        = 1,    // 41
        EMOTE_SURGE_GOLD        = 2,    // 41
        EMOTE_SURGE_RED         = 3,    // 41
        EMOTE_COMMAND           = 4,    // 41, the Command's cast start
        SAY_BACKFIRE            = 5,    // yell, the Command kicked (the frog)
        EMOTE_OVERCHARGED       = 6,    // 41, the Command missed
        SAY_SHAFT               = 7,    // yell, the Grounded Shaft
        EMOTE_SHAFT             = 8,    // 41, the Grounded Shaft
        SAY_DEATH               = 9,    // yell
    };

    // `.dbtest uldaman revelosh <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum ReveloshActions : std::int32_t
    {
        ACTION_TEST_SURGE           = 1,    // the next surge now (its colors as the rules pick them)
        ACTION_TEST_SURGE_BLUE      = 2,    // a surge of one color now
        ACTION_TEST_SURGE_GOLD      = 3,
        ACTION_TEST_SURGE_RED       = 4,
        ACTION_TEST_SURGE_ALL       = 5,    // all three now
        ACTION_TEST_COMMAND         = 6,
        ACTION_TEST_OVERCHARGE      = 7,    // Overcharged now (as if a Command was missed)
        ACTION_TEST_SHAFT           = 8,
        ACTION_TEST_BOLT            = 9,
        ACTION_TEST_SPARK           = 10,   // one spark of each color (any difficulty)
    };

    enum ReveloshData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_SURGES        = 2,
        DATA_TEST_COMMANDS      = 3,
        DATA_TEST_KICKED        = 4,
        DATA_TEST_SHAFTS        = 5,
        DATA_TEST_SPARKS        = 6,
    };

    std::uint32_t constexpr kPointShaft = 1;    // MovePoint id of his walk back to the Grounded Shaft
    std::uint32_t constexpr kPointThrow = 2;    // MoveJump id of the throw

    // ----------------------------------------------------------------------------------------------------------------
    // The surge colors (RV2-RV4)
    // ----------------------------------------------------------------------------------------------------------------
    enum class Color : std::uint8_t
    {
        Blue = 0,   // Arc Lattice (Spread 7), Nature
        Gold = 1,   // Rune Floor (4 yd under every player), Arcane
        Red = 2,    // Recoil (10 yd on him), Fire
    };
    std::uint32_t constexpr kColorCount = 3;
    std::uint8_t constexpr kAllColors = 0x7;

    constexpr std::uint8_t BitOf(Color c)
    {
        return static_cast<std::uint8_t>(1u << static_cast<std::uint8_t>(c));
    }

    constexpr std::uint32_t CountOf(std::uint8_t mask)
    {
        std::uint32_t n = 0;
        for (std::uint32_t i = 0; i < kColorCount; ++i)
            if (mask & (1u << i))
                ++n;
        return n;
    }

    constexpr char const* NameOf(Color c)
    {
        switch (c)
        {
            case Color::Blue:
                return "blue";
            case Color::Gold:
                return "gold";
            default:
                return "red";
        }
    }

    // How many colors a surge fires: one; two when Overcharged on normal; all three when Overcharged on heroic
    // (SP RV5; one Overcharge at most, it never stacks).
    constexpr std::uint32_t SurgeColorCount(bool overcharged, bool heroic)
    {
        return !overcharged ? 1u : (heroic ? kColorCount : 2u);
    }

    // The colors of a surge (SP RV2: "no color twice in a row"): `count` distinct colors, none of them in `lastMask`
    // (the colors the previous surge fired) while enough others are left; with too few left the rest are drawn from
    // the last surge's colors too. `roll` is any random number (the engine's urand); the pick is deterministic in it.
    inline std::uint8_t PickSurgeColors(std::uint8_t lastMask, std::uint32_t count, std::uint32_t roll)
    {
        count = std::min(count, kColorCount);
        std::uint8_t picked = 0;
        for (std::uint32_t n = 0; n < count; ++n)
        {
            std::array<std::uint8_t, kColorCount> fresh{};
            std::array<std::uint8_t, kColorCount> any{};
            std::uint32_t freshN = 0;
            std::uint32_t anyN = 0;
            for (std::uint32_t i = 0; i < kColorCount; ++i)
            {
                std::uint8_t const bit = static_cast<std::uint8_t>(1u << i);
                if (picked & bit)
                    continue;
                any[anyN++] = bit;
                if (!(lastMask & bit))
                    fresh[freshN++] = bit;
            }
            std::uint32_t const r = roll % 7919u + n * 31u;
            picked = static_cast<std::uint8_t>(picked | (freshN ? fresh[r % freshN] : any[r % anyN]));
            roll /= 3u;
        }
        return picked;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Wild Bolt's school (RV1; section 7 #9 A: rerolled off a locked school)
    // ----------------------------------------------------------------------------------------------------------------
    // SpellSchoolMask bits (SharedDefines.h): Fire 0x04, Nature 0x08, Frost 0x10, Arcane 0x40.
    inline constexpr std::array<std::uint32_t, 4> kBoltSchoolMasks{ { 0x40, 0x04, 0x10, 0x08 } };
    inline constexpr std::array<std::uint32_t, 4> kBoltSpells{ { SPELL_WILD_BOLT_ARCANE, SPELL_WILD_BOLT_FIRE,
        SPELL_WILD_BOLT_FROST, SPELL_WILD_BOLT_NATURE } };
    inline constexpr std::array<char const*, 4> kBoltSchoolNames{ { "arcane", "fire", "frost", "nature" } };

    // The index (into kBoltSpells) of a bolt whose school is not in `lockedMask`, drawn by `roll`; none when all four
    // are locked (the bolt waits).
    inline std::optional<std::size_t> PickBoltSchool(std::uint32_t lockedMask, std::uint32_t roll)
    {
        std::array<std::size_t, 4> open{};
        std::size_t n = 0;
        for (std::size_t i = 0; i < kBoltSchoolMasks.size(); ++i)
            if (!(lockedMask & kBoltSchoolMasks[i]))
                open[n++] = i;
        if (n == 0)
            return std::nullopt;
        return open[roll % n];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Arc Lattice (RV2): an arc between every two players within 7 yd of each other
    // ----------------------------------------------------------------------------------------------------------------
    inline std::vector<std::pair<std::size_t, std::size_t>> ArcPairs(std::vector<Vec2> const& players, float yd)
    {
        std::vector<std::pair<std::size_t, std::size_t>> pairs;
        for (std::size_t i = 0; i < players.size(); ++i)
            for (std::size_t j = i + 1; j < players.size(); ++j)
                if (DungeonKit::Distance(players[i], players[j]) <= yd)
                    pairs.emplace_back(i, j);
        return pairs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Grounded Shaft (RV6, RV7)
    // ----------------------------------------------------------------------------------------------------------------
    // Who an arc strikes: the nearest player within `yd` of the Shaft (one index), else every player (SP RV6: "if
    // nobody is within 10 yd, the arc hits everyone for the same").
    inline std::vector<std::size_t> ShaftArcTargets(Vec2 shaft, std::vector<Vec2> const& players, float yd)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            float const d = DungeonKit::Distance(shaft, players[i]);
            if (d <= yd && (!best || d < bestD))
            {
                best = i;
                bestD = d;
            }
        }
        if (best)
            return { *best };
        std::vector<std::size_t> all(players.size());
        for (std::size_t i = 0; i < players.size(); ++i)
            all[i] = i;
        return all;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Shaft's throw (section 7 #26 (a)): a floor point up to 12 yd away on the open bearing nearest "away from the
    // Shaft". Each candidate bearing carries the floor it reaches (the engine's collision probe); the full throw on
    // the bearing nearest `away` wins, else the longest reach (ties to the nearer bearing). Candidates under `minYd`
    // never count.
    // ----------------------------------------------------------------------------------------------------------------
    struct ThrowCandidate
    {
        float bearing = 0.f;    // radians
        float reachYd = 0.f;    // floor reached along it, capped at the throw
    };

    inline float AngleBetween(float a, float b)
    {
        float const d = std::fmod(std::fabs(a - b), DungeonKit::kTwoPi);
        return d > DungeonKit::kPi ? DungeonKit::kTwoPi - d : d;
    }

    inline std::optional<std::size_t> PickThrow(float away, std::vector<ThrowCandidate> const& candidates,
        float wantYd, float minYd)
    {
        std::optional<std::size_t> full;
        std::optional<std::size_t> longest;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            ThrowCandidate const& c = candidates[i];
            if (c.reachYd < minYd)
                continue;
            float const off = AngleBetween(c.bearing, away);
            if (c.reachYd >= wantYd - 0.01f && (!full || off < AngleBetween(candidates[*full].bearing, away)))
                full = i;
            if (!longest || c.reachYd > candidates[*longest].reachYd + 0.01f
                || (std::fabs(c.reachYd - candidates[*longest].reachYd) <= 0.01f
                    && off < AngleBetween(candidates[*longest].bearing, away)))
                longest = i;
        }
        return full ? full : longest;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Clocks (rule 11: no beat starves another; a beat due during a pause or a cast keeps its own cadence)
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SP Build spec 462 and "Tuning starting points"; ruling 36; section 7 #25 A: the guesses as written;
    // rule 24)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // RV1 Wild Bolt: a 2.5 s cast at his target (InterruptFlags 0), first 0 to 1 s, then every 3 to 4 s while
        // nothing else is cast; the school rolled per cast among Arcane, Fire, Frost and Nature, rerolled off a locked
        // school. Normal: stock Lightning Bolt 15801 at level 39 (129 to 173); heroic 10% of the tank row.
        std::uint32_t constexpr kBoltCastMs = 2500;
        std::uint32_t constexpr kBoltFirstMinMs = 0;
        std::uint32_t constexpr kBoltFirstMaxMs = 1000;
        std::uint32_t constexpr kBoltEveryMinMs = 3000;
        std::uint32_t constexpr kBoltEveryMaxMs = 4000;
        std::uint32_t constexpr kBoltNormalMin = 129;
        std::uint32_t constexpr kBoltNormalMax = 173;
        float constexpr kBoltHeroicTankPct = 10.f;
        std::uint32_t constexpr kBoltRetryMs = 1000;    // a refused or locked bolt (rule 15)

        // RV2-RV4 Wild Surge: a 3 s bar (Physical, InterruptFlags 0: section 7 #9 A), first at 8 s, then every 18 s
        // (heroic 14 s); paused while the Grounded Shaft stands. The kinds register at the bar's start (L44).
        std::uint32_t constexpr kSurgeCastMs = 3000;
        static_assert(kSurgeCastMs >= kWarningFloorMs, "Wild Surge meets the warning floor");
        std::uint32_t constexpr kSurgeFirstMs = 8000;
        inline constexpr NH<std::uint32_t> kSurgeEveryMs{ 18000, 14000 };
        std::uint32_t constexpr kSurgeLostGraceMs = 1500;   // a bar gone with neither callback: let go after this
        std::uint32_t constexpr kBarRetryMs = 1000;         // a refused bar is retried (rule 15)
        // Blue, Arc Lattice: a 7 yd Spread; an arc per pair within 7 yd, to both, Weakened per arc.
        float constexpr kBlueYd = 7.f;
        inline constexpr NH<float> kBluePct{ 25.f, 40.f };
        // Gold, Rune Floor: a 4 yd circle under every player, placed at the bar's start; Weakened.
        float constexpr kGoldYd = 4.f;
        inline constexpr NH<float> kGoldPct{ 40.f, 45.f };
        std::uint32_t constexpr kRuneLookMs = 3500;
        // Red, Recoil: a 10 yd circle on him, the tank included; no Weakened (heroic over 50%); he takes 3% of his
        // own health.
        float constexpr kRedYd = 10.f;
        inline constexpr NH<float> kRedPct{ 40.f, 70.f };
        float constexpr kRedSelfPct = 3.f;
        std::uint32_t constexpr kArcBeamMs = 1500;      // the Blue beam's stalker life

        // RV5 Command the Shaft: a 3 s Shadow cast (kickable: the only Shadow cast he has), first at 17 s (heroic
        // 15 s), then every 18 s (heroic 14 s), halfway between surges; paused while the Shaft stands. Kicked:
        // Backfire, a frog for 6 s (no casting, +25% damage taken; the yell). Missed: Overcharged (the emote): the
        // next surge fires two colors (heroic all three, plus 25% Arcane to everyone at once). One at most.
        std::uint32_t constexpr kCommandCastMs = 3000;
        static_assert(kCommandCastMs >= kWarningFloorMs, "Command the Shaft meets the warning floor");
        inline constexpr NH<std::uint32_t> kCommandFirstMs{ 17000, 15000 };
        inline constexpr NH<std::uint32_t> kCommandEveryMs{ 18000, 14000 };
        std::uint8_t constexpr kCommandKickPriority = 2;
        std::uint32_t constexpr kBackfireMs = 6000;
        float constexpr kBackfireDamageTakenPct = 25.f;     // the aura's own number (revelosh.py)
        float constexpr kFrogDisplayScale = 3.5f;           // V: FROG_SCALE_RANGE (3, 4)
        float constexpr kOverchargedPulsePct = 25.f;        // heroic only

        // RV6 the Grounded Shaft: every 40 s, first at 30 s, on its own clock (never paused; it waits only for a bar
        // or a frog to end). He drives it into the floor 1.5 yd in front of him and is thrown 12 yd back (section 7
        // #26 (a)), stunned 3 s (scripted, rule 8), then walks back at half speed (about 10 s) and pulls it out.
        // Empty-handed from the throw to the pull: no casts, no melee, no target changes, +20% damage taken. Every
        // 2 s the Shaft arcs to the nearest player within 10 yd (else everyone): 10% / 15% Nature.
        std::uint32_t constexpr kShaftFirstMs = 30000;
        std::uint32_t constexpr kShaftEveryMs = 40000;
        float constexpr kShaftPlantAheadYd = 1.5f;
        float constexpr kThrowYd = 12.f;
        float constexpr kThrowMinYd = 3.f;              // a throw shorter than this is not a throw: he stays
        float constexpr kThrowSpeedXY = 15.f;
        float constexpr kThrowMinSpeedZ = 6.f;
        std::uint32_t constexpr kThrowBearings = 24;    // candidates every 15 degrees
        float constexpr kThrowWallMarginYd = 1.f;       // landed short of the wall the probe met
        std::uint32_t constexpr kThrowLandMs = 1500;    // the stun starts this long after the throw at the latest
        std::uint32_t constexpr kStunMs = 3000;
        float constexpr kWalkBackSpeed = 1.25f;         // yd/s: half his 2.5 walk
        std::uint32_t constexpr kWalkBackMaxMs = 12000; // then the Shaft is pulled where he stands (RB-4)
        float constexpr kPullOutYd = 2.5f;
        float constexpr kShaftSoakYd = 10.f;
        std::uint32_t constexpr kShaftArcEveryMs = 2000;
        static_assert(kShaftArcEveryMs >= kWarningFloorMs + 500, "RB-29: the arc cadence is warning + 0.5 s");
        std::uint32_t constexpr kShaftMaxMs = 22000;    // the Soak's own ceiling (the pull cancels it before)
        std::uint32_t constexpr kShaftDespawnMs = 30000;    // the Shaft unit's safety despawn
        inline constexpr NH<float> kShaftArcPct{ 10.f, 15.f };

        // RV7 Static (heroic): every arc's target gains a stack for 10 s, +50% Shaft arc damage taken per stack; the
        // Soak claims by the fewest stacks, capped at 3 (section 7 #24 A).
        float constexpr kStaticPctPerStack = 50.f;
        std::uint8_t constexpr kStaticClaimCap = 3;
        std::uint32_t constexpr kStaticStackLimit = 255;    // the client's counter (rule 25)

        // RV8 Wild Sparks (heroic): one per color fired, at the surge's end, at a floor point 5 to 12 yd from him,
        // live after a 2 s outline; they drift at random (2.5 yd/s legs of 4 to 10 yd) for the whole fight. 35% of
        // the spark's school and Weakened, every 1 s while touched. No cap (ruling 36); the ceiling is a safety net
        // (rule 44, logged once).
        float constexpr kSparkYd = 3.f;
        float constexpr kSparkPct = 35.f;
        std::uint32_t constexpr kSparkWarnMs = 2000;
        static_assert(kSparkWarnMs >= kWarningFloorMs, "a spark's outline meets the warning floor");
        std::uint32_t constexpr kSparkTickMs = 1000;
        std::uint32_t constexpr kSparkLifeMs = 900000;  // the fight (the cleanup ends it sooner)
        float constexpr kSparkSpawnMinYd = 5.f;
        float constexpr kSparkSpawnMaxYd = 12.f;
        float constexpr kSparkLegMinYd = 4.f;
        float constexpr kSparkLegMaxYd = 10.f;
        float constexpr kSparkSpeed = 2.5f;
        std::uint32_t constexpr kSparkCeiling = 64;
        std::uint32_t constexpr kSparkPollMs = 500;
        std::uint32_t constexpr kPointTries = 8;        // random floor points tried for a spawn or a leg
    }

    // Rule 44: a new spark is refused only by the technical ceiling.
    constexpr bool SparkCanSpawn(std::uint32_t live)
    {
        return live < Tune::kSparkCeiling;
    }

    // RV7: the arc's percent on a target already carrying `stacks` of Static (the stack this arc adds comes after).
    constexpr float ShaftArcPct(float basePct, std::uint32_t stacks)
    {
        return basePct * (1.f + Tune::kStaticPctPerStack / 100.f * static_cast<float>(stacks));
    }
}

#endif

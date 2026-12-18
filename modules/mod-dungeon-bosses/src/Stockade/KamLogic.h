/*
 * mod-dungeon-bosses, Stormwind Stockade D4: Kam Deepfury (1666), the pure, host-testable part (no engine headers;
 * tests/stockade_kam_test.cpp). The spell ids of kSpellsKam (216750-216809), the registry tags (the stockade-shapes
 * drill's Kam row 5 numbers 462-465, BM MechanicDrill.h kStkTag*, and Kam's own 4620-4628 for the rest), the text
 * groups, the three powder trails (gap 8, ruling 49; trail 2's bend round the east wall jog, s7 #30 f A), the tuning
 * (`namespace Tune`, handoff section 3.5 rule 24) and the rules a host test pins: the trail polylines and the 1 yd
 * point-to-segment bomb rule, the spark speed per heroic round and its technical floor (rule 48), the Singed
 * convention and the stamp percent, the keg blast and burning floor sets, the bomb count, the shield's front half, the
 * beat clocks (rule 11), and the heroic Singed schedule the designer asked about (G1 Q1).
 *
 * The KegSpark hostage trick (HostageTrickKegSpark.cpp, this WP's) reads its pure rules from here too: the trail a
 * spark walks to a keg (Kam's polyline, else a straight line for the hard mode's Sapper), the Singed convention
 * (`SingedApplies`: Singed is on when the spec's Singed stamp is above its plain stamp) and its tags.
 *
 * Build spec: docs/dungeons/stormwind-stockade-rework.md "## Kam Deepfury" (KD1-KD6, Build spec 1108), rulings 22-25,
 * 49; handoff section 3.5 D4 digest, rules 1-56 and the kick table (no kickable cast; Light the Trail InterruptFlags 0;
 * Singed not dispellable), sections 3.6, 3.8, 3.9 row 5, 3.10, s7 #27 A (kegs are creatures), #28 A (no Weakened on
 * the bombs or the heroic fire; the keg blast keeps it), #30 A, section 10. Health is StockadeRework.h Health: never
 * restated here.
 *
 * No stock code is mirrored: the stock unit ran SmartAI 1666 (Defensive Stance 7164, Shield Slam 8242, Improved
 * Blocking 3419; the S0 rev drops the rows). Shield Slam's damage and stun are slice copies (rule 16: 8242 is never
 * edited); Defensive Stance 7164 is cast as stock (cosmetic).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_KAM_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_KAM_LOGIC_H

#include "DungeonKitTrailLogic.h"
#include "StockadeRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace StockadeKam
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using StockadeRework::kSpellsKam;
    using StockadeRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (StockadeRework.h; ids.yaml reservation `stormwind_stockade`).
    inline constexpr StockadeRework::IdSlice kSpellSlice = kSpellsKam;

    // Declared in apps/dbc-tools source/npcs/stormwind_stockade/kam_deepfury.py (same ids;
    // lib/test_stormwind_stockade_kam.py pins each name to its offset).
    enum KamSpells : std::uint32_t
    {
        SPELL_LIGHT_THE_TRAIL       = kSpellSlice.first + 0,    // KD1: the 1.5 s cast bar (InterruptFlags 0)
        SPELL_MATCH_THROW           = kSpellSlice.first + 1,    // KD1: the match flung at a trail start (SV 3819)
        SPELL_SPARK                 = kSpellSlice.first + 2,    // KD1: the spark's State on the Powder Spark (SV 10141)
        SPELL_SPARK_STAMP           = kSpellSlice.first + 3,    // KD1: the stamper's burn, resolve copy (Fire)
        SPELL_SINGED                = kSpellSlice.first + 4,    // KD1 heroic: 30 s, not dispellable (SV 90026)
        SPELL_MATCH_FLASH           = kSpellSlice.first + 5,    // KD1 heroic: 15% to everyone, resolve copy (Fire)
        SPELL_KEG_BLAST             = kSpellSlice.first + 6,    // KD2: the 8 yd blast, resolve copy (Fire)
        SPELL_KEG_SHAKE             = kSpellSlice.first + 7,    // KD2: everyone at a blow, resolve copy (Fire)
        SPELL_KEG_BLAST_LOOK        = kSpellSlice.first + 8,    // KD2: the blast (SV 1463)
        SPELL_BURNING_FLOOR         = kSpellSlice.first + 9,    // KD2: the 5 yd half circle's tick, resolve copy (Fire)
        SPELL_BURNING_FLOOR_LOOK    = kSpellSlice.first + 10,   // KD2: the burning floor State on a stalker (SV 90651)
        SPELL_BOMB_THROW            = kSpellSlice.first + 11,   // KD3: the lob, a missile at the landing (SV 3819)
        SPELL_BOMB_HIT              = kSpellSlice.first + 12,   // KD3: the 3 yd landing, resolve copy (Fire)
        SPELL_BOMB_FIRE             = kSpellSlice.first + 13,   // KD3 heroic: the 6 s fire's tick, resolve copy (Fire)
        SPELL_BOMB_FIRE_LOOK        = kSpellSlice.first + 14,   // KD3 heroic: the fire State on a stalker (SV 90508)
        SPELL_SHIELD_UP             = kSpellSlice.first + 15,   // KD4: DUMMY on Kam, 6 s (SV 8024)
        SPELL_SHIELD_UP_FLASH       = kSpellSlice.first + 16,   // KD4: the raise (SV 3442)
        SPELL_SHIELD_SLAM           = kSpellSlice.first + 17,   // KD5: the tank's hit, resolve copy (Physical)
        SPELL_SHIELD_SLAM_STUN      = kSpellSlice.first + 18,   // KD5: the 2 s stun rider (SV 1103)
        SPELL_FUSE_ROPE             = kSpellSlice.first + 19,   // PT1: a rope segment, a State chain (SV 90958)
        // kSpellSlice.first + 20 .. kSpellSlice.last (216770-216809): spare
    };
    std::uint32_t constexpr kSpellCount = 20;
    static_assert(kSpellSlice.Contains(SPELL_LIGHT_THE_TRAIL) && kSpellSlice.Contains(SPELL_FUSE_ROPE),
        "Kam's spells sit in the slice");

    // Stock, cast as is (cosmetic, SP stock kit "Keep").
    std::uint32_t constexpr SPELL_DEFENSIVE_STANCE_STOCK = 7164;

    // Registry tags. 462-465 are the stockade-shapes drill's Kam row (BM MechanicDrill.h kStkTagSpark, kStkTagTrail,
    // kStkTagBomb, kStkTagLitSpark, WP-G1; change both together): a spark reaching its keg posts as the shake on
    // everyone (the group failure), 462 for a match-lit spark and 465 for a bomb-lit one. 4620-4628 are Kam's own
    // (not drilled).
    enum KamTags : std::uint32_t
    {
        TAG_SPARK           = 462,      // KD1/KD2: the shake of a match-lit spark that reached its keg (group)
        TAG_TRAIL           = 463,      // KD3 / F22: the trail strips, a persistent 2 yd white line, pct 0
        TAG_BOMB            = 464,      // KD3: the 3 yd bombs
        TAG_LIT_SPARK       = 465,      // KD3/KD2: the shake of a bomb-lit spark that reached its keg (group)
        TAG_SPARK_SOAK      = 4620,     // KD1: the spark's touch Soak (the kit's CrawlPickups, MissedSoak Never)
        TAG_KEG_BLAST       = 4621,     // KD2: the 8 yd blast at the keg, registered with the spark
        TAG_STAMP           = 4622,     // KD1: the stamper's burn
        TAG_BURNING_FLOOR   = 4623,     // KD2: the 5 yd half circle for the rest of the fight
        TAG_BOMB_FIRE       = 4624,     // KD3 heroic: the 6 s fire on a landing
        TAG_MATCH_FLASH     = 4625,     // KD1 heroic: 15% to everyone at each match
        TAG_SHIELD_FRONT    = 4626,     // KD4: the bots' persistent tank-exempt front half (no damage)
        TAG_SLAM            = 4627,     // KD5: the tank's Slam
        TAG_PARK            = 4628,     // the bots' tank holds him off the trails (no damage, no marker)
    };

    // The drill's names for the drilled tags (lib/test_stormwind_stockade_kam.py diffs them against MechanicDrill.h
    // when BM_SRC is set).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 4> kDrillTags{ {
        { TAG_SPARK, "kStkTagSpark" },
        { TAG_TRAIL, "kStkTagTrail" },
        { TAG_BOMB, "kStkTagBomb" },
        { TAG_LIT_SPARK, "kStkTagLitSpark" },
    } };

    // Texts (creature_text 1666, all new: rev_kam_deepfury_stormwind_stockade.sql).
    enum KamTexts : std::uint8_t
    {
        SAY_AGGRO           = 0,    // yell
        SAY_LIGHT           = 1,    // yell, KD1
        EMOTE_BOMB_LIGHTS   = 2,    // 41, KD3 lighting a trail
        EMOTE_SHIELD_UP     = 3,    // 41, KD4
        SAY_KEG_BLOWN       = 4,    // yell, KD2
    };

    // The guards' lines (SP Kam text lines 5 and 6) on the shared Captured Stockade Guard 301520, in Kam's band of its
    // groups (orchestrator ruling 2026-12-06: Targorr 10-19, Dextren 20-29, Kam 30-39, Hamhock 40-49, Bazil / D6H
    // 50-69), so one boss's rev never deletes another's rows. The guard says them (CreatureTextMgr on the guard).
    std::uint8_t constexpr kGuardTextBandFirst = 30;
    std::uint8_t constexpr kGuardTextBandLast = 39;
    enum KamGuardTexts : std::uint8_t
    {
        SAY_GUARD_FUSE      = 30,   // yell: the first spark toward his keg
        SAY_GUARD_FREED     = 31,   // say: Kam's death with guards alive
    };
    static_assert(SAY_GUARD_FUSE >= kGuardTextBandFirst && SAY_GUARD_FREED <= kGuardTextBandLast,
        "Kam's guard lines stay in his band of 301520");

    // `.dbtest stockade kam <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum KamActions : std::int32_t
    {
        ACTION_TEST_LIGHT       = 1,    // the next Light the Trail now (its count as the rules pick it)
        ACTION_TEST_LIGHT_ALL   = 2,    // every lightable trail now, no cast (the heroic round on any difficulty)
        ACTION_TEST_BOMBS       = 3,    // a bomb volley now
        ACTION_TEST_TRAIL_BOMB  = 4,    // one bomb on the middle of the first lightable trail (the 1 yd rule)
        ACTION_TEST_BLOW        = 5,    // a spark 0.5 yd from the first lightable keg (it blows after the floor)
        ACTION_TEST_SHIELD      = 6,    // Shield Up now
        ACTION_TEST_SLAM        = 7,    // the next Shield Slam now (its reach and bomb holds apply)
    };

    enum KamData : std::uint32_t
    {
        DATA_TEST_ENGAGED   = 1,
        DATA_TEST_LIT       = 2,    // the kegs with a spark running (bits)
        DATA_TEST_BLOWN     = 3,
        DATA_TEST_STAMPED   = 4,
        DATA_TEST_VOLLEYS   = 5,
        DATA_TEST_ROUND     = 6,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The room, the kegs and the trails (gap 8, ruling 49; NAVMESH 4; handoff section 3.5 D4, s7 #30 f A)
    // ----------------------------------------------------------------------------------------------------------------
    // Trail i runs from its start to keg i (StockadeRework.h kKamKegs[i]); guard i kneels 1.5 yd room-side of keg i
    // (kHostageSpots[HostageBit(kKamTrio, i)]).
    std::uint32_t constexpr kKamTrio = 2;           // StockadeRework.h kTrioNames[2] "kam"
    std::size_t constexpr kKegCount = 3;
    std::uint8_t constexpr kAllKegs = 0x7;

    constexpr std::uint8_t KegBit(std::size_t i)
    {
        return static_cast<std::uint8_t>(1u << i);
    }

    constexpr std::uint32_t CountOf(std::uint8_t mask)
    {
        std::uint32_t n = 0;
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (mask & KegBit(i))
                ++n;
        return n;
    }

    // Trail 2 runs 1.25 yd off the mesh at (144.5, -79.6) where the east wall jogs in (NAVMESH 4): it bends once on the
    // floor side (+y, west), 1.7 yd in from that point (0.45 yd inside the mesh edge), and passes prop B's corner
    // (145.8, -77.8) 0.8 yd off. 14.04 + 8.77 = 22.81 yd (the straight line was 22.6).
    inline constexpr Vec2 kTrail2Bend{ 144.5f, -77.9f };

    struct Trail
    {
        std::array<Vec2, 3> pts;
        std::size_t count;

        std::span<Vec2 const> Points() const { return { pts.data(), count }; }
        Vec2 Start() const { return pts[0]; }
        Vec2 End() const { return pts[count - 1]; }
    };

    inline constexpr std::array<Trail, kKegCount> kTrails{ {
        { { { { 134.575f, -69.795f }, { 154.842f, -73.644f }, {} } }, 2 },
        { { { { 131.035f, -73.908f }, kTrail2Bend, { 151.804f, -82.756f } } }, 3 },
        { { { { 138.838f, -62.528f }, { 156.675f, -66.518f }, {} } }, 2 },
    } };

    // The floor z of every trail point and keg (gap 8: z -34.856 for all six).
    float constexpr kTrailZ = -34.856f;

    inline Vec2 KegXY(std::size_t i)
    {
        return StockadeRework::kKamKegs[i].XY();
    }

    // The keg's facing (into the room: kegs 1 and 3 on the north wall face south, keg 2 on the east wall faces west):
    // the burning floor's half circle opens this way.
    inline float KegFacing(std::size_t i)
    {
        return StockadeRework::kKamKegs[i].o;
    }

    // The bots' tank holds Kam here (a tank-only Park, no marker): between trails 1 and 3, 3.8 yd from each, 2.7 yd
    // outside prop A, 4.6 yd from his spawn (which sits 0.52 yd off trail 1, so a bomb at the tank there lights it).
    inline constexpr Vec2 kParkSpot{ 143.0f, -67.4f };
    float constexpr kParkYd = 2.f;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SP Build spec 1108 and "Tuning starting points"; rule 24; s7 #28 A; s7 #30 c A: as written)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // KD1 Light the Trail: first at 12 s, then every 25 s (heroic every 20 s, every living trail at once). A
        // 1.5 s cast with the yell, then the match lands on the trail's start and a spark runs it to the keg in 8 s
        // (heroic 1 s faster per round: 8, 7, 6, 5, 4, 3 ...). One player touching the spark (2 yd) stamps it: 15%
        // Fire (heroic 20%, 60% when Singed; Singed 30 s), no Weakened (a done job).
        std::uint32_t constexpr kLightFirstMs = 12000;
        inline constexpr NH<std::uint32_t> kLightEveryMs{ 25000, 20000 };
        std::uint32_t constexpr kLightCastMs = 1500;
        static_assert(kLightCastMs >= kWarningFloorMs, "the match's cast meets the warning floor");
        std::uint32_t constexpr kCastRetryMs = 1000;    // rule 15: a refused bar retries in 1 s
        std::uint32_t constexpr kSparkMs = 8000;
        std::uint32_t constexpr kSparkStepMs = 1000;    // heroic: each round 1 s faster (SP: no floor)
        // Rule 48: the technical ceiling of the uncapped heroic speed-up, logged when reached (never a design cap). At
        // 1 s a spark runs 18 to 23 yd/s; the round that reaches it is the eighth (152 s), past the 100 s fight.
        std::uint32_t constexpr kSparkFloorMs = 1000;
        float constexpr kSparkTouchYd = 2.f;            // the stamp (G1: reaches the strip's middle from beside it)
        float constexpr kSparkZBandYd = 6.f;
        inline constexpr NH<float> kStampPct{ 15.f, 20.f };
        float constexpr kSingedStampPct = 60.f;         // heroic: the stamper already Singed
        std::uint32_t constexpr kSingedMs = 30000;
        float constexpr kMatchFlashPct = 15.f;          // heroic: each match, everyone (the group damage floor)
        // A spark that would reach its keg under the warning floor (a bomb lighting next to a keg) lies still first for
        // the difference (rule 24); the blast's warning is the wait and the run plus this margin (the kit polls the
        // spark every 250 ms), and the spark's life is the same.
        std::uint32_t constexpr kMinSparkWarnMs = kWarningFloorMs + 500;
        std::uint32_t constexpr kBlastMarginMs = 500;
        // A player who stamped a spark cannot stamp another this long (the kit's retakeGap): heroic's three sparks
        // need three stampers, and a bot crossing a second spark on the way to its own leaves it to its claimer.
        std::uint32_t constexpr kRetakeMs = 4000;
        std::uint32_t constexpr kHoldGapMs = 1000;      // every living trail already burns: try again this soon

        // KD2 Keg blast: the spark reaches its keg: 40% (heroic 60%) and Weakened within 8 yd, 10% (heroic 25%) to
        // everyone, the guard dies; then a 5 yd half circle against the wall burns for the fight, 10% (heroic 15%)
        // every 2 s, no Weakened (lingering). Each blown keg adds a bomb to every volley.
        float constexpr kBlastYd = 8.f;
        inline constexpr NH<float> kBlastPct{ 40.f, 60.f };
        bool constexpr kBlastWeakened = true;           // s7 #28 A: a single aimed hit keeps it
        inline constexpr NH<float> kShakePct{ 10.f, 25.f };
        float constexpr kFloorYd = 5.f;
        float constexpr kFloorDeg = 180.f;
        inline constexpr NH<float> kFloorPct{ 10.f, 15.f };
        std::uint32_t constexpr kFloorTickMs = 2000;
        std::uint32_t constexpr kFloorLifeMs = 900000;  // the fight (the cleanup or his death ends it sooner)
        // The floor look (SV 90651) stands on a stalker at the half circle's area centroid (4r / 3pi = 2.1 yd out).
        float constexpr kFloorLookAheadYd = 2.12f;
        float constexpr kKegScale = 0.55f;              // _visuals.py KEG_SCALE_RANGE (CDI 90875): 1.5 yd
        float constexpr kBrokenKegScale = 0.4f;         // _visuals.py KEG_BROKEN_SCALE (CDI 90876)
        std::uint32_t constexpr kBrokenKegDisplay = 90876;  // _visuals.py DISPLAY_KEG_BROKEN

        // KD3 Dark Iron Bombs: first at 5 s, every 5 s (heroic first at 3 s, every 3 s); one bomb (heroic two) plus
        // one per blown keg, each at a different random player in the room (the tank included, never a stunned one,
        // an unmarked one first: rule 46), a 3 yd circle landing in 1.5 s: 30% (heroic 40%) Fire, no Weakened (s7 #28
        // A). Heroic: the landing burns 6 s, 15% every 2 s (no Weakened). A landing within 1 yd of a trail lights a
        // spark there (ruling 49, point-to-segment).
        inline constexpr NH<std::uint32_t> kBombFirstMs{ 5000, 3000 };
        inline constexpr NH<std::uint32_t> kBombEveryMs{ 5000, 3000 };
        inline constexpr NH<std::uint32_t> kBombBase{ 1, 2 };
        float constexpr kBombYd = 3.f;
        std::uint32_t constexpr kBombFlightMs = 1500;
        static_assert(kBombFlightMs >= kWarningFloorMs, "the bombs' flight meets the warning floor");
        // RF-CF m-5, Designer question 1 (option b): a trail just saved by a stamp is safe from a bomb relight this
        // long, for humans and bots alike (a bomb thrown at a player on the burning trail, the stamper too, lands
        // after the stamp). The bomb's flight plus a second for the re-bound strip to move the stamper off. A match
        // still lights it (the grace is bombs only).
        std::uint32_t constexpr kStampGraceMs = 2500;
        static_assert(kStampGraceMs >= kBombFlightMs + 1000, "the stamp grace covers a bomb thrown just before it");
        inline constexpr NH<float> kBombPct{ 30.f, 40.f };
        bool constexpr kBombWeakened = false;           // s7 #28 A
        float constexpr kBombLightsYd = 1.f;            // ruling 49
        std::uint32_t constexpr kBombFireMs = 6000;
        std::uint32_t constexpr kBombFireTickMs = 2000;
        float constexpr kBombFirePct = 15.f;
        float constexpr kBombMissileSpeed = 15.f;       // yd/s: the lob leaves so it lands with the circle
        std::uint32_t constexpr kBombStalkerMs = 3000;
        // Rule 48: the uncapped count (base + blown: at most 4 normal, 5 heroic) is limited only by the players in the
        // room (each bomb at a different player); the script logs when the players cap it.

        // KD4 Shield Up: first at 20 s, every 20 s, 6 s: every hit from his front half is blocked (the script zeroes
        // it); the bots' persistent tank-exempt 180 degree Frontal (no damage) sends them behind him.
        std::uint32_t constexpr kShieldFirstMs = 20000;
        std::uint32_t constexpr kShieldEveryMs = 20000;
        std::uint32_t constexpr kShieldMs = 6000;
        float constexpr kShieldArcDeg = 180.f;
        float constexpr kShieldFrontYd = 40.f;          // the whole room in front of him (ranged too)
        std::uint32_t constexpr kShieldFrontTickMs = 1000;
        std::uint32_t constexpr kShieldFrontWarnMs = 250;   // no damage: the warning only orders the bots' move

        // KD5 Shield Slam: first at 6 s, every 12 s: 15% (heroic 25%) of the tank row, Physical, and a 2 s stun.
        std::uint32_t constexpr kSlamFirstMs = 6000;
        std::uint32_t constexpr kSlamEveryMs = 12000;
        inline constexpr NH<float> kSlamPct{ 15.f, 25.f };
        std::uint32_t constexpr kSlamStunMs = 2000;
        // R-1-B M-1 (KD3 "never a stunned player", rule 46): the stun lands on the registry's next tick, so a volley in
        // the Slam's own tick would still see its victim unstunned. The victim stays out of the volleys for the stun
        // and this margin, and the Slam holds (kCastRetryMs, its cadence kept) while a bomb is in the air on him.
        std::uint32_t constexpr kSlamGuardMarginMs = 250;
        std::uint32_t constexpr kSlamBombGuardMs = kSlamStunMs + kSlamGuardMarginMs;

        // The trail strips (F22): a persistent white 2 yd line on every trail for the fight, a tick a second, no
        // damage, every player while the trail is lightable (StripBinds: a burning trail's strip binds nobody, so the
        // stamper stands on it; beside it the bots' margins leave no spot inside the touch, ClaimClearsStrip).
        float constexpr kTrailWidthYd = 2.f;
        std::uint32_t constexpr kTrailTickMs = 1000;
        std::uint32_t constexpr kTrailLifeMs = 900000;
        // The bots' region margin (BM BossMechanics.Bots.SafetyMarginYd, default 0.75): a bot plans its claim spot this
        // far inside the claim and its spots this far outside a zone (ClaimClearsStrip).
        float constexpr kBotMarginYd = 0.75f;

        // The bots' park (re-registered before it ends) and the kegs' watch (out of combat too: room dressing).
        std::uint32_t constexpr kParkMs = 120000;
        std::uint32_t constexpr kParkRenewMs = 110000;
        std::uint32_t constexpr kKegWatchMs = 2000;

        // PT1 the fuse rope: a segment end within this of the spark counts as reached (float noise on a vertex).
        float constexpr kRopeEpsYd = 0.05f;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11: no beat starves another; a beat due during a hold keeps its cadence.
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // KD1: a spark's run from start to keg in the round (0-based) of the lighting. Normal: always 8 s. Heroic: 1 s less
    // per round, never under the technical floor (rule 48: the script logs when it is reached).
    constexpr std::uint32_t SparkMs(bool heroic, std::uint32_t round)
    {
        if (!heroic)
            return Tune::kSparkMs;
        std::uint32_t const cut = round * Tune::kSparkStepMs;
        return cut + Tune::kSparkFloorMs >= Tune::kSparkMs ? Tune::kSparkFloorMs : Tune::kSparkMs - cut;
    }

    constexpr bool SparkAtFloor(bool heroic, std::uint32_t round)
    {
        return heroic && round * Tune::kSparkStepMs + Tune::kSparkFloorMs >= Tune::kSparkMs;
    }

    // KD1: the trail of the keg at `kegAt` (within 0.5 yd), or kKegCount when it is not one of Kam's (the Sapper's).
    inline std::size_t TrailOfKeg(Vec2 kegAt)
    {
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (DungeonKit::Distance(kTrails[i].End(), kegAt) <= 0.5f)
                return i;
        return kKegCount;
    }

    // KD1: the polyline a spark walks to `kegAt`: the whole of Kam's trail for one of his kegs (the spark joins it at
    // the segment nearest `from`), else the straight line from `from` (the hard mode's Sapper).
    inline std::vector<Vec2> TrailPolyline(Vec2 kegAt, Vec2 from)
    {
        std::size_t const i = TrailOfKeg(kegAt);
        if (i < kKegCount)
        {
            std::span<Vec2 const> const pts = kTrails[i].Points();
            return { pts.begin(), pts.end() };
        }
        return { from, kegAt };
    }

    // KD1: what is left to walk from `from` (projected on the polyline) to its end.
    inline float RemainingYd(std::span<Vec2 const> pts, Vec2 from)
    {
        return std::max(0.f, DungeonKit::TrailLength(pts) - DungeonKit::NearestOnTrail(pts, from).along);
    }

    // KD1: the run in ms for `remainingYd` at the speed that walks the whole polyline (`wholeYd`) in `sparkMs`.
    inline std::uint32_t SparkRunMs(float wholeYd, float remainingYd, std::uint32_t sparkMs)
    {
        float const speed = DungeonKit::TrailSpeedFor(wholeYd, sparkMs);
        return speed > 0.f ? static_cast<std::uint32_t>(std::lround(remainingYd / speed * 1000.f)) : 0u;
    }

    // Rule 24: a run under the floor (a bomb lit next to a keg) lies still first for the difference.
    constexpr std::uint32_t SparkWaitMs(std::uint32_t runMs)
    {
        return runMs < Tune::kMinSparkWarnMs ? Tune::kMinSparkWarnMs - runMs : 0u;
    }

    // KD2: the blast's warning (and the spark's life): the wait, the run and the margin.
    constexpr std::uint32_t BlastWarnMs(std::uint32_t runMs)
    {
        return SparkWaitMs(runMs) + runMs + Tune::kBlastMarginMs;
    }

    // F22 and the stamp (CLEAR1 DIAG Q4): can a bot stand in its stamp claim (the touch less the margin, round the
    // spark on the trail's middle) and still keep off a binding strip (half its width plus the margin)?
    constexpr bool ClaimClearsStrip(float touchYd, float widthYd, float marginYd)
    {
        return touchYd - marginYd > widthYd * 0.5f + marginYd;
    }

    // A trail's strip keeps the players off it (binds) only while a bomb could light it: not while its own spark runs
    // (a burning trail is not lightable), so the stamper may stand on it. PT1: the strip no longer draws (the rope is
    // the trail's look); it is the bots' shape only.
    constexpr bool StripBinds(bool lit)
    {
        return !lit;
    }

    // PT1 (user 2026-12-18): the fuse rope. A Chain Anchor stands at every trail point and holds the rope from the one
    // before it, so a trail of n points is n - 1 segments (bit s: points s to s + 1).
    constexpr std::uint8_t RopeSegmentsMask(std::size_t points)
    {
        return points > 1 && points <= 8 ? std::uint8_t((1u << (points - 1)) - 1u) : std::uint8_t(0);
    }

    // PT1: the segments a spark lit `fromAlong` yd along `pts` has burned `elapsedMs` after its lighting, from the
    // spark's own clock (it lies still SparkWaitMs, then runs at the speed that walks the whole trail in `sparkMs`). A
    // segment burns once the spark passes its far end; one wholly behind the lighting spot never burns (a bomb lit
    // mid-trail leaves the start's rope). Look only: the trick's spark is the rule.
    inline std::uint8_t BurnedSegments(std::span<Vec2 const> pts, float fromAlong, std::uint32_t sparkMs,
        std::uint32_t elapsedMs)
    {
        float const whole = DungeonKit::TrailLength(pts);
        float const remaining = std::max(0.f, whole - fromAlong);
        std::uint32_t const waitMs = SparkWaitMs(SparkRunMs(whole, remaining, sparkMs));
        float const speed = DungeonKit::TrailSpeedFor(whole, sparkMs);
        float const at = fromAlong + (elapsedMs > waitMs ? speed * float(elapsedMs - waitMs) / 1000.f : 0.f);
        std::uint8_t mask = 0;
        float end = 0.f;
        for (std::size_t s = 0; s + 1 < pts.size() && s < 8; ++s)
        {
            end += DungeonKit::Distance(pts[s], pts[s + 1]);
            if (end > fromAlong + Tune::kRopeEpsYd && at + Tune::kRopeEpsYd >= end)
                mask = std::uint8_t(mask | (1u << s));
        }
        return mask;
    }

    // RF-CF m-5 (option b): is a trail stamped at `savedAt` (the fight clock; 0: not stamped this pull, the first
    // stamp comes 12 s in at the earliest) still inside its stamp grace at `now`?
    constexpr bool InStampGrace(std::uint32_t savedAt, std::uint32_t now)
    {
        return savedAt != 0 && now >= savedAt && now - savedAt < Tune::kStampGraceMs;
    }

    // KD3 with m-5: the trails a bomb landing may light are the lightable ones outside their stamp grace.
    constexpr std::uint8_t BombLightableMask(std::uint8_t lightable, std::uint8_t grace)
    {
        return std::uint8_t(lightable & ~grace & kAllKegs);
    }

    // KD3: a spark lit by a bomb starts away from its trail's start (more than 1 yd along it).
    inline bool LitMidTrail(std::span<Vec2 const> pts, Vec2 from)
    {
        return !pts.empty() && DungeonKit::NearestOnTrail(pts, from).along > 1.f;
    }

    // KD3 (ruling 49): the trail a landing at `p` lights, among the trails in `lightable` (a living guard, its keg not
    // blown, no spark on it): the nearest within 1 yd (point to segment), else kKegCount.
    inline std::size_t TrailLitByLanding(Vec2 p, std::uint8_t lightable)
    {
        std::size_t best = kKegCount;
        float bestYd = Tune::kBombLightsYd;
        for (std::size_t i = 0; i < kKegCount; ++i)
        {
            if (!(lightable & KegBit(i)))
                continue;
            float const d = DungeonKit::NearestOnTrail(kTrails[i].Points(), p).distance;
            if (d <= bestYd)
            {
                best = i;
                bestYd = d;
            }
        }
        return best;
    }

    // KD3: where the bomb-lit spark starts: the landing's foot on the trail.
    inline Vec2 LandingFoot(std::size_t i, Vec2 p)
    {
        std::span<Vec2 const> const pts = kTrails[i].Points();
        return DungeonKit::PointAlong(pts, DungeonKit::NearestOnTrail(pts, p).along);
    }

    // KD1 (normal): the keg a Light aims at, drawn by `roll` among the lightable ones; kKegCount when none.
    constexpr std::size_t PickLightKeg(std::uint8_t lightable, std::uint32_t roll)
    {
        std::uint32_t const n = CountOf(lightable);
        if (!n)
            return kKegCount;
        std::uint32_t k = roll % n;
        for (std::size_t i = 0; i < kKegCount; ++i)
            if (lightable & KegBit(i))
            {
                if (!k)
                    return i;
                --k;
            }
        return kKegCount;
    }

    // KD1: the kegs a Light aims at: heroic every lightable one, normal one of them.
    inline std::vector<std::size_t> LightPicks(bool heroic, std::uint8_t lightable, std::uint32_t roll)
    {
        std::vector<std::size_t> out;
        if (heroic)
        {
            for (std::size_t i = 0; i < kKegCount; ++i)
                if (lightable & KegBit(i))
                    out.push_back(i);
        }
        else if (std::size_t const i = PickLightKeg(lightable, roll); i < kKegCount)
            out.push_back(i);
        return out;
    }

    // KD1: the Singed convention of the KegSpark trick: Singed is on (a stamp applies it, a Singed stamper takes the
    // Singed percent, the bots claim the least Singed first) when the spec's Singed stamp is above its plain stamp
    // (Kam's heroic 20 / 60); equal (Kam's normal 15 / 15) means no Singed.
    constexpr bool SingedApplies(float stampPct, float singedStampPct)
    {
        return singedStampPct > stampPct;
    }

    constexpr float StampPct(float stampPct, float singedStampPct, bool stamperSinged)
    {
        return stamperSinged && SingedApplies(stampPct, singedStampPct) ? singedStampPct : stampPct;
    }

    // KD3: the bombs of a volley: the base plus one per blown keg, one per player in the room at most.
    constexpr std::uint32_t BombCount(bool heroic, std::uint8_t blownMask, std::uint32_t players)
    {
        return std::min(Tune::kBombBase(heroic) + CountOf(blownMask), players);
    }

    // KD5 (R-1-B M-1 and m-2): why a due Slam waits (kCastRetryMs, the cadence kept): its victim out of melee reach
    // (a melee ability: a tank away stamping is not stunned from across the room), or a bomb in the air on him (a
    // fresh stun would pin him under it).
    enum class SlamHold : std::uint8_t
    {
        None,
        OutOfReach,
        BombInAir,
    };

    constexpr SlamHold SlamHoldFor(bool inMeleeReach, bool bombInAirOnVictim)
    {
        if (!inMeleeReach)
            return SlamHold::OutOfReach;
        return bombInAirOnVictim ? SlamHold::BombInAir : SlamHold::None;
    }

    constexpr char const* SlamHoldName(SlamHold hold)
    {
        switch (hold)
        {
            case SlamHold::OutOfReach:
                return "out-of-reach";
            case SlamHold::BombInAir:
                return "bomb-in-air";
            default:
                return "none";
        }
    }

    // KD3 (R-1-B M-1): the Slam's victim is no bomb target until `guardUntil` (the Slam plus kSlamBombGuardMs).
    constexpr bool BombSkipsSlamVictim(std::uint32_t now, std::uint32_t guardUntil)
    {
        return now < guardUntil;
    }

    // KD3 / KD5 (R-1-B M-1): the two beats on one tank, in his tick order (the landings, the Slam, the volley), with
    // the worst case of a bomb on the tank at every volley he is eligible for. `guarded` runs the rules above; without
    // them the tank is skipped only once the stun is on him (the old build: the stun lands a tick after the Slam). A
    // clash is a bomb whose flight overlaps a stun (thrown before the stun ends, landing after it starts): a hit the
    // tank cannot step out of.
    struct SlamBombSim
    {
        std::uint32_t slams = 0;
        std::uint32_t volleysOnTank = 0;
        std::uint32_t clashes = 0;
    };

    inline SlamBombSim SimulateSlamBombs(bool heroic, bool guarded, std::uint32_t fightMs, std::uint32_t tickMs)
    {
        struct Flight
        {
            std::uint32_t thrownAt;
            std::uint32_t landAt;
        };
        SlamBombSim out;
        std::vector<Flight> flights;    // every bomb on the tank
        std::vector<std::uint32_t> stuns;
        std::uint32_t slamAt = Tune::kSlamFirstMs;
        std::uint32_t bombAt = Tune::kBombFirstMs(heroic);
        std::uint32_t holdUntil = 0;
        std::uint32_t guardUntil = 0;
        for (std::uint32_t now = tickMs; tickMs && now <= fightMs; now += tickMs)
        {
            bool inAir = false;
            for (Flight const& f : flights)
                if (f.landAt > now)
                    inAir = true;
            if (now >= slamAt && now >= holdUntil)
            {
                if (guarded && SlamHoldFor(true, inAir) != SlamHold::None)
                    holdUntil = now + Tune::kCastRetryMs;
                else
                {
                    slamAt = NextDue(slamAt, Tune::kSlamEveryMs, now);
                    stuns.push_back(now);
                    guardUntil = now + Tune::kSlamBombGuardMs;
                    ++out.slams;
                }
            }
            if (now >= bombAt)
            {
                bool skip = false;
                if (guarded)
                    skip = BombSkipsSlamVictim(now, guardUntil);
                else
                    for (std::uint32_t s : stuns)
                        if (now > s && now < s + Tune::kSlamStunMs)
                            skip = true;
                if (!skip)
                {
                    flights.push_back({ now, now + Tune::kBombFlightMs });
                    ++out.volleysOnTank;
                }
                bombAt = NextDue(bombAt, Tune::kBombEveryMs(heroic), now);
            }
        }
        for (Flight const& f : flights)
            for (std::uint32_t s : stuns)
                if (f.thrownAt < s + Tune::kSlamStunMs && f.landAt > s)
                    ++out.clashes;
        return out;
    }

    // KD3: the lob leaves this long after the throw so it lands with the circle (a far one leaves at once).
    inline std::uint32_t ThrowDelayMs(float distYd)
    {
        float const flight = distYd / Tune::kBombMissileSpeed * 1000.f;
        return flight >= static_cast<float>(Tune::kBombFlightMs) ? 0u
            : static_cast<std::uint32_t>(std::lround(static_cast<float>(Tune::kBombFlightMs) - flight));
    }

    // KD2: inside keg i's 8 yd blast / its 5 yd burning half circle (the hit sets the registry shapes judge).
    inline bool InBlast(std::size_t i, Vec2 p)
    {
        return DungeonKit::Distance(KegXY(i), p) <= Tune::kBlastYd;
    }

    inline bool InBurningFloor(std::size_t i, Vec2 p)
    {
        return DungeonKit::InFrontalCone(KegXY(i), KegFacing(i), p, Tune::kFloorDeg, Tune::kFloorYd);
    }

    // KD4: a hit from `attacker` is blocked while the shield is up when it comes from his front half (the engine's
    // HasInArc(pi), the half circle the bots' Frontal draws).
    inline bool ShieldBlocks(Vec2 boss, float facing, Vec2 attacker)
    {
        return DungeonKit::InFrontalCone(boss, facing, attacker, Tune::kShieldArcDeg, 1.0e6f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The heroic Singed schedule (G1 Q1, the open designer question; nothing here tunes it): `players` stampers, a
    // match every `everyMs` from kLightFirstMs lighting `sparks` trails, each stamp Singed for `singedMs`; a round's
    // stamps go to the unsinged players first (the bots' claim order), then to the earliest-clearing Singed ones.
    // Stamps land `stampAfterMs` after the match. Returns, per round, how many stamps were taken Singed (60% stamps).
    // ----------------------------------------------------------------------------------------------------------------
    inline std::vector<std::uint32_t> SingedStampsPerRound(std::uint32_t players, std::uint32_t sparks,
        std::uint32_t rounds, std::uint32_t everyMs, std::uint32_t singedMs, std::uint32_t stampAfterMs)
    {
        std::vector<std::uint32_t> out;
        std::vector<std::uint32_t> clearAt(players, 0);     // Singed until (fight ms; 0 = never stamped)
        for (std::uint32_t r = 0; r < rounds; ++r)
        {
            std::uint32_t const at = Tune::kLightFirstMs + r * everyMs + stampAfterMs;
            std::vector<std::uint32_t> order(players);
            for (std::uint32_t p = 0; p < players; ++p)
                order[p] = p;
            std::stable_sort(order.begin(), order.end(), [&](std::uint32_t a, std::uint32_t b)
            {
                bool const sa = clearAt[a] > at;
                bool const sb = clearAt[b] > at;
                if (sa != sb)
                    return !sa;
                return clearAt[a] < clearAt[b];
            });
            std::uint32_t singed = 0;
            for (std::uint32_t s = 0; s < sparks && s < players; ++s)
            {
                std::uint32_t const p = order[s];
                if (clearAt[p] > at)
                    ++singed;
                clearAt[p] = at + singedMs;
            }
            out.push_back(singed);
        }
        return out;
    }
}

#endif

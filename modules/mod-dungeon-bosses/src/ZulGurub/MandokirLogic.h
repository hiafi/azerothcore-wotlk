/*
 * mod-dungeon-bosses, Zul'Gurub D6: Bloodlord Mandokir (11382), the pure, host-testable part (no engine headers;
 * tests/zg_mandokir_test.cpp). WP-D6 owns this file: the spell ids of its slice, its creatures, its texts, its registry
 * tags, the room's spots (NAVMESH 6 and the D6 navmesh reads), every number of the fight (rule 12) and the rules the
 * engine side calls: the experience bar (time, hits, deaths, broken Gazes, Tributes), the levels and what each one
 * teaches, the growth of every percent, the counts, the spirits' order and the beat grid.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## Bloodlord Mandokir" (MK1-MK14, Tuning starting points, Heroic,
 * rulings 109-113); HANDOFF section 3.7.6, sections 3.5 rules 1-40, 3.6, 3.8, 7 #19 A, #25 A as amended by KT-R (the
 * Spirit of Redemption look by display, never shapeshift form 32 nor aura 176), Df-18, Df-19 and section 10. No hard
 * mode (ruling 4).
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_MANDOKIR_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_MANDOKIR_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace ZgMandokir
{
    using ZulGurubRework::IdRange;
    using ZulGurubRework::Point3;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_MANDOKIR;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_MANDOKIR;
    char constexpr kKey[] = "mandokir";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsMandokir;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesMandokir;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/mandokir.py declares the same ids; its test pins them) ----
    enum Spells : std::uint32_t
    {
        SPELL_LEVEL             = kSpellSlice.first + 0,    // MK1 his level: +10% damage done a stack (normal)
        SPELL_LEVEL_HEROIC      = kSpellSlice.first + 1,    // MK1 ... +15% a stack (heroic)
        SPELL_LEVEL_SIZE        = kSpellSlice.first + 2,    // MK1 +10% size a stack (capped, rule 26)
        SPELL_DING              = kSpellSlice.first + 3,    // MK2 the level-up burst on him (Level Up 24312's SV 7265)
        SPELL_DING_HIT          = kSpellSlice.first + 4,    // MK2 20% (grown) to everyone fighting
        SPELL_SHOUT             = kSpellSlice.first + 5,    // MK9 Warlord's Shout, the look on him (SV 246)
        SPELL_SHOUT_HIT         = kSpellSlice.first + 6,    // MK9 15% (H 20%), grown, to everyone fighting
        SPELL_GAZE_CAST         = kSpellSlice.first + 7,    // MK5 the 2 s bar (not interruptible)
        SPELL_GAZE              = kSpellSlice.first + 8,    // MK5 the watched player's eyes (SV 7266), 9 s
        SPELL_GUILLOTINE        = kSpellSlice.first + 9,    // MK5 80% (grown) on a watched player who acted
        SPELL_WHIRLWIND_WINDUP  = kSpellSlice.first + 10,   // MK6 the 1.5 s bar
        SPELL_WHIRLWIND_SPIN    = kSpellSlice.first + 11,   // MK6 the spin on him (SV 8377) and his root, 4 s
        SPELL_WHIRLWIND_HIT     = kSpellSlice.first + 12,   // MK6 the circle's tick: resolve copy, Physical
        SPELL_CHARGE_HIT        = kSpellSlice.first + 13,   // MK7 the lane: resolve copy, Physical
        SPELL_CHARGE_LOOK       = kSpellSlice.first + 14,   // MK7 the charge (SV 3783) on him
        SPELL_KNOCKDOWN         = kSpellSlice.first + 15,   // MK7 the lane's 2 s knockdown (rider)
        SPELL_EXECUTE_MARK      = kSpellSlice.first + 16,   // MK8 the 4 s mark (SV 3239)
        SPELL_EXECUTE           = kSpellSlice.first + 17,   // MK8 the killing leap's look (SV 250); the kill is script
        SPELL_ENRAGE            = kSpellSlice.first + 18,   // MK3 level 8 on normal: +300% damage done
        SPELL_FRENZY            = kSpellSlice.first + 19,   // MK11 Ohgan died: Frenzy 24318 for 20 s
        SPELL_LEAP_HIT          = kSpellSlice.first + 20,   // MK12 Raptor's Leap: resolve copy, Physical
        SPELL_LEAP_BLEED        = kSpellSlice.first + 21,   // MK12 (H) the Bloodseeker's bleed (rider)
        SPELL_LEAP_LOOK         = kSpellSlice.first + 22,   // MK12 Ohgan's leap look (SV 29)
        SPELL_GHOST             = kSpellSlice.first + 23,   // MK14 (H) the ghost state (never form 32 nor aura 176)
        SPELL_GHOST_STUN        = kSpellSlice.first + 24,   // MK14 (H) an evil spirit's touch: 3 s stun
        SPELL_REVIVE_LOOK       = kSpellSlice.first + 25,   // MK4 the spirit's Revive look on the raised (SV 41)
        SPELL_SPIRIT_SPENT      = kSpellSlice.first + 26,   // MK4 the spent spirit's puff (SV 4490)
        SPELL_BEHEAD            = kSpellSlice.first + 27,   // MK13 (H) a Tribute beheaded (SV 250 look)
        SPELL_EVIL_SPIRIT_LOOK  = kSpellSlice.first + 28,   // MK14 (H) the evil spirits' red ghost aura (SV 90901)
    };
    std::uint32_t constexpr kSpellCount = 29;
    // Stock spells kept as they are (rule 22: the spec rescales none of them).
    std::uint32_t constexpr kStockMortalStrike = 16856;     // MK10
    std::uint32_t constexpr kStockSunderArmor = 24317;      // MK11 Ohgan
    std::uint32_t constexpr kStockThrash = 3391;            // MK11 Ohgan
    std::uint32_t constexpr kStockSummonPlayer = 25104;     // a player he cannot reach

    // ---- creatures (mandokir.py; flat health set by script, the same template on both difficulties) ----
    enum Creatures : std::uint32_t
    {
        NPC_EVIL_SPIRIT = kCreatureRange.first + 0,     // 301457 MK14 (H): wanders the run, cannot be attacked
        NPC_TRIBUTE     = kCreatureRange.first + 1,     // 301458 MK13 (H): Vilebranch Tribute, 25,000 flat
    };
    std::uint32_t constexpr kCreatureCount = 2;
    // The stock units of the fight (their templates stay; Ohgan's ScriptName is rebound behind BIND_WAVE_2).
    std::uint32_t constexpr kEntryOhgan = ZulGurubRework::NPC_OHGAN;                    // 14988 (MK11)
    std::uint32_t constexpr kEntryChainedSpirit = ZulGurubRework::NPC_CHAINED_SPIRIT;   // 15117 (MK4), stock AI kept
    std::uint32_t constexpr kEntrySpeaker = ZulGurubRework::NPC_VILEBRANCH_SPEAKER;     // 11391, stock AI kept
    std::uint32_t constexpr kEntryJindo = ZulGurubRework::NPC_JINDO;                    // "Grats!" (his group 0)
    std::uint32_t constexpr kOhganMountDisplay = 15271;     // he rides Ohgan's model on the ledge (stock)
    std::uint32_t constexpr kGhostDisplay = 16031;          // the Spirit of Redemption model (DISPLAY_GHOST_FORM)

    // ---- texts (creature_text 11382; the D6 rev). Stock groups 0-4 untouched (rule 35); the new groups reach the
    // whole instance (Df-27) and reuse the stock broadcast texts where a stock line moves. ----
    enum Texts : std::uint8_t
    {
        YELL_PULL                   = 5,    // "I'll feed your souls to Hakkar himself!" (stock group 0's line)
        YELL_DING                   = 6,    // "Ding!" (stock group 1, first line)
        YELL_DEATHS                 = 7,    // "Your deaths feed my strength!" (stock group 1, second line)
        YELL_WATCH                  = 8,    // "I'm keeping my eye on you, $N!" (stock group 2's line)
        WHISPER_WATCHED             = 9,    // "Don't make me angry..." (stock group 3's unused line, a whisper)
        EMOTE_OHGAN_DIED            = 10,   // "%s goes into a rage after seeing his raptor fall in battle!" (group 4)
        EMOTE_LEARN_WHIRLWIND       = 11,
        EMOTE_LEARN_CHARGE          = 12,
        EMOTE_LEARN_EXECUTE         = 13,
        EMOTE_LEARN_CHARGE_SPIN     = 14,   // level 5: his Charge ends in a Whirlwind
        EMOTE_FULL_STRENGTH         = 15,   // level 8 (normal)
        YELL_TRIBUTE                = 16,   // (H) "Kneel! Your blood is owed to the Bloodlord!"
        EMOTE_TRIBUTE               = 17,   // (H) "%s takes his tribute."
        EMOTE_LEARN_GAZE_MORE       = 18,   // (H) level 6
        EMOTE_LEARN_TWO_CHARGES     = 19,   // (H) level 7
        EMOTE_LEARN_EXECUTE_MORE    = 20,   // (H) level 8
    };
    std::uint8_t constexpr kLastText = EMOTE_LEARN_EXECUTE_MORE;
    std::uint8_t constexpr kJindoGrats = 0;     // Jin'do's stock group 0 (TextRange 3 already)

    // ---- registry tags (block 310-329 of mod-boss-mechanics ZulGurubDrillTags.h, kZgFirstMandokirTag; tag = 310 +
    // the MK number - 1, the JK block's rule; 324-329 are this boss's extras) ----
    std::uint32_t constexpr kFirstTag = 310;
    std::uint32_t constexpr TAG_GAZE = 314;             // MK5 the Quiet (NoAttack, AllowMove): BM's kZgTagGaze
    std::uint32_t constexpr TAG_WHIRLWIND = 315;        // MK6 the circle on him
    std::uint32_t constexpr TAG_CHARGE = 316;           // MK7 the lane (AimOff for the farthest bot)
    std::uint32_t constexpr TAG_LEAP = 321;             // MK12 Raptor's Leap
    std::uint32_t constexpr TAG_SPIRIT_RUN = 323;       // MK14 (H) a ghost's Spot at its spirit
    std::uint32_t constexpr TAG_EVIL_SPIRIT = 324;      // MK14 (H) an evil spirit's moving circle (ghosts only)
    std::uint32_t constexpr TAG_LANDING_SPIN = 325;     // MK7 from level 5: the Whirlwind where the Charge lands
    std::uint32_t constexpr kLastTag = 329;

    // ---- the room (NAVMESH 6; HANDOFF section 3.8, section 7 #19 A; the D6 navmesh reads of 2026-12-03, spots on
    // the plaza floor with their clearance) ----
    inline constexpr Point3 kFightSpot = ZulGurubRework::kMandokirFightSpot;      // the stock walk's end [DB]
    inline constexpr Point3 kLedge = ZulGurubRework::kMandokirLedge;              // his spawn [DB]
    inline constexpr Point3 kRoomEntry = ZulGurubRework::kMandokirPlazaEntry;     // the ghosts' start [NM 6]
    // The ride down (section 7 #19 A: the measured ledge, 409 sq yd, z 148 to 155.3, 37.3 yd north-north-west of the
    // fight spot): along the ledge to its edge nearest the fight spot (11.7 yd, clearance 1.6 yd), a jump to the
    // plaza 8 yd out and 18 yd down (clearance 2.1 yd), then a run of 18 yd to the fight spot.
    inline constexpr Point3 kRideEdge{ -12176.75f, -1934.75f, 149.15f, 3.77f };
    inline constexpr Point3 kRideLanding{ -12183.4f, -1938.9f, 131.08f, 3.77f };
    // The fight's ground: the plaza (15,490 sq yd, bbox x -12338 to -12133, y -1986 to -1810, z 124 to 136 [NM])
    // seen as a circle round the fight spot. Picks and the leash read it (rule 14).
    float constexpr kPlazaRadiusYd = 90.f;
    float constexpr kPlazaZMin = 120.f;
    float constexpr kPlazaZMax = 145.f;
    // The ledge is above this height (stock: his Reset waits for the Speaker only up there).
    float constexpr kLedgeZ = 140.f;

    // Section 7 #19 A: the ten chained spirits on the nearest ten ON-FLOOR stock spots by the walk from the room's
    // entry (NM's ten nearest hold four off the floor, #13 #14 #05 #04; the on-floor ten reach to #11 and #03).
    // Order: the walk rank; the stock index (boss_mandokir.cpp PosSummonChainedSpirits) and the walk in the comment.
    std::size_t constexpr kSpiritCount = 10;
    inline constexpr Point3 kSpiritSpots[kSpiritCount] = {
        { -12265.84f, -1903.077f, 133.1649f, 5.654867f },   // #09  96 yd (NM), 82 yd from the fight spot
        { -12257.36f, -1897.663f, 133.1484f, 5.462881f },   // #08  96
        { -12248.24f, -1893.424f, 134.1182f, 5.270895f },   // #07 105
        { -12236.19f, -1892.034f, 134.1041f, 5.044002f },   // #06 117
        { -12283.51f, -1924.839f, 133.5170f, 0.069813f },   // #19 123
        { -12262.74f, -1953.394f, 133.5496f, 0.593412f },   // #01 147
        { -12247.02f, -1963.497f, 133.9476f, 0.872665f },   // #15 161
        { -12238.68f, -1969.574f, 133.6273f, 1.134464f },   // #16 169
        { -12178.82f, -1891.974f, 134.1786f, 3.944444f },   // #11 176
        { -12226.45f, -1977.933f, 132.7982f, 1.466077f },   // #03 180
    };
    inline constexpr float kSpiritWalkYd[kSpiritCount] = { 96, 96, 105, 117, 123, 147, 161, 169, 176, 180 };

    // MK14 (H): the 8 evil spirits wander round these points (5 yd), the run's corridor from the entry west and south
    // to the spirits and its three branches; each at least 11 yd from a chained spirit.
    std::size_t constexpr kEvilSpiritCount = 8;
    inline constexpr Point3 kEvilSpiritSpots[kEvilSpiritCount] = {
        { -12244.5f, -1827.5f, 131.73f, 0.f },     // the lane from the entry (clearance 5.7)
        { -12257.5f, -1858.5f, 135.07f, 0.f },     // (4.1)
        { -12273.5f, -1886.5f, 131.82f, 0.f },     // the fork (5.3)
        { -12266.5f, -1916.5f, 130.60f, 0.f },     // the south branch (11.3)
        { -12273.0f, -1935.0f, 134.83f, 0.f },     // toward #19 and #01 (3.2)
        { -12255.0f, -1935.0f, 130.86f, 0.f },     // toward #15, #16 and #03 (15.9)
        { -12215.0f, -1895.0f, 135.35f, 0.f },     // the east branch toward #11 (3.5)
        { -12245.0f, -1952.0f, 132.12f, 0.f },     // between #01 and #15 (10.5)
    };

    // MK13 (H): the Tributes come from the edge of the fight spot's 45 yd circle, on the floor (46 yd out, a 43 to 48
    // yd walk; the north side's ruin is walked round), one spot each in turn.
    std::size_t constexpr kTributeSpotCount = 8;
    inline constexpr Point3 kTributeSpots[kTributeSpotCount] = {
        { -12158.0f, -1926.4f, 131.49f, 0.f },     // bearing 30
        { -12186.0f, -1905.0f, 133.28f, 0.f },     // 75
        { -12209.8f, -1905.0f, 133.63f, 0.f },     // 105
        { -12237.7f, -1926.4f, 130.77f, 0.f },     // 150
        { -12243.9f, -1949.4f, 131.58f, 0.f },     // 180
        { -12237.7f, -1972.4f, 133.79f, 0.f },     // 210
        { -12158.0f, -1972.4f, 133.79f, 0.f },     // 330
        { -12153.4f, -1961.3f, 133.70f, 0.f },     // 345
    };

    // What a level teaches (MK1).
    enum class Lesson : std::uint8_t
    {
        None,
        Whirlwind,          // level 2
        Charge,             // level 3
        Execute,            // level 4
        ChargeSpin,         // level 5: the Charge ends in a Whirlwind
        FullStrength,       // level 8 on normal: the hard enrage
        GazeMore,           // (H) level 6: 1 per 5 watched
        TwoCharges,         // (H) level 7
        ExecuteMore,        // (H) level 8: 1 per 10 marked
    };

    namespace Tune
    {
        // Health per player (Build spec): 300,000 normal (6.0 million at 20), 335,000 heroic (6.7 million).
        std::uint32_t constexpr kHealthPerPlayer = 300000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 335000;
        // MK11 Ohgan: 30,000 a player (0.6 million at 20), both difficulties (the Build spec's blank H).
        std::uint32_t constexpr kOhganHealthPerPlayer = 30000;
        // MK13 (H) a Tribute: 25,000 flat (the count scales).
        std::uint32_t constexpr kTributeHealth = 25000;

        // MK1 experience, kept in thousandths so 40 / 20 players stays exact: 100 a level.
        std::uint64_t constexpr kMilli = 1000;
        std::uint64_t constexpr kXpPerLevel = 100;
        // Time pays 100 a minute (H 100 every 45 s).
        std::uint64_t constexpr kTimeXp = 100;
        std::uint32_t constexpr kTimePeriodMs = 60000;
        std::uint32_t constexpr kHeroicTimePeriodMs = 45000;
        // An avoidable hit pays 40 / the raid size (H 80): 2 at 20 players. Once per player per cast.
        std::uint64_t constexpr kHitXpTimesSize = 40;
        std::uint64_t constexpr kHeroicHitXpTimesSize = 80;
        std::uint64_t constexpr kDeathXp = 25;              // flat (H 50)
        std::uint64_t constexpr kHeroicDeathXp = 50;
        std::uint64_t constexpr kBleedDeathMultiplier = 2;  // (H) a death with Ohgan's bleed pays twice
        std::uint64_t constexpr kGazeXp = 5;                // a broken Gaze (H 25)
        std::uint64_t constexpr kHeroicGazeXp = 25;
        std::uint64_t constexpr kTributeXp = 20;            // (H) a Tribute that reaches him
        // Normal tops out at level 8 (the hard enrage); heroic has no top level (it is capped here at the client's
        // aura stack counter, far past any kill: rule 26).
        std::uint32_t constexpr kTopLevel = 8;
        std::uint32_t constexpr kHeroicLevelCeiling = 255;

        // Each level gained: +10% damage (H +15%), on his melee by the level aura and on every percent of his by
        // script (his percent spells ignore caster modifiers); the Shout and the Ding grow the same way.
        float constexpr kGrowthPerLevel = 0.10f;
        float constexpr kHeroicGrowthPerLevel = 0.15f;
        // And 10% size a level, capped at +100% (rule 26; the spec sets no cap: designer question).
        std::uint32_t constexpr kSizePctPerLevel = 10;
        std::uint32_t constexpr kMaxSizeStacks = 10;
        // MK3: level 8 on normal, +300% damage done (his melee; his percents x4 by script, the Jeklik precedent).
        float constexpr kEnrageMultiplier = 4.f;
        std::uint32_t constexpr kEnragePct = 300;

        // The level each lesson comes at.
        std::uint32_t constexpr kWhirlwindLevel = 2;
        std::uint32_t constexpr kChargeLevel = 3;
        std::uint32_t constexpr kExecuteLevel = 4;
        std::uint32_t constexpr kChargeSpinLevel = 5;
        std::uint32_t constexpr kGazeMoreLevel = 6;         // (H)
        std::uint32_t constexpr kTwoChargesLevel = 7;       // (H)
        std::uint32_t constexpr kExecuteMoreLevel = 8;      // (H)

        // MK2 Ding!: 20% to everyone fighting, grown.
        float constexpr kDingPct = 20.f;
        // MK9 Warlord's Shout: every 20 s, offset 12 (3 s after each watch ends): 15% (H 20%), grown.
        float constexpr kShoutPct = 15.f;
        float constexpr kHeroicShoutPct = 20.f;
        std::uint32_t constexpr kShoutEveryMs = 20000;
        std::uint32_t constexpr kShoutOffsetMs = 12000;

        // MK5 Threatening Gaze: every 20 s (the first at 20 s); 1 per 10 (H 1 per 5 from level 6), tanks included;
        // a 2 s cast, 1 s of grace, then 6 s; acting takes the Guillotine: 80% (grown; H kills), 5 experience (H 25).
        std::uint32_t constexpr kGazeEveryMs = 20000;
        std::uint32_t constexpr kGazeOffsetMs = 0;
        std::uint32_t constexpr kGazeCastMs = 2000;
        std::uint32_t constexpr kGazeGraceMs = 1000;
        std::uint32_t constexpr kGazeWindowMs = 6000;
        std::uint32_t constexpr kGazePer = 10;
        std::uint32_t constexpr kHeroicGazeMorePer = 5;
        float constexpr kGuillotinePct = 80.f;
        std::uint32_t constexpr kGazeAuraMs = kGazeCastMs + kGazeGraceMs + kGazeWindowMs;   // 9 s, the eyes
        std::uint32_t constexpr kGazePollMs = 250;
        // MK5 / MK11 (R-FW M1): after a Gaze's swap one tank may hold him and Ohgan both (the bots' event-only swap
        // entries never trade back); with no watch open Ohgan is handed to the other tank, at most this often.
        std::uint32_t constexpr kHandBackEveryMs = 10000;
        // Df-18 (R-W2-A m1): on the ledge he looks for a dead Speaker this often (an instance reload loads it dead).
        std::uint32_t constexpr kSpeakerPollMs = 1000;

        // MK6 Whirlwind (level 2): every 25 s; 1.5 s windup, then 4 s, an 8 yd circle on him, 30% a second.
        std::uint32_t constexpr kWhirlwindEveryMs = 25000;
        std::uint32_t constexpr kWhirlwindOffsetMs = 0;
        std::uint32_t constexpr kWhirlwindWindupMs = 1500;
        std::uint32_t constexpr kWhirlwindSpinMs = 4000;
        std::uint32_t constexpr kWhirlwindTickMs = 1000;
        float constexpr kWhirlwindRadiusYd = 8.f;
        float constexpr kWhirlwindPct = 30.f;

        // MK7 Charge (level 3): every 30 s at the farthest player (H two from level 7): a 6 yd lane from him, 1.5 s,
        // 50% and a 2 s knockdown; he walks back to his tank, threat untouched; from level 5 he Whirlwinds where he
        // lands. The second Charge of heroic level 7 leaves from where the first landed.
        std::uint32_t constexpr kChargeEveryMs = 30000;
        std::uint32_t constexpr kChargeOffsetMs = 0;
        std::uint32_t constexpr kChargeWarnMs = 1500;
        float constexpr kChargeWidthYd = 6.f;
        float constexpr kChargePct = 50.f;
        std::uint32_t constexpr kKnockdownMs = 2000;
        float constexpr kChargeSpeed = 42.f;                // SPEED_CHARGE
        std::uint32_t constexpr kChargeSettleMs = 500;      // after the landing, before the next step
        std::uint32_t constexpr kSecondChargeGapMs = 500;

        // MK8 Execute (level 4): every 30 s, offset 15; the player with the least health (1; H 1 per 10 from level
        // 8); 4 s later he leaps and kills them if they are below 50%, else nothing.
        std::uint32_t constexpr kExecuteEveryMs = 30000;
        std::uint32_t constexpr kExecuteOffsetMs = 15000;
        std::uint32_t constexpr kExecuteMarkMs = 4000;
        float constexpr kExecuteBelowPct = 50.f;
        std::uint32_t constexpr kHeroicExecuteMorePer = 10;
        float constexpr kExecuteHealUntilPct = 95.f;        // the healers' priority on the mark (HealUntilEntry)

        // A leap (the Guillotine, the Execute): MoveJump at this speed; the hit when he lands.
        float constexpr kLeapSpeedXY = 30.f;
        float constexpr kLeapSpeedZ = 10.f;
        std::uint32_t constexpr kLeapMinMs = 400;

        // MK10 Mortal Strike on his tank every 15 s (stock 16856).
        std::uint32_t constexpr kMortalStrikeEveryMs = 15000;

        // MK11 Ohgan: Sunder Armor and Thrash on the stock clocks; Frenzy for 20 s when he dies.
        std::uint32_t constexpr kSunderMinMs = 6000;
        std::uint32_t constexpr kSunderMaxMs = 12000;
        std::uint32_t constexpr kThrashMinMs = 12000;
        std::uint32_t constexpr kThrashMaxMs = 18000;
        std::uint32_t constexpr kFrenzyMs = 20000;

        // MK12 Raptor's Leap: every 20 s, offset 10: a random player's spot, 1.5 s, 6 yd, 40% (grown); (H) the bleed:
        // 3% a second for 6 s (the D5 Leap's bleed; the spec says only "a bleed").
        std::uint32_t constexpr kLeapEveryMs = 20000;
        std::uint32_t constexpr kLeapOffsetMs = 10000;
        std::uint32_t constexpr kLeapWarnMs = 1500;
        float constexpr kLeapRadiusYd = 6.f;
        float constexpr kLeapPct = 40.f;
        std::uint32_t constexpr kLeapJumpLeadMs = 400;      // Ohgan leaves this long before the circle lands
        std::uint32_t constexpr kBleedTickHundredths = 300;
        std::uint32_t constexpr kBleedTickMs = 1000;
        std::uint32_t constexpr kBleedMs = 6000;

        // MK4 the spirits: 10 flat. Normal: the nearest unspent spirit flies to a death and raises them at full
        // health 5 s after it; it is spent. A battle resurrection inside the 5 s saves the spirit.
        std::uint32_t constexpr kSpirits = 10;
        std::uint32_t constexpr kRaiseDelayMs = 5000;
        std::uint32_t constexpr kSpiritFlightMs = 4000;     // it arrives 1 s before the raise
        float constexpr kSpiritMaxSpeedRate = 6.f;

        // MK14 (H) the spirit run: the ghost (KT-R SpiritForm) from the room's entry to an unspent spirit; raised
        // within 4 yd of it; a ghost still running after 60 s dies for real (KT-R's default, STAGE-KT-R Q1). Evil
        // spirits: 8 flat, 3 yd, a 3 s stun once per touch (a ghost is stunned again only after it has left).
        float constexpr kRaiseRadiusYd = 4.f;
        float constexpr kSpotRadiusYd = 3.f;
        std::uint32_t constexpr kMaxGhostMs = 60000;
        float constexpr kEvilRadiusYd = 3.f;
        float constexpr kEvilWanderYd = 5.f;
        std::uint32_t constexpr kGhostStunMs = 3000;
        std::uint32_t constexpr kEvilZoneLifeMs = 30 * 60 * 1000;   // the fight's longest (the zone ends with it)

        // MK13 (H) the Tributes: every 45 s (the first at 45 s), 1 per 5 players, from the 45 yd edge at a run (6 to
        // 14 s, NM 6); one within 4 yd kneels and is beheaded 1.5 s later for 20 experience.
        std::uint32_t constexpr kTributeEveryMs = 45000;
        std::uint32_t constexpr kTributePer = 5;
        float constexpr kTributeReachYd = 4.f;
        std::uint32_t constexpr kBeheadDelayMs = 1500;

        // The ride down (Df-18): if a leg never reports (a stuck path) he is placed at the fight spot.
        std::uint32_t constexpr kRideTimeoutMs = 20000;
        float constexpr kRideJumpSpeedXY = 12.f;
        float constexpr kRideJumpSpeedZ = 8.f;
        // After a wipe he goes back to his ledge (a respawn there) and the Speaker stands again: the gate repeats.
        std::uint32_t constexpr kWipeRespawnS = 10;

        // The arena (the leash): the plaza circle; picks skip players outside it (rule 14).
        std::uint32_t constexpr kArenaBossGraceMs = 3000;   // a Charge or a leap may end near the edge
    }

    // ---- pure rules ----

    // 1 per k of the clamped held count, round half up, minimum 1 (the frame's Targets(k), for the host test).
    constexpr std::uint32_t PerK(std::uint32_t clamped, std::uint32_t k)
    {
        if (!k)
            return 1;
        std::uint32_t const n = (clamped + k / 2) / k;
        return n ? n : 1;
    }

    // MK1: experience in thousandths.
    constexpr std::uint64_t TimeXpMilli(std::uint64_t fightMs, bool heroic)
    {
        std::uint64_t const period = heroic ? Tune::kHeroicTimePeriodMs : Tune::kTimePeriodMs;
        return fightMs * Tune::kTimeXp * Tune::kMilli / period;
    }

    constexpr std::uint64_t HitXpMilli(std::uint32_t clamped, bool heroic)
    {
        std::uint64_t const size = clamped ? clamped : 1;
        return (heroic ? Tune::kHeroicHitXpTimesSize : Tune::kHitXpTimesSize) * Tune::kMilli / size;
    }

    constexpr std::uint64_t DeathXpMilli(bool heroic, bool bled)
    {
        std::uint64_t const base = (heroic ? Tune::kHeroicDeathXp : Tune::kDeathXp) * Tune::kMilli;
        return heroic && bled ? base * Tune::kBleedDeathMultiplier : base;
    }

    constexpr std::uint64_t GazeXpMilli(bool heroic)
    {
        return (heroic ? Tune::kHeroicGazeXp : Tune::kGazeXp) * Tune::kMilli;
    }

    constexpr std::uint64_t TributeXpMilli()
    {
        return Tune::kTributeXp * Tune::kMilli;
    }

    // The level a total pays for: 1 + the hundreds, capped at 8 on normal.
    constexpr std::uint32_t LevelFor(std::uint64_t totalMilli, bool heroic)
    {
        std::uint64_t const level = 1 + totalMilli / (Tune::kXpPerLevel * Tune::kMilli);
        std::uint64_t const top = heroic ? Tune::kHeroicLevelCeiling : Tune::kTopLevel;
        return std::uint32_t(level < top ? level : top);
    }

    // The bar (0..100): the experience into the current level; full at normal's top.
    constexpr std::uint32_t MeterFor(std::uint64_t totalMilli, bool heroic)
    {
        if (!heroic && LevelFor(totalMilli, heroic) >= Tune::kTopLevel)
            return std::uint32_t(Tune::kXpPerLevel);
        return std::uint32_t((totalMilli / Tune::kMilli) % Tune::kXpPerLevel);
    }

    // Each level gained adds 10% (H 15%) of a level-1 percent; x4 under normal's level 8 enrage.
    constexpr float Growth(std::uint32_t level, bool heroic, bool enraged = false)
    {
        float const gained = float(level > 1 ? level - 1 : 0);
        float const g = 1.f + (heroic ? Tune::kHeroicGrowthPerLevel : Tune::kGrowthPerLevel) * gained;
        return enraged ? g * Tune::kEnrageMultiplier : g;
    }

    constexpr float GrownPct(float base, std::uint32_t level, bool heroic, bool enraged = false)
    {
        return base * Growth(level, heroic, enraged);
    }

    constexpr float ShoutPct(std::uint32_t level, bool heroic, bool enraged = false)
    {
        return GrownPct(heroic ? Tune::kHeroicShoutPct : Tune::kShoutPct, level, heroic, enraged);
    }

    constexpr float DingPct(std::uint32_t level, bool heroic, bool enraged = false)
    {
        return GrownPct(Tune::kDingPct, level, heroic, enraged);
    }

    // The level aura's stacks (levels gained) and the size aura's (capped).
    constexpr std::uint32_t LevelStacks(std::uint32_t level)
    {
        return level > 1 ? std::min<std::uint32_t>(level - 1, 255) : 0;
    }

    constexpr std::uint32_t SizeStacks(std::uint32_t level)
    {
        return std::min(LevelStacks(level), Tune::kMaxSizeStacks);
    }

    // What reaching `level` teaches.
    constexpr Lesson LessonAt(std::uint32_t level, bool heroic)
    {
        if (level == Tune::kWhirlwindLevel)
            return Lesson::Whirlwind;
        if (level == Tune::kChargeLevel)
            return Lesson::Charge;
        if (level == Tune::kExecuteLevel)
            return Lesson::Execute;
        if (level == Tune::kChargeSpinLevel)
            return Lesson::ChargeSpin;
        if (heroic)
        {
            if (level == Tune::kGazeMoreLevel)
                return Lesson::GazeMore;
            if (level == Tune::kTwoChargesLevel)
                return Lesson::TwoCharges;
            if (level == Tune::kExecuteMoreLevel)
                return Lesson::ExecuteMore;
            return Lesson::None;
        }
        return level == Tune::kTopLevel ? Lesson::FullStrength : Lesson::None;
    }

    constexpr char const* LessonName(Lesson lesson)
    {
        switch (lesson)
        {
            case Lesson::Whirlwind: return "whirlwind";
            case Lesson::Charge: return "charge";
            case Lesson::Execute: return "execute";
            case Lesson::ChargeSpin: return "charge-spin";
            case Lesson::FullStrength: return "full-strength";
            case Lesson::GazeMore: return "gaze-more";
            case Lesson::TwoCharges: return "two-charges";
            case Lesson::ExecuteMore: return "execute-more";
            default: return "-";
        }
    }

    constexpr std::uint8_t LessonText(Lesson lesson)
    {
        switch (lesson)
        {
            case Lesson::Whirlwind: return EMOTE_LEARN_WHIRLWIND;
            case Lesson::Charge: return EMOTE_LEARN_CHARGE;
            case Lesson::Execute: return EMOTE_LEARN_EXECUTE;
            case Lesson::ChargeSpin: return EMOTE_LEARN_CHARGE_SPIN;
            case Lesson::FullStrength: return EMOTE_FULL_STRENGTH;
            case Lesson::GazeMore: return EMOTE_LEARN_GAZE_MORE;
            case Lesson::TwoCharges: return EMOTE_LEARN_TWO_CHARGES;
            case Lesson::ExecuteMore: return EMOTE_LEARN_EXECUTE_MORE;
            default: return 0;
        }
    }

    // What he knows at `level`.
    struct Kit
    {
        bool whirlwind = false;
        bool charge = false;
        bool execute = false;
        bool chargeSpin = false;
        std::uint32_t gazePer = Tune::kGazePer;
        std::uint32_t charges = 1;
        std::uint32_t executePer = 0;       // 0: one mark; else 1 per this many
    };

    constexpr Kit KitAt(std::uint32_t level, bool heroic)
    {
        Kit k;
        k.whirlwind = level >= Tune::kWhirlwindLevel;
        k.charge = level >= Tune::kChargeLevel;
        k.execute = level >= Tune::kExecuteLevel;
        k.chargeSpin = level >= Tune::kChargeSpinLevel;
        if (heroic && level >= Tune::kGazeMoreLevel)
            k.gazePer = Tune::kHeroicGazeMorePer;
        if (heroic && level >= Tune::kTwoChargesLevel)
            k.charges = 2;
        if (heroic && level >= Tune::kExecuteMoreLevel)
            k.executePer = Tune::kHeroicExecuteMorePer;
        return k;
    }

    constexpr std::uint32_t GazeTargets(std::uint32_t clamped, std::uint32_t level, bool heroic)
    {
        return PerK(clamped, KitAt(level, heroic).gazePer);
    }

    constexpr std::uint32_t ExecuteMarks(std::uint32_t clamped, std::uint32_t level, bool heroic)
    {
        Kit const k = KitAt(level, heroic);
        return k.executePer ? PerK(clamped, k.executePer) : 1;
    }

    constexpr std::uint32_t TributeCount(std::uint32_t clamped)
    {
        return PerK(clamped, Tune::kTributePer);
    }

    constexpr bool ExecuteKills(float healthPct)
    {
        return healthPct < Tune::kExecuteBelowPct;
    }

    // The beat grid: the first time >= `from` at offset + k x every (k >= 0), never 0 itself (nothing fires on the
    // pull); offset 0 means every, 2 x every, ...
    constexpr std::uint32_t NextOnGrid(std::uint32_t from, std::uint32_t every, std::uint32_t offset)
    {
        if (!every)
            return from;
        std::uint32_t const first = offset ? offset : every;
        if (from <= first)
            return first;
        std::uint32_t const k = (from - first + every - 1) / every;
        return first + k * every;
    }

    // MK1 by time alone (a clean raid): the fight time a level is reached.
    constexpr std::uint32_t TimeOnlyMsToLevel(std::uint32_t level, bool heroic)
    {
        std::uint64_t const period = heroic ? Tune::kHeroicTimePeriodMs : Tune::kTimePeriodMs;
        return std::uint32_t((level > 1 ? level - 1 : 0) * period);
    }

    // Normal's hard enrage (level 8) with `deaths` deaths and `hits` avoidable hits paid: when time alone fills the
    // rest (the Tuning starting points: 7:00 clean, 4:30 with all ten spirits spent).
    constexpr std::uint32_t EnrageMs(std::uint32_t deaths, std::uint32_t hits, std::uint32_t clamped)
    {
        std::uint64_t const need = (Tune::kTopLevel - 1) * Tune::kXpPerLevel * Tune::kMilli;
        std::uint64_t const paid = deaths * DeathXpMilli(false, false) + hits * HitXpMilli(clamped, false);
        if (paid >= need)
            return 0;
        return std::uint32_t((need - paid) * Tune::kTimePeriodMs / (Tune::kTimeXp * Tune::kMilli));
    }

    // MK4 / MK14: the next unspent spirit in the walk order (the nearest by the run from the room's entry).
    // nullopt: every spirit is spent.
    inline std::optional<std::size_t> FirstUnspent(std::array<bool, kSpiritCount> const& spent)
    {
        for (std::size_t i = 0; i < kSpiritCount; ++i)
            if (!spent[i])
                return i;
        return std::nullopt;
    }

    // MK4 (normal): the nearest unspent spirit to a point (x, y), by straight distance.
    inline std::optional<std::size_t> NearestUnspent(std::array<bool, kSpiritCount> const& spent, float x, float y)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < kSpiritCount; ++i)
        {
            if (spent[i])
                continue;
            float const d = std::hypot(kSpiritSpots[i].x - x, kSpiritSpots[i].y - y);
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // MK7: the indexes of the `n` largest distances, farthest first; ties keep the lower index.
    inline std::vector<std::size_t> Farthest(std::vector<float> const& distances, std::size_t n)
    {
        std::vector<std::size_t> order(distances.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::stable_sort(order.begin(), order.end(),
            [&distances](std::size_t a, std::size_t b) { return distances[a] > distances[b]; });
        if (order.size() > n)
            order.resize(n);
        return order;
    }

    // MK8: the indexes of the `n` lowest health percents, lowest first; ties keep the lower index.
    inline std::vector<std::size_t> Weakest(std::vector<float> const& healthPcts, std::size_t n)
    {
        std::vector<std::size_t> order(healthPcts.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::stable_sort(order.begin(), order.end(),
            [&healthPcts](std::size_t a, std::size_t b) { return healthPcts[a] < healthPcts[b]; });
        if (order.size() > n)
            order.resize(n);
        return order;
    }

    // MK5 / MK11 (R-FW M1): Ohgan goes back to the other tank (a swap event on Ohgan) when one player holds both, no
    // Gaze's watch is open (the watched tank may not act) and the last hand back is at least kHandBackEveryMs old.
    inline bool OhganHandBackDue(bool watchOpen, bool sameVictim, std::uint32_t now, std::uint32_t nextAt)
    {
        return !watchOpen && sameVictim && now >= nextAt;
    }

    // Df-18 (R-W2-A m1): waiting on the ledge with the gate shut (the slot neither SPECIAL nor DONE) and the Speaker
    // dead, the Speaker stands again (the reset's rule, which runs before the Speaker loads after a reload).
    inline bool SpeakerRespawnDue(bool waitingOnLedge, bool gateOpenOrDone, bool speakerDead)
    {
        return waitingOnLedge && !gateOpenOrDone && speakerDead;
    }

    // The fight's ground (rule 14): a point on the plaza.
    constexpr bool OnPlaza(float x, float y, float z)
    {
        float const dx = x - kFightSpot.x;
        float const dy = y - kFightSpot.y;
        return dx * dx + dy * dy <= kPlazaRadiusYd * kPlazaRadiusYd && z >= kPlazaZMin && z <= kPlazaZMax;
    }

    // ---- the beat table (rule 30): what is due when, by time alone ----
    enum class Beat : std::uint8_t
    {
        Gaze,
        GazeWindowEnd,
        Shout,
        Whirlwind,
        Charge,
        ExecuteMark,
        ExecuteHit,
        Leap,
        MortalStrike,
        Tribute,
        LevelUp,
    };

    constexpr char const* BeatName(Beat b)
    {
        switch (b)
        {
            case Beat::Gaze: return "gaze";
            case Beat::GazeWindowEnd: return "gaze-end";
            case Beat::Shout: return "shout";
            case Beat::Whirlwind: return "whirlwind";
            case Beat::Charge: return "charge";
            case Beat::ExecuteMark: return "execute-mark";
            case Beat::ExecuteHit: return "execute-hit";
            case Beat::Leap: return "leap";
            case Beat::MortalStrike: return "mortal-strike";
            case Beat::Tribute: return "tribute";
            case Beat::LevelUp: return "level-up";
        }
        return "-";
    }

    // Every beat in (0, untilMs] by time alone (no deaths, no hits), sorted by time.
    inline std::vector<std::pair<std::uint32_t, Beat>> BeatTable(std::uint32_t untilMs, bool heroic)
    {
        std::vector<std::pair<std::uint32_t, Beat>> out;
        auto levelAt = [heroic](std::uint32_t ms) { return LevelFor(TimeXpMilli(ms, heroic), heroic); };
        auto add = [&out, untilMs](std::uint32_t every, std::uint32_t offset, Beat beat, auto const& allowed)
        {
            for (std::uint32_t t = NextOnGrid(1, every, offset); t <= untilMs; t += every)
                if (allowed(t))
                    out.emplace_back(t, beat);
        };
        auto always = [](std::uint32_t) { return true; };
        add(Tune::kGazeEveryMs, Tune::kGazeOffsetMs, Beat::Gaze, always);
        for (std::uint32_t t = NextOnGrid(1, Tune::kGazeEveryMs, Tune::kGazeOffsetMs); t <= untilMs;
             t += Tune::kGazeEveryMs)
            if (t + Tune::kGazeAuraMs <= untilMs)
                out.emplace_back(t + Tune::kGazeAuraMs, Beat::GazeWindowEnd);
        add(Tune::kShoutEveryMs, Tune::kShoutOffsetMs, Beat::Shout, always);
        add(Tune::kWhirlwindEveryMs, Tune::kWhirlwindOffsetMs, Beat::Whirlwind,
            [&](std::uint32_t t) { return KitAt(levelAt(t), heroic).whirlwind; });
        add(Tune::kChargeEveryMs, Tune::kChargeOffsetMs, Beat::Charge,
            [&](std::uint32_t t) { return KitAt(levelAt(t), heroic).charge; });
        for (std::uint32_t t = NextOnGrid(1, Tune::kExecuteEveryMs, Tune::kExecuteOffsetMs); t <= untilMs;
             t += Tune::kExecuteEveryMs)
        {
            if (!KitAt(levelAt(t), heroic).execute)
                continue;
            out.emplace_back(t, Beat::ExecuteMark);
            if (t + Tune::kExecuteMarkMs <= untilMs)
                out.emplace_back(t + Tune::kExecuteMarkMs, Beat::ExecuteHit);
        }
        add(Tune::kLeapEveryMs, Tune::kLeapOffsetMs, Beat::Leap, always);
        add(Tune::kMortalStrikeEveryMs, 0, Beat::MortalStrike, always);
        if (heroic)
            add(Tune::kTributeEveryMs, 0, Beat::Tribute, always);
        std::uint32_t const period = heroic ? Tune::kHeroicTimePeriodMs : Tune::kTimePeriodMs;
        for (std::uint32_t t = period; t <= untilMs; t += period)
            if (heroic || t / period < Tune::kTopLevel)
                out.emplace_back(t, Beat::LevelUp);
        std::stable_sort(out.begin(), out.end(),
            [](std::pair<std::uint32_t, Beat> const& a, std::pair<std::uint32_t, Beat> const& b)
            { return a.first < b.first; });
        return out;
    }
}

#endif

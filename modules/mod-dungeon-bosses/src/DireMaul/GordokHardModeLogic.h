/*
 * mod-dungeon-bosses, Dire Maul D15H: Da Court, King Gordok's heroic hard mode, pure half (no engine headers;
 * tests/dire_maul_gordok_hard_mode_test.cpp). Spec docs/dungeons/dire-maul-3-north.md "Hard mode" (1426-1570) and the
 * Build spec's hard mode rows HM1-HM16 (1640-1710); hub rulings 95, 99, 101, 102, 104, 106, 107, 108, 110, 111; handoff
 * .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md section 3.5 D15H, 3.6, 3.7, section 7 #26 A, #31 and the
 * user rulings of section 10 (R2 B: mechanics include the tank; R15 B: sudden death at the spec's 245 s, since hard
 * modes are human-only and R1 B's bot retune does not apply). The engine half is gordok_hard_mode.cpp (the package
 * D15's King asks for at an armed pull, GordokFight.h).
 *
 * What lives here: the spell ids (inside DireMaulRework::kSpellsDaCourt; apps/dbc-tools source/npcs/dire_maul/
 * gordok_hard_mode.py declares the same ids), the five knights (301735-301739 of D15 / D15H's 301730-301749), their
 * posts round the challenge circle (navmesh, 2026-12-07), G1-N's Da Court tags this package registers, the clock of
 * rounds and each round's beats, every percent and timer (`namespace Tune`, rule 24), the Yank's geometry, sudden
 * death and the rule 18 model of the kill times (R15 B: reported only; sudden death is the spec's).
 *
 * Frame: +x north, +y west (WoW's own). The circle is GordokLogic.h's: 35 yd round (832.5, 483.0), section 7 #26 A.
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_GORDOK_HARD_MODE_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitMath.h"
#include "GordokLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace DireMaulCourt
{
    using DireMaulRework::IdSlice;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (218340-218344 of D15H's 218340-218459; gordok_hard_mode.py). 218345-218459 spare.
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = DireMaulRework::kSpellsDaCourt;

    enum CourtSpells : std::uint32_t
    {
        SPELL_OUT_OF_BOUNDS = kSpellSlice.first + 0,    // HM1 the judge's burn outside the circle (resolve copy, Fire)
        SPELL_YANK_MARK     = kSpellSlice.first + 1,    // HM13 the 1.5 s mark on the yanked player (SV 11055 HM_YANK)
        SPELL_YANK_HIT      = kSpellSlice.first + 2,    // HM13 the drag's hit (script hit, Physical)
        SPELL_YANK_TRAP_HIT = kSpellSlice.first + 3,    // HM13 an Ice Trap sprung on the drag (script hit, Frost)
        SPELL_SUDDEN_LOOK   = kSpellSlice.first + 4,    // HM16 the King's sudden death pulse (SV 870 HM_SUDDEN)
    };
    std::uint32_t constexpr kSpellsUsed = 5;
    std::uint32_t constexpr kSpellLast = SPELL_SUDDEN_LOOK;

    // ----------------------------------------------------------------------------------------------------------------
    // The knights (301735-301739; D15 took 301730-301732 of the shared 301730-301749). Stand-ins for the five yielded
    // henchmen, by favor order: the package hides the yielded ones for the pull and shows them again at its end.
    // ----------------------------------------------------------------------------------------------------------------
    enum CourtCreatures : std::uint32_t
    {
        NPC_KNIGHT_MOLDAR       = 301735,
        NPC_KNIGHT_KREEG        = 301736,
        NPC_KNIGHT_FENGUS       = 301737,
        NPC_KNIGHT_SLIPKIK      = 301738,
        NPC_KNIGHT_KROMCRUSH    = 301739,
    };
    std::uint32_t constexpr kCreatureFirst = NPC_KNIGHT_MOLDAR;
    std::uint32_t constexpr kCreatureLast = NPC_KNIGHT_KROMCRUSH;
    std::uint32_t constexpr kKnightCount = DireMaulRework::kFavorCount;

    inline std::array<std::uint32_t, kKnightCount> constexpr kKnightEntries{ {
        NPC_KNIGHT_MOLDAR, NPC_KNIGHT_KREEG, NPC_KNIGHT_FENGUS, NPC_KNIGHT_SLIPKIK, NPC_KNIGHT_KROMCRUSH } };

    constexpr bool IsKnight(std::uint32_t entry)
    {
        return entry >= kCreatureFirst && entry <= kCreatureLast;
    }

    // The stock weapons of each henchman (creature_equip_template ID 1 of 14326, 14322, 14321, 14323, 14325; the live
    // DB, 2026-12-07): a knight wears his henchman's, copied from the yielded one when he is in the world.
    inline std::array<std::array<std::uint32_t, 3>, kKnightCount> constexpr kKnightEquipment{ {
        { { 10611, 2052, 0 } }, { { 2704, 0, 0 } }, { { 2183, 2052, 0 } }, { { 5286, 1985, 0 } },
        { { 5287, 0, 0 } } } };

    // The posts: 36 yd round the circle's middle (1 yd outside the 35 yd edge, so a lane starts at the edge), 72
    // degrees apart from a bearing of 48 degrees, each on the floor with at least 8 yd of clearance (navmesh North,
    // 2026-12-07). Kromcrush takes the south post toward his arena; the judge (GordokLogic.h kJudgeSpot, bearing about
    // 80 degrees) stands between Mol'dar's and Kreeg's posts.
    struct Post
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
    };

    inline std::array<Post, kKnightCount> constexpr kPosts{ {
        { 856.6f, 509.8f, 35.23f },     // Mol'dar   (48 degrees)
        { 814.5f, 514.2f, 37.06f },     // Kreeg     (120 degrees)
        { 828.7f, 447.2f, 37.27f },     // Fengus    (264 degrees)
        { 865.4f, 468.4f, 35.32f },     // Slip'kik  (336 degrees)
        { 797.3f, 475.5f, 37.37f },     // Kromcrush (192 degrees)
    } };
    float constexpr kPostRadiusYd = 36.f;

    // A knight faces the circle's middle from his post.
    inline float PostFacing(std::uint32_t favor)
    {
        Post const& p = kPosts[favor < kKnightCount ? favor : 0];
        return DungeonKit::BearingTo({ p.x, p.y }, DireMaulGordok::kCircleCenter);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Drill tags (G1-N's Da Court block, STAGE-G1-N-REPORT.md: 616-639; the henchmen's moves carry their own 620-630
    // and 633-636, the King's moves 617-619 and 623)
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kTagOutOfBounds = 616;      // HM1 the burning donut outside the circle
    std::uint32_t constexpr kTagYank = 631;             // HM13 the standing clear line to the farthest player (pct 0)
    std::uint32_t constexpr kTagYankCrossed = 632;      // HM13 G1-N's crossing judge: drill only (no script call)
    std::uint32_t constexpr kTagYankMark = 637;         // HM13 live only: the 1.5 s Yank telegraph line (no damage)

    // ----------------------------------------------------------------------------------------------------------------
    // The clock (spec "The clock") and the rounds' beats
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kRoundCount = 4;

    enum class Act : std::uint8_t
    {
        FengusChase,    // HM6 / HM7 MOVE_FENGUS_CHASE (four 5 s chases)
        MoldarLane,     // HM8 MOVE_MOLDAR_LANE (through the farthest player)
        KingLeap,       // HM9 KING_MOVE_LEAP_STOMP on a random player, never the chased one
        MoldarDoor,     // HM10 MOVE_MOLDAR_DOOR (its Stomp lands one beat later)
        KingStompLook,  // HM10 his stomp pose as the Door's full Stomp lands (KING_MOVE_STOMP_LOOK)
        SlipkikWeb,     // HM11 MOVE_SLIPKIK_WEB
        KreegRound,     // HM12 MOVE_KREEG_ROUND
        YankLine,       // HM13 the standing clear line from the round's start
        Yank,           // HM13 the 1.5 s line, then the drag
        KromcrushWave,  // HM14 / HM15 MOVE_KROMCRUSH_ORDERS
        KingTriple,     // HM3 KING_MOVE_TRIPLE_CHARGE on the final round's beat 9
    };

    inline char const* ActName(Act a)
    {
        switch (a)
        {
            case Act::FengusChase:      return "fengus-chase";
            case Act::MoldarLane:       return "moldar-lane";
            case Act::KingLeap:         return "king-leap";
            case Act::MoldarDoor:       return "moldar-door";
            case Act::KingStompLook:    return "king-stomp";
            case Act::SlipkikWeb:       return "slipkik-web";
            case Act::KreegRound:       return "kreeg-round";
            case Act::YankLine:         return "yank-line";
            case Act::Yank:             return "yank";
            case Act::KromcrushWave:    return "kromcrush-wave";
            case Act::KingTriple:       return "king-triple";
        }
        return "?";
    }

    // One step of a round: at `atMs` from the round's start, on its beat `beat` (1-based), `act` with the move's
    // HenchmanMoveArgs::beat `moveBeat` (0 where the act is not a henchman move).
    struct Step
    {
        std::uint32_t atMs = 0;
        Act act = Act::FengusChase;
        std::uint32_t beat = 1;
        std::uint32_t moveBeat = 0;
    };

    namespace Tune
    {
        // ---- the frame ----
        std::uint32_t constexpr kBeatMs = 2500;                     // "beats 2.5 sec apart" (rounds 1, 2, final)
        std::uint32_t constexpr kCallLeadMs = 5000;                 // Cho'Rush names each round 5 s before it
        // The rounds' fixed starts (spec "The clock"): 20, 65, 115 and 185 s from the pull.
        inline std::array<std::uint32_t, kRoundCount> constexpr kRoundStartMs{ { 20000, 65000, 115000, 185000 } };
        // A round's length: 8, 9 and 12 beats; round 3 runs its two waves back to back (D14's returns).
        inline std::array<std::uint32_t, kRoundCount> constexpr kRoundBeats{ { 8, 9, 0, 12 } };
        // The least time with the King between a late round's end and the next round's call (a `.dbtest` jump).
        std::uint32_t constexpr kMinBetweenMs = 15000;
        // D14's returns for MOVE_KROMCRUSH_ORDERS (STAGE-D14-REPORT.md, final): the clock's fallback when a wave
        // refuses (0) so round 3 still ends.
        std::uint32_t constexpr kWaveOneMs = 19500;
        std::uint32_t constexpr kWaveTwoMs = 29500;
        std::uint32_t constexpr kRoundThreeMs = kWaveOneMs + kWaveTwoMs;    // 49 s: 115 to 164 s

        // ---- HM1 the challenge circle ----
        float constexpr kOutOfBoundsPct = 50.f;                     // "50% per sec outside the circle"
        std::uint32_t constexpr kOutOfBoundsTickMs = 1000;
        std::uint32_t constexpr kOutOfBoundsWarnMs = 5000;          // drawn at the pull: the group walks in first
        float constexpr kOutOfBoundsOuterYd = 66.f;                 // past the hall's far side (56 + 8.5 + margin)
        float constexpr kOutOfBoundsZToleranceYd = 10.f;            // the hall's floor climbs 8.7 yd south to north
        std::uint32_t constexpr kFightLongMs = 3600000;             // the burn's life: the fight (canceled with it)
        std::uint32_t constexpr kCheatingGapMs = 10000;             // Cho'Rush's "Dat is cheating!" at most this often

        // ---- HM13 the King's Yank (round 2 beats 5 to 8; D13's GS5 numbers, SlipkikLogic.h) ----
        float constexpr kYankPct = 30.f;                            // "30% and dragged" (times KingDamageMult)
        std::uint32_t constexpr kYankMarkMs = 1500;
        float constexpr kYankLandYd = 2.5f;                         // dragged to this far in front of him
        float constexpr kYankSpeedXY = 30.f;
        float constexpr kYankSpeedZ = 3.f;
        float constexpr kYankLineYd = 1.f;                          // the shown line's width
        float constexpr kYankMaxRangeYd = 35.f;                     // the bots' standing line keeps its carrier near
        std::uint32_t constexpr kYankRepickMs = 1000;
        float constexpr kYankStickYd = 3.f;                         // BM-D3 ClearLine::kDefaultStickYd
        float constexpr kYankTrapPct = 90.f;                        // a trap sprung on the drag ("a beat that hits")
        std::uint32_t constexpr kYankLandSlackMs = 150;             // the landing's hits this long after the flight

        // ---- HM16 sudden death ----
        std::uint32_t constexpr kSuddenDeathSpecMs = 245000;        // the spec's start (R15 B: the built one too)
        std::uint32_t constexpr kSuddenStepMs = 10000;
        float constexpr kSuddenStepPct = 10.f;                      // "10% more every 10 sec"

        // ---- plumbing ----
        std::uint32_t constexpr kStateEveryMs = 1000;
        float constexpr kKnightHomeSlackYd = 2.f;                   // farther than this from his post: he walks back
        std::uint32_t constexpr kKnightWalkPoint = 0x44430001;      // "DC" 1: MovementInform for the walk to a post

        static_assert(kYankMarkMs >= DireMaulRework::kWarningFloorMs, "rule 24: the Yank's warning");
        static_assert(kOutOfBoundsWarnMs >= DireMaulRework::kWarningFloorMs, "rule 24: the burn's warning");
        static_assert(kCallLeadMs >= DireMaulRework::kWarningFloorMs, "rule 24: the round's call is its warning");
        static_assert(kOutOfBoundsOuterYd > DireMaulGordok::kHallRadiusYd + 8.5f, "the burn covers the whole hall");
    }

    // ---- each round's steps (spec "Round 1" to "Final round"; beats 2.5 s apart, beat k at (k - 1) x 2.5 s) --------

    constexpr std::uint32_t BeatAtMs(std::uint32_t beat)
    {
        return beat ? (beat - 1) * Tune::kBeatMs : 0;
    }

    // Round 1, Da Door and da Chase: Fengus all round; Mol'dar's lanes on 1, 3, 5; the King's leaps on 2, 4, 6; the
    // Door on 7 and its full Stomp on 8 (D10's Door lands one beat after its call).
    inline std::array<Step, 9> constexpr kRoundOneSteps{ {
        { BeatAtMs(1), Act::FengusChase, 1, 1 },
        { BeatAtMs(1), Act::MoldarLane, 1, 1 },
        { BeatAtMs(2), Act::KingLeap, 2, 0 },
        { BeatAtMs(3), Act::MoldarLane, 3, 3 },
        { BeatAtMs(4), Act::KingLeap, 4, 0 },
        { BeatAtMs(5), Act::MoldarLane, 5, 5 },
        { BeatAtMs(6), Act::KingLeap, 6, 0 },
        { BeatAtMs(7), Act::MoldarDoor, 7, 7 },
        { BeatAtMs(8), Act::KingStompLook, 8, 0 },
    } };

    // Round 2, Da Traps and da Drinks: the web on 1 (three triangles on 1 to 3, sprung on 9: D13's clock); Kreeg's
    // round on 4 (the throw, the mugs, the Whirlwind on 5 to 8, the mugs left on 9: D11's clock); the King's standing
    // clear line from the start and his Yanks on 5 to 8.
    inline std::array<Step, 7> constexpr kRoundTwoSteps{ {
        { BeatAtMs(1), Act::SlipkikWeb, 1, 1 },
        { BeatAtMs(1), Act::YankLine, 1, 0 },
        { BeatAtMs(4), Act::KreegRound, 4, 4 },
        { BeatAtMs(5), Act::Yank, 5, 0 },
        { BeatAtMs(6), Act::Yank, 6, 0 },
        { BeatAtMs(7), Act::Yank, 7, 0 },
        { BeatAtMs(8), Act::Yank, 8, 0 },
    } };

    // Round 3, Da Orders: the first wave (three Reavers, a replay); the second (five, a replay) starts when the first
    // returns (the package's clock).
    inline std::array<Step, 1> constexpr kRoundThreeSteps{ {
        { 0, Act::KromcrushWave, 1, 1 },
    } };
    std::uint32_t constexpr kRoundThreeWaveTwoBeat = 2;

    // The final round, Da Whole Court: the chases on 1 to 8; lanes and leaps on 1 and 2; two triangles on 3 and 4;
    // Kreeg's throw and three Reavers on 5 (their strikes on about 6 to 8, D14's clock); Triple Charge on 9; the
    // Door on 11 so its full Stomp lands on 12 (designer question 1: the spec's table plants it on 10, HM10 "one beat
    // before"); the web sprung on 11 (D13's clock).
    std::uint32_t constexpr kFinalDoorBeat = 11;
    inline std::array<Step, 11> constexpr kFinalSteps{ {
        { BeatAtMs(1), Act::FengusChase, 1, 1 },
        { BeatAtMs(1), Act::MoldarLane, 1, 1 },
        { BeatAtMs(1), Act::KingLeap, 1, 0 },
        { BeatAtMs(2), Act::MoldarLane, 2, 2 },
        { BeatAtMs(2), Act::KingLeap, 2, 0 },
        { BeatAtMs(3), Act::SlipkikWeb, 3, 3 },
        { BeatAtMs(5), Act::KreegRound, 5, 5 },
        { BeatAtMs(5), Act::KromcrushWave, 5, 5 },
        { BeatAtMs(9), Act::KingTriple, 9, 0 },
        { BeatAtMs(kFinalDoorBeat), Act::MoldarDoor, kFinalDoorBeat, kFinalDoorBeat },
        { BeatAtMs(12), Act::KingStompLook, 12, 0 },
    } };

    inline std::span<Step const> RoundSteps(std::uint32_t round)
    {
        switch (round)
        {
            case 0: return kRoundOneSteps;
            case 1: return kRoundTwoSteps;
            case 2: return kRoundThreeSteps;
            case 3: return kFinalSteps;
            default: return {};
        }
    }

    // A round's fixed length (round 3: 0, its waves' returns decide).
    constexpr std::uint32_t RoundFixedMs(std::uint32_t round)
    {
        return round < kRoundCount ? Tune::kRoundBeats[round] * Tune::kBeatMs : 0;
    }

    // The round's nominal length (round 3: D14's two returns).
    constexpr std::uint32_t RoundNominalMs(std::uint32_t round)
    {
        return round == 2 ? Tune::kRoundThreeMs : RoundFixedMs(round);
    }

    constexpr std::uint32_t RoundNominalEndMs(std::uint32_t round)
    {
        return round < kRoundCount ? Tune::kRoundStartMs[round] + RoundNominalMs(round) : 0;
    }

    // When the round's call comes: its fixed start less the 5 s lead, but never sooner than kMinBetweenMs after the
    // previous round ended (`previousEndMs`, 0 when none) less the lead.
    constexpr std::uint64_t RoundCallMs(std::uint32_t round, std::uint64_t previousEndMs)
    {
        std::uint64_t const fixed = round < kRoundCount ? Tune::kRoundStartMs[round] - Tune::kCallLeadMs : 0;
        std::uint64_t const late = previousEndMs ? previousEndMs + Tune::kMinBetweenMs - Tune::kCallLeadMs : 0;
        return std::max(fixed, late);
    }

    // The move each round teaches the King at its end (HM3-HM5), and the round's call.
    inline std::array<std::uint32_t, kRoundCount> constexpr kRoundGains{ {
        DireMaulGordok::KING_MOVE_TRIPLE_CHARGE, DireMaulGordok::KING_MOVE_AFTERSHOCK,
        DireMaulGordok::KING_MOVE_ROYAL_WHIRL, DireMaulGordok::KING_MOVE_COUNT } };
    inline std::array<std::uint8_t, kRoundCount> constexpr kRoundCalls{ {
        DireMaulGordok::YELL_CHORUSH_ROUND_1, DireMaulGordok::YELL_CHORUSH_ROUND_2,
        DireMaulGordok::YELL_CHORUSH_ROUND_3, DireMaulGordok::YELL_CHORUSH_ROUND_LAST } };
    inline std::array<char const*, kRoundCount> constexpr kRoundNames{ {
        "door-and-chase", "traps-and-drinks", "orders", "whole-court" } };

    // Ruling 108: Mortal Strike during a round only in round 3.
    constexpr bool MortalStrikeIn(std::uint32_t round)
    {
        return round == 2;
    }

    // The Fengus knight can be hit by the players' controls in the rounds he chases (D12's contract).
    constexpr bool FengusChasesIn(std::uint32_t round)
    {
        return round == 0 || round == 3;
    }

    // ---- HM16 sudden death ------------------------------------------------------------------------------------------

    // The extra damage `sinceMs` after sudden death began: 10% at once, 10% more every 10 s, held at the anger ceiling.
    constexpr float SuddenExtraPct(std::uint64_t sinceMs)
    {
        float const pct = Tune::kSuddenStepPct * float(1 + sinceMs / Tune::kSuddenStepMs);
        return std::min(pct, float(DireMaulGordok::Tune::kAngerCeilingPct));
    }

    // ---- rule 18 numbers: the kill-time model (R15 B: reported only, sudden death stays the spec's) -----------------
    //
    // The King is targetable outside the rounds only (ruling 110): 0-20, 40-65, 87.5-115, 164-185 s and from 215 s.
    // Each window loses the bots' retarget (2 s) and the King's own moves cost a share of uptime (85%). Bots deal half
    // the spec's group DPS (handoff section 3.6: 5,550 for hard mode, 2,775 for bots); the margin runs them at 85%.
    namespace Model
    {
        std::uint32_t constexpr kSpecGroupDps = 5550;
        std::uint32_t constexpr kBotGroupDps = kSpecGroupDps / 2;      // 2,775
        std::uint32_t constexpr kUptimePct = 85;
        std::uint32_t constexpr kMarginPct = 85;
        std::uint32_t constexpr kRetargetMs = 2000;
        std::uint32_t constexpr kHealth = DireMaulGordok::Tune::kKingHealth(DireMaulGordok::Tier::HardMode);

        // The windows before the final round ends, as [from, to) on the fight clock (rounds at their nominal times).
        struct Window
        {
            std::uint32_t fromMs = 0;
            std::uint32_t toMs = 0;
        };

        inline std::array<Window, 4> constexpr kWindows{ {
            { 0, Tune::kRoundStartMs[0] },
            { RoundNominalEndMs(0), Tune::kRoundStartMs[1] },
            { RoundNominalEndMs(1), Tune::kRoundStartMs[2] },
            { RoundNominalEndMs(2), Tune::kRoundStartMs[3] },
        } };

        // Milliseconds of damage the bots land before the final round ends (each window less the retarget).
        constexpr std::uint32_t DamageMsBeforeKillWindow()
        {
            std::uint32_t ms = 0;
            for (Window const& w : kWindows)
                ms += w.toMs > w.fromMs + kRetargetMs ? w.toMs - w.fromMs - kRetargetMs : 0;
            return ms;
        }

        // When a group of `groupDps` at `pct` percent (of uptime times margin, in hundredths of a percent) kills him,
        // on the fight clock (ms), with no sudden death. The kill window opens at the final round's end.
        constexpr std::uint64_t KillMs(std::uint32_t groupDps, std::uint32_t effectivePctHundredths)
        {
            // damage per second, times 10,000 (effectivePctHundredths is out of 10,000)
            std::uint64_t const rate = std::uint64_t(groupDps) * effectivePctHundredths;
            std::uint64_t const before = rate * DamageMsBeforeKillWindow() / 1000;
            std::uint64_t const need = std::uint64_t(kHealth) * 10000;
            std::uint64_t const open = RoundNominalEndMs(3) + kRetargetMs;
            if (before >= need)
                return 0;   // dead before the kill window (the model's question is only the window's end)
            return open + ((need - before) * 1000 + rate - 1) / rate;
        }

        constexpr std::uint64_t BotKillMs()            // bots, uptime and margin
        {
            return KillMs(kBotGroupDps, kUptimePct * kMarginPct);
        }

        constexpr std::uint64_t BotKillNoMarginMs()    // bots, uptime only
        {
            return KillMs(kBotGroupDps, kUptimePct * 100);
        }

        constexpr std::uint64_t SpecKillMs()           // the spec's group, uptime only
        {
            return KillMs(kSpecGroupDps, kUptimePct * 100);
        }

    }

    namespace Tune
    {
        // R15 B (user 2026-12-07): the spec's 245 s (was 365 s, R1 B's bot retune). Hard modes are human-only (Da
        // Court needs Slip'kik's humans-only favor), so bots never meet this clock; a spec-rate group kills about
        // 16 s before it (Model::SpecKillMs). 460,000 health stays (ruling 111, above heroic's 350,000).
        std::uint32_t constexpr kSuddenDeathMs = kSuddenDeathSpecMs;
        static_assert(kSuddenDeathMs == 245000, "R15 B: the spec's sudden death");
        static_assert(Model::SpecKillMs() < kSuddenDeathMs, "a spec-rate human group kills before sudden death");
        static_assert(kSuddenDeathMs > RoundNominalEndMs(kRoundCount - 1), "sudden death after the final round");
    }

    // ---- HM13 the Yank's geometry -----------------------------------------------------------------------------------

    // Where a yanked player lands: kYankLandYd from the King toward where they stood.
    inline Vec2 YankLanding(Vec2 king, Vec2 player)
    {
        float const d = DungeonKit::Distance(king, player);
        if (d < 0.01f)
            return king;
        return DungeonKit::Advance(king, DungeonKit::BearingTo(king, player), Tune::kYankLandYd);
    }

    // A trap on the floor, as the drag sees it.
    struct FloorTrap
    {
        std::uint32_t id = 0;
        Vec2 at;
        float radius = 0.f;
    };

    // The traps the drag from `from` to `to` passes through (its path within a trap's radius), in the order met.
    inline std::vector<std::uint32_t> TrapsOnDrag(Vec2 from, Vec2 to, std::span<FloorTrap const> traps)
    {
        std::vector<std::pair<float, std::uint32_t>> met;
        for (FloorTrap const& t : traps)
        {
            float along = 0.f;
            if (DungeonKit::SegmentDistance(from, to, t.at, &along) <= t.radius)
                met.emplace_back(along, t.id);
        }
        std::sort(met.begin(), met.end());
        std::vector<std::uint32_t> out;
        for (auto const& m : met)
            out.push_back(m.second);
        return out;
    }

    // The drag's flight (ms) over `yd` yards.
    inline std::uint32_t YankFlightMs(float yd)
    {
        return std::uint32_t(std::max(0.f, yd) / Tune::kYankSpeedXY * 1000.f) + 100;
    }

    // ---- HM9 the leap's pick ----------------------------------------------------------------------------------------

    // A leap's candidates: every player but the chased (Fengus's mark); everyone when only marked players are left.
    inline std::vector<std::size_t> LeapCandidates(std::vector<bool> const& marked)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < marked.size(); ++i)
            if (!marked[i])
                out.push_back(i);
        if (out.empty())
            for (std::size_t i = 0; i < marked.size(); ++i)
                out.push_back(i);
        return out;
    }

    // ---- HM1 the circle ---------------------------------------------------------------------------------------------

    inline bool OutOfBounds(Vec2 p)
    {
        return DungeonKit::Distance(p, DireMaulGordok::kCircleCenter) > DireMaulGordok::kCircleRadiusYd;
    }
}

#endif

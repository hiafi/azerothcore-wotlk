/*
 * mod-dungeon-bosses, Dire Maul D13: Guard Slip'kik (14323), pure half (no engine headers; host test
 * tests/dire_maul_slipkik_test.cpp).
 * Build spec docs/dungeons/dire-maul-3-north.md "Guard Slip'kik" (GS1-GS13, Build spec 888-951), the favor frame (north
 * doc 45-84), hub rulings 80-84, 104, 105, 108, 112, 119, 121; Da Court HM11 (north doc 1426-1570, 1687); handoff
 * section 3.5 D13 digest, 3.6 (numbers), 3.8 (his hall, NAVMESH North 4: 152 by 93 with one 66 sq yd column) and
 * section 10 (every section 7 recommendation taken).
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsSlipkik; apps/dbc-tools source/npcs/dire_maul/
 * guard_slipkik.py declares the same ids), the trap objects, the Fire patch stalker, his and Knot's text groups, the
 * drill tags G1-N's row 13 and row 16 read, every percent and timer (`namespace Tune`, rule 24), the beat clock (rule
 * 11), his hall (the floor box, the column, the z band), the Ice Trap spot (5 yd behind a player, away from him), the
 * three kinds, the wire partner (the nearest standing trap within 25 yd), the path rules (a Yank, a throw or a step
 * across a trap or a wire), the detour round the Fixed Trap (GS13), the favor's ledger (Trap Parts, Knot's repair,
 * Caught, the yield at 10%) and Da Court's web (`namespace Court`, HM11).
 *
 * Frame: WoW's map axes (+x north, +y west); orientation o points along (cos o, sin o).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_SLIPKIK_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_SLIPKIK_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace DireMaulSlipkik
{
    using DireMaulRework::kSpellsSlipkik;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    float constexpr kPi = DungeonKit::kPi;
    float constexpr kTwoPi = DungeonKit::kTwoPi;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (218140-218165; guard_slipkik.py). 218166-218199 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum SlipkikSpells : std::uint32_t
    {
        SPELL_TRAP_THROW_LOOK   = kSpellsSlipkik.first + 0,     // GS1 the toss on him (look)
        SPELL_ICE_TRAP_HIT      = kSpellsSlipkik.first + 1,     // GS1 the Ice Trap's hit (resolve copy, Frost)
        SPELL_ICE_ROOT          = kSpellsSlipkik.first + 2,     // GS1 frozen in place 6 s (root, Magic: dispel list)
        SPELL_FIRE_TRAP_HIT     = kSpellsSlipkik.first + 3,     // GS2 H the Fire trap's hit (resolve copy, Fire)
        SPELL_FIRE_PATCH_HIT    = kSpellsSlipkik.first + 4,     // GS2 H the 6 yd patch's tick (resolve copy, Fire)
        SPELL_FIRE_PATCH_LOOK   = kSpellsSlipkik.first + 5,     // GS2 H the patch's fire on its stalker (20 s)
        SPELL_SPRING_TRAP_HIT   = kSpellsSlipkik.first + 6,     // GS2 H the Spring trap's hit (resolve copy, Physical)
        SPELL_ICE_SCRIPT_HIT    = kSpellsSlipkik.first + 7,     // a trap sprung by a wire, a Yank or a throw (Frost)
        SPELL_FIRE_SCRIPT_HIT   = kSpellsSlipkik.first + 8,     // the same for a Fire trap (Fire)
        SPELL_SPRING_SCRIPT_HIT = kSpellsSlipkik.first + 9,     // the same for a Spring trap (Physical)
        SPELL_CHARGE_MARK       = kSpellsSlipkik.first + 10,    // GS4 the 2 s mark over the marked player
        SPELL_CHARGE_HIT        = kSpellsSlipkik.first + 11,    // GS4 the 6 yd lane's hit (resolve copy, Physical)
        SPELL_CHARGE_LOOK       = kSpellsSlipkik.first + 12,    // GS4 the charge on him (SV 4259)
        SPELL_YANK_CAST         = kSpellsSlipkik.first + 13,    // GS5 the 1.5 s bar at the farthest player (the hook)
        SPELL_YANK_HIT          = kSpellsSlipkik.first + 14,    // GS5 the drag's hit (script hit, Physical)
        SPELL_GOTCHA_CAST       = kSpellsSlipkik.first + 15,    // GS6 the 3 s overhead wind-up (must land)
        SPELL_GOTCHA_HIT        = kSpellsSlipkik.first + 16,    // GS6 the 4 yd circle's hit (resolve copy, Physical)
        SPELL_TRAP_PARTS        = kSpellsSlipkik.first + 17,    // GS7 Trap Parts on a player (stacks, not dispellable)
        SPELL_DISARM            = kSpellsSlipkik.first + 18,    // GS7 the player's 3 s use of an armed trap
        SPELL_DISARMED          = kSpellsSlipkik.first + 19,    // GS7 the hidden marker a finished disarm leaves
        SPELL_CAUGHT            = kSpellsSlipkik.first + 20,    // GS9 frozen in his own trap 6 s (look; the hold is
                                                                //     script: SetControlled, rule 8)
        SPELL_FRENZY            = kSpellsSlipkik.first + 21,    // GS10 normal: +50% attack speed, +30% damage
        SPELL_FRENZY_HEROIC     = kSpellsSlipkik.first + 22,    // GS10 heroic: +75%, +40%
        SPELL_COURT_TRAP_HIT    = kSpellsSlipkik.first + 23,    // HM11 Da Court: a web trap's hit (resolve copy, Frost)
        SPELL_COURT_SPRUNG_HIT  = kSpellsSlipkik.first + 24,    // HM11 the last beat: 8 yd round each trap (resolve)
        SPELL_COURT_WIRE_HIT    = kSpellsSlipkik.first + 25,    // HM11 a web wire crossed (script hit, Frost)
    };
    std::uint32_t constexpr kSpellsUsed = 26;
    static_assert(kSpellsSlipkik.first + kSpellsUsed - 1 <= kSpellsSlipkik.last, "D13 spells outside the slice");

    // Stock spells he keeps (rule 16: cast as they are, never edited).
    std::uint32_t constexpr SPELL_STOCK_STRIKE = 15580;         // GS12 Strike on the tank (stock weapon damage)
    std::uint32_t constexpr SPELL_STOCK_SAVVY = 22820;          // his stock gossip buff (menu 5733), kept

    // ----------------------------------------------------------------------------------------------------------------
    // Units and objects (handoff section 3.3: creatures 301705-301709 and objects 301517-301519 are D13's)
    // ----------------------------------------------------------------------------------------------------------------
    enum SlipkikCreatures : std::uint32_t
    {
        NPC_FIRE_PATCH = 301705,                                // GS2 H the burning patch's stalker (rule 31)
    };

    enum class TrapKind : std::uint8_t
    {
        Ice = 0,
        Fire = 1,
        Spring = 2,
    };
    std::uint32_t constexpr kTrapKinds = 3;

    // The trap objects by kind (blue, red, yellow): GOOBER 10 with the kit's job script (the disarm), not selectable
    // until the trap arms (KT-DM's ObjectJobs clears the flag).
    inline constexpr std::uint32_t TrapObjectOf(TrapKind kind)
    {
        return DireMaulRework::GO_SLIPKIK_TRAP_FIRST + std::uint32_t(kind);
    }
    static_assert(DireMaulRework::GO_SLIPKIK_TRAP_FIRST + kTrapKinds - 1 == 301519,
        "D13 objects outside 301517-301519");

    std::uint32_t constexpr GO_BROKEN_TRAP = 179485;            // stock, in place (DB guid 159): quest 1193
    std::uint32_t constexpr GO_FIXED_TRAP = 179512;             // stock, summoned by the repair (GS8)
    std::uint32_t constexpr kStockGossipMenu = 5733;            // his stock gossip (Slip'kik's Savvy 22820)

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; groups 0 and 1 are his stock lines, kept)
    // ----------------------------------------------------------------------------------------------------------------
    enum SlipkikTexts : std::uint8_t
    {
        EMOTE_FRENZY    = 0,    // stock: "%s goes into a frenzy!" (GS10)
        SAY_DOH         = 1,    // stock: "Doh!" (GS9)
        YELL_AGGRO      = 2,    // "Slip'kik see you coming. Slip'kik see EVERYTHING coming."
        YELL_TRAP       = 3,    // "Watch your feet. Heh." (GS1, now and then; Da Court's call before the last beat)
        YELL_YANK       = 4,    // "Come here, little one." (GS5)
        YELL_GOTCHA     = 5,    // "Gotcha! Slip'kik so smart." (GS6)
        YELL_SMASH      = 6,    // "No more clever! SLIP'KIK SMASH!" (GS10)
        YELL_YIELD      = 7,    // "Okay. You more savvy dan Slip'kik. Don't tell da king about da trap." (GS11)
        YELL_DEATH      = 8,    // "Slip'kik... not see dat coming."
        SAY_KNOW_STEP   = 9,    // "Slip'kik know where he step." (GS13, the fallback only)
    };

    // Knot Thimblejack (14338): group 0 is his stock thanks line; these follow it.
    enum KnotTexts : std::uint8_t
    {
        KNOT_YELL_PULL  = 1,    // "Psst! His traps come apart!"
        KNOT_YELL_PARTS = 2,    // "Hey $n, over here, I can help you reuse that!" (the spec's %s is the player: $n)
        KNOT_YELL_DONE  = 3,    // "Done! He only stops looking down when he gloats. Make him gloat!" (GS8)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Drill tags (G1-N's table, STAGE-G1-N-REPORT.md: North owns 550-639; D13's block 576-587, Da Court 626-628)
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kTagIceTrap = 576;      // GS1 an Ice Trap, a 4 yd mine (root)
    std::uint32_t constexpr kTagFireTrap = 577;     // GS2 H a Fire trap, a 4 yd mine
    std::uint32_t constexpr kTagFirePatch = 578;    // GS2 H the Fire trap's 6 yd patch, 20 s
    std::uint32_t constexpr kTagSpringTrap = 579;   // GS2 H a Spring trap, a 4 yd mine (thrown 20 yd)
    std::uint32_t constexpr kTagTripwire = 580;     // GS3 H a 1 yd wire between two traps (persistent, a judge)
    std::uint32_t constexpr kTagShieldCharge = 581; // GS4 the 6 yd lane to a marked player
    std::uint32_t constexpr kTagYank = 582;         // GS5 the standing clear line to the farthest player (no damage)
    std::uint32_t constexpr kTagGotcha = 584;       // GS6 4 yd on the frozen player
    std::uint32_t constexpr kTagYankMark = 585;     // live only: the 1.5 s Yank telegraph line (no damage)
    std::uint32_t constexpr kTagCourtTrap = 626;    // HM11 Da Court: a web Ice Trap, 4 yd mine (root)
    std::uint32_t constexpr kTagCourtWire = 627;    // HM11 a web wire (persistent, a judge)
    std::uint32_t constexpr kTagCourtSprung = 628;  // HM11 a trap sprung on the last beat, 8 yd

    inline constexpr std::uint32_t TrapTagOf(TrapKind kind)
    {
        return kind == TrapKind::Fire ? kTagFireTrap : kind == TrapKind::Spring ? kTagSpringTrap : kTagIceTrap;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Section 3.6 (the spec's health; the heroic body is WP-H's template).
        inline constexpr NH<std::uint32_t> kBossHealth{ 160000, 260000 };

        // GS1 Ice Trap, GS2 the three kinds
        std::uint32_t constexpr kTrapFirstMs = 6000;
        inline constexpr NH<std::uint32_t> kTrapEveryMs{ 8000, 6000 };
        std::uint32_t constexpr kTrapArmMs = 2000;
        std::uint32_t constexpr kTrapGraceMs = 300;             // a touch: inside this long sets it off
        float constexpr kTrapRadiusYd = 4.f;
        float constexpr kTrapBehindYd = 5.f;                    // 5 yd behind the player, away from him
        float constexpr kTrapClearanceYd = 2.f;                 // NAVMESH: the spot keeps 2 yd of floor round it
        inline constexpr std::array<float, 7> kTrapTurnDeg{ { 0.f, 30.f, -30.f, 60.f, -60.f, 90.f, -90.f } };
        float constexpr kTrapMinCenterYd = 8.f;                 // a new trap's center this far from a standing one's
        std::uint32_t constexpr kTrapYellEvery = 3;             // "Watch your feet. Heh." every third throw
        std::uint32_t constexpr kTrapCeiling = 40;              // rule 48: the technical ceiling, logged when reached
        inline constexpr NH<float> kIcePct{ 30.f, 40.f };
        std::uint32_t constexpr kRootMs = 6000;                 // ruling 112: a 6 s root (Magic)
        float constexpr kFirePct = 40.f;                        // heroic only
        float constexpr kFirePatchYd = 6.f;
        std::uint32_t constexpr kFirePatchMs = 20000;
        std::uint32_t constexpr kFirePatchTickMs = 1000;
        float constexpr kFirePatchPct = 20.f;                   // a second
        float constexpr kSpringPct = 30.f;                      // heroic only
        float constexpr kSpringThrowYd = 20.f;
        float constexpr kThrowSpeedZ = 7.f;

        // GS3 Tripwires (heroic)
        float constexpr kWireMaxYd = 25.f;
        float constexpr kWireWidthYd = 1.f;
        std::uint32_t constexpr kWireTickMs = 500;              // the bots' judge tick (no damage)

        // GS4 Shield Charge
        std::uint32_t constexpr kChargeFirstMs = 10000;
        std::uint32_t constexpr kChargeEveryMs = 14000;
        std::uint32_t constexpr kChargeMarkMs = 2000;
        float constexpr kChargeWidthYd = 6.f;
        inline constexpr NH<float> kChargePct{ 50.f, 70.f };
        float constexpr kChargeThrowYd = 15.f;
        float constexpr kChargeMinYd = 4.f;                     // a lane shorter than this: another player, or none
        float constexpr kChargeSpeedYdPerSec = 42.f;            // SPEED_CHARGE

        // GS5 Yank
        std::uint32_t constexpr kYankFirstMs = 16000;
        std::uint32_t constexpr kYankEveryMs = 18000;
        std::uint32_t constexpr kYankMarkMs = 1500;
        inline constexpr NH<float> kYankPct{ 20.f, 30.f };
        float constexpr kYankLandYd = 2.5f;                     // dragged to this far in front of him
        float constexpr kYankSpeedXY = 30.f;
        float constexpr kYankLineYd = 1.f;                      // the shown line's width
        float constexpr kYankMaxRangeYd = 35.f;                 // the bots' standing line keeps the carrier in range
        std::uint32_t constexpr kYankRepickMs = 1000;           // the standing line's carrier re-picked this often
        float constexpr kYankStickYd = 3.f;                     // BM-D3 ClearLine::kDefaultStickYd

        // GS6 Gotcha
        std::uint32_t constexpr kGotchaCastMs = 3000;
        float constexpr kGotchaRadiusYd = 4.f;
        inline constexpr NH<float> kGotchaPct{ 60.f, 90.f };
        float constexpr kGotchaReachYd = 3.f;                   // he winds up from this far from the frozen player
        std::uint32_t constexpr kGotchaWalkMaxMs = 8000;        // a walk that has not arrived by then gives up

        // GS7 Take a trap apart, GS8 Knot's repair
        std::uint32_t constexpr kDisarmMs = 3000;
        float constexpr kDisarmRangeYd = 7.f;                   // the trap's 4 yd plus the spec's 3 yd beside it
        std::uint32_t constexpr kPartsNeeded = 3;
        float constexpr kKnotHandYd = 6.f;                      // a carrier this close to Knot hands the parts over
        std::uint32_t constexpr kPartsCeiling = 9;              // the aura's stack ceiling (DT CumulativeAura)

        // GS9 Caught, GS10 Frenzy, GS11 the yield
        std::uint32_t constexpr kCaughtMs = 6000;
        float constexpr kFixedTrapRadiusYd = 4.f;
        inline constexpr NH<float> kFrenzyHastePct{ 50.f, 75.f };
        inline constexpr NH<float> kFrenzyDamagePct{ 30.f, 40.f };
        float constexpr kYieldPct = 10.f;

        // GS12 Strike (stock 15580 on the tank)
        std::uint32_t constexpr kStrikeFirstMinMs = 3000;
        std::uint32_t constexpr kStrikeFirstMaxMs = 5000;
        std::uint32_t constexpr kStrikeEveryMinMs = 5000;
        std::uint32_t constexpr kStrikeEveryMaxMs = 8000;

        // GS13 Around the Fixed Trap
        float constexpr kDetourAvoidYd = 6.f;                   // his straight line within this of the trap: detour
        float constexpr kDetourOffsetYd = 7.f;                  // the point beside it
        std::uint32_t constexpr kDetourCheckMs = 500;

        std::uint32_t constexpr kPollMs = 250;                  // players' steps (wires), Knot's hand-in
        std::uint32_t constexpr kRetryMs = 1000;                // rule 15: a refused bar tries again in 1 s
        std::uint32_t constexpr kReassertMs = 1000;             // rule 25

        static_assert(kTrapArmMs >= DireMaulRework::kWarningFloorMs, "GS1 warning under the 1.5 s floor");
        static_assert(kChargeMarkMs >= DireMaulRework::kWarningFloorMs, "GS4 warning under the 1.5 s floor");
        static_assert(kYankMarkMs >= DireMaulRework::kWarningFloorMs, "GS5 warning under the 1.5 s floor");
        static_assert(kGotchaCastMs >= DireMaulRework::kWarningFloorMs, "GS6 warning under the 1.5 s floor");
        static_assert(kTrapBehindYd > kTrapRadiusYd, "the player stands outside the trap thrown behind them");
        static_assert(kRootMs == 6000 && kCaughtMs == 6000, "the spec's 6 s root and 6 s freeze");
    }

    // The next due time of a periodic beat (rule 11, RB-17): never starves another, never fires twice at once.
    inline std::uint64_t NextDue(std::uint64_t due, std::uint64_t period, std::uint64_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // GS2: the kind of the n-th trap of the pull (0-based). Normal: always Ice. Heroic: Ice, Fire, Spring, in turn.
    inline TrapKind KindOfThrow(std::uint32_t n, bool heroic)
    {
        return heroic ? TrapKind(n % kTrapKinds) : TrapKind::Ice;
    }

    inline float TrapPct(TrapKind kind, bool heroic)
    {
        switch (kind)
        {
            case TrapKind::Fire: return Tune::kFirePct;
            case TrapKind::Spring: return Tune::kSpringPct;
            default: return Tune::kIcePct(heroic);
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His hall (NAVMESH North 4, "north_slip.out", 2026-12-07): 152 by 93, x 448.2..600.2 by y 520.8..613.8, walls on
    // 227 of 232 samples, one 66 sq yd column at (488.6, 591.0) (9.5 by 13.5). No drop.
    // ----------------------------------------------------------------------------------------------------------------
    struct Spot
    {
        float x;
        float y;
        float z;
    };

    Spot constexpr kSpawn{ 550.4f, 533.7f, -25.32f };           // creature 248080
    Spot constexpr kBrokenTrapSpot{ 558.8f, 550.1f, -25.40f };  // gameobject 159 (179485); the Fixed Trap goes here
    Spot constexpr kKnotSpot{ 580.9f, 523.7f, -25.40f };        // creature 247501 (Knot, chained)
    float constexpr kFloorZ = -25.32f;                          // rule 51: the DB / vmap floor
    float constexpr kHallZMin = -29.f;                          // the hall's z band (S0's kRooms row)
    float constexpr kHallZMax = -21.f;
    float constexpr kHallMinX = 448.2f;
    float constexpr kHallMaxX = 600.2f;
    float constexpr kHallMinY = 520.8f;
    float constexpr kHallMaxY = 613.8f;
    float constexpr kHallInsetYd = 1.f;                         // spots and landings stay this far inside the walls
    // The column (rule 50): its 9.5 by 13.5 footprint.
    float constexpr kColumnMinX = 483.85f;
    float constexpr kColumnMaxX = 493.35f;
    float constexpr kColumnMinY = 584.25f;
    float constexpr kColumnMaxY = 597.75f;

    inline std::vector<Vec2> HallPolygon()
    {
        float const i = kHallInsetYd;
        return { { kHallMinX + i, kHallMinY + i }, { kHallMaxX - i, kHallMinY + i }, { kHallMaxX - i, kHallMaxY - i },
            { kHallMinX + i, kHallMaxY - i } };
    }

    inline std::vector<Vec2> ColumnPolygon()
    {
        return { { kColumnMinX, kColumnMinY }, { kColumnMaxX, kColumnMinY }, { kColumnMaxX, kColumnMaxY },
            { kColumnMinX, kColumnMaxY } };
    }

    // His leash and the bots' bounds: the hall box with its z band (the column is an obstacle, not a hole the bounds
    // carry: spots avoid it through OnHallFloor).
    inline Arena SlipkikHallArena()
    {
        return Arena(ArenaRegion::Polygon(HallPolygon(), kHallZMin, kHallZMax));
    }

    // Is `p` on the hall floor with `clearance` yd of floor round it (inside the walls, off the column)?
    inline bool OnHallFloor(Vec2 p, float clearance = 0.f)
    {
        float const c = std::max(0.f, clearance);
        if (p.x < kHallMinX + kHallInsetYd + c || p.x > kHallMaxX - kHallInsetYd - c
            || p.y < kHallMinY + kHallInsetYd + c || p.y > kHallMaxY - kHallInsetYd - c)
            return false;
        return !(p.x > kColumnMinX - c && p.x < kColumnMaxX + c && p.y > kColumnMinY - c && p.y < kColumnMaxY + c);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Segments and circles (named apart from the kit's helpers: argument-dependent lookup offers them to every Vec2
    // call)
    // ----------------------------------------------------------------------------------------------------------------

    inline float SlipCross(Vec2 o, Vec2 a, Vec2 b)
    {
        return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x);
    }

    // Do the segments a-b and c-d meet (touching counts)?
    inline bool SlipSegmentsMeet(Vec2 a, Vec2 b, Vec2 c, Vec2 d)
    {
        float const d1 = SlipCross(c, d, a);
        float const d2 = SlipCross(c, d, b);
        float const d3 = SlipCross(a, b, c);
        float const d4 = SlipCross(a, b, d);
        if (((d1 > 0.f && d2 < 0.f) || (d1 < 0.f && d2 > 0.f)) && ((d3 > 0.f && d4 < 0.f) || (d3 < 0.f && d4 > 0.f)))
            return true;
        float constexpr eps = 1e-4f;
        auto onSeg = [](Vec2 p, Vec2 q, Vec2 r)
        {
            return std::min(p.x, q.x) - 1e-4f <= r.x && r.x <= std::max(p.x, q.x) + 1e-4f
                && std::min(p.y, q.y) - 1e-4f <= r.y && r.y <= std::max(p.y, q.y) + 1e-4f;
        };
        return (std::fabs(d1) < eps && onSeg(c, d, a)) || (std::fabs(d2) < eps && onSeg(c, d, b))
            || (std::fabs(d3) < eps && onSeg(a, b, c)) || (std::fabs(d4) < eps && onSeg(a, b, d));
    }

    // The shortest distance between segments a-b and c-d (0 when they meet).
    inline float SlipSegmentGap(Vec2 a, Vec2 b, Vec2 c, Vec2 d)
    {
        if (SlipSegmentsMeet(a, b, c, d))
            return 0.f;
        return std::min({ DungeonKit::SegmentDistance(c, d, a), DungeonKit::SegmentDistance(c, d, b),
            DungeonKit::SegmentDistance(a, b, c), DungeonKit::SegmentDistance(a, b, d) });
    }

    // Does the segment a-b pass within `r` of `center`?
    inline bool SlipSegmentNearPoint(Vec2 a, Vec2 b, Vec2 center, float r)
    {
        return DungeonKit::SegmentDistance(a, b, center) <= r;
    }

    // GS9 (F-1e, R-1-N Minor 9, provisional Q3): a Gotcha walk step that ENTERS the Fixed Trap's circle (it started
    // outside it). A Slip'kik parked on the trap is not caught: only after he has left the circle can a walk catch him.
    inline bool SlipEntersCircle(Vec2 from, Vec2 to, Vec2 center, float r)
    {
        return DungeonKit::Distance(from, center) > r && SlipSegmentNearPoint(from, to, center, r);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS1 the Ice Trap's spot: 5 yd behind the player on the side away from him. NAVMESH: 23% of straight-behind spots
    // are off the floor, so the spot turns 30, 60 then 90 degrees either way before the player is skipped; it keeps
    // 2 yd of floor round it, stays off the column and its circle clear of every standing trap's.
    // ----------------------------------------------------------------------------------------------------------------
    inline std::optional<Vec2> TrapSpotBehind(Vec2 boss, Vec2 player, std::span<Vec2 const> standing)
    {
        float const away = DungeonKit::Distance(boss, player) > 0.01f ? DungeonKit::BearingTo(boss, player) : 0.f;
        for (float turn : Tune::kTrapTurnDeg)
        {
            Vec2 const at = DungeonKit::Advance(player, away + turn * kPi / 180.f, Tune::kTrapBehindYd);
            if (!OnHallFloor(at, Tune::kTrapClearanceYd))
                continue;
            bool clear = true;
            for (Vec2 const& t : standing)
                if (DungeonKit::Distance(at, t) < Tune::kTrapMinCenterYd)
                {
                    clear = false;
                    break;
                }
            if (clear)
                return at;
        }
        return std::nullopt;
    }

    // GS3: the wire partner of a new trap: the nearest standing trap within 25 yd (index into `standing`).
    inline std::optional<std::size_t> WirePartner(Vec2 fresh, std::span<Vec2 const> standing,
        float maxYd = Tune::kWireMaxYd)
    {
        std::optional<std::size_t> best;
        float bestD = maxYd;
        for (std::size_t i = 0; i < standing.size(); ++i)
        {
            float const d = DungeonKit::Distance(fresh, standing[i]);
            if (d <= bestD + 1e-4f && d > 0.01f && (!best || d < bestD))
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The path rules: a Yank (dragged), a throw (the Charge, a Spring trap) or a step crosses traps and wires.
    // ----------------------------------------------------------------------------------------------------------------
    struct TrapOnFloor
    {
        std::uint32_t id = 0;
        Vec2 at;
        bool armed = false;
    };

    struct WireOnFloor
    {
        std::uint32_t id = 0;
        std::uint32_t a = 0;        // trap ids
        std::uint32_t b = 0;
        Vec2 from;
        Vec2 to;
        bool live = false;          // shown (both traps armed)
    };

    struct PathSprings
    {
        std::vector<std::uint32_t> traps;   // trap ids sprung on the mover, nearest the path's start first
        std::vector<std::uint32_t> wires;   // wire ids crossed
    };

    // The armed traps whose 4 yd circle the path from `from` to `to` passes through, and the live wires it crosses
    // (a wire's traps are sprung too); every trap once, ordered by the distance along the path.
    inline PathSprings SpringsOnPath(Vec2 from, Vec2 to, std::span<TrapOnFloor const> traps,
        std::span<WireOnFloor const> wires, float trapRadius = Tune::kTrapRadiusYd,
        float wireHalfWidth = Tune::kWireWidthYd / 2.f)
    {
        PathSprings out;
        std::vector<std::pair<float, std::uint32_t>> hit;
        auto add = [&hit](std::uint32_t id, float along)
        {
            for (auto& h : hit)
                if (h.second == id)
                {
                    h.first = std::min(h.first, along);
                    return;
                }
            hit.push_back({ along, id });
        };
        for (TrapOnFloor const& t : traps)
        {
            if (!t.armed)
                continue;
            float along = 0.f;
            if (DungeonKit::SegmentDistance(from, to, t.at, &along) <= trapRadius)
                add(t.id, along);
        }
        for (WireOnFloor const& w : wires)
        {
            if (!w.live || SlipSegmentGap(from, to, w.from, w.to) > wireHalfWidth)
                continue;
            out.wires.push_back(w.id);
            float along = 0.f;
            DungeonKit::SegmentDistance(from, to, w.from, &along);
            float alongB = 0.f;
            DungeonKit::SegmentDistance(from, to, w.to, &alongB);
            float const at = std::min(along, alongB);
            add(w.a, at);
            add(w.b, at);
        }
        std::sort(hit.begin(), hit.end(), [](auto const& l, auto const& r)
        {
            return l.first < r.first || (l.first == r.first && l.second < r.second);
        });
        for (auto const& h : hit)
            out.traps.push_back(h.second);
        return out;
    }

    // A throw's landing: `yd` along `bearing` from `from`, shortened at the hall's walls and the column (rule 44),
    // never below 0. Steps of 0.5 yd keep it on the floor.
    inline float ThrowLength(Vec2 from, float bearing, float yd)
    {
        float best = 0.f;
        for (float s = 0.5f; s <= yd + 1e-3f; s += 0.5f)
        {
            if (!OnHallFloor(DungeonKit::Advance(from, bearing, s)))
                break;
            best = s;
        }
        return best;
    }

    // GS4 (F-1e, R-1-N nit): the Shield Charge's lane from `from` to the player at `to`, cut at the column and the
    // walls (the charge has no path, so it never runs through the column): the full distance when the lane is clear.
    inline float ChargeLaneLength(Vec2 from, Vec2 to)
    {
        float const full = DungeonKit::Distance(from, to);
        if (full < 0.01f)
            return 0.f;
        float const clear = ThrowLength(from, DungeonKit::BearingTo(from, to), full);
        return clear >= full - 0.5f ? full : clear;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GS13 Around the Fixed Trap: when his straight line to where he goes passes within kDetourAvoidYd of the trap,
    // the point kDetourOffsetYd beside it on his side of the line (the side nearer his own line), on the floor;
    // nullopt when the line misses it, when he or the goal is inside the avoid circle, or no side is on the floor.
    // ----------------------------------------------------------------------------------------------------------------
    inline std::optional<Vec2> DetourPoint(Vec2 from, Vec2 to, Vec2 trap, float avoidYd = Tune::kDetourAvoidYd,
        float offsetYd = Tune::kDetourOffsetYd)
    {
        if (DungeonKit::Distance(from, trap) <= avoidYd || DungeonKit::Distance(to, trap) <= avoidYd)
            return std::nullopt;
        float along = 0.f;
        if (DungeonKit::SegmentDistance(from, to, trap, &along) > avoidYd)
            return std::nullopt;
        float const length = DungeonKit::Distance(from, to);
        if (length < 0.01f || along <= 0.f || along >= length)
            return std::nullopt;
        float const dir = DungeonKit::BearingTo(from, to);
        // The side of the line the trap's center is on: go round the other side.
        float const side = SlipCross(from, to, trap) >= 0.f ? -1.f : 1.f;
        for (float s : { side, -side })
        {
            Vec2 const p = DungeonKit::Advance(trap, dir + s * kPi / 2.f, offsetYd);
            if (OnHallFloor(p, 1.f))
                return p;
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The favor (Caught in His Own Trap, hub ruling 82): Trap Parts in, Knot's repair at three, Caught on a Gotcha
    // walk over the Fixed Trap, the Frenzy after, the yield at 10% if he was caught first.
    // ----------------------------------------------------------------------------------------------------------------
    class FavorLedger
    {
    public:
        // A part handed to Knot (or A Broken Trap turned in: one part). True when this makes the third: repair now.
        bool AddPart(std::uint32_t n = 1)
        {
            if (_repaired || !n)
                return false;
            _parts = std::min<std::uint32_t>(Tune::kPartsNeeded, _parts + n);
            if (_parts >= Tune::kPartsNeeded)
            {
                _repaired = true;
                return true;
            }
            return false;
        }

        // GS9: his Gotcha walk crossed the Fixed Trap. False when there is no Fixed Trap or he was caught already.
        bool Catch(float healthPct)
        {
            if (!_repaired || _caught)
                return false;
            _caught = true;
            _caughtAbovePct = healthPct > Tune::kYieldPct;
            return true;
        }

        // GS11: a hit that takes him to or below 10%: he yields (true) only if he was caught above 10%.
        bool YieldsAt(float healthPctAfter) const
        {
            return _caught && _caughtAbovePct && healthPctAfter <= Tune::kYieldPct;
        }

        // A wipe keeps nothing (hub ruling 108: a favor lost by a wipe can be tried again on the next pull); the
        // quest's part stays (`keepQuestPart`: it was turned in for the instance).
        void Reset(bool keepQuestPart)
        {
            _parts = keepQuestPart ? 1u : 0u;
            _repaired = false;
            _caught = false;
            _caughtAbovePct = false;
        }

        std::uint32_t Parts() const { return _parts; }
        bool Repaired() const { return _repaired; }
        bool Caught() const { return _caught; }
        bool Earned() const { return _caught && _caughtAbovePct; }

    private:
        std::uint32_t _parts = 0;
        bool _repaired = false;
        bool _caught = false;
        bool _caughtAbovePct = false;
    };

    // GS6: does he still wind up on the frozen player when he arrives? Only while the ice holds (a dispel or the ice
    // running out before he arrives saves them: the spec's answers).
    inline bool GotchaStillDue(bool rooted, bool alive)
    {
        return rooted && alive;
    }

    // GS6 a Gotcha walk's tick (F-1e, R-1-N M3, provisional Q2, the spec's Q3 wording): a dispel of the root does not
    // end the walk; it runs (and so its Catch check, GS9) to the arrival or the 8 s give-up, and only the blow on
    // arrival is skipped when the player is no longer frozen. A target gone (dead, left the map) ends it at once.
    enum class GotchaStep : std::uint8_t
    {
        Walk,       // keep walking
        WindUp,     // arrived and the player is still frozen: the blow
        Saved,      // arrived and the root is gone: no blow
        GiveUp,     // the 8 s give-up
        Lost,       // the target is dead or gone
    };

    constexpr GotchaStep GotchaWalkStep(bool targetThere, bool rooted, bool arrived, bool timedOut)
    {
        if (!targetThere)
            return GotchaStep::Lost;
        if (timedOut)
            return GotchaStep::GiveUp;
        if (arrived)
            return rooted ? GotchaStep::WindUp : GotchaStep::Saved;
        return GotchaStep::Walk;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Da Court's web (HM11; north doc 1510-1513, 1546, 1551, 1687): three Ice Traps a beat, each joined to the last by
    // a wire (a wired triangle); round 2 throws three triangles on beats 1-3 and springs every trap still standing on
    // beat 9 (8 yd round each); the final round throws two on beats 3-4 and springs them on beat 11. Both spring eight
    // beats after the first throw. A beat that hits is 90%.
    // ----------------------------------------------------------------------------------------------------------------
    namespace Court
    {
        float constexpr kCircleRadiusYd = 35.f;                 // HM1 (hub ruling 107)
        std::uint32_t constexpr kBeatMs = 2500;
        std::uint32_t constexpr kBeatFinalRound = 3;            // args.beat 3: the final round (two triangles)
        std::uint32_t constexpr kTrianglesRound2 = 3;
        std::uint32_t constexpr kTrianglesFinal = 2;
        std::uint32_t constexpr kSpringAfterBeats = 8;          // beat 1 -> 9, beat 3 -> 11
        std::uint32_t constexpr kSpringMs = kSpringAfterBeats * kBeatMs;
        std::uint32_t constexpr kCallMs = kSpringMs - kBeatMs;  // "a call before the last beat": one beat before
        float constexpr kTriangleRadiusYd = 8.f;                // center to each trap (sides 13.9 yd, 5.9 yd gaps)
        float constexpr kTrapRadiusYd = Tune::kTrapRadiusYd;
        std::uint32_t constexpr kArmMs = Tune::kTrapArmMs;
        float constexpr kTrapPct = 90.f;
        float constexpr kWirePct = 90.f;                        // a wire crossed: its two traps sprung, one 90% hit
        float constexpr kSprungRadiusYd = 8.f;
        float constexpr kSprungPct = 90.f;
        float constexpr kEdgeMarginYd = 1.f;                    // every trap's circle inside the circle by this
        float constexpr kReachYd = kCircleRadiusYd + 15.f;      // the round's players: within this of the middle
        std::uint32_t constexpr kPlacementTries = 12;
        std::uint32_t constexpr kObjectLifeSec = kSpringMs / 1000 + 5;

        static_assert(kArmMs >= DireMaulRework::kWarningFloorMs, "HM11 warning under the 1.5 s floor");
        static_assert(kSpringMs - kCallMs >= DireMaulRework::kWarningFloorMs, "HM11 last beat's call too short");
        static_assert(kTriangleRadiusYd * 1.7320508f > 2.f * kTrapRadiusYd + 4.f, "a triangle's gaps are walkable");

        // How many triangles the move throws for `beat` (the call's beat number).
        inline std::uint32_t TrianglesFor(std::uint32_t beat)
        {
            return beat == kBeatFinalRound ? kTrianglesFinal : kTrianglesRound2;
        }

        // The farthest a triangle's center may be from the middle so its three traps stay inside the circle.
        inline float CenterReachYd()
        {
            return kCircleRadiusYd - kTriangleRadiusYd - kTrapRadiusYd - kEdgeMarginYd;
        }

        // A triangle's three trap spots round `center`, the first at `rotation` (radians).
        inline std::array<Vec2, 3> TrianglePoints(Vec2 center, float rotation)
        {
            std::array<Vec2, 3> out{};
            for (std::size_t i = 0; i < 3; ++i)
                out[i] = DungeonKit::Advance(center, rotation + float(i) * kTwoPi / 3.f, kTriangleRadiusYd);
            return out;
        }

        // The triangle's center for a player at `at`: the player's spot pulled in toward the middle until the
        // triangle fits the circle.
        inline Vec2 ClampCenter(Vec2 middle, Vec2 at)
        {
            float const d = DungeonKit::Distance(middle, at);
            float const reach = CenterReachYd();
            if (d <= reach || d < 0.01f)
                return at;
            return DungeonKit::Advance(middle, DungeonKit::BearingTo(middle, at), reach);
        }

        // Does a triangle at (center, rotation) keep its traps clear of the traps already down (circles apart)?
        inline bool TriangleFits(Vec2 center, float rotation, std::span<Vec2 const> down)
        {
            for (Vec2 const& p : TrianglePoints(center, rotation))
                for (Vec2 const& q : down)
                    if (DungeonKit::Distance(p, q) < 2.f * kTrapRadiusYd)
                        return false;
            return true;
        }

        // The triangle's wires: trap i to trap i + 1 (each joined to the last), closed by the third to the first.
        inline std::array<std::pair<std::size_t, std::size_t>, 3> TriangleWires()
        {
            return { { { 0, 1 }, { 1, 2 }, { 2, 0 } } };
        }

        // The move's beats: triangle k is thrown at k beats; the call one beat before the spring; the spring.
        inline std::uint32_t ThrowAtMs(std::uint32_t k)
        {
            return k * kBeatMs;
        }
    }
}

#endif

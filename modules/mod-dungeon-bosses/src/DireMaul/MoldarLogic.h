/*
 * mod-dungeon-bosses, Dire Maul D10: Guard Mol'dar (14326), pure half (no engine headers; host test
 * tests/dire_maul_moldar_test.cpp).
 * Build spec docs/dungeons/dire-maul-3-north.md "Guard Mol'dar" (GM1-GM8, Build spec 236-285), the favor frame (north
 * doc 45-84), hub rulings 60-68, 104, 108, 121, 130; handoff section 3.5 D10 digest, 3.6 (numbers), 3.8 (his pit,
 * NAVMESH North 1), section 7 #20 (the pillar ring, A), #21 (the geometric bait, A), #31 (d: the Charge knockback 8 yd;
 * g: the Door a half circle of 30 yd), #33 (f: the Door's pool on a power bar) and section 10 (every section 7
 * recommendation taken). Da Court's moves (N 1426-1570, HM8 and HM10) are exported through HenchmanMoves.h: their
 * numbers and geometry are `namespace Court` below.
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsMoldar; apps/dbc-tools source/npcs/dire_maul/
 * guard_moldar.py declares the same ids), his game objects (the pillar and its rubble), his text groups, the drill tags
 * G1-N's row 10 and row 16 read, every percent and timer (`namespace Tune`, rule 24), the beat clock (rule 11, RB-17),
 * his pit (the floor polygon from NAVMESH's free runs, the leash box), the pillar ring (section 7 #20 A), the Charge
 * judge (the first standing pillar on a 6 yd lane: the BM-D3 Hide::FirstOnLane rule), the knockback landing, the Door's
 * ledger (GM1, GM3, GM6: the cut, the knee, the cracks, the break), the rises (GM5, GM7: knee, yield or death), the
 * break heal, the Charge cadence and the heroic chain (Battering Ram), and Da Court's lane and Door geometry.
 *
 * Frame: WoW's map axes (+x north, +y west); orientation o points along (cos o, sin o).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_MOLDAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_MOLDAR_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

namespace DireMaulMoldar
{
    using DireMaulRework::kSpellsMoldar;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    float constexpr kPi = DungeonKit::kPi;
    float constexpr kTwoPi = DungeonKit::kTwoPi;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217960-217979; guard_moldar.py). 217980-218019 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum MoldarSpells : std::uint32_t
    {
        SPELL_CHARGE_MARK       = kSpellsMoldar.first + 0,      // GM2 the 2 s mark over the marked player
        SPELL_CHARGE_HIT        = kSpellsMoldar.first + 1,      // GM2 the lane's hit (script hit, Physical)
        SPELL_CHARGE_LOOK       = kSpellsMoldar.first + 2,      // GM2 the charge on him (SV 4259)
        SPELL_PILLAR_HIT_LOOK   = kSpellsMoldar.first + 3,      // GM3 the crash into a pillar (SV 8083)
        SPELL_DAZED             = kSpellsMoldar.first + 4,      // GM3 the 4 s stun shown (the stun is script)
        SPELL_BASH_CAST         = kSpellsMoldar.first + 5,      // GM4 the 2 s bar (Physical, must land)
        SPELL_BASH_HIT          = kSpellsMoldar.first + 6,      // GM4 the half circle's hit (resolve copy, Physical)
        SPELL_BASH_LOCK         = kSpellsMoldar.first + 7,      // GM4 normal: a cast stopped, its school locked 4 s
        SPELL_BASH_LOCK_HEROIC  = kSpellsMoldar.first + 8,      // GM4 heroic: 6 s
        SPELL_MOXIE             = kSpellsMoldar.first + 9,      // GM5 normal: +20% damage and attack speed a stack
        SPELL_MOXIE_HEROIC      = kSpellsMoldar.first + 10,     // GM5 heroic: +25% a stack
        SPELL_KNEE              = kSpellsMoldar.first + 11,     // GM5 the 3 s on a knee (shown; the hold is script)
        SPELL_THE_DOOR          = kSpellsMoldar.first + 12,     // GM1 the Door's tooltip (DUMMY; the cut is script)
        SPELL_DOOR_FRENZY       = kSpellsMoldar.first + 13,     // GM6 normal: +50% attack speed, +30% damage
        SPELL_DOOR_FRENZY_HEROIC = kSpellsMoldar.first + 14,    // GM6 heroic: +75%, +40%
        SPELL_DOOR_OVERHEAL     = kSpellsMoldar.first + 15,     // GM6 the heal past full health (MOD_INCREASE_HEALTH)
        SPELL_DOOR_CRACK_LOOK   = kSpellsMoldar.first + 16,     // GM1 the Door cracks or breaks (SV 32)
        SPELL_COURT_LANE_HIT    = kSpellsMoldar.first + 17,     // HM8 Da Court: the 8 yd lane's hit (resolve copy)
        SPELL_COURT_STOMP_HIT   = kSpellsMoldar.first + 18,     // HM10 Da Court: the full Stomp's hit (resolve copy)
        SPELL_COURT_DOOR_LOOK   = kSpellsMoldar.first + 19,     // HM10 Da Court: the Door planted (SV 8097)
    };
    std::uint32_t constexpr kSpellsUsed = 20;
    static_assert(kSpellsMoldar.first + kSpellsUsed - 1 <= kSpellsMoldar.last, "D10 spells outside the slice");

    // Stock spells he keeps (rule 16: cast as they are, never edited).
    std::uint32_t constexpr SPELL_STOCK_STRIKE = 15580;         // GM8 Strike on the tank (stock weapon damage)

    // ----------------------------------------------------------------------------------------------------------------
    // Game objects (handoff section 3.3: 301510-301511 are D10's; hand SQL templates in this WP's rev)
    // ----------------------------------------------------------------------------------------------------------------
    enum MoldarGameObjects : std::uint32_t
    {
        GO_PILLAR = DireMaulRework::GO_MOLDAR_FIRST + 0,        // a stone pillar (GODI 90035, no collision: s7 #21 A)
        GO_RUBBLE = DireMaulRework::GO_MOLDAR_FIRST + 1,        // a crumbled pillar's rubble (GODI 90036)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; group 0 is his stock frenzy emote, kept)
    // ----------------------------------------------------------------------------------------------------------------
    enum MoldarTexts : std::uint8_t
    {
        EMOTE_FRENZY    = 0,    // stock: "%s goes into a frenzy!" (GM6)
        YELL_AGGRO      = 1,    // "Nobody get past Mol'dar. Nobody get past da Door!"
        YELL_CHARGE     = 2,    // "Mol'dar squish!" (GM2)
        YELL_PILLAR     = 3,    // "Ow! Who put dat dere?" (GM3)
        YELL_RISE_FIRST = 4,    // "Mol'dar not done!" (GM5, the first rise)
        YELL_RISE_LATER = 5,    // "MOL'DAR NOT DONE!" (GM5, later rises)
        EMOTE_CRACK     = 6,    // "%s's shield cracks." (boss emote, type 41, rule 33; at two thirds and one third)
        YELL_BREAK      = 7,    // "Da Door! You break da Door! MOL'DAR SMASH!" (GM6)
        YELL_YIELD      = 8,    // "Okay, okay! You strong. Nobody ever break da Door. Mol'dar give up." (GM7)
        YELL_DEATH      = 9,    // "Mol'dar... done."
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Drill tags (G1-N's table, STAGE-G1-N-REPORT.md: North owns 550-639; D10's block 550-557, Da Court 616-635)
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kTagDoor = 550;         // GM1 the Door: a non-tank in his front half (180, 30 yd)
    std::uint32_t constexpr kTagCharge = 551;       // GM2 the 6 yd lane to the marked player
    std::uint32_t constexpr kTagChargeChain = 552;  // GM2 heroic Battering Ram: a chained lane
    std::uint32_t constexpr kTagBait = 553;         // GM3 the marked player's bait behind a standing pillar (Hide)
    std::uint32_t constexpr kTagShieldBash = 554;   // GM4 the 8 yd half circle in front
    std::uint32_t constexpr kTagHoldFacing = 555;   // live only: the 3 s Door hold after a Charge (log only, no shape)
    std::uint32_t constexpr kTagCourtLane = 622;    // HM8 Da Court: the 8 yd lane through the farthest player
    std::uint32_t constexpr kTagCourtStomp = 624;   // HM10 Da Court: the full Stomp (cone + donut)
    std::uint32_t constexpr kTagCourtGather = 625;  // HM10 Da Court: the gather in the 30 degree, 10 yd rear cone

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Section 3.6 (the spec's health; the heroic body is WP-H's template).
        inline constexpr NH<std::uint32_t> kBossHealth{ 100000, 150000 };
        inline constexpr NH<std::uint32_t> kDoorHealth{ 90000, 150000 };

        // GM1 the Door: a half circle of 30 yd in front of him (s7 #31 g); attacks from it do 90% less to him, and
        // the cut part goes to the Door in full.
        float constexpr kDoorArcDeg = 180.f;
        float constexpr kDoorRadiusYd = 30.f;
        float constexpr kDoorCutPct = 90.f;
        std::uint32_t constexpr kDoorWarnMs = 2000;             // the standing rule's first resolve after the pull
        std::uint32_t constexpr kDoorTickMs = 1000;             // the judge's tick (Damage 0: bots only)
        // The cracks (emote 6) at two thirds and one third of the Door left.
        inline constexpr std::array<float, 2> kDoorCrackFractions{ { 2.f / 3.f, 1.f / 3.f } };

        // GM2 Shield Charge
        std::uint32_t constexpr kChargeFirstMs = 10000;
        std::uint32_t constexpr kChargeEveryMs = 15000;
        std::uint32_t constexpr kChargeSoonerPerStackMs = 3000; // GM5: 3 s sooner a Moxie stack
        std::uint32_t constexpr kChargeMarkMs = 2000;           // the mark, then the charge
        std::uint32_t constexpr kChainGapMs = 1500;             // heroic Battering Ram: each 1.5 s after the last
        float constexpr kLaneWidthYd = 6.f;
        inline constexpr NH<float> kChargePct{ 50.f, 80.f };
        float constexpr kKnockbackYd = 8.f;                     // s7 #31 d
        float constexpr kKnockbackSpeedZ = 6.f;
        float constexpr kKnockbackMinYd = 2.f;                  // a landing shortened below this: no knockback
        std::uint32_t constexpr kHoldDoorMs = 3000;             // he holds the Door down the lane
        float constexpr kChargeSpeedYdPerSec = 42.f;            // SPEED_CHARGE
        float constexpr kPillarStopYd = 1.f;                    // he stops this far short of the pillar's footprint
        float constexpr kLaneMinYd = 3.f;                       // a lane shorter than this is no charge (retry)
        float constexpr kMarkRangeYd = 60.f;                    // the marked player is within this of him

        // GM3 Into the pillar
        std::uint32_t constexpr kPillarCount = 6;
        std::uint32_t constexpr kPillarStunMs = 4000;
        float constexpr kPillarDoorPct = 15.f;                  // of the Door's health (13,500 / 22,500)
        float constexpr kPillarRadiusYd = 1.75f;                // the footprint (GODI 90035 at size 0.5)
        float constexpr kPillarGoSize = 0.5f;

        // GM4 Shield Bash
        std::uint32_t constexpr kBashFirstMs = 6000;
        std::uint32_t constexpr kBashEveryMs = 12000;
        std::uint32_t constexpr kBashCastMs = 2000;
        float constexpr kBashArcDeg = 180.f;
        float constexpr kBashRadiusYd = 8.f;
        inline constexpr NH<float> kBashPct{ 50.f, 70.f };
        inline constexpr NH<std::uint32_t> kBashLockMs{ 4000, 6000 };   // the school lockout (the lock spells)

        // GM5 Moxie (he will not stay down)
        inline constexpr NH<std::uint32_t> kRises{ 2, 3 };
        std::uint32_t constexpr kKneeMs = 3000;
        float constexpr kRisePct = 30.f;
        inline constexpr NH<float> kMoxiePct{ 20.f, 25.f };     // damage and attack speed a stack (the aura's values)
        std::uint32_t constexpr kChargeAfterRiseMs = 3000;      // rule 42: a due Charge waits this long after a rise
        std::uint32_t constexpr kBashAfterRiseMs = 3000;        // rule 42: and a due Bash

        // GM6 The Door breaks
        float constexpr kBreakHealPerRisePct = 30.f;            // of his health, a rise not used yet (over full)
        inline constexpr NH<float> kFrenzyHastePct{ 50.f, 75.f };
        inline constexpr NH<float> kFrenzyDamagePct{ 30.f, 40.f };

        // GM8 Strike (stock 15580 on the tank)
        std::uint32_t constexpr kStrikeFirstMinMs = 3000;
        std::uint32_t constexpr kStrikeFirstMaxMs = 5000;
        std::uint32_t constexpr kStrikeEveryMinMs = 5000;
        std::uint32_t constexpr kStrikeEveryMaxMs = 8000;

        std::uint32_t constexpr kRetryMs = 1000;                // rule 15: a refused bar tries again in 1 s
        std::uint32_t constexpr kReassertMs = 1000;             // rule 25: the Door's bar and his auras each second
        std::uint32_t constexpr kChargePeriodFloorMs = 6000;    // rule 48: the period never drops under this

        static_assert(kChargeMarkMs >= DireMaulRework::kWarningFloorMs, "GM2 warning under the 1.5 s floor");
        static_assert(kChainGapMs >= DireMaulRework::kWarningFloorMs, "GM2 chain warning under the 1.5 s floor");
        static_assert(kBashCastMs >= DireMaulRework::kWarningFloorMs, "GM4 warning under the 1.5 s floor");
        static_assert(kChargeEveryMs > 3 * kChargeSoonerPerStackMs, "three stacks leave a positive Charge period");
        static_assert(kPillarStunMs == 4000 && kKneeMs == 3000, "the spec's stun and knee");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His pit (NAVMESH North 1, "north_moldar.out", 2026-12-07)
    // ----------------------------------------------------------------------------------------------------------------

    struct Spot
    {
        float x;
        float y;
        float z;
    };

    Spot constexpr kSpawn{ 410.7f, -3.2f, -24.56f };            // creature 248077 (vmap floor -24.64)
    float constexpr kFloorZ = -24.56f;                          // rule 51: the DB / vmap floor, never the mesh
    float constexpr kRoomZMin = -29.f;                          // the pit z band (floor -26..-23)
    float constexpr kRoomZMax = -19.f;

    // The floor bots and landings use: the star of NAVMESH's free runs from his spawn every 30 degrees (bearing 0 is
    // +x, north: the ramp foot), each pulled 1 yd in. The pit is 114 by 168 with no holes; this star is the part a
    // lane, a knockback or a bait walk from his spot can reach in a straight line.
    inline std::array<float, 12> constexpr kFreeRunYd{ { 15.5f, 18.f, 61.5f, 91.5f, 98.f, 97.f, 67.5f, 97.f, 88.5f,
        76.5f, 53.f, 35.5f } };
    float constexpr kFloorInsetYd = 1.f;

    inline std::vector<Vec2> FloorPolygon()
    {
        std::vector<Vec2> out;
        for (std::size_t i = 0; i < kFreeRunYd.size(); ++i)
        {
            float const o = float(i) * kPi / 6.f;
            out.push_back(DungeonKit::Advance({ kSpawn.x, kSpawn.y }, o, std::max(0.f, kFreeRunYd[i] - kFloorInsetYd)));
        }
        return out;
    }

    // His leash: the pit's whole box (S0's kRooms row, x 324.8..443.2 by y -81.8..90.2) with the pit's z band, so a
    // tank in a corner of the 17,593 sq yd floor never evades him; the floor star above is for spots only.
    inline Arena MoldarLeashArena()
    {
        DireMaulRework::RoomBox const& b = DireMaulRework::kRooms[DireMaulRework::BOSS_MOLDAR];
        return Arena(ArenaRegion::Polygon({ { b.minX, b.minY }, { b.maxX, b.minY }, { b.maxX, b.maxY },
            { b.minX, b.maxY } }, kRoomZMin, kRoomZMax));
    }

    // The bots' hard bounds (`.Within(...)` on every spot): the floor star with the z band.
    inline Arena MoldarFloorArena()
    {
        return Arena(ArenaRegion::Polygon(FloorPolygon(), kRoomZMin, kRoomZMax));
    }

    inline bool OnFloor(Vec2 p)
    {
        std::vector<Vec2> const poly = FloorPolygon();
        return DungeonKit::PointInPolygon(std::span<Vec2 const>(poly), p);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The pillars (section 7 #20 A: ring centered 6 yd south of his spot at (404.7, -3.2), radius 20, the first
    // pillar at bearing 30; pillars 15 to 25 yd from him, 4.3 yd of clearance or more)
    // ----------------------------------------------------------------------------------------------------------------
    Vec2 constexpr kRingCenter{ 404.7f, -3.2f };
    float constexpr kRingRadiusYd = 20.f;
    float constexpr kRingFirstBearingDeg = 30.f;

    inline std::array<Vec2, Tune::kPillarCount> PillarSpots()
    {
        std::array<Vec2, Tune::kPillarCount> out{};
        for (std::uint32_t i = 0; i < Tune::kPillarCount; ++i)
        {
            float const deg = kRingFirstBearingDeg + 60.f * float(i);
            out[i] = DungeonKit::Advance(kRingCenter, deg * kPi / 180.f, kRingRadiusYd);
        }
        return out;
    }

    // GM3's judge (the BM-D3 Hide::FirstOnLane rule, mirrored here so the host test needs no BM header): the first
    // standing pillar a lane of half width `halfWidth` from `from` to `to` runs into, nearest `from`: its footprint
    // comes within the half width of the lane's center line, its center lies ahead of `from` and no farther than `to`
    // plus its radius, and `from` does not stand in it. nullopt when none.
    inline std::optional<std::uint32_t> FirstPillarOnLane(Vec2 from, Vec2 to, std::span<Vec2 const> pillars,
        std::span<bool const> standing, float radius, float halfWidth)
    {
        float const vx = to.x - from.x;
        float const vy = to.y - from.y;
        float const len = std::hypot(vx, vy);
        if (len < 0.01f)
            return std::nullopt;
        float const ux = vx / len;
        float const uy = vy / len;
        std::optional<std::uint32_t> best;
        float bestAlong = std::numeric_limits<float>::infinity();
        for (std::uint32_t i = 0; i < pillars.size(); ++i)
        {
            if (i < standing.size() && !standing[i])
                continue;
            float const bx = pillars[i].x - from.x;
            float const by = pillars[i].y - from.y;
            if (std::hypot(bx, by) <= radius)
                continue;
            float const along = bx * ux + by * uy;
            if (along <= 0.f || along > len + radius)
                continue;
            float const across = std::fabs(bx * uy - by * ux);
            if (across > radius + std::max(0.f, halfWidth))
                continue;
            if (along < bestAlong)
            {
                bestAlong = along;
                best = i;
            }
        }
        return best;
    }

    // The bait's own judge (the BM-D3 plane shadow, Hide::InShadow2d): `p` is behind a pillar as seen from `from`
    // (the ray passes within the pillar's radius of its center, and `p` is beyond it).
    inline bool InPillarShadow(Vec2 from, Vec2 pillar, float radius, Vec2 p)
    {
        float const vx = p.x - from.x;
        float const vy = p.y - from.y;
        float const len = std::hypot(vx, vy);
        if (len < 0.01f)
            return false;
        float const bx = pillar.x - from.x;
        float const by = pillar.y - from.y;
        float const along = (bx * vx + by * vy) / len;
        if (along <= 0.f || along >= len)
            return false;
        float const across = std::fabs(bx * vy - by * vx) / len;
        return across <= radius;
    }

    // Where a charge stops: short of the pillar it hits (its footprint plus kPillarStopYd along the lane), else at
    // the target spot.
    inline Vec2 ChargeStop(Vec2 from, Vec2 to, std::optional<Vec2> pillar, float radius)
    {
        if (!pillar)
            return to;
        float const o = DungeonKit::BearingTo(from, to);
        float const along = (pillar->x - from.x) * std::cos(o) + (pillar->y - from.y) * std::sin(o);
        float const stop = std::max(0.f, along - radius - Tune::kPillarStopYd);
        return DungeonKit::Advance(from, o, stop);
    }

    // Who a lane hits: within half the width of the segment from..to (rule 44: the lane ends where he stops). F-1e
    // (R-1-N Minor 2): a rectangle from his center to the stop, as the bots' registry Line (BM MechanicGeometry,
    // s >= 0), not a capsule: melee behind him or past the stop are not hit. A lane under 0.5 yd hits nobody.
    inline bool InLane(Vec2 from, Vec2 to, float width, Vec2 p)
    {
        float const len = DungeonKit::Distance(from, to);
        if (len < 0.5f)
            return false;
        float const ux = (to.x - from.x) / len;
        float const uy = (to.y - from.y) / len;
        float const along = (p.x - from.x) * ux + (p.y - from.y) * uy;
        // RF-1: 0.5 yd slack at the far end, so a mark standing on the lane's end point is not lost to float rounding.
        if (along < 0.f || along > len + 0.5f)
            return false;
        float const across = std::fabs((p.x - from.x) * uy - (p.y - from.y) * ux);
        return across <= width * 0.5f;
    }

    // GM1 the Door's cut (F-1e, R-1-N Minor 1): an attacker in his front half AND within the Door's 30 yd (the bots'
    // judge is the same 30 yd half circle, s7 #31 g); a hit from farther is not cut.
    constexpr bool DoorCovers(bool inFrontHalf, float distYd)
    {
        return inFrontHalf && distYd <= Tune::kDoorRadiusYd;
    }

    // The knockback out of a lane (s7 #31 d, 8 yd; rule 44): sideways, away from the lane's center line on the
    // player's side (a player on the line: to the lane's left). Shortened in 1 yd steps until it lands on the floor
    // star and off every standing pillar; nullopt when even kKnockbackMinYd does not fit (no knockback).
    struct Knockback
    {
        Vec2 landing;
        Vec2 source;            // Unit::KnockbackFrom's point (1 yd behind the player, against the push)
        float distance = 0.f;
    };

    inline std::optional<Knockback> PlanKnockback(Vec2 from, Vec2 to, Vec2 p, std::span<Vec2 const> pillars,
        std::span<bool const> standing, std::span<Vec2 const> floor, float radius)
    {
        float const lane = DungeonKit::BearingTo(from, to);
        float const cross = (to.x - from.x) * (p.y - from.y) - (to.y - from.y) * (p.x - from.x);
        float const push = lane + (cross >= 0.f ? kPi / 2.f : -kPi / 2.f);
        for (float d = Tune::kKnockbackYd; d >= Tune::kKnockbackMinYd - 0.01f; d -= 1.f)
        {
            Vec2 const land = DungeonKit::Advance(p, push, d);
            if (!DungeonKit::PointInPolygon(floor, land))
                continue;
            bool clear = true;
            for (std::size_t i = 0; i < pillars.size(); ++i)
                if ((i >= standing.size() || standing[i]) && DungeonKit::Distance(land, pillars[i]) <= radius + 0.5f)
                    clear = false;
            if (!clear)
                continue;
            return Knockback{ land, DungeonKit::Advance(p, push, -1.f), d };
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GM2 cadence: the period shrinks 3 s a Moxie stack; heroic chains 1 + stacks charges (Battering Ram)
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint32_t ChargePeriodMs(std::uint32_t moxieStacks)
    {
        std::uint32_t const cut = moxieStacks * Tune::kChargeSoonerPerStackMs;
        std::uint32_t const p = cut < Tune::kChargeEveryMs ? Tune::kChargeEveryMs - cut : 0;
        return std::max(p, Tune::kChargePeriodFloorMs);
    }

    constexpr std::uint32_t ChainLength(bool heroic, std::uint32_t moxieStacks)
    {
        return heroic ? 1 + moxieStacks : 1;
    }

    // Rule 11 (RB-17): the next due time never starves another beat.
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint32_t periodMs, std::uint64_t nowMs)
    {
        return std::max<std::uint64_t>(dueMs + periodMs, nowMs + periodMs / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GM1, GM3, GM5, GM6 the Door's ledger
    // ----------------------------------------------------------------------------------------------------------------

    // One hit's split: what he takes and what the Door takes.
    struct DoorSplit
    {
        std::uint32_t toBoss = 0;
        std::uint32_t toDoor = 0;
    };

    // How a hit is split (the Door whole):
    //   - on his knee (GM5): the Door lies open, all of it goes to the Door, he takes none;
    //   - stunned at a pillar (GM3): the Door is down, nothing is cut, he takes all, the Door none;
    //   - from his front half (GM1): he takes 10%, the cut 90% goes to the Door in full;
    //   - from behind: he takes all.
    // A broken Door cuts nothing (and a knee after the break takes no damage either: the yield follows).
    inline DoorSplit SplitHit(std::uint32_t damage, bool doorWhole, bool onKnee, bool stunned, bool fromFront)
    {
        if (onKnee)
            return { 0, doorWhole ? damage : 0 };
        if (!doorWhole || stunned || !fromFront)
            return { damage, 0 };
        std::uint32_t const cut = std::uint32_t(std::lround(double(damage) * Tune::kDoorCutPct / 100.0));
        return { damage - std::min(cut, damage), std::min(cut, damage) };
    }

    class DoorLedger
    {
    public:
        struct Step
        {
            std::uint32_t taken = 0;    // what came off the Door
            std::uint32_t cracks = 0;   // crack thresholds crossed (0 to 2)
            bool broke = false;         // it reached zero with this step
        };

        void Begin(std::uint32_t max)
        {
            _max = max;
            _left = max;
            _cracked = 0;
        }

        Step Take(std::uint32_t amount)
        {
            Step s;
            if (!_left)
                return s;
            s.taken = std::min(amount, _left);
            _left -= s.taken;
            while (_cracked < Tune::kDoorCrackFractions.size()
                && double(_left) <= double(_max) * Tune::kDoorCrackFractions[_cracked] && _left)
            {
                ++_cracked;
                ++s.cracks;
            }
            s.broke = !_left;
            return s;
        }

        // GM3: a pillar takes 15% of the Door's health.
        Step Pillar() { return Take(PillarLoss()); }

        std::uint32_t PillarLoss() const
        {
            return std::uint32_t(std::lround(double(_max) * Tune::kPillarDoorPct / 100.0));
        }

        std::uint32_t Left() const { return _left; }
        std::uint32_t Max() const { return _max; }
        std::uint32_t Cracked() const { return _cracked; }
        bool Whole() const { return _left > 0; }

    private:
        std::uint32_t _max = 0;
        std::uint32_t _left = 0;
        std::uint32_t _cracked = 0;
    };

    // GM5, GM7: what a knockdown (a lethal hit) does.
    enum class Knockdown : std::uint8_t
    {
        Knee,       // a rise left: he drops to a knee for 3 s, then gets up at 30% with a Moxie stack
        Yield,      // the Door is broken: he yields (credit, favor, no death)
        Die,        // no rise left and the Door whole: he dies
    };

    inline char const* KnockdownName(Knockdown k)
    {
        switch (k)
        {
            case Knockdown::Knee: return "knee";
            case Knockdown::Yield: return "yield";
            default: return "death";
        }
    }

    constexpr Knockdown OnKnockdown(bool doorBroken, std::uint32_t risesLeft)
    {
        if (doorBroken)
            return Knockdown::Yield;
        return risesLeft ? Knockdown::Knee : Knockdown::Die;
    }

    // GM6: the heal at the break, 30% of his health for each rise not used yet (over full health if need be).
    constexpr std::uint32_t BreakHeal(std::uint32_t maxHealth, std::uint32_t risesLeft)
    {
        return std::uint32_t(double(maxHealth) * Tune::kBreakHealPerRisePct / 100.0 * risesLeft + 0.5);
    }

    // The part of a heal from `health` that goes past `maxHealth` (the over-full aura's amount).
    constexpr std::uint32_t OverfullAmount(std::uint32_t health, std::uint32_t heal, std::uint32_t maxHealth)
    {
        std::uint64_t const to = std::uint64_t(health) + heal;
        return to > maxHealth ? std::uint32_t(to - maxHealth) : 0u;
    }

    // GM5: the health of a rise (30% of his health), plus a break heal held while he was on his knee.
    constexpr std::uint32_t RiseHealth(std::uint32_t maxHealth, std::uint32_t heldHeal)
    {
        return std::uint32_t(double(maxHealth) * Tune::kRisePct / 100.0 + 0.5) + heldHeal;
    }

    // The total he fights through: his health, each rise at 30%, and (a favor run) the heal at the break.
    constexpr std::uint64_t KillTotal(std::uint32_t maxHealth, std::uint32_t rises)
    {
        return maxHealth + std::uint64_t(RiseHealth(maxHealth, 0)) * rises;
    }

    // Is `p` in his front half (the Door's side): within kDoorArcDeg / 2 of his facing.
    inline bool FromFront(Vec2 him, float facing, Vec2 p)
    {
        return DungeonKit::InFrontalCone(him, facing, p, Tune::kDoorArcDeg, 1e6f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Da Court (King Gordok's hard mode, N 1426-1570): Mol'dar's moves through HenchmanMoves.h
    //   HM8  MOVE_MOLDAR_LANE: a lane 8 yd wide from where he stands through the farthest player to the far side of the
    //        challenge circle, 2 s warning, 90%; he charges down it and stays where he lands.
    //   HM10 MOVE_MOLDAR_DOOR: he charges to the circle's middle and plants the Door facing a random way; one beat
    //        (2.5 s) later the Stomp fills the whole circle but a 30 degree, 10 yd cone behind the Door: a 330 degree
    //        cone of 10 yd plus a donut from 10 yd to the circle's edge (and a margin), the two disjoint, 90%.
    // ----------------------------------------------------------------------------------------------------------------
    namespace Court
    {
        float constexpr kCircleRadiusYd = 35.f;                 // HM1 (hub ruling 107); D15's CircleRadius()
        float constexpr kLaneWidthYd = 8.f;
        std::uint32_t constexpr kLaneWarnMs = 2000;
        float constexpr kLanePct = 90.f;
        float constexpr kLaneEdgeInsetYd = 1.f;                 // the lane ends this far inside the circle's edge
        float constexpr kLaneMinYd = 10.f;                      // a lane at least this long (through a near player)
        float constexpr kLaneMaxYd = 75.f;                      // the spec's 8 by 70 yd worst lane, a margin
        std::uint32_t constexpr kDoorBeatMs = 2500;             // the Door is planted one beat before the Stomp
        float constexpr kDoorSafeArcDeg = 30.f;                 // the safe cone behind the Door (F76, 26 sq yd)
        float constexpr kDoorSafeYd = 10.f;
        float constexpr kDoorOuterMarginYd = 5.f;               // the donut runs past the circle's edge
        float constexpr kStompPct = 90.f;
        // Own-fight numbers when a henchman's fight calls the lane with hardMode false (the spec's GM2 lane).
        float constexpr kOwnLaneWidthYd = Tune::kLaneWidthYd;

        static_assert(kLaneWarnMs >= DireMaulRework::kWarningFloorMs, "HM8 warning under the 1.5 s floor");
        static_assert(kDoorBeatMs >= DireMaulRework::kWarningFloorMs, "HM10 warning under the 1.5 s floor");

        // The farthest of `players` from `from` (ties to the lower key); nullopt when empty.
        struct Candidate
        {
            std::uint64_t key = 0;
            Vec2 at;
        };

        inline std::optional<std::size_t> Farthest(Vec2 from, std::span<Candidate const> players)
        {
            std::optional<std::size_t> best;
            float bestD = -1.f;
            for (std::size_t i = 0; i < players.size(); ++i)
            {
                float const d = DungeonKit::Distance(from, players[i].at);
                if (d > bestD + 1e-4f || (std::fabs(d - bestD) <= 1e-4f && best && players[i].key < players[*best].key))
                {
                    best = i;
                    bestD = d;
                }
            }
            return best;
        }

        // The far root of the ray from `origin` along `o` with the circle (origin inside, on or outside the circle);
        // nullopt when the ray misses the circle or the circle lies behind the origin.
        inline std::optional<float> FarCircleExit(Vec2 center, float radius, Vec2 origin, float o)
        {
            float const dx = std::cos(o);
            float const dy = std::sin(o);
            float const ox = origin.x - center.x;
            float const oy = origin.y - center.y;
            float const b = ox * dx + oy * dy;
            float const c = ox * ox + oy * oy - radius * radius;
            float const disc = b * b - c;
            if (disc < 0.f)
                return std::nullopt;
            float const t = -b + std::sqrt(disc);
            if (t <= 0.f)
                return std::nullopt;
            return t;
        }

        struct Lane
        {
            Vec2 from;
            Vec2 to;
            float facing = 0.f;
            float length = 0.f;
        };

        // HM8: from `from` through `through` to the far side of the circle (kLaneEdgeInsetYd inside it), at least
        // through the player and kLaneMinYd long, at most kLaneMaxYd. A ray that misses the circle ends at the
        // player (plus nothing).
        inline Lane LaneThrough(Vec2 from, Vec2 through, Vec2 center, float radius)
        {
            Lane l;
            l.from = from;
            float const toPlayer = DungeonKit::Distance(from, through);
            l.facing = toPlayer > 0.01f ? DungeonKit::BearingTo(from, through) : DungeonKit::BearingTo(from, center);
            float len = toPlayer;
            if (std::optional<float> exit = FarCircleExit(center, radius, from, l.facing))
                len = std::max(len, *exit - kLaneEdgeInsetYd);
            len = std::clamp(std::max(len, kLaneMinYd), kLaneMinYd, kLaneMaxYd);
            l.length = len;
            l.to = DungeonKit::Advance(from, l.facing, len);
            return l;
        }

        // HM10: how many of the Stomp's two shapes hold `p` (the door at `door` facing `facing`): 0 in the safe cone
        // behind him or past the donut's edge, 1 anywhere else (the shapes are disjoint: the 330 degree cone ends at
        // kDoorSafeYd where the donut begins).
        inline std::uint32_t StompShapesAt(Vec2 door, float facing, Vec2 p, float outerYd)
        {
            float const d = DungeonKit::Distance(door, p);
            std::uint32_t n = 0;
            if (d < kDoorSafeYd && DungeonKit::InFrontalCone(door, facing, p, 360.f - kDoorSafeArcDeg, kDoorSafeYd))
                ++n;
            if (d >= kDoorSafeYd && d <= outerYd)
                ++n;
            return n;
        }

        // HM10: `p` is in the safe cone behind the Door (30 degrees, 10 yd, centered on his back).
        inline bool InSafeCone(Vec2 door, float facing, Vec2 p)
        {
            float back = facing + kPi;
            if (back >= kTwoPi)
                back -= kTwoPi;
            return DungeonKit::InFrontalCone(door, back, p, kDoorSafeArcDeg, kDoorSafeYd);
        }

        // HM10: a random facing for the planted Door from a [0, 1) roll.
        constexpr float DoorFacing(float roll01)
        {
            return roll01 * kTwoPi;
        }

        // The charge's running time in ms over `yd` (at least 1 ms when it moves).
        constexpr std::uint32_t ChargeMs(float yd)
        {
            return yd > 0.f ? std::uint32_t(yd / Tune::kChargeSpeedYdPerSec * 1000.f) + 1 : 0;
        }
    }
}

#endif

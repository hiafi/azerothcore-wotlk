/*
 * mod-dungeon-bosses, Dire Maul D2: Hydrospawn (13280), "Ride the Geyser", pure half (no engine headers;
 * tests/dire_maul_hydrospawn_test.cpp). Build spec docs/dungeons/dire-maul-1-east.md "Hydrospawn" (HS1-HS8, Build
 * spec), hub rulings 17-21 and 130; handoff .agents/plans/dire-maul-build/dire-maul-build.HANDOFF.md section 3.5 D2
 * digest, 3.6 (numbers), 3.8 (his cavern), 3.9 row 2 (G1-E's tags), section 7 #12 and #23 A, section 10.
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsHydrospawn; apps/dbc-tools
 * source/npcs/dire_maul/hydrospawn.py declares the same ids), his helpers' entries (301635-301636), his text groups,
 * the drill tags he registers with, every percent and timer (`namespace Tune`, rule 24), the flood's beat (one cast,
 * one or more waves, one set of spouts per wave), the spout seats (the first N players on a spout ride it), the
 * cavern's floor (the ground raster below: spouts, geysers and Hydroling surfacing on ground only, section 7 #23 A)
 * and the placement rules (spouts 8 to 15 yd from the group, heroic sets 6 to 10 yd from the last set, the fallback).
 *
 * Frame: +x north, +y west (WoW's own). The raster is NAVMESH's cavern mask (navmesh/scripts e_hydro.py's flood of
 * the cavern's ground polys, 0.5 yd raster) resampled at 1 yd cell centers: a spout cell is ground whose clearance to
 * the mesh edge, a pool or a hole is at least 4 yd (the whole 4 yd circle on ground); a ground cell has at least 1 yd.
 * Inside the 40 yd leash: 2,191 spout cells (NAVMESH 2,158 sq yd), 2,916 ground cells (NAVMESH 3,019 sq yd).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_HYDROSPAWN_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_HYDROSPAWN_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitMath.h"
#include "DungeonKitRingLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace DireMaulHydrospawn
{
    using DireMaulRework::IdSlice;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // A random index in [0, n) (the engine's urand in the script, a fixed pick in the host test).
    using RandomIndexFn = std::function<std::size_t(std::size_t)>;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217310-217324; hydrospawn.py). 217325-217369 spare.
    // ----------------------------------------------------------------------------------------------------------------
    IdSlice constexpr kSpellSlice = DireMaulRework::kSpellsHydrospawn;

    enum HydrospawnSpells : std::uint32_t
    {
        SPELL_FLASH_FLOOD           = 217310,   // HS1 normal: the 5 s bar (Physical DUMMY, must land)
        SPELL_FLASH_FLOOD_WAVES     = 217311,   // HS1 heroic: the self channel through every wave (script ends it)
        SPELL_FLOOD_WAVE            = 217312,   // HS1 a wave on a player on the ground (Frost, the script's amount)
        SPELL_FLOOD_WAVE_LOOK       = 217313,   // HS1 the wave rolling out of him (SV 94001 on a water stalker)
        SPELL_WATERSPOUT            = 217314,   // HS2 the lasting spout on its stalker (SV 94000)
        SPELL_SPOUT_ERUPT           = 217315,   // HS2 the erupt's splash, once (SV 8331)
        SPELL_SPOUT_LIFT            = 217316,   // HS2 a rider's 10% (Frost, the script's amount)
        SPELL_RIDING_THE_SPOUT      = 217317,   // HS2 the rider's 2 s mark: the flood skips it
        SPELL_GEYSER_HIT            = 217318,   // HS3 the 5 yd circle's hit (resolve copy, Frost)
        SPELL_GEYSER_LOOK           = 217319,   // HS3 the burst at the circle (SV 6501)
        SPELL_DRINK_THE_SPOUT       = 217320,   // HS4 a Hydroling drinks its spout dry (SV 6499, look)
        SPELL_RIPTIDE               = 217321,   // HS5 the 2 s bar (Physical DUMMY, must land, SV 5939)
        SPELL_RIPTIDE_HIT           = 217322,   // HS5 the 10 yd circle's hit (resolve copy, Frost)
        SPELL_SUBMERSION            = 217323,   // HS6 the Magic slow (the script's amount: -30% / -70%)
        SPELL_WATER_BOLT            = 217324,   // HS7 the bolt (Frost, the script's amount, SV 7774)
    };
    std::uint32_t constexpr kSpellCount = 15;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (D2's 301635-301639; hydrospawn.py) and the stock entries kept in place
    // ----------------------------------------------------------------------------------------------------------------
    enum HydrospawnCreatures : std::uint32_t
    {
        NPC_WATERSPOUT          = 301635,   // HS2 a spout's anchor (the trigger the spec names), wears SPELL_WATERSPOUT
        NPC_WATER_STALKER       = 301636,   // HS1 / HS3 the wave's and the geyser's looks
    };
    // Stock: Hydrospawn 13280 and Hydroling 14350 (DireMaulRework.h). Massive Geyser 14122 is no longer summoned (the
    // geyser is a registry circle); hydrospawn.py turns its SmartAI off.

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; 13280 had none)
    // ----------------------------------------------------------------------------------------------------------------
    enum HydrospawnTexts : std::uint8_t
    {
        EMOTE_FLASH_FLOOD   = 0,    // boss emote: "%s draws the cavern's water up. Find a waterspout!" (HS1)
        EMOTE_ANOTHER_WAVE  = 1,    // boss emote: "The water is not done. Another wave!" (HS1 heroic, each later wave)
        EMOTE_HYDROLING     = 2,    // emote: "A Hydroling flows toward a waterspout." (HS4)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Drill tags: G1-E's `dire-maul-east-shapes` row 2 (BM src/MechanicDrill.h kDmeTag*, STAGE-G1-E-REPORT.md). The
    // registry shapes carry them so a sweep reads the live fight as the drill. The flood is the script's (no registry
    // shape: a 60 yd zone nobody can leave would send bots out of the leash), so TAG_FLOOD, TAG_FLOOD_WAVE and
    // TAG_AIRBORNE stay drill only; the log line of each wave carries its hits.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr TAG_SPOUT = 486;        // kDmeTagSpout: a normal 2-seat spout
    std::uint32_t constexpr TAG_FLOOD = 487;        // kDmeTagFlood (drill only)
    std::uint32_t constexpr TAG_GEYSER = 488;       // kDmeTagGeyser: Massive Geyser 5 yd
    std::uint32_t constexpr TAG_RIPTIDE = 489;      // kDmeTagRiptide: Riptide 10 yd on him
    std::uint32_t constexpr TAG_SPOUT_WAVE = 490;   // kDmeTagSpoutWave: a heroic 1-seat spout of a wave set
    std::uint32_t constexpr TAG_FLOOD_WAVE = 491;   // kDmeTagFloodWave (drill only)
    std::uint32_t constexpr TAG_AIRBORNE = 492;     // kDmeTagAirborne (drill only: the stand-in's HoldStill)
    inline std::array<std::uint32_t, 7> constexpr kDrillTags{ {
        TAG_SPOUT, TAG_FLOOD, TAG_GEYSER, TAG_RIPTIDE, TAG_SPOUT_WAVE, TAG_FLOOD_WAVE, TAG_AIRBORNE,
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // Boss data (Build spec "Boss data"): kill order, the dispel, the controls on the Hydroling
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr PHASE_NONE = 0;
    std::uint32_t constexpr PHASE_FLOOD = 1;            // the descriptor's phase while HS1 casts
    std::int8_t constexpr kKillHydrolingInFlood = 2;    // first while the flood casts
    std::int8_t constexpr kKillHydroling = 1;           // a survivor melees after it: still before him (priority 0)
    std::uint8_t constexpr kSubmersionDispelPriority = 2;
    static_assert(kKillHydrolingInFlood > kKillHydroling && kKillHydroling > 0, "spec: Hydroling, then Hydrospawn");

    // `.dbtest diremaul hydrospawn <mechanic>` (DoAction ids) and the test command's GetData key.
    enum HydrospawnActions : std::int32_t
    {
        ACTION_TEST_FLOOD       = 1,
        ACTION_TEST_GEYSER      = 2,
        ACTION_TEST_RIPTIDE     = 3,
        ACTION_TEST_SUBMERSION  = 4,
        ACTION_TEST_BOLT        = 5,
        ACTION_TEST_HYDROLING   = 6,
    };
    std::uint32_t constexpr DATA_TEST_ENGAGED = 1;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // The leash (digest: 40 yd from his spawn on ArenaGuard) and his cavern's floor band. The floor runs z -58.6
        // to -56.8 inside the leash (NAVMESH ground), the pool's bed -59.95; Zevrim's ledge (z -38) is out of it.
        inline constexpr Vec2 kLeashCenter{ 4.6f, -438.4f };
        float constexpr kLeashRadiusYd = 40.f;
        float constexpr kArenaZMin = -63.f;
        float constexpr kArenaZMax = -53.f;

        // HS1 Flash Flood. Normal: every 30 s from 20 s, one wave 5 s after the cast starts. Heroic (Wave After
        // Wave): the n-th cast has n waves, 4 s apart, no design cap; the next cast 25 s after the last wave.
        std::uint32_t constexpr kFloodFirstMs = 20000;
        std::uint32_t constexpr kFloodEveryNormalMs = 30000;        // cast start to cast start
        std::uint32_t constexpr kFloodAfterLastWaveHeroicMs = 25000;
        std::uint32_t constexpr kFirstWaveMs = 5000;                // the cast's 5 s (heroic: plus 4 s a wave)
        std::uint32_t constexpr kWaveStepMs = 4000;
        std::uint32_t constexpr kEruptLeadMs = 500;                 // the spouts erupt this long before the wave
        float constexpr kFloodRangeYd = 60.f;                       // "it covers 60 yd, the leash is 40"
        float constexpr kFloodPctNormal = 75.f;                     // heroic: lethal
        float constexpr kSweepYd = 15.f;                            // normal: the wave sweeps a grounded player
        float constexpr kSweepSpeedZ = DungeonKit::kRingPushSpeedZ;
        // Rule 48: the technical ceiling of the heroic wave count (a 12-wave cast is 49 s; logged when reached),
        // never a design cap. The heroic channel's duration (hydrospawn.py) covers it.
        std::uint32_t constexpr kWaveCeiling = 12;
        std::uint32_t constexpr kChannelMs = 60000;
        std::uint32_t constexpr kRetryMs = 1000;                    // rule 15: a refused bar tries again in 1 s

        // HS2 Waterspout: normal 3 spouts of 2 seats, heroic 5 of 1 per wave; 4 yd circles on ground with 4 yd
        // clearance (section 7 #23 A), 8 to 15 yd from the group, 8 yd apart; heroic later sets each 6 to 10 yd
        // from a spout of the last set. A rider takes 10% and is thrown straight up for 2 s (Riding the Spout).
        inline constexpr NH<std::uint32_t> kSpoutCount{ 3, 5 };
        inline constexpr NH<std::uint8_t> kSpoutSeats{ 2, 1 };
        float constexpr kSpoutRadiusYd = 4.f;
        float constexpr kSpoutZBandYd = 3.f;                        // a player on it: within this of its floor
        float constexpr kSpoutRingMinYd = 8.f;
        float constexpr kSpoutRingMaxYd = 15.f;
        float constexpr kSpoutApartYd = 8.f;                        // center to center: the circles never overlap
        float constexpr kNextSpoutMinYd = 6.f;
        float constexpr kNextSpoutMaxYd = 10.f;
        float constexpr kLiftPct = 10.f;
        // Launch math (spec): 19.6 yd/s up peaks at 19.6^2 / (2 x 19.29) = 9.96 yd after 1.02 s, lands after 2.03 s;
        // fall damage starts past 13.48 yd.
        float constexpr kLiftSpeedZ = 19.6f;
        std::uint32_t constexpr kRidingMs = 2000;                   // the aura: the wave lands 0.5 s into it
        std::uint32_t constexpr kClaimPollMs = 250;

        // HS3 Massive Geyser: every 12 s from 8 s, under 2 random players (tank included) on ground, never on a
        // spout: a red 5 yd circle, 2 s, then 50% / 70% Frost and a 12 yd launch straight up (no fall damage).
        std::uint32_t constexpr kGeyserFirstMs = 8000;
        std::uint32_t constexpr kGeyserEveryMs = 12000;
        std::uint32_t constexpr kGeyserCount = 2;
        float constexpr kGeyserRadiusYd = 5.f;
        std::uint32_t constexpr kGeyserWarnMs = 2000;
        inline constexpr NH<float> kGeyserPct{ 50.f, 70.f };
        float constexpr kGeyserLaunchYd = 12.f;
        std::uint32_t constexpr kGeyserLookMs = 2000;

        // HS4 Thirsty Hydroling: one per wave, surfacing on ground 15 to 25 yd from a spout of the set that is up,
        // running to it at a fixed speed; at its spout it drinks it dry (the spout is gone). A survivor goes for the
        // next set (heroic) and melees after the flood. An unruled switch: 6 yd/s (creature speed_run 0.857), so it
        // reaches any spout before the erupt: the surfacing distance is capped at what it runs before the set's erupt
        // minus a margin.
        std::uint32_t constexpr kHydrolingsPerWave = 1;
        // Its health (s3.6 was 8,000 / 9,000; R1 B retunes it to bot throughput: about 700 add DPS kills it in
        // 1.7 s / 1.9 s, inside the shortest run, 15 yd less the 2 yd drink reach at 6 yd/s = 2.2 s, with 15% to
        // spare on heroic). Normal: hydrospawn.py's HealthModifier; heroic: WP-H's template.
        inline constexpr NH<std::uint32_t> kHydrolingHealth{ 1200, 1300 };
        float constexpr kSurfaceMinYd = 15.f;
        float constexpr kSurfaceMaxYd = 25.f;
        float constexpr kHydrolingRunYdPerSec = 6.f;
        std::uint32_t constexpr kHydrolingArriveMarginMs = 500;
        float constexpr kDrinkReachYd = 2.f;
        std::uint32_t constexpr kHydrolingRepathMs = 500;
        // Rule 48: the technical ceiling of live Hydrolings (survivors pile up on heroic), logged when reached.
        std::uint32_t constexpr kHydrolingCeiling = 12;

        // HS5 Riptide: every 15 s from 12 s, never during a flood: a 2 s bar, then 50% / 70% Frost and a 15 yd
        // knockback to everyone within 10 yd of him, the tank included.
        std::uint32_t constexpr kRiptideFirstMs = 12000;
        std::uint32_t constexpr kRiptideEveryMs = 15000;
        std::uint32_t constexpr kRiptideCastMs = 2000;
        float constexpr kRiptideRadiusYd = 10.f;
        inline constexpr NH<float> kRiptidePct{ 50.f, 70.f };
        float constexpr kRiptideKnockYd = 15.f;
        float constexpr kRiptideKnockSpeedZ = DungeonKit::kRingPushSpeedZ;
        // Rule 42 (RB-66): a Riptide never starts if its bar would end inside this guard before a flood, and the
        // first one after a flood comes no sooner than the restart offset. Unruled switch constants.
        std::uint32_t constexpr kRiptideFloodGuardMs = 1000;
        std::uint32_t constexpr kRiptideAfterFloodMs = 2000;

        // HS6 Submersion: 8 s before each flood, one random player (tank included): a Magic slow for 10 s.
        std::uint32_t constexpr kSubmersionLeadMs = 8000;
        std::uint32_t constexpr kSubmersionMs = 10000;
        inline constexpr NH<std::int32_t> kSubmersionSlowPct{ 30, 70 };

        // HS7 Water Bolt: a random player every 3 s outside his casts (a due bolt waits for the bar to end).
        std::uint32_t constexpr kBoltEveryMs = 3000;
        inline constexpr NH<float> kBoltPct{ 10.f, 15.f };

        // Rule 53 / 24: every telegraph at least 1.5 s.
        static_assert(kGeyserWarnMs >= DireMaulRework::kWarningFloorMs, "HS3 warning floor");
        static_assert(kRiptideCastMs >= DireMaulRework::kWarningFloorMs, "HS5 warning floor");
        static_assert(kFirstWaveMs - kEruptLeadMs >= DireMaulRework::kWarningFloorMs, "HS2 first set floor");
        static_assert(kWaveStepMs - kEruptLeadMs >= DireMaulRework::kWarningFloorMs, "HS2 heroic set floor");
        static_assert(kRidingMs > kEruptLeadMs, "a rider is still riding when the wave lands");
        static_assert(kSubmersionLeadMs <= kFloodFirstMs, "the first Submersion falls inside the fight");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The flood's beat (pure; times from the cast's start). Wave k (0-based) lands at 5 s + 4 s x k; its set erupts
    // 0.5 s earlier; set 0 rises at the cast's start, set k at wave k-1's landing (the riders are in the air).
    // ----------------------------------------------------------------------------------------------------------------
    // The waves of the castIndex-th flood (0-based): normal 1; heroic castIndex + 1, held at the technical ceiling.
    inline std::uint32_t WaveCount(bool heroic, std::uint32_t castIndex)
    {
        if (!heroic)
            return 1;
        return std::min<std::uint32_t>(castIndex + 1, Tune::kWaveCeiling);
    }

    // Whether the heroic count wanted more waves than the ceiling (logged, rule 48).
    inline bool WaveCeilingReached(bool heroic, std::uint32_t castIndex)
    {
        return heroic && castIndex + 1 > Tune::kWaveCeiling;
    }

    inline std::uint32_t WaveLandMs(std::uint32_t wave)
    {
        return Tune::kFirstWaveMs + Tune::kWaveStepMs * wave;
    }

    inline std::uint32_t EruptMs(std::uint32_t wave)
    {
        return WaveLandMs(wave) - Tune::kEruptLeadMs;
    }

    inline std::uint32_t SetRiseMs(std::uint32_t wave)
    {
        return wave == 0 ? 0 : WaveLandMs(wave - 1);
    }

    // The cast lasts until its last wave lands.
    inline std::uint32_t CastLengthMs(std::uint32_t waves)
    {
        return waves == 0 ? 0 : WaveLandMs(waves - 1);
    }

    // The next cast's start: normal 30 s after this one started; heroic 25 s after its last wave.
    inline std::uint32_t NextFloodMs(bool heroic, std::uint32_t castStartMs, std::uint32_t waves)
    {
        if (!heroic)
            return castStartMs + Tune::kFloodEveryNormalMs;
        return castStartMs + CastLengthMs(waves) + Tune::kFloodAfterLastWaveHeroicMs;
    }

    // Rule 11 (RB-17): a periodic beat never starves another: the next due is the later of one period after the last
    // due and half a period from now.
    inline std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // HS5: Riptide may start now (its 2 s bar ends at least the guard before the next flood, and no flood runs).
    inline bool RiptideMayStart(std::uint32_t now, std::uint32_t floodAt, bool floodRunning)
    {
        if (floodRunning)
            return false;
        return now + Tune::kRiptideCastMs + Tune::kRiptideFloodGuardMs <= floodAt;
    }

    // HS4: how far from its spout a Hydroling may surface for a set that erupts `eruptInMs` from now: the run must
    // end before the erupt (minus the margin); never nearer than the spec's 15 yd, never farther than 25 yd.
    inline float SurfaceMaxYd(std::uint32_t eruptInMs)
    {
        std::uint32_t const budget = eruptInMs > Tune::kHydrolingArriveMarginMs
            ? eruptInMs - Tune::kHydrolingArriveMarginMs : 0;
        float const reach = Tune::kHydrolingRunYdPerSec * float(budget) / 1000.f;
        return std::clamp(reach, Tune::kSurfaceMinYd, Tune::kSurfaceMaxYd);
    }

    // The launch's vertical speed for a peak of `yd` (v = sqrt(2 g h)).
    inline float LaunchSpeedZ(float yd)
    {
        return std::sqrt(2.f * DungeonKit::kRingGravity * std::max(0.f, yd));
    }

    inline float LaunchPeakYd(float speedZ)
    {
        return speedZ * speedZ / (2.f * DungeonKit::kRingGravity);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Seats (HS2): the first players on a spout claim its seats in the order they arrived; a claimer who steps off
    // frees the seat; extras stand on it unclaimed and are not lifted (FF flag 18: the registry's count is a minimum).
    // ----------------------------------------------------------------------------------------------------------------
    struct SpoutSeats
    {
        std::uint8_t seats = 1;
        std::vector<std::uint64_t> claimers;    // arrival order

        // `onNow`: the players standing on it this poll, nearest the center first (the order new arrivals claim in);
        // `takenElsewhere`: players who hold a seat of another spout (one seat each). True when the claimers changed.
        bool Update(std::span<std::uint64_t const> onNow, std::span<std::uint64_t const> takenElsewhere = {})
        {
            auto contains = [](std::span<std::uint64_t const> set, std::uint64_t g)
            {
                return std::find(set.begin(), set.end(), g) != set.end();
            };
            bool changed = false;
            for (auto it = claimers.begin(); it != claimers.end();)
            {
                if (!contains(onNow, *it))
                {
                    it = claimers.erase(it);
                    changed = true;
                }
                else
                    ++it;
            }
            for (std::uint64_t g : onNow)
            {
                if (claimers.size() >= seats)
                    break;
                if (std::find(claimers.begin(), claimers.end(), g) != claimers.end() || contains(takenElsewhere, g))
                    continue;
                claimers.push_back(g);
                changed = true;
            }
            return changed;
        }

        bool Full() const { return claimers.size() >= seats; }
        bool Holds(std::uint64_t g) const { return std::find(claimers.begin(), claimers.end(), g) != claimers.end(); }
    };

    // The spout's Soak and its look (STAGE-CLEAR1 Failure 1). The Soak is registered once when its set rises (its
    // seat count, OneClaimPerBot, no telegraph of its own) and keeps one id for the spout's life: BM keys a bot's claim
    // to the Soak's id (its reservations, claimedSince), so a re-registration on every seat flip dropped the claims and
    // sent two bots swapping between neighbor spouts until the erupt. The look is the boss's own marker on the spout:
    // Blue while a seat is free, White once every seat is claimed (bots and humans alike), so a human never runs to a
    // spout a bot already holds. Update after each seat change: true when the look flips (the marker is redrawn).
    struct SpoutLook
    {
        bool white = false;

        bool Update(SpoutSeats const& seats)
        {
            bool const full = seats.Full();
            if (full == white)
                return false;
            white = full;
            return true;
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The cavern's floor (section 7 #23 A, NAVMESH section 1.2): 80 x 80 cells of 1 yd from (kGridOriginX,
    // kGridOriginY), the leash's bounding square. Row i is x = origin + i .. i + 1 (north), bit j of a row (low word
    // bits 0-63, high word bits 64-79) is y = origin + j .. j + 1 (west). Regenerate with navmesh/scripts (see the file
    // comment) if the mesh changes.
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kGridOriginX = -35.4f;
    float constexpr kGridOriginY = -478.4f;
    std::size_t constexpr kGridCells = 80;

    // Ground with 4 yd clearance: a whole spout circle on ground.
    inline std::array<std::uint64_t, kGridCells * 2> constexpr kSpoutGrid{ {
        0x00000000fffffe00ull, 0xff80ull,     // x -34.9
        0x00000000fffffe00ull, 0xff80ull,     // x -33.9
        0x00000000fffffe00ull, 0xff80ull,     // x -32.9
        0x00000000fffffe00ull, 0xff80ull,     // x -31.9
        0x00000000fffffe00ull, 0xff80ull,     // x -30.9
        0x00000000fffffe00ull, 0xff80ull,     // x -29.9
        0x00000000fffffe00ull, 0xff80ull,     // x -28.9
        0x00000000fffffe00ull, 0xff80ull,     // x -27.9
        0x00000000fffffe00ull, 0xff80ull,     // x -26.9
        0x00000000fffffe00ull, 0xff80ull,     // x -25.9
        0x00000000fffffe00ull, 0xff80ull,     // x -24.9
        0x000000007ffffe00ull, 0xff80ull,     // x -23.9
        0x000000003ffffe00ull, 0xff80ull,     // x -22.9
        0x000000001ffffe00ull, 0xff80ull,     // x -21.9
        0x000000001ffffe00ull, 0xff80ull,     // x -20.9
        0x000000001ffffe00ull, 0xff80ull,     // x -19.9
        0x000000001ffffe00ull, 0xff80ull,     // x -18.9
        0x000000001ffffe00ull, 0xff80ull,     // x -17.9
        0x000000003ffffe00ull, 0xff80ull,     // x -16.9
        0x000000003ffffe00ull, 0xff80ull,     // x -15.9
        0x000000007ffffe00ull, 0xff80ull,     // x -14.9
        0x00000000fffffe00ull, 0xff80ull,     // x -13.9
        0x00000000fffffe00ull, 0xff80ull,     // x -12.9
        0x00000000fffffe00ull, 0xff80ull,     // x -11.9
        0x00000000fffffe00ull, 0xff80ull,     // x -10.9
        0x00000000fffffe00ull, 0xff80ull,     // x -9.9
        0x00000000fffffe00ull, 0xff80ull,     // x -8.9
        0x00000000fffffe00ull, 0xff80ull,     // x -7.9
        0x00000000fffffe00ull, 0xff80ull,     // x -6.9
        0x00000000fffffe00ull, 0xff80ull,     // x -5.9
        0x00000000fffffe00ull, 0xff80ull,     // x -4.9
        0x00000000fffffe00ull, 0xff80ull,     // x -3.9
        0x00000000fffffe00ull, 0xff00ull,     // x -2.9
        0x00000000fffffe00ull, 0xfe00ull,     // x -1.9
        0x00000000fffffe00ull, 0xfe00ull,     // x -0.9
        0x00000000fffffe00ull, 0xfc00ull,     // x 0.1
        0x00000000fffffe00ull, 0xfc00ull,     // x 1.1
        0x00000000fffffe00ull, 0xfc00ull,     // x 2.1
        0x00000000fffffe00ull, 0xfc00ull,     // x 3.1
        0x00000000fffffe00ull, 0xfe00ull,     // x 4.1
        0x00000000fffffe00ull, 0xfe00ull,     // x 5.1
        0x000000003ffffe00ull, 0xff00ull,     // x 6.1
        0x000000001fff0000ull, 0xff80ull,     // x 7.1
        0x000000001ffe0000ull, 0xff80ull,     // x 8.1
        0x000000001ffe0000ull, 0xff80ull,     // x 9.1
        0x000000001ffe0000ull, 0xff80ull,     // x 10.1
        0x000000001ffe0000ull, 0xff80ull,     // x 11.1
        0x000000001ffe0000ull, 0xff80ull,     // x 12.1
        0x000000001ffe0000ull, 0xff80ull,     // x 13.1
        0x000000001ffe0000ull, 0xff80ull,     // x 14.1
        0x000000001ffe0000ull, 0xff80ull,     // x 15.1
        0x000000001ffe0000ull, 0xff80ull,     // x 16.1
        0x000000001ffe0000ull, 0xff80ull,     // x 17.1
        0x000000001ffe0000ull, 0xffc0ull,     // x 18.1
        0x000000701ffe0000ull, 0xfffeull,     // x 19.1
        0x000000787ffe0000ull, 0xfffeull,     // x 20.1
        0x0000007ffffe0000ull, 0xfffeull,     // x 21.1
        0x0000007ffffe0000ull, 0xfffeull,     // x 22.1
        0x0000007ffffe0000ull, 0xfffeull,     // x 23.1
        0x0000007ffffe0000ull, 0xfffeull,     // x 24.1
        0x0000007ffffe0000ull, 0xfffeull,     // x 25.1
        0x0000007ffffe0000ull, 0xfffeull,     // x 26.1
        0x0000007ffffe0000ull, 0xfffeull,     // x 27.1
        0x0000007ffffe0000ull, 0xffffull,     // x 28.1
        0x000000ffffff0000ull, 0xffffull,     // x 29.1
        0xfffffffffffffe00ull, 0xffffull,     // x 30.1
        0xfffffffffffffe00ull, 0xffffull,     // x 31.1
        0xfffffffffffffe00ull, 0xffffull,     // x 32.1
        0xfffffffffffffe00ull, 0xffffull,     // x 33.1
        0xfffffffffffffe00ull, 0xffffull,     // x 34.1
        0xfffffffffffffe00ull, 0xffffull,     // x 35.1
        0xfffffffffffffe00ull, 0xffffull,     // x 36.1
        0xfffffffffffffe00ull, 0xffffull,     // x 37.1
        0xfffffffffffffe00ull, 0xffffull,     // x 38.1
        0xfffffffffffffe00ull, 0xffffull,     // x 39.1
        0xfffffffffffffe00ull, 0xffffull,     // x 40.1
        0xfffffffffffffe00ull, 0xffffull,     // x 41.1
        0xfffffffffffffe00ull, 0xffffull,     // x 42.1
        0xfffffffffffffe00ull, 0xffffull,     // x 43.1
        0xfffffffffffffe00ull, 0xffffull,     // x 44.1
    } };

    // Ground with 1 yd clearance (a geyser's center, a Hydroling's surfacing spot).
    inline std::array<std::uint64_t, kGridCells * 2> constexpr kGroundGrid{ {
        0x00000007ffffffc0ull, 0xfff0ull,     // x -34.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -33.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -32.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -31.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -30.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -29.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -28.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -27.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -26.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -25.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -24.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -23.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -22.9
        0x00000001ffffffc0ull, 0xfff0ull,     // x -21.9
        0x00000000ffffffc0ull, 0xfff0ull,     // x -20.9
        0x00000000ffffffc0ull, 0xfff0ull,     // x -19.9
        0x00000000ffffffc0ull, 0xfff0ull,     // x -18.9
        0x00000001ffffffc0ull, 0xfff0ull,     // x -17.9
        0x00000003ffffffc0ull, 0xfff0ull,     // x -16.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -15.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -14.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -13.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -12.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -11.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -10.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -9.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -8.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -7.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -6.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -5.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -4.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -3.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -2.9
        0x00000007ffffffc0ull, 0xfff0ull,     // x -1.9
        0x00000007ffffffc0ull, 0xffc0ull,     // x -0.9
        0x00000007ffffffc0ull, 0xffc0ull,     // x 0.1
        0x00000007ffffffc0ull, 0xff80ull,     // x 1.1
        0x00000007ffffffc0ull, 0xff80ull,     // x 2.1
        0x00000007ffffffc0ull, 0xffc0ull,     // x 3.1
        0x00000007ffffffc0ull, 0xffe0ull,     // x 4.1
        0x00000007ffffffc0ull, 0xffe0ull,     // x 5.1
        0x00000007ffffffc0ull, 0xfff0ull,     // x 6.1
        0x00000007ffffffc0ull, 0xfff0ull,     // x 7.1
        0x3ffffe07ffffffc0ull, 0xfff0ull,     // x 8.1
        0x3ffffe04ffffffc0ull, 0xfff0ull,     // x 9.1
        0x00000204ffffc000ull, 0xfff0ull,     // x 10.1
        0x00000204ffffc000ull, 0xfff0ull,     // x 11.1
        0x00000204ffffc000ull, 0xfff0ull,     // x 12.1
        0x00000204ffffc000ull, 0xfff0ull,     // x 13.1
        0x00000204ffffc000ull, 0xfff0ull,     // x 14.1
        0x00000204ffffc000ull, 0xfff0ull,     // x 15.1
        0xc00003fcffffc000ull, 0xffffull,     // x 16.1
        0xc00003fcffffc000ull, 0xffffull,     // x 17.1
        0xc00003ffffffc000ull, 0xffffull,     // x 18.1
        0xc00003ffffffc000ull, 0xffffull,     // x 19.1
        0xc00003ffffffc000ull, 0xffffull,     // x 20.1
        0xc00003ffffffc000ull, 0xffffull,     // x 21.1
        0xc00003ffffffc000ull, 0xffffull,     // x 22.1
        0xc00003ffffffc000ull, 0xffffull,     // x 23.1
        0xc00003ffffffc000ull, 0xffffull,     // x 24.1
        0xc00003ffffffc000ull, 0xffffull,     // x 25.1
        0xc00003ffffffc000ull, 0xffffull,     // x 26.1
        0xffffffffffffff00ull, 0xffffull,     // x 27.1
        0xffffffffffffffc0ull, 0xffffull,     // x 28.1
        0xffffffffffffffc0ull, 0xffffull,     // x 29.1
        0xffffffffffffffc0ull, 0xffffull,     // x 30.1
        0xffffffffffffffc0ull, 0xffffull,     // x 31.1
        0xffffffffffffffc0ull, 0xffffull,     // x 32.1
        0xffffffffffffffc0ull, 0xffffull,     // x 33.1
        0xffffffffffffffc0ull, 0xffffull,     // x 34.1
        0xffffffffffffffc0ull, 0xffffull,     // x 35.1
        0xffffffffffffffc0ull, 0xffffull,     // x 36.1
        0xffffffffffffffc0ull, 0xffffull,     // x 37.1
        0xffffffffffffffc0ull, 0xffffull,     // x 38.1
        0xffffffffffffffc0ull, 0xffffull,     // x 39.1
        0xffffffffffffffc0ull, 0xffffull,     // x 40.1
        0xffffffffffffffc0ull, 0xffffull,     // x 41.1
        0xffffffffffffffc0ull, 0xffffull,     // x 42.1
        0xffffffffffffffc0ull, 0xffffull,     // x 43.1
        0xffffffffffffffc0ull, 0xffffull,     // x 44.1
    } };

    // The cell holding (x, y), or nullopt off the grid.
    inline std::optional<std::size_t> GridCell(Vec2 p, std::size_t* row = nullptr, std::size_t* col = nullptr)
    {
        float const fx = std::floor(p.x - kGridOriginX);
        float const fy = std::floor(p.y - kGridOriginY);
        if (fx < 0.f || fy < 0.f || fx >= float(kGridCells) || fy >= float(kGridCells))
            return std::nullopt;
        std::size_t const i = std::size_t(fx);
        std::size_t const j = std::size_t(fy);
        if (row)
            *row = i;
        if (col)
            *col = j;
        return i * kGridCells + j;
    }

    inline bool GridBit(std::array<std::uint64_t, kGridCells * 2> const& grid, std::size_t i, std::size_t j)
    {
        std::uint64_t const word = j < 64 ? grid[i * 2] : grid[i * 2 + 1];
        std::size_t const bit = j < 64 ? j : j - 64;
        return ((word >> bit) & 1u) != 0;
    }

    inline Vec2 CellCenter(std::size_t i, std::size_t j)
    {
        return { kGridOriginX + float(i) + 0.5f, kGridOriginY + float(j) + 0.5f };
    }

    // A whole spout circle fits on ground here (section 7 #23 A).
    inline bool SpoutGround(Vec2 p)
    {
        std::size_t i = 0;
        std::size_t j = 0;
        return GridCell(p, &i, &j) && GridBit(kSpoutGrid, i, j);
    }

    // Ground (not a pool, a statue or a wall): a geyser's center, a Hydroling's surfacing spot.
    inline bool Ground(Vec2 p)
    {
        std::size_t i = 0;
        std::size_t j = 0;
        return GridCell(p, &i, &j) && GridBit(kGroundGrid, i, j);
    }

    // Inside the leash, `margin` yd in from its edge.
    inline bool InLeash(Vec2 p, float margin = 0.f)
    {
        return DungeonKit::Distance(p, Tune::kLeashCenter) <= Tune::kLeashRadiusYd - margin;
    }

    inline bool InLeashBand(float z)
    {
        return z >= Tune::kArenaZMin && z <= Tune::kArenaZMax;
    }

    // HS1: the wave reaches a player whose live z is in the band, or whose ground under them is (R-1-E MINOR-4: a
    // geyser's launch holds a human above the band for up to 2 s; only Riding the Spout spares, never the arc).
    inline bool WaveReaches(float liveZ, float groundZ)
    {
        return InLeashBand(liveZ) || InLeashBand(groundZ);
    }

    // His arena: the 40 yd leash circle with the cavern floor's band (rule 64).
    inline DireMaulRework::Arena HydrospawnArena()
    {
        return DireMaulRework::Arena(DireMaulRework::ArenaRegion::Circle(Tune::kLeashCenter, Tune::kLeashRadiusYd,
            Tune::kArenaZMin, Tune::kArenaZMax));
    }

    // Every cell center of `grid` inside the leash (whole circle inside: the spout radius in from the edge for spouts).
    inline std::vector<Vec2> GridCenters(std::array<std::uint64_t, kGridCells * 2> const& grid, float leashMargin)
    {
        std::vector<Vec2> out;
        for (std::size_t i = 0; i < kGridCells; ++i)
            for (std::size_t j = 0; j < kGridCells; ++j)
                if (GridBit(grid, i, j))
                    if (Vec2 const c = CellCenter(i, j); InLeash(c, leashMargin))
                        out.push_back(c);
        return out;
    }

    inline std::vector<Vec2> const& SpoutCenters()
    {
        static std::vector<Vec2> const centers = GridCenters(kSpoutGrid, Tune::kSpoutRadiusYd);
        return centers;
    }

    inline std::vector<Vec2> const& GroundCenters()
    {
        static std::vector<Vec2> const centers = GridCenters(kGroundGrid, 0.f);
        return centers;
    }

    // A circle the placement keeps clear of (a live geyser).
    struct Keepout
    {
        Vec2 center;
        float radius = 0.f;
    };

    inline bool ClearOf(Vec2 p, float radius, std::span<Keepout const> keepouts)
    {
        for (Keepout const& k : keepouts)
            if (DungeonKit::Distance(p, k.center) < k.radius + radius)
                return false;
        return true;
    }

    inline bool ApartFrom(Vec2 p, std::span<Vec2 const> chosen, float apartYd)
    {
        for (Vec2 const& c : chosen)
            if (DungeonKit::Distance(p, c) < apartYd)
                return false;
        return true;
    }

    // One random candidate passing `ok`, or nullopt: uniform over the candidates that pass (R-1-E MAJOR-2: a random
    // start then the first pass let every start outside the passing rows roll on to the same cell), and
    // deterministic under a fixed pick.
    template <typename Pred>
    std::optional<Vec2> PickCandidate(std::vector<Vec2> const& candidates, RandomIndexFn const& randomIndex, Pred ok)
    {
        std::vector<std::size_t> passing;
        for (std::size_t n = 0; n < candidates.size(); ++n)
            if (ok(candidates[n]))
                passing.push_back(n);
        if (passing.empty())
            return std::nullopt;
        return candidates[passing[randomIndex(passing.size()) % passing.size()]];
    }

    struct SpoutPlan
    {
        std::vector<Vec2> spots;
        std::uint32_t widened = 0;      // spots placed by the fallback (any ground in the leash), logged
    };

    // HS2, the first set of a cast: `count` spouts 8 to 15 yd from the group's center, 8 yd apart, clear of the
    // keepouts; what does not fit there goes anywhere on ground inside the leash (section 7 #23 A's fallback), then
    // without the keepouts. Fewer than `count` only when the leash holds no more (never at 3 or 5: 36 fit).
    inline SpoutPlan PlaceFirstSet(Vec2 group, std::uint32_t count, std::span<Keepout const> keepouts,
        RandomIndexFn const& randomIndex)
    {
        SpoutPlan plan;
        std::vector<Vec2> const& all = SpoutCenters();
        auto inRing = [group](Vec2 c)
        {
            float const d = DungeonKit::Distance(c, group);
            return d >= Tune::kSpoutRingMinYd && d <= Tune::kSpoutRingMaxYd;
        };
        for (int pass = 0; pass < 3 && plan.spots.size() < count; ++pass)
        {
            while (plan.spots.size() < count)
            {
                std::optional<Vec2> const pick = PickCandidate(all, randomIndex, [&](Vec2 c)
                {
                    return (pass > 0 || inRing(c)) && ApartFrom(c, plan.spots, Tune::kSpoutApartYd)
                        && (pass > 1 || ClearOf(c, Tune::kSpoutRadiusYd, keepouts));
                });
                if (!pick)
                    break;
                plan.spots.push_back(*pick);
                if (pass > 0)
                    ++plan.widened;
            }
        }
        return plan;
    }

    // HS2 heroic, a later set: spout k rises 6 to 10 yd from spout k of the last set (a rider lands where they rose
    // and runs at most 10 yd), 8 yd from the new ones, clear of the keepouts; the fallback as PlaceFirstSet.
    inline SpoutPlan PlaceNextSet(std::span<Vec2 const> previous, std::uint32_t count,
        std::span<Keepout const> keepouts, RandomIndexFn const& randomIndex)
    {
        SpoutPlan plan;
        std::vector<Vec2> const& all = SpoutCenters();
        for (std::size_t k = 0; k < count && k < previous.size(); ++k)
        {
            Vec2 const old = previous[k];
            std::optional<Vec2> const pick = PickCandidate(all, randomIndex, [&](Vec2 c)
            {
                float const d = DungeonKit::Distance(c, old);
                return d >= Tune::kNextSpoutMinYd && d <= Tune::kNextSpoutMaxYd
                    && ApartFrom(c, plan.spots, Tune::kSpoutApartYd) && ClearOf(c, Tune::kSpoutRadiusYd, keepouts);
            });
            if (pick)
                plan.spots.push_back(*pick);
        }
        for (int pass = 0; pass < 2 && plan.spots.size() < count; ++pass)
        {
            while (plan.spots.size() < count)
            {
                std::optional<Vec2> const pick = PickCandidate(all, randomIndex, [&](Vec2 c)
                {
                    return ApartFrom(c, plan.spots, Tune::kSpoutApartYd)
                        && (pass > 0 || ClearOf(c, Tune::kSpoutRadiusYd, keepouts));
                });
                if (!pick)
                    break;
                plan.spots.push_back(*pick);
                ++plan.widened;
            }
        }
        return plan;
    }

    // HS3: the geyser's center for a player at `player` (on ground, section 7 #23 A): never on a spout. A player on a
    // spout is not picked (nullopt); a circle that would overlap one is pushed straight away from it until the rims
    // touch (the player stays inside: at most 5 yd from the moved center). Nullopt when it cannot clear every spout,
    // or the center would leave the ground.
    inline std::optional<Vec2> GeyserCenter(Vec2 player, std::span<Vec2 const> spouts)
    {
        if (!Ground(player))
            return std::nullopt;
        float const clear = Tune::kGeyserRadiusYd + Tune::kSpoutRadiusYd;
        Vec2 center = player;
        for (Vec2 const& s : spouts)
            if (DungeonKit::Distance(player, s) <= Tune::kSpoutRadiusYd)
                return std::nullopt;
        for (int round = 0; round < 3; ++round)
        {
            bool moved = false;
            for (Vec2 const& s : spouts)
            {
                float const d = DungeonKit::Distance(center, s);
                if (d >= clear - 0.01f)
                    continue;
                float const dx = d > 0.001f ? (center.x - s.x) / d : 1.f;
                float const dy = d > 0.001f ? (center.y - s.y) / d : 0.f;
                center = { s.x + dx * clear, s.y + dy * clear };
                moved = true;
            }
            if (!moved)
                break;
        }
        for (Vec2 const& s : spouts)
            if (DungeonKit::Distance(center, s) < clear - 0.02f)
                return std::nullopt;
        if (DungeonKit::Distance(center, player) > Tune::kGeyserRadiusYd + 0.01f || !Ground(center))
            return std::nullopt;
        return center;
    }

    // HS4: where a Hydroling surfaces for a spout at `spout`: ground inside the leash, `minYd` to `maxYd` from it;
    // the fallback any ground in the leash at least `minYd` away, then the nearest ground cell to `fallback`.
    inline Vec2 HydrolingSurface(Vec2 spout, float minYd, float maxYd, Vec2 fallback, RandomIndexFn const& randomIndex)
    {
        std::vector<Vec2> const& all = GroundCenters();
        if (std::optional<Vec2> const pick = PickCandidate(all, randomIndex, [&](Vec2 c)
            {
                float const d = DungeonKit::Distance(c, spout);
                return d >= minYd && d <= maxYd;
            }))
            return *pick;
        if (std::optional<Vec2> const pick = PickCandidate(all, randomIndex, [&](Vec2 c)
            {
                return DungeonKit::Distance(c, spout) >= minYd;
            }))
            return *pick;
        Vec2 best = fallback;
        float bestD = -1.f;
        for (Vec2 const& c : all)
            if (float const d = DungeonKit::Distance(c, fallback); bestD < 0.f || d < bestD)
            {
                bestD = d;
                best = c;
            }
        return best;
    }

    // HS4: the spout a Hydroling goes for: the one fewest Hydrolings already go for, nearest `from` among those.
    // `takenBy[k]` counts the Hydrolings on spout k. Nullopt with no spout.
    inline std::optional<std::size_t> SpoutForHydroling(Vec2 from, std::span<Vec2 const> spouts,
        std::span<std::uint32_t const> takenBy)
    {
        std::optional<std::size_t> best;
        for (std::size_t k = 0; k < spouts.size(); ++k)
        {
            std::uint32_t const load = k < takenBy.size() ? takenBy[k] : 0;
            if (!best)
            {
                best = k;
                continue;
            }
            std::uint32_t const bestLoad = *best < takenBy.size() ? takenBy[*best] : 0;
            if (load < bestLoad || (load == bestLoad
                && DungeonKit::Distance(from, spouts[k]) < DungeonKit::Distance(from, spouts[*best])))
                best = k;
        }
        return best;
    }

    // The group's center (the spouts' anchor): the mean of the players' positions; nullopt with nobody.
    inline std::optional<Vec2> GroupCenter(std::span<Vec2 const> players)
    {
        if (players.empty())
            return std::nullopt;
        Vec2 sum{};
        for (Vec2 const& p : players)
        {
            sum.x += p.x;
            sum.y += p.y;
        }
        return Vec2{ sum.x / float(players.size()), sum.y / float(players.size()) };
    }
}

#endif

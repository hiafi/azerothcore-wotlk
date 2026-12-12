/*
 * mod-dungeon-bosses, Blackfathom Deeps D4: Gelihast (6243), pure half (no engine headers;
 * tests/blackfathom_deeps_gelihast_test.cpp). Build spec docs/dungeons/blackfathom-deeps-rework.md "Gelihast"
 * (S:607-774, Build spec 733-774; rulings 24, 26-30), handoff section 3.5 D4 digest, 3.6, 3.9 rows 5 and 6, and
 * section 10. The engine half is boss_gelihast_rework.cpp.
 *
 *   GE1 Call the Tribe   10 s, then every 25 s: 1 Oracle and 6 Muckdwellers wade in from the cavern's edges (about
 *                        6 s); heroic 7, 10, 13, 16, ... (3 more a call, no cap) with 1, 1, 2, 2, 3, ... Oracles and
 *                        one Puffer Carrier among them. Kill order Oracle, net, Puffer Carrier, Muckdwellers (oldest
 *                        first: S0's age ladder, P5), Gelihast.
 *   GE2 Mending Tide     each Oracle, on arrival and every 8 s: a 3 s kickable cast that heals him 10%; heroic 25%,
 *                        the Oracles take turns, one cast every 10 s (one interrupt covers it). Lightning Bolt (a
 *                        copy) on a random player between heals.
 *   GE3 Net              16 s, then every 15 s: a 1.5 s throw (must land) at a random player, the tank included
 *                        (heroic two players); the net is its own attackable unit on them, the player rooted until it
 *                        dies or 6 s pass; every living Muckdweller turns on the netted player (Feeding Frenzy, +50%).
 *                        No net in the 6 s before a March nor during one.
 *   GE4 March of the     40 s, then every 40 s: he raises his spear (emote, 3 s warning) and a row of tiny murlocs
 *       Murlocs          runs wall to wall across the cavern (57 yd in about 8 s) with two 6 yd gaps (KT-BFD F41):
 *                        30% and Weakened. Heroic 2, 3, 4 rows (then 4), each from another wall, 3 s apart: 60%
 *                        and Weakened (section 10, R-1 Q5 A: Weakened carries across difficulties).
 *   GE5 heroic           Hurl Spear (every 12 s, a 2 s bar at a random player who is not netted, marked 2 s, 4 yd on
 *                        the spot, 60% Physical, no Weakened: the spec's Penalty column);
 *                        Rending Spear (every melee hit on the tank adds a stack, 5% more Physical damage taken, no
 *                        cap, cleared when he raises his spear); the Puffer Carrier (walks at a random player who
 *                        is not netted, marked while it walks at them;
 *                        arriving, the fish bursts 60% Nature within 8 yd; killed, the fish bursts 2 s later and
 *                        kills every Muckdweller within 8 yd).
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot) (the flooded cavern, wading water,
 * NAVMESH 5.4: x -453.8..-393.8 by y -7.2..54.2, depth median 0.8 yd).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_GELIHAST_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_GELIHAST_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include "DungeonKitLogic.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Gelihast
{
    using BlackfathomDeepsRework::Vec2;

    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsGelihast;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 960, 979 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_GELIHAST;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_GELIHAST;
    inline constexpr char kKey[] = "gelihast";     // the log key and `.dbtest bfd gelihast`

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (kCreaturesGelihast 301934-301939; apps/dbc-tools source/npcs/blackfathom_deeps/gelihast.py)
    // ----------------------------------------------------------------------------------------------------------------
    enum GelihastCreatures : std::uint32_t
    {
        NPC_TRIBE_ORACLE        = 301934,   // GE1/GE2: stands back, Mending Tide, Lightning Bolt
        NPC_TRIBE_MUCKDWELLER   = 301935,   // GE1: small, not elite, Leech Poison; Feeding Frenzy on a net
        NPC_GELIHAST_NET        = 301936,   // GE3: the attackable net on a rooted player
        NPC_PUFFER_CARRIER      = 301937,   // GE5 heroic: walks at a random player
        NPC_MURLOC_MARCHER      = 301938,   // GE4: the row's look (a front carrier; not selectable)
        NPC_PUFFERFISH          = 301939,   // GE5 heroic: the hauled fish, then the dropped fish (not selectable)
    };
    static_assert(BlackfathomDeepsRework::kCreaturesGelihast.first == NPC_TRIBE_ORACLE);
    static_assert(BlackfathomDeepsRework::kCreaturesGelihast.last == NPC_PUFFERFISH);

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (gelihast.py names the same ids at the same offsets; lib/test_blackfathom_deeps_gelihast.py pins both)
    // ----------------------------------------------------------------------------------------------------------------
    enum GelihastSpells : std::uint32_t
    {
        SPELL_NET_THROW         = kSpellSlice.first + 0,    // GE3 his 1.5 s throw (must land, Physical)
        SPELL_NET_MARK          = kSpellSlice.first + 1,    // GE3 the 1.5 s mark on each target
        SPELL_NET_LOOK          = kSpellSlice.first + 2,    // GE3 the net missile (look only)
        SPELL_NET_ROOT          = kSpellSlice.first + 3,    // GE3 the root, 6 s (the script ends it with the net)
        SPELL_FEEDING_FRENZY    = kSpellSlice.first + 4,    // GE3 a Muckdweller on a netted player: +50% damage done
        SPELL_MENDING_TIDE      = kSpellSlice.first + 5,    // GE2 the Oracle's 3 s cast (kickable, Frost)
        SPELL_MENDING_HEAL      = kSpellSlice.first + 6,    // GE2 its heal (script amount)
        SPELL_TRIBE_BOLT        = kSpellSlice.first + 7,    // GE2 the Oracle's Lightning Bolt (2 s, must land, Nature)
        SPELL_LEECH_POISON      = kSpellSlice.first + 8,    // GE1 the Muckdweller's poison (Poison, a percent DoT)
        SPELL_MARCH_HIT         = kSpellSlice.first + 9,    // GE4 the row's resolve copy (Physical)
        SPELL_SPEAR_BAR         = kSpellSlice.first + 10,   // GE5 heroic Hurl Spear's 2 s bar (must land, Physical)
        SPELL_SPEAR_HIT         = kSpellSlice.first + 11,   // GE5 heroic Hurl Spear's resolve copy (Physical)
        SPELL_RENDING_SPEAR     = kSpellSlice.first + 12,   // GE5 heroic the tank stack (+5% Physical taken a stack)
        SPELL_PUFFER_BURST      = kSpellSlice.first + 13,   // GE5 heroic the arrival burst on players (script, Nature)
        SPELL_PUFFER_BURST_ADDS = kSpellSlice.first + 14,   // GE5 heroic the dropped fish on Muckdwellers (script)
        SPELL_PUFFER_FIXATE     = kSpellSlice.first + 15,   // GE5 heroic the mark on the hunted player
        SPELL_SPEAR_MARK        = kSpellSlice.first + 16,   // GE5 heroic Hurl Spear's 2 s mark on its target
    };
    inline constexpr std::uint32_t kSpellsUsed = 17;
    static_assert(SPELL_SPEAR_MARK == kSpellSlice.first + kSpellsUsed - 1);
    static_assert(SPELL_SPEAR_MARK <= kSpellSlice.last);

    // ----------------------------------------------------------------------------------------------------------------
    // Tags (G1's drill rows 5 and 6, STAGE-G1 report: the same numbers for the same mechanics; rule 29)
    // ----------------------------------------------------------------------------------------------------------------
    enum GelihastTags : std::uint32_t
    {
        TAG_MARCH               = kTagBlock.first + 0,      // 960 live: a normal row (30%, Weakened)
        TAG_MARCH_HEROIC        = kTagBlock.first + 1,      // 961 live: a heroic row (60%, Weakened)
        TAG_SPEAR               = kTagBlock.first + 2,      // 962 live: heroic Hurl Spear, 4 yd
        TAG_NET_ROOT            = kTagBlock.first + 3,      // 963 drill only (the live fight logs the root)
        TAG_NET                 = kTagBlock.first + 4,      // 964 drill only (the live net is a kill-order body)
        TAG_MUCKDWELLER         = kTagBlock.first + 5,      // 965 drill only (the live frenzy is the add's chase)
        TAG_ORACLE              = kTagBlock.first + 6,      // 966 drill only (the live Oracle is a kill-order body)
        TAG_MENDING             = kTagBlock.first + 7,      // 967 drill only (the live cast is the interrupt list)
        TAG_PUFFER              = kTagBlock.first + 8,      // 968 live: the Carrier's moving 8 yd circle
        TAG_PUFFER_BODY         = kTagBlock.first + 9,      // 969 drill only (the live Carrier is a kill-order body)
    };
    static_assert(TAG_PUFFER_BODY <= kTagBlock.last);
    static_assert(BlackfathomDeepsRework::kDrillTagsGelihast.first == kTagBlock.first);
    static_assert(BlackfathomDeepsRework::kDrillTagsGelihast.last == kTagBlock.last);

    // The bars (DungeonKit::BarLatch tags; one latch per casting unit).
    enum GelihastBars : std::uint32_t
    {
        BAR_NET         = 1,
        BAR_SPEAR       = 2,
        BAR_MENDING     = 3,
        BAR_BOLT        = 4,
    };

    // creature_text 6243 (the D4 rev; rule 99: the yell type 14, the emotes type 41).
    enum GelihastTexts : std::uint8_t
    {
        YELL_AGGRO      = 0,
        EMOTE_CALL      = 1,
        EMOTE_MARCH     = 2,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Health (section 3.6: the adds keep the spec's values; the script sets them on every summon)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Health
    {
        inline constexpr BlackfathomDeepsRework::NH<std::uint32_t> kOracle{ 1500, 9000 };
        inline constexpr BlackfathomDeepsRework::NH<std::uint32_t> kMuckdweller{ 250, 1500 };
        inline constexpr BlackfathomDeepsRework::NH<std::uint32_t> kNet{ 300, 1250 };
        inline constexpr std::uint32_t kPufferCarrier = 4000;      // heroic only
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24: every percent and cadence)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // Rule 108: no registry marker on the wading floor before V reports section 7 #14's smoke answer. While
        // false every shape of this fight is NoTelegraph (the bots still read it); the looks are the marchers, the
        // bars and the marks. The orchestrator flips it (or wires the disc) when the answer is in.
        inline constexpr bool kDrawOnWadingFloor = false;

        // GE1 Call the Tribe
        inline constexpr std::uint32_t kCallFirstMs = 10000;
        inline constexpr std::uint32_t kCallEveryMs = 25000;
        inline constexpr std::uint32_t kCallSizeNormal = 7;            // 1 Oracle and 6 Muckdwellers (ruling 28)
        inline constexpr std::uint32_t kCallSizeHeroicFirst = 7;
        inline constexpr std::uint32_t kCallSizeHeroicStep = 3;        // no cap (spec)
        inline constexpr float kEdgeJitterYd = 3.f;                    // a summon spot within this of its edge point
        inline constexpr float kOracleStandYd = 22.f;                  // an Oracle stands back this far from him
        inline constexpr std::uint32_t kOracleWalkMaxMs = 9000;        // it casts from where it is after this
        inline constexpr float kOracleRangeYd = 40.f;

        // GE2 Mending Tide and the Oracle's bolt
        inline constexpr std::uint32_t kMendingCastMs = 3000;
        inline constexpr std::uint32_t kMendingEveryMs = 8000;         // normal: each Oracle
        inline constexpr std::uint32_t kMendingTurnMs = 10000;         // heroic: one cast every 10 s in turn
        inline constexpr BlackfathomDeepsRework::NH<float> kMendingPct{ 10.f, 25.f };   // of his maximum health
        inline constexpr std::uint32_t kBoltCastMs = 2000;
        inline constexpr std::uint32_t kBoltFirstMs = 4000;            // after its arrival (between heals)
        inline constexpr std::uint32_t kBoltEveryMs = 8000;
        inline constexpr float kBoltPct = 6.5f;                        // about 8% per 10 s a living Oracle (spec)

        // GE1 Leech Poison (stock 8382: Poison, 45 s; the copy is a percent of the reference row)
        inline constexpr std::uint32_t kLeechFirstMinMs = 3000;        // the stock SAI's 3-9 s, then 10-18 s
        inline constexpr std::uint32_t kLeechFirstMaxMs = 9000;
        inline constexpr std::uint32_t kLeechEveryMinMs = 10000;
        inline constexpr std::uint32_t kLeechEveryMaxMs = 18000;
        inline constexpr std::uint32_t kLeechHundredths = 30;          // 0.3% a second for 45 s
        inline constexpr std::uint32_t kLeechMs = 45000;

        // GE3 Net and Feeding Frenzy
        inline constexpr std::uint32_t kNetFirstMs = 16000;
        inline constexpr std::uint32_t kNetEveryMs = 15000;
        inline constexpr std::uint32_t kNetThrowMs = 1500;             // the bar and the marks (rule 7: 1.5 s)
        inline constexpr std::uint32_t kNetRootMs = 6000;
        inline constexpr std::uint32_t kNetQuietBeforeMarchMs = 6000;  // no net in the 6 s before a March
        inline constexpr BlackfathomDeepsRework::NH<std::uint32_t> kNets{ 1, 2 };
        inline constexpr std::uint32_t kFrenzyPct = 50;                // Muckdwellers hit the netted half again

        // GE4 March of the Murlocs (NAVMESH 5.4: chords up to 61.5 yd; the spec's 57 yd in 8 s)
        inline constexpr std::uint32_t kMarchFirstMs = 40000;
        inline constexpr std::uint32_t kMarchEveryMs = 40000;
        inline constexpr std::uint32_t kMarchWarnMs = 3000;
        inline constexpr std::uint32_t kMarchRowSpacingMs = 3000;      // heroic rows, one after another
        inline constexpr float kMarchSpeed = 7.125f;                   // 57 yd in 8 s
        inline constexpr float kMarchBandYd = 4.f;
        inline constexpr float kMarchGapYd = 6.f;
        inline constexpr std::uint32_t kMarchGaps = 2;
        inline constexpr float kMarchGapApartYd = 6.f;                 // KT-BFD Q1's default
        inline constexpr float kMarchGapSpanYd = 46.f;                 // the gaps sit in the middle 46 yd (floor)
        inline constexpr BlackfathomDeepsRework::NH<float> kMarchPct{ 30.f, 60.f };
        inline constexpr bool kMarchWeakenedHeroic = true;             // section 10, R-1 Q5 A: heroic too
        inline constexpr std::uint32_t kMarchRowsHeroicFirst = 2;
        inline constexpr std::uint32_t kMarchRowsMax = 4;              // one a wall
        inline constexpr float kMarcherSpacingYd = 6.f;                // about 10 tiny murlocs a row
        inline constexpr std::uint32_t kMarcherMax = 11;

        // GE5 heroic
        inline constexpr std::uint32_t kSpearFirstMs = 12000;
        inline constexpr std::uint32_t kSpearEveryMs = 12000;
        inline constexpr std::uint32_t kSpearWarnMs = 2000;
        inline constexpr float kSpearRadiusYd = 4.f;
        inline constexpr float kSpearPct = 60.f;
        inline constexpr bool kSpearWeakened = false;                  // the spec's Penalty column: none
        inline constexpr std::uint32_t kRendingPct = 5;                // a stack, no cap
        inline constexpr std::uint32_t kRendingCeiling = 255;          // the client's counter, not a design cap
        inline constexpr float kPufferSpeed = 3.5f;                    // yd/s: it walks (a player runs 7)
        inline constexpr float kPufferReachYd = 2.f;
        inline constexpr float kPufferBurstYd = 8.f;
        inline constexpr float kPufferBurstPct = 60.f;
        inline constexpr std::uint32_t kPufferFuseMs = 2000;           // the dropped fish
        inline constexpr std::uint32_t kPufferWalkMaxMs = 45000;       // its circle's life (it bursts at the end)
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE1 Call the Tribe
    // ----------------------------------------------------------------------------------------------------------------
    struct CallPlan
    {
        std::uint32_t oracles = 0;
        std::uint32_t muckdwellers = 0;
        std::uint32_t puffers = 0;

        constexpr std::uint32_t Size() const { return oracles + muckdwellers + puffers; }
    };

    // Call `index` (0 = the first, at 10 s). Normal: 1 Oracle and 6 Muckdwellers every call (ruling 28). Heroic: 7, 10,
    // 13, ... murlocs, 1, 1, 2, 2, 3, ... of them Oracles (one more every second call) and one Puffer Carrier; the rest
    // Muckdwellers (the spec's tuning line: four calls are 36 Muckdwellers, 6 Oracles and 4 Carriers).
    constexpr CallPlan CallComposition(std::uint32_t index, bool heroic)
    {
        if (!heroic)
            return CallPlan{ 1, Tune::kCallSizeNormal - 1, 0 };
        std::uint32_t const size = Tune::kCallSizeHeroicFirst + Tune::kCallSizeHeroicStep * index;
        std::uint32_t const oracles = 1 + index / 2;
        std::uint32_t const puffers = 1;
        return CallPlan{ oracles, size - oracles - puffers, puffers };
    }

    // The cavern's edges the tribe wades in from: 4 yd inside the free runs from the room's centre (-422.06, 23.73) on
    // the bearings away from him (NAVMESH gelihast.out "free runs from the room centre"; 0 north, 90 west), each at
    // least 22 yd from his spot. Floor-validated at the summon (rule 82: PickFloorSpot, this point the fallback).
    inline constexpr std::array<Vec2, 8> kWaveEdges{ {
        { -398.1f, 23.7f },     // 0 N
        { -441.6f, 35.0f },     // 150 SSW
        { -446.6f, 23.7f },     // 180 S
        { -446.3f, 9.7f },      // 210 SSE
        { -432.6f, 5.5f },      // 240 SE
        { -422.1f, -3.3f },     // 270 E
        { -409.1f, 1.2f },      // 300 ENE
        { -401.7f, 12.0f },     // 330 NNE
    } };

    // The edge of the `n`th murloc of a call that starts at edge `first` (round robin: a call spreads round the room).
    constexpr std::size_t EdgeFor(std::size_t first, std::size_t n)
    {
        return (first + n) % kWaveEdges.size();
    }

    // Where an Oracle stands: on the line from him to its edge, `standYd` from him (never past its edge).
    inline Vec2 OracleStandSpot(Vec2 boss, Vec2 edge, float standYd = Tune::kOracleStandYd)
    {
        float const d = DungeonKit::Distance(boss, edge);
        if (d <= standYd || d < 0.01f)
            return edge;
        float const t = standYd / d;
        return Vec2{ boss.x + (edge.x - boss.x) * t, boss.y + (edge.y - boss.y) * t };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE2 Mending Tide: the heroic turn
    // ----------------------------------------------------------------------------------------------------------------
    struct MenderState
    {
        std::uint64_t guid = 0;
        bool ready = false;     // alive, at its spot, not casting
    };

    // The next Oracle to cast in turn: the first ready one after `last` (the guid that cast last; 0: none), wrapping.
    // nullopt: nobody is ready.
    inline std::optional<std::size_t> NextMender(std::vector<MenderState> const& oracles, std::uint64_t last)
    {
        if (oracles.empty())
            return std::nullopt;
        std::size_t start = 0;
        for (std::size_t i = 0; i < oracles.size(); ++i)
            if (last && oracles[i].guid == last)
            {
                start = i + 1;
                break;
            }
        for (std::size_t k = 0; k < oracles.size(); ++k)
        {
            std::size_t const i = (start + k) % oracles.size();
            if (oracles[i].ready)
                return i;
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE3 Net: the March's quiet window
    // ----------------------------------------------------------------------------------------------------------------

    // When a net due at `due` may be thrown given a March called at `marchCall` that ends at `marchEnd` (ms on the
    // fight clock): never in the 6 s before the call, never until the March is over (no net lands during a March).
    constexpr std::uint64_t NetThrowAt(std::uint64_t due, std::uint64_t marchCall, std::uint64_t marchEnd)
    {
        std::uint64_t const quietFrom = marchCall > Tune::kNetQuietBeforeMarchMs
            ? marchCall - Tune::kNetQuietBeforeMarchMs : 0;
        return (due >= quietFrom && due < marchEnd) ? marchEnd : due;
    }

    // The nearest netted player of `nets` for a Muckdweller at `from` (heroic has two). nullopt: no net.
    inline std::optional<std::size_t> NearestNet(Vec2 from, std::vector<Vec2> const& nets)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < nets.size(); ++i)
        {
            float const d = DungeonKit::Distance(from, nets[i]);
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE4 March of the Murlocs
    // ----------------------------------------------------------------------------------------------------------------

    // One wall a row starts from: the start point on the cavern's edge (the line's middle), the way it travels, how
    // far (the cavern's extent that way) and how wide (the extent across). NAVMESH 5.4: x -453.8..-393.8 (60 yd),
    // y -7.2..54.2 (61.5 yd).
    struct MarchWall
    {
        char const* name;
        float x;
        float y;
        float facing;       // radians: 0 north (+x), pi/2 west (+y)
        float travelYd;
        float widthYd;
    };

    inline constexpr std::array<MarchWall, 4> kMarchWalls{ {
        { "north", -393.8f, 23.5f, DungeonKit::kPi, 60.f, 61.5f },
        { "east", -423.8f, -7.2f, DungeonKit::kPi / 2.f, 61.5f, 60.f },
        { "south", -453.8f, 23.5f, 0.f, 60.f, 61.5f },
        { "west", -423.8f, 54.2f, DungeonKit::kPi * 1.5f, 61.5f, 60.f },
    } };

    // Rows of March `index` (0 = the first at 40 s): normal 1; heroic 2, 3, 4, then 4 (one a wall).
    constexpr std::uint32_t MarchRows(std::uint32_t index, bool heroic)
    {
        if (!heroic)
            return 1;
        std::uint32_t const rows = Tune::kMarchRowsHeroicFirst + index;
        return rows < Tune::kMarchRowsMax ? rows : Tune::kMarchRowsMax;
    }

    // The wall of row `row` of a March that starts at wall `first`: each row from another wall, the next one round
    // (north, east, south, west), so two rows in a row always cross at right angles.
    constexpr std::size_t MarchWallFor(std::size_t first, std::uint32_t row)
    {
        return (first + row) % kMarchWalls.size();
    }

    // ms from the call (the emote) to the last row's back edge leaving the cavern.
    constexpr std::uint32_t MarchDurationMs(std::uint32_t rows)
    {
        float travel = 0.f;
        for (MarchWall const& w : kMarchWalls)
            travel = travel > w.travelYd ? travel : w.travelYd;
        std::uint32_t const runMs = std::uint32_t((travel + Tune::kMarchBandYd) / Tune::kMarchSpeed * 1000.f) + 1;
        return Tune::kMarchWarnMs + (rows ? rows - 1 : 0) * Tune::kMarchRowSpacingMs + runMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE5 heroic: who the spear and the Puffer Carrier pick
    // ----------------------------------------------------------------------------------------------------------------

    // `rule` with every netted player excluded (`netted`: raw guids of the players a net bar marks or a net roots).
    inline DungeonKit::PickRule WithoutNetted(DungeonKit::PickRule rule, std::vector<std::uint64_t> const& netted)
    {
        rule.exclude.insert(rule.exclude.end(), netted.begin(), netted.end());
        return rule;
    }

    // R-1-B M1: Hurl Spear and the Puffer Carrier never pick a netted player (rooted, they cannot step out of 4 yd nor
    // lead a Carrier anywhere) while anyone else qualifies; only when everyone is netted the plain rule picks. The
    // engine half runs the same two PickPlayer calls (boss_gelihast_rework.cpp PickUnnetted).
    template <class Rand>
    std::optional<std::size_t> PickUnnetted(std::vector<DungeonKit::PickCandidate> const& candidates,
        DungeonKit::PickRule const& rule, std::vector<std::uint64_t> const& netted, Rand&& rand)
    {
        if (std::optional<std::size_t> const pick = DungeonKit::PickFrom(candidates, WithoutNetted(rule, netted), rand))
            return pick;
        return DungeonKit::PickFrom(candidates, rule, rand);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // GE5 heroic Rending Spear
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint32_t RendingTakenPct(std::uint32_t stacks)
    {
        return stacks * Tune::kRendingPct;
    }

    // The next beat of a clock that fired at `due` (late by any amount): every `every` ms, never in the past.
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint32_t every)
    {
        std::uint64_t next = due + every;
        while (next <= now)
            next += every;
        return next;
    }
}

#endif

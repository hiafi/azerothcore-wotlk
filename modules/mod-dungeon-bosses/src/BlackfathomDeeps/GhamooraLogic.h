/*
 * mod-dungeon-bosses, Blackfathom Deeps D2: Ghamoo-ra (4887), the pure, host-testable part (no engine headers;
 * tests/blackfathom_deeps_ghamoora_test.cpp). The spell ids of kSpellsGhamoora (221060-221119), the helper creatures
 * (301926-301928), the registry tags (drill rows 2 and 3, block 920-939; the numbers are G1's in BM MechanicDrill.h
 * kBfdTagGh*), the bar, the texts, the tuning (`namespace Tune`, rule 24) and the rules the host test pins: the Spout's
 * hit with Drenched, its alternating direction, the orb beats around the Spout, the geyser count per Spout, the throw's
 * landing (15 yd out, behind the jet, clipped onto the island) and the jet sweeping an orb.
 *
 * Build spec docs/dungeons/blackfathom-deeps-rework.md "Ghamoo-ra" (S:303-471, Build spec 436-471), rulings 13-19;
 * HANDOFF s3.5 D2 digest, s3.6, s3.8, s3.9 rows 2 and 3, s7 #22 A (the throw clipped), #24 A (Lethal for the bots),
 * s10. Health is BlackfathomDeepsRework.h Health::kGhamoora (never restated here). Mirrored stock code (AGENTS.md
 * credit rule): the Spout's stand-still handling follows boss_lurker_below.cpp (see boss_ghamoora_rework.cpp).
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; bearings in radians, 0 = +x, growing toward +y (the kit's).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_GHAMOORA_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_GHAMOORA_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include "DungeonKitLightLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Ghamoora
{
    using BlackfathomDeepsRework::Point3;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsGhamoora;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 920, 939 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_GHAMOORA;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_GHAMOORA;
    inline constexpr char kKey[] = "ghamoora";     // the log key and `.dbtest bfd ghamoora`

    // Declared in apps/dbc-tools source/npcs/blackfathom_deeps/ghamoora.py (same ids; lib/test_blackfathom_deeps_
    // ghamoora.py pins each name to its offset).
    enum GhamooraSpells : std::uint32_t
    {
        SPELL_SPOUT_WINDUP      = kSpellSlice.first + 0,    // the 3 s bar at the center (Frost, must land)
        SPELL_SPOUT_LOOK        = kSpellSlice.first + 1,    // the jet on him while it turns (SV 94116, his breath)
        SPELL_SPOUT_HIT         = kSpellSlice.first + 2,    // the jet's hit: resolve copy (Frost)
        SPELL_DRENCHED          = kSpellSlice.first + 3,    // the stacking debuff, 60 s (the script reads it)
        SPELL_SHELL_LOOK        = kSpellSlice.first + 4,    // the shell on him while it turns (SV 94118)
        SPELL_SHELL_SPIN_HIT    = kSpellSlice.first + 5,    // the 5 yd circle's ticks: resolve copy (Physical)
        SPELL_SPRAY             = kSpellSlice.first + 6,    // everyone every 2 s while it turns (script hit, Frost)
        SPELL_ORB_BUBBLE        = kSpellSlice.first + 7,    // the 4 s bubble on the carrier (SV 8399)
        SPELL_ORB_SPLASH        = kSpellSlice.first + 8,    // an orb dropped: everyone (script hit, Frost)
        SPELL_ORB_BURST_HIT     = kSpellSlice.first + 9,    // an orb touched: resolve copy (Frost)
        SPELL_GEYSER_HIT        = kSpellSlice.first + 10,   // a heroic geyser: resolve copy (Frost)
        SPELL_GEYSER_LOOK       = kSpellSlice.first + 11,   // the eruption on its stalker (SV 94117)
        SPELL_ORB_PATCH_LOOK    = kSpellSlice.first + 12,   // the 3 yd patch on the orb (SV 94115)
        // kSpellSlice.first + 13 .. kSpellSlice.last (221073-221119): spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 13;
    static_assert(kSpellSlice.Contains(SPELL_SPOUT_WINDUP) && kSpellSlice.Contains(SPELL_ORB_PATCH_LOOK),
        "Ghamoo-ra's spells sit in the slice");
    static_assert(kSpellsUsed == SPELL_ORB_PATCH_LOOK - SPELL_SPOUT_WINDUP + 1, "kSpellsUsed counts the enum");

    // The helpers (BlackfathomDeepsRework.h kCreaturesGhamoora; DT ghamoora.py). 301929 is spare.
    enum GhamooraCreatures : std::uint32_t
    {
        NPC_JET_STALKER     = BlackfathomDeepsRework::kCreaturesGhamoora.first + 0,    // the line light's stalker
        NPC_WATER_ORB       = BlackfathomDeepsRework::kCreaturesGhamoora.first + 1,    // a dropped orb (20782 at 1.5)
        NPC_GEYSER_STALKER  = BlackfathomDeepsRework::kCreaturesGhamoora.first + 2,    // a geyser's eruption look
    };
    static_assert(NPC_JET_STALKER == 301926 && NPC_GEYSER_STALKER == 301928, "D2's creature ids");

    // Registry tags: drill rows 2 and 3, block 920-939 (HANDOFF s3.9). The numbers are G1's (BM MechanicDrill.h
    // kBfdTagGh*): the live fight posts the same number for the same mechanic (rule 29). 927 and 928 are the drill's
    // heroic row only: a live heroic Spout is the same mechanic as the normal one, so it posts 920 and 921 (the row
    // split them only to report the two difficulties apart).
    enum GhamooraTags : std::uint32_t
    {
        TAG_SPOUT           = 920,  // the jet's line and its hit (both)
        TAG_SPOUT_FLOOR     = 921,  // its swept floor ahead (the look ahead; LightsFloorTag(920))
        TAG_SHELL           = 922,  // Shell Spin, 5 yd on him while it turns (both)
        TAG_GEYSER          = 923,  // heroic: a geyser
        TAG_ORB_CARRIER     = 924,  // a Water Orb's carrier between Spouts (no damage)
        TAG_ORB             = 925,  // a dropped orb between Spouts (the touch's hit)
        TAG_SPOUT_H         = 927,  // drill only: row 3's Spout
        TAG_SPOUT_FLOOR_H   = 928,  // drill only: row 3's swept floor
        TAG_ORB_CARRIER_JET = 929,  // heroic: a carrier while the jet turns (drops at the band's outer edge)
        TAG_ORB_JET         = 930,  // heroic: an orb dropped while the jet turns (the touch's hit)
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
        bool live;          // a live fight posts it (rule 29)
    };
    inline constexpr std::array<DrillTag, 10> kDrillTags{ {
        { TAG_SPOUT, "kBfdTagGhSpout", true },
        { TAG_SPOUT_FLOOR, "kBfdTagGhSpoutFloor", true },
        { TAG_SHELL, "kBfdTagGhShell", true },
        { TAG_GEYSER, "kBfdTagGhGeyser", true },
        { TAG_ORB_CARRIER, "kBfdTagGhOrb", true },
        { TAG_ORB, "kBfdTagGhOrbDrop", true },
        { TAG_SPOUT_H, "kBfdTagGhSpoutH", false },
        { TAG_SPOUT_FLOOR_H, "kBfdTagGhSpoutFloorH", false },
        { TAG_ORB_CARRIER_JET, "kBfdTagGhOrbH", true },
        { TAG_ORB_JET, "kBfdTagGhOrbDropH", true },
    } };

    // The kit latch's bar id (DungeonKit::BarLatch, rule 86). His only bar: no kick (the kick table: none).
    enum GhamooraBars : std::uint32_t
    {
        BAR_WINDUP  = 1,
    };

    // creature_text 4887 (rev_ghamoora_blackfathom_deeps.sql; DT ghamoora.py TEXTS renders the same rows).
    enum GhamooraTexts : std::uint8_t
    {
        TEXT_SPOUT  = 0,    // boss emote: "%s pulls into his shell and begins to turn!"
        TEXT_ORB    = 1,    // boss emote at the carrier: "%s spits a water orb at $n!"
    };

    // `.dbtest bfd ghamoora <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum GhamooraActions : std::int32_t
    {
        ACTION_TEST_SPOUT   = 1,    // the Spout now (the crawl, the wind-up, the jet)
        ACTION_TEST_ORB     = 2,    // a Water Orb now (also during the Spout on normal)
    };

    enum GhamooraData : std::uint32_t
    {
        DATA_TEST_ENGAGED   = 1,
        DATA_TEST_SPOUTS    = 2,    // Spouts started
        DATA_TEST_ORBS      = 3,    // live orbs on the floor
        DATA_TEST_PHASE     = 4,    // GhamooraPhase
    };

    enum class GhamooraPhase : std::uint8_t
    {
        Tank    = 0,    // melee and the orbs
        Crawl   = 1,    // walking to the center
        Windup  = 2,    // the 3 s bar, the jet dark
        Jet     = 3,    // the jet lit and turning
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24): every percent and cadence. Percent of the reference row, the tank row on the tank (rule 17).
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // Spout (S Build spec: 15 s, then every 40 s; a 3 s wind-up; one turn in 16 s; 45 by 4 yd)
        inline constexpr std::uint32_t kSpoutFirstMs = 15000;
        inline constexpr std::uint32_t kSpoutEveryMs = 40000;
        inline constexpr std::uint32_t kWindupMs = 3000;
        inline constexpr std::uint32_t kJetMs = 16000;
        inline constexpr float kJetLengthYd = 45.f;
        inline constexpr float kJetWidthYd = 4.f;
        inline constexpr float kJetDegPerSec = 22.5f;
        inline constexpr float kJetZBandYd = 6.f;
        inline constexpr std::uint32_t kLookAheadMs = 1500;        // rule 103; G1 row 2 `ahead=1500`
        inline constexpr std::uint32_t kLookAheadStepMs = 500;
        inline constexpr NH<float> kSpoutPct{ 45.f, 70.f };
        inline constexpr float kDrenchedPerStack = 0.5f;           // +50% on the next Spout hit per stack
        inline constexpr NH<std::uint32_t> kDrenchedMaxStacks{ 1, 0 };     // 0: no cap (heroic)
        inline constexpr std::uint32_t kDrenchedMs = 60000;
        inline constexpr std::uint32_t kCrawlTimeoutMs = 5000;     // then he is placed at the center
        inline constexpr float kCrawlArriveYd = 1.5f;

        // The orbit band (NAVMESH 5.2): bots orbit 5-17.8 yd from the center while the jet turns (F25)
        inline constexpr float kBandInnerYd = 5.f;
        inline constexpr float kBandOuterYd = 17.8f;
        // BFD CLEAR2 (2026-12-13) bug 2: where normal's bots are told to orbit (the strict band's outer edge for the
        // Shell and the jet with its look-ahead). At 17.8 yd the jet's edge moves 7 yd/s, a bot's run, and each 500 ms
        // look-ahead step jumps 3.5 yd, past the 2.75 yd a bot waits outside the end line, into a lethal pocket. At
        // 11 yd: 4.3 yd/s and 2.2 yd. Bot spots only; the jet, its hits and heroic keep kBandOuterYd.
        inline constexpr float kOrbitOuterYd = 11.f;
        inline constexpr float kIslandYd = 25.f;                   // the island's floor (100% floor within 30 yd)
        inline constexpr float kIslandZMin = -56.f;
        inline constexpr float kIslandZMax = -50.f;

        // The throw (S: thrown 15 yd, landing behind the jet; s7 #22 A: clipped onto the island)
        inline constexpr float kThrowYd = 15.f;
        inline constexpr float kThrowMaxRadiusYd = 24.f;
        inline constexpr float kThrowBehindDeg = 15.f;
        inline constexpr float kThrowSnapYd = 6.f;                 // the ideal snaps to a dry spot this near
        inline constexpr float kThrowSpeedXY = 20.f;
        inline constexpr float kThrowSpeedZ = 8.f;

        // Shell Spin and Spray
        inline constexpr float kShellRadiusYd = 5.f;
        inline constexpr NH<float> kShellPct{ 10.f, 25.f };        // a second
        inline constexpr std::uint32_t kShellTickMs = 1000;
        inline constexpr NH<float> kSprayPct{ 3.f, 5.f };
        inline constexpr std::uint32_t kSprayEveryMs = 2000;

        // Water Orb (S: 4 s bubble; normal 1 per 6 s between Spouts, heroic 1 per 6 s always)
        inline constexpr std::uint32_t kOrbFirstMs = 4000;
        inline constexpr std::uint32_t kOrbEveryMs = 6000;
        inline constexpr std::uint32_t kOrbWarnMs = 4000;
        inline constexpr float kOrbRadiusYd = 3.f;
        inline constexpr std::uint32_t kOrbArmMs = 1500;           // a fresh orb arms before a touch bursts it
        inline constexpr std::uint32_t kOrbTickMs = 250;           // the touch poll
        inline constexpr float kOrbOutYd = 18.f;                   // S: drop past 18 yd
        inline constexpr float kOrbDropRoomYd = 22.f;              // G1 row 2 `drop=edge room=22`
        inline constexpr NH<float> kOrbTouchPct{ 20.f, 40.f };
        inline constexpr NH<float> kOrbSplashPct{ 5.f, 8.f };
        inline constexpr float kOrbKnockSpeedXY = 8.f;
        inline constexpr float kOrbKnockSpeedZ = 4.f;
        inline constexpr std::uint32_t kOrbCap = 30;               // RB-57: the oldest go first

        // Heroic Geysers (S: 4 yd at random spots within 25 yd, 2 s markers, a batch every 0.5 s, 2 then +1 a Spout)
        inline constexpr float kGeyserRadiusYd = 4.f;
        inline constexpr std::uint32_t kGeyserWarnMs = 2000;
        inline constexpr std::uint32_t kGeyserBatchMs = 500;
        inline constexpr std::uint32_t kGeyserBase = 2;
        inline constexpr float kGeyserPct = 40.f;
        inline constexpr float kGeyserRangeYd = 25.f;
        inline constexpr float kGeyserKnockUpZ = 14.5f;            // 2 x 14.5 / 19.29 = 1.5 s up and down, 5.4 yd high
        inline constexpr std::uint32_t kGeyserLookMs = 1500;       // the eruption plays, then the stalker goes

        // The fight's tracked registry handles (R-1-A n-3): one is dropped from the list once it is this old, long
        // after its mechanic ended (the longest tracked one, an orb's follow, lives kOrbWarnMs; a hit or a geyser
        // less). Cleanup still cancels whatever is younger.
        inline constexpr std::uint32_t kTrackKeepMs = 10000;
        static_assert(kTrackKeepMs > 2 * kOrbWarnMs && kTrackKeepMs > 2 * kGeyserWarnMs,
            "a tracked handle outlives its mechanic before it is dropped");
    }

    // A tracked handle: `at` is the fight clock when it was registered.
    template <typename Handle>
    struct Tracked
    {
        Handle handle;
        std::uint32_t at = 0;
    };

    // Drops the entries registered kTrackKeepMs or more before `now` (n-3: the list stays bounded in a long pull).
    template <typename Handle>
    void PruneTracked(std::vector<Tracked<Handle>>& tracked, std::uint32_t now)
    {
        tracked.erase(std::remove_if(tracked.begin(), tracked.end(), [now](Tracked<Handle> const& t)
        {
            return now >= t.at && now - t.at >= Tune::kTrackKeepMs;
        }), tracked.end());
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (pinned by the host test)
    // ----------------------------------------------------------------------------------------------------------------

    // The Spout's hit on a player carrying `stacks` Drenched: the base plus 50% a stack (normal holds one stack).
    constexpr float SpoutPct(bool heroic, std::uint32_t stacks)
    {
        std::uint32_t const cap = Tune::kDrenchedMaxStacks(heroic);
        std::uint32_t const n = cap ? std::min(stacks, cap) : stacks;
        return Tune::kSpoutPct(heroic) * (1.f + Tune::kDrenchedPerStack * float(n));
    }

    // The direction of Spout `index` (0-based): +1 counter-clockwise first, then alternating (S: it alternates).
    constexpr int SpoutDirection(std::uint32_t index)
    {
        return index % 2 == 0 ? 1 : -1;
    }

    // BFD CLEAR2 (2026-12-13) bug 2: the bots' strict orbit band's outer radius. Heroic keeps the full band: its jet
    // carriers drop at the band's outer edge (F28), which a narrower band would forbid them.
    constexpr float OrbitOuterYd(bool heroic)
    {
        return heroic ? Tune::kBandOuterYd : Tune::kOrbitOuterYd;
    }

    // The time from a Spout's start to its jet's end.
    constexpr std::uint32_t SpoutLengthMs()
    {
        return Tune::kWindupMs + Tune::kJetMs;
    }

    // Does an orb started at `startMs` land before the next Spout's wind-up at `nextSpoutMs`? Normal: only orbs that
    // land first (1 per 6 s between Spouts); heroic: always.
    constexpr bool OrbFits(bool heroic, std::uint32_t startMs, std::uint32_t nextSpoutMs)
    {
        return heroic || startMs + Tune::kOrbWarnMs <= nextSpoutMs;
    }

    // Normal: the first orb after a jet ends at `jetEndMs` (S timeline: jet 18-34, orbs 38, 44, 50).
    constexpr std::uint32_t NextOrbAfterJet(std::uint32_t jetEndMs)
    {
        return jetEndMs + Tune::kOrbFirstMs;
    }

    // Heroic: geysers a batch during Spout `index` (0-based): 2, 3, 4 ... (ruling 19: one more each Spout, no cap).
    constexpr std::uint32_t GeyserCount(std::uint32_t index)
    {
        return Tune::kGeyserBase + index;
    }

    // The next beat of a period: never sooner than half a period from now (a late beat does not double up).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // The ideal landing of a throw from `from` (thrown by the jet turning `direction`, around `center`): kThrowYd
    // farther out (clipped to kThrowMaxRadiusYd, s7 #22 A) on a bearing kThrowBehindDeg behind the jet (the floor it
    // has swept).
    inline Vec2 ThrowIdeal(Vec2 center, Vec2 from, int direction)
    {
        float const r = DungeonKit::Distance(center, from);
        float const radius = std::min(r + Tune::kThrowYd, Tune::kThrowMaxRadiusYd);
        float const bearing = (r > 0.01f ? DungeonKit::BearingTo(center, from) : 0.f)
            - float(direction) * Tune::kThrowBehindDeg * DungeonKit::kPi / 180.f;
        return { center.x + radius * std::cos(bearing), center.y + radius * std::sin(bearing) };
    }

    // Is an orb at `orb` swept by the jet along `bearing` from `center` (its 3 yd circle touches the 45 by 4 line)?
    inline bool OrbSwept(Vec2 center, float bearing, Vec2 orb)
    {
        return DungeonKit::InLineLight(center, bearing, Tune::kJetLengthYd + Tune::kOrbRadiusYd,
            Tune::kJetWidthYd + 2.f * Tune::kOrbRadiusYd, orb);
    }

    // A geyser's spot from two uniform draws in [0, 1): uniform over the disc of kGeyserRangeYd round `center`.
    inline Vec2 GeyserSpot(Vec2 center, float u, float v)
    {
        float const r = Tune::kGeyserRangeYd * std::sqrt(std::clamp(u, 0.f, 1.f));
        float const a = DungeonKit::kTwoPi * std::clamp(v, 0.f, 1.f);
        return { center.x + r * std::cos(a), center.y + r * std::sin(a) };
    }

    // The throw's landings (NAVMESH 5.2, D2's own mesh check 2026-12-11): rings of 20, 22 and 24 yd round
    // kGhamooraSpoutCenter every 15 degrees, every one on the island's mesh with at least 5.7 yd to its shore
    // (z -53.46 to -52.76). The throw snaps its ideal onto the nearest within kThrowSnapYd (PickDrySpot).
    inline std::vector<Point3> const kThrowDrySpots = {
        { -423.00f, 207.00f, -53.15f, 0.f },   // r 20, 0 deg, clearance 21.3
        { -423.68f, 212.18f, -52.96f, 0.f },   // r 20, 15 deg, clearance 23.0
        { -425.68f, 217.00f, -52.90f, 0.f },   // r 20, 30 deg, clearance 25.6
        { -428.86f, 221.14f, -52.96f, 0.f },   // r 20, 45 deg, clearance 26.2
        { -433.00f, 224.32f, -53.03f, 0.f },   // r 20, 60 deg, clearance 24.3
        { -437.82f, 226.32f, -53.08f, 0.f },   // r 20, 75 deg, clearance 22.9
        { -443.00f, 227.00f, -53.11f, 0.f },   // r 20, 90 deg, clearance 21.5
        { -448.18f, 226.32f, -53.09f, 0.f },   // r 20, 105 deg, clearance 18.6
        { -453.00f, 224.32f, -53.07f, 0.f },   // r 20, 120 deg, clearance 14.4
        { -457.14f, 221.14f, -53.03f, 0.f },   // r 20, 135 deg, clearance 11.5
        { -460.32f, 217.00f, -52.90f, 0.f },   // r 20, 150 deg, clearance 11.8
        { -462.32f, 212.18f, -52.76f, 0.f },   // r 20, 165 deg, clearance 9.8
        { -463.00f, 207.00f, -52.76f, 0.f },   // r 20, 180 deg, clearance 11.7
        { -462.32f, 201.82f, -52.87f, 0.f },   // r 20, 195 deg, clearance 16.1
        { -460.32f, 197.00f, -52.94f, 0.f },   // r 20, 210 deg, clearance 15.0
        { -457.14f, 192.86f, -52.97f, 0.f },   // r 20, 225 deg, clearance 13.1
        { -453.00f, 189.68f, -53.02f, 0.f },   // r 20, 240 deg, clearance 14.7
        { -448.18f, 187.68f, -52.98f, 0.f },   // r 20, 255 deg, clearance 17.7
        { -443.00f, 187.00f, -53.00f, 0.f },   // r 20, 270 deg, clearance 19.5
        { -437.82f, 187.68f, -52.97f, 0.f },   // r 20, 285 deg, clearance 18.5
        { -433.00f, 189.68f, -52.87f, 0.f },   // r 20, 300 deg, clearance 16.2
        { -428.86f, 192.86f, -52.76f, 0.f },   // r 20, 315 deg, clearance 14.2
        { -425.68f, 197.00f, -52.85f, 0.f },   // r 20, 330 deg, clearance 15.7
        { -423.68f, 201.82f, -53.05f, 0.f },   // r 20, 345 deg, clearance 19.0
        { -421.00f, 207.00f, -53.35f, 0.f },   // r 22, 0 deg, clearance 19.3
        { -421.75f, 212.69f, -53.04f, 0.f },   // r 22, 15 deg, clearance 21.1
        { -423.95f, 218.00f, -53.03f, 0.f },   // r 22, 30 deg, clearance 23.4
        { -427.44f, 222.56f, -53.00f, 0.f },   // r 22, 45 deg, clearance 24.1
        { -432.00f, 226.05f, -53.08f, 0.f },   // r 22, 60 deg, clearance 22.2
        { -437.31f, 228.25f, -53.13f, 0.f },   // r 22, 75 deg, clearance 20.8
        { -443.00f, 229.00f, -53.16f, 0.f },   // r 22, 90 deg, clearance 19.5
        { -448.69f, 228.25f, -53.14f, 0.f },   // r 22, 105 deg, clearance 18.0
        { -454.00f, 226.05f, -53.13f, 0.f },   // r 22, 120 deg, clearance 13.1
        { -458.56f, 222.56f, -53.08f, 0.f },   // r 22, 135 deg, clearance 9.4
        { -462.05f, 218.00f, -52.93f, 0.f },   // r 22, 150 deg, clearance 10.1
        { -464.25f, 212.69f, -52.76f, 0.f },   // r 22, 165 deg, clearance 7.8
        { -465.00f, 207.00f, -52.80f, 0.f },   // r 22, 180 deg, clearance 10.3
        { -464.25f, 201.31f, -52.94f, 0.f },   // r 22, 195 deg, clearance 15.4
        { -462.05f, 196.00f, -53.01f, 0.f },   // r 22, 210 deg, clearance 13.3
        { -458.56f, 191.44f, -53.08f, 0.f },   // r 22, 225 deg, clearance 11.0
        { -454.00f, 187.95f, -53.16f, 0.f },   // r 22, 240 deg, clearance 12.8
        { -448.69f, 185.75f, -53.10f, 0.f },   // r 22, 255 deg, clearance 16.6
        { -443.00f, 185.00f, -53.10f, 0.f },   // r 22, 270 deg, clearance 17.6
        { -437.31f, 185.75f, -53.07f, 0.f },   // r 22, 285 deg, clearance 16.4
        { -432.00f, 187.95f, -52.97f, 0.f },   // r 22, 300 deg, clearance 14.6
        { -427.44f, 191.44f, -52.81f, 0.f },   // r 22, 315 deg, clearance 12.1
        { -423.95f, 196.00f, -53.05f, 0.f },   // r 22, 330 deg, clearance 13.9
        { -421.75f, 201.31f, -53.25f, 0.f },   // r 22, 345 deg, clearance 18.0
        { -419.00f, 207.00f, -53.46f, 0.f },   // r 24, 0 deg, clearance 17.4
        { -419.82f, 213.21f, -53.11f, 0.f },   // r 24, 15 deg, clearance 19.2
        { -422.22f, 219.00f, -53.13f, 0.f },   // r 24, 30 deg, clearance 21.7
        { -426.03f, 223.97f, -53.04f, 0.f },   // r 24, 45 deg, clearance 22.6
        { -431.00f, 227.78f, -53.12f, 0.f },   // r 24, 60 deg, clearance 20.6
        { -436.79f, 230.18f, -53.18f, 0.f },   // r 24, 75 deg, clearance 18.7
        { -443.00f, 231.00f, -53.21f, 0.f },   // r 24, 90 deg, clearance 17.5
        { -449.21f, 230.18f, -53.19f, 0.f },   // r 24, 105 deg, clearance 17.0
        { -455.00f, 227.78f, -53.17f, 0.f },   // r 24, 120 deg, clearance 12.0
        { -459.97f, 223.97f, -53.11f, 0.f },   // r 24, 135 deg, clearance 8.1
        { -463.78f, 219.00f, -52.96f, 0.f },   // r 24, 150 deg, clearance 8.7
        { -466.18f, 213.21f, -52.76f, 0.f },   // r 24, 165 deg, clearance 5.7
        { -467.00f, 207.00f, -52.85f, 0.f },   // r 24, 180 deg, clearance 9.0
        { -466.18f, 200.79f, -53.00f, 0.f },   // r 24, 195 deg, clearance 15.0
        { -463.78f, 195.00f, -53.07f, 0.f },   // r 24, 210 deg, clearance 11.9
        { -459.97f, 190.03f, -53.16f, 0.f },   // r 24, 225 deg, clearance 9.6
        { -455.00f, 186.22f, -53.27f, 0.f },   // r 24, 240 deg, clearance 11.2
        { -449.21f, 183.82f, -53.21f, 0.f },   // r 24, 255 deg, clearance 14.6
        { -443.00f, 183.00f, -53.20f, 0.f },   // r 24, 270 deg, clearance 15.7
        { -436.79f, 183.82f, -53.17f, 0.f },   // r 24, 285 deg, clearance 14.4
        { -431.00f, 186.22f, -53.15f, 0.f },   // r 24, 300 deg, clearance 13.2
        { -426.03f, 190.03f, -52.95f, 0.f },   // r 24, 315 deg, clearance 10.7
        { -422.22f, 195.00f, -53.20f, 0.f },   // r 24, 330 deg, clearance 12.3
        { -419.82f, 200.79f, -53.45f, 0.f },   // r 24, 345 deg, clearance 16.6
    };

    // The throw's landing: the dry spot nearest the ideal (within kThrowSnapYd, else the nearest anywhere).
    inline std::optional<Point3> ThrowLanding(Vec2 center, Vec2 from, int direction)
    {
        Vec2 const ideal = ThrowIdeal(center, from, direction);
        Point3 const at{ ideal.x, ideal.y, 0.f, 0.f };
        if (std::optional<Point3> spot = BlackfathomDeepsShared::PickDrySpot(kThrowDrySpots, at, 0.f,
            Tune::kThrowSnapYd))
            return spot;
        return BlackfathomDeepsShared::PickDrySpot(kThrowDrySpots, at, 0.f, 1000.f);
    }
}

#endif

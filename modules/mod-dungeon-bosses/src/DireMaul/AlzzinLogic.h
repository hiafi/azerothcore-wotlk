/*
 * mod-dungeon-bosses, Dire Maul D4: Alzzin the Wildshaper (11492), the pure, host-testable part (no engine headers;
 * tests/dire_maul_alzzin_test.cpp). AlzzinFight.h (the hard mode's hooks) includes it; the types D4H reads are at the
 * top (the tier, the forms, the phases, the hazards, the tendril sources, the creature split) and never change shape.
 *
 * Spec: docs/dungeons/dire-maul-1-east.md "Alzzin the Wildshaper" (E 680-1031, Build spec 944-1031: AZ1-AZ10, AZ20;
 * AZ11-AZ19 are D4H's), hub rulings 24, 25, 28, 34, 113, 129, 130; handoff section 3.5 D4 digest and rules 1-75, the
 * kick table, sections 3.6 (health), 3.8 (the cavern), 3.9 row 4, 3.10 (VR AZ), section 7 #12 A (his path goes), #24 A
 * (tendrils clipped at the first column or wall, 15 to 40 yd; R24 made the top 25 / 25 / 35 yd, seeds keep 40),
 * section 10 (all as recommended).
 *
 * The cavern (NAVMESH East 4, re-measured for this WP from the B0 mesh: the outer contour of the cavern's floor,
 * eroded 1 yd and simplified to 1 yd, the Crumble Wall's corridor cut at its mouth): kCavern below, the six solid
 * columns as keep-out circles (the mesh holes' half extents), the Vine at (277.7, -423.2), the wall at (252.3, -404.9).
 * Bearings are the map's orientation (0 = +x, increasing toward +y), as NAVMESH prints them.
 *
 * No stock code is mirrored: his SmartAI 11492 (rows 0-21, action lists 1149200-1149203) and the minion's 11460 row 0
 * are dropped by rev_alzzin_dire_maul.sql; stock Vicious Bite 19319 is cast as it is (never edited).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_ALZZIN_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace DireMaulAlzzin
{
    using DireMaulRework::IdSlice;
    using DireMaulRework::kWarningFloorMs;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // The types AlzzinFight.h shows the hard mode package (D4H). Stable: D4H builds on them.
    // ----------------------------------------------------------------------------------------------------------------

    // The fight's tier (AlzzinFight::FightTier): the hard mode is a heroic pull the instance armed (IsHardModePull).
    // Every D4 number has an N, H and HM value (the Build spec's three columns).
    enum class Tier : std::uint8_t
    {
        Normal,
        Heroic,
        HardMode,
    };

    constexpr Tier TierFor(bool heroic, bool hardModePull)
    {
        return !heroic ? Tier::Normal : hardModePull ? Tier::HardMode : Tier::Heroic;
    }

    inline std::array<char const*, 3> constexpr kTierNames{ { "normal", "heroic", "hardmode" } };

    constexpr char const* TierName(Tier t)
    {
        return kTierNames[static_cast<std::size_t>(t)];
    }

    // One number per tier (the Build spec's N / H / HM columns).
    template <typename T>
    struct NHM
    {
        T normal;
        T heroic;
        T hardMode;

        constexpr T Get(Tier t) const { return t == Tier::Normal ? normal : t == Tier::Heroic ? heroic : hardMode; }
        constexpr T operator()(Tier t) const { return Get(t); }
    };

    // AZ1 his shapes, in their fixed order (satyr, wolf, tree), 20 s each; Heir is the hard mode's fourth shape
    // (AZ19), which never changes again (AlzzinFight::BeginHeir).
    enum class Form : std::uint8_t
    {
        Satyr,
        Wolf,
        Tree,
        Heir,
    };

    inline std::array<char const*, 4> constexpr kFormNames{ { "satyr", "wolf", "tree", "heir" } };

    constexpr char const* FormName(Form f)
    {
        return kFormNames[static_cast<std::size_t>(f)];
    }

    // D4's phases (AlzzinHardMode::OnPhase): the Vine from the pull, the Breach once open (50% normal and heroic, 65%
    // on the hard mode), the Heir once the package called BeginHeir.
    std::uint32_t constexpr kPhaseVine = 1;
    std::uint32_t constexpr kPhaseBreach = 2;
    std::uint32_t constexpr kPhaseHeir = 3;

    // The avoidable hits D4 lands on a player (AlzzinHardMode::OnHazardHit): Corruption's "standing on a tendril" (one
    // call per player per 1 s tick, after the damage) and its 25-point avoidable hits (the Wither pulse, the wolf's
    // run). Thorn Blades, Fel Seep and Lash are the package's own.
    enum class Hazard : std::uint8_t
    {
        TendrilStand,
        WitherPulse,
        WolfRun,
    };

    // How a tendril came to be (AlzzinFight::TendrilInfo::source).
    enum class TendrilSource : std::uint8_t
    {
        Grown,          // AZ2: at the pull and at each form change, toward a random player
        Fork,           // AZ2 heroic and hard mode: a branch of a tendril alive at a form change
        Regrowth,       // AZ2 heroic and hard mode: a cut tendril back from its stump (60 s / 25 s)
        Seed,           // AZ9: a planted seed's tendril, from the seed's spot toward the Vine
    };

    inline std::array<char const*, 4> constexpr kSourceNames{ { "grown", "fork", "regrowth", "seed" } };

    constexpr char const* SourceName(TendrilSource s)
    {
        return kSourceNames[static_cast<std::size_t>(s)];
    }

    // Creatures (section 3.3: 301645-301654 are D4's and D4H's). D4 takes the first five, D4H the last five.
    IdSlice constexpr kCreaturesAlzzin{ 301645, 301649 };
    IdSlice constexpr kCreaturesNightmareGrove{ 301650, 301654 };       // D4H: Ironbark's Dream, Fel Meteor, ...

    enum AlzzinCreatures : std::uint32_t
    {
        NPC_FELVINE_NODE            = 301645,   // AZ2 the kill target at a tendril's tip (8,000 / 14,000 / 16,000)
        NPC_TENDRIL_STALKER         = 301646,   // AZ2 a tendril's owner at its Vine end (the registry line, rule 31)
        NPC_SEED_STALKER            = 301647,   // AZ9 a seed being planted (its look; the seed's tendril starts here)
    };

    // Text groups of 11492 (creature_text, D4's rev writes all of them; E 1012-1025).
    std::uint8_t constexpr kSayAggro = 0;
    std::uint8_t constexpr kEmoteSatyr = 1;
    std::uint8_t constexpr kEmoteWolf = 2;
    std::uint8_t constexpr kEmoteTree = 3;
    std::uint8_t constexpr kSayTakeRoot = 4;
    std::uint8_t constexpr kSayBreach = 5;
    std::uint8_t constexpr kSayHardModePull = 6;    // D4 yells it in place of line 0 at an armed pull
    std::uint8_t constexpr kSayTurned = 7;          // the package's (AZ14): fight.Say(kSayTurned, player)
    std::uint8_t constexpr kSayHeir = 8;            // D4 yells it inside BeginHeir (AZ19)
    std::uint8_t constexpr kSayDeath = 9;

    // ----------------------------------------------------------------------------------------------------------------
    // D4's spells (DireMaulRework.h kSpellsAlzzin 217430-217499; apps/dbc-tools source/npcs/dire_maul/alzzin.py,
    // lib/test_dire_maul_alzzin.py pins each id against this list). 217454-217499 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum AlzzinSpells : std::uint32_t
    {
        SPELL_SHIFT_LOOK            = 217430,   // AZ1 the shape change's flash (SV 653), on himself
        SPELL_DIRE_WOLF_FORM        = 217431,   // AZ1 wolf: +75% melee haste (the stock 22660's haste, a copy)
        SPELL_TREE_FORM             = 217432,   // AZ1 tree: the shape's marker (no stats: the root carries them)
        SPELL_CREEPING_FELVINE      = 217433,   // AZ2 the tendril's standing tick: resolve copy, Nature
        SPELL_TENDRIL_BEAM          = 217434,   // AZ2 the tendril's look: a beam from its stalker to its Node (94006)
        SPELL_WITHER_BAR            = 217435,   // AZ4 the 2 s bar (InterruptFlags 0: it must land)
        SPELL_WITHER_PULSE          = 217436,   // AZ4 the pulse along every tendril: resolve copy, Nature (SV 139)
        SPELL_WITHER_DOT            = 217437,   // AZ4 the Disease DoT: 5% / 8% per 3 s for 21 s (refflat periodic)
        SPELL_ENERVATE              = 217438,   // AZ5 the 2 s kickable cast (Shadow) and its 10 s drain marker (SV 19)
        SPELL_RUN_THE_VINE          = 217439,   // AZ6 a run lane: resolve copy, Physical (ignores armor)
        SPELL_MANGLE                = 217440,   // AZ6 / AZ7 the bleed (4% / 6% per 2 s, 20 s) and the 50% slow
        SPELL_TAKE_ROOT             = 217441,   // AZ8 rooted: +3,000 armor (a marker; the root is SetControlled)
        SPELL_WILD_REGENERATION     = 217442,   // AZ8 the heal (custom value: 2% of his health per rooted tendril)
        SPELL_FELVINE_SHARD         = 217443,   // AZ3 +10% damage and healing for 20 s
        SPELL_FELVINE_SHARD_HM      = 217444,   // AZ3 hard mode: +25% damage and healing for 20 s (rank 2)
        SPELL_FELVINE_PULSE         = 217445,   // AZ10 the heroic Pulse (custom value: 3% / 4% per tendril), Nature
        SPELL_PLANT_SEED            = 217446,   // AZ9 the imp's planting marker (kill order: HasAura)
        SPELL_HEIR_BAR              = 217447,   // AZ19 the 3 s change into the fourth shape (BeginHeir)
        SPELL_SEED_LOOK             = 217448,   // AZ9 the seed's look on its stalker while it is planted
        SPELL_RUN_LOOK              = 217449,   // AZ6 the wolf's dash flash at each lane (SV 653)
        SPELL_ROOT_LOOK             = 217450,   // AZ8 the roots round his feet while rooted (SV 38, never the tendril)
        SPELL_ENERVATE_DRAIN_LOOK   = 217451,   // AZ5 a drain tick's flash on the victim (SV 19)
        // One hit a second however many tendrils overlap (the registry lines' rider, and their excludeAuras): a
        // player standing where tendrils cross, or at the Vine, takes one tick a second and one Wither pulse.
        SPELL_FELVINE_CONTACT       = 217452,   // AZ2 0.9 s marker after a tendril tick
        SPELL_WITHERED              = 217453,   // AZ4 1 s marker after a Wither pulse hit
    };

    // D4's spells in use (217430 to 217453); lib/test_dire_maul_alzzin.py pins the count.
    std::uint32_t constexpr kSpellsUsed = 24;

    // WP-V's looks (apps/dbc-tools source/npcs/dire_maul/_visuals.py; the DT test pins them). The satyr is his own
    // model (DeMorph); the wolf and the tree are creature 4274's and 11461's displays (handoff D4 digest).
    std::uint32_t constexpr kDisplayWolf = 20180;
    std::uint32_t constexpr kDisplayTree = 13173;
    std::uint32_t constexpr kDisplayHeir = 12334;

    // Stock spells cast as they are (never edited): Vicious Bite (AZ7, weapon damage + bonus, "as stock").
    std::uint32_t constexpr SPELL_STOCK_VICIOUS_BITE = 19319;

    // Registry tags (G1-E's table: 498 Tendril, 499 RunVine; 506-507 D4's live-only shapes; 508-509 left to D4H).
    enum AlzzinTags : std::uint32_t
    {
        TAG_TENDRIL                 = 498,  // Zone/498: a tendril's standing tick (persistent line from the Vine)
        TAG_RUN_VINE                = 499,  // Zone/499: a Run the Vine lane
        TAG_WITHER                  = 506,  // Zone/506: Wither along the Vine (one line per tendril, live only)
        TAG_SHARD                   = 507,  // Soak/507: a Felvine Shard pick-up (live only)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every number a named constant; unruled ones are switches listed in the report)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health (section 3.6; the spec's figures: normal 220,000, heroic 400,000, hard mode 650,000)
        inline NHM<std::uint32_t> constexpr kBossHealth{ 220000, 400000, 650000 };
        inline NHM<std::uint32_t> constexpr kNodeHealth{ 8000, 14000, 16000 };
        std::uint32_t constexpr kNodeCorpseMs = 3000;      // a dead Node's corpse goes this long after its death
        // The imp: R1 B (was 2,500 / 4,500 / 5,000), with kPlantMs, so bots keep the first wave's seeds (below).
        inline NHM<std::uint32_t> constexpr kMinionHealth{ 900, 1000, 1000 };

        // AZ1 the shapes
        std::uint32_t constexpr kFormMs = 20000;

        // AZ2 the tendrils
        float constexpr kTendrilWidthYd = 3.f;
        float constexpr kTendrilHalfYd = kTendrilWidthYd / 2.f;
        // R24 (user 2026-12-09, CLEAR4): shorter lanes put the Nodes nearer the middle, so the edge spots are easier
        // to reach (was 40 yd on every tier); the hard mode keeps a longer reach than heroic.
        inline NHM<float> constexpr kTendrilMaxYd{ 25.f, 25.f, 35.f };
        float constexpr kTendrilMinYd = 15.f;               // s7 #24 A: a bearing whose first 15 yd are clear
        float constexpr kSeedTendrilMinYd = 10.f;           // a seed's tendril (unruled: the plant spot's pick floor)
        float constexpr kSeedTendrilMaxYd = 40.f;           // a seed's tendril keeps the s7 #24 A 40 yd (R24 left it)
        std::uint32_t constexpr kGrowMs = 2000;             // "grows over 2 s behind a line marker"
        std::uint32_t constexpr kTendrilTickMs = 1000;
        inline NHM<float> constexpr kTendrilPct{ 5.f, 25.f, 30.f };
        // 0: no regrowth (normal). R22 A (user 2026-12-09, CLEAR3): heroic 60 s (was 30 s), so the bots' cuts
        // outpace it; the hard mode keeps 25 s.
        inline NHM<std::uint32_t> constexpr kRegrowMs{ 0, 60000, 25000 };
        inline NHM<bool> constexpr kForks{ false, true, true };
        float constexpr kForkDeg = 25.f;                    // a fork's bearing off its parent's (unruled)
        float constexpr kBearingStepDeg = 5.f;              // the bearing search (NAVMESH's 5 degree steps)
        float constexpr kClipStepYd = 0.5f;
        float constexpr kClearPadYd = 0.25f;                // a lane's band this far from a column or the edge
        // Rule 48: the uncapped heroic count's technical ceiling (registry 256, rule 49), logged when reached.
        std::uint32_t constexpr kTendrilCeiling = 24;

        // AZ3 the Shards
        inline NHM<std::uint32_t> constexpr kShardSpell{ SPELL_FELVINE_SHARD, SPELL_FELVINE_SHARD,
            SPELL_FELVINE_SHARD_HM };
        inline NHM<float> constexpr kShardPct{ 10.f, 10.f, 25.f };
        std::uint32_t constexpr kShardBuffMs = 20000;
        std::uint32_t constexpr kShardLifeMs = 30000;       // unruled: a Shard left on the floor fades
        float constexpr kShardTouchYd = 2.f;
        std::uint32_t constexpr kShardPollMs = 250;

        // AZ4 Wither along the Vine
        std::uint32_t constexpr kWitherFirstMs = 5000;      // into satyr form
        std::uint32_t constexpr kWitherSecondMs = 13000;
        std::uint32_t constexpr kWitherBarMs = 2000;
        std::uint32_t constexpr kHeirWitherEveryMs = 10000; // AZ19 hard mode phase 3
        inline NHM<float> constexpr kWitherPct{ 50.f, 70.f, 80.f };
        std::uint32_t constexpr kWitherDotTickMs = 3000;
        std::uint32_t constexpr kWitherDotMs = 21000;
        inline NHM<std::uint32_t> constexpr kWitherDotHundredths{ 500, 800, 800 };

        // AZ5 Enervate
        std::uint32_t constexpr kEnervateAtMs = 9000;       // into satyr form
        std::uint32_t constexpr kEnervateCastMs = 2000;
        std::uint32_t constexpr kEnervateDrainMs = 10000;
        std::uint32_t constexpr kEnervateTickMs = 1000;
        inline NHM<float> constexpr kEnervateDrainPct{ 4.f, 6.f, 6.f };     // of maximum mana per second
        float constexpr kEnervateRangeYd = 30.f;

        // AZ6 Run the Vine
        std::uint32_t constexpr kRunStartMs = 2000;         // into wolf form: the first lane's mark
        std::uint32_t constexpr kRunLaneWarnMs = 1500;
        float constexpr kRunWidthYd = kTendrilWidthYd;
        inline NHM<float> constexpr kRunOverrunYd{ 0.f, 10.f, 10.f };
        inline NHM<float> constexpr kRunPct{ 60.f, 80.f, 90.f };
        float constexpr kRunSpeedYdPerSec = 40.f;           // his dash along a lane (a look: the lane resolves at once)
        // Rule 48: lanes a 20 s wolf form can hold at 1.5 s each after the 2 s start, leaving 1.5 s to come back.
        std::uint32_t constexpr kRunLaneCeiling = 11;

        // AZ7 Mangle and the bite
        std::uint32_t constexpr kMangleTickMs = 2000;
        std::uint32_t constexpr kMangleMs = 20000;
        inline NHM<std::uint32_t> constexpr kMangleHundredths{ 400, 600, 600 };
        float constexpr kMangleSlowPct = 50.f;
        std::uint32_t constexpr kMangleAfterRunMs = 500;    // his first Mangle on the tank after the run
        std::uint32_t constexpr kBiteFirstMs = 4000;        // stock: 4 s, then 6 to 8 s (7 s here)
        std::uint32_t constexpr kBiteEveryMs = 7000;

        // AZ8 Take Root
        std::uint32_t constexpr kRootAtMs = 3000;           // into tree form
        std::uint32_t constexpr kRootWalkMaxMs = 8000;      // a walk this long ends where he stands (logged)
        float constexpr kRootReachYd = 3.f;                 // he stops this short of the Node
        inline NHM<float> constexpr kRootRadiusYd{ 0.f, 30.f, 30.f };       // 0: the nearest Node only (normal)
        float constexpr kRootHealPct = 2.f;                 // of his health per second per rooted tendril
        // R22 B (user 2026-12-09, CLEAR3): heroic roots only tendrils grown before the tree form began; one grown or
        // forked at the change gives the bots no time to cut it. Normal and the hard mode root every tendril.
        inline NHM<bool> constexpr kRootOnlyOlder{ false, true, false };
        // R24 B (user 2026-12-09, CLEAR4): heroic roots at most 3 tendrils (6%/s), the nearest to him, so one missed
        // far Node costs a slice of his health, not a full reset. Normal roots one (its radius is 0); 0: the hard mode
        // roots every tendril in reach (uncapped).
        inline NHM<std::uint32_t> constexpr kRootCap{ 1, 3, 0 };
        std::uint32_t constexpr kRootHealTickMs = 1000;
        std::int32_t constexpr kRootArmor = 3000;           // the stock Tree Form's armor, carried by the root

        // AZ9 the Breach
        inline NHM<float> constexpr kBreachPct{ 50.f, 50.f, 65.f };
        std::uint32_t constexpr kBreachFirstWave = 6;
        inline NHM<std::uint32_t> constexpr kWaveSize{ 2, 3, 3 };
        std::uint32_t constexpr kWaveEveryMs = 15000;
        // R1 B (was 6 / 4 / 4 s): the first wave's six imps walk about 5.5 s from the wall and plant in 6 / 5 / 5 s;
        // bots (about 700 add DPS per three DPS) kill all six in 7.7 s of 11.5 s (normal) and 8.6 s of 10.5 s
        // (heroic, hard mode; about 22% to spare).
        inline NHM<std::uint32_t> constexpr kPlantMs{ 6000, 5000, 5000 };
        float constexpr kPlantMinFromVineYd = 15.f;
        float constexpr kPlantClearYd = 1.5f;
        float constexpr kPlantArriveYd = 1.5f;
        std::uint32_t constexpr kPlantWalkMaxMs = 15000;    // a walk this long plants where it stands (logged)
        std::uint32_t constexpr kPlantTries = 48;
        // Rule 48: live imps (registry-free, but every one is a unit); a wave past it is cut and logged.
        std::uint32_t constexpr kMinionCeiling = 18;

        // AZ10 the Felvine Pulse (heroic and hard mode)
        std::uint32_t constexpr kPulseEveryMs = 5000;
        inline NHM<float> constexpr kPulsePct{ 0.f, 3.f, 4.f };

        // AZ19 the Heir's change (BeginHeir)
        std::uint32_t constexpr kHeirBarMs = 3000;

        // Rule 15: a refused bar retries in 1 s.
        std::uint32_t constexpr kRetryMs = 1000;

        // PickClearSpot
        std::uint32_t constexpr kClearSpotTries = 64;
        float constexpr kClearSpotGridYd = 2.f;

        static_assert(kGrowMs >= kWarningFloorMs, "rule 24: the tendril's growth is its warning");
        static_assert(kWitherBarMs >= kWarningFloorMs, "rule 24: Wither along the Vine's bar");
        static_assert(kEnervateCastMs >= kWarningFloorMs, "rule 24: Enervate's cast");
        static_assert(kRunLaneWarnMs >= kWarningFloorMs, "rule 24: a Run the Vine lane's mark");
        static_assert(kRunStartMs + kRunLaneCeiling * kRunLaneWarnMs + kRunLaneWarnMs <= kFormMs,
            "the longest run fits its wolf form");
        static_assert(kWitherSecondMs + kWitherBarMs < kFormMs, "both pulses land inside the satyr form");
        static_assert(kEnervateAtMs >= kWitherFirstMs + kWitherBarMs
            && kEnervateAtMs + kEnervateCastMs <= kWitherSecondMs, "Enervate sits between the two pulses");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The cavern (see the file comment). z band -123 to -113 (NAVMESH), floor z about -120.
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<Vec2, 27> constexpr kCavern{ {
        { 221.8f, -485.2f }, { 221.8f, -438.2f }, { 227.8f, -424.8f }, { 231.2f, -421.2f }, { 239.2f, -413.8f },
        { 252.2f, -408.8f }, { 257.8f, -407.2f }, { 260.2f, -407.8f }, { 261.2f, -411.2f }, { 267.8f, -415.8f },
        { 275.2f, -415.2f }, { 282.2f, -412.8f }, { 290.8f, -419.2f }, { 296.2f, -424.2f }, { 302.2f, -437.8f },
        { 302.2f, -492.2f }, { 296.2f, -505.2f }, { 284.8f, -516.2f }, { 284.8f, -519.8f }, { 266.2f, -528.2f },
        { 254.8f, -532.2f }, { 249.8f, -532.2f }, { 251.2f, -525.8f }, { 239.8f, -519.8f }, { 239.8f, -516.2f },
        { 227.8f, -505.2f }, { 222.2f, -492.8f },
    } };
    float constexpr kCavernZMin = -123.f;
    float constexpr kCavernZMax = -113.f;
    float constexpr kFloorZ = -120.f;

    struct Column
    {
        Vec2 center;
        float radius;
    };

    // The six solid columns (NAVMESH gap 11: the mesh holes' centers, half their extents as the radius).
    inline std::array<Column, 6> constexpr kColumns{ {
        { { 231.0f, -446.0f }, 2.8f },
        { { 240.3f, -468.2f }, 4.0f },
        { { 261.0f, -414.9f }, 2.8f },
        { { 294.0f, -445.0f }, 2.8f },
        { { 241.1f, -425.6f }, 4.0f },
        { { 284.3f, -424.1f }, 3.8f },
    } };

    Vec2 constexpr kVine{ 277.7f, -423.2f };
    float constexpr kVineZ = -119.18f;
    Vec2 constexpr kSpawn{ 274.8f, -427.3f };
    float constexpr kSpawnZ = -119.96f;
    float constexpr kSpawnO = 0.97f;
    Vec2 constexpr kWall{ 252.3f, -404.9f };            // the Crumble Wall 177220: the imps come through here
    float constexpr kWallZ = -117.76f;

    // Distance from `p` to the cavern's edge (0 outside).
    inline float EdgeDistance(Vec2 p)
    {
        if (!DungeonKit::PointInPolygon(std::span<Vec2 const>(kCavern), p))
            return 0.f;
        float best = 1e9f;
        for (std::size_t i = 0, j = kCavern.size() - 1; i < kCavern.size(); j = i++)
            best = std::min(best, DungeonKit::SegmentDistance(kCavern[j], kCavern[i], p));
        return best;
    }

    inline bool InCavern(Vec2 p)
    {
        return DungeonKit::PointInPolygon(std::span<Vec2 const>(kCavern), p);
    }

    inline bool InCavern(Vec2 p, float z)
    {
        return z >= kCavernZMin && z <= kCavernZMax && InCavern(p);
    }

    // His arena (the leash, rule 39's FightPlayers): the cavern with its z band.
    inline DungeonKit::Arena AlzzinArena()
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(std::vector<Vec2>(kCavern.begin(), kCavern.end()),
            kCavernZMin, kCavernZMax));
    }

    // `p` is inside a column widened by `pad`.
    inline bool OnColumn(Vec2 p, float pad = 0.f)
    {
        for (Column const& c : kColumns)
            if (DungeonKit::Distance(p, c.center) < c.radius + pad)
                return true;
        return false;
    }

    // A disc of `radius` round `p` is on the floor: inside the cavern by `radius` and off every column by it.
    inline bool FloorClear(Vec2 p, float radius)
    {
        return EdgeDistance(p) >= std::max(radius, 0.01f) && !OnColumn(p, radius);
    }

    // How far a band of `halfWidth` runs from `from` along `bearing` (radians) on the floor before it touches a column
    // or the edge, up to `maxYd` (the start itself is not judged: the Vine stands 3 yd from the nearest column).
    inline float ClearRunYd(Vec2 from, float bearing, float maxYd, float halfWidth,
        float step = Tune::kClipStepYd)
    {
        float run = 0.f;
        for (float s = step; s <= maxYd + 1e-3f; s += step)
        {
            Vec2 const p = DungeonKit::Advance(from, bearing, s);
            if (!FloorClear(p, halfWidth + Tune::kClearPadYd))
                break;
            run = s;
        }
        return run;
    }

    constexpr float DegToRad(float deg)
    {
        return deg * DungeonKit::kPi / 180.f;
    }

    constexpr float RadToDeg(float rad)
    {
        return rad * 180.f / DungeonKit::kPi;
    }

    inline float NormalizeBearing(float b)
    {
        while (b < 0.f)
            b += DungeonKit::kTwoPi;
        while (b >= DungeonKit::kTwoPi)
            b -= DungeonKit::kTwoPi;
        return b;
    }

    // A tendril's lane: `from` (its Vine end) to `to` (its Node end).
    struct Lane
    {
        Vec2 from;
        Vec2 to;
        float bearing = 0.f;
        float length = 0.f;
    };

    // s7 #24 A: the lane from the Vine toward `aim` (a bearing, radians): the aim itself when its first kTendrilMinYd
    // are clear, else the nearest bearing (5 degree steps, alternating sides) that is; clipped at the first column or
    // wall, at most `maxYd` (the tier's kTendrilMaxYd). nullopt: no bearing has 15 clear yards (never in this cavern;
    // logged).
    inline std::optional<Lane> VineLane(float aim, float maxYd)
    {
        float const step = DegToRad(Tune::kBearingStepDeg);
        int const steps = static_cast<int>(std::lround(180.f / Tune::kBearingStepDeg));
        for (int k = 0; k <= steps; ++k)
            for (int side : { 1, -1 })
            {
                if (k == 0 && side < 0)
                    continue;
                float const b = NormalizeBearing(aim + float(side * k) * step);
                float const run = ClearRunYd(kVine, b, maxYd, Tune::kTendrilHalfYd);
                if (run + 1e-3f >= Tune::kTendrilMinYd)
                    return Lane{ kVine, DungeonKit::Advance(kVine, b, run), b, run };
            }
        return std::nullopt;
    }

    // A fork of a tendril whose bearing is `parentBearing`: a Vine lane kForkDeg to one side (the `firstSide` sign
    // first, then the other), each searched as VineLane searches (at most `maxYd`); never on a bearing within
    // kBearingStepDeg of one in `taken` (the live tendrils' bearings). nullopt: both sides clash or find no lane, and
    // the fork does not grow (CLEAR4: a fallback onto a taken bearing stacked 8 Nodes on one spot).
    inline std::optional<Lane> ForkLane(float parentBearing, int firstSide, std::vector<float> const& taken,
        float maxYd)
    {
        auto clash = [&taken](float b)
        {
            for (float t : taken)
            {
                float d = std::fabs(NormalizeBearing(b - t));
                d = std::min(d, DungeonKit::kTwoPi - d);
                if (d < DegToRad(Tune::kBearingStepDeg) - 1e-4f)
                    return true;
            }
            return false;
        };
        for (int side : { firstSide, -firstSide })
        {
            float const aim = NormalizeBearing(parentBearing + float(side) * DegToRad(Tune::kForkDeg));
            std::optional<Lane> lane = VineLane(aim, maxYd);
            if (lane && !clash(lane->bearing))
                return lane;
        }
        return std::nullopt;
    }

    // AZ9 a seed's tendril: its Node at the seed, its band toward the Vine, clipped at the first column or wall seen
    // from the seed, at most kSeedTendrilMaxYd and never past the Vine. `from` is the Vine end.
    inline Lane SeedLane(Vec2 seed)
    {
        float const toVine = DungeonKit::BearingTo(seed, kVine);
        float const maxYd = std::min(Tune::kSeedTendrilMaxYd, DungeonKit::Distance(seed, kVine));
        float const run = ClearRunYd(seed, toVine, maxYd, Tune::kTendrilHalfYd);
        Vec2 const end = DungeonKit::Advance(seed, toVine, run);
        return Lane{ end, seed, NormalizeBearing(toVine + DungeonKit::kPi), run };
    }

    // AZ6 a run lane: the tendril from its Vine end to its tip, then `overrun` yd past it (heroic and hard mode),
    // clipped at the first column or wall past the tip.
    inline Lane RunLane(Vec2 from, Vec2 to, float overrun)
    {
        Lane lane{ from, to, DungeonKit::BearingTo(from, to), DungeonKit::Distance(from, to) };
        if (overrun <= 0.f || lane.length < 0.01f)
            return lane;
        float const more = ClearRunYd(to, lane.bearing, overrun, Tune::kTendrilHalfYd);
        lane.to = DungeonKit::Advance(to, lane.bearing, more);
        lane.length += more;
        return lane;
    }

    // `p` is on a lane's band of `halfWidth` (widened by `pad`).
    inline bool OnLane(Lane const& lane, Vec2 p, float halfWidth = Tune::kTendrilHalfYd, float pad = 0.f)
    {
        return DungeonKit::SegmentDistance(lane.from, lane.to, p) <= halfWidth + pad;
    }

    // The closest approach of two segments (0 when they cross).
    inline float SegmentGap(Vec2 a, Vec2 b, Vec2 c, Vec2 d)
    {
        auto cross = [](Vec2 o, Vec2 p, Vec2 q) { return (p.x - o.x) * (q.y - o.y) - (p.y - o.y) * (q.x - o.x); };
        float const d1 = cross(c, d, a);
        float const d2 = cross(c, d, b);
        float const d3 = cross(a, b, c);
        float const d4 = cross(a, b, d);
        if (((d1 > 0.f && d2 < 0.f) || (d1 < 0.f && d2 > 0.f)) && ((d3 > 0.f && d4 < 0.f) || (d3 < 0.f && d4 > 0.f)))
            return 0.f;
        return std::min({ DungeonKit::SegmentDistance(c, d, a), DungeonKit::SegmentDistance(c, d, b),
            DungeonKit::SegmentDistance(a, b, c), DungeonKit::SegmentDistance(a, b, d) });
    }

    // A cut across a tendril (AlzzinFight::SeverTendrilsOnLine): the segment a-b widened by `halfWidth` touches the
    // tendril's band.
    inline bool CutCrosses(Lane const& tendril, Vec2 a, Vec2 b, float halfWidth)
    {
        return SegmentGap(tendril.from, tendril.to, a, b) <= halfWidth + Tune::kTendrilHalfYd;
    }

    // AZ9 a plant spot: on the floor (kPlantClearYd), at least kPlantMinFromVineYd from the Vine, its seed's tendril
    // at least kSeedTendrilMinYd long.
    inline bool PlantSpotOk(Vec2 p)
    {
        return FloorClear(p, Tune::kPlantClearYd) && DungeonKit::Distance(p, kVine) >= Tune::kPlantMinFromVineYd
            && SeedLane(p).length + 1e-3f >= Tune::kSeedTendrilMinYd;
    }

    // A random plant spot: `rand01()` gives uniform [0, 1) numbers; points in the cavern's box until one is OK
    // (kPlantTries), else nullopt (the caller plants where the imp stands).
    inline std::optional<Vec2> PickPlantSpot(std::function<float()> const& rand01)
    {
        float minX = 1e9f, maxX = -1e9f, minY = 1e9f, maxY = -1e9f;
        for (Vec2 const& v : kCavern)
        {
            minX = std::min(minX, v.x);
            maxX = std::max(maxX, v.x);
            minY = std::min(minY, v.y);
            maxY = std::max(maxY, v.y);
        }
        for (std::uint32_t i = 0; i < Tune::kPlantTries; ++i)
        {
            Vec2 const p{ minX + (maxX - minX) * rand01(), minY + (maxY - minY) * rand01() };
            if (PlantSpotOk(p))
                return p;
        }
        return std::nullopt;
    }

    // AlzzinFight::PickClearSpot's rule (pure): a disc of `clearYd` on the floor, off the columns, `minYd` to `maxYd`
    // from `center`, and clear of every lane's band by `tendrilPadYd`. Random tries first, then a grid scan for the
    // legal spot nearest `center`.
    inline bool ClearSpotOk(Vec2 p, Vec2 center, float minYd, float maxYd, float clearYd, float tendrilPadYd,
        std::vector<Lane> const& tendrils)
    {
        float const d = DungeonKit::Distance(p, center);
        if (d < minYd || d > maxYd || !FloorClear(p, clearYd))
            return false;
        for (Lane const& l : tendrils)
            if (DungeonKit::SegmentDistance(l.from, l.to, p) < Tune::kTendrilHalfYd + clearYd + tendrilPadYd)
                return false;
        return true;
    }

    inline std::optional<Vec2> PickClearSpot(Vec2 center, float minYd, float maxYd, float clearYd, float tendrilPadYd,
        std::vector<Lane> const& tendrils, std::function<float()> const& rand01)
    {
        for (std::uint32_t i = 0; i < Tune::kClearSpotTries; ++i)
        {
            float const r = minYd + (maxYd - minYd) * std::sqrt(rand01());
            Vec2 const p = DungeonKit::Advance(center, rand01() * DungeonKit::kTwoPi, r);
            if (ClearSpotOk(p, center, minYd, maxYd, clearYd, tendrilPadYd, tendrils))
                return p;
        }
        std::optional<Vec2> best;
        float bestD = 1e9f;
        for (float x = center.x - maxYd; x <= center.x + maxYd; x += Tune::kClearSpotGridYd)
            for (float y = center.y - maxYd; y <= center.y + maxYd; y += Tune::kClearSpotGridYd)
            {
                Vec2 const p{ x, y };
                if (!ClearSpotOk(p, center, minYd, maxYd, clearYd, tendrilPadYd, tendrils))
                    continue;
                float const d = DungeonKit::Distance(p, center);
                if (d < bestD)
                {
                    bestD = d;
                    best = p;
                }
            }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The clocks
    // ----------------------------------------------------------------------------------------------------------------

    // AZ1 the next shape (satyr, wolf, tree, satyr...). The Heir never changes.
    constexpr Form NextForm(Form f)
    {
        switch (f)
        {
            case Form::Satyr:
                return Form::Wolf;
            case Form::Wolf:
                return Form::Tree;
            case Form::Tree:
                return Form::Satyr;
            default:
                return Form::Heir;
        }
    }

    // RB-17: a beat never starves another (the next due is at least half a period from now).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    // AZ6 the lanes one wolf run takes (the ceiling, rule 48).
    constexpr std::uint32_t RunLanes(std::uint32_t tendrils)
    {
        return std::min(tendrils, Tune::kRunLaneCeiling);
    }

    // AZ6 when lane `i` (0-based) of a run resolves, from the run's start (its first mark).
    constexpr std::uint32_t RunLaneResolveMs(std::uint32_t i)
    {
        return (i + 1) * Tune::kRunLaneWarnMs;
    }

    // AZ6 how long his dash down a lane of `lengthYd` lasts at kRunSpeedYdPerSec (whole ms, at most one lane's mark):
    // the run ends only after the last dash, so his chase never cancels it (R-1-E MINOR-8).
    constexpr std::uint32_t RunDashMs(float lengthYd)
    {
        float const ms = (lengthYd > 0.f ? lengthYd : 0.f) * 1000.f / Tune::kRunSpeedYdPerSec;
        std::uint32_t const whole = std::uint32_t(ms) + (float(std::uint32_t(ms)) < ms ? 1u : 0u);
        return whole < Tune::kRunLaneWarnMs ? whole : Tune::kRunLaneWarnMs;
    }

    // AZ9 a wave's size against the imps alive (the ceiling, rule 48).
    constexpr std::uint32_t WaveCount(std::uint32_t want, std::uint32_t alive)
    {
        return alive >= Tune::kMinionCeiling ? 0 : std::min(want, Tune::kMinionCeiling - alive);
    }

    // AZ10 the Pulse's percent for `tendrils` (no cap: the count is the enrage).
    constexpr float PulsePct(Tier t, std::uint32_t tendrils)
    {
        return Tune::kPulsePct(t) * float(tendrils);
    }

    // R22 B: whether a tendril grown at `grownAtMs` may root a tree form begun at `formStartMs`.
    constexpr bool MayRoot(Tier tier, std::uint32_t grownAtMs, std::uint32_t formStartMs)
    {
        return !Tune::kRootOnlyOlder(tier) || grownAtMs < formStartMs;
    }

    // AZ8 a Node the Tree may root, with its tendril's distance from him (its band's nearest point).
    struct RootCandidate
    {
        std::uint32_t id = 0;
        float distYd = 0.f;
    };

    // R24 B: the tendrils that root, nearest first (ties: the lower id), at most kRootCap (0: all). The Node he walked
    // to goes in with a negative distance, so it always roots.
    inline std::vector<std::uint32_t> CapRooted(Tier tier, std::vector<RootCandidate> candidates)
    {
        std::sort(candidates.begin(), candidates.end(), [](RootCandidate const& a, RootCandidate const& b)
        {
            return a.distYd != b.distYd ? a.distYd < b.distYd : a.id < b.id;
        });
        std::uint32_t const cap = Tune::kRootCap(tier);
        if (cap && candidates.size() > cap)
            candidates.resize(cap);
        std::vector<std::uint32_t> out;
        for (RootCandidate const& c : candidates)
            out.push_back(c.id);
        return out;
    }

    // CLEAR4: a heroic Node the next Tree may root (R22 B: grown before the current form began) gets its own kill-order
    // entry above the other Nodes, so the bots cut it before the fresh near ones (BM breaks equal priorities by current
    // target and health, never by distance). While he is rooted only the rooted Nodes rank there.
    constexpr bool RankNodeAsRootable(Tier tier, std::uint32_t grownAtMs, std::uint32_t formStartMs, bool rootedNow)
    {
        return Tune::kRootOnlyOlder(tier) && !rootedNow && MayRoot(tier, grownAtMs, formStartMs);
    }

    // AZ8 the heal per tick: kRootHealPct of `maxHealth` per rooted tendril.
    constexpr std::uint32_t RootHealPerTick(std::uint32_t maxHealth, std::uint32_t rooted)
    {
        return static_cast<std::uint32_t>(double(maxHealth) * double(Tune::kRootHealPct) / 100.0 * double(rooted));
    }

    // AZ5 a drain tick: kEnervateDrainPct of `maxMana`.
    constexpr std::uint32_t EnervateDrain(Tier t, std::uint32_t maxMana)
    {
        return static_cast<std::uint32_t>(double(maxMana) * double(Tune::kEnervateDrainPct(t)) / 100.0);
    }

    // His health marks (D4's own Breach mark; the package's come through HealthThresholds).
    class ThresholdLatch
    {
    public:
        void Arm(std::vector<float> thresholds)
        {
            _left = std::move(thresholds);
            std::sort(_left.begin(), _left.end(), [](float a, float b) { return a > b; });
        }

        std::vector<float> Crossed(float healthPct)
        {
            std::vector<float> out;
            while (!_left.empty() && healthPct <= _left.front())
            {
                out.push_back(_left.front());
                _left.erase(_left.begin());
            }
            return out;
        }

        std::size_t Left() const { return _left.size(); }
        void Clear() { _left.clear(); }

    private:
        std::vector<float> _left;
    };
}

#endif

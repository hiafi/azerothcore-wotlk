/*
 * mod-dungeon-bosses, Dire Maul D9: Immol'thar (11496), "The Unchained" (hub rulings 51-59, 62), pure half (no engine
 * headers; tests/dire_maul_immolthar_test.cpp). Build spec docs/dungeons/dire-maul-2-west.md "Immol'thar" (IM1-IM11,
 * Build spec 1064-1129); handoff section 3.5 D9 / D9H digests, 3.6 (numbers), 3.7 (the hard mode), 3.8 (his basin,
 * NAVMESH West 5), section 7 #9 (the West gate), #22 A (the pylons at 14 yd) and section 10.
 *
 * What lives here: the types ImmoltharFight.h shows the hard mode package (Tier, Part, PylonStatus: stable, D9H builds
 * on them), his spell ids (inside DireMaulRework::kSpellsImmolthar; apps/dbc-tools source/npcs/dire_maul/immolthar.py
 * declares the same ids), his creatures (301680-301681), the pylon objects (301506-301508), his and the Summoners'
 * text groups, the drill tags of G1-W's row 9, every percent and timer (`namespace Tune`, rule 24), the five pylon
 * spots (14 yd, s7 #22 A), his basin (the floor polygon with its z band), the chain marks and the counts (IM1, IM8),
 * the per-count numbers of every part (IM3-IM7), the Eye spots, the Portal's throw, the Summoners' sectors, the beat
 * clock (RB-17) and the health latch.
 *
 * Frame: WoW's map axes (+x north, +y west); bearings in degrees from +x toward +y (NAVMESH's).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_IMMOLTHAR_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace DireMaulImmolthar
{
    using DireMaulRework::kSpellsImmolthar;
    using DireMaulRework::kWarningFloorMs;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // The types ImmoltharFight.h shows the hard mode package (D9H). Stable: D9H builds on them.
    // ----------------------------------------------------------------------------------------------------------------

    // The fight's tier (ImmoltharFight::FightTier): the hard mode is a heroic pull the instance armed (IsHardModePull).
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

    // The five parts of him (IM1), one per chain and per Binding Pylon: pylon i holds part i. Their chains break in
    // this order on normal and heroic (90, 75, 60, 45, 30%).
    enum class Part : std::uint8_t
    {
        Sight,      // the Eyes (IM3)
        Maw,        // Infected Bite (IM4)
        Gate,       // the Portals (IM5)
        Limbs,      // Trample (IM6)
        Rage,       // Frenzy (IM7); its chain is the last: he is loose
    };

    std::uint32_t constexpr kPartCount = 5;

    inline std::array<char const*, kPartCount> constexpr kPartNames{ { "sight", "maw", "gate", "limbs", "rage" } };

    constexpr char const* PartName(Part p)
    {
        return kPartNames[static_cast<std::size_t>(p)];
    }

    constexpr Part PartOfPylon(std::uint32_t pylon)
    {
        return static_cast<Part>(pylon % kPartCount);
    }

    constexpr std::uint32_t PylonOfPart(Part p)
    {
        return static_cast<std::uint32_t>(p);
    }

    // A Binding Pylon's state (ImmoltharFight::PylonState returns it as a uint32; the type is PylonStatus so that
    // member never hides it). Each state is its own object entry
    // (GO_BINDING_PYLON_FIRST + state), swapped in place: a state change gives the pylon a new guid.
    enum class PylonStatus : std::uint32_t
    {
        Lit         = 0,    // a chain runs from it to him (normal and heroic at the pull; HM while forged)
        Dark        = 1,    // no chain: spent on normal and heroic; usable on the hard mode (the dwell job's object)
        Shattered   = 2,    // HM: No One Left (D9H sets it)
        None        = 3,    // not placed
    };

    inline std::array<char const*, 4> constexpr kPylonStatusNames{ { "lit", "dark", "shattered", "none" } };

    constexpr char const* PylonStatusName(PylonStatus s)
    {
        return kPylonStatusNames[std::min<std::size_t>(static_cast<std::size_t>(s), 3)];
    }

    constexpr std::uint32_t PylonEntry(PylonStatus s)
    {
        return s == PylonStatus::None ? 0u : DireMaulRework::GO_BINDING_PYLON_FIRST + static_cast<std::uint32_t>(s);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217840-217856; immolthar.py). 217857-217899 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum ImmoltharSpells : std::uint32_t
    {
        SPELL_CHAIN_BEAM        = kSpellsImmolthar.first + 0,   // IM1 a pylon's trigger channels the chain on him
        SPELL_CHAIN_HEAT        = kSpellsImmolthar.first + 1,   // IM2 the chain glows for the 3 s strain (SV 94013)
        SPELL_STRAIN            = kSpellsImmolthar.first + 2,   // IM2 his 3 s bar (must land: InterruptFlags 0)
        SPELL_SNAP_HIT          = kSpellsImmolthar.first + 3,   // IM2 the lane's hit (resolve copy, Physical)
        SPELL_SNAP_LOOK         = kSpellsImmolthar.first + 4,   // IM2 the shatter at the pylon (SV 8097)
        SPELL_GAZE              = kSpellsImmolthar.first + 5,   // IM3 Withering Gaze: an Eye's channel on its player
        SPELL_GAZE_TICK         = kSpellsImmolthar.first + 6,   // IM3 the gaze's 1 s tick (Shadow, by script)
        SPELL_BITE              = kSpellsImmolthar.first + 7,   // IM4 Infected Bite (Disease, 10 s)
        SPELL_BITE_TICK         = kSpellsImmolthar.first + 8,   // IM4 the Bite's 2 s tick (Nature, by script)
        SPELL_PORTAL_HIT        = kSpellsImmolthar.first + 9,   // IM5 the 6 yd circle's hit (resolve copy, Shadow)
        SPELL_PORTAL_LOOK       = kSpellsImmolthar.first + 10,  // IM5 the throw's look on a caught player (SV 681)
        SPELL_TRAMPLE_CAST      = kSpellsImmolthar.first + 11,  // IM6 his 3 s bar (must land)
        SPELL_TRAMPLE_HIT       = kSpellsImmolthar.first + 12,  // IM6 a stomp's hit (resolve copy, Physical)
        SPELL_TRAMPLE_LOOK      = kSpellsImmolthar.first + 13,  // IM6 / IM2 the stomp ring (SV 8083)
        SPELL_FRENZY            = kSpellsImmolthar.first + 14,  // IM7 Frenzy (amounts by script, the count)
        SPELL_PULSE_HIT         = kSpellsImmolthar.first + 15,  // IM11 the no-reach pulse (resolve copy, Shadow)
        SPELL_PULSE_LOOK        = kSpellsImmolthar.first + 16,  // IM11 the pulse ring on him (SV 90753)
    };
    std::uint32_t constexpr kSpellsUsed = 17;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures and objects (handoff section 3.3: creatures 301680-301689 are D9 / D9H's; 301682-301689 spare)
    // ----------------------------------------------------------------------------------------------------------------
    enum ImmoltharCreatures : std::uint32_t
    {
        NPC_PYLON_TRIGGER   = 301680,   // IM1 the unit on each Binding Pylon that holds the chain beam (a kit helper)
        NPC_EYE             = 301681,   // IM3 the fight's Eye of Immol'thar (stock 14396 keeps its own script)
    };

    // The Binding Pylons: three entries, one per PylonStatus (DireMaulRework::GO_BINDING_PYLON_FIRST 301506).
    std::uint32_t constexpr GO_PYLON_LIT = DireMaulRework::GO_BINDING_PYLON_FIRST + 0;          // 301506
    std::uint32_t constexpr GO_PYLON_DARK = DireMaulRework::GO_BINDING_PYLON_FIRST + 1;         // 301507
    std::uint32_t constexpr GO_PYLON_SHATTERED = DireMaulRework::GO_BINDING_PYLON_FIRST + 2;    // 301508

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as the spec prints them; his group 0 and the Summoners' group 0 are stock)
    // ----------------------------------------------------------------------------------------------------------------
    enum ImmoltharTexts : std::uint8_t
    {
        EMOTE_FRENZY        = 0,    // stock: "%s goes into a frenzy!" (IM7)
        EMOTE_STRAIN_FIRST  = 1,    // 1-5: "%s strains against the Chain of Sight!" (Maw, Gate, Limbs, Rage)
        EMOTE_HM_SNAP       = 6,    // HM (D9H's): "%s tears the chain free." (the count goes by TextEmote)
    };

    constexpr std::uint8_t StrainEmote(Part p)
    {
        return static_cast<std::uint8_t>(EMOTE_STRAIN_FIRST + static_cast<std::uint8_t>(p));
    }

    // The Highborne Summoners' lines (11466; stock group 0 kept).
    enum SummonerTexts : std::uint8_t
    {
        YELL_SUMMONER_LOOSE     = 0,    // stock: "The demon is loose! Quickly we must restrain him!" (last chain)
        YELL_SUMMONER_PULL      = 1,    // "The Prince is dead! Hold the bindings! Hold them!" (N and H)
        YELL_SUMMONER_HM_PULL   = 2,    // "The pylons are burned out! Nothing holds him! ..." (HM, D9 says it)
        YELL_SUMMONER_SPENT     = 3,    // "We are spent. Run, strangers." (HM IM10, D9H's)
    };

    // The drill tags of G1-W's `dire-maul-west-shapes` row 9 (STAGE-G1-W-REPORT: 544-549 are D9 / D9H's).
    std::uint32_t constexpr kTagForge = 544;        // HM IM9 the one-seat 5 s forge at the named pylon (D9H's)
    std::uint32_t constexpr kTagPortal = 545;       // IM5 the 6 yd Portal under a player
    std::uint32_t constexpr kTagTrample = 546;      // IM6 a stomp on him (10 yd, 3 yd wider each)
    std::uint32_t constexpr kTagChainSnap = 547;    // IM2 the 6 yd lane from him to the pylon
    std::uint32_t constexpr kTagPulse = 548;        // IM11 the no-reach pulse (live only: a registry hit)
    // 549: free (D9H)

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Section 3.6 (the spec's health; the template carries normal, WP-H heroic; the script sets the tier's). The
        // hard mode is human-armed and exempt from the bot-throughput rule (R7, was 650,000, then R1 B's 360,000;
        // with kHardModeGrowthMs and kHmChainHoldMs): the spec's group (net about 3,640) kills 630,000 in about
        // 173 s and the supply ends (No One Left) at about 150 s: about 23 s of finale. Above heroic's 340,000.
        inline constexpr NHM<std::uint32_t> kBossHealth{ 240000, 340000, 630000 };
        inline constexpr NHM<std::uint32_t> kEyeHealth{ 5000, 5000, 6000 };

        // IM1 The Five Chains (normal and heroic): a chain breaks each time his health passes a mark.
        inline std::array<float, kPartCount> constexpr kChainMarks{ { 90.f, 75.f, 60.f, 45.f, 30.f } };

        // IM2 Chain Snap
        std::uint32_t constexpr kStrainMs = 3000;               // he strains, the chain glows, then it snaps
        float constexpr kSnapWidthYd = 6.f;
        float constexpr kSnapMinLengthYd = 6.f;                 // a held boss beside his pylon (HM) still has a lane
        inline constexpr NHM<float> kSnapPct{ 60.f, 70.f, 70.f };   // ruling 62: heroic 70, matching the hard mode
        std::uint32_t constexpr kSnapDelayMs = 4000;            // "a Snap delays both (Portal, Trample) by 4 s"

        // IM3 Eye of Immol'thar and Withering Gaze
        std::uint32_t constexpr kEyeEveryMs = 20000;
        float constexpr kEyeDistanceYd = 15.f;
        float constexpr kEyeClusterYd = 5.f;                    // H and HM: one cast's Eyes within 5 yd of each other
        inline constexpr NHM<float> kGazePct{ 4.f, 6.f, 6.f };          // per second at the start
        inline constexpr NHM<float> kGazeStepPct{ 4.f, 6.f, 6.f };      // added every kGazeStepMs
        std::uint32_t constexpr kGazeStepMs = 3000;
        std::uint32_t constexpr kGazeTickMs = 1000;
        std::int32_t constexpr kGazeSlowPct = 40;               // movement (the spell's own value)
        std::int32_t constexpr kGazeCastSlowPct = 50;           // cast speed (the spell's own value)

        // IM4 Infected Bite (on the tank; it ends before the next)
        std::uint32_t constexpr kBiteEveryMs = 20000;
        std::uint32_t constexpr kBiteMs = 10000;
        std::uint32_t constexpr kBiteTickMs = 2000;
        inline constexpr NHM<float> kBiteTakenPct{ 30.f, 40.f, 40.f };  // more physical damage taken
        inline constexpr NHM<float> kBiteTickPct{ 9.f, 12.f, 12.f };    // per 2 s
        float constexpr kBiteTakenPerCountPct = 10.f;           // H and HM, each count past the first
        float constexpr kBiteTickPerCountPct = 3.f;

        // IM5 Portal of Immol'thar
        std::uint32_t constexpr kPortalEveryMs = 20000;
        std::uint32_t constexpr kPortalWarnMs = 2000;
        float constexpr kPortalRadiusYd = 6.f;
        inline constexpr NHM<float> kPortalPct{ 50.f, 70.f, 80.f };
        float constexpr kThrowHeightYd = 9.f;                   // "thrown 9 yd into the air above him"
        float constexpr kLandFromBossYd = 4.f;                  // "lands at his feet": this far from his center
        float constexpr kGravity = 19.2911f;                    // the client's (Movement::gravity)

        // IM6 Trample (4 s after each Portal, once the Limbs chain is broken)
        std::uint32_t constexpr kTrampleAfterPortalMs = 4000;   // from the Portal's start (its marker)
        std::uint32_t constexpr kTrampleCastMs = 3000;
        float constexpr kTrampleRadiusYd = 10.f;
        float constexpr kTrampleStepYd = 3.f;                   // each later stomp 3 yd wider
        std::uint32_t constexpr kTrampleGapMs = 2000;           // stomps 2 s apart
        inline constexpr NHM<float> kTramplePct{ 60.f, 80.f, 90.f };

        // IM7 Frenzy
        inline constexpr NHM<float> kFrenzyDamagePct{ 25.f, 30.f, 30.f };
        inline constexpr NHM<float> kFrenzyHastePct{ 40.f, 50.f, 50.f };
        float constexpr kFrenzyPerCountPct = 10.f;              // H and HM, damage and attack speed per count past one
        float constexpr kFrenzyScalePct = 15.f;                 // "larger": the stock Frenzy 8269's +15%

        // IM8 the counts (heroic: +1 per later chain, then every 20 s once loose; HM: every 17 s from the pull, the
        // package may set 10 s after No One Left through SetGrowthPeriod). R7: the HM was every 15 s, R1 B's 18 s.
        std::uint32_t constexpr kHeroicLooseGrowthMs = 20000;
        std::uint32_t constexpr kHardModeGrowthMs = 17000;
        std::uint32_t constexpr kHeroicEnrageMarkMs = 40000;    // "40 s after the last chain": logged, the counts do it

        // IM9 (HM) a forged chain (D9 runs the hold and the snap; D9H forges)
        std::uint32_t constexpr kHmChainHoldMs = 20000;        // R7 (was 30 s, R1 B's 60 s): supply ends ~150 s
        std::uint32_t constexpr kHmPartReturnCount = 1;

        // IM11 no one in reach (N and H, while any chain holds)
        std::uint32_t constexpr kPulseEveryMs = 2000;
        float constexpr kPulsePct = 30.f;

        // Rule 48 technical ceilings (logged when reached; never a design cap)
        std::uint32_t constexpr kCountCeiling = 40;             // any part's count
        std::uint32_t constexpr kEyesPerCastCeiling = 12;
        std::uint32_t constexpr kLiveEyesCeiling = 30;
        std::uint32_t constexpr kStompCeiling = 10;             // 10 stomps: the last 37 yd
        std::uint32_t constexpr kPortalsPerCastCeiling = 10;

        // The hard mode pull: every part is loose at once; its first beats wait this long (one beat at a time: the
        // Bite first, then the Eyes, then the Portal; the Trample rides the Portal), then each part keeps its 20 s.
        std::uint32_t constexpr kHmFirstBiteMs = 3000;
        std::uint32_t constexpr kHmFirstEyeMs = 5000;
        std::uint32_t constexpr kHmFirstPortalMs = 8000;
        std::uint32_t constexpr kBeamRecastMs = 1000;           // the chain beams are kept up every second
        std::uint32_t constexpr kLooseLeashGraceMs = 2000;      // past kLooseLeashYd this long: he evades

        std::uint32_t constexpr kRetryMs = 1000;                // rule 15: a refused bar tries again in 1 s
        std::uint32_t constexpr kReassertMs = 1000;             // rule 25: Frenzy and Bite amounts

        static_assert(kStrainMs >= kWarningFloorMs, "IM2 warning under the 1.5 s floor");
        static_assert(kPortalWarnMs >= kWarningFloorMs, "IM5 warning under the 1.5 s floor");
        static_assert(kTrampleCastMs >= kWarningFloorMs, "IM6 warning under the 1.5 s floor");
        static_assert(kTrampleAfterPortalMs > kPortalWarnMs, "the Trample starts after the Portal opened");
        static_assert(kTrampleAfterPortalMs + kTrampleCastMs < kPortalEveryMs, "Portal and Trample never overlap");
        static_assert(kBiteMs < kBiteEveryMs, "the Bite ends before the next");
        static_assert(kHmChainHoldMs > kStrainMs, "a forged chain holds before it strains");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // His basin (NAVMESH West 5; handoff section 3.8)
    // ----------------------------------------------------------------------------------------------------------------

    struct Spot
    {
        float x;
        float y;
        float z;
    };

    Spot constexpr kSpawn{ -38.08f, 812.44f, -29.45f };         // creature 248037; the chains hold him here
    float constexpr kFloorZ = -29.5f;                           // the DB / vmap floor (rule 51; vmap -29.54)
    float constexpr kBasinZMin = -33.f;                         // NAVMESH: the basin z band
    float constexpr kBasinZMax = -26.f;                         // the Summoners' ring (z -24 .. -23) is above it

    // The cross-shaped basin (NAVMESH west_immol width profile: x -106.2..42.2 by y 746.8..874.2, the south arm x
    // below -100 and the north part above x 0 span y 768-853), inset 3 yd [navmesh estimate]. The curb up to the ring
    // is its edge: no drop, no holes, no pillars.
    inline std::array<Vec2, 12> constexpr kBasin{ {
        { -103.f, 771.f }, { -97.f, 765.f }, { -97.f, 750.f }, { -3.f, 750.f }, { -3.f, 771.f }, { 22.f, 771.f },
        { 22.f, 850.f }, { -3.f, 850.f }, { -3.f, 871.f }, { -97.f, 871.f }, { -97.f, 856.f }, { -103.f, 850.f },
    } };

    // "Keep him within 60 yd of the center" (NAVMESH: 12 yd from every edge reaches 65.4 yd).
    float constexpr kLooseLeashYd = 60.f;

    inline Vec2 PlaneOf(Spot s)
    {
        return { s.x, s.y };
    }

    inline Vec2 Center()
    {
        return PlaneOf(kSpawn);
    }

    inline bool InBasin(Vec2 p)
    {
        return DungeonKit::PointInPolygon(kBasin, p);
    }

    inline bool InBasinBand(Vec2 p, float z)
    {
        return z >= kBasinZMin && z <= kBasinZMax && InBasin(p);
    }

    inline Arena ImmoltharArena()
    {
        return Arena(ArenaRegion::Polygon(std::vector<Vec2>(kBasin.begin(), kBasin.end()), kBasinZMin, kBasinZMax));
    }

    inline float DistanceToBasinEdge(Vec2 p)
    {
        float best = 1e9f;
        for (std::size_t i = 0, j = kBasin.size() - 1; i < kBasin.size(); j = i++)
            best = std::min(best, DungeonKit::SegmentDistance(kBasin[j], kBasin[i], p));
        return best;
    }

    // On floor with `clearance` to every edge.
    inline bool OnFloor(Vec2 p, float clearance = 0.f)
    {
        return InBasin(p) && DistanceToBasinEdge(p) >= clearance;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Binding Pylons (s7 #22 A: 14 yd from him, 72 degrees apart; start bearing 13 keeps 5.4 yd from every
    // Dreadsteed ritual object, NAVMESH misfit 3 recomputed at 14 yd)
    // ----------------------------------------------------------------------------------------------------------------

    float constexpr kPylonRadiusYd = 14.f;
    float constexpr kPylonStartBearingDeg = 13.f;
    float constexpr kPylonStepDeg = 72.f;

    // The Dreadsteed ritual objects in the basin (stock gameobject rows, 2026-12-07): no pylon on them.
    inline std::array<Vec2, 13> constexpr kRitualObjects{ {
        { -31.55f, 794.88f }, { -24.15f, 801.25f }, { -19.49f, 813.07f }, { -25.02f, 825.11f }, { -35.83f, 831.66f },
        { -48.67f, 828.94f }, { -56.27f, 816.97f }, { -54.74f, 803.25f }, { -42.17f, 794.24f }, { -35.71f, 796.49f },
        { -59.73f, 808.98f }, { -17.62f, 816.56f }, { -42.53f, 835.05f },
    } };

    inline float PylonBearingRad(std::uint32_t index)
    {
        return (kPylonStartBearingDeg + kPylonStepDeg * float(index % kPartCount)) * DungeonKit::kPi / 180.f;
    }

    inline Vec2 PylonSpot(std::uint32_t index)
    {
        float const b = PylonBearingRad(index);
        Vec2 const c = Center();
        return { c.x + kPylonRadiusYd * std::cos(b), c.y + kPylonRadiusYd * std::sin(b) };
    }

    // The nearest ritual object to any pylon spot (the host test pins at least 5 yd).
    inline float PylonRitualClearance()
    {
        float best = 1e9f;
        for (std::uint32_t i = 0; i < kPartCount; ++i)
            for (Vec2 const& o : kRitualObjects)
                best = std::min(best, DungeonKit::Distance(PylonSpot(i), o));
        return best;
    }

    // IM2 the snap lane: from him to the pylon (at least kSnapMinLengthYd long, pointing from him to the pylon).
    struct Lane
    {
        Vec2 from;
        Vec2 to;
    };

    inline Lane SnapLane(Vec2 boss, std::uint32_t pylon)
    {
        Vec2 const to = PylonSpot(pylon);
        float const d = DungeonKit::Distance(boss, to);
        if (d >= Tune::kSnapMinLengthYd)
            return { boss, to };
        float const b = d > 0.01f ? DungeonKit::BearingTo(boss, to) : PylonBearingRad(pylon);
        return { boss, DungeonKit::Advance(boss, b, Tune::kSnapMinLengthYd) };
    }

    inline bool OnLane(Lane const& lane, Vec2 p, float halfWidth)
    {
        return DungeonKit::SegmentDistance(lane.from, lane.to, p) <= halfWidth;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM1 and IM8 the chains and the counts
    // ----------------------------------------------------------------------------------------------------------------

    using Counts = std::array<std::uint32_t, kPartCount>;

    // Normal: a freed part enters at 1 and stays at 1. Heroic: each later chain adds 1 to every part already loose,
    // then the new part enters at 1 (H-A, the table in the spec's Heroic section). Returns the counts after `broken`
    // chains (0 to 5) broke in order.
    constexpr Counts CountsAfterChains(Tier tier, std::uint32_t broken)
    {
        Counts c{};
        for (std::uint32_t i = 0; i < kPartCount && i < broken; ++i)
            c[i] = tier == Tier::Normal ? 1u : broken - i;
        return c;
    }

    // One growth step: every loose part (count above 0) rises by 1, held at the ceiling. Returns how many rose.
    constexpr std::uint32_t Grow(Counts& c)
    {
        std::uint32_t rose = 0;
        for (std::uint32_t& n : c)
            if (n && n < Tune::kCountCeiling)
            {
                ++n;
                ++rose;
            }
        return rose;
    }

    // The heroic step at chain `index` (0-based, in order): every loose part +1, then the new part enters at 1.
    constexpr void HeroicChainStep(Counts& c, std::uint32_t index)
    {
        Grow(c);
        if (index < kPartCount)
            c[index] = std::max<std::uint32_t>(c[index], 1u);
    }

    // The HM pull: all five parts loose at a count of 1, Frenzy included.
    constexpr Counts HardModePullCounts()
    {
        return Counts{ 1, 1, 1, 1, 1 };
    }

    // The chain index whose mark `healthPct` passed, among the chains not yet broken (`broken` of them, in order).
    constexpr std::optional<std::uint32_t> NextChainCrossed(float healthPct, std::uint32_t broken)
    {
        if (broken >= kPartCount)
            return std::nullopt;
        if (healthPct <= Tune::kChainMarks[broken])
            return broken;
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // IM3-IM7 the parts' numbers by count (a count of 0 means the part is off)
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t CountPast(std::uint32_t count)
    {
        return count > 1 ? count - 1 : 0;
    }

    constexpr bool ScalesWithCount(Tier t)
    {
        return t != Tier::Normal;
    }

    // IM3 the gaze's percent per second after `elapsedMs` on its player.
    constexpr float GazePct(Tier t, std::uint64_t elapsedMs)
    {
        return Tune::kGazePct(t) + Tune::kGazeStepPct(t) * float(elapsedMs / Tune::kGazeStepMs);
    }

    // IM3 Eyes per cast (normal: 1).
    constexpr std::uint32_t EyesPerCast(Tier t, std::uint32_t count)
    {
        if (!count)
            return 0;
        return t == Tier::Normal ? 1u : std::min(count, Tune::kEyesPerCastCeiling);
    }

    // IM4 the Bite's numbers.
    constexpr float BiteTakenPct(Tier t, std::uint32_t count)
    {
        return Tune::kBiteTakenPct(t)
            + (ScalesWithCount(t) ? Tune::kBiteTakenPerCountPct * float(CountPast(count)) : 0.f);
    }

    constexpr float BiteTickPct(Tier t, std::uint32_t count)
    {
        return Tune::kBiteTickPct(t)
            + (ScalesWithCount(t) ? Tune::kBiteTickPerCountPct * float(CountPast(count)) : 0.f);
    }

    // IM5 Portals per cast: the count (normal 1), each under a different player, so at most the players.
    constexpr std::uint32_t PortalsPerCast(Tier t, std::uint32_t count, std::uint32_t players)
    {
        if (!count)
            return 0;
        std::uint32_t const want = t == Tier::Normal ? 1u : std::min(count, Tune::kPortalsPerCastCeiling);
        return std::min(want, players);
    }

    // IM6 stomps per Trample (normal 1) and stomp `i`'s radius (0-based: 10, 13, 16 ...).
    constexpr std::uint32_t StompsPerTrample(Tier t, std::uint32_t count)
    {
        if (!count)
            return 0;
        return t == Tier::Normal ? 1u : std::min(count, Tune::kStompCeiling);
    }

    constexpr float StompRadius(std::uint32_t i)
    {
        return Tune::kTrampleRadiusYd + Tune::kTrampleStepYd * float(i);
    }

    // When stomp `i` lands, from the bar's start.
    constexpr std::uint32_t StompLandMs(std::uint32_t i)
    {
        return Tune::kTrampleCastMs + Tune::kTrampleGapMs * i;
    }

    // IM7 Frenzy's numbers (0 when the part is off).
    constexpr float FrenzyDamagePct(Tier t, std::uint32_t count)
    {
        if (!count)
            return 0.f;
        return Tune::kFrenzyDamagePct(t) + (ScalesWithCount(t) ? Tune::kFrenzyPerCountPct * float(CountPast(count))
            : 0.f);
    }

    constexpr float FrenzyHastePct(Tier t, std::uint32_t count)
    {
        if (!count)
            return 0.f;
        return Tune::kFrenzyHastePct(t) + (ScalesWithCount(t) ? Tune::kFrenzyPerCountPct * float(CountPast(count))
            : 0.f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Spots
    // ----------------------------------------------------------------------------------------------------------------

    // IM3 one cast's Eyes: the first 15 yd from him at `bearing` (radians); on H and HM the rest within 5 yd of it
    // (around it at 2.5 yd, evenly). Every spot is kept on the floor (3 yd from the edge): a spot off it is pulled back
    // toward him. `count` 0 gives none.
    inline std::vector<Vec2> EyeSpots(Vec2 boss, float bearing, std::uint32_t count)
    {
        std::vector<Vec2> out;
        if (!count)
            return out;
        auto keepOn = [boss](Vec2 p)
        {
            for (int step = 0; step < 12 && !OnFloor(p, 3.f); ++step)
                p = { boss.x + (p.x - boss.x) * 0.85f, boss.y + (p.y - boss.y) * 0.85f };
            return p;
        };
        Vec2 const first = keepOn(DungeonKit::Advance(boss, bearing, Tune::kEyeDistanceYd));
        out.push_back(first);
        float const ring = Tune::kEyeClusterYd / 2.f;
        for (std::uint32_t i = 1; i < count; ++i)
        {
            float const a = bearing + DungeonKit::kTwoPi * float(i - 1) / float(count - 1);
            out.push_back(keepOn(DungeonKit::Advance(first, a, ring)));
        }
        return out;
    }

    // IM5 the landing spot "at his feet": kLandFromBossYd from his center toward where the player stood.
    inline Vec2 PortalLanding(Vec2 boss, Vec2 from)
    {
        float const b = DungeonKit::Distance(boss, from) > 0.01f ? DungeonKit::BearingTo(boss, from) : 0.f;
        Vec2 const p = DungeonKit::Advance(boss, b, Tune::kLandFromBossYd);
        return OnFloor(p) ? p : boss;
    }

    // IM5 the throw: the vertical speed that peaks `kThrowHeightYd` up, the flight time, and the horizontal speed that
    // covers `distance` in that time (JumpTo's speedXY, minSpeedZ).
    struct Throw
    {
        float speedZ = 0.f;
        float speedXY = 0.f;
        float flightS = 0.f;
    };

    inline Throw ThrowFor(float distance)
    {
        Throw t;
        t.speedZ = std::sqrt(2.f * Tune::kGravity * Tune::kThrowHeightYd);
        t.flightS = 2.f * t.speedZ / Tune::kGravity;
        t.speedXY = std::max(1.f, distance / t.flightS);
        return t;
    }

    // The Summoners' sectors: each Summoner on the ring stands behind the pylon whose bearing is nearest his (N and H:
    // the ones behind a chain die when it breaks).
    inline std::uint32_t SectorOf(Vec2 summoner)
    {
        float const b = DungeonKit::BearingTo(Center(), summoner);
        std::uint32_t best = 0;
        float bestDiff = 1e9f;
        for (std::uint32_t i = 0; i < kPartCount; ++i)
        {
            float d = std::fabs(b - PylonBearingRad(i));
            d = std::min(d, DungeonKit::kTwoPi - d);
            if (d < bestDiff)
            {
                bestDiff = d;
                best = i;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Clocks
    // ----------------------------------------------------------------------------------------------------------------

    // RB-17: a beat never starves another (the next due is at least half a period from now).
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    // "A Snap delays both by 4 s": a Portal or Trample due inside the strain or the 4 s after it moves 4 s later.
    constexpr std::uint64_t DelayedBySnap(std::uint64_t due, std::uint64_t strainStart)
    {
        std::uint64_t const window = strainStart + Tune::kStrainMs + Tune::kSnapDelayMs;
        return due && due >= strainStart && due < window ? due + Tune::kSnapDelayMs : due;
    }

    // The package's health marks (ImmoltharHardMode::HealthThresholds), highest first, once each.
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

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 numbers (the spec's group DPS and the bots' measured throughput, about half)
    // ----------------------------------------------------------------------------------------------------------------

    // Seconds to burn `health` at `dps` with `uptime` (0..1).
    constexpr float SecondsToBurn(std::uint32_t health, float dps, float uptime)
    {
        return dps > 0.f && uptime > 0.f ? float(health) / (dps * uptime) : 0.f;
    }

    // An Eye left alive: seconds until its gaze has dealt `pctOfHealth` (100: a full player, no healing).
    inline float GazeSecondsTo(Tier t, float pctOfHealth)
    {
        float dealt = 0.f;
        for (std::uint32_t s = 1; s <= 120; ++s)
        {
            dealt += GazePct(t, std::uint64_t(s - 1) * 1000u);
            if (dealt >= pctOfHealth)
                return float(s);
        }
        return 120.f;
    }
}

#endif

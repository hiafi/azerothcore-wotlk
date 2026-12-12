/*
 * mod-dungeon-bosses, Blackfathom Deeps D7: Old Serra'kis (4830), "the hunter in the dark": pure half (no engine
 * headers; tests/blackfathom_deeps_old_serrakis_test.cpp). Build spec docs/dungeons/blackfathom-deeps-rework.md "Old
 * Serra'kis" (S:1082-1205, Build spec 1171-1205; rulings 1, 43 to 45), handoff section 3.5 D7 digest, 3.6, 3.8, 3.9
 * row 9, section 7 #12, #15, #18, #21, #28 and section 10 (rules 100, 102, 108, 111). The engine half is
 * boss_old_serrakis_rework.cpp.
 *
 *   Spells    221360-221372 of kSpellsSerrakis (221360-221419), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/old_serrakis.py at the same offsets
 *             (lib/test_blackfathom_deeps_old_serrakis.py pins both sides); 221373-221419 spare
 *   Creatures 301947 Frenzied Threshfin (heroic), 301948 the current (a helper beside the dive's foot); 301949 spare
 *   Tags      1010 Thresher's Rush and 1011 Thrash: G1's row 9 numbers (BM MechanicDrill.h kBfdRushWidthYd,
 *             kBfdThrashSpareDeg), the same mechanics; 1012 the wake is the live fight's own (no drill line)
 *   Tune      every percent and cadence (rule 24)
 *
 * User rulings 2026-12-11 (all A): every hitbox is a column from the pool floor to the surface (rising never dodges,
 * the dodge is sideways); he stays within kFloorBandYd of the floor while he moves (a tank swimming high never pulls
 * him out of the floor bots' melee); the bots stay floor dwellers (BM-B2 as built).
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_OLD_SERRAKIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_OLD_SERRAKIS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace OldSerrakis
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsSerrakis;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 1010, 1029 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_SERRAKIS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_SERRAKIS;
    inline constexpr char kKey[] = "serrakis";     // the log key and `.dbtest bfd serrakis`

    template <typename T>
    using NH = DungeonKit::NH<T>;
    using BlackfathomDeepsRework::Point3;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids
    // ----------------------------------------------------------------------------------------------------------------
    enum OldSerrakisSpells : std::uint32_t
    {
        SPELL_BREATH                = kSpellSlice.first + 0,    // the pool's breath aura (water breathing, kept up)
        SPELL_MURK                  = kSpellSlice.first + 1,    // Into the Murk: his 4 s aura (V SE_MURK)
        SPELL_RUSH_BAR              = kSpellSlice.first + 2,    // Thresher's Rush: the 3 s bar (must land)
        SPELL_RUSH_HIT              = kSpellSlice.first + 3,    // the lane's hit: resolve copy (Physical)
        SPELL_RUSH_LOOK             = kSpellSlice.first + 4,    // the run's look (V SE_CHARGE, SV 867)
        SPELL_WAKE_HIT              = kSpellSlice.first + 5,    // the wake on everyone: resolve copy (Physical)
        SPELL_THRASH_HIT            = kSpellSlice.first + 6,    // Thrash's ticks: resolve copy (Physical)
        SPELL_THRASH_BAR            = kSpellSlice.first + 7,    // Thrash: the 2 s bar (must land)
        SPELL_THRASH                = kSpellSlice.first + 8,    // Thrash: his 6 s aura (the tell while it lasts)
        SPELL_RENDING_BITE          = kSpellSlice.first + 9,    // heroic: the bite on the tank (no damage of its own)
        SPELL_BLEEDING              = kSpellSlice.first + 10,   // heroic: 15 s, a percent a second (refflat periodic)
        SPELL_RUSH_MARK             = kSpellSlice.first + 11,   // the aimed player's 3 s clock
        SPELL_CURRENT_LOOK          = kSpellSlice.first + 12,   // the current's splash (V BA_SPAT, SV 94112)
    };
    inline constexpr std::uint32_t kSpellsUsed = 13;
    static_assert(SPELL_CURRENT_LOOK <= kSpellSlice.last, "the spells stay in the slice");

    enum OldSerrakisCreatures : std::uint32_t
    {
        NPC_FRENZIED_THRESHFIN      = 301947,   // npc_bfd_frenzied_threshfin_rework (heroic)
        NPC_SERRAKIS_CURRENT        = 301948,   // npc_bfd_serrakis_current_rework (at his death, 60 s)
    };
    static_assert(BlackfathomDeepsRework::kCreaturesSerrakis.Contains(NPC_FRENZIED_THRESHFIN)
        && BlackfathomDeepsRework::kCreaturesSerrakis.Contains(NPC_SERRAKIS_CURRENT),
        "the creatures stay in the slice");

    enum OldSerrakisTags : std::uint32_t
    {
        TAG_RUSH                    = kTagBlock.first + 0,      // 1010: a rush lane (live and drill)
        TAG_THRASH                  = kTagBlock.first + 1,      // 1011: Thrash (live and drill)
        TAG_WAKE                    = kTagBlock.first + 2,      // 1012: the wake on everyone (live only)
    };
    static_assert(TAG_WAKE <= kTagBlock.last, "the tags stay in the block");

    // creature_text groups (the spec's Text table; rule 33).
    enum OldSerrakisTexts : std::uint8_t
    {
        TEXT_MURK                   = 0,        // boss emote (type 41) as he slips away
        TEXT_BLOOD                  = 1,        // heroic boss emote, at most once every 30 s
    };

    // The BarLatch tags (DungeonKit::BarSpec::tag).
    enum OldSerrakisBars : std::uint32_t
    {
        BAR_RUSH                    = 1,
        BAR_THRASH                  = 2,
    };

    // The fight's phases.
    enum class Phase : std::uint8_t
    {
        Tank,           // on the tank: melee, the floor chase (heroic: Rending Bite)
        Murk,           // Into the Murk: he circles the group, attackable, no melee
        Rush,           // a rush's 3 s bar and lane, then the run; the next one from where it ended
        Return,         // back to the tank (at most kReturnMs)
        ThrashBar,      // Thrash's 2 s bar
        Thrash          // the 6 s circle on him (he melees and chases the tank meanwhile)
    };

    inline constexpr float kPi = 3.14159265f;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24: every percent and cadence; the spec's Build spec table)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // The cycle: the murk first at 15 s, then every 30 s from the last one's start, never sooner than
        // kMinTankMs after the last Thrash ends (heroic's growing rushes push it back).
        inline constexpr std::uint32_t kFirstMurkMs = 15000;
        inline constexpr std::uint32_t kMurkEveryMs = 30000;
        inline constexpr std::uint32_t kMinTankMs = 5000;

        // Into the Murk: he breaks off and circles the group at about 30 yd for 4 s (the arena clips the radius).
        inline constexpr std::uint32_t kMurkMs = 4000;
        inline constexpr float kMurkRadiusYd = 30.f;
        inline constexpr float kMurkMinRadiusYd = 12.f;     // a leg clipped under this is skipped
        inline constexpr float kMurkStepDeg = 40.f;         // the arc between two legs
        inline constexpr std::uint32_t kMurkLegs = 6;       // more than 4 s of swimming: the clock ends it
        inline constexpr float kArenaMarginYd = 4.f;        // every point he goes to keeps this inside the arena

        // Thresher's Rush: a 3 s bar and lane, 40 by 6 yd, a column from the floor to the surface (ruling 1 A).
        // Normal 2 a murk; heroic 3, 4, 5 and on (+1 a murk, no design cap).
        inline constexpr std::uint32_t kRushWarnMs = 3000;
        inline constexpr float kRushLengthYd = 40.f;
        inline constexpr float kRushWidthYd = 6.f;          // BM kBfdRushWidthYd
        inline constexpr float kRushMinOverrunYd = 5.f;     // he always runs this far past the aimed player
        inline constexpr float kRushSpeed = 24.f;           // MoveCharge yd/s
        inline constexpr std::uint32_t kRushSlackMs = 1000; // past the run's time: finish by a teleport
        inline constexpr float kRunHeightYd = 3.f;          // the run ends this far over the floor
        inline constexpr NH<std::uint32_t> kRushes{ 2, 3 };
        inline constexpr std::uint32_t kHeroicRushStep = 1;
        inline constexpr std::uint32_t kRushCeiling = 10;   // rule 48: the heroic technical ceiling a murk
        inline constexpr NH<float> kRushPct{ 40.f, 70.f };
        inline constexpr NH<float> kWakePct{ 5.f, 8.f };
        inline constexpr float kKnockXY = 8.f;              // the short knock aside
        inline constexpr float kKnockZ = 2.f;
        inline constexpr std::uint32_t kLaneSamples = 5;    // floor samples along a lane (the column's bottom)

        // Thrash: back to the tank (at most 3 s), a 2 s bar, then 6 s of an 8 yd circle sparing his front 60 degrees,
        // 10% (heroic 25%) a second.
        inline constexpr std::uint32_t kReturnMs = 3000;
        inline constexpr std::uint32_t kThrashWarnMs = 2000;
        inline constexpr std::uint32_t kThrashMs = 6000;
        inline constexpr std::uint32_t kThrashTickMs = 1000;
        inline constexpr float kThrashRadiusYd = 8.f;
        inline constexpr float kThrashSpareDeg = 60.f;      // BM kBfdThrashSpareDeg
        inline constexpr NH<float> kThrashPct{ 10.f, 25.f };

        // Heroic Blood in the Water: Rending Bite every 20 s (deferred while he is off the tank), Bleeding 15 s at 4%
        // a second; each bleed draws two Frenzied Threshfins (5,000 health) 20 to 25 yd from the bleeder.
        inline constexpr std::uint32_t kBiteEveryMs = 20000;
        inline constexpr std::uint32_t kFirstBiteMs = 5000;
        inline constexpr std::uint32_t kBleedMs = 15000;
        inline constexpr std::uint32_t kBleedHundredths = 400;      // 4% a tick (the refflat periodic's base points)
        inline constexpr std::uint32_t kFinsPerBleed = 2;
        inline constexpr std::uint32_t kFinHealth = 5000;
        inline constexpr std::uint32_t kFinsAliveCeiling = 12;      // RB-57: no fin past this many alive
        inline constexpr float kFinMinYd = 20.f;
        inline constexpr float kFinMaxYd = 25.f;
        inline constexpr std::uint32_t kFinSpotTries = 12;
        inline constexpr std::uint32_t kBloodEmoteGapMs = 30000;    // the heroic emote at most this often
        inline constexpr std::int8_t kFinPriority = 2;              // the kill order: fins first

        // The floor chase (ruling 2 A): his goal is the victim's spot, his z the victim's held to
        // [floor + kFloorLiftYd, floor + kFloorBandYd] and under the surface; a goal is sent again once it moves
        // kChaseReissueYd.
        inline constexpr float kFloorBandYd = 3.f;
        inline constexpr float kFloorLiftYd = 0.5f;
        inline constexpr float kSurfaceMarginYd = 1.f;
        inline constexpr float kChaseReissueYd = 1.5f;
        inline constexpr std::uint32_t kChaseEveryMs = 300;

        // The breath (rule 100: S0's water box): the Forgotten Pool's box, refreshed on every swimmer each second
        // while he lives (out of combat too) and for 60 s after his death (the current's helper).
        inline constexpr std::uint32_t kBreathMs = 5000;
        inline constexpr std::uint32_t kBreathEveryMs = 1000;
        inline constexpr std::uint32_t kAfterDeathMs = 60000;

        // The current up (ruling 1): at his death a helper beside the dive's foot throws every swimmer within 4 yd up
        // onto the walkway by the Fathom Stone, for 60 s; DC event 8 (the ramp) stays the bots' fallback. R-1 Q6 A
        // (2026-12-11): 4 yd, not 8. RF-1 Q1 B (2026-12-11): off the dive line, so the dive landing, the take-off
        // and the Fathom Stone each keep kStoneClearYd clear (a swimmer by the Stone or diving in is never thrown
        // back).
        inline constexpr float kCurrentRadiusYd = 4.f;
        inline constexpr float kStoneClearYd = 3.f;
        inline constexpr float kCurrentTopMarginYd = 0.5f;  // a swimmer this far under the surface or deeper
        inline constexpr float kFlingSpeedXY = 20.f;        // Baron's Spat Back numbers (BaronAquanisLogic.h)
        inline constexpr float kFlingSpeedZ = 10.f;
        inline constexpr float kFlingSpacingYd = 1.5f;     // the closest two walkway cells are 1.5 yd apart
        inline constexpr std::uint32_t kFlingRepeatMs = 2000;
        inline constexpr std::uint32_t kCurrentEveryMs = 500;

        inline constexpr std::uint32_t kRetryMs = 1000;

        // R-1-C n3: a player the murk, the rushes and the wake count is in his arena's circle and in the pool's water;
        // the walkway over it (z about -29.5) is this far over the surface or more.
        inline constexpr float kPoolTopMarginYd = 1.f;

        // Rule 108: no marker on the pool floor or the water until V reports section 7 #14's smoke. Every shape is
        // NoTelegraph while this is false (the bots read the registry all the same); the tells are the bars, the
        // emote, the aimed player's clock and his auras.
        inline constexpr bool kDrawPoolMarkers = false;

        static_assert(kRushWarnMs >= kWarnFloorMs && kThrashWarnMs >= kWarnFloorMs, "rule 7: the warning floor");
        static_assert(kRushes.heroic >= kRushes.normal, "value order: heroic at or above normal");
        static_assert(kRushPct.heroic >= kRushPct.normal && kWakePct.heroic >= kWakePct.normal
            && kThrashPct.heroic >= kThrashPct.normal, "value order: heroic at or above normal");
        static_assert(kRushPct.normal * 2 + kThrashPct.normal < 100.f, "the spec's chain check: under 100%");
        static_assert(kFinMinYd < kFinMaxYd && kMurkMinRadiusYd < kMurkRadiusYd, "the ranges are ranges");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Places [navmesh] (D7's scratch read of the map 48 tiles, 2026-12-11: the walkway component by the Fathom Stone)
    // ----------------------------------------------------------------------------------------------------------------

    // The dive: the take-off is kFathomWalkway, the landing the user's floor point [GPS] (DC's DIVE_ENTRY and
    // DIVE_FLOOR_1 share its xy); the swim on to him leaves it toward DC's DIVE_FLOOR_2 (-803.39, -110.30).
    inline constexpr Point3 kDiveLanding{ -783.956f, -70.516f, -44.509f, 0.f };

    // The current's spot (RF-1 Q1 B): beside the dive's foot, 8.3 yd off the landing on the side away from the take-off
    // and from the swim on to him, over the same deep floor (the navmesh depth map's 12 to 15 yd band, open water
    // above, no walkway) [navmesh map estimate]; the helper stands 2 yd over the landing's floor height.
    inline constexpr Point3 kCurrentSpot{ -776.0f, -73.0f, -42.5f, 0.f };

    // The walkway's dry cells by the Fathom Stone (z about -29.5, 6.7 to 8.1 yd clear of its edge): the current's
    // landings (rule 100: mesh-validated cells, never a raw point), best clearance first.
    inline constexpr std::array<Point3, 5> kWalkwayDrySpots{ {
        { -783.75f, -57.25f, -29.49f, 0.f },
        { -783.25f, -55.25f, -29.48f, 0.f },
        { -785.75f, -57.25f, -29.38f, 0.f },
        { -782.25f, -57.25f, -29.57f, 0.f },
        { -783.75f, -59.25f, -29.52f, 0.f },
    } };

    // The Kelris hall's floor over part of the arena: no column may reach it.
    inline constexpr float kHallFloorZ = -25.8f;

    // S0's SerrakisArena(): the circle of this radius on kSerrakisCentroid (the host test pins the two).
    inline constexpr float kArenaRadiusYd = 30.f;

    // In the arena's plane with `margin` to spare.
    inline bool InArena(Vec2 p, float margin = Tune::kArenaMarginYd)
    {
        Vec2 const c = BlackfathomDeepsRework::kSerrakisCentroid.XY();
        float const dx = p.x - c.x;
        float const dy = p.y - c.y;
        float const r = kArenaRadiusYd - margin;
        return r > 0.f && dx * dx + dy * dy <= r * r;
    }

    // The squared plane distance (constexpr: the static_asserts below).
    constexpr float Dist2dSq(float ax, float ay, float bx, float by)
    {
        return (ax - bx) * (ax - bx) + (ay - by) * (ay - by);
    }

    static_assert(Dist2dSq(kCurrentSpot.x, kCurrentSpot.y, BlackfathomDeepsRework::kFathomStone.x,
        BlackfathomDeepsRework::kFathomStone.y) >= (Tune::kCurrentRadiusYd + Tune::kStoneClearYd)
        * (Tune::kCurrentRadiusYd + Tune::kStoneClearYd), "R-1 Q6 A: the Fathom Stone stays clear of the current");
    static_assert(Dist2dSq(kCurrentSpot.x, kCurrentSpot.y, BlackfathomDeepsRework::kFathomWalkway.x,
        BlackfathomDeepsRework::kFathomWalkway.y) >= (Tune::kCurrentRadiusYd + Tune::kStoneClearYd)
        * (Tune::kCurrentRadiusYd + Tune::kStoneClearYd), "R-1 Q6 A: the take-off stays clear of the current");
    static_assert(Dist2dSq(kCurrentSpot.x, kCurrentSpot.y, kDiveLanding.x, kDiveLanding.y)
        >= (Tune::kCurrentRadiusYd + Tune::kStoneClearYd) * (Tune::kCurrentRadiusYd + Tune::kStoneClearYd),
        "RF-1 Q1 B: the dive landing (DC's DIVE_ENTRY) stays clear of the current");

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (pure, host-tested)
    // ----------------------------------------------------------------------------------------------------------------

    // The current throws a swimmer at (p, z): within kCurrentRadiusYd of kCurrentSpot in the plane and under the
    // surface (R-1 Q6 A, RF-1 Q1 B: the Fathom Stone, the take-off and the dive landing are outside).
    constexpr bool InCurrent(Vec2 p, float z)
    {
        return Dist2dSq(p.x, p.y, kCurrentSpot.x, kCurrentSpot.y) <= Tune::kCurrentRadiusYd * Tune::kCurrentRadiusYd
            && z <= BlackfathomDeepsRework::kForgottenPoolSurfaceZ - Tune::kCurrentTopMarginYd;
    }

    // R-1-C n3: a player the murk's middle, the rushes and the wake count: in his arena's circle and in the pool's
    // water, never on the walkway over it.
    inline bool InPoolFight(Vec2 p, float z)
    {
        return InArena(p, 0.f) && z <= BlackfathomDeepsRework::kForgottenPoolSurfaceZ + Tune::kPoolTopMarginYd;
    }

    // R-1-C M1: his stock patrol (path 274020) is off from the pull; it comes back once he is home: alive, out of
    // combat, not evading, nothing but the idle motion left (the walk home done).
    constexpr bool PatrolBackDue(bool patrolOff, bool alive, bool inCombat, bool evading, bool onlyIdleMotion)
    {
        return patrolOff && alive && !inCombat && !evading && onlyIdleMotion;
    }

    // The rushes of murk `murk` (0 = the first): normal 2; heroic 3, 4, 5 and on, held at the technical ceiling.
    constexpr std::uint32_t RushesFor(bool heroic, std::uint32_t murk)
    {
        if (!heroic)
            return Tune::kRushes.normal;
        std::uint64_t const want = std::uint64_t(Tune::kRushes.heroic) + std::uint64_t(Tune::kHeroicRushStep) * murk;
        return want > Tune::kRushCeiling ? Tune::kRushCeiling : std::uint32_t(want);
    }

    // True when murk `murk`'s heroic rushes are held at the ceiling (the one log line).
    constexpr bool RushesAtCeiling(bool heroic, std::uint32_t murk)
    {
        return heroic && std::uint64_t(Tune::kRushes.heroic) + std::uint64_t(Tune::kHeroicRushStep) * murk
            >= Tune::kRushCeiling;
    }

    // The next murk: 30 s after the last one started, never sooner than kMinTankMs after the last Thrash ended.
    constexpr std::uint64_t NextMurkAt(std::uint64_t lastMurkMs, std::uint64_t thrashEndMs)
    {
        std::uint64_t const nominal = lastMurkMs + Tune::kMurkEveryMs;
        std::uint64_t const earliest = thrashEndMs + Tune::kMinTankMs;
        return nominal > earliest ? nominal : earliest;
    }

    // How far past the aimed player the lane runs: the 40 yd lane's rest, never under kRushMinOverrunYd.
    constexpr float RushOverrun(float aimDist)
    {
        float const rest = Tune::kRushLengthYd - aimDist;
        return rest > Tune::kRushMinOverrunYd ? rest : Tune::kRushMinOverrunYd;
    }

    // A murk leg: the point `radius` from `center` along `angle`, pulled in until it keeps `margin` inside the arena
    // circle (`arenaCenter`, `arenaRadius`). nullopt when it would sit under kMurkMinRadiusYd from the center.
    inline std::optional<Vec2> MurkPoint(Vec2 center, float angle, float radius, Vec2 arenaCenter, float arenaRadius,
        float margin = Tune::kArenaMarginYd)
    {
        float const limit = arenaRadius - margin;
        if (limit <= 0.f)
            return std::nullopt;
        float const dx = std::cos(angle);
        float const dy = std::sin(angle);
        // |center + t d - arenaCenter| <= limit: the largest t in [0, radius].
        float const ox = center.x - arenaCenter.x;
        float const oy = center.y - arenaCenter.y;
        float const b = ox * dx + oy * dy;
        float const c = ox * ox + oy * oy - limit * limit;
        float const disc = b * b - c;
        if (disc < 0.f)
            return std::nullopt;
        float const tMax = -b + std::sqrt(disc);
        float const t = std::min(radius, tMax);
        if (t < Tune::kMurkMinRadiusYd)
            return std::nullopt;
        return Vec2{ center.x + dx * t, center.y + dy * t };
    }

    // The angle of murk leg `leg`: from `startAngle`, kMurkStepDeg a leg, turning clockwise or not.
    inline float MurkLegAngle(float startAngle, std::uint32_t leg, bool clockwise)
    {
        float const step = Tune::kMurkStepDeg * kPi / 180.f;
        return startAngle + (clockwise ? -step : step) * float(leg);
    }

    // The floor chase's z (ruling 2 A): the victim's z held to [floor + kFloorLiftYd, floor + kFloorBandYd] when the
    // floor is known, and kSurfaceMarginYd under the surface whatever.
    constexpr float ChaseZ(float victimZ, bool hasFloor, float floorZ, float surfaceZ)
    {
        float z = victimZ;
        if (hasFloor)
        {
            float const lo = floorZ + Tune::kFloorLiftYd;
            float const hi = floorZ + Tune::kFloorBandYd;
            z = z < lo ? lo : (z > hi ? hi : z);
        }
        float const top = surfaceZ - Tune::kSurfaceMarginYd;
        return z > top ? top : z;
    }

    // The chase's plane goal: `reach` short of the victim on the line from him (where he is when already that close).
    inline Vec2 ChaseGoal(Vec2 me, Vec2 victim, float reach)
    {
        float const dx = me.x - victim.x;
        float const dy = me.y - victim.y;
        float const d = std::sqrt(dx * dx + dy * dy);
        if (d <= reach || d < 0.01f)
            return me;
        return Vec2{ victim.x + dx / d * reach, victim.y + dy / d * reach };
    }

    // A goal moved far enough to send again.
    inline bool ChaseMoved(Vec2 last, float lastZ, Vec2 goal, float goalZ)
    {
        float const dx = last.x - goal.x;
        float const dy = last.y - goal.y;
        float const dz = lastZ - goalZ;
        return dx * dx + dy * dy + dz * dz >= Tune::kChaseReissueYd * Tune::kChaseReissueYd;
    }

    // The column's top (Depth::Column / ColumnTolerance): z + tolerance stays under the hall's floor.
    constexpr bool ColumnClearsHall(float z, float tolerance)
    {
        return z + tolerance < kHallFloorZ;
    }

    // The fins one bleed draws now, with `alive` already up (RB-57).
    constexpr std::uint32_t FinsToSpawn(std::uint32_t alive)
    {
        if (alive >= Tune::kFinsAliveCeiling)
            return 0;
        std::uint32_t const room = Tune::kFinsAliveCeiling - alive;
        return Tune::kFinsPerBleed < room ? Tune::kFinsPerBleed : room;
    }

    // The heroic emote: the first bleed, then at most once every kBloodEmoteGapMs.
    constexpr bool BloodEmoteDue(bool saidBefore, std::uint64_t lastMs, std::uint64_t nowMs)
    {
        return !saidBefore || (nowMs >= lastMs && nowMs - lastMs >= Tune::kBloodEmoteGapMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (section 3.6, rule 111): the heroic timeline on the pinned basis (600 a DPS bot, 1,776 effective)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Rule20
    {
        inline constexpr std::uint32_t kEffectiveDps = 1776;
        // One rush: the 3 s bar, then the run (at most 40 yd at 24 yd/s, rounded up).
        inline constexpr std::uint32_t kRushMs = Tune::kRushWarnMs + 1667;
        // A murk with `rushes` rushes, the longest return, the Thrash bar and Thrash.
        constexpr std::uint32_t CycleMs(std::uint32_t rushes)
        {
            return Tune::kMurkMs + rushes * kRushMs + Tune::kReturnMs + Tune::kThrashWarnMs + Tune::kThrashMs;
        }

        // The murk starts of a heroic pull up to `killMs` (written into `out`); returns how many.
        template <std::size_t N>
        constexpr std::uint32_t HeroicMurks(std::uint64_t killMs, std::array<std::uint64_t, N>& out)
        {
            std::uint32_t n = 0;
            std::uint64_t at = Tune::kFirstMurkMs;
            while (at <= killMs && n < N)
            {
                out[n] = at;
                std::uint64_t const thrashEnd = at + CycleMs(RushesFor(true, n));
                ++n;
                at = NextMurkAt(out[n - 1], thrashEnd);
            }
            return n;
        }
    }
}

#endif

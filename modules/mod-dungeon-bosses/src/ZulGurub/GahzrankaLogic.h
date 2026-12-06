/*
 * mod-dungeon-bosses, Zul'Gurub D7: Gahz'ranka (15114), the pure, host-testable part (no engine headers;
 * tests/zg_gahzranka_test.cpp). WP-D7 owns this file: the spell ids of its slice, its creatures, its texts, its
 * registry tags, every number of the fight (rule 12: health per player and every percent as `constexpr` here) and
 * the rules the engine side calls: the arena and its three bands (section 7 #15 A), the tide's 60 s cycle and its
 * beats (rule 30), where the water stands, the floes (heroic), the bots' dry ground, the geyser's throw, the counts.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## Gahz'ranka (optional)" (GZ1-GZ13, Tuning starting points, Heroic);
 * HANDOFF section 3.7.7, sections 3.5 rules 1-40, 3.6, 3.8, 7 #15 A, Df-16, Df-36 and section 10. No hard mode
 * (ruling 4).
 *
 * The frame: +x north, +y west. The arena is the north bank of the Hakkar bowl (NAVMESH 7): x -11788 to -11706, y -1734
 * to -1645; the water line is its north edge (x -11706, the lake beyond it, water only for y -1734 to about -1680), the
 * back of the shore its south edge (x -11788). Depth = yards south of the water line (0 at the water, 82 at the back).
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_GAHZRANKA_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_GAHZRANKA_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ZgGahzranka
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_GAHZRANKA;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_GAHZRANKA;
    char constexpr kKey[] = "gahzranka";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsGahzranka;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesGahzranka;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/gahzranka.py declares the same ids; its test pins them) ----
    enum Spells : std::uint32_t
    {
        SPELL_DRENCHED          = kSpellSlice.first + 0,    // GZ2 in water and 8 s after (the state cold reads)
        SPELL_FLOODED           = kSpellSlice.first + 1,    // GZ1 / GZ5 / GZ9 flooded ground: -30% speed (refreshed)
        SPELL_FROZEN            = kSpellSlice.first + 2,    // GZ3 10 s, 5% a second, Magic (normal)
        SPELL_FROZEN_HEROIC     = kSpellSlice.first + 3,    // GZ3 (H) no timer, 10% a second, Magic
        SPELL_GEYSER_HIT        = kSpellSlice.first + 4,    // GZ4 resolve copy, Frost: 30% (H 50%)
        SPELL_GEYSER_LOOK       = kSpellSlice.first + 5,    // GZ4 the water column at the spot (look only)
        SPELL_COLD_SNAP_BAR     = kSpellSlice.first + 6,    // GZ6 the 3 s bar (not interruptible)
        SPELL_COLD_SNAP_HIT     = kSpellSlice.first + 7,    // GZ6 15% (H 25%) to a dry player
        SPELL_FROST_BREATH_BAR  = kSpellSlice.first + 8,    // GZ7 the 2 s bar
        SPELL_FROST_BREATH_HIT  = kSpellSlice.first + 9,    // GZ7 the cone (resolve copy, Frost): 40% (H 60%)
        SPELL_FROST_BREATH_TANK = kSpellSlice.first + 10,   // GZ7 the same on his tank (the tank row)
        SPELL_FROST_BREATH_SLOW = kSpellSlice.first + 11,   // GZ7 -50% speed for 6 s
        SPELL_FROSTBITE         = kSpellSlice.first + 12,   // GZ7 Frost damage taken +50% for 30 s (the taunt swap)
        SPELL_SLAM              = kSpellSlice.first + 13,   // GZ8 20% (H 30%) to everyone, a 10 yd push by script
        SPELL_RIPTIDE           = kSpellSlice.first + 14,   // GZ9 10% a second in the Deep
        SPELL_SPLASH            = kSpellSlice.first + 15,   // the surfacing (a copy of Splash 24593's look)
        SPELL_UNDERTOW          = kSpellSlice.first + 16,   // GZ12 (H) the drag's look on the player
        SPELL_HARD_ENRAGE       = kSpellSlice.first + 17,   // GZ13 +300% damage done
    };
    std::uint32_t constexpr kSpellCount = 18;
    // Stock spells kept as they are (rule 22 copies only what the spec rescales): Thrash, passive.
    std::uint32_t constexpr kStockThrash = 3417;
    // The lure (item 19974 Mudskunk Lure casts it at Pagle's Pointe); spell_zg_pagles_point_cast replaces the stock
    // spell_pagles_point_cast on it (the binding is wave 2's).
    std::uint32_t constexpr kStockLureSpell = 24325;
    std::uint32_t constexpr kStockSplash = 24593;   // the stock cast's splash on the fisher (look, kept)

    // ---- creatures (gahzranka.py; no heroic templates: flat health set by script, the same on both difficulties) ----
    enum Creatures : std::uint32_t
    {
        NPC_ICE_BLOCK   = kCreatureRange.first + 0,     // 301467 GZ3 the ice round a Frozen player (10,000; H 15,000)
        NPC_WATER       = kCreatureRange.first + 1,     // 301468 a look stalker: puddle and floe discs, the geysers
    };
    std::uint32_t constexpr kCreatureCount = 2;

    // Displays the script sets on the look stalker (`_visuals.py`; the DT test pins them): the water disc under a
    // puddle and the frost disc on a floe, at the family disc scale (radius / 4.8).
    std::uint32_t constexpr kDisplayPuddleDisc = 90830;     // DISPLAY_PUDDLE_DISC (shipped Zul'Farrak water disc)
    std::uint32_t constexpr kDisplayIceDisc = 90831;        // DISPLAY_ICE_DISC (shipped frost disc)
    float constexpr kDiscQuadRadius = 4.8f;                 // DISC_QUAD_RADIUS

    // ---- texts (creature_text 15114; the D7 rev). He has no stock lines (SPEC "Lines"): all new raid emotes. ----
    enum Texts : std::uint8_t
    {
        TEXT_PULL           = 0,    // "The water breaks. %s has taken the lure."
        TEXT_TIDE_RISES     = 1,    // "The tide is coming in!"
        TEXT_COLD_SNAP      = 2,    // "%s draws in the cold. Get dry!"
        TEXT_EBB            = 3,    // "The water falls away."
        TEXT_WHOLE_SHORE    = 4,    // (H) "The river takes the whole shore!"
        TEXT_TIDE_KEEPS     = 5,    // (H) "The water does not fall as far as it rose."
        TEXT_HARD_ENRAGE    = 6,    // "%s thrashes in a frenzy!"
    };
    std::uint8_t constexpr kLastText = TEXT_HARD_ENRAGE;

    // ---- registry tags (block 330-349 of mod-boss-mechanics ZulGurubDrillTags.h, kZgFirstGahzrankaTag; tag = 329 +
    // the GZ number; 345-346 for the bots' guidance; a shared-file request adds them to the BM header) ----
    std::uint32_t constexpr kFirstTag = 330;
    std::uint32_t constexpr TAG_TIDE = 330;             // GZ1 the flooded bands (drawn decoys: the bots read the dry
                                                        // ground's bounds, TAG_DRY_GROUND)
    std::uint32_t constexpr TAG_GEYSER = 333;           // GZ4 the 5 yd circle
    std::uint32_t constexpr TAG_PUDDLE = 334;           // GZ5 the puddle set (a bot hazard, no damage)
    std::uint32_t constexpr TAG_FROST_BREATH = 336;     // GZ7 the cone (a Frontal: the tank is exempt)
    std::uint32_t constexpr TAG_DEEP = 338;             // GZ9 the land edges' drawn decoys
    std::uint32_t constexpr TAG_FLOE = 339;             // GZ10 the floe's drawn decoy cone (heroic)
    std::uint32_t constexpr TAG_TIDE_KEPT = 340;        // GZ11 the kept low-water strip (heroic, drawn decoy)
    std::uint32_t constexpr TAG_DRY_GROUND = 345;       // the bots' Strict bounds: the dry ground and the floes
    std::uint32_t constexpr TAG_BREATH_SPOT = 346;      // (H) the tank's spot for the 30 s Breath (ParkTogether)
    std::uint32_t constexpr kLastTag = 349;

    // ---- the arena (section 7 #15 A; NAVMESH 7) ----
    struct Vec
    {
        float x = 0.f;
        float y = 0.f;
    };

    float constexpr kWaterLineX = -11706.f;     // the north edge: the bank's water line [NAVMESH 7]
    float constexpr kBackX = -11788.f;          // the south edge: the back of the shore
    float constexpr kEastY = -1734.f;           // the east edge (y min)
    float constexpr kWestY = -1645.f;           // the west edge (y max)
    float constexpr kShoreDepthYd = kWaterLineX - kBackX;           // 82
    float constexpr kBandYd = kShoreDepthYd / 3.f;                  // 27.3: three bands from the water line
    std::uint32_t constexpr kBandCount = 3;
    float constexpr kFloorZ = 19.9f;            // the floor's mean height [NAVMESH 7: 16.9 to 21.2, p10 to p90]
    float constexpr kArenaZMin = 12.f;          // the arena's z band: below it is the channel (the Deep), above it the
    float constexpr kArenaZMax = 30.f;          // ring ledge (z 37 to 41) and Hakkar's deck (z 50+)
    float constexpr kWaterSurfaceZ = 10.46f;    // the lake's surface [NAVMESH 7, terrain]
    // The Mudskunk Lure object floats here (the stock script's 10.409842; the spell target kPaglesPointe sits 2 yd
    // under the water at z 8.41: R-W2-A n1).
    float constexpr kLureZ = 10.409842f;
    inline constexpr Vec kArenaCenter{ (kWaterLineX + kBackX) / 2.f, (kEastY + kWestY) / 2.f };

    // He surfaces at the bank's water edge (section 7 #15 A): in the water off the middle of the wet part of the edge,
    // then onto the bank, which is his home (Df-16: after a wipe he waits there). The stock summon spot (-11688.5,
    // -1723.74, -5.78) lies 9 yd under the lakebed (NAVMESH 7): a body that appears anywhere in the lake is moved to
    // kSurfaceSpot first. The summon path summons him there too (ZulGurubRework.h kGahzrankaSummonSpot, SF-2).
    inline constexpr ZulGurubRework::Point3 kSurfaceSpot = ZulGurubRework::kGahzrankaSurfaceSpot;
    static_assert(kSurfaceSpot.z == kWaterSurfaceZ, "the surface spot sits on the lake's surface");
    inline constexpr ZulGurubRework::Point3 kBankHome{ -11712.f, -1707.f, 20.3f, 3.14159f };
    float constexpr kInLakeAboveX = -11708.f;   // a body north of this out of a fight is in the lake: it surfaces
    float constexpr kSurfaceJumpSpeedXY = 12.f;
    float constexpr kSurfaceJumpSpeedZ = 16.f;

    // The players of the fight (rule 14): alive, not GMs, within this of the arena's center (the Deep round it
    // included) and in the arena's z band widened to the channel below.
    float constexpr kFightRangeYd = 100.f;
    float constexpr kFightZMin = 0.f;
    float constexpr kFightZMax = 34.f;

    // ---- the beats of the 60 s cycle (Build spec "Schedule in a cycle"; rule 30) ----
    enum class Beat : std::uint8_t
    {
        Geyser,         // GZ4
        Slam,           // GZ8
        Breath,         // GZ7 (the bar starts)
        Flood1,         // GZ1 the first band
        Flood2,         // GZ1 the second band
        Flood3,         // GZ1 (H) the back band: the whole shore
        BreathSpot,     // (H) the tank's spot for the 30 s Breath (bots only)
        ColdSnap,       // GZ6 (the bar starts)
        Ebb,            // GZ1 the water falls away (H: Undertow first, the kept line after)
    };

    struct CycleBeat
    {
        std::uint32_t atMs = 0;
        Beat beat = Beat::Geyser;
    };

    namespace Tune
    {
        // Health per player (Build spec): 335,000 normal (6.7 million at 20), 385,000 heroic (7.7 million).
        std::uint32_t constexpr kHealthPerPlayer = 335000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 385000;

        // The 60 s cycle from the pull.
        std::uint32_t constexpr kCycleMs = 60000;

        // GZ1 the tide: band 1 at 20 s, band 2 at 25 s (H the back band at 35 s), the ebb at 45 s.
        std::uint32_t constexpr kFlood1Ms = 20000;
        std::uint32_t constexpr kFlood2Ms = 25000;
        std::uint32_t constexpr kFlood3Ms = 35000;          // heroic
        std::uint32_t constexpr kEbbMs = 45000;
        float constexpr kFloodSlowPct = 30.f;               // flooded ground: -30% speed (the spell's value)
        std::uint32_t constexpr kFloodWarnMs = 1000;        // a band's outline before it is water (the emote is the
                                                            // tell; a band floods on its beat)

        // GZ2 Drenched: while in water and 8 s after (the aura lasts 8 s + one beat, refreshed every beat in water).
        std::uint32_t constexpr kDrenchedAfterMs = 8000;
        std::uint32_t constexpr kBeatMs = 1000;

        // GZ3 Frozen: 10 s at 5% a second (H no timer, 10%); a Magic dispel or the block's death frees the player.
        std::uint32_t constexpr kFrozenMs = 10000;
        float constexpr kFrozenTickPct = 5.f;
        float constexpr kHeroicFrozenTickPct = 10.f;
        std::uint32_t constexpr kIceBlockHealth = 10000;    // flat (gap 9; ruling 15: answerable)
        std::uint32_t constexpr kHeroicIceBlockHealth = 15000;

        // GZ4 Massive Geyser: 0, 20 and 40 s; 1 per 5 (H 1 per 4) random players in the arena; 2 s warning; a 5 yd
        // circle; 30% (H 50%); thrown 20 yd and Drenched; a 5 yd puddle at the spot.
        std::uint32_t constexpr kGeyserPerK = 5;
        std::uint32_t constexpr kHeroicGeyserPerK = 4;
        std::uint32_t constexpr kGeyserWarnMs = 2000;
        float constexpr kGeyserRadiusYd = 5.f;
        float constexpr kGeyserPct = 30.f;
        float constexpr kHeroicGeyserPct = 50.f;
        float constexpr kThrowYd = 20.f;
        float constexpr kThrowSpeedZ = 12.f;                // the arc (about 3.7 yd high, 1.2 s in the air)
        float constexpr kThrowLandInsetYd = 3.f;            // the landing stays this far inside the arena (rule 19)

        // GZ5 puddles: 5 yd; the ebb takes those on the two lower bands; the back band's stay for the fight (H none
        // stay).
        float constexpr kPuddleRadiusYd = 5.f;

        // GZ6 Cold Snap: the 3 s bar at 40 s, lands at 43 s: every Drenched player in the room is Frozen, a dry one
        // takes 15% (H 25%).
        std::uint32_t constexpr kColdSnapMs = 40000;
        std::uint32_t constexpr kColdSnapCastMs = 3000;
        float constexpr kColdSnapPct = 15.f;
        float constexpr kHeroicColdSnapPct = 25.f;

        // GZ7 Frost Breath: 10, 30 and 50 s on his tank; a 2 s bar; a 30 yd cone (60 degrees: about 470 sq yd, the
        // spec's floe); 40% (H 60%); -50% speed 6 s; Frostbite on the tank (Frost damage taken +50%, 30 s).
        std::uint32_t constexpr kBreathCastMs = 2000;
        float constexpr kBreathLengthYd = 30.f;
        float constexpr kBreathAngleDeg = 60.f;             // [designer question 1: the spec gives no angle]
        float constexpr kBreathPct = 40.f;
        float constexpr kHeroicBreathPct = 60.f;
        float constexpr kBreathTankReachYd = kBreathLengthYd + 5.f;     // the tank farther than this is not hit
        std::uint32_t constexpr kBreathSlowMs = 6000;
        std::uint32_t constexpr kFrostbiteMs = 30000;
        float constexpr kFrostbitePct = 50.f;

        // GZ8 Slam: 5 and 30 s (H 5 and 37); 20% (H 30%) to everyone; a 10 yd push away from him; no threat lost.
        std::uint32_t constexpr kSlam1Ms = 5000;
        std::uint32_t constexpr kSlam2Ms = 30000;
        std::uint32_t constexpr kHeroicSlam2Ms = 37000;
        float constexpr kSlamPct = 20.f;
        float constexpr kHeroicSlamPct = 30.f;
        float constexpr kSlamPushYd = 10.f;
        float constexpr kSlamSpeedZ = 4.f;                  // a short shove (about 0.4 yd high)

        // GZ9 the Deep: everything outside the arena; Riptide 10% a second, Drenched and slowed; a player out there
        // this long is brought back to him (the arena guard's near teleport: "summoned back", as Mandokir's 25104).
        float constexpr kRiptidePct = 10.f;
        std::uint32_t constexpr kDeepSummonMs = 5000;
        float constexpr kSummonLandYd = 8.f;                // the landing: this far from him toward the arena's center
        float constexpr kSummonLandInsetYd = 4.f;
        std::uint32_t constexpr kLeashMs = 3000;            // he is off the arena this long: evade (the boundary)
        std::uint32_t constexpr kNoTargetInsideMs = 10000;
        std::uint32_t constexpr kPullGraceMs = 5000;        // the playtest pull rule (players off the arena at 5 s)

        // GZ10 (H) ice floes: every Breath freezes its cone for 20 s (the whole cone: ice is dry ground, designer
        // question 2); a geyser on a floe leaves a puddle through it.
        std::uint32_t constexpr kFloeMs = 20000;
        std::uint32_t constexpr kFloeDiscs = 3;             // frost discs laid along the cone's axis (VR GZ10)
        float constexpr kFloeDiscRadiusYd = 6.f;

        // GZ11 (H) the tide keeps ground: after every ebb the low-water line stands 9 yd higher, no cap (ruling 116;
        // rule 26: the whole 82 yd shore is kept after 10 ebbs, 9:45 into the fight, past the 6:30 hard enrage).
        float constexpr kKeptPerEbbYd = 9.f;

        // GZ12 (H) Undertow: at the ebb everyone standing in water is dragged 15 yd toward the Deep (north).
        float constexpr kUndertowYd = 15.f;
        float constexpr kUndertowSpeedXY = 15.f;
        float constexpr kUndertowMinSpeedZ = 6.f;

        // GZ13 the hard enrage at 6:30: +300% damage done.
        std::uint32_t constexpr kEnrageMs = 390000;
        float constexpr kEnragePct = 300.f;

        // The bots' dry ground (Strict SpotBounds, TAG_DRY_GROUND): the dry part of the shore inset from its edges,
        // as the tide will stand kDryLookaheadMs from now (a band about to flood is left 3 s early), plus the live
        // floes; a Slam this close keeps only the ground the push leaves dry behind (SlamSafe); a floe
        // is offered at kFloeBoundsYd and kFloeBoundsHalfDeg (the push from his feet keeps a player on it).
        std::uint32_t constexpr kDryLookaheadMs = 3000;
        float constexpr kDryInsetYd = 2.f;
        std::uint32_t constexpr kSlamLookaheadMs = 3000;
        float constexpr kSlamMarginYd = kSlamPushYd + 1.f;
        float constexpr kMinDryDepthYd = 6.f;               // a dry strip shallower than this is not offered
        float constexpr kFloeBoundsYd = kBreathLengthYd - kSlamPushYd - 2.f;
        float constexpr kFloeBoundsHalfDeg = kBreathAngleDeg / 2.f - 6.f;
        std::uint32_t constexpr kBoundsMs = 40000;          // a bounds registration lives this long ...
        std::uint32_t constexpr kBoundsRefreshMs = 30000;   // ... and is renewed after this (or on any change)

        // (H) the 30 s Breath: the bot tank holds him this deep into the back band (6 yd past its front) from the
        // second band's flood until the Breath lands, so the cone points down the shore over the flood.
        float constexpr kBreathSpotDepthYd = 2.f * kBandYd + 6.f;
        float constexpr kBreathSpotRadiusYd = 5.f;
        float constexpr kBreathSpotSideInsetYd = 16.f;
    }

    // ---- pure rules ----

    // Rule 11: 1 per k of the clamped held count, round half up, minimum 1 (the frame's Targets()).
    inline std::uint32_t PerK(std::uint32_t clamped, std::uint32_t k)
    {
        if (!k)
            return 1;
        std::uint32_t const n = (clamped + k / 2) / k;
        return n ? n : 1;
    }

    inline std::uint32_t GeyserCount(std::uint32_t clamped, bool heroic)
    {
        return PerK(clamped, heroic ? Tune::kHeroicGeyserPerK : Tune::kGeyserPerK);
    }

    inline float GeyserPct(bool heroic) { return heroic ? Tune::kHeroicGeyserPct : Tune::kGeyserPct; }
    inline float BreathPct(bool heroic) { return heroic ? Tune::kHeroicBreathPct : Tune::kBreathPct; }
    inline float SlamPct(bool heroic) { return heroic ? Tune::kHeroicSlamPct : Tune::kSlamPct; }
    inline float ColdSnapPct(bool heroic) { return heroic ? Tune::kHeroicColdSnapPct : Tune::kColdSnapPct; }
    inline std::uint32_t IceBlockHealth(bool heroic)
    {
        return heroic ? Tune::kHeroicIceBlockHealth : Tune::kIceBlockHealth;
    }

    // The cycle's beats in time order (same-time beats in the order they fire: the flood before the geyser that lands
    // on it, the Slam before the Breath's bar, the geyser before the Cold Snap's bar).
    inline std::vector<CycleBeat> CycleBeats(bool heroic)
    {
        std::vector<CycleBeat> b;
        b.push_back({ 0, Beat::Geyser });
        b.push_back({ Tune::kSlam1Ms, Beat::Slam });
        b.push_back({ 10000, Beat::Breath });
        b.push_back({ Tune::kFlood1Ms, Beat::Flood1 });
        b.push_back({ 20000, Beat::Geyser });
        b.push_back({ Tune::kFlood2Ms, Beat::Flood2 });
        if (heroic)
            b.push_back({ Tune::kFlood2Ms, Beat::BreathSpot });
        else
            b.push_back({ Tune::kSlam2Ms, Beat::Slam });
        b.push_back({ 30000, Beat::Breath });
        if (heroic)
        {
            b.push_back({ Tune::kFlood3Ms, Beat::Flood3 });
            b.push_back({ Tune::kHeroicSlam2Ms, Beat::Slam });
        }
        b.push_back({ 40000, Beat::Geyser });
        b.push_back({ Tune::kColdSnapMs, Beat::ColdSnap });
        b.push_back({ Tune::kEbbMs, Beat::Ebb });
        b.push_back({ 50000, Beat::Breath });
        return b;
    }

    // ---- the shore ----

    // Yards south of the water line (0 at the water, 82 at the back; negative in the lake).
    inline float Depth(float x) { return kWaterLineX - x; }
    inline float XAtDepth(float depth) { return kWaterLineX - depth; }

    inline bool InArena(float x, float y)
    {
        return x <= kWaterLineX && x >= kBackX && y >= kEastY && y <= kWestY;
    }

    // The band (0 the water's, 2 the back) of a point in the arena.
    inline std::uint32_t BandAt(float x)
    {
        float const d = std::clamp(Depth(x), 0.f, kShoreDepthYd - 0.001f);
        return std::min<std::uint32_t>(std::uint32_t(d / kBandYd), kBandCount - 1);
    }

    // How deep the water stands now: the flooded bands, or the kept line (heroic), whichever is deeper.
    inline float FloodDepth(std::uint32_t floodedBands, float keptYd)
    {
        float const bands = float(std::min<std::uint32_t>(floodedBands, kBandCount)) * kBandYd;
        return std::min(kShoreDepthYd, std::max(bands, keptYd));
    }

    // The bands flooded at cycle time `t` (ms into the cycle).
    inline std::uint32_t FloodedBandsAt(std::uint32_t t, bool heroic)
    {
        if (t < Tune::kFlood1Ms || t >= Tune::kEbbMs)
            return 0;
        if (t < Tune::kFlood2Ms)
            return 1;
        if (heroic && t >= Tune::kFlood3Ms)
            return 3;
        return 2;
    }

    // The kept line after `ebbs` ebbs (heroic; no cap, the shore's depth bounds it).
    inline float KeptYd(std::uint32_t ebbs)
    {
        return std::min(kShoreDepthYd, float(ebbs) * Tune::kKeptPerEbbYd);
    }

    inline Vec ClampIntoArena(Vec p, float inset)
    {
        return { std::clamp(p.x, kBackX + inset, kWaterLineX - inset),
            std::clamp(p.y, kEastY + inset, kWestY - inset) };
    }

    // ---- floes (heroic) and cones ----

    float constexpr kPi = 3.14159265358979f;

    struct Cone
    {
        Vec apex;
        float facing = 0.f;     // radians, the WoW frame (0 north, pi/2 west)
        float length = Tune::kBreathLengthYd;
        float halfAngle = Tune::kBreathAngleDeg * kPi / 360.f;
    };

    inline float AngleDiff(float a, float b)
    {
        float d = std::fmod(a - b, 2.f * kPi);
        if (d > kPi)
            d -= 2.f * kPi;
        if (d < -kPi)
            d += 2.f * kPi;
        return std::fabs(d);
    }

    inline bool InCone(Cone const& c, float x, float y)
    {
        float const dx = x - c.apex.x;
        float const dy = y - c.apex.y;
        float const d = std::hypot(dx, dy);
        if (d > c.length)
            return false;
        if (d < 0.001f)
            return true;
        return AngleDiff(std::atan2(dy, dx), c.facing) <= c.halfAngle;
    }

    // The cone as a polygon: the apex, then `arcSteps` + 1 points along the arc.
    inline std::vector<Vec> ConePolygon(Cone const& c, std::uint32_t arcSteps = 6)
    {
        std::vector<Vec> out;
        out.push_back(c.apex);
        std::uint32_t const steps = std::max<std::uint32_t>(arcSteps, 1);
        for (std::uint32_t i = 0; i <= steps; ++i)
        {
            float const a = c.facing - c.halfAngle + 2.f * c.halfAngle * float(i) / float(steps);
            out.push_back({ c.apex.x + c.length * std::cos(a), c.apex.y + c.length * std::sin(a) });
        }
        return out;
    }

    // One Sutherland-Hodgman pass: keep the side of the line `inside` holds, cutting each crossing edge at `cross`.
    template <class Inside, class Cross>
    std::vector<Vec> ClipPass(std::vector<Vec> const& in, Inside&& inside, Cross&& cross)
    {
        std::vector<Vec> out;
        for (std::size_t i = 0; i < in.size(); ++i)
        {
            Vec const a = in[i];
            Vec const b = in[(i + 1) % in.size()];
            bool const ia = inside(a);
            bool const ib = inside(b);
            if (ia)
                out.push_back(a);
            if (ia != ib)
                out.push_back(cross(a, b));
        }
        return out;
    }

    inline Vec CrossAtX(Vec a, Vec b, float x)
    {
        float const t = (x - a.x) / (b.x - a.x);
        return { x, a.y + t * (b.y - a.y) };
    }

    inline Vec CrossAtY(Vec a, Vec b, float y)
    {
        float const t = (y - a.y) / (b.y - a.y);
        return { a.x + t * (b.x - a.x), y };
    }

    // `poly` (convex) clipped to the box [minX, maxX] x [minY, maxY]. Empty when less than a triangle is left.
    inline std::vector<Vec> ClipToBox(std::vector<Vec> const& poly, float minX, float minY, float maxX, float maxY)
    {
        std::vector<Vec> out = poly;
        out = ClipPass(out, [minX](Vec p) { return p.x >= minX; },
            [minX](Vec a, Vec b) { return CrossAtX(a, b, minX); });
        out = ClipPass(out, [maxX](Vec p) { return p.x <= maxX; },
            [maxX](Vec a, Vec b) { return CrossAtX(a, b, maxX); });
        out = ClipPass(out, [minY](Vec p) { return p.y >= minY; },
            [minY](Vec a, Vec b) { return CrossAtY(a, b, minY); });
        out = ClipPass(out, [maxY](Vec p) { return p.y <= maxY; },
            [maxY](Vec a, Vec b) { return CrossAtY(a, b, maxY); });
        if (out.size() < 3)
            out.clear();
        return out;
    }

    // The arena box inset by `inset` on every side.
    inline std::vector<Vec> ClipToArena(std::vector<Vec> const& poly, float inset)
    {
        return ClipToBox(poly, kBackX + inset, kEastY + inset, kWaterLineX - inset, kWestY - inset);
    }

    // The floe the bots are offered (Strict bounds): the Breath's cone shortened and narrowed so the Slam's push from
    // his feet keeps them on it, clipped to the arena.
    inline std::vector<Vec> FloeBoundsPolygon(Cone const& floe)
    {
        Cone safe = floe;
        safe.length = Tune::kFloeBoundsYd;
        safe.halfAngle = Tune::kFloeBoundsHalfDeg * kPi / 180.f;
        return ClipToArena(ConePolygon(safe), Tune::kDryInsetYd);
    }

    // ---- the water at a point ----

    struct Puddle
    {
        Vec at;
        float radius = Tune::kPuddleRadiusYd;
    };

    enum class Wet : std::uint8_t
    {
        Dry,
        Flood,      // a flooded band or the kept strip
        Puddle,     // a puddle (on a floe too: a geyser punches through the ice)
        Deep,       // outside the arena
    };

    inline bool InPuddle(std::vector<Puddle> const& puddles, float x, float y)
    {
        for (Puddle const& p : puddles)
            if (std::hypot(x - p.at.x, y - p.at.y) <= p.radius)
                return true;
        return false;
    }

    inline bool OnFloe(std::vector<Cone> const& floes, float x, float y)
    {
        for (Cone const& c : floes)
            if (InCone(c, x, y))
                return true;
        return false;
    }

    // Where a player at (x, y) stands: the Deep outside the arena, a puddle (over a floe too), dry on a floe, the
    // flood below the water's depth, else dry.
    inline Wet WetAt(float x, float y, float floodDepth, std::vector<Puddle> const& puddles,
        std::vector<Cone> const& floes)
    {
        if (!InArena(x, y))
            return Wet::Deep;
        if (InPuddle(puddles, x, y))
            return Wet::Puddle;
        if (OnFloe(floes, x, y))
            return Wet::Dry;
        if (Depth(x) < floodDepth)
            return Wet::Flood;
        return Wet::Dry;
    }

    // The ebb takes the puddles on the two lower bands (normal) or every puddle (heroic); the rest stay.
    inline bool PuddleStaysAtEbb(Vec at, bool heroic)
    {
        return !heroic && BandAt(at.x) == kBandCount - 1;
    }

    // ---- the bots' dry ground ----

    struct Box
    {
        float minX = 0.f;
        float minY = 0.f;
        float maxX = 0.f;
        float maxY = 0.f;

        bool Empty() const { return maxX <= minX || maxY <= minY; }
    };

    // The dry part of the shore with the water at `floodDepth`, inset by kDryInsetYd from the arena's edges and the
    // water's edge; empty when shallower than kMinDryDepthYd.
    inline Box DryBox(float floodDepth)
    {
        Box b{ kBackX + Tune::kDryInsetYd, kEastY + Tune::kDryInsetYd,
            XAtDepth(std::max(floodDepth, 0.f)) - Tune::kDryInsetYd, kWestY - Tune::kDryInsetYd };
        if (b.maxX - b.minX < Tune::kMinDryDepthYd)
            return {};
        return b;
    }

    // One axis of SlamSafe: the push moves a player away from him along this axis by at most `push`, so a player on
    // his low side needs `push` of room above `lo`, one on his high side `push` below `hi`; when he stands within
    // `push` of an end, his own coordinate bounds that side (nobody is safe beyond him there).
    inline void SlamSafeAxis(float& lo, float& hi, float boss, float push)
    {
        float const newLo = boss < lo + push ? std::max(boss, lo) : lo + push;
        float const newHi = boss > hi - push ? std::min(boss, hi) : hi - push;
        lo = newLo;
        hi = newHi;
    }

    // GZ8 for the bots ("stand with dry ground behind you"): the part of `dry` from which the Slam's push away from
    // `boss` still ends inside `dry` (per axis, the push's component at most the push). When that leaves less than
    // kMinDryDepthYd on either axis, `dry` as it is (the push is then the healers' to answer).
    inline Box SlamSafe(Box dry, Vec boss, float push)
    {
        if (dry.Empty() || push <= 0.f)
            return dry;
        Box b = dry;
        SlamSafeAxis(b.minX, b.maxX, boss.x, push);
        SlamSafeAxis(b.minY, b.maxY, boss.y, push);
        if (b.maxX - b.minX < Tune::kMinDryDepthYd || b.maxY - b.minY < Tune::kMinDryDepthYd)
            return dry;
        return b;
    }

    // ---- the geyser's throw ----

    struct Throw
    {
        Vec from;           // Unit::KnockbackFrom's point (1 yd behind the player, opposite the throw)
        Vec land;           // where it lands (inside the arena)
        float distance = 0.f;
        float speedXY = 0.f;
        float speedZ = Tune::kThrowSpeedZ;
    };

    float constexpr kGravity = 19.29110527038574f;  // Movement::gravity

    // Unit::KnockbackFrom's horizontal speed for a throw of `distance` yd at `speedZ` (distance = 2 vxy vz / g).
    inline float ThrowSpeedXY(float distance, float speedZ)
    {
        return speedZ > 0.f ? distance * kGravity / (2.f * speedZ) : 0.f;
    }

    // GZ4: thrown kThrowYd toward the arena's center (never off the floor, rule 19), the landing kept
    // kThrowLandInsetYd inside the arena (a shorter throw near the middle). A player on the center goes south.
    inline Throw GeyserThrow(Vec p)
    {
        float dx = kArenaCenter.x - p.x;
        float dy = kArenaCenter.y - p.y;
        float len = std::hypot(dx, dy);
        if (len < 0.5f)
        {
            dx = -1.f;
            dy = 0.f;
            len = 1.f;
        }
        dx /= len;
        dy /= len;
        Vec const want{ p.x + dx * Tune::kThrowYd, p.y + dy * Tune::kThrowYd };
        Throw t;
        t.land = ClampIntoArena(want, Tune::kThrowLandInsetYd);
        t.distance = std::hypot(t.land.x - p.x, t.land.y - p.y);
        float const ux = t.distance > 0.01f ? (t.land.x - p.x) / t.distance : dx;
        float const uy = t.distance > 0.01f ? (t.land.y - p.y) / t.distance : dy;
        t.from = { p.x - ux, p.y - uy };
        t.speedXY = ThrowSpeedXY(t.distance, t.speedZ);
        return t;
    }

    // GZ8: the push's horizontal speed (away from him, kSlamPushYd).
    inline float SlamSpeedXY()
    {
        return ThrowSpeedXY(Tune::kSlamPushYd, Tune::kSlamSpeedZ);
    }

    // GZ12: the drag's end, kUndertowYd north (toward the lake) of the player.
    inline Vec UndertowTo(Vec p)
    {
        return { p.x + Tune::kUndertowYd, p.y };
    }

    // GZ12 (H): who the ebb's Undertow drags: anyone standing in water, but never the Frozen (they stay in their ice,
    // the build's rule for the Slam and the geysers: R-W2-A m3, designer question default "leave in place").
    inline bool UndertowTakes(Wet wet, bool frozen)
    {
        return (wet == Wet::Flood || wet == Wet::Puddle) && !frozen;
    }

    // The family disc's object scale for a radius (`_visuals.py` disc_scale).
    inline float DiscScale(float radiusYd)
    {
        return radiusYd / kDiscQuadRadius;
    }

    // The arena guard's landing for a player brought back from the Deep: kSummonLandYd from him toward the arena's
    // center, kept inside the arena.
    inline Vec SummonLanding(Vec boss)
    {
        float const dx = kArenaCenter.x - boss.x;
        float const dy = kArenaCenter.y - boss.y;
        float const len = std::hypot(dx, dy);
        Vec p = boss;
        if (len > 0.01f)
        {
            float const step = std::min(len, Tune::kSummonLandYd);
            p = { boss.x + dx / len * step, boss.y + dy / len * step };
        }
        return ClampIntoArena(p, Tune::kSummonLandInsetYd);
    }

    // (H) the 30 s Breath's spot: kBreathSpotDepthYd into the shore, his y kept inside the side inset.
    inline Vec BreathSpot(float bossY)
    {
        return { XAtDepth(Tune::kBreathSpotDepthYd),
            std::clamp(bossY, kEastY + Tune::kBreathSpotSideInsetYd, kWestY - Tune::kBreathSpotSideInsetYd) };
    }
}

#endif

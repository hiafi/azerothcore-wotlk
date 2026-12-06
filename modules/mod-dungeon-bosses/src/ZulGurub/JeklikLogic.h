/*
 * mod-dungeon-bosses, Zul'Gurub D1: High Priestess Jeklik (14517), the pure, host-testable part (no engine headers;
 * tests/zg_jeklik_test.cpp). WP-D1 owns this file. Every number of the fight is here (HANDOFF section 3.5 rule 12):
 * health per player, every percent of the reference row, every timer, the counts per player, the lane geometry and
 * the ground phase's cast plan.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priestess Jeklik" (JK1-JK13, rulings 15-30); HANDOFF section
 * 3.7.1, sections 3.5, 3.6, 3.8 and 7 (#3 A ZoneSet fire, #24 A the ground spot, #27 A Snatch rooted with a chain)
 * with section 10. The hard mode (D1H, The low flight, JK14) fights on this boss's AI through JeklikFight.h.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_JEKLIK_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_JEKLIK_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ZgJeklik
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_JEKLIK;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_JEKLIK;
    char constexpr kKey[] = "jeklik";
    // The raid frame is bound in wave 1 (ZulGurubRework.h kSlotWave).
    std::uint32_t constexpr kWave = 1;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`). D1H keeps its own slice and takes the top of the creature range (301404-301409).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsJeklik;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesJeklik;

    // Health per player (HANDOFF section 3.6; SPEC Build spec): 4.46 M at 20 normal, 4.90 M heroic. The hard mode's
    // 320,000 (6.40 M at 20) is used on a hard mode pull with D1H's factory registered (JeklikFight.h).
    std::uint32_t constexpr kHealthPerPlayer = 223000;
    std::uint32_t constexpr kHeroicHealthPerPlayer = 245000;
    std::uint32_t constexpr kHardModeHealthPerPlayer = 320000;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/jeklik.py; the DT test pins every id) -------------------------
    enum Spells : std::uint32_t
    {
        SPELL_SHRIEK_BAR        = 215400,   // JK2 the 2.5 s takeoff bar (not interruptible)
        SPELL_SHRIEK_HIT        = 215401,   // JK2 30% (H 40%) to everyone fighting her, Nature (percent hit)
        SPELL_DEAFENED          = 215402,   // JK2 6 s silence on whoever was casting when it ended
        SPELL_DIVE_HIT          = 215403,   // JK3 the lane's 60% (H 90%): resolve copy, Physical
        SPELL_DIVE_KNOCKDOWN    = 215404,   // JK3 the 2 s knockdown (stun) rider
        SPELL_SONIC_BOOM        = 215405,   // JK4 10% (H 20%) to everyone fighting her, Nature (percent hit)
        SPELL_BOMB_IMPACT       = 215406,   // JK5 30% where the bomb lands: resolve copy, Fire
        SPELL_FIRE_BURN         = 215407,   // JK5 the fire's 20% a second (the ZoneSet): resolve copy, Fire
        SPELL_THROW_FIRE        = 215408,   // JK5 the rider's torch missile at the spot (look only)
        SPELL_FIRE_LOOK         = 215409,   // JK5 the lasting 6 yd fire on a patch stalker (SV 90900)
        SPELL_BLOOD_FEAST       = 215410,   // her percent heals (Blood Leech 1%, eaten bats 1% each, Snatch 0.5%)
        SPELL_GREAT_HEAL        = 215411,   // JK7 4 s cast, 5% of her health, Holy, kickable
        SPELL_MIND_FLAY         = 215412,   // JK8 6 s channel, 15% a second and a slow, Shadow, kickable
        SPELL_SHADOW_WORD_PAIN  = 215413,   // JK9 Magic, 30% over 18 s (5% every 3 s)
        SPELL_SCREAM_BAR        = 215414,   // JK10 the 2 s bar (not interruptible)
        SPELL_SCREAM_FEAR       = 215415,   // JK10 4 s fear, Magic (the Circle's rider)
        SPELL_BLOOD_LEECH       = 215416,   // JK11 40% of tank health on her tank, Shadow (percent hit)
        SPELL_DRAINED           = 215417,   // JK11 healing taken -25% a stack, 30 s
        SPELL_FRENZY            = 215418,   // JK1 the hard enrage: +300% damage done
        SPELL_SNATCH_HOLD       = 215419,   // JK13 (H) rooted under her, 12% a second (Shadow)
        SPELL_SNATCH_CHAIN      = 215420,   // JK13 (H) the blood chain she channels on the held player (look only)
        SPELL_WAKE_BURN         = 215421,   // JK12 (H) the lane's 20% a second (the wake ZoneSet): resolve copy, Fire
        SPELL_WAKE_LOOK         = 215422,   // JK12 (H) the 15 s lane fire on a stalker (SV 90508)
        SPELL_BAT_BURN          = 215423,   // JK5 fire burns bats: 25% of a bat's health a second (percent hit)
        SPELL_DIVE_TRAIL        = 215424,   // JK3 the dive's trail on her (SV 3783, look only)
        SPELL_BAT_EATEN         = 215425,   // JK6 the eaten bat's blood on her (SV 2376, look only)
    };

    inline constexpr std::array<std::uint32_t, 26> kSpells{ {
        SPELL_SHRIEK_BAR, SPELL_SHRIEK_HIT, SPELL_DEAFENED, SPELL_DIVE_HIT, SPELL_DIVE_KNOCKDOWN, SPELL_SONIC_BOOM,
        SPELL_BOMB_IMPACT, SPELL_FIRE_BURN, SPELL_THROW_FIRE, SPELL_FIRE_LOOK, SPELL_BLOOD_FEAST, SPELL_GREAT_HEAL,
        SPELL_MIND_FLAY, SPELL_SHADOW_WORD_PAIN, SPELL_SCREAM_BAR, SPELL_SCREAM_FEAR, SPELL_BLOOD_LEECH,
        SPELL_DRAINED, SPELL_FRENZY, SPELL_SNATCH_HOLD, SPELL_SNATCH_CHAIN, SPELL_WAKE_BURN, SPELL_WAKE_LOOK,
        SPELL_BAT_BURN, SPELL_DIVE_TRAIL, SPELL_BAT_EATEN,
    } };

    // ---- creatures (jeklik.py). Kit units only: the stock Bat Riders 14750 and Bloodseeker Bats 11368 of the bowl
    // stay trash with their own scripts (npc_batrider, SmartAI) -------------------------------------------------------
    enum Creatures : std::uint32_t
    {
        NPC_JEKLIK_RIDER        = 301400,   // Gurubashi Bat Rider (her bombing run; not attackable)
        NPC_JEKLIK_BAT          = 301401,   // Bloodseeker Bat (the pack; 30,000 flat)
        NPC_HIREEK_SHADE        = 301402,   // Hir'eek's shade (H, HM: the crossing lane; not attackable)
        NPC_LIQUID_FIRE         = 301403,   // a fire's look (an invisible stalker wearing SPELL_FIRE_LOOK or WAKE_LOOK)
    };
    // D1H's ids start here (the top of the range).
    std::uint32_t constexpr kFirstHardModeCreature = 301404;

    // ---- looks (apps/dbc-tools source/npcs/zul_gurub/_visuals.py; the DT test pins each) ----------------------------
    std::uint32_t constexpr kDisplayTroll = 15219;          // DISPLAY_JEKLIK_TROLL (her template's model)
    std::uint32_t constexpr kDisplayBatForm = 15191;        // DISPLAY_BAT_FORM (row scale x2: no object scale)
    std::uint32_t constexpr kDisplayShade = 90928;          // DISPLAY_HIREEK_SHADE (alpha 128 copy of the bat)

    // ---- texts (creature_text of 14517: 0-4 stock, untouched; 5-9 this WP's rev; 10 reserved for D1H) ---------------
    enum Texts : std::uint8_t
    {
        SAY_AGGRO               = 0,        // stock "Lord Hir'eek, grant me wings of vengeance!"
        SAY_BOMBING_RUN         = 1,        // stock "I command you to rain fire down upon these invaders!"
        SAY_DEATH               = 2,        // stock "Finally...death! Curse you, Hakkar! Curse you!"
        EMOTE_SHRIEK            = 5,        // raid-wide copy of stock 3 (BroadcastTextId 10370)
        EMOTE_GREAT_HEAL        = 6,        // raid-wide copy of stock 4 (BroadcastTextId 10494)
        EMOTE_DIVE              = 7,        // "%s wheels in the dark and dives!"
        EMOTE_SNATCH            = 8,        // "%s carries $n into the air to feed!"
        EMOTE_FRENZY            = 9,        // "%s is lost to the frenzy!"
        SAY_LOW_FLIGHT          = 10,       // D1H's "Hir'eek... take me!" (D1H's rev inserts the row)
    };

    // ---- the drill and ledger tags (BM ZulGurubDrillTags.h block 210-229: JKn = 209 + n) ----------------------------
    std::uint32_t constexpr kTagShriek = 211;       // JK2 Quiet (= kZgTagShriek)
    std::uint32_t constexpr kTagDive = 212;         // JK3 Line
    std::uint32_t constexpr kTagLiquidFire = 214;   // JK5 the fire ZoneSet and the bomb's impact (= kZgTagLiquidFire)
    std::uint32_t constexpr kTagScream = 219;       // JK10 Circle on her
    std::uint32_t constexpr kTagBurningWake = 221;  // JK12 the wake ZoneSet (= kZgTagBurningWake)
    std::uint32_t constexpr kTagLandGather = 228;   // BR-VJ the gather on her landing spot (normal; a Stack, no hit)

    // ---- places (HANDOFF section 3.8, NAVMESH 1; section 7 #24 A: ZulGurubRework.h kJeklikGroundSpot) ---------------
    struct Point2
    {
        float x = 0.f;
        float y = 0.f;
    };

    // The rider point on her ledge [DB: the stock script's SpawnBatRider].
    inline constexpr ZulGurubRework::Point3 kRiderSpawn{ -12301.689f, -1371.292f, 145.092f, 5.483f };
    // The stock Bat Rider loop over the bowl (59 points, z 139-150) [DB waypoint_data 147500].
    std::uint32_t constexpr kRiderPath = 147500;

    namespace Tune
    {
        // ---- JK1 the cycle ----
        std::uint32_t constexpr kGroundMs = 45000;
        std::uint32_t constexpr kAirMs = 25000;
        std::uint32_t constexpr kHeroicAirMs = 35000;
        // 10 s into the sixth ground phase (5 x 70 s + 10 s): +300% damage (ruling 21). Heroic keeps 6:00 (40 s into
        // its fifth ground phase): the spec names one time. On the cycle's clock (from her first landing).
        std::uint32_t constexpr kHardEnrageMs = 360000;
        float constexpr kFrenzyFactor = 4.f;                // +300%
        // The intro: she flies from her ledge to the ground spot; the cycle's clock starts when she lands.
        float constexpr kIntroSpeedYdPerSec = 8.f;          // 116 yd in about 15 s: the raid walks in under her
        std::uint32_t constexpr kIntroTimeoutMs = 25000;    // landed anyway (a stalled spline): the cap
        // BR-VJ ruling 3: the backstop is the flight's own time plus this (the landing from 6 yd up at kLandSpeed is
        // under a second), at most kIntroTimeoutMs.
        std::uint32_t constexpr kIntroSlackMs = 4000;
        float constexpr kIntroHoverYd = 6.f;                // the intro flight ends this far over the ground spot
        std::uint32_t constexpr kLandTimeoutMs = 6000;
        float constexpr kHoverHeightYd = 18.f;              // above the floor between Dives
        float constexpr kDiveHeightYd = 2.5f;               // a Dive skims the floor
        float constexpr kRepositionSpeed = 30.f;            // yd/s to a lane's start
        float constexpr kDiveSpeed = 45.f;                  // yd/s along the lane (60 yd in 1.3 s)
        float constexpr kLandSpeed = 20.f;

        // ---- JK2 Deafening Shriek ----
        std::uint32_t constexpr kShriekCastMs = 2500;
        float constexpr kShriekPct = 30.f;
        float constexpr kHeroicShriekPct = 40.f;
        std::uint32_t constexpr kDeafenedMs = 6000;

        // ---- JK3 Dive, JK4 Sonic Boom ----
        float constexpr kDiveLengthYd = 60.f;
        float constexpr kDiveWidthYd = 10.f;
        std::uint32_t constexpr kDiveWarnMs = 3000;
        std::uint32_t constexpr kDiveSpacingMs = 7000;
        std::uint32_t constexpr kHeroicDiveSpacingMs = 5000;
        std::uint32_t constexpr kMinDiveSpacingMs = 3000;   // the soft enrage's floor: a marker never overlaps a hit
        std::uint32_t constexpr kFirstDives = 3;            // run 1; +1 a run (soft enrage)
        std::uint32_t constexpr kNormalAirTailMs = 1500;    // the last Sonic Boom lands before she comes down
        std::uint32_t constexpr kHeroicSnatchTailMs = 10000;    // "the last 10 sec of the run for Snatch"
        float constexpr kDivePct = 60.f;
        float constexpr kHeroicDivePct = 90.f;
        std::uint32_t constexpr kKnockdownMs = 2000;
        std::uint32_t constexpr kSonicBoomDelayMs = 1000;
        float constexpr kSonicBoomPct = 10.f;
        float constexpr kHeroicSonicBoomPct = 20.f;
        float constexpr kCrossJitterDeg = 20.f;             // heroic: the second lane at 90 +/- 20 degrees

        // ---- JK5 the bombing run ----
        std::uint32_t constexpr kRidersPerK = 5;            // 2 per 10 players (ruling 20)
        std::uint32_t constexpr kGroundRidersPerK = 10;     // 1 per 10 stays on the ground (ruling 22)
        std::uint32_t constexpr kMaxExtraRiders = 6;        // +1 flat a run (ruling 24), capped (rule 26)
        std::uint32_t constexpr kBombEveryAirMs = 4000;
        std::uint32_t constexpr kBombEveryGroundMs = 8000;  // the ground pace; heroic: every rider (half pace)
        std::uint32_t constexpr kBombWarnMs = 2000;
        float constexpr kBombImpactPct = 30.f;
        float constexpr kFireRadiusYd = 6.f;
        std::uint32_t constexpr kFireLifeMs = 45000;        // heroic (and the hard mode's floor)
        // BR-VJ ruling 3 (normal only): 20 s, under the 25 s air run. A run's first bombs are out before she lands and
        // its last are out 20 s into the 45 s ground phase, so the melee get the second half of every ground phase on
        // a clear floor and no run's fire meets the next run's. The run showed 45 s patches walling the melee off her
        // landing spot through ground phases 2 to 4 (BR-DPS report).
        std::uint32_t constexpr kNormalFireLifeMs = 20000;
        std::uint32_t constexpr kFireTickMs = 1000;
        float constexpr kFirePct = 20.f;
        float constexpr kBatBurnPctOfBat = 25.f;            // of a bat's own maximum health, each second
        // GAP-1 (user ruling 2026-12-03, ruling 2: no patch deals damage without a visible look). At most this many
        // Liquid Fire patches burn at once: the one over it puts out the oldest, its circle and its look together
        // (the hard mode's low flight sets its own, JeklikHardModeLogic.h). Normal and heroic never reach it (peaks
        // 83 and 119 at 40); 150 is about the plateau's worth (18,000 sq yd, 160 patches side by side).
        std::uint32_t constexpr kMaxFirePatches = 150;
        // The fire and wake looks are creatures: past this many the oldest look goes (a safety net only). Above the
        // most patches that can burn (225 in the low flight) plus the wake's looks (at most 50, a heroic Dive run),
        // so no burning patch ever loses its look. Each look plus each ring is one creature: 240 looks and the
        // map's 300 rings (BM ZoneSetMarkerBudget.Maps 309:300) peak at about 480 together, under BM-M1's 512.
        std::uint32_t constexpr kMaxFireLooks = 240;
        // The heroic Dive run's live wake: up to 5 strikes in 15 s, 2 lanes of 13 circles (5 looks) each.
        std::uint32_t constexpr kMaxWakeCircles = 130;
        std::uint32_t constexpr kMaxWakeLooks = 50;
        // mod-boss-mechanics' ring budget for map 309 (conf BossMechanics.Telegraph.ZoneSetMarkerBudget.Maps).
        std::uint32_t constexpr kMapRingBudget = 300;
        std::uint32_t constexpr kRiderLeaveMs = 8000;       // a released rider flies to the ledge and despawns
        // BR-VJ ruling 3 (normal only): the raid gathers on the tank she will land on for the air run's last
        // seconds, once the last Dive's Sonic Boom is down (a gather never meets a Dive lane), until she lands.
        float constexpr kLandGatherYd = 10.f;
        std::uint32_t constexpr kLandGatherLeadMs = 6000;   // at most this long before the run's end
        // The Stack's window runs past the run's end by this: past the landing's backstop (kLandTimeoutMs), so the
        // landing always cancels it before it would judge anyone (a gather posts no MissedStack).
        std::uint32_t constexpr kLandGatherLandMs = 7000;

        // ---- JK6 the bat pack ----
        std::uint32_t constexpr kBatsPerK = 2;              // 1 per 2 players
        // Flat (the count scales). GAP-1 (rule 20 B): the spec's 30,000 (300,000 at 20) took the bots (about 3,267
        // a second on adds) 92 s against the 22.5 s air run; 6,000 (60,000) is 18.4 s, heroic 8,000 (80,000) 24.5 s
        // of the 32.5 s run less a Snatch (about 6 s on her).
        std::uint32_t constexpr kBatHealth = 6000;
        std::uint32_t constexpr kHeroicBatHealth = 8000;
        float constexpr kBatHealPct = 1.f;                  // each bat she eats
        float constexpr kBatEatYd = 5.f;
        std::uint32_t constexpr kBatEatTimeoutMs = 5000;
        float constexpr kBatSpawnRingYd = 20.f;
        float constexpr kBatSpawnHeightYd = 14.f;
        // A ring point whose floor lies more than this off the floor under her (inside the bowl's hill) spawns its
        // bat over her instead (rule 19; R-PRI-A n6).
        float constexpr kBatRingFloorDzYd = 6.f;

        // ---- the ground kit (ms into the ground phase) ----
        std::uint32_t constexpr kGreatHealCastMs = 4000;
        float constexpr kGreatHealPct = 5.f;
        std::uint32_t constexpr kFlayMs = 6000;
        float constexpr kFlayPct = 15.f;                    // a second
        float constexpr kFlayRangeYd = 40.f;
        std::uint32_t constexpr kPainMs = 18000;
        std::uint32_t constexpr kPainTickMs = 3000;
        float constexpr kPainTickPct = 5.f;                 // 30% over 18 s
        std::uint32_t constexpr kPainPerFive = 2;           // 2 per 5 players (ruling 19)
        std::uint32_t constexpr kScreamCastMs = 2000;
        float constexpr kScreamRadiusYd = 10.f;
        std::uint32_t constexpr kFearMs = 4000;
        float constexpr kLeechTankPct = 40.f;               // of reference tank health
        float constexpr kLeechHealPct = 1.f;
        std::uint32_t constexpr kDrainedMs = 30000;
        std::int32_t constexpr kDrainedPctPerStack = 25;
        std::uint32_t constexpr kDrainedSwapStacks = 2;
        std::uint32_t constexpr kDrainedMaxStacks = 3;      // -75%: a fourth would stop all healing (rule 26)
        std::uint32_t constexpr kCastRetryMs = 250;

        // ---- JK12 Burning Wake (H) ----
        std::uint32_t constexpr kWakeMs = 15000;
        float constexpr kWakeRadiusYd = 5.f;                // the lane's half width
        float constexpr kWakeSpacingYd = 5.f;
        float constexpr kWakeLookSpacingYd = 15.f;
        float constexpr kWakePct = 20.f;                    // "at the Liquid Fire rate"

        // ---- JK13 Snatch (H) ----
        std::uint32_t constexpr kSnatchMaxMs = 10000;
        float constexpr kSnatchPct = 12.f;                  // a second, to the held player
        float constexpr kSnatchHealPct = 0.5f;              // a second, to her
        float constexpr kSnatchDropPct = 1.5f;              // of her health taken: she drops them
        float constexpr kSnatchHoverYd = 3.f;
        std::uint32_t constexpr kSnatchAfterDiveMs = 1000;  // after the last Dive's Sonic Boom

        // ---- the room (rule 14: picks and raid hits skip players outside it) ----
        float constexpr kRoomRadiusYd = 135.f;              // from the ground spot: the bowl is 245 by 124
        // The leash (the kit's LeashPreset): a circle round the ground spot over the bowl's floor band.
        float constexpr kArenaRadiusYd = 125.f;
        float constexpr kArenaZMin = 120.f;
        float constexpr kArenaZMax = 160.f;
        std::uint32_t constexpr kLeashGraceMs = 3000;
        std::uint32_t constexpr kLeashNoTargetMs = 15000;
    }

    // ---- counts (HANDOFF section 3.6: round half up, minimum 1, on the clamped held count) --------------------------

    // The frame's Targets(k) (DungeonKitRaidLogic.h), restated for the host test.
    inline std::uint32_t PerK(std::uint32_t clamped, std::uint32_t k)
    {
        if (!k)
            return 1;
        std::uint32_t const n = (clamped + k / 2) / k;
        return std::max<std::uint32_t>(1, n);
    }

    // The flat extra rider of run `run` (1-based): run 1 none, then one more a run, capped.
    inline std::uint32_t ExtraRiders(std::uint32_t run)
    {
        return run <= 1 ? 0 : std::min(run - 1, Tune::kMaxExtraRiders);
    }

    // The riders of an air phase: 2 per 10 (`perFive` = Targets(5)) plus the run's flat extra (ruling 24).
    inline std::uint32_t AirRiders(std::uint32_t perFive, std::uint32_t run)
    {
        return perFive + ExtraRiders(run);
    }

    // The riders that stay for the ground phase: 1 per 10 (normal), every one (heroic: "the sky never empties").
    inline std::uint32_t GroundRiders(std::uint32_t perTen, std::uint32_t airRiders, bool heroic)
    {
        return heroic ? airRiders : std::min(perTen, airRiders);
    }

    // Shadow Word: Pain's carriers: 2 per 5 players.
    inline std::uint32_t PainTargets(std::uint32_t perFive)
    {
        return Tune::kPainPerFive * perFive;
    }

    // JK6: a bat's flat health.
    inline std::uint32_t BatHealth(bool heroic)
    {
        return heroic ? Tune::kHeroicBatHealth : Tune::kBatHealth;
    }

    // JK5: how many of the oldest patches go out before a new one lands, `live` burning under a cap of `cap`.
    inline std::uint32_t FirePatchesToBurn(std::uint32_t live, std::uint32_t cap)
    {
        if (!cap)
            return live;
        return live >= cap ? live - cap + 1 : 0;
    }

    inline std::uint32_t AirMs(bool heroic)
    {
        return heroic ? Tune::kHeroicAirMs : Tune::kAirMs;
    }

    // JK5: a Liquid Fire patch's life (BR-VJ ruling 3: shorter on normal; heroic keeps 45 s).
    inline std::uint32_t FireLifeFor(bool heroic)
    {
        return heroic ? Tune::kFireLifeMs : Tune::kNormalFireLifeMs;
    }

    // JK1: the intro flight's time at kIntroSpeedYdPerSec over `distYd` (BR-VJ ruling 3).
    inline std::uint32_t IntroFlightMs(float distYd)
    {
        if (distYd <= 0.f)
            return 0;
        return std::uint32_t(distYd / Tune::kIntroSpeedYdPerSec * 1000.f);
    }

    // ...and the backstop: the flight plus kIntroSlackMs, at most kIntroTimeoutMs.
    inline std::uint32_t IntroTimeoutFor(float distYd)
    {
        return std::min(Tune::kIntroTimeoutMs, IntroFlightMs(distYd) + Tune::kIntroSlackMs);
    }

    // BR-VJ ruling 3: when the landing gather opens, in ms into the air run: kLandGatherLeadMs before the run's end,
    // never before the last Dive's Sonic Boom has landed (`lastBoomMs`, on the run's clock), never after the run's end.
    // The caller opens it on normal only.
    inline std::uint32_t LandGatherAt(std::uint32_t airMs, std::uint32_t lastBoomMs)
    {
        std::uint32_t const lead = airMs > Tune::kLandGatherLeadMs ? airMs - Tune::kLandGatherLeadMs : 0;
        return std::min(airMs, std::max(lead, lastBoomMs));
    }

    inline float Pct(bool heroic, float normal, float heroicPct)
    {
        return heroic ? heroicPct : normal;
    }

    // ---- JK3 the Dives of one run ---------------------------------------------------------------------------------
    // The first strike lands a warning after the Shriek's end; the last strike lands by the run's tail (normal: room
    // for the Sonic Boom before she lands; heroic: the last 10 s are Snatch's). The spacing is the spec's (7 s, H 5 s)
    // unless the run's count needs it tighter (designer question 1: SPEC's run 3 has 5 Dives 7 s apart in a 25 s
    // run); never below kMinDiveSpacingMs, which caps the count (rule 26).
    struct DivePlan
    {
        std::uint32_t count = 0;
        std::uint32_t firstStrikeMs = 0;    // ms after the air phase starts (the Shriek's first ms)
        std::uint32_t spacingMs = 0;

        std::uint32_t StrikeAt(std::uint32_t i) const { return firstStrikeMs + i * spacingMs; }
        std::uint32_t MarkAt(std::uint32_t i) const { return StrikeAt(i) - Tune::kDiveWarnMs; }
        std::uint32_t LastStrike() const { return count ? StrikeAt(count - 1) : firstStrikeMs; }
    };

    inline DivePlan PlanDives(std::uint32_t run, bool heroic)
    {
        DivePlan plan;
        plan.firstStrikeMs = Tune::kShriekCastMs + Tune::kDiveWarnMs;
        std::uint32_t const tail = heroic ? Tune::kHeroicSnatchTailMs : Tune::kNormalAirTailMs;
        std::uint32_t const deadline = AirMs(heroic) - tail;
        std::uint32_t const span = deadline > plan.firstStrikeMs ? deadline - plan.firstStrikeMs : 0;
        std::uint32_t const nominal = heroic ? Tune::kHeroicDiveSpacingMs : Tune::kDiveSpacingMs;
        std::uint32_t const want = Tune::kFirstDives + (run > 1 ? run - 1 : 0);
        std::uint32_t const fit = 1 + span / Tune::kMinDiveSpacingMs;
        plan.count = std::max<std::uint32_t>(1, std::min(want, fit));
        if (plan.count <= 1)
            plan.spacingMs = nominal;
        else
            plan.spacingMs = std::max(Tune::kMinDiveSpacingMs, std::min(nominal, span / (plan.count - 1)));
        return plan;
    }

    // ---- lanes (JK3, JK12) ----------------------------------------------------------------------------------------
    struct Lane
    {
        Point2 from;
        Point2 to;
        float bearing = 0.f;
    };

    // A lane of `length` centered on `p`, along `bearing` (radians).
    inline Lane LaneThrough(Point2 p, float bearing, float length)
    {
        float const h = length / 2.f;
        float const c = std::cos(bearing);
        float const s = std::sin(bearing);
        return Lane{ { p.x - h * c, p.y - h * s }, { p.x + h * c, p.y + h * s }, bearing };
    }

    // A lane of `length` from `from` toward `toward` (the hard mode's 20 yd Dive from where she is).
    inline Lane LaneToward(Point2 from, Point2 toward, float length)
    {
        float const dx = toward.x - from.x;
        float const dy = toward.y - from.y;
        float const bearing = (dx == 0.f && dy == 0.f) ? 0.f : std::atan2(dy, dx);
        return Lane{ from, { from.x + length * std::cos(bearing), from.y + length * std::sin(bearing) }, bearing };
    }

    // The crossing lane's bearing (heroic): a quarter turn from the first, `jitter` in [-1, 1] of kCrossJitterDeg.
    inline float CrossingBearing(float bearing, float jitter)
    {
        float constexpr kPi = 3.14159265358979323846f;
        float const j = std::max(-1.f, std::min(1.f, jitter)) * Tune::kCrossJitterDeg * kPi / 180.f;
        return bearing + kPi / 2.f + j;
    }

    inline float LaneLength(Lane const& lane)
    {
        return std::hypot(lane.to.x - lane.from.x, lane.to.y - lane.from.y);
    }

    // Points along a lane, at most `spacing` apart, both ends included (JK12's circles and looks).
    inline std::vector<Point2> PointsAlong(Lane const& lane, float spacing)
    {
        std::vector<Point2> out;
        float const len = LaneLength(lane);
        std::uint32_t const steps = spacing > 0.f ? std::uint32_t(std::ceil(len / spacing)) : 0;
        for (std::uint32_t i = 0; i <= steps; ++i)
        {
            float const t = steps ? float(i) / float(steps) : 0.f;
            out.push_back({ lane.from.x + (lane.to.x - lane.from.x) * t, lane.from.y + (lane.to.y - lane.from.y) * t });
        }
        return out;
    }

    // Is `p` inside the lane (a `width` wide band between its ends)?
    inline bool InLane(Lane const& lane, Point2 p, float width)
    {
        float const dx = lane.to.x - lane.from.x;
        float const dy = lane.to.y - lane.from.y;
        float const len2 = dx * dx + dy * dy;
        if (len2 <= 0.f)
            return false;
        float const t = ((p.x - lane.from.x) * dx + (p.y - lane.from.y) * dy) / len2;
        if (t < 0.f || t > 1.f)
            return false;
        float const cx = lane.from.x + t * dx - p.x;
        float const cy = lane.from.y + t * dy - p.y;
        return cx * cx + cy * cy <= (width / 2.f) * (width / 2.f);
    }

    // ---- heals and drops ----------------------------------------------------------------------------------------
    // `pct` of `maxHealth`, rounded down (rule 26), at least 1 for a positive percent.
    inline std::uint32_t PctOf(std::uint64_t maxHealth, float pct)
    {
        if (pct <= 0.f || !maxHealth)
            return 0;
        std::uint64_t const v = std::uint64_t(double(maxHealth) * double(pct) / 100.0);
        return std::uint32_t(std::max<std::uint64_t>(1, std::min<std::uint64_t>(v, 0xFFFFFFFFull)));
    }

    // JK13: she drops the held player once she has taken `dropPct` of her maximum health since she took them (0: never,
    // the hard mode's last phase).
    inline bool SnatchDrops(std::uint64_t taken, std::uint64_t maxHealth, float dropPct)
    {
        return dropPct > 0.f && taken >= PctOf(maxHealth, dropPct);
    }

    // The frenzy multiplies her own percents (the custom hits ignore caster modifiers, rule 2).
    inline float Frenzied(float pct, bool frenzy)
    {
        return frenzy ? pct * Tune::kFrenzyFactor : pct;
    }

    // ---- the ground phase's casts (JK7-JK11; rule 30's "when do these beats meet") --------------------------------
    enum class GroundCast : std::uint8_t
    {
        Pain,           // instant debuffs (no slot)
        Leech,          // instant on the tank (no slot)
        Flay,           // a 6 s channel (the slot)
        GreatHeal,      // a 4 s cast (the slot)
        Scream,         // a 2 s bar (the slot)
    };

    struct GroundBeat
    {
        std::uint32_t atMs = 0;
        GroundCast cast = GroundCast::Pain;
    };

    // The spec's times (JK7-JK11), in order. Blood Leech is every 15 s from 8 s (the spec says "every 15 sec": the
    // offset keeps it off the Pain and cast beats and gives three a phase).
    inline constexpr std::array<GroundBeat, 11> kGroundBeats{ {
        { 3000, GroundCast::Pain },
        { 5000, GroundCast::Flay },
        { 8000, GroundCast::Leech },
        { 12000, GroundCast::GreatHeal },
        { 18000, GroundCast::Pain },
        { 22000, GroundCast::Scream },
        { 23000, GroundCast::Leech },
        { 27000, GroundCast::Flay },
        { 32000, GroundCast::GreatHeal },
        { 33000, GroundCast::Pain },
        { 38000, GroundCast::Leech },
    } };

    inline bool UsesCastSlot(GroundCast c)
    {
        return c == GroundCast::Flay || c == GroundCast::GreatHeal || c == GroundCast::Scream;
    }

    inline std::uint32_t CastMs(GroundCast c)
    {
        switch (c)
        {
            case GroundCast::Flay:
                return Tune::kFlayMs;
            case GroundCast::GreatHeal:
                return Tune::kGreatHealCastMs;
            case GroundCast::Scream:
                return Tune::kScreamCastMs;
            default:
                return 0;
        }
    }

    inline char const* GroundCastName(GroundCast c)
    {
        switch (c)
        {
            case GroundCast::Pain:
                return "pain";
            case GroundCast::Leech:
                return "leech";
            case GroundCast::Flay:
                return "flay";
            case GroundCast::GreatHeal:
                return "great-heal";
            case GroundCast::Scream:
                return "scream";
        }
        return "?";
    }

    // The slot casts slip behind a cast still running (never two at once, rule 23); a cast that would still run at the
    // Shriek (the phase's end) is skipped. Each beat's start with nothing kicked (kSkipped: not cast).
    std::uint32_t constexpr kSkipped = 0xFFFFFFFFu;

    inline std::array<std::uint32_t, kGroundBeats.size()> PlanGroundCasts(std::uint32_t phaseMs = Tune::kGroundMs)
    {
        std::array<std::uint32_t, kGroundBeats.size()> out{};
        std::uint32_t busyUntil = 0;
        for (std::size_t i = 0; i < kGroundBeats.size(); ++i)
        {
            GroundBeat const& b = kGroundBeats[i];
            if (!UsesCastSlot(b.cast))
            {
                out[i] = b.atMs;
                continue;
            }
            std::uint32_t const start = std::max(b.atMs, busyUntil);
            if (start + CastMs(b.cast) > phaseMs)
            {
                out[i] = kSkipped;
                continue;
            }
            out[i] = start;
            busyUntil = start + CastMs(b.cast);
        }
        return out;
    }

    // A slot cast due at `dueMs` that cannot start before `nowMs` still fits when it ends before the phase does.
    inline bool CastStillFits(std::uint32_t nowMs, GroundCast c, std::uint32_t phaseMs = Tune::kGroundMs)
    {
        return nowMs + CastMs(c) <= phaseMs;
    }

    // Drained after `stacks` (rule 26: the cap keeps healing taken above -100%).
    inline std::int32_t DrainedHealingPct(std::uint32_t stacks)
    {
        return -Tune::kDrainedPctPerStack * std::int32_t(std::min(stacks, Tune::kDrainedMaxStacks));
    }
}

#endif

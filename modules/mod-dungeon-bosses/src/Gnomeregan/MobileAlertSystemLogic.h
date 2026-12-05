/*
 * mod-dungeon-bosses, Gnomeregan D4: the Mobile Alert System (301110), the pure, host-testable part (no engine
 * headers): spell ids, texts, registry tags, the build spec's numbers (`namespace Tune`, section 3.5 rule 24), the
 * timeline rules, the fight's floor (the hall within 30 yd of him, section 7 #21 A), the adds' entry spot in the door
 * corridor, and the pure half of the LightsMachine (GnomereganMachines.h): the light plans of the Sweep and Turning
 * modes, the speed after Spotted, the reversal roll. Tested by tests/gnomer_alert_test.cpp. Health is
 * GnomereganRework.h Health::kAlertSystem / kSecurityAssistant / kSecurityDefender; the spot and the hall polygon are
 * GnomereganRework.h (section 3.8, ruling 66).
 *
 * Build spec: SP 1008-1224 (MA1-MA10, Build spec 1167), rulings 25-30, 66, 67; handoff section 3.5 row D4, 3.6, 3.8,
 * 3.9 row 6, section 7 #15 A, #16 B, #21 A, #22 A, #36-#38 A, section 10.
 */

#ifndef MOD_DUNGEON_BOSSES_GNOMER_MOBILE_ALERT_SYSTEM_LOGIC_H
#define MOD_DUNGEON_BOSSES_GNOMER_MOBILE_ALERT_SYSTEM_LOGIC_H

#include "GnomereganRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace GnomerAlert
{
    using DungeonKit::BearingTo;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (GnomereganRework.h; ids.yaml reservation `gnomeregan`).
    inline constexpr GnomereganRework::IdSlice kSpellSlice = GnomereganRework::kSpellsAlertSystem;

    // apps/dbc-tools source/npcs/gnomeregan/mobile_alert_system.py declares each (lib/test_gnomeregan_alert.py pins
    // the offsets). 214429-214459 spare.
    enum AlertSpells : std::uint32_t
    {
        SPELL_MA_SPOTTED        = kSpellSlice.first + 0,    // MA3 Spotted: resolve copy (Arcane), the registry's hit
        SPELL_MA_ALARM          = kSpellSlice.first + 1,    // MA8 Alarm: resolve copy (Nature), the pulse's hit
        SPELL_MA_ALARM_LOOK     = kSpellSlice.first + 2,    // MA8 the pulse's ring and loop sound on him (look only)
        SPELL_MA_LOCK_ON        = kSpellSlice.first + 3,    // MA1 the lock-on light pillar on the target (5 s aura)
        SPELL_MA_SPOTTED_BEAM   = kSpellSlice.first + 4,    // MA3 the red beam from him to the Spotted (look only)
        SPELL_MA_SELF_DESTRUCT  = kSpellSlice.first + 5,    // MA7 heroic: the clock aura on him (120 s)
        SPELL_MA_BLAST_LOOK     = kSpellSlice.first + 6,    // MA7 heroic: the blast at zero (look only)
        SPELL_MA_NET            = kSpellSlice.first + 7,    // MA9 heroic: the Assistant's Net (12024 at 3 s)
        SPELL_MA_NETTING        = kSpellSlice.first + 8,    // MA9 heroic: on the Assistant while its net holds
    };
    static_assert(SPELL_MA_NETTING <= kSpellSlice.last);

    // Stock spells the Defender casts by id (rule 16: the spec keeps them as they are, so no copy).
    std::uint32_t constexpr kSpellStockShoot = 6660;
    std::uint32_t constexpr kSpellStockMultiShot = 14443;

    // creature_text 301110 (rev_mobile_alert_system_gnomeregan.sql), 0-based as SP prints them (rule 35); line 8 is
    // section 7 #21 A's "the cameras" emote (not in SP's table: designer question).
    enum AlertTexts : std::uint8_t
    {
        YELL_MA_ALARM           = 0,    // "Warning! Warning! Intruder alert! Intruder alert!" (7849's, sound 5805)
        EMOTE_MA_LOCK_ON        = 1,    // MA1, names the target
        EMOTE_MA_SPOTTED        = 2,    // MA3, names the player
        EMOTE_MA_REVERSE        = 3,    // MA4 heroic
        YELL_MA_SELF_DESTRUCT   = 4,    // MA7 heroic, on the pull (7897's line)
        YELL_MA_TWENTY          = 5,    // MA7 heroic, at 20 s left (7897's line)
        EMOTE_MA_SKIPS_AHEAD    = 6,    // MA7 heroic, on a Spotted
        YELL_MA_CANCELED        = 7,    // MA10, at death
        EMOTE_MA_CAMERAS        = 8,    // section 7 #21 A: Spotted past 30 yd, names the player
    };

    // Registry tags: mod-boss-mechanics MechanicDrill.h's gnomeregan-shapes row 6 (kGnTagSearchlight 50, kGnTagLights
    // 52, kGnTagCameras 54; the swept floor one past each: LightsFloorTag). LESSONS A.3 #4: kept equal by hand, diffed
    // at WP close (the report).
    enum AlertTags : std::uint32_t
    {
        TAG_MA_SEARCHLIGHT          = 50,
        TAG_MA_SEARCHLIGHT_FLOOR    = 51,
        TAG_MA_LIGHTS               = 52,
        TAG_MA_LIGHTS_FLOOR         = 53,
        TAG_MA_CAMERAS              = 54,
    };

    constexpr std::uint32_t LightTag(bool heroic) { return heroic ? TAG_MA_LIGHTS : TAG_MA_SEARCHLIGHT; }
    constexpr std::uint32_t FloorTag(std::uint32_t lightTag) { return lightTag + 1; }

    // ----------------------------------------------------------------------------------------------------------------
    // The build spec's numbers (SP "Build spec", "Heroic", "Tuning starting points"; section 7 #21 A, #37 A)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // MA1 Searchlight (normal): a lock-on at a random player within the light's reach, the tank included.
        inline constexpr std::uint32_t kSearchFirstMs = 8000;               // SP "8 s (guess)" (section 7 #37 A)
        inline constexpr std::uint32_t kSearchEveryMs = 10000;
        inline constexpr std::uint32_t kSearchRetryMs = 1000;               // nobody to pick, or a sweep still runs
        inline constexpr float kSearchConeDeg = 40.f;
        inline constexpr float kSearchSweepDeg = 60.f;                      // clockwise
        inline constexpr std::uint32_t kSearchDimMs = 2000;                 // the dim cone points at them
        inline constexpr std::uint32_t kSearchSweepMs = 3000;
        // MA2 Lights (heroic): two opposite cones, always on.
        inline constexpr std::uint32_t kLightsCount = 2;
        inline constexpr float kLightsConeDeg = 30.f;
        inline constexpr float kLightsDegPerSec = 12.f;
        inline constexpr std::uint32_t kLightsDarkMs = 3000;                // SP "after 3 sec (guess)": a dim warning
        inline constexpr float kLightsSpeedUpPct = 10.f;                    // per Spotted, no cap
        // GN2 fix A / RF8: light 0 starts at his spawn facing + this (335 and 155 degrees), across the hall's band
        // (AlertLightsStartBearing).
        inline constexpr float kLightsStartOffsetDeg = 116.f;
        // GN2-7 fix A (user 2026-12-04; RF9): the bots' look-ahead (not drawn) keeps KT-G's 3 s every 0.5 s through
        // the cameras' grace, then covers the next 5.5 s every 3 s, so a bot takes one longer step about every 3 s
        // instead of a 1-3 yd one every 1-2 s. A bot that stood just outside the last sector gets the window less the
        // step (2.5 s, KT-G's own) before the cone can reach it; 5.5 s keeps a clean spot within the solver's 20 yd
        // reach of every newly covered spot on the 28 yd floor at every refresh (RF9; 7 s did not). After light
        // Spotteds the window shrinks to hold its swept angle (DungeonKit::ScaledLookAhead).
        inline constexpr std::uint32_t kLightsLateLookAheadMs = 5500;
        inline constexpr std::uint32_t kLightsLateLookAheadStepMs = 3000;
        // STAGE-HEROIC-11 fix A (user 2026-12-04): the bots' look-ahead sectors (heroic, both windows) reach 60 yd,
        // past the hall, while the lit cones keep the 30 yd reach. With 30 yd sectors, a bot 20-28 yd out that a
        // fresh sector covered deeper than asin((30 - r) / r) (25 degrees at 21 yd) had the tip as its nearest edge,
        // so BM's start-hazard rule refused every way back in and the Fallback took the tip, past the cameras' line
        // (tr-20261204-214107-1). The side is nearest on the whole 28 yd floor once L >= 28 x (1 + sin 45 degrees),
        // 47.8 yd (the reversal's sector; a 36 degree step needs 44.5).
        inline constexpr float kLightsLookAheadReachYd = 60.f;
        // MA4 Reverse sweep (heroic).
        inline constexpr std::uint32_t kReverseMinMs = 15000;
        inline constexpr std::uint32_t kReverseMaxMs = 25000;
        inline constexpr std::uint32_t kReverseStopMs = 2000;
        // The light's reach (section 7 #21 A) and the bots' floor inside it.
        inline constexpr float kLightReachYd = GnomereganRework::kAlertLightReachYd;   // 30
        inline constexpr float kBotFloorYd = 28.f;                          // 2 yd inside the cameras' line
        // MA3 Spotted: per player at most once per 3 s (section 7 #37 A), players only.
        inline constexpr std::uint32_t kSpottedLatchMs = 3000;
        inline constexpr NH<float> kSpottedPct{ 20.f, 50.f };               // the tank row on the tank
        inline constexpr std::uint32_t kSpottedClockMs = 5000;              // heroic: off the Self-destruct
        // Section 7 #21 A: a player in combat with him past the light's reach is Spotted (the cameras), judged twice
        // a second through the same latch.
        inline constexpr std::uint32_t kCameraEveryMs = 500;
        // HEROIC-1 (amends #21 A, user ruling 2026-12-02): no camera Spotted in the first 5 s of the pull (the
        // walk-in), and only for a player past the reach this long in a row, warned the whole time (the lock-on
        // pillar and line 1; at most one line a player per kCameraWarnLineEveryMs). Heroic: a camera Spotted costs
        // the hit and the Response Team only, never the clock or the lights' speed (ruling 29 keeps the cones').
        inline constexpr std::uint32_t kCameraGraceMs = 5000;
        inline constexpr std::uint32_t kCameraHoldMs = 2000;
        inline constexpr std::uint32_t kCameraWarnLineEveryMs = 3000;
        // STAGE-HEROIC-11 fix F (user ruling 2026-12-04, amends MA3 and MA5): one Response Team per camera excursion,
        // not per camera Spotted. An excursion opens at a player's first camera Spotted and lasts while the cameras
        // keep seeing them; it ends once they have gone a full spot period (the 3 s latch) unseen by the cameras.
        // Further camera Spotteds in it still hit (and log); only the team is skipped. The lights' Spotteds keep
        // one team each.
        inline constexpr std::uint32_t kCameraExcursionEndMs = kSpottedLatchMs;
        // MA5 Response Team: from the door corridor 3 s after a Spotted, starting on that player.
        inline constexpr std::uint32_t kResponseDelayMs = 3000;
        inline constexpr std::uint32_t kDefenderCapNormal = 4;              // heroic: no cap (rule 23)
        // MA6 Patrol: two Security Assistants from the door corridor, whatever the group does; they take the tank.
        inline constexpr NH<std::uint32_t> kPatrolEveryMs{ 30000, 20000 };  // the first after one period
        inline constexpr std::uint32_t kPatrolSize = 2;
        // MA8 Alarm pulse: every player in his fight, the tank included (tank row).
        inline constexpr std::uint32_t kAlarmFirstMs = 5000;
        inline constexpr std::uint32_t kAlarmEveryMs = 5000;
        inline constexpr NH<float> kAlarmPct{ 5.f, 8.f };
        // MA7 Self-destruct (heroic): the enrage. "Kills everyone in the hall" = everyone in combat with him and
        // anyone on the hall floor (section 7 #21 A).
        inline constexpr std::uint32_t kSelfDestructMs = 120000;
        inline constexpr std::uint32_t kSelfDestructWarnMs = 20000;         // line 5 (the stock "t-minus 20")
        inline constexpr std::uint32_t kClockReassertMs = 1000;             // the aura's duration follows the clock
        // MA9 Net (the heroic Assistant): a 3 s root on a random player in reach (20 yd, the stock range).
        inline constexpr std::uint32_t kNetFirstMs = 6000;                  // SP "6 s (guess)"
        inline constexpr std::uint32_t kNetEveryMs = 12000;                 // SP "12 s (guess)"
        inline constexpr std::uint32_t kNetMs = 3000;
        inline constexpr float kNetRangeYd = 20.f;
        inline constexpr std::uint32_t kNetRetryMs = 1000;
        // The Security Defender: the stock 6223 SmartAI's Shoot and Multi-Shot cadence.
        inline constexpr std::uint32_t kShootFirstMinMs = 500;
        inline constexpr std::uint32_t kShootFirstMaxMs = 1000;
        inline constexpr std::uint32_t kShootEveryMinMs = 2000;
        inline constexpr std::uint32_t kShootEveryMaxMs = 2500;
        inline constexpr std::uint32_t kMultiShotFirstMinMs = 5000;
        inline constexpr std::uint32_t kMultiShotFirstMaxMs = 12000;
        inline constexpr std::uint32_t kMultiShotEveryMinMs = 9000;
        inline constexpr std::uint32_t kMultiShotEveryMaxMs = 18000;
        inline constexpr float kDefenderRangeYd = 20.f;                     // AttackStartCaster distance
        // The walk in (LESSONS RB-31): an add that makes no progress toward its target for 15 s is put beside him.
        inline constexpr std::uint32_t kStuckCheckMs = 1000;
        inline constexpr std::uint32_t kStuckMs = 15000;
        inline constexpr float kStuckMoveYd = 1.f;
        inline constexpr float kStuckNearYd = 6.f;                          // in reach of its target: never stuck

        // The bots' boss data (SP "Boss data"): kill order Defender, Assistant, the boss; heroic: a netting Assistant
        // first. Ranged and healers hold an 11 to 16 yd band round him (SP Roles: "15 yd or closer"), well inside the
        // cameras' 30 yd, and past a hunter's Auto Shot too-close line (R-1-B m1: 5 yd minimum range + his reach +
        // a player's reach + 4/3, Spell::CheckRange; his reach is 0.8 x scale 3, creature_model_info 6888 and
        // mobile_alert_system.py ALERT_SCALE; both stand on the hall floor).
        inline constexpr std::int8_t kNettingPriority = 3;
        inline constexpr std::int8_t kDefenderPriority = 2;
        inline constexpr std::int8_t kAssistantPriority = 1;
        inline constexpr float kCombatReachYd = 2.4f;
        inline constexpr float kHunterTooCloseYd = 5.f + kCombatReachYd + 1.5f + 4.f / 3.f;    // 10.23
        inline constexpr float kBandMinYd = 11.f;
        inline constexpr float kBandMaxYd = 16.f;

        // Section 3.5 rule 24 (SYS 4): no hit under a 1.5 s warning on normal.
        static_assert(kSearchDimMs >= GnomereganRework::kWarningFloorMs);
        static_assert(kLightsDarkMs >= GnomereganRework::kWarningFloorMs);
        static_assert(kReverseStopMs >= GnomereganRework::kWarningFloorMs);
        // RB-29 drill hygiene: a cadence of at least the warning plus 0.5 s; one sweep ends before the next lock-on.
        static_assert(kSearchEveryMs >= kSearchDimMs + kSearchSweepMs + 500);
        static_assert(kReverseMinMs >= kReverseStopMs + 500);
        static_assert(kReverseMinMs <= kReverseMaxMs);
        static_assert(kSpottedLatchMs >= kCameraEveryMs);
        static_assert(kCameraHoldMs >= GnomereganRework::kWarningFloorMs);
        static_assert(kCameraHoldMs >= kCameraEveryMs);
        static_assert(kBotFloorYd < kLightReachYd);
        static_assert(kBandMaxYd < kBotFloorYd);
        static_assert(kBandMinYd > kHunterTooCloseYd, "the band starts past the hunters' too-close line");
        static_assert(kBandMinYd < kBandMaxYd);
        static_assert(kLightsLateLookAheadStepMs > 0 && kLightsLateLookAheadStepMs < kLightsLateLookAheadMs);
        static_assert(kLightsLookAheadReachYd >= kBotFloorYd * 1.7072f, "28 x (1 + sin 45): the side beats the tip");
        static_assert(kLightsLookAheadReachYd > kLightReachYd);
        static_assert(kCameraExcursionEndMs > kCameraEveryMs, "an excursion outlives one missed camera judge");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Values the build spec leaves open (switch constants; the report lists each as a designer question)
    // ----------------------------------------------------------------------------------------------------------------
    // Spotted applies Weakened on normal only: SP's Penalty column says "N Weakened" and heroic's "costs everything"
    // line lists no Weakened.
    inline constexpr NH<bool> kSpottedWeakened{ true, false };
    // Line 0 (the stock alarm) is yelled at the pull and with every patrol (the stock yelled it every 10 s).
    inline constexpr bool kAlarmYellWithPatrol = true;
    // The light stalkers wear the invisible stalker (the template's display); the optional white cone display
    // (CDI 90856, not yet seen in game) is off, the BM cone marker is the look.
    inline constexpr bool kUseConeDisplay = false;
    // Heroic lights start clockwise (normal's sweep is clockwise by the spec).
    inline constexpr int kLightsStartDirection = -1;
    // Light 0's first bearing (radians, [0, 2pi)). Heroic (GN2 fix A, user 2026-12-04; RF8): his spawn facing +
    // Tune::kLightsStartOffsetDeg (335 and 155 degrees). The floor 22-30 yd out (where a gathered party stands) lies
    // on two routes: the door side (15-96 degrees, the Workshop Door corridor at 86-96) and the approach arm
    // (176-252). Both cones start on the side walls between them (about 14-15 yd of floor) and turn clockwise into
    // the door side from above (the cone at about 6.7 s, its 3 s look-ahead at about 3.7 s) and into the approach arm
    // (the cone at about 8.7 s, the look-ahead at about 5.7 s): both cones arrive after the cameras' 5 s grace. Light
    // 1 cannot start further from the door side: at 161 degrees its cone would touch the approach arm. The fixed
    // spawn facing, not the engager: a puller at a side wall would turn an engager-relative cone down a route.
    // Normal: the facing it is given (the Sweep mode never reads it).
    inline float AlertLightsStartBearing(bool heroic, float facing)
    {
        float const offset = Tune::kLightsStartOffsetDeg * DungeonKit::kPi / 180.f;
        float o = heroic ? GnomereganRework::kAlertSystemSpawn.o + offset : facing;
        o = std::fmod(o, DungeonKit::kTwoPi);
        if (o < 0.f)
            o += DungeonKit::kTwoPi;
        return o;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hall: the adds' entry spot and the fight's floor
    // ----------------------------------------------------------------------------------------------------------------
    // The door corridor, 5 yd in from the Workshop Door toward him and 1.5 yd east of the door's line, where the cut
    // hall polygon is widest (the door is 35.9 yd from his spot, about 37 yd of walking: NAVMESH 4). Facing him. The
    // adds of a wave stand kEntrySpacingYd apart across the corridor.
    inline constexpr GnomereganRework::Point3 kEntrySpot{ -756.78f, 255.47f, -273.05f, 4.76f };
    inline constexpr float kEntrySpacingYd = 2.5f;

    // Where the i-th of n adds of one wave appears: spread across the corridor (perpendicular to its axis).
    inline Vec2 EntryPoint(std::uint32_t i, std::uint32_t n)
    {
        float const o = kEntrySpot.o;
        float const side = (static_cast<float>(i) - (static_cast<float>(n) - 1.f) / 2.f) * kEntrySpacingYd;
        return { kEntrySpot.x - std::sin(o) * side, kEntrySpot.y + std::cos(o) * side };
    }

    // Shoelace area of a polygon (sq yd).
    inline float PolygonArea(std::vector<Vec2> const& poly)
    {
        float twice = 0.f;
        for (std::size_t i = 0, n = poly.size(); i < n; ++i)
        {
            Vec2 const a = poly[i];
            Vec2 const b = poly[(i + 1) % n];
            twice += a.x * b.y - b.x * a.y;
        }
        return std::fabs(twice) / 2.f;
    }

    // The regular `segments`-gon inscribed in the circle (counter-clockwise): every point of it is within `radius`.
    inline std::vector<Vec2> DiscPolygon(Vec2 center, float radius, std::uint32_t segments)
    {
        std::vector<Vec2> out;
        out.reserve(segments);
        for (std::uint32_t i = 0; i < segments; ++i)
        {
            float const a = DungeonKit::kTwoPi * static_cast<float>(i) / static_cast<float>(segments);
            out.push_back({ center.x + radius * std::cos(a), center.y + radius * std::sin(a) });
        }
        return out;
    }

    // Sutherland-Hodgman: `subject` (any simple polygon, either winding) clipped to the convex counter-clockwise
    // `clip`. Used once per pull for the fight's floor; the hall within 28 yd of him is one piece (host test).
    inline std::vector<Vec2> ClipToConvex(std::vector<Vec2> subject, std::vector<Vec2> const& clip)
    {
        auto inside = [](Vec2 a, Vec2 b, Vec2 p)
        {
            return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x) >= 0.f;
        };
        auto meet = [](Vec2 a, Vec2 b, Vec2 p, Vec2 q)
        {
            float const a1 = b.y - a.y, b1 = a.x - b.x, c1 = a1 * a.x + b1 * a.y;
            float const a2 = q.y - p.y, b2 = p.x - q.x, c2 = a2 * p.x + b2 * p.y;
            float const det = a1 * b2 - a2 * b1;
            if (std::fabs(det) < 1e-6f)
                return p;
            return Vec2{ (b2 * c1 - b1 * c2) / det, (a1 * c2 - a2 * c1) / det };
        };
        for (std::size_t e = 0, m = clip.size(); e < m && !subject.empty(); ++e)
        {
            Vec2 const a = clip[e];
            Vec2 const b = clip[(e + 1) % m];
            std::vector<Vec2> const input = std::move(subject);
            subject.clear();
            for (std::size_t i = 0, n = input.size(); i < n; ++i)
            {
                Vec2 const cur = input[i];
                Vec2 const prev = input[(i + n - 1) % n];
                bool const curIn = inside(a, b, cur);
                bool const prevIn = inside(a, b, prev);
                if (curIn)
                {
                    if (!prevIn)
                        subject.push_back(meet(a, b, prev, cur));
                    subject.push_back(cur);
                }
                else if (prevIn)
                    subject.push_back(meet(a, b, prev, cur));
            }
        }
        return subject;
    }

    inline constexpr std::uint32_t kFloorDiscSegments = 48;

    // The fight's floor (section 7 #21 A): the hall polygon within `radius` of `center` (his spot).
    inline std::vector<Vec2> FightFloorPolygon(Vec2 center, float radius)
    {
        std::vector<Vec2> hall(GnomereganRework::kHallPolygon.begin(), GnomereganRework::kHallPolygon.end());
        return ClipToConvex(std::move(hall), DiscPolygon(center, radius, kFloorDiscSegments));
    }

    inline DungeonKit::Arena FightFloorArena(Vec2 center, float radius)
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(FightFloorPolygon(center, radius),
            GnomereganRework::kHallZMin, GnomereganRework::kHallZMax));
    }

    // GN2-7 fix C (user 2026-12-04): the Workshop Door corridor is a dead end inside the lights' reach (the tank of
    // tr-20261204-060802-1 dodged up it, found no clean way out and the Fallback held it past the cameras' line). The
    // bots' strict floor leaves it out: kHallPolygon with the chord across the corridor's mouth, from its north corner
    // (31.6 yd from his spot at 62 degrees; +x is north on the map) to its south one (19 yd at 85 degrees), both
    // kHallPolygon vertices, in place of the corridor's walls and the door. Heroic only (RF9 I3).
    inline constexpr Vec2 kCorridorMouthNorth{ -742.0f, 252.5f };
    inline constexpr Vec2 kCorridorMouthSouth{ -755.0f, 243.5f };

    // The index of `v` in kHallPolygon (its size when missing).
    constexpr std::size_t HallVertexIndex(Vec2 v)
    {
        for (std::size_t i = 0; i < GnomereganRework::kHallPolygon.size(); ++i)
            if (GnomereganRework::kHallPolygon[i].x == v.x && GnomereganRework::kHallPolygon[i].y == v.y)
                return i;
        return GnomereganRework::kHallPolygon.size();
    }

    inline constexpr std::size_t kCorridorNorthIndex = HallVertexIndex(kCorridorMouthNorth);
    inline constexpr std::size_t kCorridorSouthIndex = HallVertexIndex(kCorridorMouthSouth);
    // RF9 N4: an edit of kHallPolygon that loses a corner (or swaps their order) fails here, not silently.
    static_assert(kCorridorNorthIndex < GnomereganRework::kHallPolygon.size(), "corridor north corner: no hall vertex");
    static_assert(kCorridorSouthIndex < GnomereganRework::kHallPolygon.size(), "corridor south corner: no hall vertex");
    static_assert(kCorridorNorthIndex + 1 < kCorridorSouthIndex, "the corridor runs north corner to south corner");

    inline std::vector<Vec2> HallWithoutCorridor()
    {
        std::vector<Vec2> out;
        for (std::size_t i = 0; i < GnomereganRework::kHallPolygon.size(); ++i)
            if (i <= kCorridorNorthIndex || i >= kCorridorSouthIndex)
                out.push_back(GnomereganRework::kHallPolygon[i]);
        return out;
    }

    // The bots' strict floor (the lights' and look-ahead's bounds): the hall without the corridor, within `radius`.
    inline std::vector<Vec2> StrictFloorPolygon(Vec2 center, float radius)
    {
        return ClipToConvex(HallWithoutCorridor(), DiscPolygon(center, radius, kFloorDiscSegments));
    }

    inline DungeonKit::Arena StrictFloorArena(Vec2 center, float radius)
    {
        return DungeonKit::Arena(DungeonKit::ArenaRegion::Polygon(StrictFloorPolygon(center, radius),
            GnomereganRework::kHallZMin, GnomereganRework::kHallZMax));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Timeline rules
    // ----------------------------------------------------------------------------------------------------------------
    // Rule 11 (RB-17): a beat never starves another: the next one is a period after it was due, but never sooner than
    // half a period from now.
    constexpr std::uint32_t NextDue(std::uint32_t dueMs, std::uint32_t periodMs, std::uint32_t nowMs)
    {
        return std::max(dueMs + periodMs, nowMs + periodMs / 2);
    }

    // Section 7 #21 A: the cameras see a player in combat with him past the light's reach.
    constexpr bool CameraSees(float distanceYd, bool inHisFight, float reachYd = Tune::kLightReachYd)
    {
        return inHisFight && distanceYd > reachYd;
    }

    // HEROIC-1: one player's camera watch, judged every kCameraEveryMs on the fight's clock.
    enum class CameraStep : std::uint8_t
    {
        Quiet,      // not seen, and was not
        Clear,      // not seen any more: take the warning off
        Warn,       // seen for the first time in this run: warn them
        Watch,      // seen, warned, the hold or the grace not over yet
        Spot,       // seen past the hold and the grace: Spotted (through the machine's 3 s latch)
    };

    // STAGE-HEROIC-11 fix F: one player's camera excursion (Tune::kCameraExcursionEndMs). Open from the camera Spotted
    // that sent its Response Team until the cameras have not seen them for a full spot period. Unlike the warned
    // hold (CameraWatch::watching), a step back inside and out again within the period is the same excursion.
    struct CameraExcursion
    {
        bool open = false;
        std::uint32_t openedAtMs = 0;   // the Spotted that sent its team
        std::uint32_t seenAtMs = 0;     // the last camera judge that saw them
        std::uint32_t skipped = 0;      // Response Teams skipped in it (a log number)
    };

    struct CameraWatch
    {
        bool watching = false;
        std::uint32_t sinceMs = 0;      // the first judge of this run that saw them
        std::uint32_t judgedAtMs = 0;   // the last judge (a gap past the hold: dead, gone; the run starts again)
        bool lined = false;
        std::uint32_t linedAtMs = 0;    // the last warning line for them
        CameraExcursion excursion;
    };

    // `sees`: CameraSees now; `nowMs`: the fight's clock from the pull. The warning starts at once (in the grace too),
    // the Spotted waits for both the grace and the hold.
    constexpr CameraStep JudgeCamera(CameraWatch& w, bool sees, std::uint32_t nowMs)
    {
        if (w.watching && nowMs - w.judgedAtMs > Tune::kCameraHoldMs)
            w.watching = false;
        w.judgedAtMs = nowMs;
        if (!sees)
        {
            bool const was = w.watching;
            w.watching = false;
            return was ? CameraStep::Clear : CameraStep::Quiet;
        }
        if (!w.watching)
        {
            w.watching = true;
            w.sinceMs = nowMs;
            return CameraStep::Warn;
        }
        if (nowMs >= Tune::kCameraGraceMs && nowMs - w.sinceMs >= Tune::kCameraHoldMs)
            return CameraStep::Spot;
        return CameraStep::Watch;
    }

    // A warning line is due for them (true marks it said).
    constexpr bool CameraLineDue(CameraWatch& w, std::uint32_t nowMs)
    {
        if (w.lined && nowMs - w.linedAtMs < Tune::kCameraWarnLineEveryMs)
            return false;
        w.lined = true;
        w.linedAtMs = nowMs;
        return true;
    }

    // Fix F, every camera judge of the player (`sees`: CameraSees now), before its Spotted: an open excursion ends once
    // the cameras have not seen them for `endAfterMs`; a judge that sees them keeps it going.
    constexpr void TrackExcursion(CameraExcursion& e, bool sees, std::uint32_t nowMs,
        std::uint32_t endAfterMs = Tune::kCameraExcursionEndMs)
    {
        if (e.open && nowMs - e.seenAtMs >= endAfterMs)
            e.open = false;
        if (sees)
            e.seenAtMs = nowMs;
    }

    // Fix F, on a camera Spotted: true when it sends a Response Team (the first Spotted of an excursion, which opens
    // it); false inside an open one (counted in `skipped`).
    constexpr bool ExcursionTeamDue(CameraExcursion& e, std::uint32_t nowMs)
    {
        if (e.open)
        {
            ++e.skipped;
            return false;
        }
        e.open = true;
        e.openedAtMs = nowMs;
        e.skipped = 0;
        return true;
    }

    // HEROIC-1: what a heroic Spotted costs besides the hit and the Response Team: the clock's 5 s and the lights'
    // +10% for a lit cone (and a script's spot), neither for the cameras. Normal: neither (no clock, no turning).
    constexpr bool SpottedCostsClock(bool heroic, bool camera) { return heroic && !camera; }

    // Rule 19 (R-1-B m4): an arriving patrol or Response Team takes the tank first (the one nearest the door when
    // there are two), else the nearest player; never simply his top threat (he deals no melee, so that is often a
    // damage dealer). Returns the index into `c`, or c.size() when it is empty.
    struct ArrivalCandidate
    {
        bool tank = false;
        float distanceYd = 0.f;     // from the door corridor's entry
    };

    inline std::size_t PickArrival(std::vector<ArrivalCandidate> const& c)
    {
        std::size_t best = c.size();
        for (std::size_t i = 0; i < c.size(); ++i)
        {
            if (best == c.size())
            {
                best = i;
                continue;
            }
            ArrivalCandidate const& a = c[i];
            ArrivalCandidate const& b = c[best];
            if (a.tank != b.tank ? a.tank : a.distanceYd < b.distanceYd)
                best = i;
        }
        return best;
    }

    // MA5: one more Defender is allowed (normal: at most 4 alive; heroic: no cap).
    constexpr bool DefenderAllowed(bool heroic, std::uint32_t aliveDefenders)
    {
        return heroic || aliveDefenders < Tune::kDefenderCapNormal;
    }

    // MA5: a Response Team is one Defender, plus one Assistant on heroic.
    constexpr std::uint32_t ResponseAssistants(bool heroic) { return heroic ? 1u : 0u; }

    // MA7 (heroic): the clock after a Spotted takes its 5 s (never below 0).
    constexpr std::uint32_t ClockAfterSpotted(std::uint32_t leftMs, std::uint32_t penaltyMs = Tune::kSpottedClockMs)
    {
        return leftMs > penaltyMs ? leftMs - penaltyMs : 0;
    }

    // MA7: the 20 s line is due once, the first time the clock is at or under the mark (a Spotted can jump it).
    constexpr bool WarnNow(std::uint32_t leftMs, bool warned, std::uint32_t warnAtMs = Tune::kSelfDestructWarnMs)
    {
        return !warned && leftMs > 0 && leftMs <= warnAtMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The LightsMachine's pure half (GnomereganMachines.h): the numbers each mode hands to DungeonKit::TurningLights
    // ----------------------------------------------------------------------------------------------------------------
    struct LightPlan
    {
        std::uint32_t count = 1;
        float degPerSec = 0.f;
        int direction = -1;             // -1 clockwise (the map's orientation shrinks)
        std::uint32_t litAfterMs = 0;   // the dim warning
        std::uint32_t lifeMs = 0;       // 0: until stopped
        std::uint32_t lookAheadMs = 0;
        std::uint32_t lookAheadStepMs = 0;
        bool drawLookAhead = false;
        // From lateAfterMs on (0: never), the look ahead is lateLookAheadMs every lateLookAheadStepMs (GN2-7 fix A).
        std::uint32_t lateAfterMs = 0;
        std::uint32_t lateLookAheadMs = 0;
        std::uint32_t lateLookAheadStepMs = 0;
    };

    // Sweep (MA1): one cone, dim for `dimMs` at the target, then `sweepDeg` clockwise over `sweepMs` and gone; the
    // whole swept floor is marked at once (one look-ahead sector for the whole life, KT-G's recipe).
    constexpr LightPlan SweepPlan(float sweepDeg, std::uint32_t dimMs, std::uint32_t sweepMs)
    {
        LightPlan p;
        p.count = 1;
        p.degPerSec = sweepMs ? sweepDeg * 1000.f / static_cast<float>(sweepMs) : 0.f;
        p.direction = -1;
        p.litAfterMs = dimMs;
        p.lifeMs = dimMs + sweepMs;
        p.lookAheadMs = dimMs + sweepMs;
        p.lookAheadStepMs = 0;
        p.drawLookAhead = true;
        return p;
    }

    // The floor one sweep covers: the cone plus the sweep (KT-G pins 100 degrees for MA1).
    constexpr float SweptDeg(float coneDeg, float sweepDeg) { return std::min(360.f, coneDeg + sweepDeg); }

    // Turning (MA2, MT23): `count` cones evenly spaced, always on after `litAfterMs`, bot look ahead 3 s re-registered
    // every 0.5 s (KT-G's defaults), not drawn (the lit cones are the marker).
    inline constexpr std::uint32_t kTurningLookAheadMs = 3000;
    inline constexpr std::uint32_t kTurningLookAheadStepMs = 500;
    // GN2-7 RF9 N1: the late window leaves the bots at least the early window's reaction time (the window less the
    // step: a bot just outside the last sector is warned this long before the cone can reach it).
    static_assert(Tune::kLightsLateLookAheadMs - Tune::kLightsLateLookAheadStepMs
        >= kTurningLookAheadMs - kTurningLookAheadStepMs);
    static_assert(Tune::kLightsLateLookAheadMs >= kTurningLookAheadMs);

    constexpr LightPlan TurningPlan(std::uint32_t count, float degPerSec, int direction, std::uint32_t litAfterMs)
    {
        LightPlan p;
        p.count = count ? count : 1;
        p.degPerSec = degPerSec;
        p.direction = direction < 0 ? -1 : 1;
        p.litAfterMs = litAfterMs;
        p.lifeMs = 0;
        p.lookAheadMs = kTurningLookAheadMs;
        p.lookAheadStepMs = kTurningLookAheadStepMs;
        p.drawLookAhead = false;
        return p;
    }

    // GN2-7 fix A: `plan` with a second look-ahead window from `afterMs` on (afterMs or aheadMs 0: unchanged).
    constexpr LightPlan WithLateLookAhead(LightPlan p, std::uint32_t afterMs, std::uint32_t aheadMs,
        std::uint32_t stepMs)
    {
        if (!afterMs || !aheadMs)
            return p;
        p.lateAfterMs = afterMs;
        p.lateLookAheadMs = aheadMs;
        p.lateLookAheadStepMs = stepMs;
        return p;
    }

    // MA2: the turn rate after `speedUpPctTotal` percent of speed-ups in all (10 per Spotted, no cap), additive on
    // the base rate (KT-G's recipe: base x (1 + 0.1 x n)).
    constexpr float SpeedAfter(float baseDegPerSec, float speedUpPctTotal)
    {
        return baseDegPerSec * (1.f + std::max(0.f, speedUpPctTotal) / 100.f);
    }

    // MA4: the next reversal, `roll` (0 to 1) of the way from min to max.
    constexpr std::uint32_t ReversalInMs(std::uint32_t minMs, std::uint32_t maxMs, float roll)
    {
        if (maxMs <= minMs)
            return minMs;
        float const r = roll < 0.f ? 0.f : roll > 1.f ? 1.f : roll;
        return minMs + static_cast<std::uint32_t>(static_cast<float>(maxMs - minMs) * r);
    }
}

#endif

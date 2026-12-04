/*
 * mod-dungeon-bosses, Zul'Gurub D1H: High Priestess Jeklik's hard mode, The low flight (heroic only). The pure,
 * host-testable part (no engine headers; tests/zg_jeklik_hard_mode_test.cpp). WP-D1H owns this file. Every number of
 * the hard mode is here (HANDOFF section 3.5 rule 12); D1's numbers (JeklikLogic.h) are the heroic's and stay D1's.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priestess Jeklik", "### Hard mode" and JK14 (rulings 27, 31,
 * 32, 34-38); HANDOFF section 3.7.1 and rule 32.
 *
 *   100% to 30%   the heroic, with Liquid Fire lasting 5 min (ruling 35); Burning Wake stays 15 s (ruling 38).
 *   30% to dead   The low flight (ruling 31): a bat for good at head height, attackable the whole phase, no threat
 *                 list, no taunt. Every 8 s she wheels up and Dives a 20 yd lane from where she is toward a random
 *                 player, Hir'eek's shade flying the crossing lane, both lanes leaving a Burning Wake; she hovers at
 *                 the far end (ruling 36). A Shriek and a full bat pack every 30 s, one more Bat Rider with each
 *                 (capped, rule 26); every rider bombs at the air pace; fire dropped in the phase burns 60 s, at
 *                 most 225 patches at once (GAP-1, ruling 2 A; ruling 35's "never"). A Snatch after every third Dive:
 *                 the full 10 s, no drop, double damage taken.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_JEKLIK_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_JEKLIK_HARD_MODE_LOGIC_H

#include "JeklikLogic.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace ZgJeklikHardMode
{
    using ZulGurubRework::IdRange;
    using ZgJeklik::Lane;
    using ZgJeklik::Point2;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_JEKLIK;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "jeklikhm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h). No new creature: the shade, the riders, the bats
    // and the fire stalkers are D1's, so 301404-301409 stay free.
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsJeklikHardMode;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/jeklik_hard_mode.py; the DT test pins each id) ---------------
    enum Spells : std::uint32_t
    {
        SPELL_HIREEKS_EMBRACE   = 215470,   // JK14 the low flight's mark on her: Hir'eek's ghost (SV 886), look only
    };

    inline constexpr std::array<std::uint32_t, 1> kSpells{ { SPELL_HIREEKS_EMBRACE } };

    std::uint32_t constexpr kNever = std::numeric_limits<std::uint32_t>::max();

    namespace Tune
    {
        namespace D1 = ZgJeklik::Tune;

        // ---- 100% to 30%: the heroic, with fire that stays ----
        std::uint32_t constexpr kFireLifeMs = 300000;               // ruling 35: 5 min (the heroic's 45 s)
        std::uint32_t constexpr kWakeLifeMs = D1::kWakeMs;          // ruling 38: stays 15 s (a playtest item)
        float constexpr kThresholdPct = 30.f;                       // ruling 31

        // ---- 30% to dead: The low flight ----
        // GAP-1 (user ruling 2026-12-03, ruling 2 A): ruling 35's never-ending low-flight fire reached about 360
        // live patches at 20 and 600 at 40 (540 / 810 at bot pace), past every visible cap: the oldest burned with
        // neither look nor ring. Now 60 s (the heroic's 45 s and more), and at most 225 patches burn at once (the
        // 5 min fire before the threshold under D1's 150): the oldest goes out, circle and look together.
        std::uint32_t constexpr kLowFlightFireLifeMs = 60000;
        std::uint32_t constexpr kLowFlightMaxFirePatches = 225;
        std::uint32_t constexpr kDiveEveryMs = 8000;                // ruling 36 (from one wheel-up to the next)
        float constexpr kLaneLengthYd = 20.f;                       // ruling 36 (D1's 10 yd width stays)
        std::uint32_t constexpr kShriekEveryMs = 30000;             // ruling 36 (the heroic: one each 80 s cycle)
        std::uint32_t constexpr kDivesPerSnatch = 3;                // "Snatch after every third Dive"
        std::uint32_t constexpr kSnatchMs = D1::kSnatchMaxMs;       // the full 10 s
        float constexpr kSnatchDropPct = 0.f;                       // no drop (the heroic drops at 1.5%)
        float constexpr kSnatchDamageTakenPct = 200.f;              // "double damage while she feeds"
        std::uint32_t constexpr kRiderPaceMs = D1::kBombEveryAirMs; // "every Bat Rider bombs at full pace"
        std::uint32_t constexpr kRidersPerShriek = 1;               // "one more joins with each Shriek"
        // Rule 26: the joins stop after this many (6 Shrieks: a 3 min low flight, twice the spec's 90 s at bot pace).
        std::uint32_t constexpr kMaxRiderJoins = 6;
        // Rule 26: a Shriek brings no pack while this many packs' worth of bats still live (three Shrieks unanswered;
        // the pack's fight lasts the whole phase now that she never lands to eat them).
        std::uint32_t constexpr kMaxLivePacks = 3;
        float constexpr kBatCountYd = 200.f;                        // her bats are counted this far from her

        // ---- her flight ----
        float constexpr kHeadHeightYd = D1::kDiveHeightYd;          // "flies at head height": melee reach her
        // She wheels up before each Dive (the tell). D1's Dive verb reads the lane's floor from 18 yd under her
        // (boss_jeklik_rework.cpp Dive), so the lane sits on the floor only when she starts from up there (report
        // section 4, request 1).
        float constexpr kRiseYd = D1::kHoverHeightYd;
        float constexpr kRiseMinYd = 12.f;                          // high enough for D1's floor search
        float constexpr kRiseSpeed = D1::kRepositionSpeed;          // 30 yd/s: about 0.5 s up
        std::uint32_t constexpr kRiseTimeoutMs = 1500;
        std::uint32_t constexpr kFirstDiveMs = 2000;                // after the takeover (the yell, the bat form)
        std::uint32_t constexpr kAfterMechanicGapMs = 1000;         // she hovers attackable this long at least
        // The Snatch follows the third Dive's Sonic Boom by a second, as the heroic's does.
        std::uint32_t constexpr kSnatchAfterStrikeMs = D1::kSonicBoomDelayMs + D1::kSnatchAfterDiveMs;
        std::uint32_t constexpr kRetryMs = 1000;                    // a refused action (nobody to target) waits this

        // ---- where a lane may go (rule 19) ----
        float constexpr kArenaMarginYd = 5.f;                       // inside D1's 125 yd leash circle by this much
        float constexpr kMinAimYd = 3.f;                            // a player right under her gives no bearing
        float constexpr kMaxLaneStepYd = 6.f;                       // floor change from a lane's start to its end
    }

    // ---- the low flight's beats (rule 30: one mechanic at a time; host-tested) -------------------------------------
    enum class Action : std::uint8_t
    {
        None,
        Dive,       // the wheel-up, then D1's Dive (warning, strike, wake, Sonic Boom)
        Shriek,     // D1's Shriek with a full pack, and one more rider
        Snatch,     // D1's Snatch with the low flight's rules
    };

    inline char const* ActionName(Action a)
    {
        switch (a)
        {
            case Action::None:
                return "none";
            case Action::Dive:
                return "dive";
            case Action::Shriek:
                return "shriek";
            case Action::Snatch:
                return "snatch";
        }
        return "?";
    }

    // Due times on the fight's clock (ms since the pull). The caller asks Next() only while no mechanic runs (D1's
    // InMechanic() and the wheel-up); a due Snatch goes first, then a due Shriek, then a due Dive: the others slip.
    struct LowFlightClock
    {
        std::uint32_t diveDueAt = kNever;
        std::uint32_t shriekDueAt = kNever;
        std::uint32_t snatchDueAt = kNever;
        std::uint32_t divesSinceSnatch = 0;

        // `lastShriekAt`: the start of her last Shriek before the takeover (kNever: none). The 30 s count runs on from
        // it, so a takeover just after a takeoff does not Shriek twice in a row.
        void Start(std::uint32_t now, std::uint32_t lastShriekAt)
        {
            shriekDueAt = lastShriekAt == kNever ? now : std::max(now, lastShriekAt + Tune::kShriekEveryMs);
            diveDueAt = now + Tune::kFirstDiveMs;
            snatchDueAt = kNever;
            divesSinceSnatch = 0;
        }

        Action Next(std::uint32_t now) const
        {
            if (snatchDueAt != kNever && now >= snatchDueAt)
                return Action::Snatch;
            if (shriekDueAt != kNever && now >= shriekDueAt)
                return Action::Shriek;
            if (diveDueAt != kNever && now >= diveDueAt)
                return Action::Dive;
            return Action::None;
        }

        // The wheel-up started: the next one is due a period later.
        void Dove(std::uint32_t now)
        {
            diveDueAt = now + Tune::kDiveEveryMs;
        }

        // A Dive's strike landed: every third calls the Snatch, a second after its Sonic Boom.
        void Struck(std::uint32_t now)
        {
            ++divesSinceSnatch;
            if (divesSinceSnatch >= Tune::kDivesPerSnatch && snatchDueAt == kNever)
                snatchDueAt = now + Tune::kSnatchAfterStrikeMs;
        }

        void Snatched()
        {
            snatchDueAt = kNever;
            divesSinceSnatch = 0;
        }

        void SnatchEnded(std::uint32_t now)
        {
            diveDueAt = std::max(diveDueAt, now + Tune::kAfterMechanicGapMs);
        }

        void Shrieked(std::uint32_t now)
        {
            shriekDueAt = now + Tune::kShriekEveryMs;
            diveDueAt = std::max(diveDueAt, now + ZgJeklik::Tune::kShriekCastMs + Tune::kAfterMechanicGapMs);
        }

        // Nothing to target, or D1 refused: try again later (a refused Snatch is dropped and the count restarts).
        void Refused(Action a, std::uint32_t now)
        {
            switch (a)
            {
                case Action::Dive:
                    diveDueAt = now + Tune::kRetryMs;
                    break;
                case Action::Shriek:
                    shriekDueAt = now + Tune::kRetryMs;
                    break;
                case Action::Snatch:
                    Snatched();
                    break;
                default:
                    break;
            }
        }
    };

    // The riders after a Shriek: one more while the joins are under the cap (rule 26).
    inline std::uint32_t RidersAfterShriek(std::uint32_t riders, std::uint32_t joined)
    {
        return joined < Tune::kMaxRiderJoins ? riders + Tune::kRidersPerShriek : riders;
    }

    // A Shriek's pack comes while fewer than kMaxLivePacks packs' worth of bats live (rule 26).
    inline bool PackAllowed(std::uint32_t liveBats, std::uint32_t packSize)
    {
        return liveBats < Tune::kMaxLivePacks * std::max<std::uint32_t>(packSize, 1);
    }

    // ---- lanes (rule 19) ------------------------------------------------------------------------------------------
    inline float Dist2d(Point2 a, Point2 b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    // A player at least `minYd` from her gives the Dive a bearing.
    inline bool AimOk(Point2 from, Point2 at, float minYd = Tune::kMinAimYd)
    {
        return Dist2d(from, at) >= minYd;
    }

    // The lane's far end (where she hovers) stays inside the leash circle by the margin.
    inline bool LaneFits(Lane const& lane, Point2 center, float radius)
    {
        return Dist2d(lane.to, center) <= radius - Tune::kArenaMarginYd;
    }

    // The fallback lane (no player gives one that fits): toward the ground spot, or along `bearing` when she is on it.
    inline Lane FallbackLane(Point2 from, Point2 center, float bearing)
    {
        if (!AimOk(from, center))
            return Lane{ from, { from.x + Tune::kLaneLengthYd * std::cos(bearing),
                from.y + Tune::kLaneLengthYd * std::sin(bearing) }, bearing };
        return ZgJeklik::LaneToward(from, center, Tune::kLaneLengthYd);
    }

    // ---- the lasting fire (rule 15, the report's peak table) -------------------------------------------------------
    // Bombs dropped by `riders` riders at `paceMs` over `ms`.
    inline std::uint32_t Bombs(std::uint32_t riders, std::uint32_t ms, std::uint32_t paceMs)
    {
        return paceMs ? riders * (ms / paceMs) : 0;
    }

    // The low flight's forever patches after `ms`: `riders` at the start, one more with each Shriek (the first at the
    // start) up to the cap, every rider at the air pace.
    inline std::uint32_t LowFlightPatches(std::uint32_t riders, std::uint32_t ms)
    {
        std::uint32_t total = 0;
        std::uint32_t joined = 0;
        for (std::uint32_t t = 0; t < ms; t += Tune::kShriekEveryMs)
        {
            riders = RidersAfterShriek(riders, joined);
            joined = std::min(joined + 1, Tune::kMaxRiderJoins);
            total += Bombs(riders, std::min(Tune::kShriekEveryMs, ms - t), Tune::kRiderPaceMs);
        }
        return total;
    }
}

#endif

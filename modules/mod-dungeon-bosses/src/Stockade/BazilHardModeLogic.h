/*
 * mod-dungeon-bosses, Stormwind Stockade D6H: Storm the Room (Bazil Thredd's heroic hard mode), pure half (no engine
 * headers; tests/stockade_hard_mode_test.cpp). Build spec docs/dungeons/stormwind-stockade-rework.md "Hard mode" and
 * the hard mode rows of the Build spec (SP 1527-1637, 1705-1717, 1750-1767; rulings 32-39, 42), handoff section 3.5 D6H
 * digest, 3.6, 3.7, section 7 (#12, #13, #20, #23, #24, #25, #28, #30 b) and section 10 (#20: the fight is in
 * Hamhock's hall from the pull).
 *
 * What lives here: the package's spell ids (inside StockadeRework::kSpellsStormTheRoom; apps/dbc-tools
 * source/npcs/stormwind_stockade/bazil_hard_mode.py declares the same ids), its text groups (Bazil 14-17, the shared
 * Rescued Stockade Guard's band 60-69, the new entries' own), its drill tags, every percent and timer (`namespace
 * Tune`, rule 24), and the rules the engine half (bazil_hard_mode.cpp) applies: HM1 the stream's cadence and ceiling,
 * HM2 the duel capacity per trio and the slack, HM4 the perk clocks per living guard, HM5 the lieutenants' order and
 * picks, HM6 and HM7 the Stalk's window, ledger and Pin, HM8 the lanterns' radii, the Flurry's darkening and the dash
 * out of the light, HM9 the guards' marks, and the health thresholds.
 *
 * The room (s10 #20, D6's re-measure): Hamhock's hall, round, 767 sq yd, floor disc r 15 about (105.1, -106.1)
 * (StockadeBazil::OnHallFloor). The rescued guards already stand at the door roster's spots on the hall side of Bazil's
 * door (s7 #12 A), inside the arena, so the hard mode frees them where they stand at the pull (SP gap 11's run from the
 * hallway predates the roster and #20; designer question 1).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_BAZIL_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_BAZIL_HARD_MODE_LOGIC_H

#include "BazilLogic.h"
#include "DungeonKitGuardLogic.h"
#include "DungeonKitLanternLogic.h"
#include "DungeonKitMath.h"
#include "StockadeRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace StockadeStormRoom
{
    using DungeonKit::Vec2;
    using StockadeRework::kSpellsStormTheRoom;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (216930-216944; bazil_hard_mode.py). 216945-217009 spare. The lieutenants' tricks use their bosses'
    // spells (HostageTricks: Targorr's Execution, Dextren's Gnaw, Kam's keg and spark, Hamhock's toss).
    // ----------------------------------------------------------------------------------------------------------------
    enum StormRoomSpells : std::uint32_t
    {
        SPELL_SHIELD_BASH           = kSpellsStormTheRoom.first + 0,    // HM4 Targorr's trio: the bash look (SV 42)
        SPELL_TORCH                 = kSpellsStormTheRoom.first + 1,    // HM4 Dextren's trio: the torch in hand, 2 s
        SPELL_LEFTOVER_BOMB         = kSpellsStormTheRoom.first + 2,    // HM4 Kam's trio: 2,500 Fire on a rioter
        SPELL_RAISE_BAR             = kSpellsStormTheRoom.first + 3,    // HM5 the Bottle Man's 1.5 s bar
        SPELL_LIGHT_BAR             = kSpellsStormTheRoom.first + 4,    // HM5 the Sapper's 1.5 s bar
        SPELL_STALKED               = kSpellsStormTheRoom.first + 5,    // HM6 the mark on a stalked guard, 8 s
        SPELL_PINNED                = kSpellsStormTheRoom.first + 6,    // HM7 +50% damage taken on Marzon (SV 683)
        SPELL_MARZON_HIDDEN         = kSpellsStormTheRoom.first + 7,    // HM6 Marzon in the smoke (bots ignore him)
        SPELL_MARZON_FADE           = kSpellsStormTheRoom.first + 8,    // HM6 in and out of the smoke (SV 255)
        SPELL_STALK_STRIKE          = kSpellsStormTheRoom.first + 9,    // HM6 the blow on an unsaved guard (SV 155)
        SPELL_LANTERN_LIGHT         = kSpellsStormTheRoom.first + 10,   // HM8 a living guard's 5 yd light
        SPELL_LANTERN_LIGHT_WIDE    = kSpellsStormTheRoom.first + 11,   // HM8 Dextren's trio's 8 yd light
        SPELL_ROOM_SMOKE            = kSpellsStormTheRoom.first + 12,   // HM8 the room smoke stalker's look
        SPELL_ROOM_CHOKE            = kSpellsStormTheRoom.first + 13,   // HM8 20% Nature every 2 s in the dark
        SPELL_SMASH_LAMPS           = kSpellsStormTheRoom.first + 14,   // HM8 Bazil smashes the lamps (SV 8083)
    };
    std::uint32_t constexpr kSpellsUsed = 15;
    static_assert(kSpellsStormTheRoom.Contains(kSpellsStormTheRoom.first + kSpellsUsed - 1),
        "D6H's spells stay in its slice");

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33). Bazil 1716: 14-17 (StockadeBazil::kFirstHardModeText). The Rescued Stockade Guard 301527 is a
    // shared entry: D6H's band is 60-69 (HANDOFF section 10, STAGE-D1). The new entries' own groups from 0.
    // ----------------------------------------------------------------------------------------------------------------
    enum BazilHardModeTexts : std::uint8_t
    {
        YELL_STORM_START    = 14,   // "You brought the Warden's dogs into MY prison?" (the hard mode's pull)
        YELL_LIEUTENANTS    = 15,   // "My friends from every block. Say hello." (HM5, 70%)
        YELL_MARZON         = 16,   // "Marzon! Earn your gold!" (HM6, 40%)
        YELL_LIGHTS_OUT     = 17,   // "Lights out, errand boys." (HM8, 20%)
    };
    static_assert(YELL_STORM_START == StockadeBazil::kFirstHardModeText, "D6's header gives the hard mode 14-17");

    enum GuardTexts : std::uint8_t
    {
        GUARD_YELL_HOLD_DOOR    = 60,   // "For Stormwind! Hold the door!" (the pull)
        GUARD_YELL_LAST_SECONDS = 61,   // "I can't hold him much longer!" (HM2, 10 s left in a duel)
        GUARD_YELL_LANTERNS     = 62,   // "Lanterns! Stand in the light!" (HM8)
        GUARD_YELL_PINNED       = 63,   // "We have him! Strike now!" (HM7)
    };
    std::uint8_t constexpr kGuardTextFirst = 60;
    std::uint8_t constexpr kGuardTextLast = 69;
    static_assert(GUARD_YELL_HOLD_DOOR >= kGuardTextFirst && GUARD_YELL_PINNED <= kGuardTextLast,
        "the shared guard entry's D6H band");

    std::uint8_t constexpr LT_TRICK = 0;            // every lieutenant: the trick's line (start, raise, light, scoop)
    std::uint8_t constexpr LT_HEADSMAN_KILL = 1;    // the Headsman: "Next!" (a completed Execution)
    std::uint8_t constexpr MARZON_SAY_ESCAPE = 0;   // "Thredd is finished. My employer will hear of this."

    // Drill tags (G1's kStkTag numbers, mod-boss-mechanics src/MechanicDrill.h). 474: the lantern Stacks (a member out
    // of its assigned lantern). 478: D6H's own tag inside the Stockade block 450-479 (D6 took 476 and 477): the
    // room-wide choke tick in the dark.
    std::uint32_t constexpr kTagLantern = 474;
    std::uint32_t constexpr kTagRoomChoke = 478;

    // The kill order (SP Bots, the Build spec's boss data): the Raised Rioter, the lieutenants, the rioter in the
    // oldest duel, Marzon during a Stalk, then D6's rioters (2) and Bazil (1). Higher kills first.
    std::int8_t constexpr kKillRaised = 6;
    std::int8_t constexpr kKillLieutenant = 5;
    std::int8_t constexpr kKillOldestDuel = 4;
    std::int8_t constexpr kKillMarzon = 3;
    static_assert(kKillRaised > kKillLieutenant && kKillLieutenant > kKillOldestDuel && kKillOldestDuel > kKillMarzon
        && kKillMarzon > StockadeBazil::kKillRioter && StockadeBazil::kKillRioter > StockadeBazil::kKillBazil,
        "SP: Raised Rioter, lieutenants, the oldest duel's rioter, Marzon, then D6's order");
    std::uint8_t constexpr kKickExecution = 3;      // the interrupt list: the Headsman's Execution first
    std::uint8_t constexpr kKickGnaw = 2;           // then the Raised Rioter's Gnaw

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, the 1.5 s warning floor checked)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // The health thresholds (ruling 35): lieutenants at 70%, Marzon at 40%, Lights Out at 20%.
        float constexpr kLieutenantPct = 70.f;
        float constexpr kMarzonPct = 40.f;
        float constexpr kLightsOutPct = 20.f;

        // HM1 the stream: one Stockade Rioter every 5 s for the whole fight (7,500 each: 1,500 damage a second).
        std::uint32_t constexpr kStreamFirstMs = 5000;
        std::uint32_t constexpr kStreamEveryMs = 5000;
        std::uint32_t constexpr kRioterHealth = StockadeRework::Health::kStockadeRioter.heroic;
        std::uint32_t constexpr kStreamDps = kRioterHealth * 1000 / kStreamEveryMs;
        // Rule 48: the technical ceiling of rioters alive at once (the stream is uncapped by design): a stream rioter
        // is not summoned while this many live (logged once a pull).
        std::uint32_t constexpr kStreamLiveCeiling = 40;
        static_assert(kStreamDps == 1500, "SP: the stream is 1,500 damage a second to keep up with");

        // HM2 the duels (ruling 36): a guard dies after 30 s in the same duel; Hamhock's trio holds two at once.
        std::uint32_t constexpr kDuelMs = DungeonKit::kDuelLengthMs;
        std::uint8_t constexpr kHamhockDuels = 2;
        std::uint32_t constexpr kLastSecondsMs = 10000;     // HM2 line 61 ("I can't hold him much longer!")
        std::uint32_t constexpr kGuardLineGapMs = 5000;     // at most one such line in this long
        static_assert(kDuelMs == 30000, "ruling 36: 30 s");

        // HM3 free guards on Bazil or a pinned Marzon (s7 #30 b A: 190 a second, SP 1549 after ruling 42).
        std::uint32_t constexpr kGuardDps = StockadeRework::kHardModeGuardDps;
        float constexpr kGuardHitReachYd = 5.f;
        static_assert(kGuardDps == 190, "s7 #30 b A");

        // HM4 the trio perks: each is once per period per living guard of its trio (a trio of three uses it three
        // times as often: SP "one trick stopped every 20 sec").
        std::uint32_t constexpr kBashPeriodMs = 60000;      // Targorr's: Shield Bash stops a lieutenant's trick
        std::uint32_t constexpr kBashDelayMs = 750;         // after the trick's start (its bar or run is seen first)
        std::uint32_t constexpr kTorchPeriodMs = 60000;     // Dextren's: a torch burns the cloud nearest him
        std::uint32_t constexpr kTorchLookMs = 2000;
        std::uint32_t constexpr kBombPeriodMs = 15000;      // Kam's: 2,500 to rioters within 5 yd of the door
        std::uint32_t constexpr kBombDamage = 2500;
        float constexpr kBombRadiusYd = 5.f;
        std::uint32_t constexpr kBombDelayMs = 500;         // thrown as a stream rioter comes through the door
        static_assert(kBombDamage * 3 == kRioterHealth, "SP: a third of each rioter's health");

        // HM2 a guard's death in smoke (SP "10 sec standing in a cloud"): the choke look at 7 s, dead at 10 s. Never
        // at Lights Out (SP "a guard does not choke inside his own light").
        std::uint32_t constexpr kGuardCloudWarnMs = 7000;
        std::uint32_t constexpr kGuardCloudKillMs = 10000;

        // HM5 the lieutenants (15,000 each, ordinary threat): one every 12 s from 70% in dungeon order, a trick every
        // 10 s from its arrival.
        std::uint32_t constexpr kLieutenantHealth = StockadeRework::Health::kLieutenant;
        std::uint32_t constexpr kLieutenantEveryMs = 12000;
        std::uint32_t constexpr kTrickFirstMs = 4000;       // after a lieutenant comes through the door
        std::uint32_t constexpr kTrickEveryMs = 10000;
        std::uint32_t constexpr kBarMs = 1500;              // the Bottle Man's raise and the Sapper's light
        std::uint32_t constexpr kRetryMs = 1000;            // rule 15: a refused bar or trick tries again
        // The Headsman (Targorr's Execution: a 5 s Shadow channel behind a flat 5,000 shield; kick it after the break).
        std::uint32_t constexpr kHeadsmanShield = StockadeRework::Health::kHeadsmansShield;
        std::uint32_t constexpr kExecutionMs = 5000;
        std::uint32_t constexpr kStaggerMs = 3000;
        // The Bottle Man (Dextren's raise and Gnaw: a Raised Rioter of 3,750 walks 3 yd/s and Gnaws 8 s).
        std::uint32_t constexpr kRaisedHealth = StockadeRework::Health::kRaisedRioter;
        std::uint32_t constexpr kGnawMs = 8000;
        float constexpr kRaisedWalkYdPerS = 3.f;
        float constexpr kRaiseBesideYd = 3.f;               // no dead rioter on the floor: beside the Bottle Man
        std::uint32_t constexpr kCorpseSpotsKept = 6;       // the latest dead rioters' spots a raise may use
        // Rule 48: the technical ceiling of one Bottle Man's Raised Rioters alive at once (a raise every 10 s is not
        // capped by design): no raise while this many stand (logged).
        std::uint32_t constexpr kRaisedCeiling = 6;
        // The Sapper (Kam's keg and spark: stamp 20%, 60% if Singed; missed, 60% + Weakened within 8 yd).
        std::uint32_t constexpr kSparkMs = 8000;
        float constexpr kStampPct = 20.f;
        float constexpr kSingedStampPct = 60.f;
        float constexpr kKegBlastRadiusYd = 8.f;
        float constexpr kKegBlastPct = 60.f;
        float constexpr kKegOffsetYd = 1.5f;                // the keg beside the guard
        float constexpr kSparkRunYd = 14.f;                 // the spark's straight run to the keg (1.75 yd/s)
        float constexpr kSparkRunShortYd = 10.f;            // when 14 yd leaves the floor in every direction
        // The Brute (Hamhock's toss: a 3 yd gold circle, a 3.5 s flight; caught 25%, dropped 30% to everyone).
        float constexpr kCatchPct = 25.f;
        float constexpr kDropAllPct = 30.f;
        std::uint32_t constexpr kScoopMs = 1500;
        std::uint32_t constexpr kFlightMs = 3500;
        float constexpr kCatchRadiusYd = 3.f;
        static_assert(kSingedStampPct > kStampPct, "D4's convention: Singed is on when its stamp is the larger");

        // HM6 Marzon the Silent Blade (112,500, no threat table, hit only in clear air): a Stalk every 20 s, 8 s over
        // a guard; 11,250 (10% of his health) from the group in those 8 s breaks it, else the guard dies.
        std::uint32_t constexpr kMarzonHealth = StockadeRework::Health::kMarzon;
        std::uint32_t constexpr kStalkFirstMs = 3000;       // after he drops out of the smoke
        std::uint32_t constexpr kStalkEveryMs = 20000;
        std::uint32_t constexpr kStalkMs = 8000;
        std::uint32_t constexpr kStalkWindow = StockadeRework::Health::kStalkWindow;
        std::uint32_t constexpr kStalkRetryMs = 2000;       // no guard in clear air: try again
        float constexpr kMarzonStandYd = 1.5f;              // beside the guard, toward the hall's center
        std::uint32_t constexpr kEscapeMs = 1500;           // the smoke at his feet, then he is gone
        std::uint32_t constexpr kEscapeSmokeMs = 4000;      // the smoke stalker of his escape
        static_assert(kStalkWindow * 10 == kMarzonHealth, "SP: 10% of his health");
        static_assert(kStalkMs >= StockadeRework::kWarningFloorMs, "rule 24: the Stalk is its own warning");

        // HM7 the Pin: four or more free guards (no duel) at a Stalk's start hold him 5 s more at +50% taken.
        std::uint32_t constexpr kPinGuards = 4;
        std::uint32_t constexpr kPinExtraMs = 5000;
        float constexpr kPinnedTakenPct = 50.f;

        // HM8 Lights Out (20%): the room is smoke but 5 yd round each living guard (8 yd round Dextren's trio); the
        // Flurry darkens any lantern its cone touches for 6 s; outside the light 20% every 2 s.
        float constexpr kLanternRadiusYd = DungeonKit::kLanternRadiusYd;
        float constexpr kLanternWideRadiusYd = DungeonKit::kLanternWideRadiusYd;
        std::uint32_t constexpr kLanternDarkMs = DungeonKit::kLanternDarkMs;
        float constexpr kLanternHitRadiusYd = 1.f;          // the Flurry touches the lantern (the guard who holds it)
        float constexpr kRoomChokePct = 20.f;
        std::uint32_t constexpr kRoomChokeTickMs = 2000;
        float constexpr kHoldReachYd = 6.f;                 // a guard holding his ground hits Bazil within this
        // BT3 at Lights Out: he dashes to the dark spot nearest him on these rings ("out of the light").
        inline constexpr std::array<float, 3> kDarkRingsYd{ { 6.f, 9.f, 12.f } };
        std::uint32_t constexpr kDarkRingSteps = 12;        // every 30 degrees
        static_assert(kLanternDarkMs == 6000, "SP: dark for 6 s");
        static_assert(kRoomChokePct == StockadeBazil::Tune::kChokePct.heroic, "SP: the heroic choke, 20%");

        // HM9: marks past the fight's players fall on guards (D6 counts the players alive; SP "past five").
        std::uint32_t constexpr kGuardMarkWarnMs = StockadeBazil::Tune::kMarkWarnMs;

        // The package's polls.
        std::uint32_t constexpr kPollMs = 250;

        static_assert(kBarMs >= StockadeRework::kWarningFloorMs, "rule 24: the lieutenants' bars");
        static_assert(kScoopMs >= StockadeRework::kWarningFloorMs, "rule 24: the Brute's scoop");
        static_assert(kBashDelayMs < kScoopMs, "a bash lands inside the Brute's scoop (a throw in flight is too late)");
        static_assert(kGuardMarkWarnMs >= StockadeRework::kWarningFloorMs, "rule 24: a guard's mark");
    }

    // The health thresholds the package names (BazilFight::HealthThresholds), highest first.
    inline std::vector<float> HealthThresholds()
    {
        return { Tune::kLieutenantPct, Tune::kMarzonPct, Tune::kLightsOutPct };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM1 the stream
    // ----------------------------------------------------------------------------------------------------------------

    // The k-th stream rioter (0-based) is due this long after the pull (before RB-17's late catch-up).
    constexpr std::uint64_t StreamDueMs(std::uint32_t k)
    {
        return Tune::kStreamFirstMs + std::uint64_t(k) * Tune::kStreamEveryMs;
    }

    // Rioters a minute (SP: 12, against about 5 on heroic).
    constexpr std::uint32_t StreamPerMinute()
    {
        return 60000 / Tune::kStreamEveryMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM2 the duels and the slack
    // ----------------------------------------------------------------------------------------------------------------

    // Hamhock's trio holds two duels at once (Broad Shoulders), the rest one.
    constexpr std::uint8_t DuelCapacityOf(std::uint32_t trio)
    {
        return trio == StockadeRework::TRIO_HAMHOCK ? Tune::kHamhockDuels : std::uint8_t(1);
    }

    // The places for rioters a rescued mask gives (SP: "with 12 guards and Hamhock's trio whole there are 15").
    constexpr std::uint32_t DuelPlaces(std::uint32_t mask)
    {
        std::uint32_t places = 0;
        for (std::uint32_t bit = 0; bit < StockadeRework::kHostageCount; ++bit)
            if (mask & (1u << bit))
                places += DuelCapacityOf(StockadeRework::TrioOfBit(bit));
        return places;
    }

    // When the first guard is in danger with nobody helping (SP "Slack": the stream fills every place, then the next
    // rioter is loose; the first duel times out 30 s after it began): the first duel starts with the first rioter.
    constexpr std::uint64_t FirstDuelTimesOutMs()
    {
        return StreamDueMs(0) + Tune::kDuelMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM4 the perk clocks: once per period per living guard of the trio (the trio's period divided by its living)
    // ----------------------------------------------------------------------------------------------------------------
    class PerkClock
    {
    public:
        explicit PerkClock(std::uint32_t periodMs = 0) : _periodMs(periodMs) { }

        // The gap between two uses with `living` guards of the trio (0: none alive, never).
        std::uint32_t GapMs(std::uint32_t living) const { return living ? _periodMs / living : 0; }

        bool Ready(std::uint64_t nowMs, std::uint32_t living) const
        {
            if (!living)
                return false;
            return !_used || nowMs >= _lastMs + GapMs(living);
        }

        void Use(std::uint64_t nowMs)
        {
            _used = true;
            _lastMs = nowMs;
            ++_uses;
        }

        std::uint32_t Uses() const { return _uses; }
        std::uint64_t LastMs() const { return _lastMs; }

        void Reset()
        {
            _used = false;
            _lastMs = 0;
            _uses = 0;
        }

    private:
        std::uint32_t _periodMs = 0;
        std::uint64_t _lastMs = 0;
        std::uint32_t _uses = 0;
        bool _used = false;
    };

    // Dextren's torch: the (guard, cloud) pair nearest each other; nullopt with no guard or no cloud.
    struct TorchPick
    {
        std::size_t guard = 0;
        std::uint32_t cloudId = 0;
        float distanceYd = 0.f;
    };

    inline std::optional<TorchPick> PickTorch(std::span<Vec2 const> guards,
        std::vector<StockadeBazil::CloudSpot> const& clouds)
    {
        std::optional<TorchPick> best;
        for (std::size_t g = 0; g < guards.size(); ++g)
            for (StockadeBazil::CloudSpot const& c : clouds)
            {
                float const d = DungeonKit::Distance(guards[g], c.at);
                if (!best || d < best->distanceYd)
                    best = TorchPick{ g, c.id, d };
            }
        return best;
    }

    // Kam's leftover bombs land on the rioters within 5 yd of the door's entry.
    inline bool InBombReach(Vec2 rioter)
    {
        return DungeonKit::Distance(rioter, StockadeRework::kRioterEntry.XY()) <= Tune::kBombRadiusYd;
    }

    // A guard standing in a cloud (before Lights Out): the choke look at 7 s, dead at 10 s; out of it, the clock
    // starts again.
    enum class CloudStep : std::uint8_t
    {
        Clear,
        Choking,
        Dead,
    };

    class GuardCloudClock
    {
    public:
        CloudStep Update(bool inCloud, std::uint32_t diff)
        {
            if (!inCloud)
            {
                _ms = 0;
                return CloudStep::Clear;
            }
            _ms += diff;
            if (_ms >= Tune::kGuardCloudKillMs)
                return CloudStep::Dead;
            return _ms >= Tune::kGuardCloudWarnMs ? CloudStep::Choking : CloudStep::Clear;
        }

        std::uint32_t InCloudMs() const { return _ms; }
        void Reset() { _ms = 0; }

    private:
        std::uint32_t _ms = 0;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // HM5 the lieutenants
    // ----------------------------------------------------------------------------------------------------------------
    enum class Trick : std::uint8_t
    {
        Execution,      // the Headsman (Targorr)
        Gnaw,           // the Bottle Man (Dextren)
        KegSpark,       // the Sapper (Kam)
        Toss,           // the Brute (Hamhock)
    };

    struct LieutenantInfo
    {
        std::uint32_t entry;
        Trick trick;
        char const* key;        // the log and `.dbtest` key
    };

    // Dungeon order (ruling 2: Targorr, the west wing's Dextren, the east wing's Kam and Hamhock).
    inline constexpr std::array<LieutenantInfo, 4> kLieutenants{ {
        { StockadeRework::NPC_HEADSMAN, Trick::Execution, "headsman" },
        { StockadeRework::NPC_BOTTLE_MAN, Trick::Gnaw, "bottleman" },
        { StockadeRework::NPC_SAPPER, Trick::KegSpark, "sapper" },
        { StockadeRework::NPC_BRUTE, Trick::Toss, "brute" },
    } };

    constexpr std::optional<std::size_t> LieutenantIndex(std::uint32_t entry)
    {
        for (std::size_t i = 0; i < kLieutenants.size(); ++i)
            if (kLieutenants[i].entry == entry)
                return i;
        return std::nullopt;
    }

    // The k-th lieutenant arrives this long after the 70% crossing.
    constexpr std::uint64_t LieutenantArrivalMs(std::uint64_t crossedMs, std::uint32_t k)
    {
        return crossedMs + std::uint64_t(k) * Tune::kLieutenantEveryMs;
    }

    // A trick's victim among the living free guards (rule 43): one no other trick, Stalk or mark holds, the nearest;
    // with none unheld, the nearest of all. nullopt: no candidate.
    struct VictimCandidate
    {
        std::uint64_t key = 0;
        float distanceYd = 0.f;
        bool held = false;          // already the victim of a trick, a Stalk or a guard mark
    };

    inline std::optional<std::size_t> PickTrickVictim(std::span<VictimCandidate const> candidates)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            VictimCandidate const& c = candidates[i];
            if (!best)
            {
                best = i;
                continue;
            }
            VictimCandidate const& b = candidates[*best];
            bool better = false;
            if (c.held != b.held)
                better = !c.held;
            else if (c.distanceYd != b.distanceYd)
                better = c.distanceYd < b.distanceYd;
            else
                better = c.key < b.key;
            if (better)
                best = i;
        }
        return best;
    }

    // The Sapper's keg: beside the guard, toward the hall's center (on the floor).
    inline Vec2 KegSpot(Vec2 guard)
    {
        Vec2 const center = StockadeRework::kHamhockHallCenter;
        if (DungeonKit::Distance(guard, center) <= Tune::kKegOffsetYd)
            return DungeonKit::Advance(guard, 0.f, Tune::kKegOffsetYd);
        return DungeonKit::Advance(guard, DungeonKit::BearingTo(guard, center), Tune::kKegOffsetYd);
    }

    // The spark's start: a straight run to the keg on the hall's floor, out of the open-frame props (rule 50): first
    // toward the hall's center, then 45, 90, 135 and 180 degrees either side, at 14 yd, then at 10 yd; the hall's
    // center when nothing fits.
    inline Vec2 SparkStart(Vec2 keg)
    {
        Vec2 const center = StockadeRework::kHamhockHallCenter;
        float const toward = DungeonKit::Distance(keg, center) < 0.1f ? 0.f : DungeonKit::BearingTo(keg, center);
        float const quarter = DungeonKit::kPi / 4.f;
        float const turns[] = { 0.f, quarter, -quarter, 2.f * quarter, -2.f * quarter, 3.f * quarter, -3.f * quarter,
            DungeonKit::kPi };
        for (float const yd : { Tune::kSparkRunYd, Tune::kSparkRunShortYd })
            for (float const turn : turns)
            {
                Vec2 const p = DungeonKit::Advance(keg, toward + turn, yd);
                if (StockadeBazil::OnHallFloor(p) && !StockadeRework::InsideProp(p))
                    return p;
            }
        return center;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM6 / HM7 the Stalk and the Pin
    // ----------------------------------------------------------------------------------------------------------------

    // The Pin is earned by four or more free guards (no duel) at the Stalk's start.
    constexpr bool PinnedAtStart(std::uint32_t idleFreeGuards)
    {
        return idleFreeGuards >= Tune::kPinGuards;
    }

    // One Stalk: from its start the group's damage on him counts for 8 s; 11,250 breaks it (the guard lives). He
    // breaks off once it is decided when not pinned; pinned, he cannot leave until 5 s after the 8 s.
    class StalkWindow
    {
    public:
        void Start(std::uint64_t nowMs, bool pinned)
        {
            _startMs = nowMs;
            _pinned = pinned;
            _dealt = 0;
            _running = true;
            _broken = false;
        }

        // The group's damage (players and what they control) while the window is open; later hits do not count.
        void Add(std::uint64_t nowMs, std::uint32_t damage)
        {
            if (!_running || nowMs >= _startMs + Tune::kStalkMs)
                return;
            _dealt += damage;
            if (_dealt >= Tune::kStalkWindow)
                _broken = true;
        }

        bool Running() const { return _running; }
        bool Pinned() const { return _running && _pinned; }
        bool Broken() const { return _broken; }
        std::uint64_t Dealt() const { return _dealt; }
        std::uint64_t StartMs() const { return _startMs; }

        // The guard's fate is decided: broken (he lives), or the 8 s are over.
        bool Decided(std::uint64_t nowMs) const { return _running && (_broken || nowMs >= _startMs + Tune::kStalkMs); }
        bool GuardDies(std::uint64_t nowMs) const { return _running && !_broken && nowMs >= _startMs + Tune::kStalkMs; }

        // He may go back into the smoke: decided, and past the Pin's hold when pinned.
        bool MayLeave(std::uint64_t nowMs) const
        {
            if (!Decided(nowMs))
                return false;
            return !_pinned || nowMs >= _startMs + Tune::kStalkMs + Tune::kPinExtraMs;
        }

        void End() { _running = false; }

    private:
        std::uint64_t _startMs = 0;
        std::uint64_t _dealt = 0;
        bool _pinned = false;
        bool _running = false;
        bool _broken = false;
    };

    // The guard a Stalk marks: in clear air (SP: he stands over him in clear air), not held by a trick or a mark first,
    // the least recently stalked (rule 46), then the lowest key. nullopt: nobody in clear air.
    struct StalkCandidate
    {
        std::uint64_t key = 0;
        bool clearAir = true;
        bool held = false;
        std::uint64_t lastStalkedMs = 0;    // 0: never
    };

    inline std::optional<std::size_t> PickStalkGuard(std::span<StalkCandidate const> candidates)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            StalkCandidate const& c = candidates[i];
            if (!c.clearAir)
                continue;
            if (!best)
            {
                best = i;
                continue;
            }
            StalkCandidate const& b = candidates[*best];
            bool better = false;
            if (c.held != b.held)
                better = !c.held;
            else if (c.lastStalkedMs != b.lastStalkedMs)
                better = c.lastStalkedMs < b.lastStalkedMs;
            else
                better = c.key < b.key;
            if (better)
                best = i;
        }
        return best;
    }

    // Where Marzon stands over a guard: beside him toward the hall's center.
    inline Vec2 MarzonSpot(Vec2 guard)
    {
        Vec2 const center = StockadeRework::kHamhockHallCenter;
        if (DungeonKit::Distance(guard, center) <= Tune::kMarzonStandYd)
            return DungeonKit::Advance(guard, 0.f, Tune::kMarzonStandYd);
        return DungeonKit::Advance(guard, DungeonKit::BearingTo(guard, center), Tune::kMarzonStandYd);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM8 Lights Out
    // ----------------------------------------------------------------------------------------------------------------

    // A guard's light: 8 yd for Dextren's trio, 5 yd for the rest.
    constexpr float LanternRadiusOf(std::uint32_t trio)
    {
        return trio == StockadeRework::TRIO_DEXTREN ? Tune::kLanternWideRadiusYd : Tune::kLanternRadiusYd;
    }

    struct LightCircle
    {
        Vec2 at;
        float radius = Tune::kLanternRadiusYd;
    };

    inline bool InAnyLight(std::span<LightCircle const> lights, Vec2 p)
    {
        for (LightCircle const& l : lights)
            if (DungeonKit::Distance(l.at, p) <= l.radius)
                return true;
        return false;
    }

    // The Flurry (90 degrees, 8 yd, s7 #24 A) puts out a lantern it touches: the guard who holds it, judged as a 1 yd
    // circle on him (the protect list spares the same unit, RB-36).
    inline bool FlurryDarkens(Vec2 apex, float facing, float coneDeg, float lengthYd, Vec2 lantern)
    {
        return StockadeBazil::ConeTouchesCircle(apex, facing, coneDeg, lengthYd, lantern, Tune::kLanternHitRadiusYd);
    }

    // BT3 at Lights Out: the dark spot nearest him on the rings (6, 9, 12 yd, every 30 degrees from his facing) on the
    // hall's floor and out of the props; nullopt when every candidate is lit (D6 then takes the nearest cloud).
    inline std::optional<Vec2> DarkSpot(Vec2 from, float facing, std::span<LightCircle const> lights)
    {
        for (float const yd : Tune::kDarkRingsYd)
            for (std::uint32_t step = 0; step < Tune::kDarkRingSteps; ++step)
            {
                // 0, +30, -30, +60, -60, ... degrees from his facing
                float const k = float((step + 1) / 2) * DungeonKit::kTwoPi / float(Tune::kDarkRingSteps);
                float const turn = (step % 2) ? k : -k;
                Vec2 const p = DungeonKit::Advance(from, facing + turn, yd);
                if (!StockadeBazil::OnHallFloor(p) || StockadeRework::InsideProp(p) || InAnyLight(lights, p))
                    continue;
                return p;
            }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // HM9 marks on guards
    // ----------------------------------------------------------------------------------------------------------------

    // The guards the marks past the players fall on: not held by a trick or a Stalk first (rule 46), then the least
    // recently marked, then the lowest key. Returns indexes into `candidates`, at most `count`.
    struct MarkCandidate
    {
        std::uint64_t key = 0;
        bool held = false;
        std::uint64_t lastMarkedMs = 0;     // 0: never
    };

    inline std::vector<std::size_t> PickMarkGuards(std::span<MarkCandidate const> candidates, std::uint32_t count)
    {
        std::vector<std::size_t> order(candidates.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        std::sort(order.begin(), order.end(), [&candidates](std::size_t a, std::size_t b)
        {
            MarkCandidate const& x = candidates[a];
            MarkCandidate const& y = candidates[b];
            if (x.held != y.held)
                return !x.held;
            if (x.lastMarkedMs != y.lastMarkedMs)
                return x.lastMarkedMs < y.lastMarkedMs;
            return x.key < y.key;
        });
        if (order.size() > count)
            order.resize(count);
        return order;
    }

    // The marks of D6's cast `castIndex` (0-based) that spill onto guards with `players` alive (SP: past five; with
    // five players the sixth cast, at 120 s, puts one on a guard, then one more each cast).
    constexpr std::uint32_t GuardMarks(std::uint32_t castIndex, std::uint32_t players)
    {
        return StockadeBazil::SplitMarks(StockadeBazil::MarkCount(StockadeBazil::Mode::HardMode, castIndex),
            players).extra;
    }
}

#endif

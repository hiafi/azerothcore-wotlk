/*
 * mod-dungeon-bosses, Stormwind Stockade D1: Targorr the Dread (1696), pure half (no engine headers;
 * tests/stockade_targorr_test.cpp). Build spec docs/dungeons/stormwind-stockade-rework.md "Targorr the Dread"
 * (TG1-TG6), handoff section 3.5 D1 digest, 3.6 (numbers), 3.8 (his room), section 10 (rulings).
 *
 * What lives here: his spell ids (inside StockadeRework::kSpellsTargorr; apps/dbc-tools
 * source/npcs/stormwind_stockade/targorr.py declares the same ids), his text groups, the drill tags he registers
 * with, every percent and timer (`namespace Tune`, rule 24), the beat clock (rule 11, RB-17), the Execution's guard
 * order (TG3: left to right; normal each guard once, heroic a saved guard back in the row), the shield's size (TG2),
 * Blood on the Axe's cap (TG3), the Chop lane (TG1: 5 x 20 from him through a player's spot, clipped to the room), the
 * stand spot of the run and the Execution trick's phase machine (HostageTricks.h Execution; HostageTrickExecution.cpp
 * drives it for Targorr and for the hard mode's Headsman).
 */

#ifndef MOD_DUNGEON_BOSSES_STOCKADE_TARGORR_LOGIC_H
#define MOD_DUNGEON_BOSSES_STOCKADE_TARGORR_LOGIC_H

#include "DungeonKitLogic.h"
#include "StockadeRework.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace StockadeTargorr
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using StockadeRework::kSpellsTargorr;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (216580-216593; targorr.py). 216594-216639 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum TargorrSpells : std::uint32_t
    {
        SPELL_CHOP_CAST         = kSpellsTargorr.first + 0,     // TG1 the 2 s bar (Physical, must land)
        SPELL_CHOP_HIT          = kSpellsTargorr.first + 1,     // TG1 / TG4 the lane's hit (resolve copy, Physical)
        SPELL_HEADSMANS_GUARD   = kSpellsTargorr.first + 2,     // TG2 the absorb (script amount), SV 8024
        SPELL_GUARD_RAISE       = kSpellsTargorr.first + 3,     // TG2 the raise flash (SV 345)
        SPELL_EXECUTION         = kSpellsTargorr.first + 4,     // TG3 the 5 s Shadow self channel (kickable)
        SPELL_EXECUTION_KILL    = kSpellsTargorr.first + 5,     // TG3 the blow on the victim (SV 121)
        SPELL_STAGGERED         = kSpellsTargorr.first + 6,     // TG3 3 s DUMMY (the stun is SetControlled), SV 6859
        SPELL_STAGGER_SHAKE     = kSpellsTargorr.first + 7,     // TG3 the knockdown shake (SV 522)
        SPELL_BLOOD_ON_THE_AXE  = kSpellsTargorr.first + 8,     // TG3 +15% damage done a stack
        SPELL_DRAGGED_GRIP      = kSpellsTargorr.first + 9,     // TG3 heroic: the grip's chain look (SV 10906)
        SPELL_DRAGGED_STUN      = kSpellsTargorr.first + 10,    // TG3 heroic: the 2 s stun on the gripped player
        SPELL_ON_THE_BLOCK      = kSpellsTargorr.first + 11,    // TG3 the victim's mark: the channel's 5 s clock
        SPELL_SHATTER           = kSpellsTargorr.first + 12,    // TG2 heroic: 15% to every player at the break
        SPELL_SHATTER_LOOK      = kSpellsTargorr.first + 13,    // TG2 heroic: the Ground Slam ring on him (SV 8083)
    };
    std::uint32_t constexpr kSpellsUsed = 14;

    // Stock spells kept (section 7 #30 a; SmartAI 1696 rows 0-1 are dropped by the S0 rev and cast here instead).
    std::uint32_t constexpr SPELL_DUAL_WIELD = 674;     // passive, cast out of combat (stock row 0)
    std::uint32_t constexpr SPELL_ENRAGE = 8599;        // TG5, cast as stock (stock row 1)
    std::uint32_t constexpr SPELL_THRASH = 3417;        // creature_template_addon (untouched; information)

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (rule 33: 0-based as SP prints them; 1696 group 0 stock). The guard's two lines sit on the shared hostage
    // entry 301520 in D1's own groups 10 and 11 (the spec's lines 7 and 8), apart from the other bosses' guard lines.
    // ----------------------------------------------------------------------------------------------------------------
    enum TargorrTexts : std::uint8_t
    {
        EMOTE_FRENZY        = 0,    // stock "%s goes into a frenzy!" (TG5)
        EMOTE_CHOP          = 1,    // "%s turns on $n and raises both axes!" (TG1)
        YELL_EXECUTION      = 2,    // "Your turn, guardsman!" (TG3 on a guard)
        EMOTE_SHIELD        = 3,    // "%s braces behind his guard. Break it!" (TG2)
        YELL_AGGRO          = 4,    // "The Executioner is back at work!"
        YELL_NEXT           = 5,    // "Next!" (a completed Execution)
        EMOTE_BLOCK         = 6,    // "%s drags $n to the block!" (TG3 heroic on a player)
    };
    enum GuardTexts : std::uint8_t
    {
        GUARD_YELL_FREE     = 10,   // spec line 7: "The chains are off! For Stormwind!" (TG5)
        GUARD_SAY_SAVED     = 11,   // spec line 8: "Light bless you, stranger." (saved from an Execution)
    };

    // The drill tags of G1's `stockade-shapes` row 1 (mod-boss-mechanics src/MechanicDrill.h kStkTag*, G1's numbers):
    // the registry shapes carry them so a sweep reads the boss's lanes as the drill's.
    std::uint32_t constexpr kTagChop = 450;         // kStkTagChop: the TG1 lane
    std::uint32_t constexpr kTagChopChain = 451;    // kStkTagChopChain: the TG4 chained lanes

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // TG1 Executioner's Chop
        inline constexpr NH<float> kChopPct{ 40.f, 60.f };      // of the reference row (the tank row on the tank)
        float constexpr kChopWidthYd = 5.f;
        float constexpr kChopLengthYd = 20.f;
        std::uint32_t constexpr kChopCastMs = 2000;
        std::uint32_t constexpr kChopFirstMs = 8000;
        std::uint32_t constexpr kChopEveryMs = 12000;
        std::uint32_t constexpr kChopFrenzyEveryMs = 8000;     // after TG5
        // Rule 42 (RB-66): the Chop is held while an Execution runs (normal: the spec; heroic: TG4 owns the lanes
        // inside the channel); once the Execution ends it comes no sooner than this. An unruled switch constant.
        std::uint32_t constexpr kChopRestartAfterExecutionMs = 4000;
        std::uint32_t constexpr kRetryMs = 1000;               // a refused bar or pick tries again (rule 15)

        // TG2 Headsman's Guard. Normal: the spec's flat 740 (user ruling 2026-12-06 on D1 question 1 A: not 4% of the
        // x2.0 health, which left no kick window at the spec's DPS). Heroic: a percent of his max health (SP 381).
        std::uint32_t constexpr kShieldFlatNormal = 740;
        float constexpr kShieldPctHeroicFirst = 2.f;
        float constexpr kShieldPctHeroicStep = 0.5f;            // per earlier Execution, no cap (heroic)
        // Rule 48: the technical ceiling of the heroic growth (a shield past his whole health means nothing), logged
        // when reached; never a design cap.
        float constexpr kShieldPctCeiling = 100.f;
        float constexpr kShatterPct = 15.f;                     // heroic: every player at the break, no Weakened

        // TG3 Execution
        std::uint32_t constexpr kExecutionFirstMs = 15000;
        inline constexpr NH<std::uint32_t> kExecutionEveryMs{ 25000, 20000 };
        std::uint32_t constexpr kExecutionMaxNormal = 3;       // each guard once; none after TG5
        std::uint32_t constexpr kChannelMs = 5000;
        std::uint32_t constexpr kStaggerMs = 3000;
        float constexpr kStandOffYd = 2.5f;                     // he stands this far in front of his victim
        float constexpr kArriveYd = 1.f;
        std::uint32_t constexpr kRunTimeoutMs = 4000;          // RB-4: a blocked run starts the channel where he is
        std::uint32_t constexpr kChannelRetryMs = 1000;        // rule 15: a refused channel tries again in 1 s
        std::uint32_t constexpr kChannelGiveUpMs = 3000;       // refused this long: the round is stopped
        std::uint32_t constexpr kChannelEarlyEndMs = 300;      // the channel gone this early with no callback
        inline constexpr NH<std::uint32_t> kBloodCap{ 3, 0 };   // 0: no design cap (heroic)
        float constexpr kBloodPctPerStack = 15.f;
        std::uint32_t constexpr kBloodTechnicalCeiling = 255;  // rule 48 / 25: the client's stack counter

        // TG3 heroic: a player on the block when no guard is chained
        std::uint32_t constexpr kGripStunMs = 2000;
        std::uint32_t constexpr kGripLandMs = 1000;            // the jump lands before the run starts
        float constexpr kGripSpeedXY = 30.f;
        float constexpr kGripMinSpeedZ = 6.f;

        // TG4 heroic: three chained Chops inside each channel, 1.5 s apart, the next as the last lands
        std::uint32_t constexpr kChainChops = 3;
        std::uint32_t constexpr kChainStepMs = 1500;

        // TG5 Frenzy
        float constexpr kFrenzyPct = 30.f;

        std::uint32_t constexpr kReassertMs = 1000;            // rule 25: Blood on the Axe's stacks every second

        static_assert(kChopCastMs >= StockadeRework::kWarningFloorMs, "TG1 warning under the 1.5 s floor");
        static_assert(kChainStepMs >= StockadeRework::kWarningFloorMs, "TG4 warning under the 1.5 s floor");
        static_assert(kChannelMs >= StockadeRework::kWarningFloorMs, "TG3 warning under the 1.5 s floor");
        static_assert(kChainChops * kChainStepMs <= kChannelMs, "TG4: the third lane lands inside the channel");
        static_assert(kChopFirstMs < kExecutionFirstMs, "TG1 comes before the first Execution");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Beats (rule 11, RB-17): the next due time never starves another beat
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint32_t periodMs, std::uint64_t nowMs)
    {
        return std::max<std::uint64_t>(dueMs + periodMs, nowMs + periodMs / 2);
    }

    constexpr std::uint32_t ChopEveryMs(bool frenzied)
    {
        return frenzied ? Tune::kChopFrenzyEveryMs : Tune::kChopEveryMs;
    }

    // Rule 42: after an Execution ends at `endMs`, the Chop's next due time.
    constexpr std::uint64_t ChopDueAfterExecution(std::uint64_t dueMs, std::uint64_t endMs)
    {
        return std::max<std::uint64_t>(dueMs, endMs + Tune::kChopRestartAfterExecutionMs);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG3: may another Execution start, and on whom
    // ----------------------------------------------------------------------------------------------------------------

    // Normal: at most three, none after TG5. Heroic: no end.
    constexpr bool ExecutionAllowed(bool heroic, bool frenzied, std::uint32_t executionsStarted)
    {
        if (heroic)
            return true;
        return !frenzied && executionsStarted < Tune::kExecutionMaxNormal;
    }

    // The next chained guard (guard index 0 to 2, left to right as seen facing north: y 5.155 first). `chained` is the
    // 3-bit mask of the guards alive and still kneeling in chains; `tried` the guards an Execution already started on
    // this pull. Normal: the first chained guard not tried (each guard once). Heroic: the next chained guard after the
    // last one (a saved guard goes back in the row; the row wraps). nullopt: nobody chained (heroic: a player).
    constexpr std::optional<std::uint32_t> NextGuard(bool heroic, std::uint32_t chained, std::uint32_t tried,
        std::optional<std::uint32_t> last)
    {
        std::uint32_t const n = StockadeRework::kGuardsPerTrio;
        if (!heroic)
        {
            for (std::uint32_t g = 0; g < n; ++g)
                if ((chained & (1u << g)) && !(tried & (1u << g)))
                    return g;
            return std::nullopt;
        }
        std::uint32_t const start = last ? (*last + 1) % n : 0;
        for (std::uint32_t i = 0; i < n; ++i)
        {
            std::uint32_t const g = (start + i) % n;
            if (chained & (1u << g))
                return g;
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG2: the shield
    // ----------------------------------------------------------------------------------------------------------------

    struct ShieldSize
    {
        float pct = 0.f;
        bool ceilingHit = false;    // rule 48: log it
    };

    // Heroic: 2% plus 0.5% per earlier Execution (`earlier`: Executions started before this one), no cap. Normal: 0
    // (the shield is the flat Tune::kShieldFlatNormal; ShieldFor).
    constexpr ShieldSize ShieldPct(bool heroic, std::uint32_t earlier)
    {
        if (!heroic)
            return { 0.f, false };
        float const pct = Tune::kShieldPctHeroicFirst + Tune::kShieldPctHeroicStep * float(earlier);
        if (pct >= Tune::kShieldPctCeiling)
            return { Tune::kShieldPctCeiling, true };
        return { pct, false };
    }

    // The absorb amount for `pct` of `maxHealth` (rounded up, at least 1).
    inline std::uint32_t ShieldAbsorb(std::uint32_t maxHealth, float pct)
    {
        double const amount = std::ceil(double(maxHealth) * double(pct) / 100.0);
        return std::max<std::uint32_t>(1u, std::uint32_t(std::min(amount, 2147483647.0)));
    }

    // The round's absorb: normal the flat 740, heroic its percent of `maxHealth`.
    inline std::uint32_t ShieldFor(bool heroic, std::uint32_t earlier, std::uint32_t maxHealth)
    {
        if (!heroic)
            return Tune::kShieldFlatNormal;
        return ShieldAbsorb(maxHealth, ShieldPct(true, earlier).pct);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG3: Blood on the Axe
    // ----------------------------------------------------------------------------------------------------------------

    struct BloodStep
    {
        std::uint32_t stacks = 0;
        bool ceilingHit = false;    // rule 48: the technical ceiling (log it)
    };

    // A completed Execution adds a stack: capped at 3 on normal, uncapped on heroic up to the client's counter.
    constexpr BloodStep BloodAfter(std::uint32_t stacks, bool heroic)
    {
        std::uint32_t const cap = Tune::kBloodCap(heroic);
        std::uint32_t const limit = cap ? cap : Tune::kBloodTechnicalCeiling;
        if (stacks >= limit)
            return { limit, !cap };
        return { stacks + 1, !cap && stacks + 1 >= limit };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG1 / TG4: the lane, and the run's stand spot
    // ----------------------------------------------------------------------------------------------------------------

    // The Chop: 5 yd wide, 20 yd long from `from` through `target`'s spot (the target may stand nearer or farther:
    // the lane is 20 yd either way), stopped 0.5 yd short of his room's wall (section 3.8).
    inline DungeonKit::LinePath ChopPath(Vec2 from, Vec2 target, float facing, float z)
    {
        static DungeonKit::Arena const room = StockadeRework::TargorrArena();
        float const overrun = Tune::kChopLengthYd - DungeonKit::Distance(from, target);
        return DungeonKit::LineStrikePath(from, target, overrun, facing, &room, z);
    }

    // Where the executioner stands for his channel: `standOff` yd in front of the victim. A kneeling guard: along the
    // way he faces (`victimFacing`); a player (no facing given): toward the owner. The owner's own spot when the victim
    // stands on him.
    inline Vec2 StandSpot(Vec2 victim, std::optional<float> victimFacing, Vec2 owner, float standOff)
    {
        if (victimFacing)
            return DungeonKit::Advance(victim, *victimFacing, standOff);
        if (DungeonKit::Distance(victim, owner) < 0.01f)
            return owner;
        return DungeonKit::Advance(victim, DungeonKit::BearingTo(victim, owner), standOff);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Execution trick's phase machine (HostageTricks.h Execution; HostageTrickExecution.cpp is its engine half)
    //
    //   Idle -> Run (he walks to the stand spot; RB-4: a 4 s timeout) -> Brace (face, shield, channel; a refused
    //   channel retries each second and gives up after 3 s) -> Channel (5 s on the trick's own clock) -> either Idle
    //   (the victim dies: Outcome::VictimDied) or, on a kick once the shield is down, Stagger (3 s; Outcome::Saved at
    //   the kick) -> Idle. Stop / Clear from any phase -> Idle (Stopped / Cleared).
    // ----------------------------------------------------------------------------------------------------------------
    enum class ExecPhase : std::uint8_t
    {
        Idle,
        Run,
        Brace,
        Channel,
        Stagger,
    };

    inline char const* ExecPhaseName(ExecPhase p)
    {
        switch (p)
        {
            case ExecPhase::Idle:
                return "idle";
            case ExecPhase::Run:
                return "run";
            case ExecPhase::Brace:
                return "brace";
            case ExecPhase::Channel:
                return "channel";
            case ExecPhase::Stagger:
                return "stagger";
            default:
                return "?";
        }
    }

    enum class ExecTick : std::uint8_t
    {
        None,
        RunTimedOut,        // Run -> Brace (he channels where he stands)
        BraceGaveUp,        // Brace -> Idle (Outcome::Stopped)
        ChannelDone,        // Channel -> Idle (the victim dies)
        StaggerOver,        // Stagger -> Idle (back to the tank)
    };

    class ExecutionFlow
    {
    public:
        explicit ExecutionFlow(std::uint32_t channelMs = Tune::kChannelMs, std::uint32_t staggerMs = Tune::kStaggerMs)
            : _channelMs(channelMs), _staggerMs(staggerMs)
        {
        }

        ExecPhase Phase() const { return _phase; }
        bool Running() const { return _phase != ExecPhase::Idle; }
        bool Channeling() const { return _phase == ExecPhase::Channel; }
        std::uint64_t PhaseStartMs() const { return _phaseStartMs; }
        std::uint64_t ChannelStartMs() const { return _channelStartMs; }
        std::uint64_t ChannelEndMs() const { return _channelStartMs + _channelMs; }
        std::uint32_t ChannelMs() const { return _channelMs; }

        // False: already running.
        bool Start(std::uint64_t now, bool run)
        {
            if (Running())
                return false;
            Enter(run ? ExecPhase::Run : ExecPhase::Brace, now);
            return true;
        }

        // Run -> Brace once he stands at the spot.
        bool Arrive(std::uint64_t now)
        {
            if (_phase != ExecPhase::Run)
                return false;
            Enter(ExecPhase::Brace, now);
            return true;
        }

        // Brace -> Channel when the channel took.
        bool ChannelStarted(std::uint64_t now)
        {
            if (_phase != ExecPhase::Brace)
                return false;
            Enter(ExecPhase::Channel, now);
            _channelStartMs = now;
            return true;
        }

        // A kick (or any interrupt) landed. Only a channel whose shield is down can be stopped this way (the shield's
        // immunity refuses it otherwise): Channel -> Stagger, true. False: ignored.
        bool Kick(std::uint64_t now, bool shieldUp)
        {
            if (_phase != ExecPhase::Channel || shieldUp)
                return false;
            Enter(ExecPhase::Stagger, now);
            return true;
        }

        // The clock: the run's timeout, the brace's give-up, the channel's end, the stagger's end.
        ExecTick Update(std::uint64_t now)
        {
            switch (_phase)
            {
                case ExecPhase::Run:
                    if (now >= _phaseStartMs + Tune::kRunTimeoutMs)
                    {
                        Enter(ExecPhase::Brace, now);
                        return ExecTick::RunTimedOut;
                    }
                    return ExecTick::None;
                case ExecPhase::Brace:
                    if (now >= _phaseStartMs + Tune::kChannelGiveUpMs)
                    {
                        Enter(ExecPhase::Idle, now);
                        return ExecTick::BraceGaveUp;
                    }
                    return ExecTick::None;
                case ExecPhase::Channel:
                    if (now >= ChannelEndMs())
                    {
                        Enter(ExecPhase::Idle, now);
                        return ExecTick::ChannelDone;
                    }
                    return ExecTick::None;
                case ExecPhase::Stagger:
                    if (now >= _phaseStartMs + _staggerMs)
                    {
                        Enter(ExecPhase::Idle, now);
                        return ExecTick::StaggerOver;
                    }
                    return ExecTick::None;
                default:
                    return ExecTick::None;
            }
        }

        // The channel spell is gone well before the trick's clock ends it (rule 15: a cast that ended with no
        // callback). With the shield down that was an interrupt; with it up the trick casts again.
        bool ChannelVanishedEarly(std::uint64_t now) const
        {
            return _phase == ExecPhase::Channel && now + Tune::kChannelEarlyEndMs < ChannelEndMs();
        }

        void Stop(std::uint64_t now) { Enter(ExecPhase::Idle, now); }

    private:
        void Enter(ExecPhase p, std::uint64_t now)
        {
            _phase = p;
            _phaseStartMs = now;
        }

        ExecPhase _phase = ExecPhase::Idle;
        std::uint64_t _phaseStartMs = 0;
        std::uint64_t _channelStartMs = 0;
        std::uint32_t _channelMs;
        std::uint32_t _staggerMs;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // TG4 heroic: the chained Chops inside a channel (lane i is registered at channel start + i x 1.5 s and lands
    // 1.5 s later, as the next one is drawn)
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint64_t ChainChopRegisterMs(std::uint64_t channelStartMs, std::uint32_t index)
    {
        return channelStartMs + std::uint64_t(index) * Tune::kChainStepMs;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // TG5
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool FrenzyDue(bool frenzied, float healthPct)
    {
        return !frenzied && healthPct <= Tune::kFrenzyPct;
    }
}

#endif

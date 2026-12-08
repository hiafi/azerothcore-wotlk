/*
 * mod-dungeon-bosses, Dire Maul D8: Prince Tortheldrin (11486), pure half (no engine headers;
 * tests/dire_maul_prince_test.cpp). Build spec docs/dungeons/dire-maul-2-west.md "Prince Tortheldrin" (PT1-PT8, Build
 * spec 759-816), hub rulings 47-50, 112, 114 and 130; handoff section 3.5 D8 digest, 3.6 (numbers), 3.8 (the
 * Athenaeum, NAVMESH West 4), 3.9 row 8 (G1-W's tags 536-543) and section 10 (every section 7 recommendation taken).
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsPrince; apps/dbc-tools
 * source/npcs/dire_maul/prince_tortheldrin.py declares the same ids), the stream source's entry, his text groups, the
 * drill tags, every percent and timer (`namespace Tune`, rule 24), the Athenaeum (the leash, the bots' bounds, the
 * stream source's floor with the central block and the two small holes), the enchant clock with its finisher sets
 * (PT1-PT4), the beat rules that keep the Draught and Counterspell between finishers (PT5, PT7, rule 11), the stream's
 * geometry and its ledger (PT5, PT6), the numbers and the spec's sums (rule 18).
 *
 * Frame: WoW's map axes (+x north, +y west); a bearing is the angle from +x toward +y (NAVMESH: from his spawn bearing
 * 90 is the y = 641 wall 15 yd away, 270 the long open floor).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_PRINCE_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_PRINCE_LOGIC_H

#include "DireMaulRework.h"
#include "DungeonKitArena.h"
#include "DungeonKitLogic.h"
#include "DungeonKitMath.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <utility>
#include <vector>

namespace DireMaulPrince
{
    using DireMaulRework::kSpellsPrince;
    using DireMaulRework::Point3;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217780-217804; prince_tortheldrin.py). 217805-217839 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum PrinceSpells : std::uint32_t
    {
        SPELL_ENCHANT_FIRE      = kSpellsPrince.first + 0,  // PT1 the fire blades (the glow; his hits burn the tank)
        SPELL_ENCHANT_FROST     = kSpellsPrince.first + 1,  // PT1 the frost blades (his hits slow the tank 30%)
        SPELL_ENCHANT_ARCANE    = kSpellsPrince.first + 2,  // PT1 the arcane blades (his hits ignore armor)
        SPELL_BLADE_BURN        = kSpellsPrince.first + 3,  // PT1 fire: the burn a hit leaves (refflat DoT, 4 s)
        SPELL_BLADE_CHILL       = kSpellsPrince.first + 4,  // PT1 frost: the 30% slow a hit leaves (4 s)
        SPELL_FLAME_SWEEP       = kSpellsPrince.first + 5,  // PT2 the 2 s bar (the look; the registry hits)
        SPELL_FLAME_SWEEP_HIT   = kSpellsPrince.first + 6,  // PT2 the hit (resolve copy, Fire)
        SPELL_FROST_LANCE       = kSpellsPrince.first + 7,  // PT3 the 2 s bar
        SPELL_FROST_LANCE_HIT   = kSpellsPrince.first + 8,  // PT3 the hit (resolve copy, Frost, SV 7906)
        SPELL_FROST_LANCE_SLOW  = kSpellsPrince.first + 9,  // PT3 the rider: 50% slow, 4 s
        SPELL_ARCANE_STEP_BLINK = kSpellsPrince.first + 10, // PT4 the blink's look (SV 263)
        SPELL_ARCANE_STEP       = kSpellsPrince.first + 11, // PT4 the 2 s whirlwind bar (SV 8377)
        SPELL_ARCANE_STEP_HIT   = kSpellsPrince.first + 12, // PT4 the hit (resolve copy, Arcane)
        SPELL_DRAUGHT           = kSpellsPrince.first + 13, // PT5 his 8 s drink (a channel on himself)
        SPELL_STREAM_BEAM       = kSpellsPrince.first + 14, // PT5 the source's beam into him or the blocker (SV 12657)
        SPELL_STREAM_HIT        = kSpellsPrince.first + 15, // PT6 the stream's hit on a blocker (resolve copy, Arcane)
        SPELL_BORROWED_POWER    = kSpellsPrince.first + 16, // PT5 +15% damage a stack, no end (SV 4370)
        SPELL_STOLEN_POWER      = kSpellsPrince.first + 17, // PT6 the blocker: +20% damage and healing, 15 s
        SPELL_OVERCHARGED       = kSpellsPrince.first + 18, // PT6 the blocker: 60 s (normal cut to 45 s by script)
        SPELL_STARVED           = kSpellsPrince.first + 19, // PT6 him: +25% damage taken a stack, 8 s
        SPELL_COUNTERSPELL      = kSpellsPrince.first + 20, // PT7 the 2 s bar
        SPELL_COUNTER_LOCK      = kSpellsPrince.first + 21, // PT7 the interrupt and its 4 s school lockout (normal)
        SPELL_COUNTER_LOCK_H    = kSpellsPrince.first + 22, // PT7 the interrupt and its 6 s school lockout (heroic)
        SPELL_COUNTER_HIT       = kSpellsPrince.first + 23, // PT7 the hit on a caster caught (resolve copy, Arcane)
        SPELL_STREAM_SPOT       = kSpellsPrince.first + 24, // PT5 the marked spot on the source (the shaft's look)
    };
    std::uint32_t constexpr kSpellsUsed = 25;

    // Stock, kept (his SmartAI rows 2 and 3 cast them on reset; the script now does).
    std::uint32_t constexpr SPELL_DUAL_WIELD = 674;
    std::uint32_t constexpr SPELL_THRASH = 3417;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (handoff section 3.3: 301675-301679 are D8's). 301676-301679 spare (the stream's end is the Prince).
    // ----------------------------------------------------------------------------------------------------------------
    enum PrinceCreatures : std::uint32_t
    {
        NPC_STREAM_SOURCE   = 301675,   // PT5 the marked spot the stream runs from (a passive invisible stalker)
    };
    std::uint32_t constexpr NPC_PRINCE = DireMaulRework::NPC_PRINCE;     // 11486
    std::uint32_t constexpr kSpawnPrince = 248022;

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text 11486; line 0 is stock, 1-8 new: the spec's lines, hub ruling 130)
    // ----------------------------------------------------------------------------------------------------------------
    enum PrinceTexts : std::uint8_t
    {
        YELL_AGGRO          = 0,    // "Who dares disrupt the sanctity of Eldre'Thalas? Face me, cowards!" (stock)
        EMOTE_FIRE          = 1,    // "%s's blades burn." (PT1)
        EMOTE_FROST         = 2,    // "%s's blades frost over." (PT1)
        EMOTE_ARCANE        = 3,    // "%s's blades hum with arcane force." (PT1)
        YELL_DRAUGHT        = 4,    // "Immol'thar! Your prince thirsts!" (PT5)
        YELL_STOLEN         = 5,    // "Thief! That power is mine by right!" (PT6 a stream stolen)
        YELL_BORROWED       = 6,    // "Yes... ten thousand years, and it is still sweet." (PT5 a stack)
        YELL_COUNTERSPELL   = 7,    // "Your little spells bore me." (PT7)
        YELL_DEATH          = 8,    // "Without me... the chains... will not hold..."
    };
    std::uint8_t constexpr kTextGroups = 9;

    // The drill tags of G1-W's `dire-maul-west-shapes` row 8 (mod-boss-mechanics src/MechanicDrill.h kDmwTag*, the
    // G1-W report's table): the live shapes carry them so a sweep reads his shapes as the drill's. 541-543 are D8's.
    std::uint32_t constexpr kTagStream = 536;       // kDmwTagStream: the one-seat stream Soak, not Overcharged
    std::uint32_t constexpr kTagCounterspell = 537; // kDmwTagCounterspell: the Quiet window
    std::uint32_t constexpr kTagFlameSweep = 538;   // kDmwTagFlameSweep: the 10 yd half circle
    std::uint32_t constexpr kTagFrostLance = 539;   // kDmwTagFrostLance: the 4 x 30 yd lane through his tank
    std::uint32_t constexpr kTagArcaneStep = 540;   // kDmwTagArcaneStep: the 8 yd circle where he lands
    std::uint32_t constexpr kTagStreamHit = 541;    // D8 live only: the stream's hit on a blocker
    std::uint32_t constexpr kTagCounterHit = 542;   // D8 live only: Counterspell's hit on a caster caught

    // ----------------------------------------------------------------------------------------------------------------
    // The Athenaeum (NAVMESH West 4, west_prince.out, 2026-12-07): the floor z -51 to -45, x 107.2 to 213.2, y 414.2
    // to 640.8 (106 by 226, not the spec's 85 by 207); the slabs run x 107.2 to 200.2 for y 440 to 620. A central block
    // of 19 by 90 (x 144 to 163, y 494 to 584) and two small holes at (134.6, 528.7) and (123.9, 528.3). He stands 15
    // yd from the y = 641 wall (the wall comes nearer, about y 637, toward x 145) and 25.5 yd from the south wall. The
    // stair to door 179550 (z -24.6) is outside the z band.
    // ----------------------------------------------------------------------------------------------------------------
    inline Point3 constexpr kSpawn{ 132.626f, 625.913f, -48.3836f, 4.62512f };      // [DB] 248022
    float constexpr kFloorZ = -48.4f;
    float constexpr kFloorZMin = -53.f;
    float constexpr kFloorZMax = -43.f;

    struct HoleBox
    {
        float minX, maxX, minY, maxY;
    };

    inline HoleBox constexpr kBlock{ 144.f, 163.f, 494.f, 584.f };

    struct HoleDisc
    {
        Vec2 center;
        float radius;
    };
    inline std::array<HoleDisc, 2> constexpr kSmallHoles{ {
        { { 134.6f, 528.7f }, 3.5f },
        { { 123.9f, 528.3f }, 3.f },
    } };

    // The leash: the mesh's bounding box plus 1 yd (S0's first cut, tighter).
    inline Arena PrinceArena()
    {
        return Arena(ArenaRegion::Polygon({ { 106.2f, 413.2f }, { 214.2f, 413.2f }, { 214.2f, 641.8f },
            { 106.2f, 641.8f } }, kFloorZMin, kFloorZMax));
    }

    // The bots' bounds: 2 yd off the walls, the y = 641 side cut to y 634 (the nearer wall toward x 145; NAVMESH:
    // "keep placed things 3 yd off the y = 641 wall"), the east slabs' x 200.2.
    inline Arena PrinceBotArena()
    {
        return Arena(ArenaRegion::Polygon({ { 109.2f, 416.2f }, { 198.2f, 416.2f }, { 198.2f, 634.f },
            { 109.2f, 634.f } }, kFloorZMin, kFloorZMax));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health (section 3.6; HealthModifier in prince_tortheldrin.py, heroic WP-H's).
        inline constexpr NH<std::uint32_t> kHealth{ 230000, 460000 };

        // PT1 the enchant cycle: fire, frost, arcane, 12 s each, fire at the pull.
        std::uint32_t constexpr kEnchantMs = 12000;
        // Unruled numbers (designer question 2): the fire burn and the frost chill a melee hit leaves.
        inline constexpr NH<float> kBurnPctPerSec{ 2.f, 3.f };     // the tank row, every second for 4 s (refreshed)
        std::uint32_t constexpr kBurnMs = 4000;
        std::uint32_t constexpr kChillSlowPct = 30;                // the spec's 30%
        std::uint32_t constexpr kChillMs = 4000;

        // PT2-PT4 the finishers: one per enchant plus one per Borrowed Power, 1.5 s apart, each a 2 s warning; the set
        // ends as the enchant ends. Rule 48: a set holds at most 7 (the 7th starts 1 s into the enchant), logged.
        std::uint32_t constexpr kFinisherWarnMs = 2000;
        std::uint32_t constexpr kFinisherGapMs = 1500;
        std::uint32_t constexpr kFinisherCeiling = 7;
        inline constexpr NH<float> kSweepPct{ 60.f, 90.f };
        float constexpr kSweepYd = 10.f;
        float constexpr kSweepArcDeg = 180.f;
        inline constexpr NH<float> kLancePct{ 50.f, 80.f };
        float constexpr kLanceLengthYd = 30.f;
        float constexpr kLanceWidthYd = 4.f;
        std::uint32_t constexpr kLanceSlowPct = 50;
        std::uint32_t constexpr kLanceSlowMs = 4000;
        inline constexpr NH<float> kStepPct{ 60.f, 90.f };
        float constexpr kStepYd = 8.f;
        float constexpr kStepLandShortYd = 1.5f;               // he lands this far short of the farthest player

        // PT5 Draught of the Demon: from 20 s, every 30 s (heroic 25 s); the marked spot 2 s before; 8 s of stream.
        std::uint32_t constexpr kDraughtFirstMs = 20000;
        inline constexpr NH<std::uint32_t> kDraughtEveryMs{ 30000, 25000 };
        std::uint32_t constexpr kDraughtWarnMs = 2000;
        std::uint32_t constexpr kStreamMs = 8000;
        inline constexpr NH<std::uint32_t> kStreams{ 1, 2 };
        float constexpr kSourceYd = 20.f;
        std::array<float, 3> constexpr kSourceFallbackYd{ { 17.f, 14.f, 11.f } };
        float constexpr kSourceClearYd = 1.5f;                  // NAVMESH's clearance at the source
        float constexpr kBearingStepDeg = 5.f;
        float constexpr kStreamWidthYd = 3.f;                   // the G1-W drill's beam
        float constexpr kStreamEndGapYd = 3.f;                  // the last 3 yd at his body are not the stream
        float constexpr kStreamZYd = 5.f;
        float constexpr kBorrowedPctPerStack = 15.f;            // his damage, finishers included (no cap)

        // PT6 Steal the Stream: 5 of the 8 s held breaks it.
        std::uint32_t constexpr kStreamHoldMs = 5000;
        std::uint32_t constexpr kStreamPollMs = 250;
        std::uint32_t constexpr kStreamTickMs = 1000;
        inline constexpr NH<float> kStreamPctPerSec{ 10.f, 15.f };
        float constexpr kStolenPowerPct = 20.f;
        std::uint32_t constexpr kStolenPowerMs = 15000;
        inline constexpr NH<std::uint32_t> kOverchargedMs{ 45000, 60000 };
        float constexpr kStarvedPct = 25.f;                     // a stack (heroic: one per blocked stream)
        std::uint32_t constexpr kStarvedMs = 8000;

        // PT7 Counterspell: from 14 s, every 20 s, a 2 s bar; between finishers and never during a draught.
        std::uint32_t constexpr kCounterFirstMs = 14000;
        std::uint32_t constexpr kCounterEveryMs = 20000;
        std::uint32_t constexpr kCounterCastMs = 2000;
        std::uint32_t constexpr kCounterGapMs = 500;            // clear air before the next finisher or draught
        inline constexpr NH<float> kCounterPct{ 30.f, 50.f };
        inline constexpr NH<std::uint32_t> kCounterLockMs{ 4000, 6000 };

        std::uint32_t constexpr kRetryMs = 1000;                // a refused bar tries again (rule 15)
        std::uint32_t constexpr kReassertMs = 1000;             // rule 25: Borrowed Power, the enchant, the passives
        std::uint32_t constexpr kBarLostSlackMs = 500;
        std::uint32_t constexpr kBorrowedClientCap = 255;       // the aura counter; the script's count runs on

        static_assert(kFinisherWarnMs >= DireMaulRework::kWarningFloorMs, "PT2-PT4 warning under the 1.5 s floor");
        static_assert(kDraughtWarnMs >= DireMaulRework::kWarningFloorMs, "PT5 warning under the 1.5 s floor");
        static_assert(kCounterCastMs >= DireMaulRework::kWarningFloorMs, "PT7 warning under the 1.5 s floor");
        static_assert(kFinisherWarnMs + kFinisherGapMs * (kFinisherCeiling - 1) < kEnchantMs,
            "the ceiling's set fits inside one enchant");
        static_assert(kStreamHoldMs < kStreamMs, "a stream can be stolen before it lands");
        static_assert(kStreamPollMs * 4 == kStreamTickMs, "the damage tick is every fourth poll");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PT1 the enchants and PT2-PT4 their finishers
    // ----------------------------------------------------------------------------------------------------------------
    enum class Enchant : std::uint8_t
    {
        Fire,
        Frost,
        Arcane,
    };

    inline char const* EnchantName(Enchant e)
    {
        switch (e)
        {
            case Enchant::Fire:
                return "fire";
            case Enchant::Frost:
                return "frost";
            default:
                return "arcane";
        }
    }

    inline char const* FinisherName(Enchant e)
    {
        switch (e)
        {
            case Enchant::Fire:
                return "flame-sweep";
            case Enchant::Frost:
                return "frost-lance";
            default:
                return "arcane-step";
        }
    }

    constexpr Enchant NextEnchant(Enchant e)
    {
        return e == Enchant::Fire ? Enchant::Frost : e == Enchant::Frost ? Enchant::Arcane : Enchant::Fire;
    }

    constexpr std::uint32_t EnchantAura(Enchant e)
    {
        return e == Enchant::Fire ? SPELL_ENCHANT_FIRE : e == Enchant::Frost ? SPELL_ENCHANT_FROST
            : SPELL_ENCHANT_ARCANE;
    }

    constexpr std::uint8_t EnchantEmote(Enchant e)
    {
        return e == Enchant::Fire ? EMOTE_FIRE : e == Enchant::Frost ? EMOTE_FROST : EMOTE_ARCANE;
    }

    // Finishers a set holds: one, plus one a Borrowed Power, held at the ceiling (rule 48, logged by the caller).
    struct FinisherCount
    {
        std::uint32_t n = 1;
        bool ceilingHit = false;
    };

    constexpr FinisherCount FinishersFor(std::uint32_t stacks)
    {
        std::uint64_t const want = std::uint64_t(stacks) + 1;
        if (want >= Tune::kFinisherCeiling)
            return { Tune::kFinisherCeiling, want > Tune::kFinisherCeiling };
        return { std::uint32_t(want), false };
    }

    // Enchant time at which a set of `n` begins, so its last finisher lands as the enchant ends.
    constexpr std::uint32_t SetStartMs(std::uint32_t n)
    {
        std::uint32_t const span = Tune::kFinisherWarnMs + Tune::kFinisherGapMs * (std::max<std::uint32_t>(n, 1) - 1);
        return span >= Tune::kEnchantMs ? 0 : Tune::kEnchantMs - span;
    }

    // The enchant clock: enchant time runs only while he is not drinking (the Draught's warning and stream pause it),
    // so a finisher never lands during a draught. A set starts when the enchant time reaches SetStartMs(n), its
    // finishers fire 1.5 s apart, and the enchant changes once its time is up and the set's last finisher has landed.
    class EnchantClock
    {
    public:
        struct Step
        {
            std::vector<std::uint32_t> finishers;   // the index in the set of each finisher to start now
            bool setStarted = false;
            bool ceilingHit = false;
            std::optional<Enchant> changedTo;
        };

        void Start()
        {
            *this = EnchantClock();
            _started = true;
        }

        bool Started() const { return _started; }
        Enchant Current() const { return _enchant; }
        std::uint32_t ElapsedMs() const { return _elapsed; }
        std::uint32_t Changes() const { return _changes; }
        bool SetRunning() const { return _setRunning; }
        // A set started and the enchant has not changed yet (its last finisher may still be landing).
        bool SetInFlight() const { return _setRunning || _setDone; }
        std::uint32_t SetSize() const { return _setN; }
        std::uint32_t SetFired() const { return _fired; }

        // Enchant ms until the next set begins at `stacks` (0 when a set is in flight or due).
        std::uint32_t MsToSet(std::uint32_t stacks) const
        {
            if (_setRunning || _setDone)
                return 0;
            std::uint32_t const start = SetStartMs(FinishersFor(stacks).n);
            return start > _elapsed ? start - _elapsed : 0;
        }

        Step Tick(std::uint32_t diff, bool paused, std::uint32_t stacks)
        {
            Step s;
            if (!_started)
                return s;
            if (!paused)
                _elapsed += diff;
            if (!_setRunning && !_setDone)
            {
                FinisherCount const count = FinishersFor(stacks);
                if (_elapsed >= SetStartMs(count.n))
                {
                    _setRunning = true;
                    _setN = count.n;
                    _setStartMs = _elapsed;
                    _fired = 0;
                    s.setStarted = true;
                    s.ceilingHit = count.ceilingHit;
                }
            }
            while (_setRunning && _fired < _setN && _elapsed >= _setStartMs + Tune::kFinisherGapMs * _fired)
                s.finishers.push_back(_fired++);
            if (_setRunning && _fired == _setN)
            {
                _setRunning = false;
                _setDone = true;
                _changeAtMs = std::max(Tune::kEnchantMs,
                    _setStartMs + Tune::kFinisherGapMs * (_setN - 1) + Tune::kFinisherWarnMs);
            }
            if (_setDone && _elapsed >= _changeAtMs)
            {
                _enchant = NextEnchant(_enchant);
                _elapsed = 0;
                _setDone = false;
                _setN = 0;
                _fired = 0;
                ++_changes;
                s.changedTo = _enchant;
            }
            return s;
        }

        // `.dbtest`: the next enchant now (the set of this one is dropped).
        Enchant ForceChange()
        {
            _enchant = NextEnchant(_enchant);
            _elapsed = 0;
            _setRunning = false;
            _setDone = false;
            _setN = 0;
            _fired = 0;
            ++_changes;
            return _enchant;
        }

    private:
        Enchant _enchant = Enchant::Fire;
        std::uint32_t _elapsed = 0;
        std::uint32_t _setStartMs = 0;
        std::uint32_t _changeAtMs = Tune::kEnchantMs;
        std::uint32_t _setN = 0;
        std::uint32_t _fired = 0;
        std::uint32_t _changes = 0;
        bool _started = false;
        bool _setRunning = false;
        bool _setDone = false;
    };

    // Rule 11 (RB-17): no beat starves another. A beat that fired late is next due one period after it was due, but
    // never sooner than half a period from now.
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    // PT5: a draught's warning may start when no finisher set is in flight (EnchantClock::SetInFlight) and his bar is
    // free (Counterspell).
    constexpr bool DraughtMayStart(bool setInFlight, bool barBusy)
    {
        return !setInFlight && !barBusy;
    }

    // PT7: Counterspell may start when nothing else is on him and its 2 s bar plus a 0.5 s gap ends before the next
    // set begins and before the draught is due. `msToSet` is EnchantClock::MsToSet (enchant time runs with real time
    // outside a draught), `msToDraught` the fight time until the draught is due (0: due or running).
    constexpr bool CounterMayStart(bool setInFlight, bool drinking, bool barBusy, std::uint32_t msToSet,
        std::uint32_t msToDraught)
    {
        std::uint32_t const need = Tune::kCounterCastMs + Tune::kCounterGapMs;
        return !setInFlight && !drinking && !barBusy && msToSet >= need && msToDraught >= need;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float BorrowedFactor(std::uint32_t stacks)
    {
        return 1.f + Tune::kBorrowedPctPerStack * float(stacks) / 100.f;
    }

    constexpr float FinisherPct(Enchant e, bool heroic, std::uint32_t stacks)
    {
        float const base = e == Enchant::Fire ? Tune::kSweepPct(heroic) : e == Enchant::Frost ? Tune::kLancePct(heroic)
            : Tune::kStepPct(heroic);
        return base * BorrowedFactor(stacks);
    }

    constexpr float CounterPct(bool heroic, std::uint32_t stacks)
    {
        return Tune::kCounterPct(heroic) * BorrowedFactor(stacks);
    }

    // The stacks the aura shows (the client's counter caps at 255; the script's count does not).
    constexpr std::uint32_t ShownStacks(std::uint32_t stacks)
    {
        return std::min(stacks, Tune::kBorrowedClientCap);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PT5 the stream's source: 20 yd from him on the floor (NAVMESH: 46 of 72 bearings from his spawn; opposite pairs
    // 20 of 72). A spot counts when it is inside the source box (the bots' bounds less the clearance), off the central
    // block and the two small holes, and `ok` (the engine: ground and sight).
    // ----------------------------------------------------------------------------------------------------------------
    inline Vec2 AtBearing(Vec2 from, float bearingDeg, float yd)
    {
        float const r = bearingDeg * DungeonKit::kPi / 180.f;
        return { from.x + yd * std::cos(r), from.y + yd * std::sin(r) };
    }

    inline bool SourceSpotClear(Vec2 s)
    {
        float constexpr c = Tune::kSourceClearYd;
        if (s.x < 107.2f + c || s.x > 200.2f - c || s.y < 414.2f + c || s.y > 634.f)
            return false;
        if (s.x >= kBlock.minX - c && s.x <= kBlock.maxX + c && s.y >= kBlock.minY - c && s.y <= kBlock.maxY + c)
            return false;
        for (HoleDisc const& hole : kSmallHoles)
            if (DungeonKit::Distance(s, hole.center) < hole.radius + c)
                return false;
        return true;
    }

    // PT4 Arcane Step's landing: kStepLandShortYd short of the farthest player on the line from him, or the player's
    // own spot when that point is off the room, on or against the bookshelf block or in a hole margin (R-1-W m8; the
    // script also falls back on a failed height or line-of-sight check).
    inline Vec2 StepLanding(Vec2 boss, Vec2 target)
    {
        float const d = DungeonKit::Distance(boss, target);
        if (d <= Tune::kStepLandShortYd)
            return target;
        float const k = (d - Tune::kStepLandShortYd) / d;
        Vec2 const land{ boss.x + (target.x - boss.x) * k, boss.y + (target.y - boss.y) * k };
        return SourceSpotClear(land) ? land : target;
    }

    // Every bearing (5 degree steps from 0) whose source `yd` from `boss` is clear and `ok`.
    inline std::vector<float> SourceBearings(Vec2 boss, float yd, std::function<bool(Vec2)> const& ok = {})
    {
        std::vector<float> out;
        for (float b = 0.f; b < 360.f; b += Tune::kBearingStepDeg)
        {
            Vec2 const s = AtBearing(boss, b, yd);
            if (SourceSpotClear(s) && (!ok || ok(s)))
                out.push_back(b);
        }
        return out;
    }

    // The bearings b of `valid` whose opposite (b + 180) is valid too, each pair once (b < 180).
    inline std::vector<float> OppositePairs(std::vector<float> const& valid)
    {
        std::vector<float> out;
        auto has = [&valid](float b)
        {
            return std::any_of(valid.begin(), valid.end(), [b](float v) { return std::fabs(v - b) < 0.01f; });
        };
        for (float b : valid)
            if (b < 180.f && has(b + 180.f))
                out.push_back(b);
        return out;
    }

    // The sources of one draught: `count` (1 or 2) spots, the first bearing drawn by `pick(n)` (an index below n);
    // 20 yd first, then the fallback radii; none at all: an empty list (the caller logs and uses its fallback).
    struct SourcePick
    {
        std::vector<Vec2> spots;
        float yd = 0.f;
        float bearing = 0.f;
    };

    inline SourcePick PickSources(Vec2 boss, std::uint32_t count,
        std::function<std::uint32_t(std::uint32_t)> const& pick, std::function<bool(Vec2)> const& ok = {})
    {
        SourcePick out;
        std::vector<float> radii{ Tune::kSourceYd };
        radii.insert(radii.end(), Tune::kSourceFallbackYd.begin(), Tune::kSourceFallbackYd.end());
        for (float yd : radii)
        {
            std::vector<float> const valid = SourceBearings(boss, yd, ok);
            std::vector<float> const pool = count >= 2 ? OppositePairs(valid) : valid;
            if (pool.empty())
                continue;
            std::uint32_t const n = std::uint32_t(pool.size());
            float const b = pool[std::min<std::uint32_t>(pick(n), n - 1)];
            out.yd = yd;
            out.bearing = b;
            out.spots.push_back(AtBearing(boss, b, yd));
            if (count >= 2)
                out.spots.push_back(AtBearing(boss, b + 180.f, yd));
            return out;
        }
        return out;
    }

    // The stream's run: from the source to the point kStreamEndGapYd short of him (his body is not the stream).
    struct Beam
    {
        Vec2 from;
        Vec2 to;
    };

    inline Beam StreamBeam(Vec2 source, Vec2 boss)
    {
        float const len = DungeonKit::Distance(source, boss);
        if (len <= Tune::kStreamEndGapYd)
            return { source, source };
        float const k = (len - Tune::kStreamEndGapYd) / len;
        return { source, { source.x + (boss.x - source.x) * k, source.y + (boss.y - source.y) * k } };
    }

    inline bool InBeam(Beam const& beam, Vec2 p, float pz, float beamZ)
    {
        if (std::fabs(pz - beamZ) > Tune::kStreamZYd)
            return false;
        return DungeonKit::SegmentDistance(beam.from, beam.to, p) <= Tune::kStreamWidthYd / 2.f;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // PT6 the stream's ledger: polled every 250 ms with the players standing in it who may block it (an Overcharged
    // player in it is killed, never a blocker). Held 5 s in all (not in a row): stolen. 8 s with less: it lands.
    // ----------------------------------------------------------------------------------------------------------------
    enum class StreamVerdict : std::uint8_t
    {
        Running,
        Stolen,
        Landed,
    };

    inline char const* StreamVerdictName(StreamVerdict v)
    {
        return v == StreamVerdict::Running ? "running" : v == StreamVerdict::Stolen ? "stolen" : "landed";
    }

    class StreamLedger
    {
    public:
        StreamVerdict Poll(std::uint32_t stepMs, std::vector<std::uint64_t> const& blockers)
        {
            if (_verdict != StreamVerdict::Running)
                return _verdict;
            _ageMs += stepMs;
            if (!blockers.empty())
            {
                _heldMs += stepMs;
                for (std::uint64_t g : blockers)
                    _held[g] += stepMs;
                _last = blockers.front();
            }
            if (_heldMs >= Tune::kStreamHoldMs)
                _verdict = StreamVerdict::Stolen;
            else if (_ageMs >= Tune::kStreamMs)
                _verdict = StreamVerdict::Landed;
            return _verdict;
        }

        // The thief: the player who held it longest; a tie goes to the one in it last, else the lowest guid.
        std::uint64_t Thief() const
        {
            std::uint64_t best = 0;
            std::uint32_t bestMs = 0;
            for (auto const& [g, ms] : _held)
                if (ms > bestMs || (ms == bestMs && g == _last))
                {
                    best = g;
                    bestMs = ms;
                }
            return best;
        }

        StreamVerdict Verdict() const { return _verdict; }
        std::uint32_t AgeMs() const { return _ageMs; }
        std::uint32_t HeldMs() const { return _heldMs; }
        std::uint32_t HeldBy(std::uint64_t g) const
        {
            auto it = _held.find(g);
            return it == _held.end() ? 0 : it->second;
        }

    private:
        std::map<std::uint64_t, std::uint32_t> _held;
        std::uint64_t _last = 0;
        std::uint32_t _ageMs = 0;
        std::uint32_t _heldMs = 0;
        StreamVerdict _verdict = StreamVerdict::Running;
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The spec's sums (rule 18; SP "Tuning starting points")
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kUptime = 0.85f;
    float constexpr kNormalStreamBonus = 0.08f;     // blocked streams: Starved windows and Stolen Power, about 8%
    float constexpr kHeroicStreamBonus = 0.20f;     // every stream blocked on heroic: about 20%

    constexpr float NormalSeconds(float groupDps, bool streamsBlocked = true)
    {
        return float(Tune::kHealth.normal) / (groupDps * kUptime * (1.f + (streamsBlocked ? kNormalStreamBonus : 0.f)));
    }

    constexpr float HeroicSeconds(float groupDps, bool streamsBlocked = true)
    {
        return float(Tune::kHealth.heroic) / (groupDps * kUptime * (1.f + (streamsBlocked ? kHeroicStreamBonus : 0.f)));
    }

    // Draughts begun by `seconds` into the fight (the soft enrage's count when none is blocked).
    constexpr std::uint32_t DraughtsBy(float seconds, bool heroic)
    {
        float const first = float(Tune::kDraughtFirstMs) / 1000.f;
        if (seconds < first)
            return 0;
        return 1 + std::uint32_t((seconds - first) / (float(Tune::kDraughtEveryMs(heroic)) / 1000.f));
    }
}

#endif

/*
 * mod-dungeon-bosses, Razorfen Kraul D7: the Blind Hunter (4425), the 30% rare, "Screech", pure half (no engine
 * headers; tests/razorfen_kraul_blind_hunter_test.cpp). Build spec docs/dungeons/razorfen-kraul-rework.md "Blind
 * Hunter (rare)" (S:919-972), handoff section 3.5 D7 digest, 3.6 (34,000 normal at x2.0, 250,000 heroic), 3.9 row 8,
 * section 7 #8, #17, #22, #33, #34 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsBlindHunter (220710-220729), declared in apps/dbc-tools
 *             source/npcs/razorfen_kraul/blind_hunter.py
 *   Tags      TAG_SCREECH 820, the registry HoldStill (G1 row 8's tag, posted by the live fight too); 821 is the
 *             drill's "the bar must land" group tag and is only the drill's (the live bar has InterruptFlags 0)
 *   Tune      every percent and cadence (rule 24), the 1.5 s warning floor and the teaching ladder asserted
 *   Clock     the cycle's stage machine: Melee, Bar (the 2 s cast), Window (the HoldStill's 2 s), Lost (4 s); the next
 *             Screech at max(due + period, now + period / 2) (rule 11)
 *   Ledger    one strike a player a Screech: the dive's arrival or, for a mover he could not reach, the window's close
 *   Lost      the ring he circles on: the points that are clean (the room, the floor), at least three or he stands
 *   Numbers   rule 18 and 90: Screeches in a fight, the worst heroic haste
 *
 * The rare's roll (30% up, once per instance) is the instance's: this fight consumes RazorfenKraulRework.h
 * RareDespawnNow and never rolls.
 *
 * Frame as RazorfenKraulRework.h: +x north, +y west; the room is its BlindHunterArena (one box and its z band).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_BLINDHUNTER_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_BLINDHUNTER_LOGIC_H

#include "DungeonKitMath.h"
#include "RazorfenKraulKitLogic.h"
#include "RazorfenKraulRework.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace RazorfenKraulBlindHunter
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsBlindHunter;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_BLIND_HUNTER;

    enum HunterSpells : std::uint32_t
    {
        SPELL_SCREECH       = kSpellSlice.first + 0,    // 220710 BH1 the 2 s bar (Shadow, must land; SV 875)
        SPELL_DIVE_LOOK     = kSpellSlice.first + 1,    // 220711 BH1 the dive on him (SV 11183), triggered
        SPELL_DIVE_HIT      = kSpellSlice.first + 2,    // 220712 BH1 a mover's hit, the script's exact amount (Shadow)
        SPELL_LOST          = kSpellSlice.first + 3,    // 220713 BH2 the 4 s aura on him: more damage taken
        SPELL_SENSES        = kSpellSlice.first + 4,    // 220714 BH3 heroic: a haste stack a landed dive, for good
        SPELL_SHOCK         = kSpellSlice.first + 5,    // 220715 BH4 the stock Shock's copy (Nature, exact amount)
        // 220716-220729 spare
    };
    static_assert(SPELL_SHOCK <= kSpellSlice.last, "the Blind Hunter's spells must stay in his slice");
    inline constexpr std::uint32_t kSpellsUsed = 6;
    static_assert(kSpellsUsed == SPELL_SHOCK - kSpellSlice.first + 1, "kSpellsUsed counts the enum");

    // The text group the Screech's bar says (creature_text type 41, rev_blind_hunter_razorfen_kraul.sql).
    enum HunterTexts : std::uint8_t
    {
        TEXT_SCREECH = 0,   // "%s screeches and listens..."
    };

    // Registry tags (handoff 3.9 row 8, tags 820-829; G1 posts them in `razorfen-kraul-shapes`, the live fight posts
    // 820 only: rule 29). 821 is the drill's cast-must-land group tag; the live bar cannot be kicked at all.
    enum HunterTags : std::uint32_t
    {
        TAG_SCREECH         = 820,  // BH1 HoldStill: moved (heroic: acted too), posted live
        TAG_BAR_MUST_LAND   = 821,  // the drill's group tag for the unkickable bar (drill only)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (SP Build spec BH1-BH4; percents of the reference row, the tank row on the tank)
    // ----------------------------------------------------------------------------------------------------------------

    namespace Tune
    {
        // BH1 Screech
        inline constexpr std::uint32_t kFirstScreechMs = 8000;
        inline constexpr NH<std::uint32_t> kScreechMinMs{ 12000, 8000 };    // start to start; heroic 8 to 14 s
        inline constexpr NH<std::uint32_t> kScreechMaxMs{ 12000, 14000 };
        inline constexpr std::uint32_t kScreechBarMs = 2000;                // the bar and the HoldStill's warning
        inline constexpr std::uint32_t kWindowMs = 2000;                    // the window the HoldStill judges
        inline constexpr NH<float> kDivePct{ 40.f, 70.f };                  // plus one Weakened a mover

        // The dive (a straight run at a mover, RazorfenKraulKit::LaneCharge)
        inline constexpr float kDiveSpeedYdPerSec = 24.f;
        inline constexpr float kDiveStopShortYd = 1.5f;                     // he ends beside the player, not on them
        inline constexpr float kDiveRayYd = 40.f;                           // the navmesh raycast (W24)
        inline constexpr std::uint32_t kDiveSlackMs = 1000;                 // past this a teleport finishes the run

        // BH2 Lost
        inline constexpr std::uint32_t kLostMs = 4000;
        inline constexpr float kLostTakenPct = 25.f;                        // the aura's own number (DT pins it)
        inline constexpr float kLostRingRadiusYd = 5.f;
        inline constexpr std::uint32_t kLostRingPoints = 8;
        inline constexpr std::uint32_t kLostLegMs = 500;                    // a new ring point every half second
        inline constexpr std::uint32_t kLostMinPoints = 3;                  // fewer clean points: he stands

        // BH3 heroic haste: a stack for each dive that lands, no design cap (rule 48: a technical ceiling only)
        inline constexpr std::uint32_t kHastePctPerStack = 20;              // the aura's own number (DT pins it)
        inline constexpr std::uint32_t kHasteStackCeiling = 255;            // the client's counter; logged at it

        // BH4 Shock (stock 12553: 109 to 117 Nature; s7 #33: heroic 25%, a placeholder tuned after the clears)
        inline constexpr std::uint32_t kFirstShockMinMs = 3000;             // the stock SmartAI's first (3 to 5 s)
        inline constexpr std::uint32_t kFirstShockMaxMs = 5000;
        inline constexpr std::uint32_t kShockMinMs = 6000;                  // then every 6 to 9 s
        inline constexpr std::uint32_t kShockMaxMs = 9000;
        inline constexpr float kShockRangeYd = 30.f;
        inline constexpr NH<float> kShockPct{ 7.f, 25.f };

        // Unruled switch constants (rule 24)
        inline constexpr std::uint32_t kRetryMs = 1000;                     // a refused or locked bar tries again

        // Rule 81 (teaching tier): normal warnings at least 1.5 s; a hit at 2 s may carry up to 40%
        static_assert(kScreechBarMs >= RazorfenKraulRework::kWarnFloorMs, "rule 81: the Screech's warning");
        static_assert(kHastePctPerStack == 20, "BH3: 20% haste a stack");
        static_assert(kLostTakenPct == 25.f, "BH2: 25% more damage taken");
        static_assert(kFirstShockMinMs <= kFirstShockMaxMs && kShockMinMs <= kShockMaxMs, "ranges are ordered");
    }

    // The teaching ladder (rule 81, SYS 6-7): the most a hit may take for its warning.
    constexpr float LadderMaxPct(std::uint32_t warnMs)
    {
        if (warnMs >= 3000)
            return 50.f;
        if (warnMs >= 2000)
            return 40.f;
        if (warnMs >= 1500)
            return 30.f;
        if (warnMs >= 1000)
            return 20.f;
        return 0.f;
    }
    static_assert(Tune::kDivePct.normal <= LadderMaxPct(Tune::kScreechBarMs), "the normal dive is on the ladder");

    // One Screech from the bar's start to the end of Lost: bar + window + Lost. The next one is never due before it
    // ends (a heroic cadence of 8 s is the shortest), so a Lost never overlaps the next bar.
    constexpr std::uint32_t CycleMs()
    {
        return Tune::kScreechBarMs + Tune::kWindowMs + Tune::kLostMs;
    }
    static_assert(CycleMs() <= Tune::kScreechMinMs.heroic, "heroic: bar, window and Lost end before the next Screech");
    static_assert(CycleMs() <= Tune::kScreechMinMs.normal, "normal: bar, window and Lost end before the next Screech");
    static_assert(Tune::kScreechMinMs.heroic <= Tune::kScreechMaxMs.heroic, "heroic: the cadence range is ordered");

    // ----------------------------------------------------------------------------------------------------------------
    // The clock (rule 11, RB-17: a late beat never starves the next one)
    // ----------------------------------------------------------------------------------------------------------------

    // The next due time of a beat that fired at `nowMs` while it was due at `dueMs`:
    // max(due + period, now + period / 2).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint64_t nowMs, std::uint32_t periodMs)
    {
        return std::max<std::uint64_t>(dueMs + periodMs, nowMs + periodMs / 2);
    }

    // A uniform pick in [lo, hi] ms from `roll01` in [0, 1).
    constexpr std::uint32_t PickMs(std::uint32_t lo, std::uint32_t hi, float roll01)
    {
        float const r = roll01 < 0.f ? 0.f : (roll01 >= 1.f ? 0.999999f : roll01);
        return lo + static_cast<std::uint32_t>(r * static_cast<float>(hi - lo + 1));
    }

    // The period of the Screech about to start: `roll01` in [0, 1) picks inside [min, max] (normal: a fixed 12 s).
    constexpr std::uint32_t ScreechPeriodMs(bool heroic, float roll01)
    {
        return PickMs(Tune::kScreechMinMs(heroic), Tune::kScreechMaxMs(heroic), roll01);
    }

    enum class Stage : std::uint8_t
    {
        Melee,      // tank and spank: the Screech and the Shock count down
        Bar,        // the 2 s cast: he stands, the HoldStill is registered
        Window,     // the HoldStill's 2 s: the dives
        Lost,       // nobody failed: he circles for 4 s
    };

    struct Clock
    {
        Stage stage = Stage::Melee;
        std::uint64_t screechDue = 0;       // 0: not armed (out of combat)
        std::uint64_t shockDue = 0;
        std::uint64_t barEnd = 0;           // the bar's end (the window opens)
        std::uint64_t windowEnd = 0;        // the HoldStill's close (the registry's expireAt)
        std::uint64_t lostEnd = 0;
        std::uint32_t screeches = 0;

        void Arm(std::uint64_t nowMs, std::uint32_t firstShockMs)
        {
            *this = Clock();
            screechDue = nowMs + Tune::kFirstScreechMs;
            shockDue = nowMs + firstShockMs;
        }

        void Disarm()
        {
            *this = Clock();
        }

        bool Armed() const { return screechDue != 0; }
        bool Busy() const { return stage != Stage::Melee; }

        bool ScreechDue(std::uint64_t nowMs) const
        {
            return stage == Stage::Melee && screechDue != 0 && nowMs >= screechDue;
        }

        bool ShockDue(std::uint64_t nowMs) const
        {
            return stage == Stage::Melee && shockDue != 0 && nowMs >= shockDue;
        }

        // The bar is cast at `nowMs`: the window runs from its end for kWindowMs. The next Screech is due one
        // `periodMs` after this one's due time (never starved by a late beat).
        void BeginBar(std::uint64_t nowMs, std::uint32_t periodMs)
        {
            stage = Stage::Bar;
            barEnd = nowMs + Tune::kScreechBarMs;
            windowEnd = barEnd + Tune::kWindowMs;
            screechDue = NextDue(screechDue, nowMs, periodMs);
            ++screeches;
        }

        // A bar that did not land (refused, lost, interrupted): back to melee, the Screech again after `retryMs`.
        void BarFailed(std::uint64_t nowMs, std::uint32_t retryMs)
        {
            stage = Stage::Melee;
            barEnd = 0;
            windowEnd = 0;
            screechDue = nowMs + retryMs;
            if (screeches)
                --screeches;
        }

        void BarLanded()
        {
            if (stage == Stage::Bar)
                stage = Stage::Window;
        }

        bool WindowOpen(std::uint64_t nowMs) const
        {
            return stage == Stage::Window && nowMs < windowEnd;
        }

        void BeginLost(std::uint64_t nowMs)
        {
            stage = Stage::Lost;
            lostEnd = nowMs + Tune::kLostMs;
        }

        bool LostOver(std::uint64_t nowMs) const
        {
            return stage == Stage::Lost && nowMs >= lostEnd;
        }

        void Release()
        {
            stage = Stage::Melee;
        }

        void ShockFired(std::uint64_t nowMs, std::uint32_t nextGapMs)
        {
            shockDue = nowMs + nextGapMs;
        }
    };

    // ----------------------------------------------------------------------------------------------------------------
    // The strikes: one a player a Screech (BH1)
    // ----------------------------------------------------------------------------------------------------------------

    // Who has been struck this Screech, and who is still to be dived on, as raw guid values (the engine half keeps
    // ObjectGuid; this half is pure and host-tested). A mover joins the queue once, never after he has been struck.
    class StrikeLedger
    {
    public:
        void Clear()
        {
            _struck.clear();
            _queue.clear();
        }

        // True: first time this player is struck this Screech (the caller applies the hit).
        bool Strike(std::uint64_t guid)
        {
            if (Struck(guid))
                return false;
            _struck.push_back(guid);
            _queue.erase(std::remove(_queue.begin(), _queue.end(), guid), _queue.end());
            return true;
        }

        bool Struck(std::uint64_t guid) const
        {
            return std::find(_struck.begin(), _struck.end(), guid) != _struck.end();
        }

        // A failure event: queue the mover for a dive unless he is struck or already queued. True: queued.
        bool Queue(std::uint64_t guid)
        {
            if (Struck(guid) || std::find(_queue.begin(), _queue.end(), guid) != _queue.end())
                return false;
            _queue.push_back(guid);
            return true;
        }

        // The next mover to dive on (the order they failed), 0 when none. Pops it.
        std::uint64_t NextDive()
        {
            while (!_queue.empty())
            {
                std::uint64_t const guid = _queue.front();
                _queue.erase(_queue.begin());
                if (!Struck(guid))
                    return guid;
            }
            return 0;
        }

        // The resolve's hits that no dive reached: struck now, in the registry's order.
        std::vector<std::uint64_t> Unreached(std::vector<std::uint64_t> const& hits) const
        {
            std::vector<std::uint64_t> out;
            for (std::uint64_t const guid : hits)
                if (!Struck(guid) && std::find(out.begin(), out.end(), guid) == out.end())
                    out.push_back(guid);
            return out;
        }

        std::size_t StruckCount() const { return _struck.size(); }
        std::size_t Queued() const { return _queue.size(); }

    private:
        std::vector<std::uint64_t> _struck;
        std::vector<std::uint64_t> _queue;
    };

    // Where the dive aims: the mover's spot pulled back `stopShortYd` toward the boss (he ends beside the player). A
    // mover nearer than the shortest lane (RazorfenKraulKit::kLaneMinYd) plus the stop is struck where he stands, with
    // no run: `run` false.
    struct DiveAim
    {
        Vec2 at;
        bool run = false;
    };

    inline DiveAim DiveAimAt(Vec2 from, Vec2 mover, float stopShortYd)
    {
        float const dist = DungeonKit::Distance(from, mover);
        DiveAim aim;
        aim.at = mover;
        if (dist < RazorfenKraulKit::kLaneMinYd + stopShortYd)
            return aim;
        aim.at = DungeonKit::Advance(from, DungeonKit::BearingTo(from, mover), dist - stopShortYd);
        aim.run = true;
        return aim;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Haste (BH3)
    // ----------------------------------------------------------------------------------------------------------------

    // BH3 (user ruling R-1-B Q2 B, S:960): a Senses stack comes only from a dive that landed, on heroic. A mover struck
    // with no dive (too close to need one, no lane, a refused launch, the window's close) adds none.
    constexpr bool SensesOnStrike(bool heroic, bool dove)
    {
        return heroic && dove;
    }

    // The stacks after `landed` more dives, held at the client's counter (the technical ceiling, never a design cap).
    constexpr std::uint32_t HasteStacksAfter(std::uint32_t have, std::uint32_t landed)
    {
        std::uint32_t const total = have + landed;
        return total > Tune::kHasteStackCeiling ? Tune::kHasteStackCeiling : total;
    }

    // The melee attack speed bonus the aura gives at `stacks` (the engine multiplies the amount by the stacks).
    constexpr std::uint32_t HastePct(std::uint32_t stacks)
    {
        return stacks * Tune::kHastePctPerStack;
    }

    // The swing time at `stacks`: base / (1 + pct / 100).
    constexpr float SwingMs(float baseMs, std::uint32_t stacks)
    {
        return baseMs / (1.f + static_cast<float>(HastePct(stacks)) / 100.f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Lost (BH2): the ring he circles on
    // ----------------------------------------------------------------------------------------------------------------

    // The ring points around `center` that `clean` accepts (the room, the floor), in ring order from `startAngle`.
    inline std::vector<Vec2> LostLegs(Vec2 center, float radius, std::uint32_t count, float startAngle,
        std::function<bool(Vec2)> const& clean)
    {
        std::vector<Vec2> out;
        for (Vec2 const& p : RazorfenKraulKit::RingCandidates(center, radius, count, startAngle))
            if (clean(p))
                out.push_back(p);
        return out;
    }

    // Enough clean points to circle on (fewer: he stands where he is, logged).
    constexpr bool LostCanCircle(std::size_t cleanPoints)
    {
        return cleanPoints >= Tune::kLostMinPoints;
    }

    // The leg to walk at `legIndex` (0 based, wrapping).
    inline Vec2 LostLegAt(std::vector<Vec2> const& legs, std::size_t legIndex)
    {
        return legs.empty() ? Vec2{ 0.f, 0.f } : legs[legIndex % legs.size()];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 18 and rule 90: the numbers the report shows
    // ----------------------------------------------------------------------------------------------------------------

    // Screeches begun in a fight of `fightMs`: the first at 8 s, then one a `periodMs` (a worst case takes the
    // shortest period, the mean the middle one).
    constexpr std::uint32_t ScreechesIn(std::uint32_t fightMs, std::uint32_t periodMs)
    {
        if (fightMs < Tune::kFirstScreechMs)
            return 0;
        return 1 + (fightMs - Tune::kFirstScreechMs) / periodMs;
    }

    // The boss's health over the group's damage a second at an uptime: the fight's length in ms.
    constexpr std::uint32_t FightMs(std::uint32_t health, std::uint32_t groupDps, float uptime)
    {
        return static_cast<std::uint32_t>(static_cast<float>(health) * 1000.f
            / (static_cast<float>(groupDps) * uptime));
    }

    // Spec group damage a second (S:44-53, handoff 3.6): normal 433, heroic 4,625; the uptime 0.9; the bots deliver
    // about half (LS 4).
    inline constexpr std::uint32_t kSpecGroupDps = 433;
    inline constexpr std::uint32_t kSpecGroupDpsHeroic = 4625;
    inline constexpr float kUptime = 0.9f;
    inline constexpr float kBotThroughput = 0.5f;

    // The most haste stacks a fight can pile: every Screech's every player failing (the worst case), `players` each.
    constexpr std::uint32_t WorstStacks(std::uint32_t screeches, std::uint32_t players)
    {
        return HasteStacksAfter(0, screeches * players);
    }
}

#endif

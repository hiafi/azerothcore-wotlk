/*
 * mod-dungeon-bosses, Razorfen Kraul D1: Roogug (6168), the pure, host-testable part (no engine headers). The spell ids
 * of kSpellsRoogug (220440-220489), the slick stalker (301880), the registry tags (drill rows 1 and 2, block 750-769,
 * HANDOFF s3.9; the numbers are G1's in BM MechanicDrill.h kRfkTagRg*), the bar ids, the texts, the tuning (`namespace
 * Tune`, rule 24) and the rules tests/razorfen_kraul_roogug_test.cpp pins: the Pour count, the beats around the Swig,
 * the heroic chain over unlit slicks (touch = centers within 10 yd), the per-cast kick switch (F17: kick only when a
 * slick of the Pour would light a chain of 2 or more), the Flash sum, the filler bolt's gap and the slick cap.
 *
 * Build spec: docs/dungeons/razorfen-kraul-rework.md "Roogug" (S:89-244, Build spec 220-244), rulings 4-7; HANDOFF
 * s3.5 D1 and its kick table (Spark the one kick, Swig and Belch must land), s3.6, s3.8, s3.9 rows 1 and 2, s7 #9 A
 * (no AvoidTag: per-cast Avoid circles), #15 A, #16 A, s10. Health is RazorfenKraulRework.h Health::kRoogug (never
 * restated here). Mirrored stock code (AGENTS.md credit rule): none (the stock unit ran SmartAI 6168 row 0, Lightning
 * Bolt 9532, dropped by the S0 rev; the bolt is a copy in the slice, rule 84).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_ROOGUG_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_ROOGUG_LOGIC_H

#include "RazorfenKraulRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace RazorfenKraulRoogug
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsRoogug;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_ROOGUG;

    // Declared in apps/dbc-tools source/npcs/razorfen_kraul/roogug.py (same ids; lib/test_razorfen_kraul_roogug.py pins
    // each name to its offset).
    enum RoogugSpells : std::uint32_t
    {
        SPELL_POUR                  = kSpellSlice.first + 0,    // the thrown vial at a player (look: SV 94080)
        SPELL_SLICK_LOOK            = kSpellSlice.first + 1,    // the unlit slick on its stalker (State SV 94082)
        SPELL_SPARK                 = kSpellSlice.first + 2,    // the 3 s bar at a slick (Nature, kickable, SV 173)
        SPELL_SPARK_HIT             = kSpellSlice.first + 3,    // a slick lighting under a player: resolve copy
        SPELL_FLASH                 = kSpellSlice.first + 4,    // each slick lit: everyone (script hit, SV 7140)
        SPELL_BURN                  = kSpellSlice.first + 5,    // the burning pool's ticks: resolve copy
        SPELL_BURN_LOOK             = kSpellSlice.first + 6,    // the burning pool on its stalker (State SV 90900)
        SPELL_SWIG                  = kSpellSlice.first + 7,    // the 2 s drink (Physical, must land, SV 147)
        SPELL_FIRE_BELLY            = kSpellSlice.first + 8,    // the phase 2 aura on him (SV 8581)
        SPELL_HEARTBURN             = kSpellSlice.first + 9,    // every 3 s in phase 2: everyone (script hit)
        SPELL_BELCH                 = kSpellSlice.first + 10,   // the 2 s bar at a player (Fire, must land, SV 94083)
        SPELL_BELCH_HIT             = kSpellSlice.first + 11,   // the 60 degree, 20 yd cone: resolve copy
        SPELL_LIGHTNING_BOLT        = kSpellSlice.first + 12,   // the filler: a 3 s bar at his victim (Nature, SV 173)
        SPELL_LIGHTNING_BOLT_HIT    = kSpellSlice.first + 13,   // its landing on the victim (script hit)
        SPELL_EVAPORATE_LOOK        = kSpellSlice.first + 14,   // an unlit slick gone (SV 12200 on its stalker)
        // kSpellSlice.first + 15 .. kSpellSlice.last (220455-220489): spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 15;
    static_assert(kSpellSlice.Contains(SPELL_POUR) && kSpellSlice.Contains(SPELL_EVAPORATE_LOOK),
        "Roogug's spells sit in the slice");
    static_assert(kSpellsUsed == SPELL_EVAPORATE_LOOK - SPELL_POUR + 1, "kSpellsUsed counts the enum");

    // The slick under its looks (RazorfenKraulRework.h NPC_SLICK_STALKER; DT roogug.py). 301881 is spare.
    inline constexpr std::uint32_t NPC_ROOGUG_SLICK = RazorfenKraulRework::NPC_SLICK_STALKER;
    static_assert(NPC_ROOGUG_SLICK == 301880, "D1's creature id");

    // Registry tags: drill rows 1 and 2, block 750-769 (HANDOFF s3.9, W7). The numbers are G1's (BM MechanicDrill.h,
    // kRfkTagRg*): the live fight posts the same number for the same mechanic (rule 29). 752, 753, 761 and 762 are the
    // drill's own judges or reported shapes: no live fight posts them (a live kick is read from the log lines). 758 is
    // D1's own (the park, no drill row).
    enum RoogugTags : std::uint32_t
    {
        TAG_POUR            = 750,  // an unlit slick (telegraph only, both difficulties)
        TAG_BURN            = 751,  // a burning pool and its ticks (both)
        TAG_SPARK_HOLD      = 752,  // drill only: a chain-1 Spark that was kicked
        TAG_SPARK_KICK      = 753,  // drill only: a chain-2+ Spark nobody kicked
        TAG_SPREAD          = 754,  // heroic: the 10 yd Spread before each Pour
        TAG_LIGHT           = 755,  // the Spark's own slick lighting under a player (both)
        TAG_CHAIN           = 756,  // heroic: a slick lit by touch lighting under a player
        TAG_CHAIN_BELCH     = 757,  // heroic: a slick the Belch lit lighting under a player
        TAG_PARK            = 758,  // the tank leads him out of a slick (tank only, no telegraph)
        TAG_BELCH           = 760,  // Phlogiston Belch, 60 degrees, 20 yd (both)
        TAG_BELCH_CROSS     = 761,  // drill only: the Belch's cone over a live slick at its resolve
        TAG_BELCH_SLICK     = 762,  // drill only: row 2's unlit slicks
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
        bool live;          // a live fight posts it (rule 29)
    };
    inline constexpr std::array<DrillTag, 11> kDrillTags{ {
        { TAG_POUR, "kRfkTagRgPour", true },
        { TAG_BURN, "kRfkTagRgBurn", true },
        { TAG_SPARK_HOLD, "kRfkTagRgSparkHold", false },
        { TAG_SPARK_KICK, "kRfkTagRgSparkKick", false },
        { TAG_SPREAD, "kRfkTagRgSpread", true },
        { TAG_LIGHT, "kRfkTagRgLight", true },
        { TAG_CHAIN, "kRfkTagRgChain", true },
        { TAG_CHAIN_BELCH, "kRfkTagRgChainBelch", true },
        { TAG_BELCH, "kRfkTagRgBelch", true },
        { TAG_BELCH_CROSS, "kRfkTagRgBelchCross", false },
        { TAG_BELCH_SLICK, "kRfkTagRgBelchSlick", false },
    } };

    // The kit latch's bar ids (DungeonKit::BarLatch, rule 86).
    enum RoogugBars : std::uint32_t
    {
        BAR_SPARK   = 1,
        BAR_SWIG    = 2,
        BAR_BELCH   = 3,
        BAR_BOLT    = 4,
    };

    // creature_text 6168 (rev_roogug_razorfen_kraul.sql; DT roogug.py TEXTS renders the same rows).
    enum RoogugTexts : std::uint8_t
    {
        TEXT_AGGRO      = 0,    // yell: "Careful! You will spill it!"
        TEXT_POUR       = 1,    // boss emote at the slick's player: "%s splashes phlogiston at $N's feet!"
        TEXT_SWIG       = 2,    // yell: "Fine. Roogug drinks the rest!"
        TEXT_SWIG_EMOTE = 3,    // boss emote: "%s takes a long swig from the vial."
        TEXT_DEATH      = 4,    // yell: "Do not... drop... the vial."
    };

    // `.dbtest kraul roogug <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum RoogugActions : std::int32_t
    {
        ACTION_TEST_POUR    = 1,    // a Pour now (and its Spark a second later)
        ACTION_TEST_SWIG    = 2,    // the Swig now, whatever his health
        ACTION_TEST_BELCH   = 3,    // a Belch now (after the Swig only)
        ACTION_TEST_BOLT    = 4,    // a filler bolt now
    };

    enum RoogugData : std::uint32_t
    {
        DATA_TEST_ENGAGED   = 1,
        DATA_TEST_POURS     = 2,
        DATA_TEST_SLICKS    = 3,    // live slicks, unlit and burning
        DATA_TEST_LIT       = 4,
        DATA_TEST_KICKED    = 5,
        DATA_TEST_SWIGGED   = 6,
        DATA_TEST_BELCHES   = 7,
    };

    // D1's tuning (rule 24): one line each, `NH<...> kName{ normal, heroic }`. Damage is a percent of the reference row
    // (RazorfenKraulRework.h: 26 for normal, the 47h:60 pin for heroic), the tank row on the tank (rule 17).
    namespace Tune
    {
        // Pour: a 5 yd slick at a random player's feet (the tank included), first at 6 s, every 12 s; two under two
        // players after the Swig. Unlit 8 s on normal; on heroic until lit.
        inline constexpr std::uint32_t kPourFirstMs = 6000;
        inline constexpr std::uint32_t kPourEveryMs = 12000;
        inline constexpr float kSlickRadiusYd = 5.f;
        inline constexpr NH<std::uint32_t> kSlickUnlitMs{ 8000, 0 };    // 0: until lit (heroic)
        inline constexpr std::uint32_t kPhaseOneSlicks = 1;
        inline constexpr std::uint32_t kPhaseTwoSlicks = 2;
        // A safety cap on live slicks (registry cap 256, RB-57): the oldest unlit one evaporates past it. The spec has
        // no cap; 12 heroic slicks in 100 s and 16 fit at 10 yd spacing (NM 5), so the cap only bounds a fight where
        // every Spark is kicked for minutes.
        inline constexpr std::uint32_t kMaxSlicks = 24;

        // Spark: a 3 s bar 1 s after the Pour, at the Pour's first slick; lights the Pour's slicks (heroic: each with
        // its chain). Inside a slick as it lights: 40% / 60% and Weakened. Kickable: the reward on normal; on heroic
        // switched per cast (F17).
        inline constexpr std::uint32_t kSparkDelayMs = 1000;
        inline constexpr std::uint32_t kSparkCastMs = 3000;
        static_assert(kSparkCastMs >= RazorfenKraulRework::kWarningFloorMs, "the Spark meets the warning floor");
        inline constexpr NH<float> kSparkPct{ 40.f, 60.f };
        inline constexpr std::uint8_t kKickPriority = 2;        // normal: the reward (any free interrupter)
        inline constexpr std::uint8_t kKickPriorityChain = 3;   // heroic, a chain of 2 or more would light
        inline constexpr std::uint8_t kKickPriorityHold = 0;    // heroic, every slick lights alone: do not kick
        inline constexpr std::uint32_t kKickChainMin = 2;

        // Flash: each slick that lights, 5% / 8% to everyone (unavoidable; heroic no cap, ruling 7).
        inline constexpr NH<float> kFlashPct{ 5.f, 8.f };
        // Burning pool: 10 s / 20 s on the lit slick, 5% / 20% a second inside, no Weakened.
        inline constexpr NH<std::uint32_t> kBurnMs{ 10000, 20000 };
        inline constexpr std::uint32_t kBurnTickMs = 1000;
        inline constexpr NH<float> kBurnPct{ 5.f, 20.f };
        // Heroic: touch = centers within 10 yd (KT Neighbors); bots spread 10 yd, 1.5 s before each Pour.
        inline constexpr float kChainTouchYd = 10.f;
        inline constexpr float kSpreadYd = 10.f;
        inline constexpr std::uint32_t kSpreadLeadMs = 1500;
        static_assert(kSpreadLeadMs >= RazorfenKraulRework::kWarningFloorMs, "the Spread meets the warning floor");

        // Swig at 50%: a 2 s drink, then Fire-Belly for the fight. Heartburn 3% / 5% every 3 s. The Belch first 6 s
        // after the Swig, then every 12 s; the Pours resume 12 s after it, so a Belch always falls between two Pours.
        inline constexpr float kSwigAtPct = 50.f;
        inline constexpr std::uint32_t kSwigCastMs = 2000;
        inline constexpr NH<float> kHeartburnPct{ 3.f, 5.f };
        inline constexpr std::uint32_t kHeartburnEveryMs = 3000;
        inline constexpr std::uint32_t kBelchAfterSwigMs = 6000;
        inline constexpr std::uint32_t kPourAfterSwigMs = 12000;
        inline constexpr std::uint32_t kBelchEveryMs = 12000;
        inline constexpr std::uint32_t kBelchCastMs = 2000;
        static_assert(kBelchCastMs >= RazorfenKraulRework::kWarningFloorMs, "the Belch meets the warning floor");
        inline constexpr float kBelchAngleDeg = 60.f;
        inline constexpr float kBelchLengthYd = 20.f;
        inline constexpr NH<float> kBelchPct{ 30.f, 50.f };

        // Lightning Bolt (kept, the filler): a 3 s bar at his victim between his other casts. Normal about the stock
        // 65-87 (5% of the level 26 tank row, 80); heroic 8% of the tank row (s7 #33 A, a guess).
        inline constexpr std::uint32_t kBoltCastMs = 3000;
        inline constexpr std::uint32_t kBoltFirstMs = 9000;
        inline constexpr std::uint32_t kBoltEveryMs = 6000;
        inline constexpr std::uint32_t kBoltSlackMs = 500;      // a bolt must end this long before the next timed bar
        inline constexpr NH<float> kBoltPct{ 5.f, 8.f };

        // The tank's park (rule 92): a 3 yd tank-only circle on a clean spot while he stands in a slick.
        inline constexpr float kParkYd = 3.f;
        inline constexpr float kParkSearchYd = 20.f;
        inline constexpr std::uint32_t kParkLifeMs = 8000;
        inline constexpr std::uint32_t kParkCheckMs = 500;
        inline constexpr float kSlickZBandYd = 4.f;             // a player is "in" a slick within this height

        inline constexpr std::uint32_t kBarRetryMs = 1000;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // How many slicks a Pour throws.
    constexpr std::uint32_t PourCount(bool swigged)
    {
        return swigged ? Tune::kPhaseTwoSlicks : Tune::kPhaseOneSlicks;
    }

    // The next beat: `period` after the last one, never sooner than half a period from now (RB-17).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // The beats once the Swig lands at `now`: the first Belch, then the next Pour.
    struct AfterSwig
    {
        std::uint32_t belchAt;
        std::uint32_t pourAt;
    };
    constexpr AfterSwig BeatsAfterSwig(std::uint32_t now)
    {
        return { now + Tune::kBelchAfterSwigMs, now + Tune::kPourAfterSwigMs };
    }

    // The filler bolt fits when it ends kBoltSlackMs before the next timed bar (`nextBarAt`; 0 = none due).
    constexpr bool BoltFits(std::uint32_t now, std::uint32_t nextBarAt)
    {
        return nextBarAt == 0 || now + Tune::kBoltCastMs + Tune::kBoltSlackMs <= nextBarAt;
    }

    // A slick for the chain rules: its center, its floor and whether it already burns.
    struct SlickPoint
    {
        Vec2 at;
        float z = 0.f;
        bool lit = false;
    };

    inline bool Touches(SlickPoint const& a, SlickPoint const& b, float touchYd)
    {
        return DungeonKit::Distance(a.at, b.at) <= touchYd + 1e-3f && std::fabs(a.z - b.z) <= Tune::kSlickZBandYd;
    }

    // Heroic "fire spreads by touch": every unlit slick reached from the unlit `seeds` by steps of `touchYd` through
    // unlit slicks (a burning pool is already lit: it neither lights again nor carries the fire). Indices into
    // `slicks`, the seeds first (in order), then breadth first. A lit seed is skipped.
    inline std::vector<std::size_t> UnlitChain(std::vector<SlickPoint> const& slicks,
        std::vector<std::size_t> const& seeds, float touchYd)
    {
        std::vector<std::size_t> out;
        std::vector<bool> seen(slicks.size(), false);
        for (std::size_t s : seeds)
            if (s < slicks.size() && !slicks[s].lit && !seen[s])
            {
                seen[s] = true;
                out.push_back(s);
            }
        for (std::size_t head = 0; head < out.size(); ++head)
            for (std::size_t j = 0; j < slicks.size(); ++j)
                if (!seen[j] && !slicks[j].lit && Touches(slicks[out[head]], slicks[j], touchYd))
                {
                    seen[j] = true;
                    out.push_back(j);
                }
        return out;
    }

    // F17: the largest chain one of the Pour's slicks would light alone (the bots kick when it is 2 or more: "the new
    // slick touches a cluster"). Two slicks of one Pour that touch each other make a chain of 2.
    inline std::size_t LargestSeedChain(std::vector<SlickPoint> const& slicks, std::vector<std::size_t> const& seeds,
        float touchYd)
    {
        std::size_t best = 0;
        for (std::size_t s : seeds)
            best = std::max(best, UnlitChain(slicks, { s }, touchYd).size());
        return best;
    }

    // The Spark's interrupt priority for the descriptor: normal always the reward; heroic only for a chain of 2+.
    constexpr std::uint8_t SparkKickPriority(bool heroic, std::size_t largestChain)
    {
        if (!heroic)
            return Tune::kKickPriority;
        return largestChain >= Tune::kKickChainMin ? Tune::kKickPriorityChain : Tune::kKickPriorityHold;
    }

    // Every slick that lights adds its Flash (no cap, ruling 7): the sum dealt to each player.
    constexpr float FlashTotalPct(bool heroic, std::size_t slicksLit)
    {
        return Tune::kFlashPct(heroic) * float(slicksLit);
    }

    // The oldest unlit slick past the cap evaporates: how many go when `live` slicks are up and `adding` land.
    constexpr std::uint32_t SlicksOverCap(std::uint32_t live, std::uint32_t adding)
    {
        return live + adding > Tune::kMaxSlicks ? live + adding - Tune::kMaxSlicks : 0;
    }

    // The heroic damage ladder (S "Heroic against normal": every value equal or higher).
    constexpr bool HeroicAtLeastNormal()
    {
        return Tune::kSparkPct.heroic >= Tune::kSparkPct.normal && Tune::kFlashPct.heroic >= Tune::kFlashPct.normal
            && Tune::kBurnPct.heroic >= Tune::kBurnPct.normal && Tune::kBurnMs.heroic >= Tune::kBurnMs.normal
            && Tune::kBelchPct.heroic >= Tune::kBelchPct.normal
            && Tune::kHeartburnPct.heroic >= Tune::kHeartburnPct.normal
            && Tune::kBoltPct.heroic >= Tune::kBoltPct.normal;
    }
    static_assert(HeroicAtLeastNormal(), "heroic is at least normal on every value");

    // Normal's worst run from one failure (S "No chain reaches 100%"): Spark + one burn tick + one Flash.
    constexpr float NormalWorstFromOneFailure()
    {
        return Tune::kSparkPct.normal + Tune::kBurnPct.normal + Tune::kFlashPct.normal;
    }
    static_assert(NormalWorstFromOneFailure() < 100.f, "no normal chain reaches 100% from one failure");
}

#endif

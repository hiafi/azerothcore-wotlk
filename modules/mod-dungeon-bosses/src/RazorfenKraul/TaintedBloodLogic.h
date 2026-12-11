/*
 * mod-dungeon-bosses, Razorfen Kraul D9: The Tainted Blood's pure rules and numbers. WP-S0's stub (handoff section 3.2
 * item 7), filled by D9. Build spec docs/dungeons/razorfen-kraul-rework.md (S:1173-1217), handoff section 3.5 row D9,
 * sections 3.6, 3.8, section 7 #15, #16, #23 A, #36, #38. Tested by tests/razorfen_kraul_tainted_blood_test.cpp; the DT
 * test (apps/dbc-tools lib/test_razorfen_kraul_tainted_blood.py) pins the spell ids, the creature ids, the texts and
 * every number the data repeats against this file. No engine headers.
 *
 *   TB1  Curse of Blood  a 2 s cast on the tank at 5 s, then every 20 s: more Physical damage taken for 2 min, a Curse
 *                        (removing it is a reward: the descriptor's dispel list)
 *   TB2  Clots           at 75, 50 and 25% health he sheds a Clot (heroic two) 15 yd away on a bearing with floor the
 *                        whole way to him (section 7 #23 A: 15 of 24 bearings on the ruled spot); it crawls back over
 *                        10 s and heals him 10% of his health on arrival; kill the Clots first (the descriptor)
 *   TB3  Tainted puddle  heroic: a 4 yd persistent puddle where a Clot dies, for the rest of the fight, 20% a second
 *
 * Every spell sits in kSpellsTaintedBlood (220850-220879). Health is RazorfenKraulRework.h Health (never restated).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_TAINTEDBLOOD_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_TAINTEDBLOOD_LOGIC_H

#include "RazorfenKraulRework.h"
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <vector>

namespace RazorfenKraulTaintedBlood
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsTaintedBlood;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_TAINTED_BLOOD;

    // apps/dbc-tools source/npcs/razorfen_kraul/the_tainted_blood.py declares each (same ids; the DT test diffs them).
    enum TaintedBloodSpells : std::uint32_t
    {
        SPELL_CURSE_OF_BLOOD    = 220850,   // TB1 the 2 s cast on the tank; its aura (+Physical damage taken, a Curse)
        SPELL_CLOT_ABSORBED     = 220851,   // TB2 the heal on arrival (base point 0 set by the script)
        SPELL_PUDDLE_TICK       = 220852,   // TB3 the tick: 20% of the reference row (spell_dungeon_refflat_damage)
        SPELL_PUDDLE_LOOK       = 220853,   // TB3 a puddle stalker's look (SV 90601, the 4 yd shadow quad)
    };
    inline constexpr std::uint32_t kFirstSpell = SPELL_CURSE_OF_BLOOD;
    inline constexpr std::uint32_t kLastSpell = SPELL_PUDDLE_LOOK;
    inline constexpr std::uint32_t kSpellsUsed = kLastSpell - kFirstSpell + 1;
    // 220854-220879 spare (released at the report).

    // creature_text groups of 301898 (rule 99: boss emotes, type 41; the hand SQL rev writes them).
    enum TaintedBloodTexts : std::uint8_t
    {
        EMOTE_SHED              = 0,    // "%s sheds a Clot!"
        EMOTE_SHED_TWO          = 1,    // "%s sheds two Clots!" (heroic)
        EMOTE_ABSORB            = 2,    // "%s takes the Clot back into itself and mends." (a Clot arrived)
    };

    // Registry tags and drill tags (G1's table reserves 860-869 for D9; no drill row exists yet, so these are the
    // table's first entries and the same numbers a later drill row would use).
    enum TaintedBloodTags : std::uint32_t
    {
        TAG_PUDDLE              = 860,  // the tainted puddle's persistent zone
        TAG_CURSE               = 861,  // the Curse of Blood bar
        TAG_SHED                = 862,  // a shed (the drill's group tag; no registry mechanic)
    };

    // Bot priorities (the descriptor; BM MechanicDescriptor.h: higher first, 0 = never kick).
    inline constexpr std::int8_t kKillClotPriority = 2;         // Clots first, the boss after (S:1196)
    inline constexpr std::uint8_t kDispelCursePriority = 2;     // a reward (S: "Curse dispel: reward")

    // `.dbtest kraul tainted <mechanic>` (DoAction) and its reads (GetData).
    enum TaintedBloodActions : std::int32_t
    {
        ACTION_TEST_SHED        = 1,    // shed now (the next threshold is consumed)
        ACTION_TEST_CURSE       = 2,    // Curse of Blood now (when not casting)
        ACTION_TEST_PUDDLE      = 3,    // a tainted puddle under the tank (any difficulty)
        ACTION_CLOT_ARRIVED     = 4,    // a Clot reached him (the Clot's AI sends it)
    };
    enum TaintedBloodData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_SHEDS         = 2,
        DATA_TEST_CLOTS         = 3,
        DATA_TEST_PUDDLES       = 4,
        DATA_TEST_ABSORBED      = 5,
    };

    // ---------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constant, every timer named, the 1.5 s warning floor asserted). Damage is a
    // percent of the reference row (90:28 normal, 90h:60 heroic), the tank row on the tank (rule 17).
    // ---------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // TB1 Curse of Blood (stock 8282: a Curse, flat Physical damage taken for 2 min; the flat amount of the stock
        // spell is far below the body here, so the copy is a percent: designer question 1).
        inline constexpr std::uint32_t kCurseFirstMs = 5000;
        inline constexpr std::uint32_t kCurseEveryMs = 20000;
        inline constexpr std::uint32_t kCurseCastMs = 2000;
        inline constexpr std::uint32_t kCurseDurationMs = 120000;
        inline constexpr std::int32_t kCursePct = 20;           // +20% Physical damage taken (the aura's base point)
        inline constexpr std::uint32_t kCurseRetryMs = 1000;    // a refused or lost bar: again soon

        // TB2 Clots.
        inline constexpr std::array<float, 3> kShedAtPct{ 75.f, 50.f, 25.f };
        inline constexpr std::uint32_t kShedCount = 3;          // the group failure cap: three sheds
        inline constexpr NH<std::uint32_t> kClotsPerShed{ 1, 2 };
        inline constexpr float kShedYd = 15.f;                  // from the boss, on a floor bearing
        inline constexpr std::uint32_t kBearingCount = 24;      // every 15 degrees
        inline constexpr float kBearingStepDeg = 360.f / 24.f;
        inline constexpr std::uint32_t kBearingApartSteps = 4;  // heroic: the two Clots at least 60 degrees apart
        inline constexpr float kFloorStepYd = 2.f;              // the floor probe along a bearing
        inline constexpr float kFloorMaxStepZ = 2.5f;           // the most the floor may rise or fall between probes
        inline constexpr std::uint32_t kCrawlMs = 10000;        // over 10 s, a slow keeps the Clot on the floor longer
        inline constexpr float kClotReachYd = 2.f;              // arrived when this close to him (2D)
        inline constexpr std::uint32_t kClotStuckMs = 4000;     // the walk's progress watch (a root: re-aim)
        inline constexpr std::uint32_t kClotSafetyMs = 45000;   // a Clot still alive this long arrives (logged)
        inline constexpr std::uint32_t kClotCorpseMs = 5000;
        // R-1-B m5 (rule 91, W24, W25): the shed bearing was floored from where he stood, but the tank may hold him
        // elsewhere since (s7 #23 A), so the straight crawl is re-checked against the navmesh raycast this often; a
        // line that does not reach him (within the slack) is walked with the pathfinder instead.
        inline constexpr std::uint32_t kClotLineCheckMs = 500;
        inline constexpr float kClotLineSlackYd = 1.f;          // rule 91: the lane reaches if it is >= dist - 1
        inline constexpr float kHealPct = 10.f;                 // of his maximum health on arrival
        inline constexpr std::uint32_t kShedRetryMs = 1000;     // no valid bearing: look again
        inline constexpr std::uint32_t kShedGiveUpMs = 30000;   // none for this long: that shed is skipped (logged)

        // TB3 the tainted puddle (heroic).
        inline constexpr float kPuddleRadiusYd = 4.f;
        inline constexpr std::uint32_t kPuddleArmMs = 1500;     // the marker shows at once; it counts after this
        inline constexpr std::uint32_t kPuddleTickMs = 1000;
        inline constexpr float kPuddleTickPct = 20.f;           // of the reference row, every tick
        inline constexpr std::uint32_t kPuddleTickHundredths = 2000;
        inline constexpr float kPuddleCleanMarginYd = 1.5f;     // a shed spot stays this far outside a puddle's edge
                                                                // (the boss's CleanSpot circle: radius + margin)
    }

    // The 1.5 s warning floor (rule 7, the teaching tier): the cast bar and the puddle's arming never undercut it.
    static_assert(Tune::kCurseCastMs >= RazorfenKraulRework::kWarnFloorMs);
    static_assert(Tune::kPuddleArmMs >= RazorfenKraulRework::kWarnFloorMs);
    static_assert(Tune::kBearingCount * Tune::kBearingStepDeg == 360.f);
    static_assert(Tune::kShedAtPct.size() == Tune::kShedCount);
    static_assert(Tune::kPuddleTickHundredths == Tune::kPuddleTickPct * 100.f);

    // ---------------------------------------------------------------------------------------------------------------
    // Pure rules (host-tested).
    // ---------------------------------------------------------------------------------------------------------------

    // The next shed that is due: the index into kShedAtPct of the threshold his health has reached, given how many
    // sheds went already (each threshold sheds once, in order; a heal back above one never sheds it again). nullopt:
    // none due (all three gone, or health above the next).
    inline std::optional<std::uint32_t> NextShedDue(std::uint32_t shedsDone, float healthPct)
    {
        if (shedsDone >= Tune::kShedCount)
            return std::nullopt;
        if (healthPct > Tune::kShedAtPct[shedsDone])
            return std::nullopt;
        return shedsDone;
    }

    // The heal of one arrived Clot: pct of his maximum health, rounded, at least 1.
    inline std::uint32_t ClotHeal(std::uint32_t maxHealth, float pct = Tune::kHealPct)
    {
        auto const heal = static_cast<std::uint32_t>(std::lround(static_cast<double>(maxHealth) * pct / 100.0));
        return heal > 0 ? heal : 1;
    }

    // The crawl speed that takes a Clot from `shedYd` to within `reachYd` of him in `crawlMs` (yd/s).
    inline float CrawlSpeed(float shedYd = Tune::kShedYd, float reachYd = Tune::kClotReachYd,
        std::uint32_t crawlMs = Tune::kCrawlMs)
    {
        if (crawlMs == 0 || shedYd <= reachYd)
            return 0.f;
        return (shedYd - reachYd) / (static_cast<float>(crawlMs) / 1000.f);
    }

    // R-1-B m5: whether the straight crawl may stay straight: the raycast's free length reaches the Clot's goal
    // (rule 91: lane >= dist - 1). A Clot already beside him always may.
    constexpr bool LineReaches(float rayYd, float distYd)
    {
        return distYd <= Tune::kClotLineSlackYd || rayYd >= distYd - Tune::kClotLineSlackYd;
    }

    // The bearing of step i (radians, [0, 2pi)).
    inline float BearingOfStep(std::uint32_t step)
    {
        return static_cast<float>(step % Tune::kBearingCount) * (DungeonKit::kTwoPi / float(Tune::kBearingCount));
    }

    // Floor the whole way (section 7 #23 A): `floors[i]` is the floor height probed at the i-th point along the
    // bearing (nullopt: none there); every one must exist and lie within maxStepZ of the one before it (the first
    // against startZ). A cliff, a gap or another level fails the bearing.
    inline bool FloorAllTheWay(float startZ, std::vector<std::optional<float>> const& floors,
        float maxStepZ = Tune::kFloorMaxStepZ)
    {
        if (floors.empty())
            return false;
        float z = startZ;
        for (std::optional<float> const& floor : floors)
        {
            if (!floor || std::fabs(*floor - z) > maxStepZ)
                return false;
            z = *floor;
        }
        return true;
    }

    // The probe distances along a bearing: every kFloorStepYd up to and including kShedYd.
    inline std::vector<float> ProbeDistances(float shedYd = Tune::kShedYd, float stepYd = Tune::kFloorStepYd)
    {
        std::vector<float> out;
        if (stepYd <= 0.f || shedYd <= 0.f)
            return out;
        float s = 0.f;
        while (s < shedYd - 1e-3f)
        {
            s = std::fmin(shedYd, s + stepYd);
            out.push_back(s);
        }
        return out;
    }

    // The circular distance between two bearing steps (0..kBearingCount / 2).
    inline std::uint32_t StepsApart(std::uint32_t a, std::uint32_t b)
    {
        std::uint32_t const d = a > b ? a - b : b - a;
        std::uint32_t const wrap = Tune::kBearingCount - d;
        return d < wrap ? d : wrap;
    }

    // `count` bearings out of `valid` (step indexes), uniform over the valid ones, each new one at least `apart` steps
    // from those already chosen; when no valid bearing is that far apart (a narrow cave) the rest are any unchosen
    // valid ones, and when fewer valid bearings exist than `count` only those come back (the caller logs it).
    // `roll(n)` returns an index in [0, n): the engine passes urand, the host test a script.
    inline std::vector<std::uint32_t> PickBearings(std::vector<std::uint32_t> valid, std::uint32_t count,
        std::uint32_t apart, std::function<std::uint32_t(std::uint32_t)> const& roll)
    {
        std::vector<std::uint32_t> chosen;
        while (chosen.size() < count && !valid.empty())
        {
            std::vector<std::uint32_t> pool;
            for (std::uint32_t const step : valid)
            {
                bool far = true;
                for (std::uint32_t const taken : chosen)
                    if (StepsApart(step, taken) < apart)
                        far = false;
                if (far)
                    pool.push_back(step);
            }
            if (pool.empty())
                pool = valid;
            std::uint32_t const pick = pool[roll(static_cast<std::uint32_t>(pool.size())) % pool.size()];
            chosen.push_back(pick);
            for (std::size_t i = 0; i < valid.size(); ++i)
                if (valid[i] == pick)
                {
                    valid.erase(valid.begin() + static_cast<std::ptrdiff_t>(i));
                    break;
                }
        }
        return chosen;
    }

    // The time a Clot needs to cover `coveredYd` at `speed` slowed by `slowPct` percent (the host test's model of a
    // slow; 0xFFFFFFFF: a full root never arrives).
    inline std::uint32_t CrawlTimeMs(float coveredYd, float speed, std::int32_t slowPct)
    {
        float const rate = speed * (1.f - std::fmax(0.f, std::fmin(100.f, static_cast<float>(slowPct))) / 100.f);
        if (rate <= 0.f)
            return 0xFFFFFFFFu;
        return static_cast<std::uint32_t>(std::lround(coveredYd / rate * 1000.f));
    }
}

#endif

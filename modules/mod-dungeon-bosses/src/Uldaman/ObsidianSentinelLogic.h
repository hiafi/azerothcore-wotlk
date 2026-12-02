/*
 * mod-dungeon-bosses, Uldaman D4: the Obsidian Sentinel (7023), the pure, host-testable part (no engine headers;
 * tests/uldaman_sentinel_test.cpp). The spell ids of kSpellsSentinel (214870-214909), the creature id it adds, the
 * registry tags (the uldaman-shapes drill's Sentinel block 60-69, LESSONS A.3 #4), the text groups, the tuning
 * (`namespace Tune`, handoff section 3.5 rule 24) and the rules a host test pins: the directive cycle and its cast
 * slots (section 7 #26 (d): a random order of the three abilities, never the same one twice in a row across a
 * switch), the marks crumbling at the switch to Destruction, Splintered's damage factor, the Destruction Splinter's
 * farthest player, the Glass Lance's target swap (section 7 #26 (c): less than 10 yd of floor behind a target swaps
 * it) and the line's run inside the cavern, the mirrors' nearest player, the heals and the Reforging Shard's fate.
 *
 * Build spec: docs/dungeons/uldaman-rework.md "## Obsidian Sentinel" (OS0-OS6, Build spec 1295), ruling 17; handoff
 * section 3.5 row D4, rules 1-47 and the kick and dispel table, sections 3.6, 3.8 (the cavern), 3.9 row 5, section 7
 * #5 A, #9 A (Reconstitute on Arcane, the three bars Physical and uninterruptible), #10 A, #15 A, #24 A (the
 * Destruction Splinter on the farthest player; shards take the tank first), #25 A, #26 (c) and (d) A, section 10.
 * Health is UldamanRework.h Health: never restated here.
 *
 * No stock code is mirrored: the stock unit ran SmartAI 7023 (Reflection 9906, Splintered Obsidian 10072, Summon
 * Obsidian Shard 10061; dropped by rev_obsidian_sentinel_uldaman.sql); every spell is a new row in the slice (rule
 * 16); the stock shard 7209 keeps its own Spell Reflection 9941 (cast, never edited: rule 40).
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_OBSIDIANSENTINEL_LOGIC_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_OBSIDIANSENTINEL_LOGIC_H

#include "UldamanRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace UldamanSentinel
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;
    using UldamanRework::kSpellsSentinel;
    using UldamanRework::kWarningFloorMs;

    // Every spell of this WP sits in this slice (UldamanRework.h; ids.yaml reservation `uldaman`).
    inline constexpr UldamanRework::IdSlice kSpellSlice = kSpellsSentinel;

    // Declared in apps/dbc-tools source/npcs/uldaman/obsidian_sentinel.py (same ids; lib/test_uldaman_sentinel.py pins
    // each name to its offset).
    enum SentinelSpells : std::uint32_t
    {
        SPELL_DIRECTIVE_DESTRUCTION     = kSpellSlice.first + 0,    // OS1: the red glow, a state aura on him
        SPELL_DIRECTIVE_PRESERVATION    = kSpellSlice.first + 1,    // OS1: the blue glow
        SPELL_DIRECTIVE_EXCAVATION      = kSpellSlice.first + 2,    // OS1: the amber glow
        SPELL_OBSIDIAN_SLAM             = kSpellSlice.first + 3,    // OS2: the 3 s bar, Physical, InterruptFlags 0
        SPELL_OBSIDIAN_SLAM_FAST        = kSpellSlice.first + 4,    // OS2 heroic: the 2.5 s bar
        SPELL_SLAM_HIT                  = kSpellSlice.first + 5,    // OS2: the hit, resolve copy (Nature)
        SPELL_SLAM_SHOCKWAVE_LOOK       = kSpellSlice.first + 6,    // OS2b: the stone shell flung outward (look)
        SPELL_RUBBLE_HIT                = kSpellSlice.first + 7,    // OS2c: Rubble's tick, resolve copy (Nature)
        SPELL_PIT_HIT                   = kSpellSlice.first + 8,    // OS3c: the Pit's tick, resolve copy (Nature)
        SPELL_TRENCH_HIT                = kSpellSlice.first + 9,    // OS4c: the Trench's tick, resolve copy (Nature)
        SPELL_RUBBLE_LOOK               = kSpellSlice.first + 10,   // OS2c: the sand pit look on a mark stalker
        SPELL_PIT_LOOK                  = kSpellSlice.first + 11,   // OS3c: the smaller pit look
        SPELL_SPLINTER                  = kSpellSlice.first + 12,   // OS3: the 2 s bar, Physical, InterruptFlags 0
        SPELL_SPLINTER_THROW            = kSpellSlice.first + 13,   // OS3a / OS3c: the hurled shard (look, a missile)
        SPELL_SPLINTER_HIT              = kSpellSlice.first + 14,   // OS3a / OS3c: the impact, resolve copy (Nature)
        SPELL_BURROW_LOOK               = kSpellSlice.first + 15,   // OS3c: the shard burrowing (look)
        SPELL_SPLINTERED                = kSpellSlice.first + 16,   // OS5: on him, -5% damage done, -10% size a stack
        SPELL_REFORGE                   = kSpellSlice.first + 17,   // OS3b: the Reforging Shard's channel (Nature)
        SPELL_REFORGE_HEAL              = kSpellSlice.first + 18,   // OS3b: a tick of it on him (the script's amount)
        SPELL_GLASS_LANCE               = kSpellSlice.first + 19,   // OS4: the 2.5 s bar, Physical, InterruptFlags 0
        SPELL_LANCE_HIT                 = kSpellSlice.first + 20,   // OS4a / OS4c: the line, resolve copy (Arcane)
        SPELL_LANCE_BEAM                = kSpellSlice.first + 21,   // OS4 / OS6: the beam look (a short channel)
        SPELL_RECONSTITUTE              = kSpellSlice.first + 22,   // OS4b: the 3 s Arcane cast (kickable)
        SPELL_RECONSTITUTE_HEAL         = kSpellSlice.first + 23,   // OS4b missed: the heal (the script's amount)
        SPELL_MIRROR_HIT                = kSpellSlice.first + 24,   // OS6 heroic: a relayed line (Arcane)
        // kSpellSlice.first + 25 .. kSpellSlice.last (214895-214909): spare
    };
    std::uint32_t constexpr kSpellCount = 25;
    static_assert(kSpellSlice.Contains(SPELL_DIRECTIVE_DESTRUCTION) && kSpellSlice.Contains(SPELL_MIRROR_HIT),
        "the Sentinel's spells sit in the slice");

    // The stock shard's own reflect (Spell Reflection 9941, 20%: FACTS-STOCK flag 10), its template addon aura. Cast on
    // a shard that lacks it (a heroic copy without the addon), never edited (rule 40).
    std::uint32_t constexpr SPELL_STOCK_SHARD_REFLECTION = 9941;

    // NPC_OBSIDIAN_SHARD 7209, NPC_REFORGING_SHARD 301225 and the mark stalker NPC_SENTINEL_MARK 301226 (the looks of
    // Rubble, the Pit and the Lance's wall end) are UldamanRework.h's.
    using UldamanRework::NPC_SENTINEL_MARK;

    // Registry tags: the uldaman-shapes drill's Sentinel block 60-69 (BM MechanicDrill.h kUlTag*, WP-G2's names and
    // values; change both together, LESSONS A.3 #4). The drill groups every Excavation hit under one tag. 66 and 67
    // are the drill's own judges (a Reconstitute nobody kicked, a DPS on a shard twin): the live fight registers
    // nothing under them. 68-69: spare.
    enum SentinelTags : std::uint32_t
    {
        TAG_EXCAVATION          = 60,   // OS2c / OS3c / OS4c: the Excavation Slam, Splinter and Lance (Weakened)
        TAG_MARKS               = 61,   // Rubble, the Pit and the Trench (lasting)
        TAG_SLAM                = 62,   // OS2a / OS2b: the 15 yd Destruction Slam, the 6 to 20 yd Preservation donut
        TAG_SPLINTER            = 63,   // OS3a: the Destruction Splinter's 6 yd impact
        TAG_LANCE               = 64,   // OS4a: the Destruction Glass Lance to the wall
        TAG_MIRROR              = 65,   // OS6 heroic: a line a shard relays (either directive)
        TAG_RECONSTITUTE        = 66,   // drill only: a Reconstitute not kicked
        TAG_SHARD               = 67,   // drill only: a DPS on a shard twin (reported)
    };

    // The tag table the drill shares (lib/test_uldaman_sentinel.py diffs it against MechanicDrill.h when BM_SRC is
    // set).
    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
    };
    inline constexpr std::array<DrillTag, 8> kDrillTags{ {
        { TAG_EXCAVATION, "kUlTagExcavation" },
        { TAG_MARKS, "kUlTagMarks" },
        { TAG_SLAM, "kUlTagSlam" },
        { TAG_SPLINTER, "kUlTagSplinter" },
        { TAG_LANCE, "kUlTagLance" },
        { TAG_MIRROR, "kUlTagMirror" },
        { TAG_RECONSTITUTE, "kUlTagReconstitute" },
        { TAG_SHARD, "kUlTagShard" },
    } };

    // Texts (creature_text 7023, SP's lines as they are: he has no stock rows; rev_obsidian_sentinel_uldaman.sql).
    enum SentinelTexts : std::uint8_t
    {
        SAY_AGGRO               = 0,    // yell
        EMOTE_DESTRUCTION       = 1,    // 41, OS1
        EMOTE_PRESERVATION      = 2,    // 41, OS1
        EMOTE_EXCAVATION        = 3,    // 41, OS1
        EMOTE_REFORGING_SHARD   = 4,    // 41, OS3b
        EMOTE_RECONSTITUTE      = 5,    // 41, OS4b
        SAY_DEATH               = 6,    // yell
    };

    // `.dbtest uldaman sentinel <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum SentinelActions : std::int32_t
    {
        ACTION_TEST_NEXT            = 1,    // the next directive now
        ACTION_TEST_DESTRUCTION     = 2,    // switch to this directive now
        ACTION_TEST_PRESERVATION    = 3,
        ACTION_TEST_EXCAVATION      = 4,
        ACTION_TEST_SLAM            = 5,    // this ability now, under the directive in force
        ACTION_TEST_SPLINTER        = 6,
        ACTION_TEST_LANCE           = 7,
    };

    enum SentinelData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_DIRECTIVE     = 2,
        DATA_TEST_CASTS         = 3,
        DATA_TEST_SHARDS        = 4,
        DATA_TEST_SPLINTERED    = 5,
    };

    // The Reforging Shard's AI tells the Sentinel how its channel ended (SetData on the Sentinel: id, value).
    std::uint32_t constexpr kDataReforgeEnded = 100;
    enum class ReforgeEnd : std::uint8_t
    {
        Kicked = 1,     // interrupted (a kick or a silence)
        Finished = 2,   // the full 15 s
        Lost = 3,       // ended with neither callback (the Sentinel out of reach, a refused cast)
    };

    constexpr char const* NameOf(ReforgeEnd e)
    {
        switch (e)
        {
            case ReforgeEnd::Kicked:
                return "kicked";
            case ReforgeEnd::Finished:
                return "finished";
            default:
                return "lost";
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // OS1 the directives and their abilities
    // ----------------------------------------------------------------------------------------------------------------
    enum class Directive : std::uint8_t
    {
        Destruction = 0,    // red: everything reaches further
        Preservation = 1,   // blue: everything protects or repairs it
        Excavation = 2,     // amber: everything leaves a mark
    };
    std::uint32_t constexpr kDirectiveCount = 3;

    enum class Ability : std::uint8_t
    {
        Slam = 0,       // OS2
        Splinter = 1,   // OS3
        Lance = 2,      // OS4 (Reconstitute under Preservation)
    };
    std::uint32_t constexpr kAbilityCount = 3;

    constexpr Directive NextDirective(Directive d)
    {
        return static_cast<Directive>((static_cast<std::uint8_t>(d) + 1) % kDirectiveCount);
    }

    constexpr char const* NameOf(Directive d)
    {
        switch (d)
        {
            case Directive::Destruction:
                return "destruction";
            case Directive::Preservation:
                return "preservation";
            default:
                return "excavation";
        }
    }

    constexpr char const* NameOf(Ability a)
    {
        switch (a)
        {
            case Ability::Slam:
                return "slam";
            case Ability::Splinter:
                return "splinter";
            default:
                return "lance";
        }
    }

    // SP OS1: Excavation's marks (Rubble, the Pit, the Trench) crumble when the directive switches to Destruction.
    constexpr bool MarksCrumbleOn(Directive next)
    {
        return next == Directive::Destruction;
    }

    using Order = std::array<Ability, kAbilityCount>;

    // The six orders of the three abilities, in a fixed table (the pick is deterministic in its roll).
    inline constexpr std::array<Order, 6> kOrders{ {
        { { Ability::Slam, Ability::Splinter, Ability::Lance } },
        { { Ability::Slam, Ability::Lance, Ability::Splinter } },
        { { Ability::Splinter, Ability::Slam, Ability::Lance } },
        { { Ability::Splinter, Ability::Lance, Ability::Slam } },
        { { Ability::Lance, Ability::Slam, Ability::Splinter } },
        { { Ability::Lance, Ability::Splinter, Ability::Slam } },
    } };

    // SP OS1 and section 7 #26 (d): each directive casts all three once in a random order, never the same one twice in
    // a row across a switch: the new order's first is not the ability the previous directive fired last (`last`
    // empty at the pull). `roll` is any random number (the engine's urand).
    inline Order PickOrder(std::optional<Ability> last, std::uint32_t roll)
    {
        std::array<std::size_t, 6> ok{};
        std::size_t n = 0;
        for (std::size_t i = 0; i < kOrders.size(); ++i)
            if (!last || kOrders[i][0] != *last)
                ok[n++] = i;
        return kOrders[ok[roll % n]];
    }

    // ----------------------------------------------------------------------------------------------------------------
    // OS5 Splintered: each Splinter adds a stack (3 at most), -5% damage done a stack; a finished Reconstitute clears
    // them. His melee carries the aura; the script scales his registry hits by the same factor (they ignore the
    // caster's modifiers, rule 2).
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kSplinteredMaxStacks = 3;
    float constexpr kSplinteredDamagePctPerStack = 5.f;
    float constexpr kSplinteredScalePctPerStack = 10.f;

    constexpr float SplinteredFactor(std::uint32_t stacks)
    {
        return 1.f - kSplinteredDamagePctPerStack / 100.f * static_cast<float>(std::min(stacks, kSplinteredMaxStacks));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks
    // ----------------------------------------------------------------------------------------------------------------

    // OS3a (section 7 #24 A): the player farthest from `from`; none for an empty list. Ties to the lower index.
    inline std::optional<std::size_t> FarthestIndex(Vec2 from, std::vector<Vec2> const& players)
    {
        std::optional<std::size_t> best;
        float bestD = -1.f;
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            float const d = DungeonKit::Distance(from, players[i]);
            if (d > bestD + 1e-4f)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // OS6: the player nearest `from` (a shard); none for an empty list. Ties to the lower index.
    inline std::optional<std::size_t> NearestIndex(Vec2 from, std::vector<Vec2> const& players)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            float const d = DungeonKit::Distance(from, players[i]);
            if (!best || d < bestD - 1e-4f)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // The yards a ray from `origin` along `bearing` runs before it leaves `box` (0 when the origin is outside it),
    // capped at `maxYd`: the Glass Lance never runs past the cavern's box even where the collision probe meets no wall.
    inline float RunInsideBox(Vec2 origin, float bearing, float maxYd, UldamanRework::RoomBox const& box)
    {
        if (origin.x < box.minX || origin.x > box.maxX || origin.y < box.minY || origin.y > box.maxY)
            return 0.f;
        float const dx = std::cos(bearing);
        float const dy = std::sin(bearing);
        float run = maxYd;
        if (dx > 1e-6f)
            run = std::min(run, (box.maxX - origin.x) / dx);
        else if (dx < -1e-6f)
            run = std::min(run, (box.minX - origin.x) / dx);
        if (dy > 1e-6f)
            run = std::min(run, (box.maxY - origin.y) / dy);
        else if (dy < -1e-6f)
            run = std::min(run, (box.minY - origin.y) / dy);
        return std::max(0.f, run);
    }

    // One Glass Lance candidate: how far the player stands from him and how far the line runs to the wall on that
    // bearing.
    struct LanceCandidate
    {
        float distYd = 0.f;
        float wallYd = 0.f;
    };

    // Section 7 #26 (c): a target with less than `minBehindYd` of floor behind it is swapped for another player.
    constexpr bool LanceTargetOk(LanceCandidate c, float minBehindYd)
    {
        return c.wallYd - c.distYd >= minBehindYd;
    }

    // OS4 (tank included): a random player among those with enough floor behind them; with none, a random player all
    // the same (the line still runs to the wall). `roll` is any random number.
    inline std::optional<std::size_t> PickLanceTarget(std::vector<LanceCandidate> const& candidates, float minBehindYd,
        std::uint32_t roll)
    {
        if (candidates.empty())
            return std::nullopt;
        std::vector<std::size_t> ok;
        for (std::size_t i = 0; i < candidates.size(); ++i)
            if (LanceTargetOk(candidates[i], minBehindYd))
                ok.push_back(i);
        if (ok.empty())
            return roll % candidates.size();
        return ok[roll % ok.size()];
    }

    // OS6: only a living shard relays the line. When `gone(m.shard)` holds for a mirror registered with the Lance (its
    // shard died during the bar), it leaves `mirrors` and is handed back, so its line is cancelled before it lands.
    // Templated on the mirror type (any struct with a `shard` member) so the host test drives it without the engine.
    template <typename Mirror, typename Gone>
    std::vector<Mirror> TakeMirrorsOf(std::vector<Mirror>& mirrors, Gone gone)
    {
        std::vector<Mirror> taken;
        std::vector<Mirror> kept;
        for (Mirror& m : mirrors)
        {
            if (gone(m.shard))
                taken.push_back(std::move(m));
            else
                kept.push_back(std::move(m));
        }
        mirrors = std::move(kept);
        return taken;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Reforging Shard (OS3b)
    // ----------------------------------------------------------------------------------------------------------------
    enum class ShardFate : std::uint8_t
    {
        Crumble = 0,    // it falls apart (normal)
        Mirror = 1,     // it stays standing as a mirror until killed (heroic)
    };

    // SP OS3b and Heroic: normal crumbles when interrupted (and, the built default, when its channel ends); heroic
    // stays as a mirror until killed either way.
    constexpr ShardFate ReforgingShardFate(bool heroic)
    {
        return heroic ? ShardFate::Mirror : ShardFate::Crumble;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Clocks (rule 11)
    // ----------------------------------------------------------------------------------------------------------------
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (SP Build spec 1295 and "Tuning starting points"; section 7 #25 A: the guesses as written; rule 24).
    // Damage is a percent of the reference row (N level 40 normal, H the pinned 60 heroic).
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // OS1 the directive: at the pull and every 25 s (heroic 20 s), Destruction, Preservation, Excavation. The
        // three abilities at +4, +11 and +18 s after the switch (heroic +3, +9, +15), in a random order.
        inline constexpr NH<std::uint32_t> kDirectiveMs{ 25000, 20000 };
        inline constexpr NH<std::array<std::uint32_t, 3>> kSlotMs{ { { 4000, 11000, 18000 } },
            { { 3000, 9000, 15000 } } };
        std::uint32_t constexpr kRetryMs = 1000;        // a refused bar is retried (rule 15)
        std::uint32_t constexpr kBarLostGraceMs = 1500; // a bar gone with neither callback: let go after this
        std::uint8_t constexpr kReconstituteKickPriority = 2;
        std::uint8_t constexpr kReforgeKickPriority = 2;
        std::int8_t constexpr kReforgingShardTargetPriority = 3;    // SP Boss data: the Reforging Shard first
        std::int8_t constexpr kObsidianShardTargetPriority = 2;     // then the Obsidian Shard, then him

        // OS2 Obsidian Slam: a 3 s (heroic 2.5 s) bar on himself; Physical, InterruptFlags 0 (section 7 #9 A).
        inline constexpr NH<std::uint32_t> kSlamCastMs{ 3000, 2500 };
        static_assert(kSlamCastMs.heroic >= kWarningFloorMs, "the heroic Slam meets the warning floor");
        float constexpr kSlamOutYd = 15.f;              // Destruction: everyone out, melee too
        float constexpr kSlamInInnerYd = 6.f;           // Preservation: in under it (6 yd) or beyond 20 yd
        float constexpr kSlamInOuterYd = 20.f;
        float constexpr kSlamDigYd = 6.f;               // Excavation: melee out, then Rubble stays
        inline constexpr NH<float> kSlamPct{ 40.f, 60.f };      // Destruction and Preservation
        inline constexpr NH<float> kSlamDigPct{ 30.f, 45.f };   // Excavation, plus Weakened

        // OS3 Splinter: a 2 s bar; each adds a Splintered stack. Destruction: the farthest player's spot, a 6 yd
        // circle for 2.5 s, then an Obsidian Shard stands up there. Preservation: a Reforging Shard beside him
        // channels Reforge into him (1% / 1.5% of his health a second, up to 15 s). Excavation: a random player (tank
        // included), a 6 yd circle for 2.5 s, then a 5 yd Pit.
        std::uint32_t constexpr kSplinterCastMs = 2000;
        static_assert(kSplinterCastMs >= kWarningFloorMs, "Splinter meets the warning floor");
        std::uint32_t constexpr kSplinterMarkMs = 2500;
        static_assert(kSplinterMarkMs >= kWarningFloorMs, "the Splinter's marker meets the warning floor");
        float constexpr kSplinterYd = 6.f;
        inline constexpr NH<float> kSplinterOutPct{ 40.f, 55.f };   // Destruction
        inline constexpr NH<float> kSplinterDigPct{ 30.f, 45.f };   // Excavation, plus Weakened
        float constexpr kPitYd = 5.f;
        float constexpr kReforgingShardBesideYd = 3.f;
        std::uint32_t constexpr kReforgeMs = 15000;
        std::uint32_t constexpr kReforgeTickMs = 1000;
        inline constexpr NH<float> kReforgePctPerSec{ 1.f, 1.5f };
        std::uint32_t constexpr kReforgeStartRetries = 5;   // a refused channel tries again each 1 s, then it is lost
        std::uint32_t constexpr kShardCorpseMs = 5000;

        // OS4 Glass Lance: a 2.5 s bar at a random player (tank included). Destruction: a 5 yd line from him through
        // the target to the cavern wall (section 7 #26 (c): 5 to 58 yd; a target with less than 10 yd of floor
        // behind it is swapped). Excavation: a 4 yd line from him to the target, then a Trench along it. Preservation:
        // Reconstitute, a 3 s self-heal (Arcane, kickable): missed, 8% / 12% of his health and Splintered cleared.
        std::uint32_t constexpr kLanceCastMs = 2500;
        static_assert(kLanceCastMs >= kWarningFloorMs, "Glass Lance meets the warning floor");
        float constexpr kLanceOutWidthYd = 5.f;
        float constexpr kLanceDigWidthYd = 4.f;
        inline constexpr NH<float> kLanceOutPct{ 40.f, 60.f };
        inline constexpr NH<float> kLanceDigPct{ 30.f, 45.f };      // plus Weakened
        float constexpr kLanceMaxYd = 60.f;                 // past the 58 yd the cavern allows (NAVMESH)
        float constexpr kLanceMinBehindYd = 10.f;
        float constexpr kLanceWallMarginYd = 0.5f;
        float constexpr kLanceMinYd = 5.f;                  // NAVMESH: the shortest run to the wall
        std::uint32_t constexpr kLanceBeamMs = 1500;
        std::uint32_t constexpr kReconstituteCastMs = 3000;
        static_assert(kReconstituteCastMs >= kWarningFloorMs, "Reconstitute meets the warning floor");
        inline constexpr NH<float> kReconstitutePct{ 8.f, 12.f };

        // The last slot's longest bar ends before the next switch (the directive's rule covers its own casts).
        static_assert(kSlotMs.normal[2] + kReconstituteCastMs < kDirectiveMs.normal
            && kSlotMs.heroic[2] + kReconstituteCastMs < kDirectiveMs.heroic, "the last bar ends inside its directive");

        // Excavation's marks: N 5% / H 8% of the reference row a second, no Weakened; they last until the switch to
        // Destruction (the safety duration only bounds a lost cancel).
        inline constexpr NH<float> kMarkPctPerSec{ 5.f, 8.f };
        std::uint32_t constexpr kMarkTickMs = 1000;
        std::uint32_t constexpr kMarkWarnMs = 1500;     // the outline before a mark ticks
        static_assert(kMarkWarnMs >= kWarningFloorMs, "a mark's outline meets the warning floor");
        std::uint32_t constexpr kMarkSafetyMs = 60000;
        float constexpr kRubbleYd = 6.f;

        // OS6 heroic: each living shard relays a line Glass Lance (Destruction or Excavation) to the player nearest
        // it. No design cap (ruling 36: the shards the group leaves up); technical ceilings (rule 44, logged once).
        std::uint32_t constexpr kMirrorCeiling = 8;
        std::uint32_t constexpr kShardCeiling = 12;     // his live shards; a Splinter past it adds none
    }

    // Rule 44: a new shard is refused only by the technical ceiling.
    constexpr bool ShardCanSpawn(std::uint32_t live)
    {
        return live < Tune::kShardCeiling;
    }

    // OS3b and OS4b: a percent of a health, in health points.
    inline std::uint32_t PctOf(std::uint32_t health, float pct)
    {
        return static_cast<std::uint32_t>(std::max(0L, std::lround(static_cast<double>(health) * pct / 100.0)));
    }
}

#endif

/*
 * mod-dungeon-bosses, Blackfathom Deeps D3: Lady Sarevess (4831), pure half (no engine headers;
 * tests/blackfathom_deeps_lady_sarevess_test.cpp). Build spec docs/dungeons/blackfathom-deeps-rework.md (Lady
 * Sarevess's section, S:472-606), handoff section 3.5 D3 digest, 3.6, 3.8, 3.9 row 4 and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsSarevess (221120-221179), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/lady_sarevess.py (lib/test_blackfathom_deeps_lady_sarevess.py pins both)
 *   Tags      the WP's drill and registry tags, inside kDrillTagsSarevess (940-959): the same numbers G1 registers
 *             for the same mechanics (MechanicDrill.h kBfdTagSa*; rule 29)
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the 20 s cycle, the volley size, the tornado count, the fork's edges and the rule 20 sums
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LADY_SAREVESS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_LADY_SAREVESS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace LadySarevess
{
    using BlackfathomDeepsRework::NH;
    using BlackfathomDeepsRework::Vec2;

    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsSarevess;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 940, 959 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_SAREVESS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_SAREVESS;
    inline constexpr char kKey[] = "sarevess";     // the log key and `.dbtest bfd sarevess`

    // The WP's two helper units (kCreaturesSarevess 301930-301933; 301932-301933 spare). Triggers nobody targets
    // (KIT_HELPER): no heroic template (handoff section 3.2).
    inline constexpr std::uint32_t NPC_SA_ROD = 301930;         // a Lightning Rod: the naga trident (CDI 90730) x2
    inline constexpr std::uint32_t NPC_SA_TORNADO = 301931;     // a heroic Tornado: an invisible stalker + SV 94000
    static_assert(NPC_SA_ROD >= BlackfathomDeepsRework::kCreaturesSarevess.first, "inside the creature slice");
    static_assert(NPC_SA_TORNADO <= BlackfathomDeepsRework::kCreaturesSarevess.last, "inside the creature slice");

    enum LadySarevessSpells : std::uint32_t
    {
        SPELL_SA_MARK = kSpellSlice.first + 0,          // Cold Arrow: the 3 s mark on a target (a timer debuff)
        SPELL_SA_ARROW = kSpellSlice.first + 1,         // Cold Arrow: the marked player's own hit (script, Frost)
        SPELL_SA_BURST = kSpellSlice.first + 2,         // Cold Arrow: the 8 yd burst (resolve copy, Frost)
        SPELL_SA_CHILLED = kSpellSlice.first + 3,       // Chilled: 50% slow, Magic, 6 s (normal)
        SPELL_SA_CHILLED_H = kSpellSlice.first + 4,     // Chilled: heroic, until dispelled
        SPELL_SA_FORK_CAST = kSpellSlice.first + 5,     // Forked Lightning: the 3 s bar (not kickable)
        SPELL_SA_FORK_LINE = kSpellSlice.first + 6,     // Forked Lightning: a line's hit (resolve copy, Nature)
        SPELL_SA_THUNDER = kSpellSlice.first + 7,       // Forked Lightning: the thunder to everyone (script, Nature)
        SPELL_SA_STRUCK = kSpellSlice.first + 8,        // one line hit a strike: the 1 s lockout rider
        SPELL_SA_ROD_SHATTER = kSpellSlice.first + 9,   // a rod shatters at the strike (look on the rod)
        SPELL_SA_TORNADO_LOOK = kSpellSlice.first + 10, // the tornado's lasting look (SV 94000 on the stalker)
        SPELL_SA_TORNADO_HIT = kSpellSlice.first + 11,  // a tornado's touch (resolve copy, Nature)
        SPELL_SA_TORNADO_TOSS = kSpellSlice.first + 12, // the touch's knock up and its lockout
    };
    inline constexpr std::uint32_t kSpellsUsed = 13;
    static_assert(SPELL_SA_TORNADO_TOSS <= kSpellSlice.last, "inside the spell slice");
    static_assert(kSpellSlice.first + kSpellsUsed - 1 == SPELL_SA_TORNADO_TOSS, "kSpellsUsed counts every spell");

    // G1's numbers (MechanicDrill.h kBfdTagSa*, row 4). 941 is the drill's rod circle (pct 0, reported): the live
    // fight registers no rod shape (the rod is a unit), so only the drill posts 941.
    enum LadySarevessTags : std::uint32_t
    {
        TAG_SA_ARROWS = kTagBlock.first + 0,            // 940 Cold Arrows: the 8 yd Spread on the marked (live)
        TAG_SA_ROD = kTagBlock.first + 1,               // 941 a rod (drill only)
        TAG_SA_FORK = kTagBlock.first + 2,              // 942 normal fork lines (live)
        TAG_SA_FORK_H = kTagBlock.first + 3,            // 943 heroic fork lines with no tornado end (live)
        TAG_SA_LINK = kTagBlock.first + 4,              // 944 heroic lines with a tornado end, live length (live)
        TAG_SA_TORNADO = kTagBlock.first + 5,           // 945 a roaming tornado's touch (live)
        TAG_SA_FORK_BAR = kTagBlock.first + 6,          // 946 the BarLatch id of the Forked Lightning bar (no shape)
    };
    static_assert(TAG_SA_FORK_BAR <= kTagBlock.last, "inside the tag block");

    // Creature text groups (creature_text 4831): 0 and 1 stock (kept), 2 this WP's rev.
    enum LadySarevessTexts : std::uint8_t
    {
        YELL_SA_AGGRO = 0,      // "You should not be here! Slay them!" (stock, sound 5799)
        YELL_SA_DEATH = 1,      // "Paltry kill." (stock, sound 5801; the stock SmartAI said it on death)
        EMOTE_SA_FORK = 2,      // "%s calls the storm down through her arrows!" (boss emote, this WP)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // The 20 s cycle (S:510): arrows at 6 s, the cast at 10 s, the strike at 13 s. The mark is the arrow's 3 s
        // warning, so it goes up at 3 s and the arrows land at 6 s: "arrows land 4 sec before the cast" (S:567).
        inline constexpr std::uint32_t kCycleMs = 20000;
        inline constexpr std::uint32_t kMarkAtMs = 3000;
        inline constexpr std::uint32_t kMarkMs = 3000;
        inline constexpr std::uint32_t kCastAtMs = 10000;
        inline constexpr std::uint32_t kCastMs = 3000;
        inline constexpr std::uint32_t kCastRetryMs = 1000;         // a bar that could not start (rule 15)
        inline constexpr std::uint32_t kCastLatestMs = 16000;       // no cast starts later than this in its cycle

        // Cold Arrows
        inline constexpr NH<std::uint32_t> kMarks{ 3, 5 };
        inline constexpr float kArrowRadiusYd = 8.f;
        inline constexpr NH<float> kOwnPct{ 10.f, 15.f };
        inline constexpr NH<float> kBurstPct{ 20.f, 40.f };
        inline constexpr std::uint32_t kChilledMs = 6000;           // normal; heroic until dispelled
        inline constexpr std::uint32_t kChilledSlowPct = 50;
        inline constexpr std::uint32_t kRodLifeMs = 20000;          // a rod's safety lifetime (the strike shatters it)
        inline constexpr std::uint32_t kShatterDespawnMs = 600;     // the shatter look plays before the rod goes

        // Forked Lightning
        inline constexpr float kLineWidthYd = 3.f;
        inline constexpr float kLineMinYd = 1.f;                    // a shorter line (a rod at her feet) is skipped
        inline constexpr NH<float> kLinePct{ 45.f, 80.f };
        inline constexpr NH<float> kThunderPct{ 8.f, 10.f };
        inline constexpr std::uint32_t kStruckMs = 1000;            // one line hit a strike (designer question 2)

        // Heroic Tornado
        inline constexpr std::uint32_t kTornadoesAtPull = 2;
        inline constexpr std::uint32_t kTornadoCeiling = 8;         // rule 48: a technical ceiling, logged once
        inline constexpr float kTornadoRadiusYd = 4.f;
        inline constexpr float kTornadoRoamYd = 30.f;               // from her
        inline constexpr float kTornadoMinApartYd = 6.f;            // a new aim keeps this far from the others
        inline constexpr float kTornadoSpeedYdS = 4.f;
        inline constexpr float kTornadoRunRate = kTornadoSpeedYdS / 7.f;    // x a player's run (the bots' drift)
        inline constexpr float kTornadoPct = 40.f;
        inline constexpr std::uint32_t kTornadoWarnMs = 1500;       // its circle goes live this long after it appears
        inline constexpr std::uint32_t kTornadoTickMs = 500;
        inline constexpr std::uint32_t kTornadoLifeMs = 3600000;    // the registry circle's span (canceled at the end)
        inline constexpr std::uint32_t kTossLockMs = 2000;          // the knock up's lockout (no second touch at once)
        inline constexpr std::uint32_t kTossSpeedZ = 15;            // KNOCK_BACK bp / 10: 15 yd/s up, about 1.5 s aloft
        inline constexpr std::uint32_t kRoamCheckMs = 500;

        // Rule 20 (handoff section 3.6, N31): the heroic kill at the pinned basis (about 1,776 effective).
        inline constexpr std::uint32_t kHeroicEffectiveDps = 1776;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The volley: 3 marked (heroic 5), the tank included, never more than the players there are.
    constexpr std::uint32_t MarkCount(bool heroic, std::uint32_t players)
    {
        return std::min(Tune::kMarks(heroic), players);
    }

    // Cycle k's times (k from 0 at the pull).
    constexpr std::uint64_t CycleStart(std::uint32_t k) { return std::uint64_t(k) * Tune::kCycleMs; }
    constexpr std::uint64_t MarkAt(std::uint32_t k) { return CycleStart(k) + Tune::kMarkAtMs; }
    constexpr std::uint64_t LandAt(std::uint32_t k) { return MarkAt(k) + Tune::kMarkMs; }
    constexpr std::uint64_t CastAt(std::uint32_t k) { return CycleStart(k) + Tune::kCastAtMs; }
    constexpr std::uint64_t StrikeAt(std::uint32_t k) { return CastAt(k) + Tune::kCastMs; }
    constexpr std::uint64_t CastDeadline(std::uint32_t k) { return CycleStart(k) + Tune::kCastLatestMs; }

    // Heroic escalation (ruling 25): two at the pull and one more every second cycle, no cap in the design. The
    // technical ceiling stops the count (rule 48); `capped` says it did.
    constexpr std::uint32_t TornadoesWanted(std::uint32_t cycle) { return Tune::kTornadoesAtPull + cycle / 2; }

    constexpr std::uint32_t TornadoesFor(std::uint32_t cycle, bool* capped = nullptr)
    {
        std::uint32_t const want = TornadoesWanted(cycle);
        if (capped)
            *capped = want > Tune::kTornadoCeiling;
        return std::min(want, Tune::kTornadoCeiling);
    }

    // The fork's nodes: the rods [0, rods), then the tornadoes [rods, rods + tornadoes). An edge's end kHer is her
    // feet (the trunk's start).
    inline constexpr int kHer = -1;

    struct Edge
    {
        int a = kHer;
        int b = 0;
    };

    // The trunk's end: the nearest rod to her; with no rod, the nearest tornado (heroic). nullopt: no node.
    inline std::optional<std::size_t> TrunkNode(Vec2 her, std::vector<Vec2> const& rods,
        std::vector<Vec2> const& tornadoes)
    {
        auto nearest = [her](std::vector<Vec2> const& nodes) -> std::optional<std::size_t>
        {
            std::optional<std::size_t> best;
            float bestD = 0.f;
            for (std::size_t i = 0; i < nodes.size(); ++i)
            {
                float const d = DungeonKit::Distance(her, nodes[i]);
                if (!best || d < bestD)
                {
                    best = i;
                    bestD = d;
                }
            }
            return best;
        };
        if (auto r = nearest(rods))
            return r;
        if (auto t = nearest(tornadoes))
            return rods.size() + *t;
        return std::nullopt;
    }

    // Normal: her to the trunk rod, then that rod to each other rod (tornadoes are heroic only: ignored).
    // Heroic: her to the trunk node, then every node (rods and tornadoes) to every other.
    inline std::vector<Edge> ForkEdges(std::size_t rods, std::size_t tornadoes, std::optional<std::size_t> trunk,
        bool heroic)
    {
        std::vector<Edge> out;
        std::size_t const nodes = heroic ? rods + tornadoes : rods;
        if (!trunk || *trunk >= nodes)
            return out;
        out.push_back({ kHer, int(*trunk) });
        if (!heroic)
        {
            for (std::size_t i = 0; i < rods; ++i)
                if (i != *trunk)
                    out.push_back({ int(*trunk), int(i) });
            return out;
        }
        for (std::size_t i = 0; i < nodes; ++i)
            for (std::size_t j = i + 1; j < nodes; ++j)
                out.push_back({ int(i), int(j) });
        return out;
    }

    // The line count of one cast with every node standing: normal 1 trunk + (rods - 1) branches; heroic n nodes,
    // 1 trunk + n(n - 1) / 2 links.
    constexpr std::uint32_t LineCount(std::uint32_t rods, std::uint32_t tornadoes, bool heroic)
    {
        if (!heroic)
            return rods;
        std::uint32_t const n = rods + tornadoes;
        return n ? 1 + n * (n - 1) / 2 : 0;
    }

    // An edge with an end on a tornado is a live-length link (tag 944); else the cast's own tag.
    constexpr bool IsLink(Edge e, std::size_t rods)
    {
        return (e.a >= 0 && std::size_t(e.a) >= rods) || (e.b >= 0 && std::size_t(e.b) >= rods);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The island's floor without its pool (R-1-A m-1, R-1 ruling 3 A)
    // ----------------------------------------------------------------------------------------------------------------

    // The pool (NAVMESH 5.3: comp 41's 17 water polys, 1,408 sq yd, x -361.2..-314.8 by y 288.8..331.8) as the octagon
    // that holds every vertex of its water polys: for the direction at k x 45 degrees (0 north, +x; 90 west, +y),
    // the largest n . p over those vertices [navmesh], widened by kPoolMarginYd. The floor the bots' Spread, line and
    // tornado spots take, and the tornadoes' roam, is S0's room less this octagon.
    inline constexpr std::array<float, 8> kPoolOctagonD{ { -314.67f, 3.02f, 332.27f, 478.76f, 361.33f, 42.43f,
        -288.53f, -438.59f } };
    inline constexpr float kPoolMarginYd = 0.5f;

    inline Vec2 PoolOctagonNormal(std::size_t k)
    {
        float const a = float(k) * 0.78539816339744830962f;
        return { std::cos(a), std::sin(a) };
    }

    // Inside the pool's octagon (its margin included).
    inline bool InPool(Vec2 p)
    {
        for (std::size_t k = 0; k < kPoolOctagonD.size(); ++k)
        {
            Vec2 const n = PoolOctagonNormal(k);
            if (n.x * p.x + n.y * p.y >= kPoolOctagonD[k] + kPoolMarginYd)
                return false;
        }
        return true;
    }

    // The convex polygon `poly` cut to its part with n . p >= d (Sutherland-Hodgman with one plane).
    inline std::vector<Vec2> ClipToOutside(std::vector<Vec2> const& poly, Vec2 n, float d)
    {
        std::vector<Vec2> out;
        for (std::size_t i = 0; i < poly.size(); ++i)
        {
            Vec2 const a = poly[i];
            Vec2 const b = poly[(i + 1) % poly.size()];
            float const da = n.x * a.x + n.y * a.y - d;
            float const db = n.x * b.x + n.y * b.y - d;
            if (da >= 0.f)
                out.push_back(a);
            if ((da >= 0.f) != (db >= 0.f))
            {
                float const t = da / (da - db);
                out.push_back({ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t });
            }
        }
        return out;
    }

    // S0's room (ArenaFor(kSlot): one box) less the pool's octagon: the union of the box's parts outside each of the
    // octagon's eight edges, each with the room's z band. A point is in it exactly when it is in the room and outside
    // the octagon (the octagon is the meet of its eight inner half-planes).
    inline BlackfathomDeepsRework::Arena SarevessFloorArena()
    {
        BlackfathomDeepsRework::Arena const room = BlackfathomDeepsRework::ArenaFor(kSlot);
        BlackfathomDeepsRework::Arena floor;
        for (BlackfathomDeepsRework::ArenaRegion const& region : room.regions)
            for (std::size_t k = 0; k < kPoolOctagonD.size(); ++k)
            {
                std::vector<Vec2> part = ClipToOutside(region.polygon, PoolOctagonNormal(k),
                    kPoolOctagonD[k] + kPoolMarginYd);
                if (part.size() >= 3)
                    floor.Add(BlackfathomDeepsRework::ArenaRegion::Polygon(std::move(part), region.zMin,
                        region.zMax));
            }
        return floor;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rod's height (R-1-A n-1)
    // ----------------------------------------------------------------------------------------------------------------

    // A tornado's toss throws a player about 5.8 yd up (15 yd/s): a rod planted under him takes the ground when it lies
    // up to this far below. A swimmer's rod stands on the water at his height, never on the pool's or the lake's bed.
    inline constexpr float kRodMaxDropYd = 8.f;

    constexpr float RodZ(float playerZ, float groundZ, bool groundValid, bool inWater)
    {
        if (inWater || !groundValid || groundZ > playerZ + 2.f || playerZ - groundZ > kRodMaxDropYd)
            return playerZ;
        return groundZ;
    }

    // Rule 20: the heroic kill in seconds at the pinned basis (rounded to the nearest second).
    constexpr std::uint32_t HeroicKillS()
    {
        return (BlackfathomDeepsRework::Health::kSarevess.heroic + Tune::kHeroicEffectiveDps / 2)
            / Tune::kHeroicEffectiveDps;
    }

    // The strikes that land by `killS` seconds (cycle k strikes at 13 + 20k s).
    constexpr std::uint32_t StrikesBefore(std::uint32_t killS)
    {
        std::uint32_t n = 0;
        while (StrikeAt(n) <= std::uint64_t(killS) * 1000)
            ++n;
        return n;
    }
}

#endif

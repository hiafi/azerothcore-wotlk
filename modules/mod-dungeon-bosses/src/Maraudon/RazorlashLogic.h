/*
 * mod-dungeon-bosses, Maraudon D2: Razorlash (12258), pure half (no engine headers;
 * tests/mara_razorlash_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D2 fills it. Build spec
 * docs/dungeons/maraudon-rework.md (Razorlash), handoff section 3.5 D2 digest, 3.6, 3.8, 3.9, 3.11 and
 * section 10.
 *
 *   Spells    the WP's ids, inside kSpellsRazorlash (222370-222439), declared in apps/dbc-tools
 *             source/npcs/maraudon/razorlash.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsRazorlash (1220-1239): the same
 *             numbers G1 registers for the same mechanics (G1-TAGS-READY.txt, BM MechanicDrill.h kMaraTag*)
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the same-line widen test, the hedge touch (a swept segment test) and its once-a-second stack, the
 *             Lash and Reap spacing (never within 3 s), the beat (rule 11), the hedge body slots, Bristle's sum and
 *             the heroic cutters
 *
 *   Creatures kCreaturesRazorlash 302038-302045: the Hedgeroot, the hedge body, the Lash stalker (302041-302045
 *             spare)
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is ArenaFor(kSlot); every random pick goes through the floor
 * filter (MaraudonShared.h, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_RAZORLASH_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_RAZORLASH_LOGIC_H

#include "DungeonKitMath.h"
#include "DungeonKitWallLogic.h"
#include "MaraudonRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace Razorlash
{
    using MaraudonRework::NH;
    using MaraudonRework::Vec2;

    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsRazorlash;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsRazorlash;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesRazorlash;
    inline constexpr std::uint32_t kSlot = MaraudonRework::SLOT_RAZORLASH;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_RAZORLASH;
    inline constexpr char kKey[] = "razorlash";             // the log key and `.dbtest mara razorlash`

    enum RazorlashSpells : std::uint32_t
    {
        SPELL_LASH          = kSpellSlice.first + 0,    // the Lash resolve copy (Nature): 40% / 70% + Weakened
        SPELL_LASH_BEAM     = kSpellSlice.first + 1,    // the vine look: a channel stalker to stalker (SV 94006)
        SPELL_LACERATED     = kSpellSlice.first + 2,    // the hedge's stacking bleed (Nature): 20% / 40% over 6 s
        SPELL_BRISTLE       = kSpellSlice.first + 3,    // the pulse hit (Nature, script base point)
        SPELL_BRISTLE_LOOK  = kSpellSlice.first + 4,    // each Hedgeroot's flung thorns (SV 6159)
        SPELL_REAP_BAR      = kSpellSlice.first + 5,    // the 3 s bar (not kickable)
        SPELL_REAP          = kSpellSlice.first + 6,    // the Reap resolve copy (Nature): 50% / 90%
        SPELL_REAP_LOOK     = kSpellSlice.first + 7,    // the sweep on him as it lands (SV 94172, V mints it)
        SPELL_ROOT_LOOK     = kSpellSlice.first + 8,    // a Hedgeroot's lasting roots (SV 13603)
        SPELL_CLEAVE        = kSpellSlice.first + 9,    // a copy of Cleave 40504 (rule 84): 110% weapon, 3 targets
    };
    inline constexpr std::uint32_t kSpellsUsed = 10;
    static_assert(SPELL_CLEAVE <= kSpellSlice.last, "Razorlash's spells overflow kSpellsRazorlash");
    static_assert(SPELL_CLEAVE == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");

    enum RazorlashCreatures : std::uint32_t
    {
        NPC_HEDGEROOT       = kCreatureSlice.first + 0,     // 302038 the root at a hedge's middle (3,000 / 9,000)
        NPC_HEDGE_BODY      = kCreatureSlice.first + 1,     // 302039 a hedge body (CDI 28634), one per slot
        NPC_LASH_STALKER    = kCreatureSlice.first + 2,     // 302040 the Lash beam's ends (the invisible stalker)
    };
    static_assert(NPC_LASH_STALKER <= kCreatureSlice.last, "Razorlash's creatures overflow kCreaturesRazorlash");

    // The registry and drill tags: G1's numbers (G1-TAGS-READY.txt, D2 row 2, cycle 1).
    enum RazorlashTags : std::uint32_t
    {
        TAG_LASH            = kTagBlock.first + 0,      // 1220 Lash (gated)
        TAG_HEDGE           = kTagBlock.first + 1,      // 1221 a Razor Hedge, its widen and heroic growth (gated(2))
        TAG_REAP            = kTagBlock.first + 2,      // 1222 Reap (gated)
        TAG_ROOT_STANDING   = kTagBlock.first + 3,      // 1223 H a Hedgeroot standing over 4 hedges (drill only)
        TAG_BRISTLE         = kTagBlock.first + 4,      // 1224 Bristle (live-only: a pulse, no registry shape)
    };
    static_assert(TAG_BRISTLE <= kTagBlock.last, "Razorlash's tags overflow kDrillTagsRazorlash");

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr MaraudonRework::NH<std::uint32_t> kHealth = MaraudonRework::Health::kRazorlash;

        // Lash: every 10 s (first at 6 s), a random player (the tank included), a 3 by 45 yd line from him through
        // them, 2 s warning.
        inline constexpr std::uint32_t kLashFirstMs = 6000;
        inline constexpr std::uint32_t kLashEveryMs = 10000;
        inline constexpr std::uint32_t kLashWarnMs = 2000;
        inline constexpr float kLashWidthYd = 3.f;
        inline constexpr float kLashLengthYd = 45.f;
        inline constexpr NH<float> kLashPct{ 40.f, 70.f };     // Weakened on both
        static_assert(kLashWarnMs >= kWarnFloorMs, "the Lash warning is under the floor");

        // Razor Hedge: the Lash line from 6 yd out to the first wall, at most 39 yd (KT WallSegmentFrom); a shorter
        // stretch than kHedgeMinYd (a wall within 9 yd) makes none.
        inline constexpr float kHedgeStartYd = 6.f;
        inline constexpr float kHedgeLengthYd = 39.f;
        inline constexpr float kHedgeMinYd = 3.f;
        inline constexpr float kWallRayYd = 60.f;               // each way: past the Lash (45) and the hedge (45)
        inline constexpr float kWallInsetYd = 0.5f;
        inline constexpr float kHedgeWidthYd = kLashWidthYd;    // a new hedge is the Lash's width
        inline constexpr float kHedgeWidenYd = 2.f;             // a Lash on a living hedge
        // 9 yd at most on normal; heroic names no cap: 15 yd is the technical ceiling (logged, rule 48).
        inline constexpr NH<float> kHedgeMaxWidthYd{ 9.f, 15.f };
        inline constexpr std::uint32_t kHedgeLifeMs = 45000;    // normal; heroic never wilts
        inline constexpr std::uint32_t kHedgeForeverMs = 3600000;   // the heroic line's registry duration
        inline constexpr float kHedgeZToleranceYd = 4.f;        // the hall floor spans -62.8..-59.2
        // Heroic growth: every 10 s each hedge lengthens 5 yd at both ends until a wall or another hedge.
        inline constexpr std::uint32_t kGrowEveryMs = 10000;
        inline constexpr float kGrowYd = 5.f;
        inline constexpr float kGrowGapYd = 0.5f;               // an end stops this short of the other hedge's line
        // Heroic has no hedge cap (rule 48): 40 standing is the technical ceiling (logged), far past the enrage
        // (12 Lashes in the 2 min budget).
        inline constexpr std::uint32_t kHedgeCeiling = 40;
        // The same-line widen (designer question 1): a Lash whose hedge stretch runs within 20 degrees of a living
        // hedge's line, its middle within that hedge's half width + 1.5 yd of it, widens that hedge.
        inline constexpr float kSameLineDeg = 20.f;
        inline constexpr float kSameLineSlackYd = 1.5f;

        // Lacerated: 20% (heroic 40%) of the reference row over 6 s a stack, 1 s ticks, stacking; a touch adds a
        // stack, standing inside adds one each second.
        inline constexpr NH<float> kLaceratedPct{ 20.f, 40.f };
        inline constexpr std::uint32_t kLaceratedMs = 6000;
        inline constexpr std::uint32_t kLaceratedTickMs = 1000;
        inline constexpr std::uint32_t kLaceratedTicks = kLaceratedMs / kLaceratedTickMs;
        // The tick in hundredths of a percent (spell_dungeon_refflat_periodic): 333 (normal), 667 (heroic).
        inline constexpr NH<std::uint32_t> kLaceratedHundredths{ 333, 667 };
        static_assert(kLaceratedHundredths.normal * kLaceratedTicks + 5 >= std::uint32_t(kLaceratedPct.normal * 100.f)
            && kLaceratedHundredths.normal * kLaceratedTicks <= std::uint32_t(kLaceratedPct.normal * 100.f) + 5,
            "the normal Lacerated tick is not 20% over 6 s");
        static_assert(kLaceratedHundredths.heroic * kLaceratedTicks + 5 >= std::uint32_t(kLaceratedPct.heroic * 100.f)
            && kLaceratedHundredths.heroic * kLaceratedTicks <= std::uint32_t(kLaceratedPct.heroic * 100.f) + 5,
            "the heroic Lacerated tick is not 40% over 6 s");
        inline constexpr std::uint32_t kLaceratedStacks = 255;  // no design cap: the client's counter (rule 48)
        inline constexpr std::uint32_t kLaceratedEveryMs = 1000;    // one stack a second inside
        inline constexpr std::uint32_t kTouchPollMs = 200;
        inline constexpr float kTouchMaxStepYd = 30.f;          // a longer move since the last poll is a teleport

        // Bristle: every 5 s, each living hedge 1.5% (heroic 2%) to everyone, one summed hit (designer question 6).
        inline constexpr std::uint32_t kBristleEveryMs = 5000;
        inline constexpr NH<float> kBristlePctPerHedge{ 1.5f, 2.f };

        // Reap: every 25 s (first at 15 s), a 3 s bar with an emote, a 120 degree 25 yd cone toward a random
        // player (the tank included), no Weakened.
        inline constexpr std::uint32_t kReapFirstMs = 15000;
        inline constexpr std::uint32_t kReapEveryMs = 25000;
        inline constexpr std::uint32_t kReapCastMs = 3000;
        inline constexpr float kReapConeDeg = 120.f;
        inline constexpr float kReapLengthYd = 25.f;
        inline constexpr NH<float> kReapPct{ 50.f, 90.f };
        static_assert(kReapCastMs >= kWarnFloorMs, "the Reap warning is under the floor");
        // Reap never starts within 3 s of a Lash: no Lash lands from 3 s before a Reap's start to 3 s after its
        // landing (both ways: the chain to 100% is Lash 40 + a touch 20 + Reap 50).
        inline constexpr std::uint32_t kSpacingMs = 3000;

        // Cleave (the stock 40504, kept): 110% weapon, up to 3 targets, every 7 to 11 s on his victim.
        inline constexpr std::uint32_t kCleaveMinMs = 7000;
        inline constexpr std::uint32_t kCleaveMaxMs = 11000;
        inline constexpr float kCleaveWeaponPct = 110.f;
        inline constexpr float kCleaveRangeYd = 5.f;

        // Hedgeroot (section 3.6 build spec): 3,000 / 9,000, rooted, no attacks.
        inline constexpr NH<std::uint32_t> kRootHealth{ 3000, 9000 };

        // The hedge bodies: one CDI 28634 (a 6 yd wall) per 6 yd slot of the line; 160 standing is the visual
        // ceiling (rule 121, logged).
        inline constexpr float kBodySpacingYd = 6.f;
        inline constexpr std::uint32_t kBodyCeiling = 160;

        // Heroic cutting (KillOrderBook): the nearest Hedgeroot to the group while more than 4 hedges live.
        inline constexpr std::uint32_t kCutGateAbove = 4;
        inline constexpr std::int8_t kCutPriority = 5;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The angle between two lines' directions, 0..pi/2 (a line has no head: 10 and 190 degrees are one line).
    inline float LineAngle(float bearingA, float bearingB)
    {
        float d = std::fmod(std::fabs(bearingA - bearingB), DungeonKit::kPi);
        if (d > DungeonKit::kPi / 2.f)
            d = DungeonKit::kPi - d;
        return d;
    }

    struct HedgeLine
    {
        Vec2 a;
        Vec2 b;
        float width = Tune::kHedgeWidthYd;
    };

    // The living hedge a new stretch a-b lands on (designer question 1: the same line), the nearest of them, or
    // nullopt: their lines within kSameLineDeg, the stretch's middle within the hedge's half width + kSameLineSlackYd
    // of the hedge's segment.
    inline std::optional<std::size_t> SameLineHedge(std::vector<HedgeLine> const& live, Vec2 a, Vec2 b)
    {
        Vec2 const mid{ (a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f };
        float const bearing = DungeonKit::BearingTo(a, b);
        std::optional<std::size_t> best;
        float bestDist = 0.f;
        for (std::size_t i = 0; i < live.size(); ++i)
        {
            HedgeLine const& h = live[i];
            if (DungeonKit::Distance(h.a, h.b) < 0.01f)
                continue;
            if (LineAngle(bearing, DungeonKit::BearingTo(h.a, h.b)) > Tune::kSameLineDeg * DungeonKit::kPi / 180.f)
                continue;
            float const dist = DungeonKit::SegmentDistance(h.a, h.b, mid);
            if (dist > h.width / 2.f + Tune::kSameLineSlackYd)
                continue;
            if (!best || dist < bestDist)
            {
                best = i;
                bestDist = dist;
            }
        }
        return best;
    }

    // A widened hedge's width: +2 yd, never past the cap (9 yd normal; heroic the 15 yd technical ceiling).
    inline float WidenedWidth(float width, bool heroic)
    {
        return std::min(width + Tune::kHedgeWidenYd, Tune::kHedgeMaxWidthYd(heroic));
    }

    // A player's sweep start: the last poll's spot, or the spot itself when there is none or the move is longer than
    // a charge (a teleport or a resurrection: a point check only).
    inline Vec2 SweepFrom(std::optional<Vec2> last, Vec2 cur)
    {
        if (!last || DungeonKit::Distance(*last, cur) > Tune::kTouchMaxStepYd)
            return cur;
        return *last;
    }

    // Did the move prev -> cur touch the hedge a-b of `width` (2D)?
    inline bool TouchesHedge(Vec2 a, Vec2 b, float width, Vec2 prev, Vec2 cur)
    {
        return DungeonKit::SegmentToSegment(a, b, prev, cur) <= width / 2.f;
    }

    // A touch adds a stack once a second at most (a player standing inside: one a second).
    inline bool LaceratedDue(std::optional<std::uint64_t> lastStackAt, std::uint64_t now)
    {
        return !lastStackAt || now >= *lastStackAt + Tune::kLaceratedEveryMs;
    }

    // Does a Lash landing at `lashLand` clash with a Reap landing at `reapLand`? Reap starts kReapCastMs before it
    // lands; no Lash lands from kSpacingMs before that start to kSpacingMs after the Reap lands.
    inline bool Clashes(std::uint64_t lashLand, std::uint64_t reapLand)
    {
        std::uint64_t const from = reapLand > Tune::kReapCastMs + Tune::kSpacingMs
            ? reapLand - Tune::kReapCastMs - Tune::kSpacingMs : 0;
        return lashLand > from && lashLand < reapLand + Tune::kSpacingMs;
    }

    // The earliest start at or after `now` for a Lash (landing kLashWarnMs later) that clashes with none of
    // `reapLands` (the pending Reap's landing and the last one's).
    inline std::uint64_t SpacedLashStart(std::uint64_t now, std::vector<std::uint64_t> const& reapLands)
    {
        std::uint64_t start = now;
        for (bool moved = true; moved;)
        {
            moved = false;
            for (std::uint64_t r : reapLands)
                if (Clashes(start + Tune::kLashWarnMs, r))
                {
                    std::uint64_t const clear = r + Tune::kSpacingMs;
                    start = clear > Tune::kLashWarnMs ? clear - Tune::kLashWarnMs : 0;
                    moved = true;
                }
        }
        return start;
    }

    // The earliest start at or after `now` for a Reap (landing kReapCastMs later) that no Lash of `lashLands` (the
    // pending Lash's landing and the last one's) clashes with.
    inline std::uint64_t SpacedReapStart(std::uint64_t now, std::vector<std::uint64_t> const& lashLands)
    {
        std::uint64_t start = now;
        for (bool moved = true; moved;)
        {
            moved = false;
            for (std::uint64_t l : lashLands)
                if (Clashes(l, start + Tune::kReapCastMs))
                {
                    start = l + Tune::kSpacingMs;
                    moved = true;
                }
        }
        return start;
    }

    // Rule 11 (RB-17): the next beat after one due at `due` fired at `now`: on the period, never sooner than half a
    // period after a late firing.
    inline std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint32_t period)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    // The body slots of a hedge [lo, hi] (t yd along its line from the Lash origin): slot k's body stands at
    // (k + 0.5) x kBodySpacingYd; every slot whose spot lies inside, and the slot nearest the middle when none does
    // (a short hedge still shows).
    inline std::vector<std::int32_t> BodySlots(float lo, float hi)
    {
        std::vector<std::int32_t> out;
        if (hi < lo)
            return out;
        float const s = Tune::kBodySpacingYd;
        std::int32_t const first = std::int32_t(std::ceil(lo / s - 0.5f));
        std::int32_t const last = std::int32_t(std::floor(hi / s - 0.5f));
        for (std::int32_t k = first; k <= last; ++k)
            out.push_back(k);
        if (out.empty())
            out.push_back(std::int32_t(std::floor((lo + hi) * 0.5f / s)));
        return out;
    }

    inline float BodySpotT(std::int32_t slot)
    {
        return (float(slot) + 0.5f) * Tune::kBodySpacingYd;
    }

    // Bristle's one hit on each player: the per-hedge percent times the living hedges (no cap on either difficulty).
    inline float BristlePct(std::uint32_t hedges, bool heroic)
    {
        return Tune::kBristlePctPerHedge(heroic) * float(hedges);
    }

    // The heroic cutters (designer question 7): the ranged damage dealers when the group has one, else every damage
    // dealer (a melee-only group still cuts).
    enum class Cutters : std::uint8_t
    {
        Ranged,
        Dps,
    };

    inline Cutters CuttersFor(std::uint32_t rangedDps)
    {
        return rangedDps > 0 ? Cutters::Ranged : Cutters::Dps;
    }

    // A hedge body faces across its line: CDI 28634 is a 0.47 by 6.03 yd wall whose long side is the model's Y axis.
    inline float BodyFacing(float lineBearing)
    {
        float o = lineBearing + DungeonKit::kPi / 2.f;
        if (o >= DungeonKit::kTwoPi)
            o -= DungeonKit::kTwoPi;
        return o;
    }
}

#endif

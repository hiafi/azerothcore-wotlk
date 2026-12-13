/*
 * mod-dungeon-bosses, Razorfen Downs D2: Tuten'kash (7355), pure half (no engine headers;
 * tests/razorfen_downs_tutenkash_test.cpp). The stub WP-S0 pre-wired (handoff section 3.2); D2 fills it. Build spec
 * docs/dungeons/razorfen-downs-rework.md (Tuten'kash), handoff section 3.5 D2 digest, 3.6, 3.8, 3.9, 3.11 and section
 * 10.
 *
 *   Spells    the WP's ids, inside kSpellsTutenkash (221700-221759), declared in apps/dbc-tools
 *             source/npcs/razorfen_downs/tutenkash.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsTutenkash (1080-1099): the same numbers G1 registers
 *             for the same mechanics (MechanicDrill.h kRfdTagTk*)
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the strand touch (a swept segment test), the cap and fray, the Pounce chain, the fan, the feeding count,
 *             the Spin stagger, the tugger pick and the F32 meet pick (where most strands meet, on the kit's
 *             SegmentsMeet)
 *
 *   Creatures kCreaturesTutenkash 301976-301978 (the strand anchor, two stalkers; D2 uses the anchor only)
 *
 * Frame as RazorfenDownsRework.h: +x north, +y west; the room is TutenkashArena() (ArenaFor(kSlot)).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_TUTENKASH_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_DOWNS_TUTENKASH_LOGIC_H

#include "DungeonKitMath.h"
#include "DungeonKitWallLogic.h"
#include "DungeonKitWallRayLogic.h"
#include "RazorfenDownsRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

namespace Tutenkash
{
    using RazorfenDownsRework::NH;
    using RazorfenDownsRework::Vec2;

    // Every spell of this WP sits in this slice (RazorfenDownsRework.h; ids.yaml reservation `razorfen_downs`).
    inline constexpr RazorfenDownsRework::IdSlice kSpellSlice = RazorfenDownsRework::kSpellsTutenkash;
    inline constexpr RazorfenDownsRework::IdSlice kTagBlock = RazorfenDownsRework::kDrillTagsTutenkash;
    inline constexpr std::uint32_t kSlot = RazorfenDownsRework::SLOT_TUTENKASH;
    inline constexpr std::uint32_t kEntry = RazorfenDownsRework::NPC_TUTENKASH;
    inline constexpr char kKey[] = "tutenkash";             // the log key and `.dbtest rfd tutenkash`

    enum TutenkashSpells : std::uint32_t
    {
        SPELL_STRAND        = kSpellSlice.first + 0,    // the cord look: a channel (SV 94144), anchor A at anchor B
        SPELL_TUGGED        = kSpellSlice.first + 1,    // hidden lockout: one tug per touch, out of the random picks
        SPELL_TUG_SLOW      = kSpellSlice.first + 2,    // normal: the tug, 30% slower movement (SV 684)
        SPELL_TUG_ROOT      = kSpellSlice.first + 3,    // heroic: the tug, rooted (SV 684)
        SPELL_POUNCE        = kSpellSlice.first + 4,    // the Pounce resolve copy (Physical)
        SPELL_POUNCE_LOOK   = kSpellSlice.first + 5,    // the landing look (SV 94145)
        SPELL_CURSE         = kSpellSlice.first + 6,    // Curse of Tuten'kash, normal (3 stacks)
        SPELL_CURSE_H       = kSpellSlice.first + 7,    // heroic (no cap: the counter's 255)
        SPELL_SPRAY_MARK    = kSpellSlice.first + 8,    // the marked player's 2 s clock
        SPELL_WEB_SPRAY     = kSpellSlice.first + 9,    // the Web Spray resolve copy (Nature)
        SPELL_SPRAY_ROOT    = kSpellSlice.first + 10,   // the Spray's 2 s root rider (SV 684)
        SPELL_SPIN          = kSpellSlice.first + 11,   // a Reaver's 3 s kickable bar
        SPELL_VIRULENT      = kSpellSlice.first + 12,   // Virulent Poison: 1% of the reference row per 3 s, 30 s
    };
    inline constexpr std::uint32_t kSpellsUsed = 13;
    static_assert(SPELL_VIRULENT <= kSpellSlice.last, "Tuten'kash's spells overflow kSpellsTutenkash");
    static_assert(SPELL_VIRULENT == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts every spell");

    // The registry and drill tags: G1's numbers (MechanicDrill.h kRfdTagTk*, G1-TAGS-READY.txt).
    enum TutenkashTags : std::uint32_t
    {
        TAG_STRAND          = kTagBlock.first + 0,      // 1080 a strand (reported)
        TAG_STRAND_H        = kTagBlock.first + 1,      // 1081 a heroic strand through a member (reported)
        TAG_BAIT            = kTagBlock.first + 2,      // 1082 the tug bait's hidden carried circle (reported)
        TAG_BAIT_JUDGE      = kTagBlock.first + 3,      // 1083 the drill's DropJudgeTag(1082): no live shape
        TAG_POUNCE          = kTagBlock.first + 4,      // 1084 Pounce (gated)
        TAG_SPRAY           = kTagBlock.first + 5,      // 1085 Web Spray (gated)
        TAG_FAN             = kTagBlock.first + 6,      // 1086 the Spray's fan of strands (reported)
        TAG_SPIN            = kTagBlock.first + 7,      // 1087 Spin not kicked (the Reavers' BarLatch tag; group)
        TAG_BODY            = kTagBlock.first + 8,      // 1088 a Reaver or Fiend still standing (drill only)
        TAG_MEET            = kTagBlock.first + 9,      // 1089 the meet point marker (drill only)
        TAG_FLOOD           = kTagBlock.first + 10,     // 1090 drill only: the flood
        TAG_POUNCE_TUGGER   = kTagBlock.first + 11,     // 1091 live only: the heroic tugger's own Pounce share
    };
    static_assert(TAG_POUNCE_TUGGER <= kTagBlock.last, "Tuten'kash's tags overflow kDrillTagsTutenkash");

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = RazorfenDownsRework::kWarnFloorMs;    // rule 7
        inline constexpr RazorfenDownsRework::NH<std::uint32_t> kHealth = RazorfenDownsRework::Health::kTutenkash;
        // The adds (handoff section 3.6: built = spec on every difficulty). Script-set (Flex::SetHealth). Heroic Fiends
        // 3,000 (HANDOFF section 10, STAGE-D2 Q3 B; the gong pack's Fiends share the script, so theirs too).
        inline constexpr NH<std::uint32_t> kFiendHealth{ 1500, 3000 };
        inline constexpr NH<std::uint32_t> kReaverHealth{ 4000, 20000 };

        // Strand: wall to wall through a random player's spot, 2 yd, 2 s warning
        inline constexpr NH<std::uint32_t> kStrandFirstMs{ 10000, 12000 };
        inline constexpr NH<std::uint32_t> kStrandEveryMs{ 20000, 12000 };
        inline constexpr std::uint32_t kStrandWarnMs = 2000;
        inline constexpr float kStrandWidthYd = 2.f;
        inline constexpr NH<std::uint32_t> kStrandCap{ 5, 0 };         // 0: no cap (heroic)
        inline constexpr std::uint32_t kStrandCeiling = 64;             // the technical ceiling (logged once)
        inline constexpr float kStrandRayYd = 60.f;                     // each side's ray (the room's longest is 59.5)
        inline constexpr float kStrandMinYd = 8.f;
        inline constexpr float kStrandWantYd = 20.f;
        inline constexpr float kStrandZToleranceYd = 4.f;
        inline constexpr std::uint32_t kStrandLingerMs = 900000;        // fight-long (the cleanup cancels it)

        // The tug: a touch of a live strand
        inline constexpr std::uint32_t kTouchPollMs = 200;
        // A step longer than this between two polls is a teleport or a resurrection, not a run: a point check only (a
        // blink, 20 yd, and a charge, 25, still sweep: crossing a strand that way touches it).
        inline constexpr float kTouchMaxStepYd = 30.f;
        inline constexpr std::uint32_t kTuggedMs = 3000;                // the lockout (header only: the DBC's 3 s)
        inline constexpr std::uint32_t kTugMs = 2000;                   // the slow (normal) or root (heroic)
        inline constexpr std::uint32_t kTugSlowPct = 30;

        // Pounce: a 5 yd circle on the tug spot 2 s later; snaps the strands within 5 yd
        inline constexpr std::uint32_t kPounceWarnMs = 2000;
        inline constexpr std::uint32_t kPounceChainGapMs = 1000;        // a queued one lands this long after the last
        inline constexpr float kPounceRadiusYd = 5.f;
        inline constexpr NH<float> kPouncePct{ 30.f, 50.f };
        inline constexpr float kPounceTuggerPctH = 50.f;                // heroic: the rooted tugger, no Weakened
        inline constexpr float kSnapYd = 5.f;
        inline constexpr std::uint32_t kLeapLeadMs = 600;               // he leaves this long before the landing
        inline constexpr float kLeapSpeedXY = 30.f;
        inline constexpr float kLeapMinSpeedZ = 8.f;
        inline constexpr std::uint32_t kPounceResumeMs = 1000;          // back on his victim after the landing

        // Curse of Tuten'kash on the tugger: 10% slower attacks and casts a stack, 30 s, Curse
        inline constexpr std::uint32_t kCursePctPerStack = 10;
        inline constexpr std::uint32_t kCurseMs = 30000;
        inline constexpr NH<std::uint32_t> kCurseCap{ 3, 255 };

        // Web Spray: mark a random player, a locked 20 yd cone after 2 s, then the fan from his feet
        inline constexpr std::uint32_t kSprayFirstMs = 20000;
        inline constexpr std::uint32_t kSprayEveryMs = 20000;
        inline constexpr std::uint32_t kSprayWarnMs = 2000;
        inline constexpr float kSprayConeDeg = 60.f;
        inline constexpr float kSprayLengthYd = 20.f;
        inline constexpr NH<float> kSprayPct{ 30.f, 50.f };
        inline constexpr std::uint32_t kSprayRootMs = 2000;             // header only: the DBC's 2 s
        inline constexpr NH<std::uint32_t> kFanCount{ 3, 5 };
        inline constexpr NH<float> kFanSpreadDeg{ 40.f, 48.f };         // first to last strand
        inline constexpr float kFanLengthYd = 20.f;
        inline constexpr float kFanMinYd = 5.f;
        inline constexpr std::uint32_t kFanWarnMs = 3000;               // the root (2 s) ends before the fan is live

        // The web feeds: Fiends at strand ends, running along them at double speed
        inline constexpr std::uint32_t kFeedFirstMs = 20000;
        inline constexpr std::uint32_t kFeedEveryMs = 20000;
        // A round's ceiling: normal the technical one (its cap of 5 strands gives at most 3); heroic 3 (HANDOFF section
        // 10, STAGE-D2 Q3 D). Logged once when it bites.
        inline constexpr NH<std::uint32_t> kFiendsPerRoundMax{ 10, 3 };
        inline constexpr std::uint32_t kFiendsAliveMax = 20;            // the technical ceiling (logged once)
        inline constexpr float kFiendSpeedFactor = 2.f;
        inline constexpr float kFiendReachYd = 2.f;

        // The Reavers at 60%: Spin, a 3 s kickable bar every 10 s that strings one strand
        inline constexpr float kReaverHealthPct = 60.f;
        inline constexpr NH<std::uint32_t> kReavers{ 2, 3 };
        inline constexpr std::uint32_t kSpinEveryMs = 10000;
        inline constexpr std::uint32_t kSpinCastMs = 3000;              // header only: the DBC's 3 s bar
        inline constexpr std::uint32_t kSpinStaggerMs = 3000;           // heroic: each Reaver 3 s after the last

        // Virulent Poison on 15% of the boss's and the Fiends' melee hits: 1% per 3 s, 30 s, Poison
        inline constexpr std::uint32_t kPoisonChancePct = 15;
        inline constexpr std::uint32_t kPoisonHundredthsPerTick = 100;
        inline constexpr std::uint32_t kPoisonTickMs = 3000;
        inline constexpr std::uint32_t kPoisonMs = 30000;

        // The tug bait (bots only, F31-F33)
        inline constexpr NH<std::uint32_t> kBaitMinStrands{ 3, 2 };
        inline constexpr std::uint32_t kBaitPollMs = 500;
        inline constexpr std::uint32_t kBaitCarryMs = 6000;
        inline constexpr float kBaitRadiusYd = 3.f;
        inline constexpr std::uint32_t kBaitCooldownMs = 8000;
        inline constexpr std::uint32_t kMeetMinScore = 2;               // a meet point snaps at least two strands
        inline constexpr float kMeetReachYd = 5.f;                      // a strand counts within this of the point
        inline constexpr float kMeetClearYd = 10.f;                     // from every other player
        inline constexpr float kMeetPreferYd = 1.5f;                    // each strand's prefer circle
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    struct Segment
    {
        Vec2 a;
        Vec2 b;
    };

    // A touch: the player's move since the last poll (prev -> cur; a standing player has prev == cur) comes within
    // halfWidth of the strand.
    inline bool Touches(Segment const& strand, Vec2 prev, Vec2 cur, float halfWidth)
    {
        return DungeonKit::SegmentToSegment(strand.a, strand.b, prev, cur) <= halfWidth;
    }

    // Where a player's swept touch starts: its spot at the last poll, or `cur` itself (a point check) when there is
    // none (new to the fight, or not a living fight player at the last poll: dead, released) or the step is longer than
    // kTouchMaxStepYd (a teleport, a resurrection spot). R-1-A M4.
    inline Vec2 SweepFrom(std::optional<Vec2> last, Vec2 cur, float maxStepYd = Tune::kTouchMaxStepYd)
    {
        if (!last || DungeonKit::Distance(*last, cur) > maxStepYd)
            return cur;
        return *last;
    }

    // The strand's height at the point of it nearest `p` (the ends' heights, interpolated).
    inline float HeightAt(Segment const& strand, float aZ, float bZ, Vec2 p)
    {
        float along = 0.f;
        DungeonKit::SegmentDistance(strand.a, strand.b, p, &along);
        float const len = DungeonKit::Distance(strand.a, strand.b);
        float const t = len > 0.f ? std::clamp(along / len, 0.f, 1.f) : 0.f;
        return aZ + (bZ - aZ) * t;
    }

    // The point of the strand nearest `p` (a Fiend's run target).
    inline Vec2 NearestOn(Segment const& strand, Vec2 p)
    {
        float along = 0.f;
        DungeonKit::SegmentDistance(strand.a, strand.b, p, &along);
        float const len = DungeonKit::Distance(strand.a, strand.b);
        if (len <= 0.f)
            return strand.a;
        float const t = std::clamp(along / len, 0.f, 1.f);
        return Vec2{ strand.a.x + (strand.b.x - strand.a.x) * t, strand.a.y + (strand.b.y - strand.a.y) * t };
    }

    // How many of the oldest strands fray before a new one: none on heroic (cap 0) or under the cap.
    inline std::uint32_t FrayCount(std::uint32_t standing, std::uint32_t cap)
    {
        if (cap == 0 || standing < cap)
            return 0;
        return standing - cap + 1;
    }

    // A Pounce queued behind another lands at least gapMs after the last one: its warning from now.
    inline std::uint32_t PounceWarnMs(std::uint64_t nowMs, std::uint64_t lastLandMs, std::uint32_t warnMs,
        std::uint32_t gapMs)
    {
        std::uint64_t const chained = lastLandMs + gapMs;
        if (chained <= nowMs + warnMs)
            return warnMs;
        return std::uint32_t(chained - nowMs);
    }

    // The fan's bearings: `count` strands over `spreadDeg` centered on `facing` (radians out).
    inline std::vector<float> FanBearings(float facing, std::uint32_t count, float spreadDeg)
    {
        std::vector<float> out;
        if (count == 0)
            return out;
        if (count == 1)
            return { facing };
        float const spread = spreadDeg * DungeonKit::kPi / 180.f;
        for (std::uint32_t i = 0; i < count; ++i)
            out.push_back(facing - spread / 2.f + spread * float(i) / float(count - 1));
        return out;
    }

    // The Fiends of one feeding: 1 per 2 strands rounded up (normal), 1 per strand (heroic), within the round's
    // ceiling (heroic 3) and the room left under the alive ceiling.
    inline std::uint32_t FiendsFor(std::uint32_t strands, bool heroic, std::uint32_t alive)
    {
        std::uint32_t n = heroic ? strands : (strands + 1) / 2;
        n = std::min(n, Tune::kFiendsPerRoundMax(heroic));
        std::uint32_t const room = alive >= Tune::kFiendsAliveMax ? 0 : Tune::kFiendsAliveMax - alive;
        return std::min(n, room);
    }

    // A Reaver's first Spin after it lands: 10 s, heroic staggered 3 s a Reaver.
    inline std::uint32_t FirstSpinMs(std::uint32_t index, bool heroic)
    {
        return Tune::kSpinEveryMs + (heroic ? index * Tune::kSpinStaggerMs : 0);
    }

    // The tugger (F31): a bot, never the tank or the healer, not held (tugged, rooted); ranged before melee, then the
    // fewest Curse stacks, then the earlier candidate.
    struct TuggerCandidate
    {
        bool bot = false;
        bool tank = false;
        bool healer = false;
        bool melee = false;
        bool held = false;
        std::uint32_t curseStacks = 0;
    };

    inline std::optional<std::size_t> PickTugger(std::vector<TuggerCandidate> const& candidates)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < candidates.size(); ++i)
        {
            TuggerCandidate const& c = candidates[i];
            if (!c.bot || c.tank || c.healer || c.held)
                continue;
            if (!best)
            {
                best = i;
                continue;
            }
            TuggerCandidate const& b = candidates[*best];
            if (c.melee != b.melee)
            {
                if (!c.melee)
                    best = i;
                continue;
            }
            if (c.curseStacks < b.curseStacks)
                best = i;
        }
        return best;
    }

    // F32: where most strands meet. Candidates: every crossing of two strands (SegmentsMeet; two fan strands meet at
    // their shared apex) and every strand's middle. Score: the strands within `reachYd` of the point. A point keeps
    // `clearYd` from every other player; when none does, the best score with the most room (fallback).
    struct MeetPick
    {
        Vec2 at;
        std::uint32_t score = 0;
        float clearance = 0.f;              // to the nearest other player (float max with none)
        bool fallback = false;
        std::vector<std::size_t> strands;   // the strands within reach (indices into the input)
    };

    inline std::uint32_t MeetScore(std::vector<Segment> const& strands, Vec2 p, float reachYd,
        std::vector<std::size_t>* within = nullptr)
    {
        std::uint32_t n = 0;
        for (std::size_t i = 0; i < strands.size(); ++i)
            if (DungeonKit::SegmentDistance(strands[i].a, strands[i].b, p) <= reachYd)
            {
                ++n;
                if (within)
                    within->push_back(i);
            }
        return n;
    }

    inline std::optional<MeetPick> PickMeet(std::vector<Segment> const& strands, std::vector<Vec2> const& others,
        float reachYd = Tune::kMeetReachYd, float clearYd = Tune::kMeetClearYd)
    {
        if (strands.empty())
            return std::nullopt;
        std::vector<Vec2> points;
        for (std::size_t i = 0; i < strands.size(); ++i)
        {
            points.push_back(Vec2{ (strands[i].a.x + strands[i].b.x) / 2.f, (strands[i].a.y + strands[i].b.y) / 2.f });
            for (std::size_t j = i + 1; j < strands.size(); ++j)
                if (auto meet = DungeonKit::SegmentsMeet(strands[i].a, strands[i].b, strands[j].a, strands[j].b))
                    points.push_back(*meet);
        }

        std::optional<MeetPick> clear;
        std::optional<MeetPick> any;
        auto better = [](MeetPick const& c, std::optional<MeetPick> const& b)
        {
            return !b || c.score > b->score || (c.score == b->score && c.clearance > b->clearance + 0.01f);
        };
        for (Vec2 const& p : points)
        {
            MeetPick c;
            c.at = p;
            c.score = MeetScore(strands, p, reachYd);
            c.clearance = std::numeric_limits<float>::max();
            for (Vec2 const& o : others)
                c.clearance = std::min(c.clearance, DungeonKit::Distance(p, o));
            if (c.clearance >= clearYd && better(c, clear))
                clear = c;
            if (better(c, any))
                any = c;
        }
        std::optional<MeetPick> out = clear ? clear : any;
        if (!out)
            return std::nullopt;
        out->fallback = !clear;
        MeetScore(strands, out->at, reachYd, &out->strands);
        return out;
    }

    // The strands a Pounce landing at `at` snaps (within snapYd).
    inline std::vector<std::size_t> SnappedBy(std::vector<Segment> const& strands, Vec2 at, float snapYd)
    {
        std::vector<std::size_t> out;
        for (std::size_t i = 0; i < strands.size(); ++i)
            if (DungeonKit::SegmentDistance(strands[i].a, strands[i].b, at) <= snapYd)
                out.push_back(i);
        return out;
    }
}

#endif

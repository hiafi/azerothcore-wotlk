/*
 * mod-dungeon-bosses, Dire Maul D7: Magister Kalendris (11487) and his heroic Shade (301670), pure half (no engine
 * headers; tests/dire_maul_kalendris_test.cpp). Build spec docs/dungeons/dire-maul-2-west.md "Magister Kalendris"
 * (MK1-MK9, Build spec 566-620), hub rulings 44-46 and 130; handoff section 3.5 D7 digest, 3.6 (numbers), 3.8 (his
 * hall, NAVMESH West 3), 3.9 row 7 (G1-W's tags 528-535) and section 10 (every section 7 recommendation taken).
 *
 * What lives here: his spell ids (inside DireMaulRework::kSpellsKalendris; apps/dbc-tools
 * source/npcs/dire_maul/magister_kalendris.py declares the same ids), the Shade's entry, his text groups, the drill
 * tags, every percent and timer (`namespace Tune`, rule 24), his hall (the leash polygon and the bots' bounds, the two
 * statue holes beside him), the shape clock (MK1), the beat rule (rule 11, RB-17), the Pain rules (MK2 the pick, MK3
 * the spread, MK4 a dispel's verdict and the heroic doubling), Mind Blast's and Mend's scaling (MK5, MK6), the Shade's
 * spot (MK8, NAVMESH bearings 240-300) and the spec's sums (rule 18).
 *
 * Frame: WoW's map axes (+x north, +y west); a bearing is the angle from +x toward +y (NAVMESH: bearing 90 is the
 * wall 3 yd behind him, 270 the open hall).
 */

#ifndef MOD_DUNGEON_BOSSES_DIRE_MAUL_KALENDRIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_DIRE_MAUL_KALENDRIS_LOGIC_H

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
#include <optional>
#include <utility>
#include <vector>

namespace DireMaulKalendris
{
    using DireMaulRework::kSpellsKalendris;
    using DireMaulRework::Point3;
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (217720-217733; magister_kalendris.py). 217734-217779 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum KalendrisSpells : std::uint32_t
    {
        SPELL_SHADOWFORM        = kSpellsKalendris.first + 0,   // MK1 the shape: 40% less Physical taken (SV 3619)
        SPELL_MAGISTER          = kSpellsKalendris.first + 1,   // MK1 his own shape: 40% less magic taken
        SPELL_SHIFT_SHADOW      = kSpellsKalendris.first + 2,   // MK1 the 2 s bar into Shadowform (must land)
        SPELL_SHIFT_MAGISTER    = kSpellsKalendris.first + 3,   // MK1 the 2 s bar into the Magister (must land)
        SPELL_PAIN              = kSpellsKalendris.first + 4,   // MK2 Shadow Word: Pain (Magic; a stack per doubling)
        SPELL_PAIN_END          = kSpellsKalendris.first + 5,   // MK4 the cleanse that ends a Pain (SV 4343)
        SPELL_MIND_BLAST        = kSpellsKalendris.first + 6,   // MK5 the 2.5 s bar on a random player (must land)
        SPELL_MIND_BLAST_HIT    = kSpellsKalendris.first + 7,   // MK5 the hit (resolve copy, Shadow, SV 3057)
        SPELL_MEND              = kSpellsKalendris.first + 8,   // MK6 Mend the Shade: the 3 s bar (Holy, kickable)
        SPELL_MEND_LOOK         = kSpellsKalendris.first + 9,   // MK6 the heal landing on him (SV 57)
        SPELL_MIND_FLAY         = kSpellsKalendris.first + 10,  // MK7 the 3 s channel on the tank (Shadow, a slow)
        SPELL_TRADE_BAR         = kSpellsKalendris.first + 11,  // MK8 heroic: the Shade's 2 s bar before a trade
        SPELL_TRADE_LOOK        = kSpellsKalendris.first + 12,  // MK8 heroic: the blink at each end (SV 263)
        SPELL_PAIN_LOOK         = kSpellsKalendris.first + 13,  // MK2-MK4 a Pain landing, spreading or jumping (SV 71)
    };
    std::uint32_t constexpr kSpellsUsed = 14;

    // Out of combat he keeps the stock Dark Channeling (the spec: Keep, out of combat; a stock spell cast unchanged).
    std::uint32_t constexpr SPELL_DARK_CHANNELING = 21157;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures and objects (handoff section 3.3: 301670-301674 are D7's). 301671-301674 spare.
    // ----------------------------------------------------------------------------------------------------------------
    enum KalendrisCreatures : std::uint32_t
    {
        NPC_SHADE       = 301670,   // MK8 heroic: the Shade of Kalendris (his display, Shadowform, shares his health)
    };
    std::uint32_t constexpr NPC_MAGISTER = DireMaulRework::NPC_KALENDRIS;     // 11487
    std::uint32_t constexpr GO_AURA_TRAP = 185579;          // under him; his death deactivates it (stock row 5)
    float constexpr kAuraTrapSearchYd = 150.f;              // stock: the closest within 150 yd
    std::uint32_t constexpr kSpawnKalendris = 248025;

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text 11487, all new; the spec's lines 0-5)
    // ----------------------------------------------------------------------------------------------------------------
    enum KalendrisTexts : std::uint8_t
    {
        YELL_AGGRO          = 0,    // "You trespass on the Prince's work. The shadow will have you."
        YELL_SHADOWFORM     = 1,    // "Darkness, take me." (MK1)
        YELL_MAGISTER       = 2,    // "Enough. Let me mend." (MK1)
        YELL_PAINS          = 3,    // "So much pain among you. Let me add to it." (MK5 at 3 Pains or more)
        YELL_SPLIT          = 4,    // "Why choose? Shade, to my side!" (MK8, heroic)
        YELL_DEATH          = 5,    // "The channel... is broken..."
    };
    std::uint8_t constexpr kTextGroups = 6;

    // The drill tags of G1-W's `dire-maul-west-shapes` row 7 (mod-boss-mechanics src/MechanicDrill.h kDmwTag*, the
    // G1-W report's table): the live shapes carry them so a sweep reads his shapes as the drill's. 531-535 are D7's.
    std::uint32_t constexpr kTagPainSpread = 528;   // kDmwTagPainSpread: the ranged Spread while any Pain lives
    std::uint32_t constexpr kTagPainRunOut = 529;   // kDmwTagPainRunOut: a carrier steps 15 yd clear to be cleansed
    std::uint32_t constexpr kTagPainWalk = 530;     // kDmwTagPainWalk: heroic, carriers walk into 10 yd of him
    std::uint32_t constexpr kTagHit = 531;          // D7 live only: Mind Blast's registry hit

    // The descriptor's phases (Mechanic::SetPhase; the dispel hold reads them).
    std::uint32_t constexpr kPhaseShadow = 1;
    std::uint32_t constexpr kPhaseMagister = 2;
    std::uint32_t constexpr kPhaseSplit = 3;

    // ----------------------------------------------------------------------------------------------------------------
    // His hall (NAVMESH West 3, west_kal.out, 2026-12-07): the hall proper x -62 to 89, z -8 to 1. The 20 yd width
    // profile: y 490.8 to 578.8 at x -62 to -40, y 498.8 to 578.8 at x -40 to 60, y 490.8 to 584.2 at x 60 to 89
    // (80 to 93 yd wide, not the spec's 56). The two ends (x -62 and x 89) are open; no drop. He stands in a nook 3
    // yd from the west (+y) wall. Two statue holes (Goldenhighelfstatue, about 30 sq yd) stand 35 yd to either side
    // of him.
    // ----------------------------------------------------------------------------------------------------------------
    inline Point3 constexpr kSpawn{ 33.14f, 575.552f, -4.31052f, 4.53786f };     // [DB] 248025
    float constexpr kFloorZ = -4.31f;
    float constexpr kHallZMin = -8.f;
    float constexpr kHallZMax = 1.f;
    inline std::array<Vec2, 2> constexpr kStatueHoles{ { { -2.3f, 574.1f }, { 63.5f, 574.0f } } };
    float constexpr kStatueHoleRadiusYd = 3.1f;

    inline Arena KalendrisArena()
    {
        return Arena(ArenaRegion::Polygon({
            { -62.f, 490.8f }, { -40.f, 490.8f }, { -40.f, 498.8f }, { 60.f, 498.8f }, { 60.f, 490.8f },
            { 89.f, 490.8f }, { 89.f, 584.2f }, { 60.f, 584.2f }, { 60.f, 578.8f }, { -62.f, 578.8f } },
            kHallZMin, kHallZMax));
    }

    // The bots' bounds: the hall kept 2 yd off every wall and both open ends.
    inline Arena KalendrisBotArena()
    {
        return Arena(ArenaRegion::Polygon({
            { -60.f, 492.8f }, { -42.f, 492.8f }, { -42.f, 500.8f }, { 62.f, 500.8f }, { 62.f, 492.8f },
            { 87.f, 492.8f }, { 87.f, 582.2f }, { 58.f, 582.2f }, { 58.f, 576.8f }, { -60.f, 576.8f } },
            kHallZMin, kHallZMax));
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 24: every percent a constexpr, every timer named, warnings checked against the 1.5 s floor)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health (section 3.6; HealthModifier in magister_kalendris.py, heroic WP-H's). The Shade shares his pool.
        inline constexpr NH<std::uint32_t> kHealth{ 170000, 380000 };

        // MK1 the two shapes: 25 s each, the 2 s bar ends as the shape changes; Shadowform at the pull.
        std::uint32_t constexpr kShapeMs = 25000;
        std::uint32_t constexpr kShiftCastMs = 2000;
        float constexpr kShapeCutPct = 40.f;                    // the damage kind each shape takes less of

        // MK2 Shadow Word: Pain: every 10 s in Shadowform from 5 s into it (heroic after 75%: the Shade, always)
        std::uint32_t constexpr kPainFirstMs = 5000;
        std::uint32_t constexpr kPainEveryMs = 10000;
        std::uint32_t constexpr kPainTickMs = 3000;
        inline constexpr NH<float> kPainPct{ 6.f, 8.f };         // a stack, every 3 s (heroic doubles: stacks)
        std::uint32_t constexpr kPainStackCeiling = 128;        // rule 48: the next doubling would pass 255 (logged)

        // MK3 the spread: every 12 s each Pain copies itself to the nearest player without one
        std::uint32_t constexpr kSpreadEveryMs = 12000;
        inline constexpr NH<float> kSpreadYd{ 8.f, 12.f };
        float constexpr kSpreadZYd = 5.f;

        // MK4 a dispel: jumps to the nearest player without Pain within 15 yd, else ends; heroic rules in Dispel()
        float constexpr kJumpYd = 15.f;
        float constexpr kEndNearMagisterYd = 10.f;              // heroic after 75%: ended only this close to him

        // MK5 Mind Blast: 12 s into Shadowform, every 12 s; 30% / 40% plus 15% / 20% a Pain, no cap
        std::uint32_t constexpr kBlastFirstMs = 12000;
        std::uint32_t constexpr kBlastEveryMs = 12000;
        std::uint32_t constexpr kBlastCastMs = 2500;
        inline constexpr NH<float> kBlastBasePct{ 30.f, 40.f };
        inline constexpr NH<float> kBlastPerPainPct{ 15.f, 20.f };
        std::uint32_t constexpr kBlastYellPains = 3;

        // MK6 Mend the Shade: 3.5 s into the Magister, every 8 s, 3 a shape (heroic after 75%: every 8 s, no pause).
        // The spec's 4 / 12 / 20 s left the third Mend no slack: an update landing even 1 ms after 20 s failed Fits()
        // and the Mend was skipped for the shape (R-1-W M1). 3.5 / 11.5 / 19.5 s leaves kBeatSlackMs.
        std::uint32_t constexpr kMendFirstMs = 3500;
        std::uint32_t constexpr kMendEveryMs = 8000;
        std::uint32_t constexpr kMendPerShape = 3;
        std::uint32_t constexpr kMendCastMs = 3000;
        inline constexpr NH<float> kMendBasePct{ 4.f, 4.f };
        inline constexpr NH<float> kMendPerPainPct{ 2.f, 3.f };

        // MK7 Mind Flay: a 3 s channel on the tank every 8 s in Shadowform (from 2 s into it)
        std::uint32_t constexpr kFlayFirstMs = 2000;
        std::uint32_t constexpr kFlayEveryMs = 8000;
        std::uint32_t constexpr kFlayChannelMs = 3000;
        inline constexpr NH<float> kFlayPctPerSec{ 15.f, 20.f };
        std::uint32_t constexpr kFlaySlowPct = 50;

        // MK8 heroic Body and Shade
        float constexpr kSplitPct = 75.f;
        float constexpr kShadeYd = 25.f;
        std::uint32_t constexpr kTradeEveryMs = 25000;
        std::uint32_t constexpr kTradeCastMs = 2000;
        std::uint32_t constexpr kShadeMissingMs = 3000;        // a Shade gone mid-split stands again after this

        // The bots' jobs (boss data)
        float constexpr kRunOutYd = 15.f;
        float constexpr kWalkYd = 8.f;                          // the Stack ring: inside the 10 yd end rule
        std::uint32_t constexpr kJobWarnMs = 2000;
        std::uint32_t constexpr kJobMs = 600000;
        std::uint32_t constexpr kJobTickMs = 1000;

        std::uint32_t constexpr kOocChannelMs = 10000;         // stock row 6: Dark Channeling 10 s out of combat
        std::uint32_t constexpr kRetryMs = 1000;               // a refused bar tries again (rule 15)
        std::uint32_t constexpr kReassertMs = 1000;            // rule 25: Pain stacks, shape auras, the jobs
        std::uint32_t constexpr kBarLostSlackMs = 500;
        std::uint32_t constexpr kBeatSlackMs = 500;            // how late an update may reach a due beat and still fit

        static_assert(kShiftCastMs >= DireMaulRework::kWarningFloorMs, "MK1 warning under the 1.5 s floor");
        static_assert(kBlastCastMs >= DireMaulRework::kWarningFloorMs, "MK5 warning under the 1.5 s floor");
        static_assert(kMendCastMs >= DireMaulRework::kWarningFloorMs, "MK6 warning under the 1.5 s floor");
        static_assert(kTradeCastMs >= DireMaulRework::kWarningFloorMs, "MK8 warning under the 1.5 s floor");
        static_assert(kMendFirstMs + (kMendPerShape - 1) * kMendEveryMs + kMendCastMs + kBeatSlackMs
            <= kShapeMs - kShiftCastMs, "MK6: three Mends fit in a Magister shape before the shift bar, with slack");
        static_assert(kEndNearMagisterYd > kWalkYd, "the walk's ring sits inside the end rule");
        static_assert(kRunOutYd >= kJumpYd, "a run-out clears the jump reach");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MK1 the shape clock: Shadowform at the pull, a shape every 25 s, the 2 s bar during its last 2 s; heroic at 75%
    // both shapes at once (the clock stops: the Magister keeps his own shape, the Shade Shadowform).
    // ----------------------------------------------------------------------------------------------------------------
    enum class Shape : std::uint8_t
    {
        Shadow,
        Magister,
    };

    enum class FightPhase : std::uint8_t
    {
        Shadow,         // Shadowform (pre-split)
        Magister,       // his own shape (pre-split)
        Split,          // heroic from 75%: Body and Shade
    };

    inline char const* ShapeName(Shape s)
    {
        return s == Shape::Shadow ? "shadowform" : "magister";
    }

    inline char const* PhaseName(FightPhase p)
    {
        switch (p)
        {
            case FightPhase::Shadow:
                return "shadowform";
            case FightPhase::Magister:
                return "magister";
            default:
                return "split";
        }
    }

    constexpr std::uint32_t PhaseId(FightPhase p)
    {
        return p == FightPhase::Shadow ? kPhaseShadow : p == FightPhase::Magister ? kPhaseMagister : kPhaseSplit;
    }

    class ShapeClock
    {
    public:
        void Start(std::uint64_t now)
        {
            *this = ShapeClock();
            _started = true;
            _startMs = now;
        }

        bool Started() const { return _started; }
        bool IsSplit() const { return _split; }
        Shape Current() const { return _shape; }
        FightPhase Phase() const
        {
            return _split ? FightPhase::Split : _shape == Shape::Shadow ? FightPhase::Shadow : FightPhase::Magister;
        }
        std::uint64_t StartMs() const { return _startMs; }
        std::uint64_t ShiftBarAt() const
        {
            return _split ? std::numeric_limits<std::uint64_t>::max() : _startMs + Tune::kShapeMs - Tune::kShiftCastMs;
        }
        std::uint64_t EndsAt() const
        {
            return _split ? std::numeric_limits<std::uint64_t>::max() : _startMs + Tune::kShapeMs;
        }
        std::uint32_t Shifts() const { return _shifts; }

        // The bar is due (once a shape; the engine retries a refused bar until the change).
        bool ShiftBarDue(std::uint64_t now) const { return _started && !_split && !_barStarted && now >= ShiftBarAt(); }
        void BarStarted() { _barStarted = true; }
        bool BarIsStarted() const { return _barStarted; }
        Shape NextShape() const { return _shape == Shape::Shadow ? Shape::Magister : Shape::Shadow; }

        // The change is due at 25 s (on the clock, whatever became of the bar).
        bool SwitchDue(std::uint64_t now) const { return _started && !_split && now >= EndsAt(); }
        Shape Switch(std::uint64_t now)
        {
            _shape = NextShape();
            _startMs = now;
            _barStarted = false;
            ++_shifts;
            return _shape;
        }

        // Heroic at 75%: the clock stops with him in his own shape.
        void Split(std::uint64_t now)
        {
            _split = true;
            _shape = Shape::Magister;
            _startMs = now;
            _barStarted = false;
        }

        // A beat of `castMs` started now ends before the shift bar (a Pain is instant: 0).
        bool Fits(std::uint64_t now, std::uint32_t castMs) const
        {
            return _split || now + castMs <= ShiftBarAt();
        }

    private:
        Shape _shape = Shape::Shadow;
        std::uint64_t _startMs = 0;
        std::uint32_t _shifts = 0;
        bool _started = false;
        bool _split = false;
        bool _barStarted = false;
    };

    // Rule 11 (RB-17): no beat starves another. A beat that fired late is next due one period after it was due, but
    // never sooner than half a period from now.
    constexpr std::uint64_t NextDue(std::uint64_t due, std::uint32_t period, std::uint64_t now)
    {
        return std::max<std::uint64_t>(due + period, now + period / 2);
    }

    // The beats of one caster (pre-split: him in the shape that casts them; split: the Shade's shadow beats and his
    // Mends). A due time of 0 is "not scheduled".
    struct Beats
    {
        std::uint64_t painDue = 0;
        std::uint64_t blastDue = 0;
        std::uint64_t flayDue = 0;
        std::uint64_t mendDue = 0;
        std::uint64_t tradeBarAt = 0;
        std::uint32_t mends = 0;    // started this Magister shape (kicked ones count: three a shape)

        void Clear() { *this = Beats(); }

        void EnterShadow(std::uint64_t now)
        {
            Clear();
            painDue = now + Tune::kPainFirstMs;
            blastDue = now + Tune::kBlastFirstMs;
            flayDue = now + Tune::kFlayFirstMs;
        }

        void EnterMagister(std::uint64_t now)
        {
            Clear();
            mendDue = now + Tune::kMendFirstMs;
        }

        // Heroic from 75%: the Shade's beats run on (from the split as from a shape's start) and the trades begin;
        // his Mends run every 8 s with no cap (a separate Beats).
        void EnterShade(std::uint64_t now)
        {
            EnterShadow(now);
            tradeBarAt = now + Tune::kTradeEveryMs - Tune::kTradeCastMs;
        }
    };

    // A Mend is due in a Magister shape (three, unless split) or the split's endless cadence.
    constexpr bool MendDue(Beats const& b, std::uint64_t now, bool split)
    {
        return b.mendDue && now >= b.mendDue && (split || b.mends < Tune::kMendPerShape);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (MK2, MK5, MK6, MK7)
    // ----------------------------------------------------------------------------------------------------------------
    constexpr float PainTickPct(bool heroic, std::uint32_t stacks = 1)
    {
        return Tune::kPainPct(heroic) * float(stacks);
    }

    constexpr float BlastPct(bool heroic, std::uint32_t pains)
    {
        return Tune::kBlastBasePct(heroic) + Tune::kBlastPerPainPct(heroic) * float(pains);
    }

    constexpr float MendPct(bool heroic, std::uint32_t pains)
    {
        return Tune::kMendBasePct(heroic) + Tune::kMendPerPainPct(heroic) * float(pains);
    }

    // A doubled Pain's stacks (heroic MK4), held at the technical ceiling (rule 48: logged when reached).
    struct Doubled
    {
        std::uint32_t stacks = 1;
        bool ceilingHit = false;
    };

    constexpr Doubled Double(std::uint32_t stacks)
    {
        std::uint32_t const want = std::max<std::uint32_t>(1, stacks) * 2;
        if (want >= Tune::kPainStackCeiling)
            return { Tune::kPainStackCeiling, true };
        return { want, false };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Pain rules on plain points: the fight's players with whether each carries a Pain now.
    // ----------------------------------------------------------------------------------------------------------------
    struct PlayerPoint
    {
        std::uint64_t guid = 0;
        Vec2 p;
        float z = 0.f;
        bool pain = false;
    };

    // The nearest player without a Pain (never `self`, never one in `taken`), within `yd` (2D, `zYd` of height).
    inline std::optional<std::size_t> NearestLacking(std::vector<PlayerPoint> const& points, std::size_t self,
        float yd, float zYd = Tune::kSpreadZYd, std::vector<bool> const* taken = nullptr)
    {
        if (self >= points.size())
            return std::nullopt;
        std::optional<std::size_t> best;
        float bestDist = std::numeric_limits<float>::max();
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            if (i == self || points[i].pain || (taken && (*taken)[i]))
                continue;
            if (std::fabs(points[i].z - points[self].z) > zYd)
                continue;
            float const d = DungeonKit::Distance(points[i].p, points[self].p);
            if (d <= yd && d < bestDist)
            {
                bestDist = d;
                best = i;
            }
        }
        return best;
    }

    // MK3: every carrier (in order) copies its Pain to the nearest player without one within `yd`; a player gains at
    // most one copy a spread, and a copy made in this spread does not spread again in it. Pairs (from, to).
    inline std::vector<std::pair<std::size_t, std::size_t>> SpreadCopies(std::vector<PlayerPoint> const& points,
        float yd, float zYd = Tune::kSpreadZYd)
    {
        std::vector<std::pair<std::size_t, std::size_t>> out;
        std::vector<bool> taken(points.size(), false);
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            if (!points[i].pain)
                continue;
            if (std::optional<std::size_t> to = NearestLacking(points, i, yd, zYd, &taken))
            {
                taken[*to] = true;
                out.emplace_back(i, *to);
            }
        }
        return out;
    }

    // MK4: a dispel's verdict.
    enum class DispelKind : std::uint8_t
    {
        End,            // the Pain is gone (the cleanse look)
        Jump,           // to `to`, with its stacks
        JumpDouble,     // heroic: to `to`, doubled
        BackDouble,     // heroic: nobody to take it: back on the carrier, doubled
    };

    inline char const* DispelKindName(DispelKind k)
    {
        switch (k)
        {
            case DispelKind::End:
                return "end";
            case DispelKind::Jump:
                return "jump";
            case DispelKind::JumpDouble:
                return "jump-double";
            default:
                return "back-double";
        }
    }

    struct DispelVerdict
    {
        DispelKind kind = DispelKind::End;
        std::optional<std::size_t> to;
    };

    // Normal, and heroic in his own shape before 75%: the nearest player without Pain within 15 yd takes it, else it
    // ends. Heroic in Shadowform: it jumps and doubles wherever the carrier stands (the nearest player without Pain at
    // any range; nobody: back on the carrier doubled). Heroic from 75%: it ends within 10 yd of the Magister, anywhere
    // else it jumps and doubles. `points` has the carrier (index `carrier`, its `pain` already false) among the fight.
    inline DispelVerdict Dispel(bool heroic, FightPhase phase, float carrierToMagisterYd,
        std::vector<PlayerPoint> const& points, std::size_t carrier)
    {
        DispelVerdict v;
        bool const ends = !heroic || phase == FightPhase::Magister
            || (phase == FightPhase::Split && carrierToMagisterYd <= Tune::kEndNearMagisterYd);
        if (ends && phase != FightPhase::Split)
        {
            v.to = NearestLacking(points, carrier, Tune::kJumpYd);
            v.kind = v.to ? DispelKind::Jump : DispelKind::End;
            return v;
        }
        if (ends)
            return v;   // heroic split, beside the Magister: ended
        v.to = NearestLacking(points, carrier, std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
        v.kind = v.to ? DispelKind::JumpDouble : DispelKind::BackDouble;
        return v;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // MK8: the Shade's spot, 25 yd from the Magister. NAVMESH: from his spawn bearings 240 to 300 have 25 to 28 yd of
    // clearance; 0 and 180 2.5 and 3.5. Bearings are tried from 270 outward in 15 degree steps; a spot counts when a 3
    // yd disc round it is on the bots' bounds, clear of the statue holes, and `ok` (the engine: ground and sight).
    // ----------------------------------------------------------------------------------------------------------------
    inline std::vector<float> ShadeBearingsDeg()
    {
        std::vector<float> out{ 270.f };
        for (float step = 15.f; step <= 180.f; step += 15.f)
        {
            out.push_back(std::fmod(270.f + step, 360.f));
            if (step < 180.f)
                out.push_back(270.f - step);
        }
        return out;
    }

    inline Vec2 AtBearing(Vec2 from, float bearingDeg, float yd)
    {
        float const r = bearingDeg * DungeonKit::kPi / 180.f;
        return { from.x + yd * std::cos(r), from.y + yd * std::sin(r) };
    }

    inline bool ShadeSpotClear(Vec2 spot, float z = kFloorZ)
    {
        Arena const bots = KalendrisBotArena();
        float constexpr kMargin = 3.f;
        for (Vec2 const probe : { spot, Vec2{ spot.x + kMargin, spot.y }, Vec2{ spot.x - kMargin, spot.y },
            Vec2{ spot.x, spot.y + kMargin }, Vec2{ spot.x, spot.y - kMargin } })
            if (!bots.Contains(probe, z))
                return false;
        for (Vec2 const hole : kStatueHoles)
            if (DungeonKit::Distance(spot, hole) < kStatueHoleRadiusYd + kMargin)
                return false;
        return true;
    }

    inline std::optional<Vec2> ShadeSpot(Vec2 magister, std::function<bool(Vec2)> const& ok = {},
        float yd = Tune::kShadeYd)
    {
        for (float const bearing : ShadeBearingsDeg())
        {
            Vec2 const spot = AtBearing(magister, bearing, yd);
            if (ShadeSpotClear(spot) && (!ok || ok(spot)))
                return spot;
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The spec's sums (rule 18; SP "Tuning starting points")
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kUptime = 0.9f;
    float constexpr kFormTax = 0.2f;        // one damage kind loses 40% half the time: 20% over the fight (normal)

    // Seconds to kill on normal at `groupDps` with the form tax, plus `mendsLanded` heals at `pains` Pains.
    constexpr float NormalSeconds(float groupDps, std::uint32_t mendsLanded = 0, std::uint32_t pains = 0)
    {
        float const hp = float(Tune::kHealth.normal) * (1.f + MendPct(false, pains) / 100.f * float(mendsLanded));
        return hp / (groupDps * kUptime * (1.f - kFormTax));
    }

    // Heroic: the form tax only above 75%; below it each kind has its body.
    constexpr float HeroicSeconds(float groupDps)
    {
        float const hp = float(Tune::kHealth.heroic);
        float const above = hp * (100.f - Tune::kSplitPct) / 100.f;
        float const below = hp - above;
        return above / (groupDps * kUptime * (1.f - kFormTax)) + below / (groupDps * kUptime);
    }
}

#endif

/*
 * mod-dungeon-bosses, Wailing Caverns D6: the Deviate Faerie Dragon (5912), the rare ("Phase Shift"), pure half (no
 * engine headers; tests/wailing_caverns_faerie_dragon_test.cpp). Build spec docs/dungeons/wailing-caverns-rework.md
 * "Deviate Faerie Dragon (rare)" (S:1203-1258), handoff section 3.5 D6 digest, 3.6 (16,000 normal at x2.0, 235,000
 * heroic), 3.8 and NAVMESH misfit 10 (the shift disc is 52% floor), section 7 #15 A (the saved roll is the
 * instance's), #21 A (floor-validated, uniform picks) and section 10.
 *
 *   Spells     the WP's ids, inside kSpellsFaerieDragon (219710-219729), declared in apps/dbc-tools
 *              source/npcs/wailing_caverns/deviate_faerie_dragon.py
 *   Tune       every percent and cadence (rule 24), the 1.5 s warning floor and the teaching ladder asserted
 *   Clock      the cycle's stage machine: Idle (melee), Vanished (the shift's 2 s), Turning (reappeared, picking his
 *              breath's target), Windup (the 2 s breath); the next shift at max(due + period, now + period / 2)
 *   Reappear   FD1: a uniform floor pick inside the 25 yd disc with room for the whole 6 yd circle (rule 82), and the
 *              fixed fallback (the spot he stands on) that is logged
 *
 * The rare's roll (15% up, once per instance) is the instance's: this fight consumes WailingCavernsRework.h
 * RareDespawnNow (his Reset() and the instance's watch both read it) and never rolls.
 *
 * Frame as WailingCavernsRework.h: +x north, +y west; the room is its FaerieDragonArena (a 12 vertex hull and its z
 * band).
 */

#ifndef MOD_DUNGEON_BOSSES_WAILING_CAVERNS_FAERIE_DRAGON_LOGIC_H
#define MOD_DUNGEON_BOSSES_WAILING_CAVERNS_FAERIE_DRAGON_LOGIC_H

#include "DungeonKitFloor.h"
#include "DungeonKitMath.h"
#include "WailingCavernsRework.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace WailingCavernsDragon
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (WailingCavernsRework.h; ids.yaml reservation `wailing_caverns`).
    inline constexpr WailingCavernsRework::IdSlice kSpellSlice = WailingCavernsRework::kSpellsFaerieDragon;

    enum DragonSpells : std::uint32_t
    {
        SPELL_PHASE_SHIFT       = kSpellSlice.first + 0,    // 219710 FD1 the blink look, out and in (SV 263), self
        SPELL_PHASE_SHIFT_HIT   = kSpellSlice.first + 1,    // 219711 FD1 the circle's hit (resolve copy, Arcane)
        SPELL_DREAM_MIST_CAST   = kSpellSlice.first + 2,    // 219712 FD2 the 2 s breath bar (Nature, must land)
        SPELL_DREAM_MIST_HIT    = kSpellSlice.first + 3,    // 219713 FD2 the cone's hit and the linger's (resolve copy)
        SPELL_DREAM_MIST_FOG    = kSpellSlice.first + 4,    // 219714 FD2 heroic: the fog that hangs (SV 7320), stalker
        // 219715-219729 spare
    };
    static_assert(SPELL_DREAM_MIST_FOG <= kSpellSlice.last, "the dragon's spells must stay in his slice");
    inline constexpr std::uint32_t kSpellsUsed = 5;

    // The creature the heroic fog hangs on (creatures 301785-301789 are D6's): a plain invisible stalker.
    inline constexpr std::uint32_t NPC_DREAM_MIST_STALKER = 301785;
    static_assert(NPC_DREAM_MIST_STALKER >= 301785 && NPC_DREAM_MIST_STALKER <= 301789,
        "the dragon's creature must stay in his slice");

    // Registry tags. D6 has no drill row (handoff 3.9): the live fight posts all three (rule 29), the numbers are the
    // top of the reserved 640-739 block and a tag is read inside one owner's encounter only.
    enum DragonTags : std::uint32_t
    {
        TAG_PHASE_SHIFT     = 736,  // FD1 the 6 yd circle (posted live)
        TAG_DREAM_MIST      = 737,  // FD2 the 60 degree cone, 2 s (posted live)
        TAG_DREAM_MIST_HANG = 738,  // FD2 heroic: the cone that lingers 5 s (posted live)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (SP Build spec FD1 / FD2; percents of the reference row, the tank row on the tank)
    // ----------------------------------------------------------------------------------------------------------------

    namespace Tune
    {
        // FD1 Phase Shift
        inline constexpr std::uint32_t kFirstShiftMs = 10000;
        inline constexpr NH<std::uint32_t> kShiftEveryMs{ 15000, 10000 };   // start to start
        inline constexpr std::uint32_t kShiftWarnMs = 2000;                 // the circle's warning = his time away
        inline constexpr float kShiftRadiusYd = 6.f;
        inline constexpr float kShiftRangeYd = 25.f;                        // the reappear spot, from where he stood
        inline constexpr NH<float> kShiftPct{ 20.f, 50.f };                 // plus Weakened

        // FD2 Dream Mist
        inline constexpr std::uint32_t kMistWarnMs = 2000;                  // the bar and the cone's warning
        inline constexpr float kMistAngleDeg = 60.f;
        inline constexpr float kMistLengthYd = 25.f;
        inline constexpr NH<float> kMistPct{ 30.f, 60.f };                  // plus Weakened
        // Heroic: the mist hangs in the cone 5 s, 20% a second (the same hit, WeakenedOncePerPlayer). It is the same
        // marked ground the breath already warned about, so its first tick is one tick after the breath.
        inline constexpr std::uint32_t kLingerMs = 5000;
        inline constexpr std::uint32_t kLingerTickMs = 1000;
        inline constexpr float kLingerPct = 20.f;
        inline constexpr std::uint32_t kLingerTicks = kLingerMs / kLingerTickMs;

        // Unruled switch constants (rule 24)
        inline constexpr std::uint32_t kRetryMs = 1000;         // a refused bar tries again (rule 15)
        inline constexpr std::uint32_t kGiveUpMs = 3000;        // refused this long: the breath is skipped, logged
        inline constexpr std::uint32_t kReachTries = 8;         // picks tried against the navmesh before the fallback
        inline constexpr std::uint32_t kPickTries = 96;         // random candidates per pick (rejection sampling)
        inline constexpr float kFloorBandYd = 3.f;              // a floor this far above or below his is not his floor
        inline constexpr float kProbeUpYd = 3.f;                // the height search starts this far above his floor
        inline constexpr float kHoverMaxYd = 3.f;               // a larger height over the floor is not hover
        inline constexpr std::uint32_t kFogLifeMs = kLingerMs + kLingerTickMs + 1000;

        // Rule 81 (teaching tier): normal warnings at least 1.5 s; both hits at 2 s may carry up to 40% each
        static_assert(kShiftWarnMs >= WailingCavernsRework::kWarningFloorMs, "rule 81: the shift's warning");
        static_assert(kMistWarnMs >= WailingCavernsRework::kWarningFloorMs, "rule 81: the breath's warning");
        static_assert(kShiftRadiusYd < kShiftRangeYd, "the circle fits inside the shift's range");
        static_assert(kLingerTicks == 5, "FD2 heroic: 5 s at 20% a second");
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
    static_assert(Tune::kShiftPct.normal <= LadderMaxPct(Tune::kShiftWarnMs), "the normal shift is on the ladder");
    static_assert(Tune::kMistPct.normal <= LadderMaxPct(Tune::kMistWarnMs), "the normal breath is on the ladder");

    // The cycle on one clock: one shift, then his breath, then melee again until the next shift is due.
    constexpr std::uint32_t CycleMs()
    {
        return Tune::kShiftWarnMs + Tune::kMistWarnMs;
    }

    // Heroic: the whole cycle, the lingering mist and the next shift's start never overlap (the linger's last tick
    // lands at or before the next shift's vanish).
    constexpr std::uint32_t HeroicBusyMs()
    {
        return CycleMs() + Tune::kLingerMs;
    }
    static_assert(HeroicBusyMs() <= Tune::kShiftEveryMs.heroic,
        "heroic: the mist's last tick ends before the next shift");
    static_assert(CycleMs() < Tune::kShiftEveryMs.normal, "normal: a cycle ends before the next shift is due");

    // ----------------------------------------------------------------------------------------------------------------
    // The clock (rule 11, RB-17: a late beat never starves the next one)
    // ----------------------------------------------------------------------------------------------------------------

    // The next due time of a beat that fired at `nowMs` while it was due at `dueMs`:
    // max(due + period, now + period / 2).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint64_t nowMs, std::uint32_t periodMs)
    {
        return std::max<std::uint64_t>(dueMs + periodMs, nowMs + periodMs / 2);
    }

    enum class Stage : std::uint8_t
    {
        Idle,       // in melee: the shift counts down
        Vanished,   // the shift's 2 s: gone, the circle marked
        Turning,    // reappeared this tick: the next update picks the breath's target and starts the bar
        Windup,     // the 2 s breath: still, facing the target, the cone marked
    };

    struct Clock
    {
        Stage stage = Stage::Idle;
        std::uint64_t shiftDue = 0;     // 0: not armed (out of combat)
        std::uint64_t stageEnd = 0;
        std::uint32_t shifts = 0;

        void Arm(std::uint64_t nowMs)
        {
            *this = Clock();
            shiftDue = nowMs + Tune::kFirstShiftMs;
        }

        void Disarm()
        {
            *this = Clock();
        }

        bool Armed() const { return shiftDue != 0; }
        bool Busy() const { return stage != Stage::Idle; }

        bool ShiftDue(std::uint64_t nowMs) const
        {
            return stage == Stage::Idle && shiftDue != 0 && nowMs >= shiftDue;
        }

        void BeginShift(std::uint64_t nowMs, bool heroic)
        {
            stage = Stage::Vanished;
            stageEnd = nowMs + Tune::kShiftWarnMs;
            shiftDue = NextDue(shiftDue, nowMs, Tune::kShiftEveryMs(heroic));
            ++shifts;
        }

        bool ReappearDue(std::uint64_t nowMs) const
        {
            return stage == Stage::Vanished && nowMs >= stageEnd;
        }

        void Reappeared()
        {
            stage = Stage::Turning;
        }

        void BeginWindup(std::uint64_t nowMs)
        {
            stage = Stage::Windup;
            stageEnd = nowMs + Tune::kMistWarnMs;
        }

        // The bar is over: his cone is a fixed point anchor, so he may turn and chase from here (the registry's own
        // resolve lands at the same moment and arms the heroic linger, which is queued to his next update).
        bool WindupDone(std::uint64_t nowMs) const
        {
            return stage == Stage::Windup && nowMs >= stageEnd;
        }

        void Release()
        {
            stage = Stage::Idle;
            stageEnd = 0;
        }
    };

    // The shift times of an undisturbed pull, 0-based n: 10 s, then every period from the last shift's start.
    constexpr std::uint64_t ShiftAtMs(std::uint32_t n, bool heroic)
    {
        return Tune::kFirstShiftMs + std::uint64_t(n) * Tune::kShiftEveryMs(heroic);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // FD1 the reappear spot (rule 82, s7 #21 A; NAVMESH misfit 10: the 25 yd disc is 52% floor)
    // ----------------------------------------------------------------------------------------------------------------

    // The eight bearings round the circle's rim that must also be floor (the whole 6 yd circle stands on ground).
    inline constexpr std::size_t kClearanceBearings = 8;

    // A uniform pick inside the disc of kShiftRangeYd round `from`: each of `kPickTries` candidates is a uniform point
    // of the disc (kit RingPoint, two `rand01()` draws), kept when `floor(p)` has a floor there (height, room and band
    // are the caller's) and so has every one of the eight rim points of its 6 yd circle. The first candidate that
    // keeps both wins, so the pick is uniform over the floor cells with room. `fixed` are measured fallbacks (the spot
    // he stands on), tried after the random candidates. nullopt: nothing found.
    template <class Rand01, class Floor>
    std::optional<DungeonKit::FloorSpot> PickReappear(Vec2 from, Rand01&& rand01, Floor&& floor,
        std::vector<Vec2> const& fixed = {})
    {
        DungeonKit::FloorSpotRules rules;
        rules.near = from;
        rules.minRange = 0.f;
        rules.maxRange = Tune::kShiftRangeYd;
        rules.tries = Tune::kPickTries;
        rules.bestEffort = false;
        auto withRoom = [&floor](Vec2 p) -> std::optional<float>
        {
            std::optional<float> const z = floor(p);
            if (!z)
                return std::nullopt;
            for (std::size_t k = 0; k < kClearanceBearings; ++k)
            {
                float const bearing = DungeonKit::kTwoPi * float(k) / float(kClearanceBearings);
                if (!floor(DungeonKit::Advance(p, bearing, Tune::kShiftRadiusYd)))
                    return std::nullopt;
            }
            return z;
        };
        return DungeonKit::PickFloorSpotFrom(rules, rand01, withRoom, fixed);
    }

    // A pick on `from` itself (the fixed spot the fight passes) or outside the random disc is the fallback: the fight
    // logs it (rule 82). A random candidate lands within 0.01 yd of the center with probability about 1e-7.
    inline bool IsFallbackSpot(Vec2 from, Vec2 spot)
    {
        float const d = DungeonKit::Distance(from, spot);
        return d < 0.01f || d > Tune::kShiftRangeYd + 0.01f;
    }

    // The height over the floor he keeps at the new spot (a flier's hover; 0 for a walker): the hover he stood at,
    // never above kHoverMaxYd.
    constexpr float HoverOver(float bossZ, float floorZ)
    {
        float const over = bossZ - floorZ;
        return over < 0.f ? 0.f : (over > Tune::kHoverMaxYd ? 0.f : over);
    }

    // The point halfway down the breath's cone (the heroic fog's stalker): `length` / 2 along `facing` from the apex.
    inline Vec2 ConeMiddle(Vec2 apex, float facing)
    {
        return DungeonKit::Advance(apex, facing, Tune::kMistLengthYd / 2.f);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rare's roll (instance data): the dragon holds it, the instance rolls it
    // ----------------------------------------------------------------------------------------------------------------

    // His Reset() and JustRespawned: an absent roll keeps him away until his slot is DONE (never while he fights).
    constexpr bool DespawnForRoll(std::uint32_t roll, std::uint32_t slotState, bool alive, bool inCombat)
    {
        return WailingCavernsRework::RareDespawnNow(roll, slotState, alive, inCombat);
    }
}

#endif

/*
 * mod-dungeon-bosses, Blackfathom Deeps D6: Twilight Lord Kelris (4832), the Dreamer: pure half (no engine headers;
 * tests/blackfathom_deeps_kelris_test.cpp). Build spec docs/dungeons/blackfathom-deeps-rework.md "Twilight Lord
 * Kelris" (S:916-1063, Build spec 1034-1063; rulings 36 to 41, 57), handoff section 3.5 D6 digest and the kick table,
 * 3.6, 3.8, 3.9 row 8, 3.11 (KT-BFD F52, F55), section 10. The engine half is boss_kelris_rework.cpp.
 *
 *   Spells    221300-221305 of kSpellsKelris (221300-221359), declared in apps/dbc-tools
 *             source/npcs/blackfathom_deeps/twilight_lord_kelris.py at the same offsets
 *             (lib/test_blackfathom_deeps_kelris.py pins both sides); 221306-221359 spare. The dream itself is the
 *             Wailing Caverns kit's (219440 Dreaming, 219441 its overlay, 219444 the clean wake look; the digest's
 *             "spells 219440-219447 reused"), named below as kKitDream* and pinned against FangLordDream.h by the test
 *   Creatures 301943 Waking Light (the light; heroic: the awake one), 301944 Nightmare (a dream drifter), 301945
 *             Waking Nightmare (the add a touch makes), 301946 Waking Light (heroic: the dream twin)
 *   Tags      1000 the Dream's entry (drill only), 1001 the dreamer's light (live and drill), 1002 a nightmare (live
 *             and drill), 1003 the Waking Nightmare on the healer (drill only), 1004 Mind Blast landed (live and
 *             drill), 1005 heroic: the awake seat on a light (live and drill): G1's row 8 numbers (BM MechanicDrill.h
 *             kBfdTagKe*), the same mechanics; 1006 the timeout is the live fight's own (no drill line)
 *   Tune      every percent and cadence (rule 24)
 *
 * Frame as BlackfathomDeepsRework.h: +x north, +y west; the room is ArenaFor(kSlot).
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_KELRIS_LOGIC_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_KELRIS_LOGIC_H

#include "BlackfathomDeepsRework.h"
#include "BlackfathomDeepsSharedLogic.h"
#include "DungeonKitDreamLogic.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace Kelris
{
    // Every spell of this WP sits in this slice (BlackfathomDeepsRework.h; ids.yaml reservation `blackfathom_deeps`).
    inline constexpr BlackfathomDeepsRework::IdSlice kSpellSlice = BlackfathomDeepsRework::kSpellsKelris;
    inline constexpr BlackfathomDeepsRework::IdSlice kTagBlock{ 1000, 1009 };
    inline constexpr std::uint32_t kSlot = BlackfathomDeepsRework::SLOT_KELRIS;
    inline constexpr std::uint32_t kEntry = BlackfathomDeepsRework::NPC_KELRIS;
    inline constexpr char kKey[] = "kelris";     // the log key and `.dbtest bfd kelris`

    template <typename T>
    using NH = DungeonKit::NH<T>;
    using DungeonKit::Vec2;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids
    // ----------------------------------------------------------------------------------------------------------------
    enum KelrisSpells : std::uint32_t
    {
        SPELL_THE_DREAM             = kSpellSlice.first + 0,    // the 1.5 s must-land bar at the first dreamer
        SPELL_RUDE_AWAKENING        = kSpellSlice.first + 1,    // the timeout's hit: resolve copy (Shadow)
        SPELL_LUCID                 = kSpellSlice.first + 2,    // a clean wake: +30% damage and healing done, 10 s
        SPELL_MIND_BLAST            = kSpellSlice.first + 3,    // the 2 s kickable bar at his victim (Shadow)
        SPELL_MIND_BLAST_HIT        = kSpellSlice.first + 4,    // its landing: resolve copy (Shadow)
        SPELL_WAKING_LIGHT_LOOK     = kSpellSlice.first + 5,    // the light's pillar on its stalker (V KE_LIGHT 7402)
    };
    inline constexpr std::uint32_t kSpellsUsed = 6;
    static_assert(SPELL_WAKING_LIGHT_LOOK <= kSpellSlice.last, "the spells stay in the slice");

    // The Wailing Caverns dream kit's spells, reused as they are (src/WailingCaverns/FangLordDream.h KitDreamSpells;
    // the host test reads them there).
    enum KelrisKitDreamSpells : std::uint32_t
    {
        kKitDreaming                = 219440,   // phase 2 (aura 261 misc 2) and the ghost look: rule 78's DREAMING
        kKitDreamOverlay            = 219441,   // the screen effect overlay (look 0, screen effect 282)
        kKitDreamWake               = 219444,   // the clean wake's look (SV 58)
    };

    enum KelrisCreatures : std::uint32_t
    {
        NPC_WAKING_LIGHT            = 301943,   // the light (normal: dream; heroic: awake)
        NPC_NIGHTMARE               = 301944,   // a drifter in the dream; npc_bfd_kelris_nightmare_rework
        NPC_WAKING_NIGHTMARE        = 301945,   // the add a touch makes; npc_bfd_waking_nightmare_rework
        NPC_WAKING_LIGHT_TWIN       = 301946,   // heroic: the dream twin of an awake light; npc_bfd_kelris_light_rework
    };
    static_assert(BlackfathomDeepsRework::kCreaturesKelris.Contains(NPC_WAKING_LIGHT)
        && BlackfathomDeepsRework::kCreaturesKelris.Contains(NPC_WAKING_LIGHT_TWIN), "the creatures stay in the slice");

    enum KelrisTags : std::uint32_t
    {
        TAG_DREAM                   = kTagBlock.first + 0,      // 1000: the Dream's door (drill only)
        TAG_LIGHT                   = kTagBlock.first + 1,      // 1001: the dreamer's light Soak (live and drill)
        TAG_NIGHTMARE               = kTagBlock.first + 2,      // 1002: a drifting nightmare (live and drill)
        TAG_WAKING                  = kTagBlock.first + 3,      // 1003: the Waking Nightmare on the healer (drill only)
        TAG_MIND_BLAST              = kTagBlock.first + 4,      // 1004: Mind Blast landed, not kicked (live and drill)
        TAG_SEAT                    = kTagBlock.first + 5,      // 1005: heroic, the awake seat on a light (live, drill)
        TAG_TIMEOUT                 = kTagBlock.first + 6,      // 1006: Rude Awakening, the timeout (live only)
    };
    static_assert(TAG_TIMEOUT <= kTagBlock.last, "the tags stay in the block");

    // creature_text groups (rule 33). 4832's 0-2 are the stock rows (kept, with their sounds); 3 is new.
    enum KelrisTexts : std::uint8_t
    {
        TEXT_AGGRO                  = 0,        // stock yell "Who dares disturb my meditation?"
        TEXT_SLEEP                  = 1,        // stock yell "Sleep..." at the Dream's bar
        TEXT_DEATH                  = 2,        // stock yell "Dust to dust."
        TEXT_DREAM                  = 3,        // boss emote "%s draws $n into his meditation!" (each dreamer)
    };

    // 301943's text group (heroic): the awake light names its dreamer (the spec's "marked with the dreamer's name").
    enum KelrisLightTexts : std::uint8_t
    {
        LIGHT_TEXT_MARK             = 0,        // say "The light of $n's dream."
    };

    // The BarLatch tags (DungeonKit::BarSpec::tag).
    enum KelrisBars : std::uint32_t
    {
        BAR_DREAM                   = 1,
        BAR_MIND_BLAST              = 2,
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune (rule 24: every percent and cadence; the spec's Build spec table)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = BlackfathomDeepsRework::kWarnFloorMs;    // rule 7

        // The Dream: first at 12 s, then every 20 s (from a bar's start); a 1.5 s bar with "Sleep..."; one dreamer
        // (heroic two), never the tank (ruling 40); 12 s at most in the dream.
        inline constexpr std::uint32_t kDreamFirstMs = 12000;
        inline constexpr std::uint32_t kDreamEveryMs = 20000;
        inline constexpr std::uint32_t kDreamCastMs = 1500;
        inline constexpr std::uint32_t kDreamLimitMs = 12000;
        inline constexpr NH<std::uint32_t> kDreamers{ 1, 2 };
        inline constexpr std::uint32_t kSlots = 2;                      // the most dreamers at once (heroic)
        inline constexpr float kDreamRangeYd = 100.f;

        // The waking light: 25-30 yd from the dreamer inside the hall, at least 10 yd from the other light; reached
        // within 3 yd (2D, a 4 yd z band). Heroic: an awake player within 3 yd lights its dream twin; empty for 0.5 s
        // it goes dark.
        inline constexpr float kLightMinYd = 25.f;
        inline constexpr float kLightMaxYd = 30.f;
        inline constexpr float kLightApartYd = 10.f;
        inline constexpr float kLightReachYd = 3.f;
        inline constexpr float kLightZBand = 4.f;
        inline constexpr std::uint32_t kSeatDarkAfterMs = 500;
        inline constexpr std::uint32_t kSeatDwellMs = 60000;            // the bots' held seat never completes (a dream
                                                                        // is 12 s): they stand on it while it lasts
        inline constexpr std::uint32_t kSeatPollMs = 500;

        // A clean wake: Lucid, +30% damage and healing done for 10 s.
        inline constexpr std::uint32_t kLucidMs = 10000;
        inline constexpr std::int32_t kLucidPct = 30;

        // The timeout (Rude Awakening): 40% (heroic 80%) Shadow of the reference row and Weakened.
        inline constexpr NH<float> kTimeoutPct{ 40.f, 80.f };
        inline constexpr NH<bool> kTimeoutWeakened{ true, true };      // designer question 2 (spec: "Weakened (N)")

        // Nightmares: 4 a dreamer; heroic 6, 8, 10, 12 and on (+2 each cast, no design cap). 4 yd, drifting across
        // the way at 2.5 yd a second, 8 yd to each side of the dreamer's straight line to the light.
        inline constexpr NH<std::uint32_t> kNightmares{ 4, 6 };
        inline constexpr std::uint32_t kHeroicNightmareStep = 2;
        inline constexpr std::uint32_t kNightmareCeiling = 24;          // rule 48: heroic technical ceiling a dreamer
        inline constexpr float kNightmareRadiusYd = 4.f;
        inline constexpr float kDriftAmplitudeYd = 8.f;
        inline constexpr float kDriftYdPerSec = 2.5f;
        inline constexpr std::uint32_t kDriftPollMs = 250;
        inline constexpr float kDriftFloorBandYd = 3.f;                 // a drift end off this floor is pulled in

        // Waking Nightmare: 800 (heroic 7,500), goes for the awake healer (else a random awake non-tank).
        inline constexpr NH<std::uint32_t> kWakingHealth{ 800, 7500 };
        inline constexpr std::uint32_t kWakingCorpseMs = 10000;

        // Mind Blast: a 2 s kickable bar at his victim, 30% (heroic 50%) Shadow, every 8 s (heroic 10 s).
        inline constexpr std::uint32_t kMindBlastCastMs = 2000;
        inline constexpr std::uint32_t kMindBlastFirstMs = 6000;
        inline constexpr NH<std::uint32_t> kMindBlastEveryMs{ 8000, 10000 };
        inline constexpr NH<float> kMindBlastPct{ 30.f, 50.f };
        inline constexpr float kMindBlastRangeYd = 40.f;

        // Boss data.
        inline constexpr NH<std::uint8_t> kMindBlastKickPriority{ 2, 3 };  // rewarded normal, expected heroic
        inline constexpr std::int8_t kWakingPriority = 3;                  // kill order: Waking Nightmare, Kelris

        inline constexpr std::uint32_t kRetryMs = 1000;

        static_assert(kDreamCastMs >= kWarnFloorMs && kMindBlastCastMs >= kWarnFloorMs, "rule 7: bars at the floor");
        static_assert(kDreamCastMs < kDreamLimitMs, "a dream is longer than its warning");
        static_assert(kLightMinYd <= kLightMaxYd, "the light's ring");
        static_assert(kTimeoutPct.heroic >= kTimeoutPct.normal && kMindBlastPct.heroic >= kMindBlastPct.normal,
            "value order: heroic at or above normal");
        static_assert(kNightmares.heroic >= kNightmares.normal && kDreamers.heroic >= kDreamers.normal,
            "value order");
        static_assert(kWakingHealth.heroic >= kWakingHealth.normal, "value order");
        static_assert(kMindBlastKickPriority.heroic >= kMindBlastKickPriority.normal, "value order");
        static_assert(kDreamers.heroic <= kSlots, "a slot per dreamer");
        // Mind Blast plus the timeout stay under 100% on normal (the spec's chain check: 30 + 40 = 70).
        static_assert(kMindBlastPct.normal + kTimeoutPct.normal < 100.f, "the normal chain stays under 100%");
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules (pure, host-tested)
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11 (RB-17): a periodic beat's next due time, never starving another: max(due + period, now + period / 2).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint64_t nowMs, std::uint32_t periodMs)
    {
        std::uint64_t const fromDue = dueMs + periodMs;
        std::uint64_t const fromNow = nowMs + periodMs / 2;
        return fromDue > fromNow ? fromDue : fromNow;
    }

    constexpr std::uint32_t Dreamers(bool heroic)
    {
        return Tune::kDreamers(heroic);
    }

    // The nightmares a dreamer of cast `cast` (0 = the first Dream) gets: normal 4; heroic 6 + 2 a cast, held at the
    // technical ceiling (rule 48).
    constexpr std::uint32_t NightmaresPerDreamer(bool heroic, std::uint32_t cast)
    {
        if (!heroic)
            return Tune::kNightmares.normal;
        std::uint64_t const want = std::uint64_t(Tune::kNightmares.heroic)
            + std::uint64_t(Tune::kHeroicNightmareStep) * cast;
        return want > Tune::kNightmareCeiling ? Tune::kNightmareCeiling : std::uint32_t(want);
    }

    // True when cast `cast`'s heroic count is held at the ceiling (the one log line).
    constexpr bool NightmaresAtCeiling(bool heroic, std::uint32_t cast)
    {
        return heroic && std::uint64_t(Tune::kNightmares.heroic) + std::uint64_t(Tune::kHeroicNightmareStep) * cast
            >= Tune::kNightmareCeiling;
    }

    // The Dreams started by `fightMs` (12 s, then every 20 s; the casts on time).
    constexpr std::uint32_t DreamsBy(std::uint64_t fightMs)
    {
        if (fightMs < Tune::kDreamFirstMs)
            return 0;
        return std::uint32_t((fightMs - Tune::kDreamFirstMs) / Tune::kDreamEveryMs) + 1;
    }

    // How a dream ended for its dreamer: Lucid on a clean wake (the light), Rude Awakening on the timer, nothing else.
    enum class WakeOutcome : std::uint8_t
    {
        Lucid,
        Timeout,
        None
    };

    constexpr WakeOutcome OutcomeOf(DungeonKit::DreamWake why)
    {
        if (why == DungeonKit::DreamWake::Job || why == DungeonKit::DreamWake::Door)
            return WakeOutcome::Lucid;
        if (why == DungeonKit::DreamWake::Timer)
            return WakeOutcome::Timeout;
        return WakeOutcome::None;
    }

    // One drifting nightmare: it walks between `a` and `b` (across the dreamer's way), starting at `start` toward
    // `b` (towardB) or `a`.
    struct Drift
    {
        Vec2 a;
        Vec2 b;
        Vec2 start;
        bool towardB = true;
        float along = 0.f;      // its distance from `from` along the way
    };

    // The fractional part, in [0, 1).
    inline float Frac(float v)
    {
        return v - std::floor(v);
    }

    // `n` nightmares spread along the straight way from `from` (the dreamer) to `to` (the light), at (i + 1) / (n + 1)
    // of it; each crosses the way from `amplitude` yd on one side to `amplitude` yd on the other. Neighbors start on
    // different points going opposite ways, so the way is never open or shut all at once. A way shorter than 1 yd runs
    // north.
    inline std::vector<Drift> NightmareDrifts(Vec2 from, Vec2 to, std::uint32_t n, float amplitude)
    {
        std::vector<Drift> out;
        if (!n)
            return out;
        float dx = to.x - from.x;
        float dy = to.y - from.y;
        float len = std::hypot(dx, dy);
        if (len < 1.f)
        {
            dx = 1.f;
            dy = 0.f;
            len = 1.f;
        }
        float const ux = dx / len;
        float const uy = dy / len;
        float const px = -uy;
        float const py = ux;
        out.reserve(n);
        for (std::uint32_t i = 0; i < n; ++i)
        {
            float const t = float(i + 1) / float(n + 1);
            Vec2 const c{ from.x + ux * len * t, from.y + uy * len * t };
            Drift d;
            d.a = Vec2{ c.x + px * amplitude, c.y + py * amplitude };
            d.b = Vec2{ c.x - px * amplitude, c.y - py * amplitude };
            float const f = Frac(0.25f + 0.38f * float(i));
            d.start = Vec2{ d.a.x + (d.b.x - d.a.x) * f, d.a.y + (d.b.y - d.a.y) * f };
            d.towardB = (i % 2) == 0;
            d.along = len * t;
            out.push_back(d);
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Heroic seats: the bots that stand on the awake lights (spec: ranged DPS first, never the tank, the healer last)
    // ----------------------------------------------------------------------------------------------------------------

    // The kit's portal order (DungeonKitDreamLogic.h) with this fight's rule: the tank and his victim never, the only
    // awake healer allowed (last): "the healer last", not "never the healer".
    inline DungeonKit::PortalRules SeatRules()
    {
        DungeonKit::PortalRules rules;
        rules.excludeTank = true;
        rules.excludeVictim = true;
        rules.excludeOnlyHealer = false;
        return rules;
    }

    // The seat of each light: a light keeps its bot while that bot is still in `order` (alive, awake, eligible); an
    // empty or lost seat takes the first bot of `order` no other light holds. `need[i]` false: light i wants no seat
    // (no awake light there). 0 = no bot.
    inline std::array<std::uint64_t, Tune::kSlots> AssignSeats(std::array<std::uint64_t, Tune::kSlots> const& seats,
        std::array<bool, Tune::kSlots> const& need, std::vector<std::uint64_t> const& order)
    {
        std::array<std::uint64_t, Tune::kSlots> out{};
        auto inOrder = [&order](std::uint64_t g)
        {
            return g && std::find(order.begin(), order.end(), g) != order.end();
        };
        for (std::size_t i = 0; i < Tune::kSlots; ++i)
            if (need[i] && inOrder(seats[i]))
                out[i] = seats[i];
        for (std::size_t i = 0; i < Tune::kSlots; ++i)
        {
            if (!need[i] || out[i])
                continue;
            for (std::uint64_t const g : order)
            {
                if (std::find(out.begin(), out.end(), g) == out.end())
                {
                    out[i] = g;
                    break;
                }
            }
        }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rule 20 (section 3.6, rule 111): the heroic timeline on the pinned basis (600 a DPS bot, 1,776 effective)
    // ----------------------------------------------------------------------------------------------------------------
    namespace Rule20
    {
        inline constexpr std::uint32_t kEffectiveGroupDps = 1776;
        // The kill at full uptime: 340,000 / 1,776 = 191 s.
        inline constexpr std::uint32_t kHeroicKillMs =
            std::uint32_t(std::uint64_t(BlackfathomDeepsRework::Health::kKelris.heroic) * 1000 / kEffectiveGroupDps);
        inline constexpr std::uint32_t kHeroicDreams = DreamsBy(kHeroicKillMs);
        // The last cast's nightmares a dreamer at that kill (cast index kHeroicDreams - 1).
        inline constexpr std::uint32_t kHeroicLastNightmares = NightmaresPerDreamer(true, kHeroicDreams - 1);
    }
}

#endif

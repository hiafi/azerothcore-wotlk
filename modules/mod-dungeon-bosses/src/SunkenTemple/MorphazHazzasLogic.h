/*
 * mod-dungeon-bosses, Sunken Temple D3: Morphaz (5719) and Hazzas (5722), pure half (no engine headers;
 * tests/sunk_morphaz_hazzas_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md "Morphaz and Hazzas"
 * (S:757-925), handoff section 3.5 D3 digest, 3.6, 3.8, 3.9, 3.11 (P1, P2, P7, P9, P13) and section 10.
 *
 *   Spells    the WP's ids, inside kSpellsPair (223760-223859), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/morphaz_hazzas.py at the same offsets (lib/test_sunk_morphaz_hazzas.py pins
 *             both sides)
 *   Tags      the WP's drill and registry tags, inside kDrillTagsPair (1450-1469), as G1-TAGS-READY lists them
 *   Tune      every percent and cadence (rule 24)
 *   Rules     the shell before the pool (ShellTake), Nightmare's Fury and the burst it grows (rule 148), the heal
 *             cap, the timeline, the fire test, rule 20's shell sizing
 *
 *   Creatures kCreaturesPair 302135-302144 (302135 the Animate Flame stalker)
 *
 * Frame as SunkenTempleRework.h: +x north, +y west; the room is ArenaFor(slot).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_MORPHAZ_HAZZAS_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_MORPHAZ_HAZZAS_LOGIC_H

#include "SunkenTempleRework.h"
#include <cmath>
#include <cstdint>

namespace MorphazHazzas
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsPair;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsPair;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesPair;
    inline constexpr std::uint32_t kSlotMorphaz = SunkenTempleRework::SLOT_MORPHAZ;
    inline constexpr std::uint32_t kSlotHazzas = SunkenTempleRework::SLOT_HAZZAS;
    inline constexpr std::uint32_t kEntryMorphaz = SunkenTempleRework::NPC_MORPHAZ;
    inline constexpr std::uint32_t kEntryHazzas = SunkenTempleRework::NPC_HAZZAS;
    inline constexpr char kKey[] = "pair";                  // the log key and `.dbtest sunk pair`

    // SPELL_<NAME> = kSpellSlice.first + n (morphaz_hazzas.py declares each at the same offset).
    enum MorphazHazzasSpells : std::uint32_t
    {
        SPELL_DREAMING              = kSpellSlice.first + 0,    // the dream: phase 2, +100% damage done, the ghost
        SPELL_DREAM_OVERLAY         = kSpellSlice.first + 1,    // its screen effect (382)
        SPELL_DREAM_WAKE            = kSpellSlice.first + 2,    // a clean wake's look (Wake Up)
        SPELL_LUCID_DREAMING        = kSpellSlice.first + 3,    // Hazzas's 4 s bar
        SPELL_ON_FIRE               = kSpellSlice.first + 4,    // On Fire!!: the marker of who stayed awake
        SPELL_CORRUPTED_BREATH      = kSpellSlice.first + 5,    // Hazzas's 2 s bar
        SPELL_CORRUPTED_BREATH_HIT  = kSpellSlice.first + 6,    // the cone's hit (resolve copy, Nature)
        SPELL_CORRUPTED_BREATH_TANK = kSpellSlice.first + 7,    // the tank's hit (script hit, Nature)
        SPELL_ANIMATE_FLAME_HIT     = kSpellSlice.first + 8,    // the 5 yd burst (resolve copy, Fire)
        SPELL_ANIMATE_FLAME_FIRE    = kSpellSlice.first + 9,    // the lasting fire's ticks (resolve copy, Fire)
        SPELL_ANIMATE_FLAME_LOOK    = kSpellSlice.first + 10,   // the fire on its stalker
        SPELL_ETERNAL_SLUMBER       = kSpellSlice.first + 11,   // Morphaz's 12 s bar
        SPELL_SLUMBER_SHELL         = kSpellSlice.first + 12,   // the shell's look on Morphaz
        SPELL_SLUMBER_BURST         = kSpellSlice.first + 13,   // the burst (resolve copy, Nature)
        SPELL_FALLING_ROCKS         = kSpellSlice.first + 14,   // the dream's rocks (resolve copy, Physical)
        SPELL_SLEEPER_BREATH        = kSpellSlice.first + 15,   // nobody awake: the breath on the sleepers (Nature)
        SPELL_NIGHTMARES_FURY       = kSpellSlice.first + 16,   // heroic: +10% damage done a stack, on both
    };
    inline constexpr std::uint32_t kSpellsUsed = 17;
    static_assert(SPELL_NIGHTMARES_FURY == kSpellSlice.first + kSpellsUsed - 1, "kSpellsUsed counts the enum");
    static_assert(SPELL_NIGHTMARES_FURY <= kSpellSlice.last, "every spell inside the slice");

    enum MorphazHazzasCreatures : std::uint32_t
    {
        NPC_ANIMATE_FLAME           = kCreatureSlice.first + 0, // 302135: the fire's stalker (invisible, its look)
    };
    static_assert(NPC_ANIMATE_FLAME <= kCreatureSlice.last, "inside the creature slice");

    // G1-TAGS-READY (1450-1469). 1458 (the portal judge) is drill only; 1456 and 1459 name log lines only.
    enum MorphazHazzasTags : std::uint32_t
    {
        TAG_CORRUPTED_BREATH        = kTagBlock.first + 0,      // 1450 the Frontal (and the tank's hit)
        TAG_ANIMATE_FLAME           = kTagBlock.first + 1,      // 1451 the burst and the fires' ZoneSet
        TAG_LUCID_SOAK              = kTagBlock.first + 2,      // 1452 the fire Soak (tank and healer)
        TAG_FALLING_ROCKS           = kTagBlock.first + 3,      // 1453 the dream's circle
        TAG_SHELL                   = kTagBlock.first + 4,      // 1454 the shell (logs; the kill target)
        TAG_SLUMBER_BURST           = kTagBlock.first + 5,      // 1455 the burst (HitBothWorlds)
        TAG_NOBODY_AWAKE            = kTagBlock.first + 6,      // 1456 the state (logs only)
        TAG_SLEEPER_BREATH          = kTagBlock.first + 7,      // 1457 the 2 s tick on the sleepers (HitBothWorlds)
        TAG_FURY_WAKE               = kTagBlock.first + 9,      // 1459 Nightmare's Fury and Wake Up (logs only)
    };
    static_assert(TAG_FURY_WAKE <= kTagBlock.last, "inside the tag block");

    // creature_text groups (the D3 rev, rendered from morphaz_hazzas.py's TEXTS; every line goes map-wide so both
    // worlds hear it).
    enum MorphazHazzasTexts : std::uint8_t
    {
        TEXT_HAZZAS_AGGRO           = 0,    // yell
        TEXT_HAZZAS_LUCID           = 1,    // yell
        TEXT_HAZZAS_LUCID_EMOTE     = 2,    // boss emote
        TEXT_HAZZAS_DEATH           = 3,    // yell
        TEXT_MORPHAZ_SLUMBER        = 0,    // boss emote
        TEXT_MORPHAZ_SHELL_BROKEN   = 1,    // yell
        TEXT_MORPHAZ_SLUMBER_DONE   = 2,    // yell
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using SunkenTempleRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kPoolHealth = SunkenTempleRework::Health::kPairPool;
        inline constexpr std::uint32_t kRetryMs = 1000;                 // a bar refused or lost: try again (rule 15)

        // Corrupted Breath (Hazzas): a Frontal on the tank, 2 s, first 5 s then every 10 s.
        inline constexpr std::uint32_t kBreathFirstMs = 5000;
        inline constexpr std::uint32_t kBreathEveryMs = 10000;
        inline constexpr std::uint32_t kBreathCastMs = 2000;
        inline constexpr float kBreathArcDeg = 45.f;                    // VR: the breath look is 12.5 x 9.3 yd
        inline constexpr float kBreathLengthYd = 12.f;
        inline constexpr NH<float> kBreathPct{ 40.f, 50.f };

        // Animate Flame (Hazzas): a 5 yd circle under a random awake player (the tank included), 2 s, then fire for
        // 40 s (one ZoneSet, rule 154), 5% a second; first 5 s then every 15 s.
        inline constexpr std::uint32_t kFlameFirstMs = 5000;
        inline constexpr std::uint32_t kFlameEveryMs = 15000;
        inline constexpr std::uint32_t kFlameWarnMs = 2000;
        inline constexpr float kFlameRadiusYd = 5.f;
        inline constexpr NH<float> kFlamePct{ 40.f, 50.f };
        inline constexpr std::uint32_t kFireLifeMs = 40000;
        inline constexpr std::uint32_t kFireTickMs = 1000;
        inline constexpr float kFirePct = 5.f;
        inline constexpr float kFireZToleranceYd = 6.f;                 // ZoneSets::Spec's default

        // Lucid Dreaming (Hazzas): a 4 s bar, first 20 s then every 40 s; whoever is not in a fire at its end
        // dreams for 15 s. The bots' Soak: 2 bodies (tank and healer) on the fire nearest Hazzas.
        inline constexpr std::uint32_t kLucidFirstMs = 20000;
        inline constexpr std::uint32_t kLucidEveryMs = 40000;
        inline constexpr std::uint32_t kLucidCastMs = 4000;
        inline constexpr float kLucidRangeYd = 80.f;                    // the hall's rays are 74 and 75.5 yd
        inline constexpr std::uint32_t kDreamMs = 15000;
        inline constexpr std::uint32_t kDreamAuraMs = kDreamMs + 1000;  // rule 146: the aura outlives its clock
        inline constexpr std::uint32_t kDreamBonusPct = 100;
        inline constexpr std::uint32_t kOnFireMs = kDreamMs;            // the marker lasts the dream it skipped
        inline constexpr std::uint8_t kLucidSoakCount = 2;
        inline constexpr std::uint32_t kLucidLeadMs = 3000;             // ClaimWindow: in place 3 s before the end
        inline constexpr std::uint32_t kLucidStayMs = 500;              // and out right after

        // Eternal Slumber (Morphaz): a 12 s bar from the landing, behind a shell; the shell broken stops it, the bar
        // landing bursts (normal 50% to the dreamers; heroic 40% to everyone in both worlds, grown by Nightmare's
        // Fury) and heals the pool 5% (normal 3 times at most, heroic no cap).
        inline constexpr std::uint32_t kSlumberCastMs = 12000;
        inline constexpr NH<std::uint32_t> kShell{ 13000, 50000 };
        inline constexpr NH<float> kBurstPct{ 50.f, 40.f };
        inline constexpr float kHealPct = 5.f;
        inline constexpr NH<std::uint32_t> kHealCap{ 3, 0 };            // 0: no cap
        inline constexpr NH<bool> kBurstWakes{ true, true };            // designer question 1 (heroic: wakes)

        // Falling Rocks (Morphaz): in the dream, a 4 yd circle on a random dreamer, 2 s, every 4 s.
        inline constexpr std::uint32_t kRocksFirstMs = 2000;
        inline constexpr std::uint32_t kRocksEveryMs = 4000;
        inline constexpr std::uint32_t kRocksWarnMs = 2000;
        inline constexpr float kRocksRadiusYd = 4.f;
        inline constexpr NH<float> kRocksPct{ 40.f, 50.f };

        // Nobody awake: Hazzas breathes on the sleepers, 10% to each dreamer every 2 s.
        inline constexpr std::uint32_t kSleeperEveryMs = 2000;
        inline constexpr float kSleeperPct = 10.f;

        // Nightmare's Fury (heroic): +10% damage done every 10 s on both, no cap (CumulativeAura 255 is the ceiling,
        // logged once).
        inline constexpr std::uint32_t kFuryEveryMs = 10000;
        inline constexpr float kFuryPct = 10.f;
        inline constexpr std::uint32_t kFuryCeiling = 255;

        // Morphaz's dream body (VR, MH_DREAM_BODY_*): CDI 12820 (the x1.5 translucent twin) at object scale 0.667.
        inline constexpr std::uint32_t kDreamBodyDisplay = 12820;
        inline constexpr float kDreamBodyScale = 0.667f;

        // Rule 20 (section 3.6): bots deal about half the design throughput.
        inline constexpr std::uint32_t kDesignDpsNormal = 600;          // S:905 "3 x 600 x 12 x 0.6 = 13,000"
        inline constexpr std::uint32_t kDesignDpsHeroic = SunkenTempleRework::kHeroicDpsPerDps;    // 1,250
        inline constexpr std::uint32_t kDreamingDps = 3;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // Rule 11 (RB-17): a periodic beat's next due time, never starving another: max(due + period, now + period / 2).
    constexpr std::uint64_t NextDue(std::uint64_t dueMs, std::uint64_t nowMs, std::uint32_t periodMs)
    {
        std::uint64_t const fromDue = dueMs + periodMs;
        std::uint64_t const fromNow = nowMs + periodMs / 2;
        return fromDue > fromNow ? fromDue : fromNow;
    }

    // The shell takes a hit on Morphaz BEFORE the shared pool sees it (FF 14, handoff 10 #10: the order is the
    // script's, so it is exact): `through` is what reaches the pool (the breaking hit's rest goes on).
    struct ShellHit
    {
        std::uint32_t absorbed = 0;
        std::uint32_t through = 0;
        std::uint32_t left = 0;
        bool broke = false;
    };

    constexpr ShellHit ShellTake(std::uint32_t shellLeft, std::uint32_t damage)
    {
        ShellHit h;
        h.absorbed = damage < shellLeft ? damage : shellLeft;
        h.through = damage - h.absorbed;
        h.left = shellLeft - h.absorbed;
        h.broke = shellLeft > 0 && h.left == 0;
        return h;
    }

    // Nightmare's Fury's stacks at `fightMs` (heroic; normal none): one every 10 s, at most the ceiling.
    constexpr std::uint32_t FuryStacksAt(bool heroic, std::uint64_t fightMs)
    {
        if (!heroic)
            return 0;
        std::uint64_t const n = fightMs / Tune::kFuryEveryMs;
        return n > Tune::kFuryCeiling ? Tune::kFuryCeiling : std::uint32_t(n);
    }

    // A drake's registry hit grown by Nightmare's Fury (rule 148: the registry ignores caster buffs).
    constexpr float FuryPct(float pct, std::uint32_t furyStacks)
    {
        return SunkenTempleRework::BuffedPct(pct, SunkenTempleRework::StackBonusPct(furyStacks, Tune::kFuryPct));
    }

    // The Slumber's burst: normal 50%, heroic 40% grown by Fury (52%, 68%, 84% at 36, 76 and 116 s).
    constexpr float SlumberBurstPct(bool heroic, std::uint32_t furyStacks)
    {
        return heroic ? FuryPct(Tune::kBurstPct.heroic, furyStacks) : Tune::kBurstPct.normal;
    }

    // Does the burst heal the pool after `healsSoFar` heals (normal 3 at most, heroic no cap)?
    constexpr bool SlumberHeals(bool heroic, std::uint32_t healsSoFar)
    {
        std::uint32_t const cap = Tune::kHealCap(heroic);
        return cap == 0 || healsSoFar < cap;
    }

    // The n-th (0-based) Lucid Dreaming's start, landing and Slumber end on an undisturbed clock.
    constexpr std::uint64_t LucidStartMs(std::uint32_t n)
    {
        return std::uint64_t(Tune::kLucidFirstMs) + std::uint64_t(n) * Tune::kLucidEveryMs;
    }

    constexpr std::uint64_t LucidLandMs(std::uint32_t n)
    {
        return LucidStartMs(n) + Tune::kLucidCastMs;
    }

    constexpr std::uint64_t SlumberEndMs(std::uint32_t n)
    {
        return LucidLandMs(n) + Tune::kSlumberCastMs;
    }

    // A fire is live over [fromMs, untilMs).
    struct FireSpot
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        std::uint64_t fromMs = 0;
        std::uint64_t untilMs = 0;
    };

    constexpr bool FireLive(FireSpot const& f, std::uint64_t nowMs)
    {
        return nowMs >= f.fromMs && nowMs < f.untilMs;
    }

    // Standing in a live fire (2D within its radius, its floor only): stays awake at Lucid Dreaming's landing.
    inline bool InFire(FireSpot const& f, std::uint64_t nowMs, float px, float py, float pz)
    {
        if (!FireLive(f, nowMs))
            return false;
        float const dx = px - f.x;
        float const dy = py - f.y;
        return dx * dx + dy * dy <= Tune::kFlameRadiusYd * Tune::kFlameRadiusYd
            && std::fabs(pz - f.z) <= Tune::kFireZToleranceYd;
    }

    // Rule 20: the ms a shell of `shell` lasts against `dreamers` dealing `baseDps` each in the dream (+100%).
    constexpr std::uint32_t ShellBreakMs(std::uint32_t shell, std::uint32_t dreamers, std::uint32_t baseDps)
    {
        std::uint64_t const perSec = std::uint64_t(dreamers) * baseDps * (100 + Tune::kDreamBonusPct) / 100;
        return perSec ? std::uint32_t((std::uint64_t(shell) * 1000 + perSec - 1) / perSec) : 0xFFFFFFFFu;
    }

    // Rule 20: the base DPS each dreamer needs to break `shell` inside the Slumber's bar.
    constexpr std::uint32_t ShellNeedsBaseDps(std::uint32_t shell, std::uint32_t dreamers)
    {
        std::uint64_t const den = std::uint64_t(dreamers) * Tune::kSlumberCastMs * (100 + Tune::kDreamBonusPct);
        return den ? std::uint32_t((std::uint64_t(shell) * 1000 * 100 + den - 1) / den) : 0;
    }
}

#endif

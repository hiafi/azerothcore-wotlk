/*
 * mod-dungeon-bosses, Molten Core: the pure rules and numbers of trash kit B (T2; HANDOFF 3.12, 3.13; the Approach
 * tables of docs/dungeons/molten-core-magmadar-rework.md, molten-core-gehennas-rework.md and
 * molten-core-shazzrah-rework.md). No engine header: tests/mcore_trash_b_test.cpp includes it as it is. The designs fix
 * the kinds, their cadence and the percents they name, not every number: one marked "T2" is this package's default
 * (STAGE-T2-REPORT, designer questions). The stock cadences (Surge every 12 to 15 s, Massive Tremor every 12 s, Fire
 * Blossom every 15 s, Cone of Fire every 10 s) are the live SmartAI rows' of the kinds this file retires.
 *
 * Heroic is the same (section 10 #3): the frame raises the health. One number differs, as section 7 #20 A asks: the
 * Reave hits for 50% on normal and 60% on heroic.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_KITS_B_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_KITS_B_LOGIC_H

#include "DungeonKitRaidCount.h"
#include "MoltenCoreRework.h"
#include <algorithm>
#include <cstdint>

namespace McTrashB
{
    using namespace MoltenCoreRework;

    // apps/dbc-tools source/npcs/molten_core/trash_b.py (lib/test_mcore_trash_b.py pins every pair).
    enum Spells : std::uint32_t
    {
        SPELL_SURGE_MARK            = 225960,
        SPELL_SURGE_BAR             = 225961,
        SPELL_SURGE_HIT             = 225962,
        SPELL_SURGE_KNOCK           = 225963,
        SPELL_TREMOR_BAR            = 225964,
        SPELL_TREMOR_HIT            = 225965,
        SPELL_TREMOR_LOCK           = 225966,
        SPELL_BLOSSOM_CHANNEL       = 225967,
        SPELL_BLOSSOM_TICK          = 225968,
        SPELL_BLOSSOM_END           = 225969,
        SPELL_CONE_BAR              = 225970,
        SPELL_CONE_HIT              = 225971,
        SPELL_BARRAGE_BAR           = 225972,
        SPELL_BARRAGE_HIT           = 225973,
        SPELL_REAVE_BAR             = 225974,
        SPELL_REAVE_HIT             = 225975,
        SPELL_MOLTEN_STRIKE         = 225976,
    };

    enum Tags : std::uint32_t
    {
        TAG_SURGE                   = 1790,
        TAG_TREMOR                  = 1791,
        TAG_BLOSSOM                 = 1792,
        TAG_CONE                    = 1793,
        TAG_BARRAGE                 = 1794,
        TAG_REAVE                   = 1795,
    };

    // Two of a kind in one pull take turns: the n-th starts its clock n halves of the period later.
    constexpr std::uint32_t Stagger(std::uint32_t firstMs, std::uint32_t everyMs, std::uint32_t index)
    {
        return firstMs + (index % 2) * (everyMs / 2);
    }

    // ---- Lava Surger: Surge ----
    constexpr float kSurgerWeight = 1.f;
    constexpr std::uint32_t kSurgeFirstMs = 6000;           // T2 (stock: 1 s)
    constexpr std::uint32_t kSurgeEveryMs = 15000;          // stock: every 12 to 15 s
    constexpr std::uint32_t kSurgeWarnMs = 3000;            // the mark and the lane
    constexpr std::uint32_t kSurgeRetryMs = 3000;           // nobody far enough, or no lane
    constexpr float kSurgeMinYd = 8.f;                      // nobody nearer than this is the farthest
    constexpr float kSurgeMaxYd = 60.f;
    constexpr float kSurgeWidthYd = 6.f;                    // T2
    constexpr float kSurgeOverrunYd = 4.f;                  // T2: the lane runs this far past the marked player
    constexpr float kSurgeSkipYd = 3.f;                     // T2: its own feet and its tank's reach never take it
    constexpr float kSurgeSpeed = 24.f;
    constexpr float kSurgePct = 30.f;                       // T2: the lane's hit, on a 3 s mark (section 7 #20 rule)
    constexpr float kSurgeKnockYd = 10.f;                   // the flight of 225963: 7.5 yd/s out, 12.5 up
    constexpr std::uint32_t kSurgeRunMaxMs = 4000;          // the longest lane (60 yd + overrun at 24 yd/s) and slack

    // ---- Molten Destroyer: Massive Tremor ----
    constexpr float kDestroyerWeight = 1.2f;                // stock health 45 against the Giant's 40
    constexpr std::uint32_t kTremorFirstMs = 10000;         // T2 (stock: 18 s)
    constexpr std::uint32_t kTremorEveryMs = 12000;         // stock
    constexpr std::uint32_t kTremorWarnMs = 3000;
    constexpr float kTremorRadius = 13.f;
    constexpr float kTremorPct = 50.f;                      // the tank too: he cannot step out
    constexpr std::uint32_t kTremorLockMs = 4000;

    // ---- Firewalker: Fire Blossom ----
    constexpr float kFirewalkerWeight = 1.f;
    constexpr std::uint32_t kBlossomFirstMs = 8000;         // stock
    constexpr std::uint32_t kBlossomEveryMs = 15000;        // stock
    constexpr std::uint32_t kBlossomMs = 6000;
    constexpr std::uint32_t kBlossomTickMs = 1000;
    constexpr std::uint32_t kBlossomTicks = kBlossomMs / kBlossomTickMs;
    constexpr std::uint32_t kBlossomRetryMs = 2000;
    constexpr float kBlossomStepPct = 2.f;                  // T2: tick n hits for n x this
    constexpr float kBlossomBreakYd = 30.f;
    constexpr float kBlossomPickYd = 28.f;                  // T2: a target must have yards left to run
    constexpr float kRunnerSpeed = 7.f;                     // a player on foot, yd/s

    // The n-th tick (1 to 6) of one channel: each harder than the last. The sixth is the registry's, at the end.
    constexpr float BlossomPct(std::uint32_t tick)
    {
        return kBlossomStepPct * float(std::min(tick, kBlossomTicks));
    }

    // What a target takes of the row if the channel ends at tick `last` (the sum of ticks 1 to last).
    constexpr float BlossomTaken(std::uint32_t last)
    {
        float sum = 0.f;
        for (std::uint32_t tick = 1; tick <= std::min(last, kBlossomTicks); ++tick)
            sum += BlossomPct(tick);
        return sum;
    }

    // Broken at 30 yd (2D, from the Firewalker).
    constexpr bool BlossomBroken(float yards)
    {
        return yards >= kBlossomBreakYd;
    }

    // The channel has ended before its time (no kit code does that; a stray stop would): the Blossom ends with it.
    constexpr std::uint32_t kBlossomSlackMs = 250;
    constexpr bool BlossomCutShort(bool channels, std::uint32_t channelMs)
    {
        return !channels && channelMs + kBlossomSlackMs < kBlossomMs;
    }

    // The first tick (1 to 6) that finds a target who runs straight away from `startYd` out of reach; 0: never.
    constexpr std::uint32_t BlossomBreaksAt(float startYd, float speed)
    {
        for (std::uint32_t tick = 1; tick <= kBlossomTicks; ++tick)
            if (BlossomBroken(startYd + speed * float(tick * kBlossomTickMs) / 1000.f))
                return tick;
        return 0;
    }

    // ---- Flameguard: Cone of Fire ----
    constexpr float kFlameguardWeight = 1.f;
    constexpr std::uint32_t kConeFirstMs = 12000;           // stock
    constexpr std::uint32_t kConeEveryMs = 10000;           // stock
    constexpr std::uint32_t kConeWarnMs = 2000;
    constexpr std::uint32_t kConeHoldMs = kConeWarnMs + 250;    // it stands turned this long, no longer
    constexpr float kConeArcDeg = 60.f;                     // T2
    constexpr float kConeYd = 20.f;
    constexpr float kConePct = 50.f;
    constexpr std::uint32_t kConeRetryMs = 2000;

    // ---- Lava Elemental: Pyroclast Barrage ----
    constexpr float kElementalWeight = 1.f;
    constexpr std::uint32_t kBarrageFirstMs = 6000;         // T2
    constexpr std::uint32_t kBarrageEveryMs = 12000;        // T2
    constexpr std::uint32_t kBarrageWarnMs = 2000;
    constexpr float kBarrageRadius = 5.f;
    constexpr float kBarragePct = 40.f;
    constexpr std::uint32_t kBarragePerK = 5;               // 1 per 5 players
    constexpr float kBarrageYd = 40.f;

    // The circles of one volley: 2 at 10 players, 4 at 20, 8 at 40.
    constexpr std::uint32_t BarrageTargets(std::uint32_t held)
    {
        return DungeonKit::RaidCount::Targets(held, kBarragePerK);
    }

    // ---- Lava Reaver: Reave, Molten Strike ----
    constexpr float kReaverWeight = 1.5f;                   // alive long enough for a trade (the report's section 5)
    constexpr std::uint32_t kReaveFirstMs = 3000;           // T2
    constexpr std::uint32_t kReaveEveryMs = 5000;           // T2
    constexpr std::uint32_t kReaveWarnMs = 2000;
    constexpr float kReaveArcDeg = 180.f;
    constexpr float kReaveYd = 10.f;                        // T2
    constexpr float kReavePct = 50.f;                       // section 7 #20 A
    constexpr float kReavePctHeroic = 60.f;
    constexpr std::uint32_t kStrikeMs = 15000;              // T2: the stacks last this long after the last Reave
    constexpr std::uint32_t kStrikeMaxStacks = 5;           // T2
    constexpr std::uint32_t kStrikeSwapStacks = 3;          // the tanks trade here
    constexpr std::uint32_t kStrikeHundredths = 100;        // T2: 1% of the tank row a second a stack

    constexpr float ReavePct(bool heroic)
    {
        return heroic ? kReavePctHeroic : kReavePct;
    }

    // The stacks on its tank after `reaves` Reaves with no swap.
    constexpr std::uint32_t StrikeStacks(std::uint32_t reaves)
    {
        return std::min(reaves, kStrikeMaxStacks);
    }

    // The ms from the pull to the Reave that gives the third stack (a Reave lands kReaveWarnMs after its start).
    constexpr std::uint32_t FirstSwapMs()
    {
        return kReaveFirstMs + (kStrikeSwapStacks - 1) * kReaveEveryMs + kReaveWarnMs;
    }
}

#endif

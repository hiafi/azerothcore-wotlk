/*
 * mod-dungeon-bosses, Molten Core: the pure rules and numbers of trash kit A (T1; HANDOFF 3.12, 3.13; the Approach
 * tables of docs/dungeons/molten-core-lucifron-rework.md and molten-core-magmadar-rework.md). No engine header:
 * tests/mcore_trash_a_test.cpp includes it as it is. The designs fix the kinds and their cadence, not every percent: a
 * number marked "T1" is this package's default (STAGE-T1-REPORT, designer questions).
 *
 * Heroic is the same (section 10 #3): the frame raises the health, the numbers here hold on both difficulties.
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_KITS_A_LOGIC_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_TRASH_KITS_A_LOGIC_H

#include "DungeonKitRaidCount.h"
#include "MoltenCoreRework.h"
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace McTrashA
{
    using namespace MoltenCoreRework;

    // apps/dbc-tools source/npcs/molten_core/trash_a.py (lib/test_mcore_trash_a.py pins every pair).
    enum Spells : std::uint32_t
    {
        SPELL_FISTS_BAR             = 225880,
        SPELL_FISTS_SHARE           = 225881,
        SPELL_KNOCK_AWAY            = 225882,
        SPELL_SOUL_BURN             = 225883,
        SPELL_SPAWN_RISE            = 225884,
        SPELL_FIREBALL              = 225885,
        SPELL_PATH_MARK             = 225886,
        SPELL_PATH_BURN             = 225887,
        SPELL_PATH_LOOK             = 225888,
        SPELL_NOVA_BAR              = 225889,
        SPELL_NOVA_HIT              = 225890,
        SPELL_SERRATED_BITE         = 225891,
        SPELL_HOUND_RISE            = 225892,
        SPELL_KINDLING_MARK         = 225893,
        SPELL_KINDLING_BURN         = 225894,
        SPELL_BREATH_BAR            = 225895,
        SPELL_BREATH_HIT            = 225896,
        SPELL_BREATH_TANK           = 225897,
        SPELL_DETONATE_HIT          = 225898,
        SPELL_DETONATE_LOOK         = 225899,
    };

    constexpr std::uint32_t kStockViciousBite = 19319;      // weapon damage, kept as it is

    enum Creatures : std::uint32_t
    {
        NPC_LAVA_SPAWN              = 302385,
    };

    enum Tags : std::uint32_t
    {
        TAG_FISTS                   = 1780,
        TAG_PATH_FLEE               = 1781,
        TAG_PATH_BURN               = 1782,
        TAG_KINDLING_MARK           = 1783,
        TAG_KINDLING_POOL           = 1784,
        TAG_BREATH                  = 1785,
    };

    // Two of a kind in one pull take turns: the n-th starts its clock n halves of the period later.
    constexpr std::uint32_t Stagger(std::uint32_t firstMs, std::uint32_t everyMs, std::uint32_t index)
    {
        return firstMs + (index % 2) * (everyMs / 2);
    }

    // ---- Molten Giant: Meteor Fists, Knock Away ----
    constexpr float kGiantWeight = 1.f;
    constexpr std::uint32_t kFistsFirstMs = 6000;           // T1
    constexpr std::uint32_t kFistsEveryMs = 16000;          // T1
    constexpr std::uint32_t kFistsWarnMs = 4000;
    constexpr float kFistsRadius = 10.f;
    constexpr float kFistsPctPerPlayer = 10.f;              // T1: the whole hit, per player of the raid
    constexpr std::uint32_t kFistsPerK = 4;                 // T1: helpers beside the tank, 1 per 4 players
    constexpr std::uint32_t kKnockFirstMs = 14000;          // between two fists (stock: every 12 to 16 s)
    constexpr std::uint32_t kKnockEveryMs = 16000;
    constexpr std::uint32_t kKnockRetryMs = 2000;
    constexpr float kKnockYards = 10.f;                     // the flight of 225882: 7.5 yd/s out, 12.5 up

    // The whole hit: 200% of the reference row at 20 players, whoever stands in it.
    constexpr float FistsTotalPct(std::uint32_t held)
    {
        return kFistsPctPerPlayer * float(DungeonKit::RaidCount::Clamp(held));
    }

    // The tank and his helpers: 6 at 20 players, a third of the row each.
    constexpr std::uint32_t FistsBodies(std::uint32_t held)
    {
        return 1 + DungeonKit::RaidCount::Targets(held, kFistsPerK);
    }

    // ---- Firelord: Lava Spawn, Soul Burn ----
    constexpr float kFirelordWeight = 1.f;
    constexpr std::uint32_t kSpawnFirstMs = 5000;           // T1
    constexpr std::uint32_t kSpawnEveryMs = 15000;
    constexpr std::uint32_t kSplitMs = 15000;               // a Spawn alive this long becomes two
    constexpr std::uint32_t kSpawnCap = 16;                 // stock: no more rise and none splits at 16
    constexpr std::uint32_t kSpawnHealthPerPlayer = 2500;   // T1: two seconds of the raid
    constexpr std::uint32_t kSpawnHealthPerPlayerHeroic = 3125;
    constexpr std::uint32_t kFireballFirstMs = 3000;        // T1
    constexpr std::uint32_t kFireballEveryMs = 6000;        // T1
    constexpr float kFireballYards = 40.f;
    constexpr std::uint32_t kSoulBurnFirstMs = 8000;        // T1
    constexpr std::uint32_t kSoulBurnEveryMs = 10000;
    constexpr float kSoulBurnYards = 60.f;

    constexpr std::uint32_t SpawnHealth(bool heroic)
    {
        return heroic ? kSpawnHealthPerPlayerHeroic : kSpawnHealthPerPlayer;
    }

    // One more Spawn may rise (a Firelord's, or the second half of a split).
    constexpr bool SpawnFits(std::size_t living)
    {
        return living < kSpawnCap;
    }

    // ---- Lava Annihilator: Molten Path ----
    constexpr float kAnnihilatorWeight = 1.f;
    constexpr std::uint32_t kPathFirstMs = 8000;            // T1
    constexpr std::uint32_t kPathEveryMs = 20000;           // T1
    constexpr std::uint32_t kPathMs = 8000;
    constexpr float kPathSpeed = 4.5f;                      // T1: it walks; a player runs 7
    constexpr float kPathPickYards = 60.f;
    constexpr float kPathStepYd = 3.f;                      // T1: a patch every 3 yd it has walked
    constexpr float kPathRadius = 3.f;                      // T1
    constexpr float kPathPct = 15.f;                        // T1: a second
    constexpr std::uint32_t kPathLifeMs = 12000;            // T1

    // ---- Flame Imp: Nova chorus ----
    constexpr float kImpWeight = 0.15f;                     // ten of them to a Firelord's one: 60% of pull 8
    constexpr std::uint32_t kStockImps = 10;                // what stands in the room
    constexpr std::uint32_t kImpsPerPlayer = 2;             // section 7 #9 A
    constexpr std::uint32_t kImpsMax = 40;
    constexpr std::uint32_t kChorusEveryMs = 8000;
    constexpr std::uint32_t kChorusCastMs = 1500;           // T1
    constexpr float kChorusFullPct = 30.f;                  // T1: the whole swarm alive
    constexpr float kChorusYards = 60.f;

    constexpr std::uint32_t SwarmSize(std::uint32_t held)
    {
        return std::min(kImpsMax, kImpsPerPlayer * DungeonKit::RaidCount::Clamp(held));
    }

    // The hit on everyone: the living share of the swarm, so it means the same at every raid size.
    constexpr float ChorusPct(std::size_t alive, std::uint32_t swarm)
    {
        return swarm ? kChorusFullPct * float(std::min<std::size_t>(alive, swarm)) / float(swarm) : 0.f;
    }

    // A swarm swings as ten stock imps do, however many it is.
    constexpr float SwarmMelee(std::uint32_t swarm)
    {
        return swarm > kStockImps ? float(kStockImps) / float(swarm) : 1.f;
    }

    // The chorus runs on the pack's clock, so imps that rise late are in time. Beat n lands at n x 8 s.
    constexpr std::uint32_t ChorusBeat(std::uint32_t fightMs)
    {
        return fightMs / kChorusEveryMs;
    }

    constexpr bool ChorusWindsUp(std::uint32_t fightMs)
    {
        return fightMs % kChorusEveryMs >= kChorusEveryMs - kChorusCastMs;
    }

    // ---- Core Hound: the pack dies together ----
    constexpr float kHoundWeight = 0.3f;                    // five of them to an Ancient's 1.2: 56% of pull 12
    constexpr std::uint32_t kStockHounds = 5;
    constexpr std::uint32_t kHoundsPerK = 4;                // 1 per 4 players
    constexpr std::uint32_t kHoundsMax = 8;                 // the bots' kill together rule holds eight
    constexpr std::uint32_t kHoundWindowMs = 10000;
    constexpr float kHoundRisePct = 100.f;                  // stock: full health
    constexpr std::uint32_t kBiteFirstMs = 3000;            // stock
    constexpr std::uint32_t kBiteEveryMs = 5500;            // stock: 5 to 6 s

    // The five that stand there are the least: nobody is sent away from a small raid.
    constexpr std::uint32_t HoundPack(std::uint32_t held)
    {
        return std::clamp(DungeonKit::RaidCount::Targets(held, kHoundsPerK), kStockHounds, kHoundsMax);
    }

    enum class HoundVerdict : std::uint8_t
    {
        Wait,
        AllDead,        // every hound of the pack is down: they stay down
        Rise,           // 10 s after the first fall one still stood: the fallen stand up
    };

    // The pack's one clock: it starts with the first fall and starts over when the fallen have risen.
    class HoundWindow
    {
    public:
        HoundVerdict Step(std::uint32_t diffMs, std::size_t hounds, std::size_t fallen)
        {
            if (!fallen)
            {
                _ms = 0;
                return HoundVerdict::Wait;
            }
            if (fallen >= hounds)
                return HoundVerdict::AllDead;
            _ms += diffMs;
            if (_ms < kHoundWindowMs)
                return HoundVerdict::Wait;
            _ms = 0;
            return HoundVerdict::Rise;
        }

        std::uint32_t Ms() const { return _ms; }
        void Reset() { _ms = 0; }

    private:
        std::uint32_t _ms = 0;
    };

    // ---- Ancient Core Hound: Kindling, Lava Breath ----
    constexpr float kAncientWeight = 1.2f;
    constexpr std::uint32_t kKindlingFirstMs = 3000;        // T1
    constexpr std::uint32_t kKindlingEveryMs = 15000;
    constexpr std::uint32_t kKindlingMarkMs = 4000;
    constexpr float kPoolRadius = 4.f;
    constexpr float kPoolPct = 25.f;                        // a second
    constexpr std::uint32_t kPoolLifeMs = 0;                // until a breath takes it, or the dog dies
    constexpr std::uint32_t kBreathFirstMs = 12000;         // T1: the pool of the same loop has lain 5 s
    constexpr std::uint32_t kBreathEveryMs = 15000;         // T1
    constexpr std::uint32_t kBreathWarnMs = 3000;         // 60% wants 3 s (section 10 #20)
    constexpr float kBreathDeg = 54.f;
    constexpr float kBreathYards = 35.f;
    constexpr float kBreathPct = 60.f;
    constexpr float kDetonatePct = 4.f;                     // a pool, to the whole raid
    constexpr float kDetonateYards = 100.f;
    constexpr std::uint32_t kViciousFirstMs = 4000;         // stock
    constexpr std::uint32_t kViciousEveryMs = 6000;         // stock

    // A pool the breath touches: its circle reaches into the cone from `x`, `y` along `facing` (radians).
    inline bool BreathTouches(float x, float y, float facing, float poolX, float poolY, float poolRadius)
    {
        float const dx = poolX - x;
        float const dy = poolY - y;
        float const dist = std::hypot(dx, dy);
        if (dist <= poolRadius)
            return true;
        if (dist - poolRadius > kBreathYards)
            return false;
        float constexpr kPi = 3.14159265f;
        float const off = std::fabs(std::remainder(std::atan2(dy, dx) - facing, 2.f * kPi));
        float const half = kBreathDeg * kPi / 360.f;
        if (off <= half)
            return true;
        // Beside it: how far the center is from the cone's near edge.
        float const past = off - half;
        return past < kPi / 2.f && dist * std::sin(past) <= poolRadius;
    }
}

#endif

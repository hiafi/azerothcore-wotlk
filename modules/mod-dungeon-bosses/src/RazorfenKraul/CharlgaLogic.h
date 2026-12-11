/*
 * mod-dungeon-bosses, Razorfen Kraul D8: Charlga Razorflank (4421), the pure, host-testable part (no engine headers).
 * The spell ids of kSpellsCharlga (220730-220789), the pool and stain creatures (301891, 301892), the registry tags
 * (drill rows 9 and 10, block 830-849; the numbers are G1's in BM MechanicDrill.h kRfkTagCh*), the bar ids, the texts,
 * the tuning (`namespace Tune`, rule 24) and the rules tests/razorfen_kraul_charlga_test.cpp pins: the pools per wave,
 * the Swollen cap and multipliers, the stack price on Chain Bolt and Purity, the Chain Bolt jump count, the burn, the
 * Renew ticks, the pool ring and its floor (rules 82, 88) and the heroic ladder.
 *
 * Build spec: docs/dungeons/razorfen-kraul-rework.md "Charlga Razorflank" (S:974-1171), rulings 27-30; HANDOFF s3.5 D8
 * and its kick table (Chain Bolt the one kick; Purity, Stir the Blood and the drink must land), s3.6, s3.8, s3.9 rows 9
 * and 10, s7 #7, #8, #20, #31, #32, #35. Health is RazorfenKraulRework.h Health::kCharlga (never restated here). The
 * hard mode's numbers are CharlgaHardModeLogic.h (D8H). Mirrored stock code (AGENTS.md credit rule): none (the stock
 * unit ran SmartAI 4421 rows 0-7, dropped by the S0 rev; Chain Bolt 8292, Purity 8361 and Renew 6077 are copies in the
 * slice, rule 84).
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_LOGIC_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_CHARLGA_LOGIC_H

#include "RazorfenKraulRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace RazorfenKraulCharlga
{
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    // Every spell of this WP sits in this slice (RazorfenKraulRework.h; ids.yaml reservation `razorfen_kraul`).
    inline constexpr RazorfenKraulRework::IdSlice kSpellSlice = RazorfenKraulRework::kSpellsCharlga;
    inline constexpr std::uint32_t kSlot = RazorfenKraulRework::BOSS_CHARLGA;

    // Declared in apps/dbc-tools source/npcs/razorfen_kraul/charlga_razorflank.py (same ids;
    // lib/test_razorfen_kraul_charlga.py pins each name to its offset).
    enum CharlgaSpells : std::uint32_t
    {
        SPELL_CHAIN_BOLT        = kSpellSlice.first + 0,    // the 2.5 s bar at a player (Nature, kickable, SV 36)
        SPELL_CHAIN_BOLT_HIT    = kSpellSlice.first + 1,    // its landing on the target (script hit, Nature)
        SPELL_CHAIN_BOLT_JUMP   = kSpellSlice.first + 2,    // a jump within 8 yd of the target: resolve copy (Nature)
        SPELL_PURITY            = kSpellSlice.first + 3,    // the 3 s bar (Holy, must land)
        SPELL_PURITY_HIT        = kSpellSlice.first + 4,    // a drinker's 6 yd flare on another player: resolve copy
        SPELL_PURITY_BURN       = kSpellSlice.first + 5,    // the drinker's price, the stack extra (script, SV 11117)
        SPELL_DRINK             = kSpellSlice.first + 6,    // her 2 s drink at a pool (Physical, must land, SV 147)
        SPELL_SWOLLEN           = kSpellSlice.first + 7,    // her stacks: damage and size (SV 860)
        SPELL_RENEW             = kSpellSlice.first + 8,    // each drink: a heal over 10 s (Magic, the purge reward)
        SPELL_BOAR_GODS_BLOOD   = kSpellSlice.first + 9,    // a player's stacks: damage and healing (SV 15286)
        SPELL_BLOOD_BURN        = kSpellSlice.first + 10,   // every 3 s per stack (script hit, Fire)
        SPELL_THIRST            = kSpellSlice.first + 11,   // her walk to a pool (the slow window for the bots)
        SPELL_STAIN_HIT         = kSpellSlice.first + 12,   // heroic: a stain's tick: resolve copy (Nature)
        SPELL_STIR              = kSpellSlice.first + 13,   // heroic: the 2 s bar (Physical, must land)
        SPELL_STIR_HIT          = kSpellSlice.first + 14,   // heroic: a stain's splash: resolve copy (Nature)
        SPELL_SPLASH_LOOK       = kSpellSlice.first + 15,   // heroic: the splash on a stain's stalker (SV 15253)
        // kSpellSlice.first + 16 .. kSpellSlice.last (220746-220789): spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 16;
    static_assert(kSpellSlice.Contains(SPELL_CHAIN_BOLT) && kSpellSlice.Contains(SPELL_SPLASH_LOOK),
        "Charlga's spells sit in the slice");
    static_assert(kSpellsUsed == SPELL_SPLASH_LOOK - SPELL_CHAIN_BOLT + 1, "kSpellsUsed counts the enum");

    // The pool (the blood quad, rising) and the stain's stalker (RazorfenKraulRework.h; DT charlga_razorflank.py).
    // 301893 is spare.
    inline constexpr std::uint32_t NPC_POOL = RazorfenKraulRework::NPC_BLOOD_POOL;
    inline constexpr std::uint32_t NPC_STAIN = RazorfenKraulRework::NPC_STAIN_STALKER;
    static_assert(NPC_POOL == 301891 && NPC_STAIN == 301892, "D8's creature ids");

    // The encounter's stage number (CharlgaFight.h Stage): 0 on normal, heroic and a plain pull; the hard mode's
    // stages 1 to 3 are D8H's (CharlgaHardModeLogic.h).
    inline constexpr std::uint32_t kStagePlain = 0;

    // Registry tags: drill rows 9 and 10, block 830-849 (HANDOFF s3.9, W7). The numbers are G1's (BM MechanicDrill.h,
    // kRfkTagCh*): the live fight posts the same number for the same mechanic (rule 29). 832 is the drill's own judge
    // (a live kick is read from the log lines). 833 is posted live only by a tainted pool (D8H's stages 1 and 2
    // through AddPool, CharlgaFight.h). 834, 835, 836 and 841 are D8's own (no drill row). 837-839 and 844-849 are
    // left to D8H.
    enum CharlgaTags : std::uint32_t
    {
        TAG_POOL            = 830,  // a pool's held Soak (both)
        TAG_PURITY          = 831,  // Purity, 6 yd on each drinker (normal)
        TAG_BOLT_KICK       = 832,  // drill only: a Chain Bolt nobody kicked
        TAG_HUMAN_POOL      = 833,  // a tainted pool's held Soak: humans only, bots keep out (hard mode)
        TAG_BOLT_SPREAD     = 834,  // the 8 yd Spread on the Chain Bolt's target while it casts (no damage)
        TAG_BOLT_JUMP       = 835,  // a Chain Bolt jump's hit (both)
        TAG_PARK            = 836,  // heroic: the tank leads her out of a stain (tank only, no telegraph)
        TAG_STAIN           = 840,  // heroic: a stain and its ticks
        TAG_STAIN_FLARE     = 841,  // heroic: a stain a Purity flare set off
        TAG_STIR            = 842,  // heroic: Stir the Blood, 5 yd on every stain
        TAG_PURITY_H        = 843,  // heroic: Purity, 6 yd on each drinker
    };

    struct DrillTag
    {
        std::uint32_t tag;
        char const* drillName;
        bool live;          // a live fight posts it (rule 29)
    };
    // Named kCharlgaDrillTags, apart from the boss headers' kDrillTags arrays (RazorfenKraulRework.h: kDrillTagBlock).
    inline constexpr std::array<DrillTag, 7> kCharlgaDrillTags{ {
        { TAG_POOL, "kRfkTagChPool", true },
        { TAG_PURITY, "kRfkTagChPurity", true },
        { TAG_BOLT_KICK, "kRfkTagChBolt", false },
        { TAG_HUMAN_POOL, "kRfkTagChHumanPool", true },
        { TAG_STAIN, "kRfkTagChStain", true },
        { TAG_STIR, "kRfkTagChStir", true },
        { TAG_PURITY_H, "kRfkTagChPurityH", true },
    } };

    // The kit latch's bar ids (DungeonKit::BarLatch, rule 86).
    enum CharlgaBars : std::uint32_t
    {
        BAR_CHAIN_BOLT  = 1,
        BAR_PURITY      = 2,
        BAR_DRINK       = 3,
        BAR_STIR        = 4,
    };

    // creature_text 4421: the stock rows, kept (rev_charlga_razorflank_razorfen_kraul.sql deletes group 2's second
    // line, a copy of group 3's, so Talk(2) is always the Purity yell). DT charlga_razorflank.py STOCK_TEXTS lists
    // them.
    enum CharlgaTexts : std::uint8_t
    {
        TEXT_AGGRO      = 0,    // yell: "Troublesome whelps. I'll teach you to interfere!"
        TEXT_KILL       = 1,    // yell: "Who's next?"
        TEXT_PURITY     = 2,    // yell: "You outsiders will pay for encroaching on our land!"
        TEXT_DRINK      = 3,    // yell: "Bah! My power rules here!" (every drink and her death)
        TEXT_ALLIES     = 4,    // yell: "Our new allies will avenge us!" (D8H's hard mode opener)
    };
    inline constexpr std::uint8_t TEXT_DEATH = TEXT_DRINK;

    // `.dbtest kraul charlga <mechanic>` (DoAction) and the test reads (GetData) of the boss AI.
    enum CharlgaActions : std::int32_t
    {
        ACTION_TEST_POOL    = 1,    // a pool wave now
        ACTION_TEST_BOLT    = 2,    // a Chain Bolt now
        ACTION_TEST_PURITY  = 3,    // Purity now (needs a drinker)
        ACTION_TEST_STIR    = 4,    // heroic: Stir the Blood now (needs a stain)
        ACTION_TEST_SEEK    = 5,    // she walks to the nearest standing pool now
    };

    enum CharlgaData : std::uint32_t
    {
        DATA_TEST_ENGAGED       = 1,
        DATA_TEST_POOLS_RISEN   = 2,
        DATA_TEST_POOLS_LIVE    = 3,
        DATA_TEST_SWOLLEN       = 4,
        DATA_TEST_PLAYER_DRINKS = 5,
        DATA_TEST_BOSS_DRINKS   = 6,
        DATA_TEST_KICKED        = 7,
        DATA_TEST_STAINS        = 8,
        DATA_TEST_FALLEN        = 9,
    };

    // D8's tuning (rule 24): one line each, `NH<...> kName{ normal, heroic }`. Damage is a percent of the reference row
    // (RazorfenKraulRework.h: 27 for normal, the 47h:60 pin for heroic), the tank row on the tank (rule 17).
    namespace Tune
    {
        // Blood of Agamaggan: a pool every 15 s from 10 s, one at a time, two from 50%. It rises over 3 s (the quad at
        // 0.3 of its size growing to full) 20 to 35 yd from her on the hall floor; a player drinks by standing in it
        // for 3 s (the dwell starts when it stands), she by walking there at 5 yd/s and a 2 s drink.
        inline constexpr std::uint32_t kPoolFirstMs = 10000;
        inline constexpr std::uint32_t kPoolEveryMs = 15000;
        inline constexpr std::uint32_t kPoolRiseMs = 3000;
        inline constexpr std::uint32_t kPoolRiseStepMs = 250;
        inline constexpr float kPoolRiseFrom = 0.3f;            // the quad's scale at the bubble, of its full size
        inline constexpr float kPoolRadiusYd = 3.f;
        inline constexpr float kPoolMinYd = 20.f;
        inline constexpr float kPoolMaxYd = 35.f;
        inline constexpr float kPoolRingStepYd = 5.f;
        inline constexpr std::uint32_t kPoolBearings = 16;
        // Pools and stains keep apart by the CleanSpot margin (3 yd) between their edges: 9 yd center to center.
        inline constexpr std::uint32_t kPoolsOneAtATime = 1;
        inline constexpr std::uint32_t kPoolsFromHalf = 2;
        inline constexpr float kTwoPoolsAtPct = 50.f;
        inline constexpr std::uint32_t kPoolDwellMs = 3000;
        // A safety cap on standing pools (registry cap 256, RB-57): a wave past it raises nothing (logged). The spec
        // has none: 11 pools in 105 s, every one drunk within about 10 s.
        inline constexpr std::uint32_t kMaxPools = 8;

        // Her walk (S0's Walker, H3): 5 yd/s, slows count (immunity 1978 drops the snare, s7 #8 A).
        inline constexpr float kWalkSpeed = 5.f;
        inline constexpr float kWalkReachYd = 2.f;
        inline constexpr std::uint32_t kWalkStuckMs = 6000;     // a Chain Bolt and a Purity back to back is 5.5 s
        inline constexpr std::uint32_t kDrinkCastMs = 2000;
        static_assert(kDrinkCastMs >= RazorfenKraulRework::kWarnFloorMs, "the drink meets the warning floor");

        // Swollen (her drink): +10% damage and size a stack for the fight, one more Chain Bolt jump every 2 stacks;
        // capped at 5 on normal, no cap on heroic (0). Renew 5% / 8% of her maximum health over 10 s, a tick every 2 s.
        inline constexpr NH<std::uint32_t> kSwollenCap{ 5, 0 };
        inline constexpr float kSwollenDamagePct = 10.f;
        inline constexpr std::uint32_t kSwollenPerJump = 2;
        inline constexpr NH<float> kRenewPct{ 5.f, 8.f };
        inline constexpr std::uint32_t kRenewMs = 10000;
        inline constexpr std::uint32_t kRenewTickMs = 2000;

        // Boar God's Blood (a player's drink): +10% damage and healing a stack for the fight; the blood burns 1.5% /
        // 2.5% a stack every 3 s; Chain Bolt and Purity hit a player 25% harder a stack.
        inline constexpr float kBloodPowerPct = 10.f;
        inline constexpr NH<float> kBurnPct{ 1.5f, 2.5f };
        inline constexpr std::uint32_t kBurnEveryMs = 3000;
        inline constexpr float kStackHitPct = 25.f;

        // Chain Bolt: a 2.5 s bar at the player nearest a standing pool (else a random player, the tank included),
        // every 10 s from 6 s; 20% / 40% to the target, then up to 2 jumps (more with Swollen) to the nearest players
        // within 8 yd of it for 20% / 40% and Weakened. Kickable: the reward (priority 2; heroic 3).
        inline constexpr std::uint32_t kBoltCastMs = 2500;
        static_assert(kBoltCastMs >= RazorfenKraulRework::kWarnFloorMs, "Chain Bolt meets the warning floor");
        inline constexpr std::uint32_t kBoltFirstMs = 6000;
        inline constexpr std::uint32_t kBoltEveryMs = 10000;
        inline constexpr NH<float> kBoltPct{ 20.f, 40.f };
        inline constexpr NH<float> kJumpPct{ 20.f, 40.f };
        inline constexpr float kJumpYd = 8.f;
        inline constexpr std::uint32_t kBaseJumps = 2;
        inline constexpr NH<std::uint8_t> kKickPriority{ 2, 3 };

        // Purity: every 25 s from 20 s, a 3 s bar and the yell; a 6 yd flare on every drinker: others inside 30% / 60%
        // and Weakened; the drinker 5% / 8% a stack. With no drinker it waits 5 s and looks again.
        inline constexpr std::uint32_t kPurityFirstMs = 20000;
        inline constexpr std::uint32_t kPurityEveryMs = 25000;
        inline constexpr std::uint32_t kPurityCastMs = 3000;
        static_assert(kPurityCastMs >= RazorfenKraulRework::kWarnFloorMs, "Purity meets the warning floor");
        inline constexpr std::uint32_t kPurityRetryMs = 5000;
        inline constexpr float kPurityYd = 6.f;
        inline constexpr NH<float> kPurityPct{ 30.f, 60.f };
        inline constexpr NH<float> kPurityDrinkerPct{ 5.f, 8.f };

        // Heroic, Stained Ground: every drink leaves a 3 yd stain for the fight (players only, 20% a second, no
        // Weakened); Stir the Blood every 20 s from 15 s, a 2 s bar: a 5 yd splash on every stain, 50% and Weakened;
        // a Purity flare touching a stain splashes it at once (the same numbers).
        inline constexpr float kStainRadiusYd = 3.f;
        inline constexpr NH<float> kStainPct{ 0.f, 20.f };
        inline constexpr std::uint32_t kStainTickMs = 1000;
        inline constexpr std::uint32_t kStainArmMs = 1000;
        inline constexpr std::uint32_t kStirFirstMs = 15000;
        inline constexpr std::uint32_t kStirEveryMs = 20000;
        inline constexpr std::uint32_t kStirCastMs = 2000;
        static_assert(kStirCastMs >= RazorfenKraulRework::kWarnFloorMs, "Stir the Blood meets the warning floor");
        inline constexpr std::uint32_t kStirRetryMs = 5000;
        inline constexpr float kStirYd = 5.f;
        inline constexpr NH<float> kStirPct{ 0.f, 50.f };
        // A safety cap on stains (registry cap 256, RB-57): past it a drink leaves none (logged). 12 to 15 in a
        // heroic fight.
        inline constexpr std::uint32_t kMaxStains = 40;

        // The tank's park (rule 92): a 3 yd tank-only circle on a clean spot while she stands in a stain.
        inline constexpr float kParkYd = 3.f;
        inline constexpr float kParkSearchYd = 20.f;
        inline constexpr std::uint32_t kParkLifeMs = 8000;
        inline constexpr std::uint32_t kParkCheckMs = 500;
        inline constexpr float kZBandYd = 4.f;                  // "in" a pool or a stain within this height

        // The hard mode's fall (s7 #7 A): D8H calls Rise; if it never does, D8 rises her itself after this long.
        inline constexpr std::uint32_t kFallSafetyMs = 30000;

        inline constexpr std::uint32_t kBarRetryMs = 1000;
        inline constexpr std::uint32_t kKillLineCooldownMs = 5000;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hall floor (rules 82, 88): pools rise on the hall's floor, never on her platform, the ramp or a lower layer
    // ----------------------------------------------------------------------------------------------------------------

    // HANDOFF s3.8: the hall's floor runs about 68 to 74 yd high (the platform is 79, the layers under it 60.9 and
    // 45.8); the ramp climbs from its foot (2188.5, 1901.5) to the platform through x 2186-2196, y 1866-1902.
    inline constexpr float kHallFloorMinZ = 67.9f;
    inline constexpr float kHallFloorMaxZ = 74.5f;
    inline constexpr float kRampMinX = 2184.f;
    inline constexpr float kRampMaxX = 2200.f;
    inline constexpr float kRampMinY = 1855.f;
    inline constexpr float kRampMaxY = 1898.f;
    // The height the floor probe starts from (above the hall floor, under the platform's 79).
    inline constexpr float kFloorProbeZ = 76.f;
    inline constexpr float kFloorProbeDepth = 10.f;

    constexpr bool OnRamp(float x, float y)
    {
        return x >= kRampMinX && x <= kRampMaxX && y >= kRampMinY && y <= kRampMaxY;
    }

    // A pool or stain spot is on the hall's floor: inside the hall's box, in the floor band, off the ramp.
    inline bool PoolFloorOk(float x, float y, float z)
    {
        return RazorfenKraulRework::CharlgaHallRegion().Contains(Vec2{ x, y }, z) && z >= kHallFloorMinZ
            && z <= kHallFloorMaxZ && !OnRamp(x, y);
    }

    // The candidate spots of a wave around `center`: rings every kPoolRingStepYd from kPoolMinYd to kPoolMaxYd, each
    // of kPoolBearings bearings starting at `startRad` (the caller's random turn). The caller keeps the clean ones on
    // the floor and picks one at random (uniform, rule 27).
    inline std::vector<Vec2> PoolRing(Vec2 center, float startRad)
    {
        std::vector<Vec2> out;
        float constexpr kTwoPi = 6.2831853f;
        for (float r = Tune::kPoolMinYd; r <= Tune::kPoolMaxYd + 1e-3f; r += Tune::kPoolRingStepYd)
            for (std::uint32_t i = 0; i < Tune::kPoolBearings; ++i)
            {
                float const a = startRad + kTwoPi * float(i) / float(Tune::kPoolBearings);
                out.push_back({ center.x + r * std::cos(a), center.y + r * std::sin(a) });
            }
        return out;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rules
    // ----------------------------------------------------------------------------------------------------------------

    // The next beat: `period` after the last one, never sooner than half a period from now (RB-17).
    constexpr std::uint32_t NextDue(std::uint32_t due, std::uint32_t period, std::uint32_t now)
    {
        return std::max(due + period, now + period / 2);
    }

    // How many pools a wave raises (one at a time, two from 50%).
    constexpr std::uint32_t PoolsPerWave(float healthPct)
    {
        return healthPct <= Tune::kTwoPoolsAtPct ? Tune::kPoolsFromHalf : Tune::kPoolsOneAtATime;
    }

    // Her damage multiplier at `swollen` stacks (Chain Bolt and Purity; the aura carries her melee).
    constexpr float SwollenMult(std::uint32_t swollen)
    {
        return 1.f + Tune::kSwollenDamagePct * float(swollen) / 100.f;
    }

    // A player's price for `stacks` of Boar God's Blood on Chain Bolt and Purity.
    constexpr float StackHitMult(std::uint32_t stacks)
    {
        return 1.f + Tune::kStackHitPct * float(stacks) / 100.f;
    }

    // Chain Bolt's jumps: 2, one more every 2 Swollen stacks.
    constexpr std::uint32_t BoltJumps(std::uint32_t swollen)
    {
        return Tune::kBaseJumps + swollen / Tune::kSwollenPerJump;
    }

    // The percents of one pull (CharlgaFight.h Numbers): D8's from Tune for the difficulty; the hard mode package
    // raises them at its engage (s3.7 "Numbers over heroic"). Every hit of D8 reads them.
    struct CharlgaNumbers
    {
        float boltPct = 0.f;            // Chain Bolt on its target
        float jumpPct = 0.f;            // each jump (and Weakened)
        float purityPct = 0.f;          // a flare on another player (and Weakened)
        float purityDrinkerPct = 0.f;   // the drinker, a stack
        float burnPct = 0.f;            // the blood's burn, a stack, every 3 s
        float renewPct = 0.f;           // her Renew, of her maximum health over 10 s
        float stainPct = 0.f;           // heroic: a stain's tick
        float stirPct = 0.f;            // heroic: a splash (and Weakened)
        std::uint32_t swollenCap = 0;   // 0: no cap
    };

    constexpr CharlgaNumbers NumbersFor(bool heroic)
    {
        CharlgaNumbers n;
        n.boltPct = Tune::kBoltPct(heroic);
        n.jumpPct = Tune::kJumpPct(heroic);
        n.purityPct = Tune::kPurityPct(heroic);
        n.purityDrinkerPct = Tune::kPurityDrinkerPct(heroic);
        n.burnPct = Tune::kBurnPct(heroic);
        n.renewPct = Tune::kRenewPct(heroic);
        n.stainPct = Tune::kStainPct(heroic);
        n.stirPct = Tune::kStirPct(heroic);
        n.swollenCap = Tune::kSwollenCap(heroic);
        return n;
    }

    // Her Swollen after `delta` more under `cap` (0: none; never below 0).
    constexpr std::uint32_t SwollenAfterCap(std::uint32_t cap, std::uint32_t now, std::int32_t delta)
    {
        std::int64_t const want = std::int64_t(now) + delta;
        std::uint32_t const floored = want < 0 ? 0u : std::uint32_t(want);
        return cap && floored > cap ? cap : floored;
    }

    // Chain Bolt on its target, and on a jump's player (percent of the reference row).
    constexpr float BoltPct(CharlgaNumbers const& n, std::uint32_t swollen, std::uint32_t targetStacks)
    {
        return n.boltPct * SwollenMult(swollen) * StackHitMult(targetStacks);
    }
    constexpr float JumpPct(CharlgaNumbers const& n, std::uint32_t swollen, std::uint32_t stacks)
    {
        return n.jumpPct * SwollenMult(swollen) * StackHitMult(stacks);
    }

    // Purity's flare on another player (the registry's base, then the hit player's stack extra), and the drinker's
    // own price.
    constexpr float PurityPct(CharlgaNumbers const& n, std::uint32_t swollen)
    {
        return n.purityPct * SwollenMult(swollen);
    }
    constexpr float PurityStackExtraPct(CharlgaNumbers const& n, std::uint32_t swollen, std::uint32_t stacks)
    {
        return PurityPct(n, swollen) * (StackHitMult(stacks) - 1.f);
    }
    constexpr float PurityDrinkerPct(CharlgaNumbers const& n, std::uint32_t swollen, std::uint32_t stacks)
    {
        return n.purityDrinkerPct * float(stacks) * SwollenMult(swollen);
    }

    // The blood's burn every 3 s on a player with `stacks`.
    constexpr float BurnPct(CharlgaNumbers const& n, std::uint32_t stacks)
    {
        return n.burnPct * float(stacks);
    }

    // Renew's tick (every 2 s for 10 s): its share of `renewPct` of her maximum health.
    constexpr std::uint32_t RenewTicks()
    {
        return Tune::kRenewMs / Tune::kRenewTickMs;
    }
    constexpr std::uint32_t RenewTickAmount(std::uint32_t maxHealth, float renewPct)
    {
        return std::uint32_t(double(maxHealth) * double(renewPct) / 100.0 / double(RenewTicks()));
    }

    // The heroic damage ladder (S "Heroic against normal": every value equal or higher).
    constexpr bool HeroicAtLeastNormal()
    {
        return Tune::kBoltPct.heroic >= Tune::kBoltPct.normal && Tune::kJumpPct.heroic >= Tune::kJumpPct.normal
            && Tune::kPurityPct.heroic >= Tune::kPurityPct.normal
            && Tune::kPurityDrinkerPct.heroic >= Tune::kPurityDrinkerPct.normal
            && Tune::kBurnPct.heroic >= Tune::kBurnPct.normal && Tune::kRenewPct.heroic >= Tune::kRenewPct.normal
            && Tune::kStainPct.heroic >= Tune::kStainPct.normal && Tune::kStirPct.heroic >= Tune::kStirPct.normal
            && Tune::kKickPriority.heroic >= Tune::kKickPriority.normal
            && (Tune::kSwollenCap.heroic == 0 || Tune::kSwollenCap.heroic >= Tune::kSwollenCap.normal);
    }
    static_assert(HeroicAtLeastNormal(), "heroic is at least normal on every value");

    // Normal's worst run from one failure (S "Checks": no chain to 100% from one failure): a player with no stacks
    // in a flare and caught by a Chain Bolt jump in the same beat, at the Swollen cap.
    constexpr float NormalWorstFromOneFailure()
    {
        return PurityPct(NumbersFor(false), Tune::kSwollenCap.normal)
            + JumpPct(NumbersFor(false), Tune::kSwollenCap.normal, 0);
    }
    static_assert(NormalWorstFromOneFailure() < 100.f, "no normal chain reaches 100% from one failure");
}

#endif

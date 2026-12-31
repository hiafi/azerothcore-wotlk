/*
 * mod-dungeon-bosses, Sunken Temple D7: Atal'alarion (8580), pure half (no engine headers;
 * tests/sunk_atalalarion_test.cpp). Build spec docs/dungeons/sunken-temple-rework.md S:1547-1818 (heroic S:1623, Build
 * spec S:1788), handoff section 3.5 D7 digest, 3.6, 3.8, 3.9 (G1 row 7), 3.11 and section 10. The engine half is
 * boss_atalalarion_rework.cpp; the hard mode package's hooks are AtalalarionFight.h.
 *
 *   Spells    the WP's ids, inside kSpellsAtalalarion (224240-224309), declared in apps/dbc-tools
 *             source/npcs/sunken_temple/atalalarion.py
 *   Tags      the WP's drill and registry tags, inside kDrillTagsAtalalarion (1540-1559): G1-TAGS-READY's numbers
 *   Tune      every percent and cadence (rule 24)
 *
 *   Creatures kCreaturesAtalalarion 302190-302194 (302190 the Chain Stalker)
 *   GOs       kGameObjectsAtalalarion 301623-301628 (301623 the Seal of the Atal'ai, the lit circle; the D7 rev)
 *
 * The fight (normal / heroic), a 20 s cycle from the pull:
 *   Chain of the Atal'ai  at 20 s of each cycle a chain falls from a statue into its seal (6 yd, kSeals). Normal: the
 *                 next statue round the ring (kStatueOrder) from the seal nearest him at the pull, the circle and the
 *                 statue's glow 8 s ahead. Heroic: the number order (kChainOrder), each statue once (chains at 20 to
 *                 120 s, then none), the glow 20 s ahead (the pull or the last chain), the circle 5 s ahead. The bots'
 *                 Park is registered with the glow (section 7 #18 A), held for each bar and armed again at its end
 *                 (ParkSegments). In the circle: Bound 6 s (held, stunned 2 s, 30% more damage taken), his roar 10% /
 *                 15% to everyone. Outside it: the lash 25% / 50% to everyone and Unbound (+10% damage a stack; normal
 *                 5 at most, heroic no cap).
 *   Fury (heroic) +2% damage for every whole second since the last bind (or the pull); a bind clears it. No cap by
 *                 design; a technical ceiling (RB-121) with a log line.
 *   Ground Tremor a 3 s bar at 6 s of each cycle: a 20 yd RunOut from him, 50% / 75% and a 2 s stun.
 *   Sweeping Slam a 2 s bar at 12 s: a 90 degree, 10 yd Frontal (the tank exempt), 40% / 50% + Weakened, thrown 20 yd
 *                 straight away from him; the tank takes 40% / 50% of the tank row and is always thrown. The bot tank
 *                 gets a Spot between him and the next seal for the bar.
 *   Let the Blood Flow  at 16 s: a 12 s bleed on 2 / 3 random players, the tank included: 5% / 6% every 2 s.
 *   Rule 148      normal: Unbound grows his melee, the roar and the bleed only (decision 59); heroic: Fury and Unbound
 *                 grow everything (BuffedPct, each a separate buff: the two multiply).
 */

#ifndef MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ATALALARION_LOGIC_H
#define MOD_DUNGEON_BOSSES_SUNKEN_TEMPLE_ATALALARION_LOGIC_H

#include "SunkenTempleRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <string>

namespace Atalalarion
{
    // Every spell of this WP sits in this slice (SunkenTempleRework.h; ids.yaml reservation `sunken_temple`).
    inline constexpr SunkenTempleRework::IdSlice kSpellSlice = SunkenTempleRework::kSpellsAtalalarion;
    inline constexpr SunkenTempleRework::IdSlice kTagBlock = SunkenTempleRework::kDrillTagsAtalalarion;
    inline constexpr SunkenTempleRework::IdSlice kCreatureSlice = SunkenTempleRework::kCreaturesAtalalarion;
    inline constexpr SunkenTempleRework::IdSlice kGameObjectSlice = SunkenTempleRework::kGameObjectsAtalalarion;
    inline constexpr std::uint32_t kSlot = SunkenTempleRework::SLOT_ATALALARION;
    inline constexpr std::uint32_t kEntry = SunkenTempleRework::NPC_ATALALARION;
    inline constexpr char kKey[] = "atal";                  // the log key and `.dbtest sunk atal`

    // D7: SPELL_<NAME> = kSpellSlice.first + n (source/npcs/sunken_temple/atalalarion.py declares the same ids).
    enum AtalalarionSpells : std::uint32_t
    {
        SPELL_CHAIN_BEAM        = kSpellSlice.first + 0,    // the chain: a Chain Stalker's channel (SV 12293)
        SPELL_BOUND             = kSpellSlice.first + 1,    // Bound on him: 6 s, 30% more damage taken (SV 1507)
        SPELL_ROAR              = kSpellSlice.first + 2,    // the bind's roar (resolve copy, Nature)
        SPELL_LASH              = kSpellSlice.first + 3,    // a missed chain's lash (resolve copy, Shadow)
        SPELL_UNBOUND           = kSpellSlice.first + 4,    // Unbound on him: one stack a missed chain (look, label)
        SPELL_FURY              = kSpellSlice.first + 5,    // heroic Fury on him: stacks = the percent (SV 870)
        SPELL_TREMOR_BAR        = kSpellSlice.first + 6,    // Ground Tremor's 3 s bar (not kickable; SV 94217)
        SPELL_TREMOR            = kSpellSlice.first + 7,    // the RunOut's hit (resolve copy, Physical)
        SPELL_TREMOR_STUN       = kSpellSlice.first + 8,    // the RunOut's rider: 2 s stun
        SPELL_SLAM_BAR          = kSpellSlice.first + 9,    // Sweeping Slam's 2 s bar (not kickable; SV 2717)
        SPELL_SLAM              = kSpellSlice.first + 10,   // the Frontal's hit (resolve copy, Physical)
        SPELL_SLAM_TANK         = kSpellSlice.first + 11,   // the tank's own hit (script amount, Physical)
        SPELL_BLEED             = kSpellSlice.first + 12,   // Let the Blood Flow: 12 s, every 2 s (script amount)
    };
    inline constexpr std::uint32_t kSpellsUsed = 13;
    static_assert(SPELL_BLEED <= kSpellSlice.last);
    static_assert(SPELL_CHAIN_BEAM + kSpellsUsed - 1 == SPELL_BLEED);

    enum AtalalarionCreatures : std::uint32_t
    {
        NPC_CHAIN_STALKER       = kCreatureSlice.first + 0, // the chain's two ends (kit helper, invisible)
    };
    static_assert(NPC_CHAIN_STALKER <= kCreatureSlice.last);

    enum AtalalarionGameObjects : std::uint32_t
    {
        GO_SEAL                 = kGameObjectSlice.first + 0,   // the lit seal circle (type 5, GODI 5812, the D7 rev)
    };
    static_assert(std::uint32_t(GO_SEAL) == std::uint32_t(SunkenTempleRework::GO_SEAL_LIGHT_FIRST));
    // The statue's glow on the rim: the stock small Atal'ai Light (V's AT_STATUE_GLOW_GO second pick; the big 148937
    // is the instance's lit-statue light and stays the instance's).
    inline constexpr std::uint32_t GO_STATUE_GLOW = SunkenTempleRework::GO_ATALAI_LIGHT_SMALL;

    // D7: TAG_<NAME> = kTagBlock.first + n. 1540-1545 are G1-TAGS-READY's numbers for the same mechanics; 1546-1549
    // are this WP's live-only ids (BarLatch ids and log tags, no registry mechanic).
    enum AtalalarionTags : std::uint32_t
    {
        TAG_SEAL_PARK           = kTagBlock.first + 0,      // 1540 the seal's Park circle (pct 0)            reported
        TAG_CHAIN_MISSED        = kTagBlock.first + 1,      // 1541 the lash, Unbound (RegistryHit)           live-only
        TAG_TREMOR              = kTagBlock.first + 2,      // 1542 Ground Tremor: RunOut 20 yd, 3 s          gated
        TAG_SLAM                = kTagBlock.first + 3,      // 1543 Sweeping Slam: 10 yd Frontal, 20 yd throw gated
        TAG_TANK_SPOT           = kTagBlock.first + 4,      // 1544 the tank's Spot toward the next seal      reported
        TAG_BLOOD               = kTagBlock.first + 5,      // 1545 the bleed, H Fury, the bind's roar        live-only
        TAG_BAR_TREMOR          = kTagBlock.first + 6,      // 1546 the bars (BarLatch ids)                   live-only
        TAG_BAR_SLAM            = kTagBlock.first + 7,      // 1547
        TAG_BOUND               = kTagBlock.first + 8,      // 1548 Bound (log)                               live-only
        TAG_SLAM_TANK           = kTagBlock.first + 9,      // 1549 the tank's Slam hit and throw (log)       live-only
    };
    static_assert(TAG_SLAM_TANK <= kTagBlock.last);

    // The texts (creature_text 8580). Groups 0 and 1 are stock (kept); 2-8 the D7 rev (atalalarion.py TEXTS); D7 owns
    // 0-9, the hard mode (D7H) takes 10 and up.
    enum AtalalarionTexts : std::uint8_t
    {
        YELL_AT_BANISHMENT      = 0,    // stock "My banishment is ended! Let the blood flow!" (the hard mode's)
        YELL_AT_AGGRO           = 1,    // stock "I'll feast on your bones!"
        EMOTE_AT_SEAL           = 2,    // "A statue above begins to glow. A chain is coming for %s!"
        YELL_AT_BOUND           = 3,    // "Chains! Always their chains!"
        YELL_AT_MISSED          = 4,    // "You cannot hold me!"
        EMOTE_AT_TREMOR         = 5,    // "%s raises his fists. Get away from him!"
        YELL_AT_BLOOD           = 6,    // "Let the blood flow!"
        YELL_AT_LAST_CHAIN      = 7,    // "The last one. Now nothing holds me." (heroic, the sixth chain)
        SAY_AT_DEATH            = 8,    // "They should have... thrown away the key."
    };
    inline constexpr std::uint8_t kFirstPackageTextGroup = 10;

    // Visuals (V's _visuals.py AT_*; the DT file wires them, the header keeps them for the tests).
    inline constexpr std::uint32_t AT_CHAIN = 12293;        // Spear Chain Beam
    inline constexpr std::uint32_t AT_BOUND = 1507;         // Shackle Undead's State
    inline constexpr std::uint32_t AT_ENRAGE = 870;
    inline constexpr std::uint32_t AT_GROUND_TREMOR = 94217;
    inline constexpr std::uint32_t AT_SWEEPING_SLAM = 2717;
    inline constexpr std::uint32_t AT_REND_MARK = 90554;    // the lasting red marker (SHIPPED_RED_STATE)
    inline constexpr std::uint32_t AT_SEAL_GODI = 5812;     // WarlockMountRitualCircle01, 13 yd flat
    // The Tremor's circle on the water: flat (not projected) red fill and outline, scale 1 = 1 yd of radius
    // (patch_bossmechanics_markers.py FLAT). The registry's own markers project onto the pit's floor, 0.83 yd under the
    // water, and show only where the ramp rises out of it (playtest 2026-12-30).
    inline constexpr std::uint32_t AT_FLAT_DISC = 91900;
    inline constexpr std::uint32_t AT_FLAT_RING = 91901;

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        using SunkenTempleRework::NH;

        inline constexpr std::uint32_t kWarnFloorMs = SunkenTempleRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = SunkenTempleRework::Health::kAtalalarion;
        inline constexpr float kFightRangeYd = 100.f;                       // the pit: every pick reaches it

        // The cycle (S:1595).
        inline constexpr std::uint32_t kCycleMs = 20000;
        inline constexpr std::uint32_t kTremorAtMs = 6000;                  // into each cycle
        inline constexpr std::uint32_t kSlamAtMs = 12000;
        inline constexpr std::uint32_t kBleedAtMs = 16000;
        inline constexpr std::uint32_t kBarSlipMs = 3000;                   // a bar held this long: skipped

        // Chain of the Atal'ai.
        inline constexpr float kSealRadiusYd = 6.f;
        inline constexpr float kSealJudgeSlackYd = 1.f;                     // his center within 7 yd of the seal's
        inline constexpr NH<std::uint32_t> kCircleLeadMs{ 8000, 5000 };     // the seal lights this long ahead
        inline constexpr NH<std::uint32_t> kGlowLeadMs{ 8000, 20000 };      // the statue glows (and the bots' Park)
        inline constexpr std::uint32_t kHeroicChains = 6;                   // then none
        inline constexpr std::uint32_t kBoundMs = 6000;
        inline constexpr std::uint32_t kBoundStunMs = 2000;
        inline constexpr std::uint32_t kBoundTakenPct = 30;
        inline constexpr NH<float> kRoarPct{ 10.f, 15.f };
        inline constexpr NH<float> kLashPct{ 25.f, 50.f };
        inline constexpr float kUnboundPerStackPct = 10.f;
        inline constexpr NH<std::uint32_t> kUnboundCap{ 5, 0 };             // 0: no cap (heroic)
        inline constexpr std::uint32_t kAuraStackCap = 255;                 // a stack count's display ceiling
        // mod-boss-mechanics drops a Park this long after the tank first takes it (BossMechanicsConfig.h's default of
        // the conf key BossMechanics.Bots.Park.HoldCapMs); ParkSegments keeps every Park under it.
        inline constexpr std::uint32_t kBmParkHoldCapMs = 8000;
        inline constexpr std::uint32_t kChainMissBeamMs = 2000;             // the chain's look into an empty seal
        inline constexpr float kChainStalkerLiftYd = 4.f;                   // the chain starts above the statue's base

        // Fury (heroic).
        inline constexpr float kFuryPerSecondPct = 2.f;
        inline constexpr float kFuryCeilingPct = 1000.f;                    // RB-121: 500 s unbound, logged once
        inline constexpr std::uint32_t kFuryTickMs = 1000;

        // Ground Tremor.
        inline constexpr std::uint32_t kTremorCastMs = 3000;
        inline constexpr float kTremorRadiusYd = 20.f;
        inline constexpr NH<float> kTremorPct{ 50.f, 75.f };
        inline constexpr std::uint32_t kTremorStunMs = 2000;
        inline constexpr float kTremorLookLiftYd = 0.1f;            // its circle floats this far over the water
        inline constexpr std::uint32_t kTremorLookStepMs = 150;     // the fill grows a step this often

        // Sweeping Slam.
        inline constexpr std::uint32_t kSlamCastMs = 2000;
        inline constexpr float kSlamArcDeg = 90.f;
        inline constexpr float kSlamLengthYd = 10.f;
        inline constexpr NH<float> kSlamPct{ 40.f, 50.f };
        inline constexpr float kSlamThrowYd = 20.f;
        inline constexpr float kTankSpotYd = 5.f;                           // the tank's Spot: this far toward the seal
        inline constexpr float kTankSpotRadiusYd = 3.f;
        inline constexpr float kThrowMaxFromCenterYd = 46.f;                // a throw lands inside the pit's floor
        inline constexpr float kThrowWallMarginYd = 1.f;
        inline constexpr float kThrowMinYd = 2.f;                           // a shorter clear run: no throw

        // Let the Blood Flow.
        inline constexpr NH<std::uint32_t> kBleedTargets{ 2, 3 };
        inline constexpr NH<float> kBleedTickPct{ 5.f, 6.f };
        inline constexpr std::uint32_t kBleedTickMs = 2000;
        inline constexpr std::uint32_t kBleedMs = 12000;

        // Rule 7 and rule 153.
        static_assert(kTremorCastMs >= kWarnFloorMs && kSlamCastMs >= kWarnFloorMs);
        static_assert(kCircleLeadMs.heroic >= kWarnFloorMs && kCircleLeadMs.normal >= kWarnFloorMs);
        static_assert(kRoarPct.heroic >= kRoarPct.normal && kLashPct.heroic >= kLashPct.normal);
        static_assert(kTremorPct.heroic >= kTremorPct.normal && kSlamPct.heroic >= kSlamPct.normal);
        static_assert(kBleedTickPct.heroic >= kBleedTickPct.normal && kBleedTargets.heroic >= kBleedTargets.normal);
        static_assert(kGlowLeadMs.heroic >= kCircleLeadMs.heroic && kGlowLeadMs.normal >= kCircleLeadMs.normal);
        static_assert(kTremorAtMs + kTremorCastMs < kSlamAtMs && kSlamAtMs + kSlamCastMs < kBleedAtMs);
        static_assert(kBoundMs <= kTremorAtMs);                             // the Tremor ends Bound's window
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pure rules
    // ----------------------------------------------------------------------------------------------------------------
    using SunkenTempleRework::kStatueCount;
    using SunkenTempleRework::Vec2;

    inline constexpr bool ValidStatue(std::uint32_t statue)
    {
        return statue >= 1 && statue <= kStatueCount;
    }

    inline constexpr std::uint32_t StatueBit(std::uint32_t statue)
    {
        return ValidStatue(statue) ? 1u << (statue - 1) : 0u;
    }

    inline Vec2 SealOf(std::uint32_t statue)
    {
        return ValidStatue(statue) ? SunkenTempleRework::kSeals[statue - 1].XY() : SunkenTempleRework::kPitCenter.XY();
    }

    // The ms into his 20 s cycle (the pull is 0; a chain falls at each cycle's end, the next one's 0).
    inline constexpr std::uint32_t CycleMs(std::uint64_t fightMs)
    {
        return std::uint32_t(fightMs % Tune::kCycleMs);
    }

    // The k-th automatic chain (k from 0) falls this long after the pull.
    inline constexpr std::uint64_t ChainAtMs(std::uint32_t k)
    {
        return std::uint64_t(k + 1) * Tune::kCycleMs;
    }

    // How many automatic chains a fight has (0: no end, normal).
    inline constexpr std::uint32_t AutoChainLimit(bool heroic)
    {
        return heroic ? Tune::kHeroicChains : 0;
    }

    // The seal nearest a point (its statue, 1 to 6): normal's ring starts from the one nearest him at the pull.
    inline std::uint32_t NearestSeal(Vec2 at)
    {
        std::uint32_t best = 1;
        float bestYd = DungeonKit::Distance(at, SealOf(1));
        for (std::uint32_t s = 2; s <= kStatueCount; ++s)
        {
            float const yd = DungeonKit::Distance(at, SealOf(s));
            if (yd < bestYd)
            {
                best = s;
                bestYd = yd;
            }
        }
        return best;
    }

    // The statue of the k-th automatic chain: normal the next round the ring (kStatueOrder, the order by bearing)
    // from `startStatue` (the seal nearest him at the pull, never chained first); heroic the number order, each once
    // (0 past the sixth).
    inline std::uint32_t ChainStatue(std::uint32_t k, bool heroic, std::uint32_t startStatue)
    {
        if (heroic)
            return k < kStatueCount ? SunkenTempleRework::kChainOrder[k] : 0;
        std::uint32_t start = SunkenTempleRework::PuzzleIndex(startStatue);
        if (start >= kStatueCount)
            start = 0;
        return SunkenTempleRework::kStatueOrder[(start + 1 + k) % kStatueCount];
    }

    // His center inside a seal's circle (with the judge's slack for his body).
    inline bool InSeal(Vec2 boss, std::uint32_t statue)
    {
        return ValidStatue(statue)
            && DungeonKit::Distance(boss, SealOf(statue)) <= Tune::kSealRadiusYd + Tune::kSealJudgeSlackYd;
    }

    // Fury: 2% for every whole second since the last bind (heroic only; 0 on normal), at most the ceiling.
    inline float FuryPct(std::uint64_t msSinceBind, bool heroic)
    {
        if (!heroic)
            return 0.f;
        float const pct = float(msSinceBind / 1000) * Tune::kFuryPerSecondPct;
        return std::min(pct, Tune::kFuryCeilingPct);
    }

    inline bool FuryAtCeiling(std::uint64_t msSinceBind, bool heroic)
    {
        return heroic && float(msSinceBind / 1000) * Tune::kFuryPerSecondPct >= Tune::kFuryCeilingPct;
    }

    // Unbound's stacks after one more missed chain (normal 5 at most; heroic no cap).
    inline constexpr std::uint32_t UnboundAfterMiss(std::uint32_t stacks, bool heroic)
    {
        std::uint32_t const cap = Tune::kUnboundCap(heroic);
        return (cap && stacks >= cap) ? cap : stacks + 1;
    }

    inline constexpr float UnboundBonusPct(std::uint32_t stacks, bool heroic)
    {
        return SunkenTempleRework::StackBonusPct(stacks, Tune::kUnboundPerStackPct, Tune::kUnboundCap(heroic));
    }

    // Rule 148, the hits only heroic grows (the Tremor, the Slam, the lash, the hard mode's taken powers): normal the
    // base; heroic through Fury, then Unbound (two buffs: they multiply).
    inline float ScaledAvoidablePct(float pct, bool heroic, float furyPct, std::uint32_t unbound)
    {
        if (!heroic)
            return pct;
        return SunkenTempleRework::BuffedPct(SunkenTempleRework::BuffedPct(pct, furyPct),
            UnboundBonusPct(unbound, heroic));
    }

    // Decision 59, the hits Unbound grows on normal too (his melee, the roar, the bleed); heroic adds Fury.
    inline float ScaledUnboundPct(float pct, bool heroic, float furyPct, std::uint32_t unbound)
    {
        float const withFury = heroic ? SunkenTempleRework::BuffedPct(pct, furyPct) : pct;
        return SunkenTempleRework::BuffedPct(withFury, UnboundBonusPct(unbound, heroic));
    }

    // His melee's factor (DamageDealt on a melee swing).
    inline float MeleeFactor(bool heroic, float furyPct, std::uint32_t unbound)
    {
        return ScaledUnboundPct(100.f, heroic, furyPct, unbound) / 100.f;
    }

    // The tank's Spot for the Slam: `kTankSpotYd` from him toward the next seal (his back to it as he faces the tank);
    // on the seal itself, toward the seal from the pit's center.
    inline Vec2 TankSpot(Vec2 boss, std::uint32_t nextStatue)
    {
        Vec2 const seal = SealOf(nextStatue);
        float const bearing = DungeonKit::Distance(boss, seal) < 0.5f
            ? DungeonKit::BearingTo(SunkenTempleRework::kPitCenter.XY(), seal) : DungeonKit::BearingTo(boss, seal);
        return DungeonKit::Advance(boss, bearing, Tune::kTankSpotYd);
    }

    // The Tremor circle's fill, `ms` into the 3 s bar: its radius grows evenly to the full 20 yd at the landing.
    constexpr float TremorFillYd(std::uint64_t ms)
    {
        return ms >= Tune::kTremorCastMs ? Tune::kTremorRadiusYd
            : Tune::kTremorRadiusYd * float(ms) / float(Tune::kTremorCastMs);
    }

    // The Slam's throw length from `at` along `bearing`: the full throw when it ends within kThrowMaxFromCenterYd of
    // the pit's center, else cut where it would leave that circle; 0 when less than kThrowMinYd is left (no throw).
    inline float PitThrowYd(Vec2 at, float bearing, float yd)
    {
        Vec2 const c = SunkenTempleRework::kPitCenter.XY();
        float const r = Tune::kThrowMaxFromCenterYd;
        Vec2 const end = DungeonKit::Advance(at, bearing, yd);
        if (DungeonKit::Distance(end, c) <= r)
            return yd;
        // |at - c + t d| = r: t^2 + 2 t (p . d) + |p|^2 - r^2 = 0, the larger root (0 when `at` is already outside).
        float const px = at.x - c.x;
        float const py = at.y - c.y;
        float const b = px * std::cos(bearing) + py * std::sin(bearing);
        float const cc = px * px + py * py - r * r;
        float const disc = b * b - cc;
        float const t = (cc > 0.f || disc < 0.f) ? 0.f : -b + std::sqrt(disc);
        float const cut = std::min(yd, t);
        return cut < Tune::kThrowMinYd ? 0.f : cut;
    }

    // A wall closer than the pit's edge (`clearYd`, the collision-free run along the throw): stop short of it.
    inline float WallCutYd(float wantYd, float clearYd)
    {
        if (clearYd >= wantYd - 0.01f)
            return wantYd;
        float const yd = clearYd - Tune::kThrowWallMarginYd;
        return yd < Tune::kThrowMinYd ? 0.f : yd;
    }

    // The seal's Park over one cycle (cycle ms): live from the glow to the chain, but held for each bar (the Slam's
    // Spot and the Tremor's run-out never share the tank with it) and armed again, a new mechanic, at the bar's end.
    // Each piece gets its own BM hold cap clock, so none may outlast kBmParkHoldCapMs (CLEAR1 F-SEAL).
    struct ParkSegment
    {
        std::uint32_t fromMs = 0;
        std::uint32_t toMs = 0;
    };

    struct ParkTimeline
    {
        std::array<ParkSegment, 3> segments{};
        std::uint32_t count = 0;
    };

    inline constexpr ParkTimeline ParkSegments(bool heroic)
    {
        ParkTimeline t;
        std::uint32_t from = Tune::kCycleMs - std::min(Tune::kGlowLeadMs(heroic), Tune::kCycleMs);
        std::array<ParkSegment, 2> const bars{ { { Tune::kTremorAtMs, Tune::kTremorAtMs + Tune::kTremorCastMs },
            { Tune::kSlamAtMs, Tune::kSlamAtMs + Tune::kSlamCastMs } } };
        for (ParkSegment const& bar : bars)
        {
            if (from < bar.fromMs)
                t.segments[t.count++] = ParkSegment{ from, bar.fromMs };
            from = std::max(from, bar.toMs);
        }
        if (from < Tune::kCycleMs)
            t.segments[t.count++] = ParkSegment{ from, Tune::kCycleMs };
        return t;
    }

    inline constexpr std::uint32_t LongestParkSegmentMs(bool heroic)
    {
        ParkTimeline const t = ParkSegments(heroic);
        std::uint32_t longest = 0;
        for (std::uint32_t i = 0; i < t.count; ++i)
            longest = std::max(longest, t.segments[i].toMs - t.segments[i].fromMs);
        return longest;
    }

    static_assert(LongestParkSegmentMs(false) <= Tune::kBmParkHoldCapMs
        && LongestParkSegmentMs(true) <= Tune::kBmParkHoldCapMs);

    // The amount of a stack count shown on an aura (Fury's percent, Unbound's stacks), at most the display cap.
    inline constexpr std::uint32_t ShownStacks(std::uint32_t n)
    {
        return n > Tune::kAuraStackCap ? Tune::kAuraStackCap : n;
    }

    // D7H's arming yell (group 0, "My banishment is ended!"): once, when the saved flag turns on while he waits out of
    // combat. `wasArmed` empty: the first look (his spawn or a reload), which only learns the flag and never yells.
    inline constexpr bool BanishmentYellDue(std::optional<bool> wasArmed, bool armed, bool waiting)
    {
        return wasArmed.has_value() && !*wasArmed && armed && waiting;
    }

    // BossAI::JustSummoned zones every summon into the fight; a package unit summoned with `zoneInCombat` false keeps
    // out (R-1 GC n1). The Chain Stalkers never come here (their own set).
    inline constexpr bool ZoneOnSummon(bool engaged, bool zoneInCombat)
    {
        return engaged && zoneInCombat;
    }

    // Rule 156: the fight's mechanic counters, one line at its end.
    struct Counters
    {
        std::uint32_t seals = 0;            // circles lit
        std::uint32_t chains = 0;           // chains fallen
        std::uint32_t bound = 0;
        std::uint32_t missed = 0;
        std::uint32_t roars = 0;
        std::uint32_t lashes = 0;
        std::uint32_t maxUnbound = 0;
        std::uint32_t tremors = 0;
        std::uint32_t slams = 0;
        std::uint32_t thrown = 0;
        std::uint32_t throwBlocked = 0;
        std::uint32_t bleeds = 0;           // players bled
        std::uint32_t barsLost = 0;
        std::uint32_t barsSkipped = 0;
        std::uint32_t maxFuryPct = 0;
    };

    inline std::string SummaryLine(Counters const& c)
    {
        return "seals=" + std::to_string(c.seals) + " chains=" + std::to_string(c.chains) + " bound="
            + std::to_string(c.bound) + " missed=" + std::to_string(c.missed) + " roars=" + std::to_string(c.roars)
            + " lashes=" + std::to_string(c.lashes) + " max_unbound=" + std::to_string(c.maxUnbound) + " tremors="
            + std::to_string(c.tremors) + " slams=" + std::to_string(c.slams) + " thrown=" + std::to_string(c.thrown)
            + " throw_blocked=" + std::to_string(c.throwBlocked) + " bled=" + std::to_string(c.bleeds)
            + " bars_lost=" + std::to_string(c.barsLost) + " bars_skipped=" + std::to_string(c.barsSkipped)
            + " max_fury=" + std::to_string(c.maxFuryPct);
    }
}

#endif

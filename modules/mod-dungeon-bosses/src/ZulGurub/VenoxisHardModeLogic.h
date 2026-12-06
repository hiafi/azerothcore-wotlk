/*
 * mod-dungeon-bosses, Zul'Gurub D2H: High Priest Venoxis's hard mode, Serenity (heroic only). The pure, host-testable
 * part (no engine headers; tests/zg_venoxis_hard_mode_test.cpp). WP-D2H owns this file: the ids of its slice, its
 * creature, its texts and tags, every number of the hard mode (rule 12) and the rules venoxis_hard_mode.cpp calls
 * (the pool growth and its cap, the Acid Splash ramp with its floor and ceiling, the Serenity beats, the disc scale).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## High Priest Venoxis", "### Hard mode" (VX11-VX13, VX14 on hard
 * mode, rulings 55-60); HANDOFF section 3.7.2 (the hard mode part), section 3.5 rules 26, 30 and 32, section 3.6
 * (357,000 per player), section 7 #28 A (Hethiss: the cobra model at object scale 2). The heroic's seven mechanics are
 * D2's (VenoxisLogic.h); the hard mode fights on D2's AI through VenoxisFight.h.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_VENOXIS_HARD_MODE_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_VENOXIS_HARD_MODE_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

namespace ZgVenoxisHardMode
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kBossSlot = ZulGurubRework::DATA_VENOXIS;
    std::uint32_t constexpr kKillSlot = ZulGurubRework::HardModeKillSlot(kBossSlot);
    char constexpr kKey[] = "venoxishm";

    // Every spell of this WP sits in this slice (ZulGurubRework.h); its new creatures sit at the top of the boss's
    // range (ZulGurubRework::kCreaturesVenoxis: D2 uses 301410-301412, D2H 301415-301419).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsVenoxisHardMode;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesVenoxis;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/venoxis_hard_mode.py declares the same ids; its test pins
    // them) ----
    enum Spells : std::uint32_t
    {
        SPELL_MOLT              = kSpellSlice.first + 0,    // VX11 the 4 s bar (not interruptible)
        SPELL_MOLT_BURST        = kSpellSlice.first + 1,    // VX11 the burst as Hethiss rises (look only)
        SPELL_ACID_SPLASH_BAR   = kSpellSlice.first + 2,    // VX12 the 4 s bar (not interruptible)
        SPELL_ACID_SPLASH_HIT   = kSpellSlice.first + 3,    // VX12 30% Nature to everyone fighting (+2 Venom)
        SPELL_WRATH_OF_HETHISS  = kSpellSlice.first + 4,    // VX12 +25% damage done a stack, one per Acid Splash
        SPELL_BLESSING_MARK     = kSpellSlice.first + 5,    // VX13 the 5 s heads up on the blessed player
        SPELL_BLESSING_HIT      = kSpellSlice.first + 6,    // VX13 40% Holy to everyone within 12 yd of them
        SPELL_BLESSING_NOVA     = kSpellSlice.first + 7,    // VX13 the Holy Nova on the blessed player (look only)
    };
    std::uint32_t constexpr kSpellCount = 8;

    // ---- creatures (venoxis_hard_mode.py) ----
    enum Creatures : std::uint32_t
    {
        NPC_SPIRIT      = kCreatureRange.first + 5,     // 301415 Spirit of Venoxis (cannot be attacked; the Blessing)
    };

    // ---- texts (creature_text 14507, D2H's rev; D2's groups end at 8, its kLastText) ----
    enum Texts : std::uint8_t
    {
        TEXT_MOLT       = 9,    // "%s splits his skin. Something larger crawls out!" (D2's group 7 is said first)
        TEXT_BLESSING   = 10,   // "The spirit of Venoxis lays the Light on $n!"
    };
    std::uint8_t constexpr kFirstText = TEXT_MOLT;
    std::uint8_t constexpr kLastText = TEXT_BLESSING;

    // ---- registry tags (D2's block 230-249 of mod-boss-mechanics ZulGurubDrillTags.h: 230 + the VX number - 1) ----
    std::uint32_t constexpr TAG_ACID_SPLASH = 241;      // VX12 (no shape of its own: its pool joins D2's set, tag 233)
    std::uint32_t constexpr TAG_BLESSING = 242;         // VX13 the Stack on the blessed player (4 or more Venom)
    std::uint32_t constexpr TAG_BLESSING_OUT = 245;     // VX13 the carried circle the rest keep out of

    // ---- looks (source/npcs/zul_gurub/_visuals.py; the DT test pins each) ----
    std::uint32_t constexpr kDisplayHethiss = 14558;    // DISPLAY_HETHISS: Serpent x1.0 (section 7 #28 A)
    float constexpr kHethissScale = 2.f;                // HETHISS_SCALE: the object scale is the total (about 18 yd)
    std::uint32_t constexpr kDisplayPoolDisc = 90850;   // DISPLAY_ACID_POOL_DISC: the nature disc on a grown pool
    float constexpr kDiscQuadRadiusYd = 4.8f;           // DISC_QUAD_RADIUS: the disc's radius at object scale 1

    namespace Tune
    {
        // Health per player (Build spec; section 3.6): 357,000 (7.14 million at 20). At least the heroic's 300,000.
        std::uint32_t constexpr kHealthPerPlayer = 357000;

        // "The heroic at hard mode health, with pools that grow" (ruling 57): every cloud and pool gains 1 yd every
        // 10 s from its landing. Rule 26 caps the growth (the spec says no cap; HANDOFF section 3.7.2 asks for one):
        // 20 yd, reached 140 s after a 6 yd landing (NM 2: 76% of the shelf from his spot). STAGE-D2H question 1.
        float constexpr kCloudBaseRadiusYd = 6.f;       // D2's Tune::kCloudRadiusYd (the test pins both)
        std::uint32_t constexpr kGrowStepMs = 10000;
        float constexpr kGrowStepYd = 1.f;
        float constexpr kPoolMaxRadiusYd = 20.f;
        // Before the Molt the bot tank's park (D2's SetTankSpot) moves off the growing clouds: once a cloud's edge
        // reaches the 5 yd park circle, to the nearest shelf point at least 9 yd from every cloud's edge (the park and
        // 40 s of growth), on a 3 yd grid kept 6 yd inside the shelf's edge (ORCH F item: grown clouds over the spot).
        float constexpr kTankSpotMoveAtYd = 5.f;
        float constexpr kTankSpotClearYd = 9.f;
        float constexpr kTankSpotGridYd = 3.f;
        float constexpr kTankSpotEdgeYd = 6.f;

        // VX11 the Molt (ruling 56): the kill is the molt. A 4 s bar, then Hethiss rises at 40% of his full health
        // (142,800 per player); the spirit of Venoxis stands with the raid. No cleanse.
        std::uint32_t constexpr kMoltCastMs = 4000;
        float constexpr kMoltReturnPct = 40.f;
        float constexpr kSpiritOffsetYd = 6.f;          // the spirit stands this far from him, toward the middle

        // VX12 Acid Splash: every 40 s after the Molt, a 4 s bar: 30% Nature to everyone fighting and 2 Venom; a pool
        // where he stands (6 yd, growing); a serpent pack (1 per 5, D2's serpents); he comes out 25% stronger (a
        // stack of Wrath of Hethiss) and his Poison Nova comes 2 s sooner, each time, "no cap" (rule 26: the floor and
        // the stack ceiling below lie past the hard enrage at every rate; STAGE-D2H question 2).
        std::uint32_t constexpr kSplashFirstMs = 40000;     // the first resolve, after the Molt's end
        std::uint32_t constexpr kSplashEveryMs = 40000;
        std::uint32_t constexpr kSplashCastMs = 4000;
        float constexpr kSplashPct = 30.f;
        std::uint32_t constexpr kSplashVenom = 2;
        std::uint32_t constexpr kSplashSerpentPerK = 5;
        float constexpr kWrathPctPerStack = 25.f;
        std::uint32_t constexpr kWrathMaxStacks = 20;       // 500%: the 20th Splash is 800 s after the Molt
        std::uint32_t constexpr kSplashNovaStepMs = 2000;
        std::uint32_t constexpr kPoisonNovaFloorMs = 2000;  // the heroic 10 s reaches it at the 4th Splash (160 s)

        // VX13 Blessing of Serenity: every 20 s after the Molt the spirit blesses a random fighting player, 5 s of
        // heads up; they become the Holy Nova: 12 yd on them, 40% Holy to everyone inside, all their Venom gone,
        // every pool it touches burned away; Hethiss heals 10% of his full health times the share inside (ruling 60).
        // The landings sit 10 s off the Splashes (rule 30: 10, 30, 50 ... against 40, 80 ...; STAGE-D2H question 3).
        std::uint32_t constexpr kBlessingFirstMs = 10000;   // the first landing, after the Molt's end
        std::uint32_t constexpr kBlessingEveryMs = 20000;
        std::uint32_t constexpr kBlessingMarkMs = 5000;
        float constexpr kBlessingRadiusYd = 12.f;
        float constexpr kBlessingZToleranceYd = 5.f;
        float constexpr kBlessingPct = 40.f;
        float constexpr kBlessingHealPct = 10.f;

        // VX14 on hard mode: 8:30 (ruling 60; the heroic's is 6:30).
        std::uint32_t constexpr kEnrageMs = 510000;

        std::uint32_t constexpr kRetryMs = 1000;
        std::uint32_t constexpr kPoolLogEveryMs = 10000;    // the growth summary line
    }

    // ---- pure rules ----

    // The growth (ruling 57, rule 26): the radius of a cloud of `base` yd that landed `ageMs` ago, one step every
    // kGrowStepMs, capped at kPoolMaxRadiusYd (a cloud already wider than the cap keeps its own radius).
    inline float GrownRadius(float base, std::uint32_t ageMs)
    {
        if (base >= Tune::kPoolMaxRadiusYd)
            return base;
        float const steps = float(ageMs / Tune::kGrowStepMs);
        return std::min(Tune::kPoolMaxRadiusYd, base + steps * Tune::kGrowStepYd);
    }

    // The ms a cloud of `base` yd takes to reach the cap (the report's beat table).
    inline std::uint32_t MsToCap(float base)
    {
        if (base >= Tune::kPoolMaxRadiusYd)
            return 0;
        float const steps = (Tune::kPoolMaxRadiusYd - base) / Tune::kGrowStepYd;
        return std::uint32_t(steps + 0.999f) * Tune::kGrowStepMs;
    }

    // The nature disc's object scale for a pool of `radius` yd (_visuals.disc_scale).
    inline float DiscScale(float radius)
    {
        return radius / kDiscQuadRadiusYd;
    }

    // VX12: Poison Nova's interval after `splashes` Acid Splashes from `baseMs` (the heroic 10 s at the Molt), 2 s
    // sooner each, never below the floor (a base already at or under the floor stays).
    inline std::uint32_t PoisonNovaEveryAfter(std::uint32_t baseMs, std::uint32_t splashes)
    {
        if (baseMs <= Tune::kPoisonNovaFloorMs)
            return baseMs;
        std::uint64_t const cut = std::uint64_t(splashes) * Tune::kSplashNovaStepMs;
        if (cut >= std::uint64_t(baseMs - Tune::kPoisonNovaFloorMs))
            return Tune::kPoisonNovaFloorMs;
        return std::uint32_t(baseMs - cut);
    }

    // VX12: Wrath of Hethiss's stacks after `splashes` (one each, the ceiling past any fight).
    inline std::uint32_t WrathStacks(std::uint32_t splashes)
    {
        return std::min(splashes, Tune::kWrathMaxStacks);
    }

    inline float WrathPct(std::uint32_t stacks)
    {
        return float(stacks) * Tune::kWrathPctPerStack;
    }

    // The Serenity beats, ms after the Molt's end: the k-th Acid Splash resolves (its bar from kSplashCastMs before)
    // and the k-th Blessing lands (its mark from kBlessingMarkMs before). k from 0.
    inline std::uint32_t SplashResolveAt(std::uint32_t k)
    {
        return Tune::kSplashFirstMs + k * Tune::kSplashEveryMs;
    }

    inline std::uint32_t BlessingLandAt(std::uint32_t k)
    {
        return Tune::kBlessingFirstMs + k * Tune::kBlessingEveryMs;
    }

    // Rule 30: the shortest gap between a Splash bar [resolve - cast, resolve] and a Blessing window [land - mark,
    // land] within `horizonMs` after the Molt (0: they meet).
    inline std::uint32_t MinBeatGapMs(std::uint32_t horizonMs)
    {
        std::uint32_t best = horizonMs;
        for (std::uint32_t s = 0; SplashResolveAt(s) <= horizonMs; ++s)
        {
            std::uint32_t const sTo = SplashResolveAt(s);
            std::uint32_t const sFrom = sTo - Tune::kSplashCastMs;
            for (std::uint32_t b = 0; BlessingLandAt(b) <= horizonMs; ++b)
            {
                std::uint32_t const bTo = BlessingLandAt(b);
                std::uint32_t const bFrom = bTo - Tune::kBlessingMarkMs;
                if (bFrom <= sTo && sFrom <= bTo)
                    return 0;
                best = std::min(best, bTo < sFrom ? sFrom - bTo : bFrom - sTo);
            }
        }
        return best;
    }

    // A cloud as the tank spot rule sees it: center and radius.
    struct Disc
    {
        float x = 0.f;
        float y = 0.f;
        float r = 0.f;
    };

    // True when some cloud's edge lies within `clearYd` of (x, y).
    inline bool CloudWithin(std::vector<Disc> const& clouds, float x, float y, float clearYd)
    {
        for (Disc const& c : clouds)
            if (std::hypot(x - c.x, y - c.y) < c.r + clearYd)
                return true;
        return false;
    }

    // The tank spot off the clouds: the grid point (kTankSpotGridYd) inside the shelf circle (cx, cy, shelfR, less
    // kTankSpotEdgeYd) nearest (fromX, fromY) with every cloud's edge at least kTankSpotClearYd away and on the floor
    // (`onFloor(x, y)`); nullopt when none (the spot stays).
    template <class OnFloor>
    std::optional<Disc> ClearTankSpot(std::vector<Disc> const& clouds, float fromX, float fromY, float cx, float cy,
        float shelfR, OnFloor&& onFloor)
    {
        float const reach = shelfR - Tune::kTankSpotEdgeYd;
        if (reach <= 0.f)
            return std::nullopt;
        int const n = int(reach / Tune::kTankSpotGridYd);
        std::optional<Disc> best;
        float bestYd = 0.f;
        for (int i = -n; i <= n; ++i)
            for (int j = -n; j <= n; ++j)
            {
                float const x = cx + float(i) * Tune::kTankSpotGridYd;
                float const y = cy + float(j) * Tune::kTankSpotGridYd;
                if (std::hypot(x - cx, y - cy) > reach || CloudWithin(clouds, x, y, Tune::kTankSpotClearYd))
                    continue;
                float const yd = std::hypot(x - fromX, y - fromY);
                if (best && yd >= bestYd)
                    continue;
                if (!onFloor(x, y))
                    continue;
                best = Disc{ x, y, 0.f };
                bestYd = yd;
            }
        return best;
    }

    // His health at the Molt's end in points (rounded down, rule 26).
    inline std::uint32_t ReturnHealth(std::uint32_t maxHealth)
    {
        return std::uint32_t(double(maxHealth) * double(Tune::kMoltReturnPct) / 100.0);
    }
}

#endif

/*
 * mod-dungeon-bosses, Zul'Gurub D10: Hakkar the Soulflayer (14834), The Blood God Drinks: the pure, host-testable
 * part (no engine headers; tests/zg_hakkar_test.cpp). WP-D10 owns this file: the spell ids of its slice, its
 * creatures, its texts, its registry tags, the deck (traced from the navmesh), every number of the fight (rule 12:
 * health per player and every percent as `constexpr` here) and the rules the engine side calls (the 60 s cycle, the
 * counts, the cup, Corrupted Blood's jumps, the Sons' spots, Soul Flay, the pledge).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## Hakkar" (HK1-HK8, Build spec, Tuning starting points, Heroic;
 * rulings 128-138); HANDOFF section 3.7.10, sections 3.5 rules 1-40, 3.6, 3.8 (NM 10: the deck), 7 #22 A, #7 A,
 * Df-7, Df-12, Df-13, Df-21, Df-28 and section 10. The hard mode (D10H, Aspects) keeps its own numbers in
 * HakkarHardModeLogic.h and fights on this boss through HakkarFight.h.
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_HAKKAR_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_HAKKAR_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <vector>

namespace ZgHakkar
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_HAKKAR;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_HAKKAR;
    char constexpr kKey[] = "hakkar";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`). D10 uses the bottom of the creature range (301491-301492); D10H takes the rest
    // (301493-301509) and keeps its own spell slice in HakkarHardModeLogic.h.
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsHakkar;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesHakkar;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/hakkar.py declares the same ids; its test pins them) ----
    enum Spells : std::uint32_t
    {
        SPELL_SIPHON_DRAIN      = kSpellSlice.first + 0,    // HK1 3% a second to each player drunk from
        SPELL_SIPHON_POISONED   = kSpellSlice.first + 1,    // HK1 a poisoned share: the player hurts him (a value)
        SPELL_SIPHON_CLEAN      = kSpellSlice.first + 2,    // HK1 a clean share: the player's beam to him (look)
        SPELL_SIPHON_HEAL       = kSpellSlice.first + 3,    // HK1 his heal from the clean shares (a value)
        SPELL_SIPHON_POSE       = kSpellSlice.first + 4,    // HK1 the drink's look on him (8 s)
        SPELL_POISONOUS_BLOOD   = kSpellSlice.first + 5,    // HK3 the Poison: 1% a second, 15 s after leaving (Df-28)
        SPELL_POOL_TICK         = kSpellSlice.first + 6,    // HK3 standing in a pool: 2% a second (+ the Poison)
        SPELL_SON_ARRIVAL       = kSpellSlice.first + 7,    // HK2 a Son climbs onto the deck (look)
        SPELL_SON_DRINKS        = kSpellSlice.first + 8,    // HK2 a Son in a pool heals 10% a second (a value)
        SPELL_DRUNK_DRY         = kSpellSlice.first + 9,    // HK2 (H) a Son alive at the drink heals him 5% (a value)
        SPELL_CORRUPTED_BLOOD   = kSpellSlice.first + 10,   // HK4 5% every 2 s for 12 s; jumps (the script)
        SPELL_FAVOR             = kSpellSlice.first + 11,   // HK5 Hakkar's Favor: +5% damage done, 10 s, cancelable
        SPELL_FAVOR_PAID        = kSpellSlice.first + 12,   // HK5 the paid Favor: +30% damage done, 10 s
        SPELL_BLOOD_FRENZY      = kSpellSlice.first + 13,   // HK5 his +5% damage done a stack, the rest of the fight
        SPELL_SOUL_FLAY         = kSpellSlice.first + 14,   // HK6 +10% damage taken a stack, 30 s
        SPELL_DREAD             = kSpellSlice.first + 15,   // HK7 (H) Dread of the Blood God: fear, 2 s
        SPELL_ENDLESS_THIRST    = kSpellSlice.first + 16,   // HK8 the tenth drink's mark on him (look and tooltip)
    };
    std::uint32_t constexpr kSpellCount = 17;
    // Df-28: the Poisonous Blood copy WP-PB adds to mod-playerbots' Zul'Gurub multiplier (never cured).
    std::uint32_t constexpr kPoisonousBloodCopy = SPELL_POISONOUS_BLOOD;
    // The stock spells the rework leaves to the stock scripts (rule 22: the copies above replace them in the fight).
    std::uint32_t constexpr kStockPoisonousBlood = 24321;
    std::uint32_t constexpr kStockCorruptedBlood = 24328;

    // ---- creatures (hakkar.py; no heroic templates: the Sons' health is set by script, flat a player) ----
    enum Creatures : std::uint32_t
    {
        NPC_SON         = kCreatureRange.first + 0,     // 301491 Son of Hakkar (the scripted ones; HK2)
        NPC_POOL        = kCreatureRange.first + 1,     // 301492 a pool's look (the disc, scaled by script)
    };
    std::uint32_t constexpr kCreatureCount = 2;
    std::uint32_t constexpr kHardModeCreatureFirst = kCreatureRange.first + kCreatureCount;    // 301493: D10H's
    // The stock Sons below the deck stay as trash (section 7 #22 A); the script never touches them.
    std::uint32_t constexpr kStockSonEntry = ZulGurubRework::NPC_SON_OF_HAKKAR;

    // ---- displays (apps/dbc-tools source/npcs/zul_gurub/_visuals.py; hakkar.py's test pins them) ----
    std::uint32_t constexpr kDisplayPoolPoisoned = 90850;  // DISPLAY_POOL_POISONED: the shipped nature disc
    std::uint32_t constexpr kDisplayPoolSpoiled = 90927;   // DISPLAY_POOL_SPOILED: the Ascension void disc
    float constexpr kDiscQuadRadiusYd = 4.8f;              // a disc at scale 1 covers 4.8 yd (VR: scale = r / 4.8)

    inline float DiscScale(float radius)
    {
        return radius / kDiscQuadRadiusYd;
    }

    // ---- texts (creature_text 14834; the D10 rev). Stock groups 0-7 stay as they are (rule 35): the pull is stock
    // group 0, Dread stock group 1 (unused until now), the pledge stock group 5 (a whisper). The area trigger speeches
    // (stock groups 2, 3, 4, 6) stay with the stock area trigger scripts, which call his AI's Talk. D10H adds its own
    // after kLastText. ----
    enum Texts : std::uint8_t
    {
        TEXT_PULL       = 0,    // "PRIDE HERALDS THE END OF YOUR WORLD..." (stock)
        TEXT_DREAD      = 1,    // "Fleeing will do you no good, mortals!" (stock, unused until now)
        TEXT_PLEDGE     = 5,    // "Pledge your allegiance to Hakkar..." (stock whisper)
        TEXT_DRINK      = 8,    // "%s raises his head and drinks from every living thing on the deck!" (emote)
        TEXT_FOUL       = 9,    // "This blood... is foul!"
        TEXT_SWEET      = 10,   // "Sweet. More!"
        TEXT_SPOILED    = 11,   // "%s's corruption spoils the pool beneath $n." (emote)
        TEXT_TENTH      = 12,   // "Enough. I will drink this world dry."
        TEXT_DEATH      = 13,   // "The blood... turns..."
    };
    std::uint8_t constexpr kLastText = TEXT_DEATH;

    // ---- registry tags (block 390-429 of mod-boss-mechanics ZulGurubDrillTags.h, kZgFirstHakkarTag; the block is 40
    // wide for his 18 mechanics: tag = 390 + 2 x the HK number, the odd tag after it a second shape of the same
    // mechanic, as kZgTagHireekShriek 408 = HK9. A shared-file request adds them to the BM header and its bars.) ----
    std::uint32_t constexpr kFirstTag = 390;
    std::uint32_t constexpr TAG_KILL_SPOT = 394;        // HK2 the off tank's kill spot for a Son (Park, bots only)
    std::uint32_t constexpr TAG_POOLS = 396;            // HK3 the pool ledger (HK1's soak window: Pools/396)
    std::uint32_t constexpr TAG_CORRUPTED = 398;        // HK4 the RunOut on every carrier (bots only, no telegraph)
    std::uint32_t constexpr kLastTag = 429;

    // ---- the deck (NAVMESH 10, traced 2026-12-04 from the navmesh raster at 0.5 yd, Douglas-Peucker 1 yd: the
    // outline holds 6,983 sq yd, the interior block 302, the deck 6,681 against the mesh's 6,690) [navmesh estimate].
    // WoW frame: +x north, +y west. The outline includes both south-east stair heads (z 50.1 to 52, below the stock z
    // 52 evade line): section 7 #22 A's "evade check becomes a deck polygon including the stair heads". ----
    struct Vec2
    {
        float x = 0.f;
        float y = 0.f;
    };

    inline constexpr std::array<Vec2, 43> kDeckOutline{ {
        { -11831.0f, -1635.0f }, { -11826.0f, -1635.5f }, { -11825.5f, -1639.0f }, { -11825.0f, -1659.0f },
        { -11830.0f, -1659.5f }, { -11830.0f, -1663.0f }, { -11828.0f, -1663.5f }, { -11827.0f, -1688.0f },
        { -11808.5f, -1687.5f }, { -11808.5f, -1689.0f }, { -11811.0f, -1689.0f }, { -11808.5f, -1694.5f },
        { -11808.5f, -1699.0f }, { -11803.0f, -1699.0f }, { -11801.5f, -1700.5f }, { -11801.5f, -1698.5f },
        { -11774.0f, -1697.5f }, { -11771.0f, -1697.5f }, { -11769.5f, -1699.5f }, { -11769.0f, -1697.5f },
        { -11763.5f, -1697.5f }, { -11762.0f, -1687.5f }, { -11765.0f, -1687.0f }, { -11764.5f, -1686.0f },
        { -11746.5f, -1685.5f }, { -11747.0f, -1660.5f }, { -11745.0f, -1660.0f }, { -11745.0f, -1657.0f },
        { -11750.5f, -1656.5f }, { -11751.0f, -1641.0f }, { -11751.0f, -1633.0f }, { -11746.0f, -1632.5f },
        { -11746.0f, -1629.0f }, { -11748.5f, -1628.5f }, { -11749.0f, -1604.0f }, { -11800.0f, -1605.5f },
        { -11802.0f, -1606.0f }, { -11802.0f, -1609.0f }, { -11805.0f, -1609.0f }, { -11805.5f, -1606.0f },
        { -11830.0f, -1606.5f }, { -11829.0f, -1631.5f }, { -11831.0f, -1632.0f },
    } };

    // The interior block round (-11789.6, -1621.7), 307 sq yd, a U open in its middle (that middle is floor): nobody
    // stands on it.
    inline constexpr std::array<Vec2, 38> kDeckHole{ {
        { -11803.0f, -1617.5f }, { -11799.5f, -1617.5f }, { -11799.5f, -1627.5f }, { -11802.5f, -1627.5f },
        { -11802.5f, -1632.0f }, { -11799.0f, -1632.5f }, { -11798.5f, -1637.5f }, { -11795.0f, -1637.5f },
        { -11794.0f, -1633.5f }, { -11794.5f, -1629.5f }, { -11797.0f, -1629.0f }, { -11797.5f, -1616.5f },
        { -11794.5f, -1617.0f }, { -11794.5f, -1614.5f }, { -11785.5f, -1614.5f }, { -11786.0f, -1616.0f },
        { -11782.5f, -1616.0f }, { -11782.0f, -1629.0f }, { -11784.5f, -1629.0f }, { -11784.0f, -1637.0f },
        { -11779.0f, -1636.5f }, { -11779.5f, -1631.5f }, { -11776.5f, -1631.5f }, { -11776.5f, -1627.0f },
        { -11779.5f, -1626.5f }, { -11779.5f, -1617.0f }, { -11777.0f, -1616.5f }, { -11777.0f, -1612.0f },
        { -11780.0f, -1612.0f }, { -11780.5f, -1607.5f }, { -11784.5f, -1607.5f }, { -11785.0f, -1612.0f },
        { -11789.5f, -1612.5f }, { -11795.0f, -1612.5f }, { -11795.0f, -1608.5f }, { -11799.5f, -1608.5f },
        { -11800.0f, -1612.5f }, { -11803.0f, -1613.0f },
    } };

    // The two stair heads (NM 10: the raid's way in; the kill spots and the Sons keep off them), 1 yd in from the
    // traced edge.
    inline constexpr std::array<Vec2, 2> kStairHeads{ { { -11763.5f, -1691.0f }, { -11809.5f, -1692.0f } } };
    // His evade band (stock boss_hakkar.cpp: z 52 to 57.28). The stair heads sit at z 50.1, so the band starts below
    // them; the deck's highest floor is z 56.4 [NM].
    float constexpr kDeckZMin = 49.0f;
    float constexpr kDeckZMax = 58.0f;
    float constexpr kDeckFloorZ = 54.1f;                // his spawn's z [DB]
    inline constexpr Vec2 kSpawn{ -11787.4f, -1649.34f };
    inline constexpr Vec2 kBestDisc{ -11787.2f, -1666.8f };    // free disc r 30.1 [NM]

    template <std::size_t N>
    bool InPolygon(std::array<Vec2, N> const& poly, float x, float y)
    {
        bool inside = false;
        for (std::size_t i = 0, j = N - 1; i < N; j = i++)
        {
            Vec2 const& a = poly[i];
            Vec2 const& b = poly[j];
            if ((a.y > y) != (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
                inside = !inside;
        }
        return inside;
    }

    inline bool OnDeck(float x, float y)
    {
        return InPolygon(kDeckOutline, x, y) && !InPolygon(kDeckHole, x, y);
    }

    // Inside the outline (the block included): his arena (nobody stands on the block anyway).
    inline bool InOutline(float x, float y)
    {
        return InPolygon(kDeckOutline, x, y);
    }

    inline bool InDeckZ(float z)
    {
        return z >= kDeckZMin && z <= kDeckZMax;
    }

    inline float SegmentDistance(float px, float py, Vec2 a, Vec2 b)
    {
        float const dx = b.x - a.x;
        float const dy = b.y - a.y;
        float const len2 = dx * dx + dy * dy;
        float t = len2 > 0.f ? ((px - a.x) * dx + (py - a.y) * dy) / len2 : 0.f;
        t = std::clamp(t, 0.f, 1.f);
        return std::hypot(px - (a.x + t * dx), py - (a.y + t * dy));
    }

    template <std::size_t N>
    float PolygonEdgeDistance(std::array<Vec2, N> const& poly, float x, float y)
    {
        float best = std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < N; ++i)
            best = std::min(best, SegmentDistance(x, y, poly[i], poly[(i + 1) % N]));
        return best;
    }

    // Distance on the plane to the nearest edge of the deck: the outline or the block.
    inline float EdgeDistance(float x, float y)
    {
        return std::min(PolygonEdgeDistance(kDeckOutline, x, y), PolygonEdgeDistance(kDeckHole, x, y));
    }

    template <std::size_t N>
    float PolygonArea(std::array<Vec2, N> const& poly)
    {
        float a = 0.f;
        for (std::size_t i = 0, j = N - 1; i < N; j = i++)
            a += (poly[j].x + poly[i].x) * (poly[j].y - poly[i].y);
        return std::fabs(a) * 0.5f;
    }

    inline float DeckArea()
    {
        return PolygonArea(kDeckOutline) - PolygonArea(kDeckHole);
    }

    // The nearest point of the deck's outer edge (D10H: Shadra's spiders drag a cocoon "toward the nearest edge").
    inline Vec2 NearestOutlinePoint(float x, float y)
    {
        Vec2 best = kDeckOutline[0];
        float bestD = std::numeric_limits<float>::infinity();
        for (std::size_t i = 0; i < kDeckOutline.size(); ++i)
        {
            Vec2 const a = kDeckOutline[i];
            Vec2 const b = kDeckOutline[(i + 1) % kDeckOutline.size()];
            float const dx = b.x - a.x;
            float const dy = b.y - a.y;
            float const len2 = dx * dx + dy * dy;
            float t = len2 > 0.f ? ((x - a.x) * dx + (y - a.y) * dy) / len2 : 0.f;
            t = std::clamp(t, 0.f, 1.f);
            Vec2 const p{ a.x + t * dx, a.y + t * dy };
            float const d = std::hypot(x - p.x, y - p.y);
            if (d < bestD)
            {
                bestD = d;
                best = p;
            }
        }
        return best;
    }

    namespace Tune
    {
        // Health per player (Build spec): 515,000 normal (10.3 million at 20), 1,055,000 heroic (21.1 million).
        std::uint32_t constexpr kHealthPerPlayer = 515000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 1055000;

        // The cycle (ruling 129, "Clocks"): 60 s, ending in a drink. Drink n (n >= 1) starts at n x 60 s.
        std::uint32_t constexpr kCycleMs = 60000;

        // HK1 Blood Siphon: every 60 s he drinks for 8 s from every player, wherever they stand (ruling 129); a full
        // cup is 5% of his maximum health, each player an equal share; a poisoned share hurts him, a clean one heals
        // him (heroic three times). Being drunk from costs 3% a second. Nobody is stunned. One share a second.
        std::uint32_t constexpr kDrinkMs = 8000;
        std::uint32_t constexpr kDrinkTickMs = 1000;
        std::uint32_t constexpr kDrinkTicks = kDrinkMs / kDrinkTickMs;
        std::uint32_t constexpr kCupPct = 5;
        std::uint32_t constexpr kCleanFeast = 1;
        std::uint32_t constexpr kHeroicCleanFeast = 3;
        std::uint32_t constexpr kDrainHundredths = 300;         // 3% of the reference row a second (the tank row)
        // "Wherever they stand" (ruling 129), within the deck's reach: a player knocked to the bowl below (33 to 42
        // yd down) is still drunk from; a player released to the entrance is not.
        float constexpr kDrinkRangeYd = 100.f;
        // The bots' soak window (BM-Z3): everyone into a poisoned pool 8 s before the drink, out at its start.
        std::uint32_t constexpr kSoakLeadMs = 8000;
        // HK8 the tenth drink (ruling 133): the drink at 10:00 never ends and poison no longer harms him.
        std::uint32_t constexpr kTenthDrink = 10;

        // HK2 Sons of Hakkar: at 25 s in each cycle, 2 (H 3) at scripted points on the deck's edges (section 7 #22 A;
        // flat: ruling 130); 4,500 (H 5,000) health a player each. A Son in a pool heals 10% a second (ruling 135);
        // heroic: a Son alive at the drink is drunk dry and heals him 5% (and leaves no pool: its blood is his).
        std::uint32_t constexpr kSonsAtMs = 25000;
        std::uint32_t constexpr kSonsPerWave = 2;
        std::uint32_t constexpr kHeroicSonsPerWave = 3;
        std::uint32_t constexpr kSonHealthPerPlayer = 4500;
        std::uint32_t constexpr kHeroicSonHealthPerPlayer = 5000;
        std::uint32_t constexpr kSonHealPctPerSecond = 10;
        std::uint32_t constexpr kDrunkDryHealPct = 5;
        // The Sons' spots: points along the deck's outer edge every 6 yd, 4 yd in (on the floor, 3 yd off any edge),
        // 12 yd off the stair heads; a wave's spots at least 20 yd apart and 2 yd outside every pool.
        float constexpr kSonEdgeStepYd = 6.f;
        float constexpr kSonInsetYd = 4.f;
        float constexpr kSonEdgeClearYd = 3.f;
        float constexpr kSonStairClearYd = 12.f;
        float constexpr kSonApartYd = 20.f;
        float constexpr kSonPoolMarginYd = 2.f;
        // The off tank's kill spots (BM-Z3 PoolKillSpots: clean floor first): a band of 14 to 30 yd round him, the
        // stair heads 8 yd clear, a 4 yd park; the bots hold their attacks on a Son at or below 40% until it stands on
        // its spot; each spot lives 30 s (the wave is dead by about 40 s: SPEC "Schedule").
        float constexpr kKillSpotNearYd = 14.f;
        float constexpr kKillSpotFarYd = 30.f;
        float constexpr kKillSpotRadiusYd = 4.f;
        float constexpr kKillSpotFloorPct = 40.f;
        std::uint32_t constexpr kKillSpotLifeMs = 30000;

        // HK3 the pools: a dead Son leaves a pool of 8 yd for the rest of the fight. Inside: 3% a second (the pool's
        // 2% plus the Poison's 1%: the spec's "costs 3% a sec"), and Poisonous Blood, a Poison that lasts 15 s after
        // leaving at 1% a second and must not be removed. A spoiled (black, heroic) pool gives no Poison and
        // corrupts whoever stands in it.
        float constexpr kPoolRadiusYd = 8.f;
        std::uint32_t constexpr kPoolTickHundredths = 200;
        std::uint32_t constexpr kPoisonHundredths = 100;
        std::uint32_t constexpr kPoisonMs = 15000;
        std::uint32_t constexpr kPoisonTickMs = 1000;

        // HK4 Corrupted Blood: at 20 and 45 s (H 20 and 43) on 1 player per 5, tanks included: 12 s, 5% every 2 s;
        // it jumps to any player within 5 yd (H 8 yd). Normal: the caught player keeps the carrier's time left;
        // heroic: every jump starts its 12 s again on both (ruling 138).
        std::uint32_t constexpr kCorruptFirstMs = 20000;
        std::uint32_t constexpr kCorruptSecondMs = 45000;
        std::uint32_t constexpr kHeroicCorruptSecondMs = 43000;
        std::uint32_t constexpr kCorruptPerK = 5;
        std::uint32_t constexpr kCorruptMs = 12000;
        std::uint32_t constexpr kCorruptTickMs = 2000;
        std::uint32_t constexpr kCorruptHundredths = 500;
        float constexpr kCorruptJumpYd = 5.f;
        float constexpr kHeroicCorruptJumpYd = 8.f;
        float constexpr kCorruptJumpZYd = 6.f;
        // The bots' RunOut on every carrier: the jump plus 1 yd, re-registered every 2 s with a 4 s warning (the
        // Barthilas Contagion pattern; the carriers follow the aura).
        float constexpr kCorruptKeepOutSlackYd = 1.f;
        std::uint32_t constexpr kCorruptRunOutEveryMs = 2000;
        std::uint32_t constexpr kCorruptRunOutWarnMs = 4000;

        // HK5 the pledge: at 52 s he whispers to 1 player per 5 and gives Hakkar's Favor, +5% damage done for 10 s; a
        // favored player he drinks from gives him a Blood Frenzy stack (+5% damage done, the rest of the fight) and
        // gets +30% for another 10 s (ruling 136). Blood Frenzy has no cap (HK5); the client's stack counter is the
        // ceiling (rule 26). Bots keep the Favor until he has this many stacks, then cancel it (SPEC "Bots": "a Blood
        // Frenzy count set per difficulty"; BM-Z1 KeepBuffEntry).
        std::uint32_t constexpr kPledgeAtMs = 52000;
        std::uint32_t constexpr kPledgePerK = 5;
        std::uint32_t constexpr kFavorMs = 10000;
        std::uint32_t constexpr kFavorPct = 5;
        std::uint32_t constexpr kFavorPaidPct = 30;
        std::uint32_t constexpr kFavorPaidMs = 10000;
        std::uint32_t constexpr kFrenzyPct = 5;
        std::uint32_t constexpr kFrenzyMaxStacks = 255;
        std::uint32_t constexpr kBotFrenzyStacks = 4;
        std::uint32_t constexpr kHeroicBotFrenzyStacks = 2;

        // HK6 Soul Flay (ruling 132): his tank takes a stack every 10 s, +10% damage taken each, each new stack
        // resetting the 30 s; the tanks trade after every drink (a BM event swap). Capped at 12 (two cycles held
        // without a swap, +120%; rule 26: the spec sets no cap).
        std::uint32_t constexpr kSoulFlayEveryMs = 10000;
        std::uint32_t constexpr kSoulFlayMs = 30000;
        std::uint32_t constexpr kSoulFlayPct = 10;
        std::uint32_t constexpr kSoulFlayMaxStacks = 12;
        std::uint32_t constexpr kSwapWithinMs = 5000;

        // HK7 Dread of the Blood God (heroic): at 47 s every player on the deck flees for 2 s (ruling 137: the fear in
        // the place of Cause Insanity; Magic, the fear removal the reward).
        std::uint32_t constexpr kDreadAtMs = 47000;
        std::uint32_t constexpr kDreadMs = 2000;

        // The beat of the pools, the Sons' drinking, the jumps and Soul Flay.
        std::uint32_t constexpr kBeatMs = 1000;
        std::uint32_t constexpr kRetryMs = 500;
    }

    // ---- the cycle ----

    enum class Beat : std::uint8_t
    {
        Drink,              // offset 0 (cycles 1 and on): drink n = the cycle's index
        CorruptFirst,       // 20 s
        Sons,               // 25 s
        CorruptSecond,      // 45 s (H 43)
        Dread,              // 47 s (heroic only)
        Pledge,             // 52 s
    };
    std::size_t constexpr kBeatCount = 6;

    struct BeatAt
    {
        Beat beat;
        std::uint32_t offsetMs;
    };

    inline char const* BeatName(Beat b)
    {
        switch (b)
        {
            case Beat::Drink: return "drink";
            case Beat::CorruptFirst: return "corrupt-1";
            case Beat::Sons: return "sons";
            case Beat::CorruptSecond: return "corrupt-2";
            case Beat::Dread: return "dread";
            case Beat::Pledge: return "pledge";
        }
        return "?";
    }

    // The cycle's beats in time order (SPEC "Schedule" and Heroic).
    inline std::vector<BeatAt> CycleBeats(bool heroic)
    {
        std::vector<BeatAt> out = {
            { Beat::Drink, 0 },
            { Beat::CorruptFirst, Tune::kCorruptFirstMs },
            { Beat::Sons, Tune::kSonsAtMs },
            { Beat::CorruptSecond, heroic ? Tune::kHeroicCorruptSecondMs : Tune::kCorruptSecondMs },
        };
        if (heroic)
            out.push_back({ Beat::Dread, Tune::kDreadAtMs });
        out.push_back({ Beat::Pledge, Tune::kPledgeAtMs });
        std::stable_sort(out.begin(), out.end(),
            [](BeatAt const& a, BeatAt const& b) { return a.offsetMs < b.offsetMs; });
        return out;
    }

    inline std::uint32_t CycleOf(std::uint32_t fightMs)
    {
        return fightMs / Tune::kCycleMs;
    }

    inline std::uint32_t OffsetIn(std::uint32_t fightMs)
    {
        return fightMs % Tune::kCycleMs;
    }

    // The fight time drink n (1-based) starts.
    inline std::uint32_t DrinkAtMs(std::uint32_t n)
    {
        return n * Tune::kCycleMs;
    }

    inline bool IsTenthDrink(std::uint32_t n)
    {
        return n >= Tune::kTenthDrink;
    }

    // A beat is due in cycle `cycle` (the drink is not in cycle 0: the first drink is at 60 s).
    inline bool BeatInCycle(Beat beat, std::uint32_t cycle)
    {
        return beat != Beat::Drink || cycle >= 1;
    }

    // ---- counts (rule 11: from the frame's held count, clamped 10-40; flat ones say why) ----

    // 1 per k of the clamped count, round half up, at least 1 (the frame's Targets(k); the tests replay it).
    inline std::uint32_t PerK(std::uint32_t clamped, std::uint32_t k)
    {
        if (!k)
            return 1;
        return std::max<std::uint32_t>(1, (clamped + k / 2) / k);
    }

    // HK2: flat (ruling 130: "the number of pools is set, not per player").
    inline std::uint32_t SonsPerWave(bool heroic)
    {
        return heroic ? Tune::kHeroicSonsPerWave : Tune::kSonsPerWave;
    }

    inline std::uint32_t SonHealthPerPlayer(bool heroic)
    {
        return heroic ? Tune::kHeroicSonHealthPerPlayer : Tune::kSonHealthPerPlayer;
    }

    // A Son's full health at the held count (clamped 10-40) before the test scale; saturates.
    inline std::uint32_t SonHealth(std::uint32_t perPlayer, std::uint32_t clamped)
    {
        std::uint64_t const h = std::uint64_t(perPlayer) * clamped;
        return h > std::numeric_limits<std::uint32_t>::max() ? std::numeric_limits<std::uint32_t>::max()
            : std::uint32_t(h);
    }

    inline float CorruptJumpYd(bool heroic)
    {
        return heroic ? Tune::kHeroicCorruptJumpYd : Tune::kCorruptJumpYd;
    }

    // HK4: the time a caught player gets (normal: the carrier's time left; heroic: a fresh 12 s), and whether the
    // carrier's own time starts again.
    inline std::uint32_t CaughtDurationMs(bool heroic, std::uint32_t carrierLeftMs)
    {
        return heroic ? Tune::kCorruptMs : std::min(carrierLeftMs, Tune::kCorruptMs);
    }

    inline bool CarrierRestarts(bool heroic)
    {
        return heroic;
    }

    inline std::uint32_t BotFrenzyStacks(bool heroic)
    {
        return heroic ? Tune::kHeroicBotFrenzyStacks : Tune::kBotFrenzyStacks;
    }

    // ---- the cup (HK1) ----

    // A full cup: kCupPct of his maximum health.
    inline std::uint64_t CupHealth(std::uint32_t maxHealth)
    {
        return std::uint64_t(maxHealth) * Tune::kCupPct / 100;
    }

    // One player's share of one second of the drink (the cup split over the players drunk from at its start and over
    // its 8 seconds); at least 1 while anyone is drunk from.
    inline std::uint32_t ShareTick(std::uint32_t maxHealth, std::uint32_t drinkers)
    {
        if (!drinkers)
            return 0;
        std::uint64_t const share = CupHealth(maxHealth) / drinkers / Tune::kDrinkTicks;
        return std::uint32_t(std::max<std::uint64_t>(1, std::min<std::uint64_t>(share,
            std::uint64_t(std::numeric_limits<std::int32_t>::max()))));
    }

    struct CupTick
    {
        std::uint64_t heal = 0;     // his heal from the clean shares this second
        std::uint64_t harm = 0;     // the poisoned shares' damage this second
    };

    // One second of the drink: `clean` and `poisoned` players drunk from now. The tenth drink: poison no longer harms
    // him (HK8).
    inline CupTick CupOf(std::uint32_t clean, std::uint32_t poisoned, std::uint32_t maxHealth,
        std::uint32_t drinkers, bool heroic, bool tenth)
    {
        CupTick t;
        std::uint64_t const share = ShareTick(maxHealth, drinkers);
        t.heal = share * clean * (heroic ? Tune::kHeroicCleanFeast : Tune::kCleanFeast);
        t.harm = tenth ? 0 : share * poisoned;
        return t;
    }

    // A whole drink's net change in percent of his maximum health (negative: he lost health), every player drunk from
    // for all 8 seconds: the Tuning model's "a clean kill has about 95% of the raid poisoned, so each drink is 4.75%".
    inline float DrinkNetPct(std::uint32_t clean, std::uint32_t poisoned, bool heroic)
    {
        std::uint32_t const n = clean + poisoned;
        if (!n)
            return 0.f;
        float const feast = float(heroic ? Tune::kHeroicCleanFeast : Tune::kCleanFeast);
        return float(Tune::kCupPct) * (float(clean) * feast - float(poisoned)) / float(n);
    }

    inline std::uint32_t PctOf(std::uint32_t maxHealth, std::uint32_t pct)
    {
        return std::uint32_t(std::uint64_t(maxHealth) * pct / 100);
    }

    // ---- the Sons' spots on the deck's edge (section 7 #22 A) ----

    // Every candidate: along each outer edge every kSonEdgeStepYd, kSonInsetYd inward, kept on the floor
    // (kSonEdgeClearYd off every edge, the block too) and kSonStairClearYd off the stair heads. Computed once.
    inline std::vector<Vec2> const& SonSpots()
    {
        static std::vector<Vec2> const spots = []
        {
            std::vector<Vec2> out;
            std::size_t const n = kDeckOutline.size();
            for (std::size_t i = 0; i < n; ++i)
            {
                Vec2 const a = kDeckOutline[i];
                Vec2 const b = kDeckOutline[(i + 1) % n];
                float const len = std::hypot(b.x - a.x, b.y - a.y);
                if (len < 1.f)
                    continue;
                float const ux = (b.x - a.x) / len;
                float const uy = (b.y - a.y) / len;
                for (float s = Tune::kSonEdgeStepYd * 0.5f; s < len; s += Tune::kSonEdgeStepYd)
                {
                    float const px = a.x + ux * s;
                    float const py = a.y + uy * s;
                    // Either normal; the one on the floor is inward.
                    for (float sign : { 1.f, -1.f })
                    {
                        float const qx = px - sign * uy * Tune::kSonInsetYd;
                        float const qy = py + sign * ux * Tune::kSonInsetYd;
                        if (!OnDeck(qx, qy) || EdgeDistance(qx, qy) < Tune::kSonEdgeClearYd)
                            continue;
                        bool nearStair = false;
                        for (Vec2 const& st : kStairHeads)
                            if (std::hypot(qx - st.x, qy - st.y) < Tune::kSonStairClearYd)
                                nearStair = true;
                        if (nearStair)
                            break;
                        bool dup = false;
                        for (Vec2 const& o : out)
                            if (std::hypot(qx - o.x, qy - o.y) < Tune::kSonEdgeStepYd * 0.5f)
                                dup = true;
                        if (!dup)
                            out.push_back({ qx, qy });
                        break;
                    }
                }
            }
            return out;
        }();
        return spots;
    }

    struct Circle
    {
        float x = 0.f;
        float y = 0.f;
        float r = 0.f;
    };

    // A wave's spots: `count` indices into `spots`, each outside every pool by kSonPoolMarginYd and kSonApartYd from
    // the wave's others, in a random order (`rand(n)` returns [0, n)); short of room, the apart rule goes, then the
    // pool rule (a full deck still gets its Sons).
    template <class Rand>
    std::vector<std::size_t> PickSonSpots(std::vector<Vec2> const& spots, std::uint32_t count,
        std::vector<Circle> const& pools, Rand&& rand)
    {
        std::vector<std::size_t> order(spots.size());
        for (std::size_t i = 0; i < order.size(); ++i)
            order[i] = i;
        for (std::size_t i = order.size(); i > 1; --i)
            std::swap(order[i - 1], order[std::size_t(rand(std::uint32_t(i)))]);
        auto clearOfPools = [&](Vec2 const& s)
        {
            for (Circle const& c : pools)
                if (std::hypot(s.x - c.x, s.y - c.y) < c.r + Tune::kSonPoolMarginYd)
                    return false;
            return true;
        };
        std::vector<std::size_t> picked;
        for (int pass = 0; pass < 3 && picked.size() < count; ++pass)
            for (std::size_t i : order)
            {
                if (picked.size() >= count)
                    break;
                if (std::find(picked.begin(), picked.end(), i) != picked.end())
                    continue;
                Vec2 const& s = spots[i];
                if (pass < 2 && !clearOfPools(s))
                    continue;
                bool apart = true;
                for (std::size_t j : picked)
                    if (std::hypot(s.x - spots[j].x, s.y - spots[j].y) < Tune::kSonApartYd)
                        apart = false;
                if (pass < 1 && !apart)
                    continue;
                picked.push_back(i);
            }
        return picked;
    }

    // ---- rule 30: when do the beats meet (the report's table; the host test checks it) ----

    // The soak window [drink - lead, drink] of drink n (n >= 1).
    inline std::uint32_t SoakFromMs(std::uint32_t n)
    {
        return DrinkAtMs(n) - Tune::kSoakLeadMs;
    }

    // Corrupted Blood from a beat at `offset` still runs when the soak window opens (normal 45 s: yes, to 57;
    // heroic 43 s: yes, to 55, then 5 s of clean pools before the drink), and at the drink itself (neither).
    inline bool CorruptRunsIntoWindow(std::uint32_t offsetMs)
    {
        return offsetMs + Tune::kCorruptMs > Tune::kCycleMs - Tune::kSoakLeadMs;
    }

    inline bool CorruptRunsIntoDrink(std::uint32_t offsetMs)
    {
        return offsetMs + Tune::kCorruptMs > Tune::kCycleMs;
    }

    // Hakkar's Favor from the pledge still runs at the drink's start (52 + 10 > 60: the bargain).
    inline bool FavorReachesDrink()
    {
        return Tune::kPledgeAtMs + Tune::kFavorMs > Tune::kCycleMs;
    }
}

#endif

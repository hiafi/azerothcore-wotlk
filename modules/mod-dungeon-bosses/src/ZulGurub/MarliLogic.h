/*
 * mod-dungeon-bosses, Zul'Gurub D3: High Priestess Mar'li (14510), the pure, host-testable part (no engine headers;
 * tests/zg_marli_test.cpp). WP-D3 owns this file: the spell ids of its slice, its creature ids, its registry tags, text
 * groups, the tuning (`namespace Tune`; HANDOFF section 3.5 rule 12: health per player and every percent here) and the
 * rules the script and the hard mode (D3H, MarliFight.h) share: the counts, the cycle grid, feeding, eggs and the
 * picks.
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md lines 1027-1272 ("High Priestess Mar'li", Build spec ML1-ML20);
 * HANDOFF section 3.7.3, sections 3.5, 3.6, 3.8 and 7 with section 10 (#20 A: the brood walks from the egg field's
 * centroid, the field for the enrage is the 17 eggs within 30 yd of it, the stock eggs are dressing; #26 A: the cocoon
 * is CDI 16213 at 0.8 on Vehicle 531; Df-31: the hard mode's nest eggs are creatures).
 *
 * The cycle (ML1). Wraps on a 50 s grid from the pull (0:50, 1:40, 2:30 ...). At a wrap she takes spider form, wraps 1
 * player per 5 in cocoons, and 1 s later the brood hatches from the egg field. She stays the spider while any cocoon
 * is whole. The troll kit fires on fixed offsets of the 50 s cycle and is skipped while she is the spider; the spider
 * kit runs from the wrap on its own beats (rule 30's table, tests/zg_marli_test.cpp checks that no two meet):
 *
 *   cycle offset   0  wrap (spider, cocoons)            wrap +2, +10, +18 ...   Corrosive Poison on her tank
 *                  1  brood hatches                     wrap +4                 Web Spray
 *                 10  Poison Bolt Volley (troll)        wrap +6, +14, +22 ...   Poison Shock
 *                 15  Drain Life (troll, 7 s channel)   wrap +8 (heroic)        the mother feeds
 *                 25  Enlarge (troll, 2 s cast)         wrap +25 (heroic)       the mixed wave
 *                 30  Poison Bolt Volley (troll)
 *                 35  Drain Life (troll)
 *                 45  Enlarge (troll)
 *   hard enrage at 6:30 (the field hatches, +200% damage done)
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_MARLI_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_MARLI_LOGIC_H

#include "DungeonKitRaidCount.h"
#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

namespace ZgMarli
{
    using ZulGurubRework::IdRange;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_MARLI;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_MARLI;
    char constexpr kKey[] = "marli";
    // The raid frame is bound in wave 1 (ZulGurubRework.h kSlotWave).
    std::uint32_t constexpr kWave = 1;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsMarli;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesMarli;
    // The hard mode (D3H, Two bodies) keeps its own slice (MarliHardModeLogic.h) and the top of this creature range.
    inline constexpr IdRange kHardModeCreatures{ 301427, 301434 };

    // ----------------------------------------------------------------------------------------------------------------
    // Spells (apps/dbc-tools source/npcs/zul_gurub/marli.py declares the same ids; lib/test_zul_gurub_marli.py pins
    // them). Stock rows used as they are (not rescaled, rule 22): Spider Form 24084 (its look and the stock
    // spell_marli_transform's weapon swap), Transform Visual 24085 and Thrash 3391.
    // ----------------------------------------------------------------------------------------------------------------
    enum Spells : std::uint32_t
    {
        SPELL_SILK_WRAP             = kSpellSlice.first + 0,    // ML2 the wrapped player's aura (filters, look)
        SPELL_POISON_BOLT_VOLLEY    = kSpellSlice.first + 1,    // ML7 20% and 15% over 10 s, Poison
        SPELL_DRAIN_LIFE            = kSpellSlice.first + 2,    // ML8 7 s channel, 12% a second, kick
        SPELL_DRAIN_LIFE_HEAL       = kSpellSlice.first + 3,    // ML8 0.5% of her health a tick (script amount)
        SPELL_ENLARGE               = kSpellSlice.first + 4,    // ML8 2 s cast on a Spawn, +50% damage, Magic
        SPELL_CORROSIVE_POISON      = kSpellSlice.first + 5,    // ML5 20% over 30 s, armor -20% a stack
        SPELL_POISON_SHOCK          = kSpellSlice.first + 6,    // ML6 the Spread's resolve copy (Nature)
        SPELL_WEB_SPRAY             = kSpellSlice.first + 7,    // ML4 her spray look
        SPELL_WEBBED                = kSpellSlice.first + 8,    // ML4 the lane's rider: 30% speed
        SPELL_FEED                  = kSpellSlice.first + 9,    // ML3 a Spawn's bite on the wrapped, 5% (H 8%)
        SPELL_LATCHED               = kSpellSlice.first + 10,   // ML3 on a feeding brood unit (the kill order)
        SPELL_FEEDING               = kSpellSlice.first + 11,   // ML3 the blood chain to the wrapped (look)
        SPELL_FULL_GROWN            = kSpellSlice.first + 12,   // ML3 +100% damage done, +50% attack speed
        SPELL_BROOD_WAKES           = kSpellSlice.first + 13,   // ML20 hard enrage: +200% damage done
        SPELL_HATCH                 = kSpellSlice.first + 14,   // the egg's burst on a hatched unit (look)
        SPELL_EGG_CARRIER           = kSpellSlice.first + 15,   // ML9 (H) 1 egg per 2 s inside
        SPELL_BROOD_VENOM           = kSpellSlice.first + 16,   // ML11, ML12 (H) 5% a second for 6 s, Poison
        SPELL_BURST                 = kSpellSlice.first + 17,   // ML11 (H) 8 yd, 30%
        SPELL_BURST_SMALL           = kSpellSlice.first + 18,   // ML11 (H) killed on the way: 4 yd, 30%
        SPELL_LEAP                  = kSpellSlice.first + 19,   // ML12 (H) 15% on landing
        SPELL_WEB_PULL              = kSpellSlice.first + 20,   // ML10 (H) 2 s cast, kick: the grip
        SPELL_WEBBER_WRAP           = kSpellSlice.first + 21,   // ML10 (H) 5 s channel, kick: a cocoon at the nest
        SPELL_MOTHER_FEED           = kSpellSlice.first + 22,   // ML13 (H) her bite on the wrapped, 20%
        SPELL_MOTHER_FEED_HEAL      = kSpellSlice.first + 23,   // ML13 (H) 1% of her health a tick (script amount)
    };
    std::uint32_t constexpr kSpellCount = 24;

    std::uint32_t constexpr SPELL_SPIDER_FORM = 24084;      // stock, the look (aura 56 to 14967, CDI 15226)
    std::uint32_t constexpr SPELL_TRANSFORM_BACK = 24085;   // stock Transform Visual
    std::uint32_t constexpr SPELL_THRASH = 3391;            // stock, kept

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures (D3: 301420-301426; D3H the top, kHardModeCreatures). The Spawn of Mar'li is the stock 15041, bound
    // to npc_marli_brood_rework by marli.py.
    // ----------------------------------------------------------------------------------------------------------------
    enum Creatures : std::uint32_t
    {
        NPC_SILK_COCOON     = 301420,   // ML2 the vehicle (531), CDI 16213 at 0.8, 10,000
        NPC_HATCHLING       = 301421,   // ML9 (H) 2,000
        NPC_BROOD_WEBBER    = 301422,   // ML10 (H) 30,000
        NPC_BROOD_BURSTER   = 301423,   // ML11 (H) 20,000
        NPC_BROOD_LEAPER    = 301424,   // ML12 (H) 25,000
    };
    std::uint32_t constexpr NPC_SPAWN_OF_MARLI = ZulGurubRework::NPC_SPAWN_OF_MARLI;
    std::uint32_t constexpr GO_SPIDER_EGG = ZulGurubRework::GO_SPIDER_EGG;
    std::uint32_t constexpr kVehicleCocoon = 531;           // section 7 #26 A (the Strangulate seat 6166, seat 0)
    std::int8_t constexpr kCocoonSeat = 0;

    // ----------------------------------------------------------------------------------------------------------------
    // Texts (creature_text 14510; groups 0-4 stock and untouched, rule 35; 5-9 new in the D3 rev; 10-12 reserved for
    // D3H). The Spawn's stock group 0 is "%s is fully grown!".
    // ----------------------------------------------------------------------------------------------------------------
    enum Texts : std::uint8_t
    {
        SAY_AGGRO           = 0,    // stock yell: the pull
        SAY_TRANSFORM       = 1,    // stock yell: the spider form and the wrap
        SAY_SPIDER_SPAWN    = 2,    // stock yell: the brood hatches
        SAY_DEATH           = 3,    // stock yell: death
        SAY_TRANSFORM_BACK  = 4,    // stock yell: back to troll
        EMOTE_WRAP          = 5,    // "%s wraps $n in silk!"
        EMOTE_MIXED_WAVE    = 6,    // (H) "The egg field stirs!"
        EMOTE_MOTHER_FEEDS  = 7,    // (H) "%s turns to feed on $n!"
        EMOTE_TO_THE_NEST   = 8,    // (H) "$n is given to the brood!"
        EMOTE_BROOD_WAKES   = 9,    // hard enrage "The whole brood wakes!"
        kFirstHardModeText  = 10,   // D3H: 10 (two bodies), 11 (into the nest), 12 spare
    };
    std::uint8_t constexpr EMOTE_FULL_GROWN = 0;            // Spawn of Mar'li 15041, stock

    // ----------------------------------------------------------------------------------------------------------------
    // Registry tags: the Mar'li block of mod-boss-mechanics ZulGurubDrillTags.h (250-269, tag = 249 + the ML number;
    // a shared-file request adds the named ones there and to kZgTags).
    // ----------------------------------------------------------------------------------------------------------------
    enum Tags : std::uint32_t
    {
        TAG_WEB_SPRAY       = 253,  // ML4 the lanes
        TAG_POISON_SHOCK    = 255,  // ML6 the Spread
        TAG_EGG_CARRIER     = 258,  // ML9 (H) the RunOut to the off tank
        TAG_BURSTER         = 260,  // ML11 (H) the zone on the walking Burster
        TAG_EGG_RING        = 267,  // ML18 (D3H) the egg ring (BM-Z1 kZgTagEggs)
    };

    // The descriptor's phase while she is the spider (Mechanic::SetPhase).
    std::uint32_t constexpr kPhaseTroll = 1;
    std::uint32_t constexpr kPhaseSpider = 2;

    // ----------------------------------------------------------------------------------------------------------------
    // Tuning (rule 12). Percents are of the reference row (60h: 4,120 non-tank, 4,110 tank; section 3.6). Spell values
    // live in marli.py as hundredths and are pinned against these by lib/test_zul_gurub_marli.py.
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        // Health per player (SPEC Build spec; section 3.6): 4.20M at 20 normal, 4.30M heroic.
        std::uint32_t constexpr kHealthPerPlayer = 210000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 215000;
        // Flat add health (the count scales instead; rule 11). GAP-1 (user ruling 2026-12-03, rule 20 B): sized for the
        // bots' measured add rate (about 3,300 a second at 20, 700 per 3 damage dealers): a normal wrap's brood dies
        // inside its Full Grown clock with room to spare and the heroic's (with the mother's cocoon first) just makes
        // it. The spec's 80,000 / 25,000 / 75,000 / 8,000 took the bots about 135 s a wrap against a 16 s clock.
        std::uint32_t constexpr kCocoonHealth = 10000;
        std::uint32_t constexpr kSpawnHealth = 5000;
        std::uint32_t constexpr kFullGrownHealth = 15000;       // "full health again and three times as much"
        std::uint32_t constexpr kHatchlingHealth = 2000;        // under a Spawn, as the spec's 8,000 under 25,000
        std::uint32_t constexpr kWebberHealth = 30000;
        std::uint32_t constexpr kBursterHealth = 20000;
        std::uint32_t constexpr kLeaperHealth = 25000;

        // Counts: 1 per k of the held count (the frame's Targets(k), clamped 10-40, round half up, at least 1).
        std::uint32_t constexpr kCocoonPerK = 5;                // ML2 (ruling 71: heroic and hard mode too)
        std::uint32_t constexpr kBroodPerK = 4;                 // ML3
        std::uint32_t constexpr kHeroicBroodPerK = 3;
        std::uint32_t constexpr kLanePerK = 10;                 // ML4
        std::uint32_t constexpr kHeroicLanePerK = 5;
        std::uint32_t constexpr kWebberPerK = 10;               // ML10
        std::uint32_t constexpr kBursterPerK = 5;               // ML11
        std::uint32_t constexpr kLeaperPerK = 10;               // ML12
        std::uint32_t constexpr kNestBroodPerK = 5;             // ML14: Full Grown Spawn for a cocoon lost at the nest
        // Rule 26: the soft enrage adds one Spawn a wrap; a cap far above the 7 wraps before the hard enrage.
        std::uint32_t constexpr kBroodCap = 24;

        // ML1 the cycle.
        std::uint32_t constexpr kWrapFirstMs = 50000;
        std::uint32_t constexpr kWrapEveryMs = 50000;
        std::uint32_t constexpr kBroodAfterWrapMs = 1000;       // "Aid me my brood!" and the hatch
        // The troll kit's offsets on the cycle (the file header table), skipped while she is the spider.
        std::uint32_t constexpr kVolleyOffsetsMs[] = { 10000, 30000 };
        std::uint32_t constexpr kDrainOffsetsMs[] = { 15000, 35000 };
        std::uint32_t constexpr kEnlargeOffsetsMs[] = { 25000, 45000 };
        // The spider kit after the wrap (each slipped off the wrap tick, rule 23).
        std::uint32_t constexpr kCorrosiveFirstMs = 2000;
        std::uint32_t constexpr kCorrosiveEveryMs = 8000;
        std::uint32_t constexpr kSprayAfterWrapMs = 4000;
        std::uint32_t constexpr kShockFirstMs = 6000;
        std::uint32_t constexpr kShockEveryMs = 8000;
        std::uint32_t constexpr kMotherAfterWrapMs = 8000;      // ML13 (H)
        std::uint32_t constexpr kMixedWaveAfterWrapMs = 25000;  // ML10-ML12 (H)
        // ML20 (ruling 66): 6:30 on normal and heroic (the hard mode moves it to 8:00 through MarliFight.h).
        std::uint32_t constexpr kHardEnrageMs = 390000;
        std::uint32_t constexpr kEnrageDamagePct = 200;
        // Section 7 #20 A: the field is the eggs within this far of the centroid (17 stock eggs, SELECT 2026-12-03).
        float constexpr kFieldEggYd = 30.f;
        // Eggs are searched within this far of her (the field lies 52 yd from her spawn).
        float constexpr kEggSearchYd = 120.f;
        // When the field holds no egg (a DB without the stock rows) the enrage hatches this many at the centroid.
        std::uint32_t constexpr kFieldEggFallback = 17;

        // ML2 the cocoon and ML3 the brood.
        float constexpr kBroodScatterYd = 4.f;                  // hatch spots round the centroid
        float constexpr kBroodRunRate = 1.19f;                  // 8.3 yd/s: "about 6 sec away at 50 yd" (marli.py)
        float constexpr kLatchYd = 4.f;                         // center to center: a brood unit reaches its cocoon
        float constexpr kFollowYd = 1.5f;                       // a latched brood unit rides beside its cocoon
        std::uint32_t constexpr kFeedTickMs = 1000;
        // GAP-1: the Full Grown clock lengthened for the bots' add rate (ruling 65's 10 s, H 6 s); the bite keeps one
        // Spawn's feeding at one reference bar by Full Grown (5% x 20 s = 100%; H 8% x 15 s = 120%, as before).
        float constexpr kFeedPct = 5.f;                         // a second, per feeding unit (marli.py hundredths)
        float constexpr kHeroicFeedPct = 8.f;
        std::uint32_t constexpr kFullGrownFedMs = 20000;
        std::uint32_t constexpr kHeroicFullGrownFedMs = 15000;
        std::uint32_t constexpr kFullGrownDamagePct = 100;      // "double damage"
        std::uint32_t constexpr kFullGrownHastePct = 50;        // "half again as fast"
        float constexpr kSpawnScale = 1.f;                      // object scale at the hatch (CDI 15136 is x0.2)
        float constexpr kFullGrownScale = 3.f;                  // the scale it grows to by feeding
        std::uint32_t constexpr kTauntHoldMs = 6000;            // "a taunt pulls a Spawn off for 6 sec"
        std::uint32_t constexpr kSeekRepathMs = 500;
        // The drag (ML3, ML14): the cocoon walks (2.5 yd/s) on normal and runs on heroic, at the fastest free latched
        // unit's speed ratio; a root, stun, fear or polymorph on every latched unit stops it. GAP-1: the heroic run
        // at 45% (3.15 yd/s, was 7): one Spawn still cannot carry a 52 yd cocoon to the field before it grows (47 yd
        // in the 15 s clock), and a bot raid stops the drags before they arrive (16.5 s for 52 yd).
        float constexpr kDragWalkRate = 1.f;
        float constexpr kDragRunRate = 0.45f;
        std::uint32_t constexpr kDragTickMs = 250;

        // ML4 Web Spray.
        float constexpr kSprayLengthYd = 40.f;
        float constexpr kSprayWidthYd = 8.f;
        std::uint32_t constexpr kSprayWarnMs = 2000;
        std::uint32_t constexpr kSprayLastsMs = 40000;
        std::uint32_t constexpr kHeroicSprayLastsMs = 60000;
        std::uint32_t constexpr kSprayTickMs = 1000;
        std::uint32_t constexpr kWebbedSlowPct = 70;            // "players in a lane move at 30% speed"

        // ML5 Corrosive Poison (on her tank as the spider): 20% over 30 s, 2% each 3 s, armor -20% a stack.
        float constexpr kCorrosivePct = 20.f;
        std::uint32_t constexpr kCorrosiveMs = 30000;
        std::uint32_t constexpr kCorrosiveTickMs = 3000;
        std::uint32_t constexpr kCorrosiveArmorPct = 20;
        std::uint32_t constexpr kCorrosiveMaxStacks = 5;        // rule 26: armor 0 at 5, never below
        std::uint32_t constexpr kMotherBiteStacks = 3;          // ML13 (H) "three stacks"

        // ML6 Poison Shock.
        float constexpr kShockRadiusYd = 10.f;
        float constexpr kShockPct = 25.f;
        std::uint32_t constexpr kShockWarnMs = 3000;

        // ML7 Poison Bolt Volley: 20% and 15% over 10 s (3% each 2 s), Poison.
        float constexpr kVolleyPct = 20.f;
        float constexpr kVolleyDotPct = 15.f;
        std::uint32_t constexpr kVolleyDotMs = 10000;
        std::uint32_t constexpr kVolleyDotTickMs = 2000;
        float constexpr kVolleyRangeYd = 100.f;

        // ML8 Drain Life (12% a second for 7 s, 0.5% of her health a tick) and Enlarge (+50%, 60 s).
        std::uint32_t constexpr kDrainMs = 7000;
        float constexpr kDrainPct = 12.f;
        std::uint32_t constexpr kDrainHealBasisPoints = 50;     // hundredths of a percent of her max health: 0.5%
        float constexpr kDrainRangeYd = 30.f;
        std::uint32_t constexpr kEnlargeCastMs = 2000;
        std::uint32_t constexpr kEnlargeDamagePct = 50;
        std::uint32_t constexpr kEnlargeMs = 60000;

        // ML9 (H) Egg carriers.
        std::uint32_t constexpr kEggEveryMs = 2000;
        // Rule 26 (the spec says "no cap"): a ceiling of 20 eggs, 40 s inside; a designer question in the report.
        std::uint32_t constexpr kEggCap = 20;
        std::uint32_t constexpr kEggHatchMs = 8000;
        float constexpr kEggRunOutYd = 6.f;

        // ML10 (H) Webber.
        std::uint32_t constexpr kWebPullFirstMs = 3000;
        std::uint32_t constexpr kWebPullEveryMs = 15000;
        std::uint32_t constexpr kWebPullCastMs = 2000;
        std::uint32_t constexpr kWebberWrapMs = 5000;
        float constexpr kWebPullRangeYd = 60.f;
        float constexpr kWebPullLandYd = 3.f;                   // the grip lands this far in front of the Webber
        std::uint32_t constexpr kWebberWrapDelayMs = 1200;      // from the grip to the wrap's channel (the landing)
        std::uint32_t constexpr kWebberStuckMs = 9000;          // rule 21: a pull or wrap with no callback is dropped

        // ML11 (H) Burster: no threat list, half a player's run speed to the largest group, bursts on arrival.
        float constexpr kBursterRunRate = 0.5f;
        float constexpr kBurstYd = 8.f;
        float constexpr kBurstSmallYd = 4.f;
        float constexpr kBurstPct = 30.f;
        float constexpr kBurstArriveYd = 3.f;
        float constexpr kGroupRadiusYd = 8.f;                   // "the largest group": most players within 8 yd
        std::uint32_t constexpr kBursterRetargetMs = 2000;
        std::uint32_t constexpr kBursterZoneMs = 90000;         // the zone that rides it (cancelled at the burst)

        // ML12 (H) Leaper: every 6 s to a random player 10 to 40 yd away, 15%.
        std::uint32_t constexpr kLeapEveryMs = 6000;
        float constexpr kLeapMinYd = 10.f;
        float constexpr kLeapMaxYd = 40.f;
        float constexpr kLeapPct = 15.f;
        float constexpr kLeapHitYd = 6.f;                       // the landing hits its target within this far

        // Brood Venom (H): 5% a second for 6 s, refreshed, never stacked.
        float constexpr kVenomPct = 5.f;
        std::uint32_t constexpr kVenomMs = 6000;

        // ML13 (H) the mother feeds: 20% a second to the player, 1% of her health a second.
        float constexpr kMotherFeedPct = 20.f;
        std::uint32_t constexpr kMotherHealBasisPoints = 100;   // 1%
        float constexpr kMotherFeedYd = 6.f;
        std::uint32_t constexpr kMotherMaxMs = 60000;           // rule 26: she gives up a cocoon she cannot reach

        // Bounds: she evades past this far from her spawn (the terrace is 164 by 142 yd; NAVMESH 3).
        float constexpr kLeashYd = 100.f;
        // Rule 14: picks skip players farther than this from her (outside the terrace's fight).
        float constexpr kFightYd = 90.f;
    }

    // S0's names for the frame (RaidBossSpec).
    std::uint32_t constexpr kHealthPerPlayer = Tune::kHealthPerPlayer;
    std::uint32_t constexpr kHeroicHealthPerPlayer = Tune::kHeroicHealthPerPlayer;

    // ----------------------------------------------------------------------------------------------------------------
    // Counts
    // ----------------------------------------------------------------------------------------------------------------

    // ML2: cocoons a wrap (1 per 5 on every difficulty, ruling 71).
    constexpr std::uint32_t CocoonCount(std::uint32_t held)
    {
        return DungeonKit::RaidCount::Targets(held, Tune::kCocoonPerK);
    }

    // ML3: the brood of wrap `wrapIndex` (1 the first): 1 per 4 (H 1 per 3), one more each wrap, capped (rule 26).
    constexpr std::uint32_t BroodCount(std::uint32_t held, std::uint32_t wrapIndex, bool heroic)
    {
        std::uint32_t const base = DungeonKit::RaidCount::Targets(held,
            heroic ? Tune::kHeroicBroodPerK : Tune::kBroodPerK);
        std::uint32_t const extra = wrapIndex > 0 ? wrapIndex - 1 : 0;
        return std::min(base + extra, Tune::kBroodCap);
    }

    // ML4: lanes a spray (1 per 10, H 1 per 5).
    constexpr std::uint32_t LaneCount(std::uint32_t held, bool heroic)
    {
        return DungeonKit::RaidCount::Targets(held, heroic ? Tune::kHeroicLanePerK : Tune::kLanePerK);
    }

    struct WaveCounts
    {
        std::uint32_t webbers = 0;
        std::uint32_t bursters = 0;
        std::uint32_t leapers = 0;
    };

    // ML10-ML12 (H): the mixed wave 25 s after a wrap.
    constexpr WaveCounts MixedWave(std::uint32_t held)
    {
        return { DungeonKit::RaidCount::Targets(held, Tune::kWebberPerK),
            DungeonKit::RaidCount::Targets(held, Tune::kBursterPerK),
            DungeonKit::RaidCount::Targets(held, Tune::kLeaperPerK) };
    }

    // ML14 (H): Full Grown Spawn for a cocoon that reached the nest.
    constexpr std::uint32_t NestBroodCount(std::uint32_t held)
    {
        return DungeonKit::RaidCount::Targets(held, Tune::kNestBroodPerK);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The cycle grid (ML1)
    // ----------------------------------------------------------------------------------------------------------------

    // The fight time of wrap `n` (1 the first).
    constexpr std::uint32_t WrapAtMs(std::uint32_t n)
    {
        return n == 0 ? 0 : Tune::kWrapFirstMs + (n - 1) * Tune::kWrapEveryMs;
    }

    // Wraps due by `fightMs` (0 before the first).
    constexpr std::uint32_t WrapsBy(std::uint32_t fightMs)
    {
        return fightMs < Tune::kWrapFirstMs ? 0 : 1 + (fightMs - Tune::kWrapFirstMs) / Tune::kWrapEveryMs;
    }

    enum class TrollBeat : std::uint8_t
    {
        Volley,
        Drain,
        Enlarge,
    };

    constexpr char const* TrollBeatName(TrollBeat beat)
    {
        switch (beat)
        {
            case TrollBeat::Volley:
                return "volley";
            case TrollBeat::Drain:
                return "drain";
            case TrollBeat::Enlarge:
                return "enlarge";
        }
        return "?";
    }

    struct TrollBeatAt
    {
        std::uint32_t atMs = 0;     // fight time
        TrollBeat beat = TrollBeat::Volley;
    };

    // The cycle's troll beats in offset order (the file header table).
    inline constexpr std::array<std::pair<std::uint32_t, TrollBeat>, 6> kTrollBeats = { {
        { Tune::kVolleyOffsetsMs[0], TrollBeat::Volley },
        { Tune::kDrainOffsetsMs[0], TrollBeat::Drain },
        { Tune::kEnlargeOffsetsMs[0], TrollBeat::Enlarge },
        { Tune::kVolleyOffsetsMs[1], TrollBeat::Volley },
        { Tune::kDrainOffsetsMs[1], TrollBeat::Drain },
        { Tune::kEnlargeOffsetsMs[1], TrollBeat::Enlarge },
    } };

    // The first troll beat strictly after `afterMs` (pass the last fired beat's time, 0 at the pull). Cycle c spans
    // [c x 50 s, (c + 1) x 50 s) from the pull.
    constexpr TrollBeatAt NextTrollBeat(std::uint32_t afterMs)
    {
        std::uint32_t const cycle = afterMs / Tune::kWrapEveryMs;
        for (std::uint32_t c = cycle; c <= cycle + 1; ++c)
            for (auto const& entry : kTrollBeats)
            {
                std::uint32_t const at = c * Tune::kWrapEveryMs + entry.first;
                if (at > afterMs)
                    return { at, entry.second };
            }
        return { (cycle + 2) * Tune::kWrapEveryMs + kTrollBeats[0].first, kTrollBeats[0].second };
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Feeding (ML3) and eggs (ML9)
    // ----------------------------------------------------------------------------------------------------------------

    constexpr std::uint32_t FullGrownFedMs(bool heroic)
    {
        return heroic ? Tune::kHeroicFullGrownFedMs : Tune::kFullGrownFedMs;
    }

    constexpr bool IsFullGrown(std::uint32_t fedMs, bool heroic)
    {
        return fedMs >= FullGrownFedMs(heroic);
    }

    // The object scale of a Spawn that has fed `fedMs`: from kSpawnScale at the hatch to kFullGrownScale when grown.
    inline float FeedScale(std::uint32_t fedMs, bool heroic)
    {
        std::uint32_t const full = FullGrownFedMs(heroic);
        float const t = full ? float(std::min(fedMs, full)) / float(full) : 1.f;
        return Tune::kSpawnScale + (Tune::kFullGrownScale - Tune::kSpawnScale) * t;
    }

    // ML9 (H): eggs a player carries after `insideMs` in a cocoon (1 per 2 s, the ceiling kEggCap).
    constexpr std::uint32_t EggsFor(std::uint32_t insideMs)
    {
        return std::min(insideMs / Tune::kEggEveryMs, Tune::kEggCap);
    }

    // `basisPoints` hundredths of a percent of `maxHealth`, rounded down (rule 26), at least 1.
    constexpr std::uint32_t PctOfMax(std::uint64_t maxHealth, std::uint32_t basisPoints)
    {
        std::uint64_t const v = maxHealth * basisPoints / 10000u;
        return v == 0 ? 1u : static_cast<std::uint32_t>(std::min<std::uint64_t>(v, 0xFFFFFFFFu));
    }

    // The drag's speed rate on a cocoon: `base` times the fastest free latched unit's speed ratio (1 unslowed, 0.5
    // under a 50% slow), 0 with no free latched unit (the drag stops).
    inline float DragRate(float base, std::vector<float> const& freeLatcherRatios)
    {
        float best = 0.f;
        for (float r : freeLatcherRatios)
            best = std::max(best, std::clamp(r, 0.f, 1.f));
        return base * best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Picks (rule 14: the script feeds only players of the fight; rule 25 for the walking ones)
    // ----------------------------------------------------------------------------------------------------------------

    struct WrapCandidate
    {
        std::uint64_t key = 0;
        bool tank = false;      // her victim, or a tank by role
    };

    // ML2: `count` distinct candidates in the order `order` (a shuffle of indices the caller made), at most one tank.
    inline std::vector<std::uint64_t> PickWrapTargets(std::vector<WrapCandidate> const& candidates,
        std::vector<std::size_t> const& order, std::uint32_t count)
    {
        std::vector<std::uint64_t> out;
        bool tankTaken = false;
        for (std::size_t i : order)
        {
            if (out.size() >= count)
                break;
            if (i >= candidates.size())
                continue;
            WrapCandidate const& c = candidates[i];
            if (std::find(out.begin(), out.end(), c.key) != out.end())
                continue;
            if (c.tank)
            {
                if (tankTaken)
                    continue;
                tankTaken = true;
            }
            out.push_back(c.key);
        }
        return out;
    }

    // BR-ML: the wrap walks PickWrapTargets' whole order and wraps one at a time; a refused seat falls to the next
    // candidate. Another try while short of `want`, at most 2 x `want` tries (a seat refusing everyone costs only
    // that many cocoon-refused lines).
    inline bool WrapBackfillWants(std::uint32_t want, std::uint32_t wrapped, std::uint32_t tried)
    {
        return wrapped < want && tried < 2 * want;
    }

    struct CocoonSlot
    {
        std::uint64_t key = 0;
        std::uint32_t claimed = 0;  // brood units on their way to it or latched
        float distYd = 0.f;         // from the brood unit asking
    };

    // ML3: the cocoon a brood unit goes for: the fewest claims, then the nearest. nullopt: no closed cocoon.
    inline std::optional<std::size_t> PickCocoon(std::vector<CocoonSlot> const& cocoons)
    {
        std::optional<std::size_t> best;
        for (std::size_t i = 0; i < cocoons.size(); ++i)
        {
            if (!best)
            {
                best = i;
                continue;
            }
            CocoonSlot const& a = cocoons[i];
            CocoonSlot const& b = cocoons[*best];
            if (a.claimed < b.claimed || (a.claimed == b.claimed && a.distYd < b.distYd))
                best = i;
        }
        return best;
    }

    struct Point2
    {
        float x = 0.f;
        float y = 0.f;
    };

    // ML11 (H): "the largest group": the player with the most other players within `radius` (ties: the first).
    inline std::optional<std::size_t> LargestGroup(std::vector<Point2> const& players, float radius)
    {
        std::optional<std::size_t> best;
        std::size_t bestCount = 0;
        float const r2 = radius * radius;
        for (std::size_t i = 0; i < players.size(); ++i)
        {
            std::size_t n = 0;
            for (std::size_t j = 0; j < players.size(); ++j)
            {
                if (i == j)
                    continue;
                float const dx = players[i].x - players[j].x;
                float const dy = players[i].y - players[j].y;
                if (dx * dx + dy * dy <= r2)
                    ++n;
            }
            if (!best || n > bestCount)
            {
                best = i;
                bestCount = n;
            }
        }
        return best;
    }

    struct LeapCandidate
    {
        std::uint64_t key = 0;
        float distYd = 0.f;
        bool eggCarrier = false;    // carrying eggs out of a cocoon: the Leaper's favorite
    };

    // ML12 (H): the candidates inside [minYd, maxYd]: the egg carriers when any is there, else everyone in the band.
    // The caller picks one at random among the returned keys.
    inline std::vector<std::uint64_t> LeapPool(std::vector<LeapCandidate> const& candidates, float minYd, float maxYd)
    {
        std::vector<std::uint64_t> carriers;
        std::vector<std::uint64_t> band;
        for (LeapCandidate const& c : candidates)
        {
            if (c.distYd < minYd || c.distYd > maxYd)
                continue;
            band.push_back(c.key);
            if (c.eggCarrier)
                carriers.push_back(c.key);
        }
        return carriers.empty() ? band : carriers;
    }
}

#endif

/*
 * mod-dungeon-bosses, Maraudon D4: Meshlok the Harvester (12237), the 15% rare, pure half (no engine headers;
 * tests/mara_meshlok_test.cpp). Build spec docs/dungeons/maraudon-rework.md "Meshlok the Harvester (rare)" (S:720-869,
 * Build spec 837), decisions 14-19, ruling 5; handoff section 3.5 D4 digest, 3.6, 3.8, 3.9 (G1-TAGS-READY row 4),
 * 3.11 (P1, P3, P4, P9) and section 10. The engine half is boss_meshlok_rework.cpp.
 *
 *   Spells    kSpellsMeshlok (222510-222549), declared in apps/dbc-tools source/npcs/maraudon/meshlok.py
 *   Tags      kDrillTagsMeshlok (1260-1279): 1260-1265 are G1's numbers for the same mechanics (G1-TAGS-READY.txt,
 *             draft of 2026-12-17); 1266-1269 are this WP's live-only ids
 *   Tune      every percent and cadence (rule 24); NH pairs are { normal, heroic }
 *   Creatures kCreaturesMeshlok 302054-302059: the Bog Pod 302054; 302055-302059 spare
 *   Visuals   the VISUALS-REPORT picks (section 3.10; V has not run): kVisual* below, a Shared-file request for V's
 *             _visuals.py (meshlok.py names the same numbers)
 *
 * Frame as MaraudonRework.h: +x north, +y west; the room is MeshlokArena() (capped 50 yd round ruling 5's point);
 * every landing goes through the floor filter (MaraudonShared.h MeshlokFloorFilter, rule 133).
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_MESHLOK_LOGIC_H
#define MOD_DUNGEON_BOSSES_MARAUDON_MESHLOK_LOGIC_H

#include "MaraudonRework.h"
#include <algorithm>
#include <cstdint>

namespace Meshlok
{
    using DungeonKit::NH;

    // Every spell of this WP sits in this slice (MaraudonRework.h; ids.yaml reservation `maraudon`).
    inline constexpr MaraudonRework::IdSlice kSpellSlice = MaraudonRework::kSpellsMeshlok;
    inline constexpr MaraudonRework::IdSlice kTagBlock = MaraudonRework::kDrillTagsMeshlok;
    inline constexpr MaraudonRework::IdSlice kCreatureSlice = MaraudonRework::kCreaturesMeshlok;
    // No slot (the rare, section 7 #13 A): ShowBossInfo takes MaraudonRework::kBossCount.
    inline constexpr std::uint32_t kSlot = MaraudonRework::kBossCount;
    inline constexpr std::uint32_t kEntry = MaraudonRework::NPC_MESHLOK;
    inline constexpr char kKey[] = "meshlok";               // the log key and `.dbtest mara meshlok`

    // The add (creature_template in meshlok.py; ScriptName kPodScriptName).
    inline constexpr std::uint32_t NPC_BOG_POD = kCreatureSlice.first + 0;     // 302054
    inline constexpr char kPodScriptName[] = "npc_mara_bog_pod_rework";
    static_assert(NPC_BOG_POD <= kCreatureSlice.last, "the Bog Pod stays in Meshlok's creature slice");

    // The stock Strike he keeps (Spell.dbc 13446; his stock SmartAI row 1, deleted by this WP's rev).
    inline constexpr std::uint32_t SPELL_STOCK_STRIKE = 13446;

    // The VISUALS-REPORT picks (VR "Per-boss id constants" MESHLOK; section 3.10). V's _visuals.py takes them over.
    inline constexpr std::uint32_t kVisualSeeds = 180;          // SV, Plant Seeds 5206 (anim only)
    inline constexpr std::uint32_t kVisualPodDisplay = 19292;   // CDI, Green Seedling (LasherOrchid x0.4)
    inline constexpr std::uint32_t kVisualRipe = 90812;         // SV, Jade Spines' green tint (and +50% size)
    inline constexpr std::uint32_t kVisualSpore = 6099;         // SV, Spore Cloud 21547
    inline constexpr std::uint32_t kVisualStomp = 90752;        // SV, the shipped ThunderClap (never 2355)
    inline constexpr std::uint32_t kVisualBodyDisplay = 9014;   // CDI, BogBeast (his stock body)

    enum MeshlokSpells : std::uint32_t
    {
        SPELL_SEED              = kSpellSlice.first + 0,    // 222510 Sow: the seed on its carrier (6.5 s, SV 180)
        SPELL_SPORES            = kSpellSlice.first + 1,    // 222511 Sow: the spores on every fight player (SV 6099)
        SPELL_SOW_LOOK          = kSpellSlice.first + 2,    // 222512 Sow: his scatter (SV 180, Plant Seeds' anim)
        SPELL_POD_PULSE         = kSpellSlice.first + 3,    // 222513 the pod's pulse on every fight player (SV 6099)
        SPELL_RIPE              = kSpellSlice.first + 4,    // 222514 the ripe pod: +50% size, a green tint (SV 90812)
        SPELL_HARVEST           = kSpellSlice.first + 5,    // 222515 Harvest: the 2 s bar at the pod (the Feast heals)
        SPELL_FATTENED          = kSpellSlice.first + 6,    // 222516 Fattened: +15% damage done a stack (normal, cap 4)
        SPELL_FATTENED_HEROIC   = kSpellSlice.first + 7,    // 222517 Fattened: +20% damage done a stack (heroic)
        SPELL_WAR_STOMP         = kSpellSlice.first + 8,    // 222518 War Stomp: the 2 s bar (no stun)
        SPELL_WAR_STOMP_HIT     = kSpellSlice.first + 9,    // 222519 War Stomp: the resolve copy (Physical)
        SPELL_WAR_STOMP_LOOK    = kSpellSlice.first + 10,   // 222520 War Stomp: the stomp on him (SV 90752)
        // 222521-222549 spare
    };
    inline constexpr std::uint32_t kSpellsUsed = 11;
    static_assert(SPELL_WAR_STOMP_LOOK == kSpellSlice.first + kSpellsUsed - 1, "the spell count matches the list");
    static_assert(SPELL_WAR_STOMP_LOOK <= kSpellSlice.last, "Meshlok's spells must stay in his slice");

    // Registry tags. 1260-1265 are G1's (G1-TAGS-READY.txt row 4): the same number for the same mechanic on both
    // difficulties. Who posts what live (rule 29) is in each line.
    enum MeshlokTags : std::uint32_t
    {
        TAG_SOW             = kTagBlock.first + 0,  // 1260 the seed RunOut 15 yd from him, measured from him (live)
        TAG_TANK_SEED       = kTagBlock.first + 1,  // 1261 the tank's seed: the tank-only 17 yd hidden zone (live)
        TAG_BUMPER_CROP     = kTagBlock.first + 2,  // 1262 H every carrier on one Stack 12+ yd out (live)
        TAG_HARVEST         = kTagBlock.first + 3,  // 1263 a pod standing when ripe: the drill's group bar; live only
                                                    //      logs it ("harvest"), no registry shape carries it
        TAG_WAR_STOMP       = kTagBlock.first + 4,  // 1264 War Stomp, 8 yd round him (live)
        TAG_POD_PULSE       = kTagBlock.first + 5,  // 1265 the pod pulse: G1's live-only number; no shape uses it
        TAG_SEED_MARK       = kTagBlock.first + 6,  // 1266 the seed's carried 3 yd circle (FollowThenLand, pct 0)
        TAG_SPROUT          = kTagBlock.first + 7,  // 1267 the seed on the ground for 3 s (a Decoy: drawn, no hit,
                                                    //      bots never see it)
        TAG_BAR_WAR_STOMP   = kTagBlock.first + 8,  // 1268 the War Stomp bar's latch id (BarSpec.tag, never a shape)
        TAG_BAR_HARVEST     = kTagBlock.first + 9,  // 1269 the Harvest bar's latch id
    };
    static_assert(TAG_BAR_HARVEST <= kTagBlock.last, "Meshlok's tags must stay in his block");

    // Text groups (creature_text 12237: new, he had none; S:739 "No stock text lines").
    enum MeshlokTexts : std::uint8_t
    {
        EMOTE_SOW       = 0,    // "%s scatters seed. Carry it away from him!" (spec text table)
        EMOTE_HARVEST   = 1,    // "%s lumbers toward a ripe pod." (spec text table)
        EMOTE_DEVOUR    = 2,    // "%s devours a pod sprouting at his feet." (this WP: designer question 2)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Tune
    // ----------------------------------------------------------------------------------------------------------------
    namespace Tune
    {
        inline constexpr std::uint32_t kWarnFloorMs = MaraudonRework::kWarnFloorMs;     // rule 7
        inline constexpr NH<std::uint32_t> kHealth = MaraudonRework::Health::kMeshlok;  // 130,000 / 240,000 (H's)
        inline constexpr NH<std::uint32_t> kPodHealth{ 2500, 6000 };                    // section 3.6

        // Sow (S:767-770, Build spec): every 15 s, the first at 8 s; a random player (the tank included; heroic
        // Bumper Crop: every fight player) carries a seed 6 s, it drops where they stand and a pod sprouts 3 s later.
        inline constexpr std::uint32_t kSowFirstMs = 8000;
        inline constexpr std::uint32_t kSowEveryMs = 15000;
        inline constexpr std::uint32_t kSeedCarryMs = 6000;
        inline constexpr std::uint32_t kSeedAuraMs = 6500;      // the debuff outlasts the carry; the landing takes it
        inline constexpr std::uint32_t kSproutDelayMs = 3000;
        inline constexpr NH<float> kSporesPct{ 8.f, 15.f };
        inline constexpr float kReachYd = 12.f;                 // a pod sprouting within this of him is eaten at once
        inline constexpr float kCarryRunOutYd = 15.f;           // the bots' RunOut: the reach plus 3 yd (he moves)
        inline constexpr float kSeedMarkYd = 3.f;               // the carried circle and the seed on the ground
        inline constexpr float kTankZoneYd = 17.f;              // the reach plus 5 yd (S:828-830)
        inline constexpr float kTankZoneSpreadCapYd = 10.f;     // heroic: the pile's spread added at most this much
        inline constexpr float kPileFromBossYd = 16.f;          // heroic: the stack spot, the reach plus 4 yd
        inline constexpr float kPileRadiusYd = 4.f;             // heroic: the stack's circle
        inline constexpr std::uint32_t kPileBearings = 12;      // heroic: bearings tried, 30 degrees apart

        // The pods (S:774-779): ripe 15 s after the sprout; 3% (heroic 4%) to every fight player every 3 s while one
        // lives, from its sprout.
        inline constexpr std::uint32_t kRipeMs = 15000;
        inline constexpr std::uint32_t kPulseEveryMs = 3000;
        inline constexpr NH<float> kPulsePct{ 3.f, 4.f };
        inline constexpr std::uint32_t kPodSafetyCap = 60;      // live pods; a sprout above it is refused and logged
        inline constexpr std::uint32_t kPodCorpseMs = 2000;     // a killed pod's body lies this long

        // Harvest (P4, the kit's Feast, BossWalks): he walks to the nearest ripe pod (or one that sprouted in his
        // reach) and eats it for 2 s: heals 8% (heroic 10%) and one Fattened stack.
        inline constexpr std::uint32_t kHarvestCastMs = 2000;
        inline constexpr NH<float> kHarvestHealPct{ 8.f, 10.f };
        inline constexpr float kMealReachYd = 3.f;
        inline constexpr std::uint32_t kMealApproachMs = 8000;  // the walk's limit (then placed beside it once)
        inline constexpr NH<std::uint32_t> kFattenedPct{ 15, 20 };
        // Normal: cap 4 (S:771). Heroic: no design cap (S:813); RB-121's ceiling is 40 stacks (eight whole missed
        // crops, the spec's two-minute fight), logged once when reached.
        inline constexpr NH<std::uint32_t> kFattenedCap{ 4, 40 };
        inline constexpr float kGrowthPerStack = 0.10f;          // "grows him 10% per stack" (S:860)
        inline constexpr NH<float> kGrowthCap{ 1.4f, 1.5f };     // the visual cap (heroic: designer question 4)

        // War Stomp (S:745, Build spec): a 2 s cast, 8 yd round him, 35% (heroic 60%) and Weakened, every 20 s. No
        // stun. The first at 14 s is this WP's (the spec names none): designer question 3.
        inline constexpr std::uint32_t kStompFirstMs = 14000;
        inline constexpr std::uint32_t kStompEveryMs = 20000;
        inline constexpr std::uint32_t kStompCastMs = 2000;
        inline constexpr float kStompYd = 8.f;
        inline constexpr NH<float> kStompPct{ 35.f, 60.f };

        // Strike (stock 13446, S:744): every 5 to 7 s on his target; the stock row's 1-5 s start, here 3 s.
        inline constexpr std::uint32_t kStrikeFirstMs = 3000;
        inline constexpr std::uint32_t kStrikeMinMs = 5000;
        inline constexpr std::uint32_t kStrikeMaxMs = 7000;

        inline constexpr std::uint32_t kRetryMs = 1000;         // a beat that found nobody, a bar the engine refused
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Pure rules (tests/mara_meshlok_test.cpp)
    // ----------------------------------------------------------------------------------------------------------------

    // The next beat: the old due plus the period, never sooner than half a period from now (a late beat does not
    // fire twice).
    constexpr std::uint64_t NextBeat(std::uint64_t due, std::uint64_t now, std::uint64_t period)
    {
        return std::max(due + period, now + period / 2);
    }

    // Seeds a Sow hands out: one (normal) or every fight player (heroic Bumper Crop); none with nobody.
    constexpr std::uint32_t SeedsPerSow(bool heroic, std::uint32_t players)
    {
        if (!players)
            return 0;
        return heroic ? players : 1;
    }

    // "A pod that sprouts within 12 yd of him is eaten at once" (S:778); a drop 12 yd or more out is safe.
    constexpr bool EatenAtOnce(float yardsFromHim)
    {
        return yardsFromHim < Tune::kReachYd;
    }

    constexpr bool PodRipe(std::uint64_t sproutMs, std::uint64_t now)
    {
        return now >= sproutMs + Tune::kRipeMs;
    }

    // A pod's first pulse is one period after its sprout.
    constexpr std::uint64_t FirstPulse(std::uint64_t sproutMs)
    {
        return sproutMs + Tune::kPulseEveryMs;
    }

    // Whether a pod draws him: a ripe one, or one that sprouted in his reach.
    constexpr bool WantsPod(bool ripe, bool eatNow)
    {
        return ripe || eatNow;
    }

    // Fattened's size: 1 + 10% a stack, never above the visual cap.
    constexpr float FattenedScale(std::uint32_t stacks, bool heroic)
    {
        float const grown = 1.f + Tune::kGrowthPerStack * float(stacks);
        return std::min(grown, Tune::kGrowthCap(heroic));
    }

    // The tank's hidden zone: 17 yd on the tank's seed, plus (heroic) how far the pile's farthest other seed lies from
    // it, so a tank who stands outside it keeps him 12 yd from every pod of the crop.
    constexpr float TankZoneRadius(float pileSpreadYd)
    {
        float const spread = std::clamp(pileSpreadYd, 0.f, Tune::kTankZoneSpreadCapYd);
        return Tune::kTankZoneYd + spread;
    }

    // The damage his Fattened stacks add, in percent (the aura stacks; this is for the log and the tests).
    constexpr std::uint32_t FattenedTotalPct(std::uint32_t stacks, bool heroic)
    {
        return Tune::kFattenedPct(heroic) * std::min(stacks, Tune::kFattenedCap(heroic));
    }
}

#endif

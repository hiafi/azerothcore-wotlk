/*
 * mod-dungeon-bosses, Zul'Gurub D8: The Edge of Madness (15082 to 15085), the pure, host-testable part (no engine
 * headers; tests/zg_edge_test.cpp). WP-D8 owns this file: the spell ids of its slice, its creatures, its texts, its
 * registry tags, every number of the fight (rule 12: health per player and every percent as `constexpr` here) and the
 * rules the engine side calls (the form order and clock, each form's beat table, the heroic schedule, what a death
 * leaves, the damage multiplier, the counts).
 *
 * Build spec: docs/dungeons/zul-gurub-rework.md "## The Edge of Madness (optional)" (EM1-EM17, rulings 6, 117-119);
 * HANDOFF section 3.7.8, sections 3.5 rules 1-40, 3.6, 3.8 (NAVMESH 8: the terrace), section 7 #17 A (the fight
 * centered on the brazier, the Illusions from a ring 35-40 yd out), Df-12, Df-16, Df-17, Df-32, Df-36 and section 10.
 * No hard mode (ruling 4).
 */

#ifndef MOD_DUNGEON_BOSSES_ZG_EDGEOFMADNESS_LOGIC_H
#define MOD_DUNGEON_BOSSES_ZG_EDGEOFMADNESS_LOGIC_H

#include "ZulGurubRework.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace ZgEdge
{
    using ZulGurubRework::IdRange;
    using ZulGurubRework::Point3;

    std::uint32_t constexpr kSlot = ZulGurubRework::DATA_EDGE_OF_MADNESS;
    std::uint32_t constexpr kEntry = ZulGurubRework::NPC_GRILEK;
    char constexpr kKey[] = "edge";
    // The raid frame is bound in wave 2 (ZulGurubRework.h kSlotWave, behind kWave2Bound).
    std::uint32_t constexpr kWave = 2;

    // Every spell of this WP sits in this slice, every new creature in this range (ZulGurubRework.h; ids.yaml
    // reservation `zul_gurub`).
    inline constexpr IdRange kSpellSlice = ZulGurubRework::kSpellsEdge;
    inline constexpr IdRange kCreatureRange = ZulGurubRework::kCreaturesEdge;

    // ---- spells (apps/dbc-tools source/npcs/zul_gurub/edge.py declares the same ids; its test pins them) ----
    enum Spells : std::uint32_t
    {
        SPELL_CREDIT            = kSpellSlice.first + 0,    // Df-17: ZulGurubRework::SPELL_EDGE_CREDIT (the instance)
        SPELL_FORM_FLASH        = kSpellSlice.first + 1,    // EM1 the brazier's flare on the body (SV 7059)
        SPELL_AVATAR            = kSpellSlice.first + 2,    // EM2 Gri'lek's form: huge (SV 7304)
        SPELL_PREY              = kSpellSlice.first + 3,    // EM2 the chase mark on the prey (SV 3239)
        SPELL_CATCH_HIT         = kSpellSlice.first + 4,    // EM2 what he reaches: 90% (H kills), a custom value
        SPELL_ROOTS             = kSpellSlice.first + 5,    // EM3 Entangling Roots on the prey, Magic (SV 38)
        SPELL_TREMOR_HIT        = kSpellSlice.first + 6,    // EM4 Ground Tremor: resolve copy, Nature (SV 858)
        SPELL_TREMOR_STUN       = kSpellSlice.first + 7,    // EM4 the 2 s stun rider
        SPELL_SWEEP             = kSpellSlice.first + 8,    // EM5 Sweeping Strikes: a swing on each of the two nearest
        SPELL_LUCID             = kSpellSlice.first + 9,    // EM6 the Lucid (SV 4381)
        SPELL_SLEEP             = kSpellSlice.first + 10,   // EM6 the dream (SV 87): asleep until a Lucid reaches you
        SPELL_WAKE              = kSpellSlice.first + 11,   // EM6 the wake flare on the sleeper (SV 841, look only)
        SPELL_ILLUSION_HIT      = kSpellSlice.first + 12,   // EM7 a Nightmare Illusion reaches a sleeper: 60%
        SPELL_ILLUSION_RISE     = kSpellSlice.first + 13,   // EM7 an Illusion rises (SV 2639, look only)
        SPELL_CHAIN_BURN        = kSpellSlice.first + 14,   // EM8 the 2.5 s cast to interrupt (Shadow, SV 7309)
        SPELL_CHAIN_BURN_HIT    = kSpellSlice.first + 15,   // EM8 the burn on each of the three (look; mana by script)
        SPELL_BLADES_HIT        = kSpellSlice.first + 16,   // EM9 Thousand Blades on the rest in 5 yd (resolve copy)
        SPELL_VANISH            = kSpellSlice.first + 17,   // EM10 Renataki vanishes (SV 255, look only)
        SPELL_AMBUSH_HIT        = kSpellSlice.first + 18,   // EM10 Ambush on the rest within 8 yd (resolve copy)
        SPELL_GOUGE             = kSpellSlice.first + 19,   // EM11 Gouge: 2 s on his tank (SV 256)
        SPELL_CLOUD_TICK        = kSpellSlice.first + 20,   // EM12 Lightning Cloud: resolve copy, Nature
        SPELL_CLOUD_LOOK        = kSpellSlice.first + 21,   // EM12 the 8 yd cloud on a stalker (effect 27, SV 986)
        SPELL_FORKED_BAR        = kSpellSlice.first + 22,   // EM13 the 2 s bar at the target (not interruptible)
        SPELL_FORKED_HIT        = kSpellSlice.first + 23,   // EM13 Forked Lightning: resolve copy, Nature (SV 944)
        SPELL_CHAIN_HIT         = kSpellSlice.first + 24,   // EM14 Chain Lightning: 15% (H 20%) a custom value (SV 36)
        SPELL_SHARED_MADNESS    = kSpellSlice.first + 25,   // EM15 (H) two champions within 15 yd: +50% damage done
        SPELL_MADNESS           = kSpellSlice.first + 26,   // EM16 (H) +20% damage done a stack, a stack a death
        SPELL_IRON_BLOOD        = kSpellSlice.first + 27,   // EM16 (H) Gri'lek's legacy: 25% less damage taken
        SPELL_HARD_ENRAGE       = kSpellSlice.first + 28,   // EM17 +300% damage done
        SPELL_BLADES_STRIKE     = kSpellSlice.first + 29,   // EM9 the blade on its own target, a custom value
        SPELL_AMBUSH_STRIKE     = kSpellSlice.first + 30,   // EM10 Ambush on the mark itself, a custom value
    };
    std::uint32_t constexpr kSpellCount = 31;
    // Kept stock (rule 22: the spec keeps it): Hazza'rah's Earth Shock on his tank.
    std::uint32_t constexpr kStockEarthShock = 24685;

    // ---- creatures (edge.py; the four stock entries are the champions, 15082 the encounter's body) ----
    enum Creatures : std::uint32_t
    {
        NPC_HAZZARAH_H  = kCreatureRange.first + 0,     // 301473 heroic: Hazza'rah's own body (npc_zg_edge_champion)
        NPC_RENATAKI_H  = kCreatureRange.first + 1,     // 301474 heroic: Renataki's own body
        NPC_WUSHOOLAY_H = kCreatureRange.first + 2,     // 301475 heroic: Wushoolay's own body
        NPC_ILLUSION    = kCreatureRange.first + 3,     // 301476 Nightmare Illusion (5,000 flat; npc_zg_edge_illusion)
        NPC_CLOUD       = kCreatureRange.first + 4,     // 301477 a Lightning Cloud's stalker (look only)
    };
    std::uint32_t constexpr kCreatureCount = 5;         // 301478-301480 spare

    // ---- the champions: the order of the forms (normal) and of the bodies (heroic) ----
    enum class Champion : std::uint8_t
    {
        Grilek      = 0,
        Hazzarah    = 1,
        Renataki    = 2,
        Wushoolay   = 3,
    };
    std::size_t constexpr kChampions = 4;

    inline constexpr std::array<std::uint32_t, kChampions> kStockEntry = { {
        ZulGurubRework::NPC_GRILEK, ZulGurubRework::NPC_HAZZARAH, ZulGurubRework::NPC_RENATAKI,
        ZulGurubRework::NPC_WUSHOOLAY } };
    // Heroic: Gri'lek is the encounter's body (the summoned 15082, the raid frame); the other three are its own
    // bodies, separate entries so their deaths never write the slot (STAGE-D8 report, decision 1).
    inline constexpr std::array<std::uint32_t, kChampions> kHeroicEntry = { {
        ZulGurubRework::NPC_GRILEK, NPC_HAZZARAH_H, NPC_RENATAKI_H, NPC_WUSHOOLAY_H } };

    inline constexpr std::array<char const*, kChampions> kChampionKeys = { { "grilek", "hazzarah", "renataki",
        "wushoolay" } };

    constexpr std::size_t Index(Champion c) { return static_cast<std::size_t>(c); }

    constexpr std::optional<Champion> ChampionOfEntry(std::uint32_t entry)
    {
        for (std::size_t i = 0; i < kChampions; ++i)
            if (kStockEntry[i] == entry || kHeroicEntry[i] == entry)
                return static_cast<Champion>(i);
        return std::nullopt;
    }

    // The Nightmare Illusions' four stock looks (apps/dbc-tools _visuals.py DISPLAY_ILLUSION_FELGUARD, _LASHER, _WIGHT,
    // _TREX; the DT test pins them): one at random a rise.
    inline constexpr std::array<std::uint32_t, 4> kIllusionDisplays = { { 15301, 15296, 15297, 5240 } };

    // ---- texts (creature_text; the D8 rev; none of the four had a stock line, so the groups start at 0, rule 35) ----
    enum Texts : std::uint8_t
    {
        TEXT_BRAZIER        = 0,    // 15082: "The brazier roars. Four names burn on the tablets." (emote)
        TEXT_FORM           = 1,    // 15082-15085: the form's yell as it takes the body
        TEXT_CHASE          = 2,    // 15082: "%s turns toward $n!" (emote)
        TEXT_SLEEP          = 3,    // 15083, 301473: "%s begins to weave a dream. The Lucid stay awake!" (emote)
        TEXT_ENRAGE         = 4,    // 15082-15085: "The madness is complete!" (emote)
        TEXT_DEATH          = 5,    // (H) 15082, 301473-301475: "%s falls, and the others take up the madness!"
        TEXT_BRAZIER_DREAM  = 6,    // (H) 15082: the Sleep from the brazier once Hazza'rah is dead (emote)
    };

    // ---- registry tags (block 350-369 of mod-boss-mechanics ZulGurubDrillTags.h, kZgFirstEdgeTag; tag = 349 + the
    // EM number where one shape is the mechanic; extra shapes take the top of the block; a shared-file request adds
    // them to the BM header and its bar arrays) ----
    std::uint32_t constexpr kFirstTag = 350;
    std::uint32_t constexpr TAG_AVATAR = 351;           // EM2 the moving Zone on Gri'lek (his prey keeps out)
    std::uint32_t constexpr TAG_TREMOR = 353;           // EM4 Ground Tremor: Circle 15 on the caster
    std::uint32_t constexpr TAG_LUCID = 355;            // EM6 a sleeper: Stack 3 yd for the Lucid (bots only)
    std::uint32_t constexpr TAG_BLADES = 358;           // EM9 Thousand Blades: the Spread
    std::uint32_t constexpr TAG_AMBUSH = 359;           // EM10 Ambush: the mark's RunOut of 8 yd (the others' hit)
    std::uint32_t constexpr TAG_CLOUD = 361;            // EM12 Lightning Cloud: the ZoneSet
    std::uint32_t constexpr TAG_FORKED = 362;           // EM13 Forked Lightning: the cone
    std::uint32_t constexpr TAG_PREY_RUN = 367;         // EM2 the prey's RunOut (bots only, no damage)
    std::uint32_t constexpr TAG_PARK = 369;             // the tanks' spots (Park, bots only, no failure)
    std::uint32_t constexpr kLastTag = 369;

    // ---- the terrace (NAVMESH 8; HANDOFF section 3.8, section 7 #17 A): 6,113 sq yd, 83 by 96, z 59 to 68 ----
    inline constexpr Point3 kBrazier = ZulGurubRework::kEdgeBrazier;
    inline constexpr Point3 kCentroid{ -11880.8f, -1878.8f, 64.0f, 0.f };                  // [NM]
    float constexpr kTerraceRadiusYd = 40.f;    // the bots' bounds (a circle on the centroid inside the 83 by 96)
    float constexpr kArenaRadiusYd = 60.f;      // the leash (the whole terrace and its south exits)
    float constexpr kTerraceZMin = 56.f;
    float constexpr kTerraceZMax = 74.f;
    float constexpr kFightRangeYd = 70.f;       // a player of the fight: within this of the brazier, rule 14
    float constexpr kFightZToleranceYd = 10.f;
    // Normal: the tank holds the body by the brazier (6 yd toward the centroid, clearance 10.8 [NM]).
    inline constexpr Point3 kNormalTankSpot{ -11884.1f, -1884.6f, 64.2f, 0.f };
    // Heroic: Hazza'rah and Renataki 20 and 22 yd from the brazier, 41.9 yd apart (clearance 13 [NM]); Wushoolay 4 yd
    // north of the brazier: 19.7 and 22.7 yd from their spots, past Shared madness's 15 yd; healers at the brazier
    // reach all three (rule 18).
    inline constexpr Point3 kHazzarahSpot{ -11883.6f, -1870.1f, 63.8f, 4.71f };
    inline constexpr Point3 kRenatakiSpot{ -11889.0f, -1911.7f, 65.3f, 1.57f };
    inline constexpr Point3 kWushoolaySpot{ -11883.1f, -1889.8f, 64.4f, 3.14f };
    float constexpr kParkRadiusYd = 5.f;
    // Section 7 #17 A: the Illusions rise from a ring 35-40 yd out from the brazier, on floor at least 2 yd from any
    // edge or drop [NM, 10 degree bearings, 25 of 36 on floor]. The south (bearings 140-160, 210-240) is the exits.
    std::size_t constexpr kRingPoints = 25;
    inline constexpr Point3 kIllusionRing[kRingPoints] = {
        { -11850.1f, -1889.8f, 64.7f, 0.f }, { -11849.7f, -1883.2f, 64.8f, 0.f }, { -11851.4f, -1876.8f, 64.5f, 0.f },
        { -11854.2f, -1870.8f, 64.0f, 0.f }, { -11858.0f, -1865.4f, 64.0f, 0.f }, { -11862.7f, -1860.7f, 64.7f, 0.f },
        { -11868.1f, -1856.9f, 64.1f, 0.f }, { -11874.1f, -1854.1f, 64.1f, 0.f }, { -11880.5f, -1852.4f, 63.9f, 0.f },
        { -11887.1f, -1851.8f, 63.3f, 0.f }, { -11893.7f, -1852.4f, 63.2f, 0.f }, { -11900.1f, -1854.1f, 63.4f, 0.f },
        { -11906.1f, -1856.9f, 63.4f, 0.f }, { -11911.5f, -1860.7f, 63.4f, 0.f }, { -11921.6f, -1883.7f, 65.4f, 0.f },
        { -11921.6f, -1895.9f, 65.8f, 0.f }, { -11921.9f, -1902.5f, 66.1f, 0.f }, { -11899.1f, -1922.7f, 66.2f, 0.f },
        { -11893.5f, -1926.2f, 66.7f, 0.f }, { -11887.1f, -1924.8f, 66.4f, 0.f }, { -11874.1f, -1925.5f, 65.9f, 0.f },
        { -11858.0f, -1914.2f, 64.6f, 0.f }, { -11854.2f, -1908.8f, 64.4f, 0.f }, { -11854.2f, -1901.8f, 64.3f, 0.f },
        { -11850.7f, -1896.2f, 64.5f, 0.f },
    };

    namespace Tune
    {
        // Health per player (Build spec): the body 310,000 on normal (6.2 million at 20); on heroic each of the four
        // 89,000 (7.12 million at 20). Nightmare Illusions 5,000 flat.
        std::uint32_t constexpr kHealthPerPlayer = 310000;
        std::uint32_t constexpr kHeroicHealthPerPlayer = 89000;
        std::uint32_t constexpr kIllusionHealth = 5000;

        // EM1 the forms (normal): every 45 s in a fixed order, 3 s with no attacks at each change.
        std::uint32_t constexpr kFormMs = 45000;
        std::uint32_t constexpr kPauseMs = 3000;

        // EM2 Avatar: three chases a form (H without a break, a new prey every 15 s), 15 s each, at half a player's
        // run speed; what he reaches takes 90% (H: killed) and is thrown 20 yd toward the brazier.
        std::uint32_t constexpr kChaseMs = 15000;
        std::uint32_t constexpr kHeroicFirstChaseMs = 1000;
        float constexpr kAvatarRunPct = 50.f;
        float constexpr kCatchPct = 90.f;
        float constexpr kHeroicCatchPct = 1000.f;      // "kills what he reaches": ten times the reference row
        float constexpr kThrowSpeedXY = 25.f;           // about 20 yd (0.83 s in the air at 8 up)
        float constexpr kThrowSpeedZ = 8.f;
        float constexpr kAvatarZoneYd = 8.f;            // the prey's keep-out circle on him (bots)
        float constexpr kPreyRunYd = 10.f;
        std::uint32_t constexpr kCatchCheckMs = 250;
        // EM3 Entangling Roots: 5 s into each chase, until dispelled (Magic) or the chase ends.
        std::uint32_t constexpr kRootsAfterMs = 5000;
        // EM4 Ground Tremor: every 12 s, 2 s warning, 15 yd on the caster, 40% and a 2 s stun.
        std::uint32_t constexpr kTremorEveryMs = 12000;
        std::uint32_t constexpr kTremorWarnMs = 2000;
        float constexpr kTremorRadiusYd = 15.f;
        float constexpr kTremorPct = 40.f;
        // EM5 Sweeping Strikes: a swing on each of the two players nearest him every 2 s.
        std::uint32_t constexpr kSweepEveryMs = 2000;
        std::uint32_t constexpr kSweepTargets = 2;
        float constexpr kSweepRangeYd = 8.f;

        // EM6 Sleep and the Lucid: 1 Lucid per 5; 3 s later everyone else asleep for up to 10 s (H: until woken); a
        // Lucid wakes a sleeper within 3 yd.
        std::uint32_t constexpr kLucidPerK = 5;
        std::uint32_t constexpr kSleepWarnMs = 3000;
        std::uint32_t constexpr kSleepMs = 10000;
        float constexpr kWakeRadiusYd = 3.f;
        std::uint32_t constexpr kWakeCheckMs = 250;
        // EM7 Nightmare Illusions: 1 per 5 with each Sleep, from the ring, walking at the sleepers (about 6 s from
        // 35 yd: 85% of a player's run); one that reaches a sleeper hits for 60% and fades; none left asleep: it fades.
        std::uint32_t constexpr kIllusionPerK = 5;
        float constexpr kIllusionRunPct = 85.f;
        float constexpr kIllusionPct = 60.f;
        float constexpr kIllusionReachYd = 2.5f;
        std::uint32_t constexpr kIllusionFadeMs = 1500;
        // EM8 Chain Burn: a 2.5 s cast every 15 s burning mana on three players; interrupt. The burn is a named
        // switch (the spec gives none; STAGE-D8 designer question 3): 10% of each one's maximum mana.
        std::uint32_t constexpr kChainBurnCastMs = 2500;
        std::uint32_t constexpr kChainBurnEveryMs = 15000;
        std::uint32_t constexpr kChainBurnTargets = 3;
        float constexpr kChainBurnManaPct = 10.f;
        // Earth Shock (stock 24685) on his tank.
        std::uint32_t constexpr kEarthShockEveryMs = 8000;

        // EM9 Thousand Blades: every 15 s, 1 per 3, 2 s warning, 5 yd, 30% (H 40%).
        std::uint32_t constexpr kBladesPerK = 3;
        std::uint32_t constexpr kBladesEveryMs = 15000;
        std::uint32_t constexpr kBladesWarnMs = 2000;
        float constexpr kBladesRadiusYd = 5.f;
        float constexpr kBladesPct = 30.f;
        float constexpr kHeroicBladesPct = 40.f;
        // EM10 Ambush: every 20 s he vanishes 3 s and lands on a marked player: 50% (H 70%) within 8 yd.
        std::uint32_t constexpr kAmbushEveryMs = 20000;
        std::uint32_t constexpr kAmbushWarnMs = 3000;
        float constexpr kAmbushRadiusYd = 8.f;
        float constexpr kAmbushPct = 50.f;
        float constexpr kHeroicAmbushPct = 70.f;
        // EM11 Gouge: 2 s on his tank after each Ambush; the other tank takes him (H: the tanks trade).
        std::uint32_t constexpr kGougeMs = 2000;

        // EM12 Lightning Cloud: every 15 s, 1 per 5 on random players' spots, 2 s warning, 8 yd, 20% (H 30%) a second,
        // lasting 30 s (they outlast the form).
        std::uint32_t constexpr kCloudPerK = 5;
        std::uint32_t constexpr kCloudEveryMs = 15000;
        std::uint32_t constexpr kCloudWarnMs = 2000;
        std::uint32_t constexpr kCloudLifeMs = 30000;
        std::uint32_t constexpr kCloudTickMs = 1000;
        float constexpr kCloudRadiusYd = 8.f;
        float constexpr kCloudPct = 20.f;
        float constexpr kHeroicCloudPct = 30.f;
        // EM13 Forked Lightning: every 12 s at a random player, 2 s warning, a 40 yd cone, 50% (H 70%). The cone's
        // width is not in the spec: a named switch (STAGE-D8 designer question 4).
        std::uint32_t constexpr kForkedEveryMs = 12000;
        std::uint32_t constexpr kForkedWarnMs = 2000;
        float constexpr kForkedLengthYd = 40.f;
        float constexpr kForkedAngleDeg = 60.f;
        float constexpr kForkedPct = 50.f;
        float constexpr kHeroicForkedPct = 70.f;
        // EM14 Chain Lightning: every 10 s, 15% (H 20%) to everyone.
        std::uint32_t constexpr kChainEveryMs = 10000;
        float constexpr kChainPct = 15.f;
        float constexpr kHeroicChainPct = 20.f;

        // EM15 Shared madness (H): two champions within 15 yd deal 50% more damage.
        float constexpr kSharedRadiusYd = 15.f;
        float constexpr kSharedPct = 50.f;
        // EM16 (H): each death gives every survivor a stack of Madness, 20% more damage, no cap (three deaths at most:
        // four bodies, so 3 stacks is the ceiling, rule 26); Gri'lek's legacy is 25% less damage taken.
        float constexpr kMadnessPct = 20.f;
        std::uint32_t constexpr kMadnessMaxStacks = 3;
        float constexpr kIronBloodPct = 25.f;
        // EM17 the hard enrage: 6:45, the end of the ninth form: +300% damage done.
        std::uint32_t constexpr kEnrageMs = 405000;
        float constexpr kEnragePct = 300.f;

        // The heroic schedule (SPEC "Heroic"): the first of each and its period, from the pull.
        std::uint32_t constexpr kHeroicTremorFirstMs = 2000;
        std::uint32_t constexpr kHeroicSleepFirstMs = 20000;
        std::uint32_t constexpr kHeroicSleepEveryMs = 45000;
        std::uint32_t constexpr kHeroicLucidMs = 45000;         // a heroic Lucid stays Lucid until the next Sleep
        std::uint32_t constexpr kHeroicCloudFirstMs = 5000;
        std::uint32_t constexpr kHeroicBladesFirstMs = 10000;
        std::uint32_t constexpr kHeroicAmbushFirstMs = 12000;
        std::uint32_t constexpr kHeroicForkedFirstMs = 8000;
        std::uint32_t constexpr kHeroicChainFirstMs = 10000;
        std::uint32_t constexpr kHeroicChainBurnFirstMs = 6000;
        std::uint32_t constexpr kHeroicEarthShockFirstMs = 4000;

        std::uint32_t constexpr kParkMs = 20000;
        std::uint32_t constexpr kParkRenewMs = 15000;
    }

    // ---- the normal forms (EM1) ----

    // The form in force `ms` into the fight: Gri'lek, Hazza'rah, Renataki, Wushoolay, and round again.
    constexpr Champion FormAt(std::uint32_t ms)
    {
        return static_cast<Champion>((ms / Tune::kFormMs) % kChampions);
    }

    constexpr std::uint32_t FormIndexAt(std::uint32_t ms)
    {
        return ms / Tune::kFormMs;
    }

    constexpr std::uint32_t FormStartMs(std::uint32_t index)
    {
        return index * Tune::kFormMs;
    }

    // One beat of a form's table, relative to the form's start (rule 30: "when do these beats meet" is the test's
    // table and the report's).
    struct Beat
    {
        std::uint32_t firstMs = 0;
        std::uint32_t everyMs = 0;      // 0: once
    };

    // The normal beats per form (the first falls after the 3 s pause; none starts past the form's end).
    namespace NormalBeats
    {
        // Gri'lek: chases at 3, 18 and 33 (the last clipped at 45); the Tremor's warning at 5, 17, 29 and 41.
        inline constexpr Beat kChase{ Tune::kPauseMs, Tune::kChaseMs };
        inline constexpr Beat kTremor{ 5000, Tune::kTremorEveryMs };
        // Hazza'rah: Earth Shock at 4 and every 8; Chain Burn bars at 6, 21 and 36; the Lucid at 10 and 30 (the Sleep
        // 3 s later; it ends 10 s after: 23 and 43).
        inline constexpr Beat kEarthShock{ 4000, Tune::kEarthShockEveryMs };
        inline constexpr Beat kChainBurn{ 6000, Tune::kChainBurnEveryMs };
        inline constexpr Beat kLucid{ 10000, 20000 };
        // Renataki: Thousand Blades at 5, 20 and 35; Ambush at 12 and 32 (he lands 3 s later, then Gouge).
        inline constexpr Beat kBlades{ 5000, Tune::kBladesEveryMs };
        inline constexpr Beat kAmbush{ 12000, Tune::kAmbushEveryMs };
        // Wushoolay: clouds at 4, 19 and 34; the cone at 8, 20 and 32; Chain Lightning at 10, 20, 30 and 40.
        inline constexpr Beat kCloud{ 4000, Tune::kCloudEveryMs };
        inline constexpr Beat kForked{ 8000, Tune::kForkedEveryMs };
        inline constexpr Beat kChain{ 10000, Tune::kChainEveryMs };
    }

    // The n-th time (0-based) of `beat` inside a form, nullopt past the form's end (a beat whose resolve would run past
    // the end, `tailMs`, is dropped too: nothing of a form but its clouds outlasts it, ruling 118).
    constexpr std::optional<std::uint32_t> BeatTime(Beat const& beat, std::uint32_t n, std::uint32_t tailMs = 0)
    {
        std::uint32_t const at = beat.firstMs + n * beat.everyMs;
        if ((n > 0 && !beat.everyMs) || at + tailMs > Tune::kFormMs)
            return std::nullopt;
        return at;
    }

    // How many times `beat` runs in one form.
    constexpr std::uint32_t BeatsInForm(Beat const& beat, std::uint32_t tailMs = 0)
    {
        std::uint32_t n = 0;
        while (BeatTime(beat, n, tailMs))
            ++n;
        return n;
    }

    // The next time of a periodic clock at or after `now`, from `first` every `every` (absolute fight ms).
    constexpr std::uint32_t NextOf(std::uint32_t first, std::uint32_t every, std::uint32_t now)
    {
        if (now <= first || !every)
            return first;
        return first + ((now - first + every - 1) / every) * every;
    }

    // ---- counts (rule 11: 1 per k of the clamped held count, re-read per cast) ----

    // DungeonKit RaidCount::Targets: max(1, round(Clamp(held) / k)), round half up; Clamp 10..40.
    constexpr std::uint32_t PerK(std::uint32_t held, std::uint32_t k)
    {
        std::uint32_t const n = std::clamp<std::uint32_t>(held, 10, 40);
        return k ? std::max<std::uint32_t>(1, (2 * n + k) / (2 * k)) : 1;
    }

    // ---- heroic: what a death leaves (EM16) ----

    // The mechanics of the four kits. A champion's signature outlives it (its legacy); the rest end with it.
    enum class Kit : std::uint8_t
    {
        Chase,          // Gri'lek: Avatar, the prey, Roots, Sweeping Strikes
        Tremor,         // Gri'lek's signature: every survivor casts it once he is dead
        Sleep,          // Hazza'rah's signature: Sleep and the Illusions, from the brazier once he is dead
        ChainBurn,      // Hazza'rah: Chain Burn and Earth Shock
        Blades,         // Renataki's signature: from every survivor in turn once he is dead
        Ambush,         // Renataki: Ambush and Gouge
        Clouds,         // Wushoolay's signature
        Storm,          // Wushoolay: Forked Lightning and Chain Lightning
    };

    constexpr Champion OwnerOf(Kit kit)
    {
        switch (kit)
        {
            case Kit::Chase:
            case Kit::Tremor:
                return Champion::Grilek;
            case Kit::Sleep:
            case Kit::ChainBurn:
                return Champion::Hazzarah;
            case Kit::Blades:
            case Kit::Ambush:
                return Champion::Renataki;
            default:
                return Champion::Wushoolay;
        }
    }

    constexpr bool IsSignature(Kit kit)
    {
        return kit == Kit::Tremor || kit == Kit::Sleep || kit == Kit::Blades || kit == Kit::Clouds;
    }

    // Heroic: does `kit` run with this set of living champions (bit = Champion)? Its owner alive, or its owner dead
    // and the kit a signature (the legacy), while anyone is still standing.
    constexpr bool KitRuns(Kit kit, std::uint32_t aliveMask)
    {
        if (!aliveMask)
            return false;
        bool const ownerAlive = (aliveMask >> Index(OwnerOf(kit))) & 1u;
        return ownerAlive || IsSignature(kit);
    }

    constexpr std::uint32_t AliveCount(std::uint32_t aliveMask)
    {
        std::uint32_t n = 0;
        for (std::size_t i = 0; i < kChampions; ++i)
            n += (aliveMask >> i) & 1u;
        return n;
    }

    std::uint32_t constexpr kAllAlive = (1u << kChampions) - 1;

    // Madness stacks on a survivor: one a death (no cap; three at most).
    constexpr std::uint32_t MadnessStacks(std::uint32_t aliveMask)
    {
        return std::min<std::uint32_t>(std::uint32_t(kChampions) - AliveCount(aliveMask), Tune::kMadnessMaxStacks);
    }

    // The damage multiplier on a champion's hits (the percent hits ignore caster modifiers, rule 2, so the script
    // applies what the auras show): +20% a Madness stack (one aura, its stacks add), times 1.5 with Shared madness,
    // times 4 enraged, as the auras' MOD_DAMAGE_PERCENT_DONE amounts multiply each other in the core.
    constexpr float DamageMultiplier(std::uint32_t madness, bool shared, bool enraged)
    {
        float m = 1.f + Tune::kMadnessPct / 100.f * float(madness);
        if (shared)
            m *= 1.f + Tune::kSharedPct / 100.f;
        if (enraged)
            m *= 1.f + Tune::kEnragePct / 100.f;
        return m;
    }

    // Percent hits by difficulty.
    constexpr float BladesPct(bool heroic) { return heroic ? Tune::kHeroicBladesPct : Tune::kBladesPct; }
    constexpr float AmbushPct(bool heroic) { return heroic ? Tune::kHeroicAmbushPct : Tune::kAmbushPct; }
    constexpr float CloudPct(bool heroic) { return heroic ? Tune::kHeroicCloudPct : Tune::kCloudPct; }
    constexpr float ForkedPct(bool heroic) { return heroic ? Tune::kHeroicForkedPct : Tune::kForkedPct; }
    constexpr float ChainPct(bool heroic) { return heroic ? Tune::kHeroicChainPct : Tune::kChainPct; }
    constexpr float CatchPct(bool heroic) { return heroic ? Tune::kHeroicCatchPct : Tune::kCatchPct; }

    // EM6: how long a sleeper's guidance for the bots (a Stack the Lucid walk to) lives: one Sleep on normal; on heroic
    // one round, after which the next round's Lucid get a new Stack for every sleeper still asleep (R-W2-A M1: a
    // heroic sleep has no timer, so a sleeper left at the round's end is guided again, never forgotten).
    constexpr std::uint32_t SleeperStackMs(bool heroic)
    {
        return heroic ? Tune::kHeroicSleepEveryMs : Tune::kSleepMs;
    }

    // ---- places ----

    inline float Dist2d(float ax, float ay, float bx, float by)
    {
        return std::hypot(ax - bx, ay - by);
    }

    // The ring point nearest (x, y) not in `taken` (a bit per point); nullopt when every point is taken.
    inline std::optional<std::size_t> NearestRingPoint(float x, float y, std::uint32_t taken)
    {
        std::optional<std::size_t> best;
        float bestD = 0.f;
        for (std::size_t i = 0; i < kRingPoints; ++i)
        {
            if ((taken >> i) & 1u)
                continue;
            float const d = Dist2d(kIllusionRing[i].x, kIllusionRing[i].y, x, y);
            if (!best || d < bestD)
            {
                best = i;
                bestD = d;
            }
        }
        return best;
    }

    // The throw's push origin (EM2): a point behind the caught player on the far side from the brazier, so the knock
    // carries them toward it (onto the terrace: 94% floor within 30 yd of it [NM]). Within 4 yd of the brazier the
    // push runs away from Gri'lek instead (`gx`, `gy`).
    struct Push
    {
        float x = 0.f;
        float y = 0.f;
    };

    inline Push ThrowOrigin(float px, float py, float gx, float gy)
    {
        float const d = Dist2d(px, py, kBrazier.x, kBrazier.y);
        if (d < 4.f)
            return Push{ gx, gy };
        // origin = p + (p - b) / |p - b|: the knock runs from the origin through p, toward the brazier.
        return Push{ px + (px - kBrazier.x) / d, py + (py - kBrazier.y) / d };
    }
}

#endif

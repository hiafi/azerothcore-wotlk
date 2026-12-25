/*
 * mod-dungeon-bosses, Molten Core (map 409): the shared ids, boss slots, data ids, the instance's pure rules (the
 * seven brands and their runes, dousing, the brand cycle, the latch at Ragnaros's pull, the embers, the brand chest,
 * Majordomo's arrival, the hard mode verdict), the rooms and the save string of the Molten Core build
 * (.agents/plans/molten-core-build/molten-core-build.HANDOFF.md sections 3.1 to 3.8, 3.11, 3.12, 7.7 and the user
 * rulings of section 10; build spec docs/dungeons/molten-core-rework.md, whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: MoltenCoreShared.h (texts, log lines, embers, the chest, the accessors), KT-MC's
 * MoltenCoreKit.h (McRaidBossAI), Brands.h (BrandDirector) and Trash.h, and the raid frame Kit/DungeonKitRaid.h.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning in its own <Boss>Logic.h, and asks for a change here
 * in its report ("Shared-file request").
 *
 * Mirrored stock code (AGENTS.md credit rule): the ids, the slots, the Majordomo positions and the "Majordomo is due"
 * rule come from the stock instance (src/server/scripts/EasternKingdoms/BlackrockMountain/MoltenCore/, untouched);
 * its authors are credited in instance_molten_core_rework.cpp.
 *
 * THE BRANDS. Each of the seven rune bosses leaves a brand when it dies. On normal the instance douses its rune at the
 * kill, so normal never holds one. On heroic the rune burns on until a living player clicks it (section 7.7 a, b).
 *   held     heroic, the boss's slot DONE, its rune not doused (HeldMask)
 *   latched  the held set at Ragnaros's pull, kept for that attempt: the hard mode, his embers and the brand chest
 *            read it, so his taking the brands back in the hard mode changes nothing owed (section 3.11)
 *   bit      1 << Brand, in the order of the boss slots 1 to 7 (Kress = bit 0 .. Theri = bit 6); a full raid is 0x7F
 *   cycle    the held brands in the order their bosses were killed, one after another, the position kept between pulls
 *            (section 7.7 c): the save holds the last brand fired, and NextBrand gives the one after it
 */

#ifndef MOD_DUNGEON_BOSSES_MOLTEN_CORE_REWORK_H
#define MOD_DUNGEON_BOSSES_MOLTEN_CORE_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace MoltenCoreRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapMoltenCore = 409;

    // The stock script name (instance_template row 409 is untouched): this build's instance replaces the stock one at
    // load, and stays the name every GetReworkAI checks.
    char constexpr kInstanceScriptName[] = "instance_molten_core";
    char constexpr kRuneScriptName[] = "go_mcore_rune";
    char constexpr kTestCommand[] = "dbtest mc";
    char constexpr kLogDungeon[] = "mc";        // "mc <key> <mechanic> ..." in module.dungeonbosses

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (stock molten_core.h, the DungeonEncounter bits 0 to 9 in the same order)
    // ----------------------------------------------------------------------------------------------------------------
    enum Slot : std::uint32_t
    {
        SLOT_LUCIFRON       = 0,
        SLOT_MAGMADAR       = 1,
        SLOT_GEHENNAS       = 2,
        SLOT_GARR           = 3,
        SLOT_SHAZZRAH       = 4,
        SLOT_GEDDON         = 5,
        SLOT_SULFURON       = 6,
        SLOT_GOLEMAGG       = 7,
        SLOT_MAJORDOMO      = 8,
        SLOT_RAGNAROS       = 9,
    };
    std::uint32_t constexpr kBossCount = 10;

    inline std::array<char const*, kBossCount> constexpr kBossNames{ { "Lucifron", "Magmadar", "Gehennas", "Garr",
        "Shazzrah", "Baron Geddon", "Sulfuron Harbinger", "Golemagg the Incinerator", "Majordomo Executus",
        "Ragnaros" } };
    // The log and `.dbtest mc` keys.
    inline std::array<char const*, kBossCount> constexpr kBossKeys{ { "lucifron", "magmadar", "gehennas", "garr",
        "shazzrah", "geddon", "sulfuron", "golemagg", "majordomo", "ragnaros" } };
    char constexpr kHardModeKey[] = "runes";    // D10H's log key; its table hangs under `.dbtest mc runes`
    char constexpr kTrashKey[] = "trash";

    // ----------------------------------------------------------------------------------------------------------------
    // Stock entries
    // ----------------------------------------------------------------------------------------------------------------
    enum Npc : std::uint32_t
    {
        NPC_LUCIFRON                = 12118,
        NPC_FLAMEWAKER_PROTECTOR    = 12119,
        NPC_MAGMADAR                = 11982,
        NPC_GEHENNAS                = 12259,
        NPC_FLAMEWAKER              = 11661,
        NPC_GARR                    = 12057,
        NPC_FIRESWORN               = 12099,
        NPC_SHAZZRAH                = 12264,
        NPC_BARON_GEDDON            = 12056,
        NPC_SULFURON_HARBINGER      = 12098,
        NPC_FLAMEWAKER_PRIEST       = 11662,
        NPC_GOLEMAGG                = 11988,
        NPC_CORE_RAGER              = 11672,
        NPC_MAJORDOMO_EXECUTUS      = 12018,
        NPC_FLAMEWAKER_HEALER       = 11663,
        NPC_FLAMEWAKER_ELITE        = 11664,
        NPC_RAGNAROS                = 11502,

        // The twelve scripted trash kinds (section 3.13: T1 the first six, T2 the rest)
        NPC_MOLTEN_GIANT            = 11658,
        NPC_FIRELORD                = 11668,
        NPC_LAVA_ANNIHILATOR        = 11665,
        NPC_FLAME_IMP               = 11669,
        NPC_CORE_HOUND              = 11671,
        NPC_ANCIENT_CORE_HOUND      = 11673,
        NPC_LAVA_SURGER             = 12101,
        NPC_MOLTEN_DESTROYER        = 11659,
        NPC_FIREWALKER              = 11666,
        NPC_FLAMEGUARD              = 11667,
        NPC_LAVA_ELEMENTAL          = 12076,
        NPC_LAVA_REAVER             = 12100,
    };

    inline std::array<std::uint32_t, kBossCount> constexpr kBossEntries{ { NPC_LUCIFRON, NPC_MAGMADAR, NPC_GEHENNAS,
        NPC_GARR, NPC_SHAZZRAH, NPC_BARON_GEDDON, NPC_SULFURON_HARBINGER, NPC_GOLEMAGG, NPC_MAJORDOMO_EXECUTUS,
        NPC_RAGNAROS } };

    enum Go : std::uint32_t
    {
        GO_CACHE_OF_THE_FIRELORD    = 179703,
        GO_LAVA_STEAM               = 178107,
        GO_LAVA_SPLASH              = 178108,

        GO_RUNE_KORO                = 176951,   // Sulfuron
        GO_RUNE_ZETH                = 176952,   // Geddon
        GO_RUNE_MAZJ                = 176953,   // Shazzrah
        GO_RUNE_THERI               = 176954,   // Golemagg
        GO_RUNE_BLAZ                = 176955,   // Garr
        GO_RUNE_KRESS               = 176956,   // Magmadar
        GO_RUNE_MOHN                = 176957,   // Gehennas

        GO_CIRCLE_SULFURON          = 178187,
        GO_CIRCLE_GEDDON            = 178188,
        GO_CIRCLE_SHAZZRAH          = 178189,
        GO_CIRCLE_GOLEMAGG          = 178190,
        GO_CIRCLE_GARR              = 178191,
        GO_CIRCLE_MAGMADAR          = 178192,
        GO_CIRCLE_GEHENNAS          = 178193,

        GO_BRAND_CHEST              = 301650,   // S0's template (rev_skeleton_molten_core.sql)
    };

    std::uint32_t constexpr ITEM_HYDRAXIAN_EMBER = 70660;   // the gear stage's; GrantEmbers alone gives it
    std::uint32_t constexpr SPELL_CORE_RAGER_QUIET_SUICIDE = 3617;

    // The stock instance action ids kept for the stock and rework AIs (molten_core.h MCActions).
    std::int32_t constexpr ACTION_START_RAGNAROS_INTRO = -1;
    std::int32_t constexpr ACTION_FINISH_RAGNAROS_INTRO = -2;
    std::int32_t constexpr ACTION_RESET_GOLEMAGG_ENCOUNTER = -3;
    std::int32_t constexpr ACTION_PREPARE_MAJORDOMO_RAGNAROS = -4;

    // The eight spawned bosses (Majordomo and Ragnaros are summoned): the respawn veto while DONE (section 3.2 item 7;
    // spawntimesecs is 604800 on all eight).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };

    inline std::array<BossSpawn, 8> constexpr kBossSpawns{ {
        { 56605, SLOT_LUCIFRON },
        { 56683, SLOT_MAGMADAR },
        { 56737, SLOT_GEHENNAS },
        { 56609, SLOT_GARR },
        { 56608, SLOT_SHAZZRAH },
        { 56655, SLOT_GEDDON },
        { 56677, SLOT_SULFURON },
        { 56684, SLOT_GOLEMAGG },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // Instance data ids
    // ----------------------------------------------------------------------------------------------------------------
    // GetGuidData: the slots 0 to 9 (every boss; stock answered 3, 7, 8 and 9), 10 and 11 as stock, then this build's.
    std::uint32_t constexpr DATA_LAVA_STEAM = 10;
    std::uint32_t constexpr DATA_LAVA_SPLASH = 11;
    std::uint32_t constexpr kGuidCache = 200;       // the Cache of the Firelord
    std::uint32_t constexpr kGuidRuneBase = 210;    // + Brand: the rune slab (210 to 216)

    // GetData / SetData
    enum Data : std::uint32_t
    {
        DATA_HELD_BRANDS        = 100,  // Get: the held mask now (or the GM override)
        DATA_LATCHED_BRANDS     = 101,  // Get: the mask latched at Ragnaros's pull (0 between his attempts)
        DATA_HARD_MODE_PULL     = 102,  // Get: 1 while Ragnaros's current attempt is the hard mode
        DATA_HARD_MODE_KILL     = 103,  // Get: 1 once he died on the hard mode (saved)
        DATA_DOUSED_MASK        = 104,  // Get: the doused runes (saved)
        DATA_BRAND_ORDER        = 105,  // Get: the packed kill order (KillOrderOf; saved)
        DATA_BRAND_LAST         = 106,  // Get: the last brand fired + 1, 0 none; Set: a Brand just fired (saved)
        DATA_GEDDON_WALKED      = 107,  // Get / Set 0|1: Geddon has walked to Shazzrah's room (saved; D6 sets it)
        DATA_DOUSE_RUNE         = 108,  // Set: a boss slot 1 to 7: douse its rune (the click and DC's rune step)
        DATA_LAST_DOUSE         = 109,  // Get: the DouseVerdict of the last DATA_DOUSE_RUNE
        DATA_CACHE_LOOT         = 110,  // Get / Set: the list items the unopened Cache of the Firelord owes (saved)
        // `.dbtest mc` and mod-dungeon-clear's test runs (94 and 95 as Zul'Gurub numbers them; DC sets 190 too)
        DATA_TEST_HEALTH        = 94,   // Set(pct 1-100): RaidTest::ArmHealth on this map (100 clears); Get: the
                                        // armed percent, 0 none
        DATA_TEST_COUNT         = 95,   // Set(n 0-80): RaidTest::ArmCount (0 clears); Get: the armed count, 0 none
        DATA_GM_SLOT            = 190,  // Set: (slot << 8) | state, past the DONE guard
        DATA_GM_BRANDS          = 191,  // Set: a brand mask in force until the next boss fight ends; kGmBrandsClear
        DATA_GM_RUNE            = 192,  // Set: (slot << 8) | 1 burning again, 0 doused
    };
    std::uint32_t constexpr kGmBrandsClear = 0xFF;

    // ----------------------------------------------------------------------------------------------------------------
    // Ids of this build (ids.yaml `molten_core`, HANDOFF section 3.3; the DT twin is lib/test_mcore_ids.py)
    // ----------------------------------------------------------------------------------------------------------------
    struct IdRange
    {
        std::uint32_t first;
        std::uint32_t last;
        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
    };

    inline constexpr IdRange kSpellsShared{ 224800, 224899 };       // S0 and KT-MC (the brands)
    inline constexpr IdRange kSpellsLucifron{ 224900, 224999 };     // D1
    inline constexpr IdRange kSpellsMagmadar{ 225000, 225079 };     // D2
    inline constexpr IdRange kSpellsGehennas{ 225080, 225159 };     // D3
    inline constexpr IdRange kSpellsGarr{ 225160, 225239 };         // D4
    inline constexpr IdRange kSpellsShazzrah{ 225240, 225319 };     // D5
    inline constexpr IdRange kSpellsGeddon{ 225320, 225399 };       // D6
    inline constexpr IdRange kSpellsSulfuron{ 225400, 225479 };     // D7
    inline constexpr IdRange kSpellsGolemagg{ 225480, 225559 };     // D8
    inline constexpr IdRange kSpellsMajordomo{ 225560, 225679 };    // D9
    inline constexpr IdRange kSpellsRagnaros{ 225680, 225799 };     // D10
    inline constexpr IdRange kSpellsHardMode{ 225800, 225879 };     // D10H
    inline constexpr IdRange kSpellsTrashA{ 225880, 225959 };       // T1
    inline constexpr IdRange kSpellsTrashB{ 225960, 226039 };       // T2
    inline constexpr IdRange kSpellsSpare{ 226040, 226199 };        // ask the orchestrator

    inline constexpr IdRange kCreaturesShared{ 302250, 302264 };
    inline constexpr IdRange kCreaturesLucifron{ 302265, 302274 };
    inline constexpr IdRange kCreaturesMagmadar{ 302275, 302279 };
    inline constexpr IdRange kCreaturesGehennas{ 302280, 302284 };
    inline constexpr IdRange kCreaturesGarr{ 302285, 302294 };
    inline constexpr IdRange kCreaturesShazzrah{ 302295, 302309 };
    inline constexpr IdRange kCreaturesGeddon{ 302310, 302319 };
    inline constexpr IdRange kCreaturesSulfuron{ 302320, 302334 };
    inline constexpr IdRange kCreaturesGolemagg{ 302335, 302339 };
    inline constexpr IdRange kCreaturesMajordomo{ 302340, 302354 };
    inline constexpr IdRange kCreaturesRagnaros{ 302355, 302374 };
    inline constexpr IdRange kCreaturesHardMode{ 302375, 302384 };
    inline constexpr IdRange kCreaturesTrashA{ 302385, 302394 };
    inline constexpr IdRange kCreaturesTrashB{ 302395, 302404 };
    inline constexpr IdRange kCreaturesSpare{ 302405, 302449 };

    inline constexpr IdRange kGameObjectsShared{ 301650, 301654 };  // 301650 the brand chest
    inline constexpr IdRange kGameObjectsShazzrah{ 301655, 301659 };
    inline constexpr IdRange kGameObjectsSulfuron{ 301660, 301664 };
    inline constexpr IdRange kGameObjectsMajordomo{ 301665, 301669 };
    inline constexpr IdRange kGameObjectsRagnaros{ 301670, 301679 };
    inline constexpr IdRange kGameObjectsHardMode{ 301680, 301684 };
    inline constexpr IdRange kGameObjectsSpare{ 301685, 301699 };

    inline constexpr IdRange kDrillTagsShared{ 1600, 1619 };
    inline constexpr IdRange kDrillTagsLucifron{ 1620, 1634 };
    inline constexpr IdRange kDrillTagsMagmadar{ 1635, 1649 };
    inline constexpr IdRange kDrillTagsGehennas{ 1650, 1664 };
    inline constexpr IdRange kDrillTagsGarr{ 1665, 1679 };
    inline constexpr IdRange kDrillTagsShazzrah{ 1680, 1694 };
    inline constexpr IdRange kDrillTagsGeddon{ 1695, 1709 };
    inline constexpr IdRange kDrillTagsSulfuron{ 1710, 1724 };
    inline constexpr IdRange kDrillTagsGolemagg{ 1725, 1739 };
    inline constexpr IdRange kDrillTagsMajordomo{ 1740, 1754 };
    inline constexpr IdRange kDrillTagsRagnaros{ 1755, 1769 };
    inline constexpr IdRange kDrillTagsHardMode{ 1770, 1779 };
    inline constexpr IdRange kDrillTagsTrashA{ 1780, 1789 };
    inline constexpr IdRange kDrillTagsTrashB{ 1790, 1799 };

    // The bosses' loot lists (reference_loot_template entries from 1702010, section 3.3): L fills them. A boss draws
    // its LootCount() from its own (RaidBossAI::AddLoot); the brand chest draws from the heroic ones. Each list must
    // be linked from some loot table at a LootMode bit no boss sets (0x8000), or the boot logs it as unreferenced.
    std::uint32_t constexpr kListRefNormalFirst = 1702010;      // + slot: 1702010 to 1702019
    std::uint32_t constexpr kListRefHeroicFirst = 1702020;      // + slot: 1702020 to 1702029
    std::uint32_t constexpr kListRefHardMode = 1702030;         // Ragnaros's hard mode trinkets (item level 81)

    constexpr std::uint32_t BossListRef(std::uint32_t slot, bool heroic)
    {
        return slot < kBossCount ? (heroic ? kListRefHeroicFirst : kListRefNormalFirst) + slot : 0;
    }

    // Health per player (HANDOFF section 3.6), for the raid frame's spec. Majordomo is not killed: his eight guards'.
    struct NH
    {
        std::uint32_t normal;
        std::uint32_t heroic;
    };

    inline std::array<NH, kBossCount> constexpr kHealthPerPlayer{ {
        { 235000, 262500 },     // Lucifron
        { 335000, 400000 },     // Magmadar
        { 305000, 370000 },     // Gehennas
        { 330000, 500000 },     // Garr
        { 350000, 400000 },     // Shazzrah
        { 320000, 415000 },     // Baron Geddon
        { 180000, 310000 },     // Sulfuron Harbinger
        { 330000, 600000 },     // Golemagg
        { 0, 0 },               // Majordomo (eight guards, 37,500 / 50,000 each: D9)
        { 340000, 450000 },     // Ragnaros
    } };

    std::uint32_t constexpr kHardModeLootPerK = 10;     // F55: 1 hard mode trinket per 10 players, at least 1

    // ----------------------------------------------------------------------------------------------------------------
    // The seven brands and their runes
    // ----------------------------------------------------------------------------------------------------------------
    enum Brand : std::uint32_t
    {
        BRAND_KRESS     = 0,    // Magmadar
        BRAND_MOHN      = 1,    // Gehennas
        BRAND_BLAZ      = 2,    // Garr
        BRAND_MAZJ      = 3,    // Shazzrah
        BRAND_ZETH      = 4,    // Baron Geddon
        BRAND_KORO      = 5,    // Sulfuron Harbinger
        BRAND_THERI     = 6,    // Golemagg
        BRAND_NONE      = 7,
    };
    std::uint32_t constexpr kBrandCount = 7;
    std::uint32_t constexpr kBrandMaskAll = 0x7F;

    struct Point3
    {
        float x;
        float y;
        float z;
        float o;
        constexpr Vec2 XY() const { return Vec2{ x, y }; }
    };

    struct Rune
    {
        std::uint32_t brand;
        std::uint32_t slot;
        char const* name;       // "Kress": the brand's and the rune's name in every line
        std::uint32_t rune;     // the slab (type 1 button)
        std::uint32_t circle;   // its flame circle (the slab's linked trap)
        Point3 at;
    };

    inline std::array<Rune, kBrandCount> constexpr kRunes{ {
        { BRAND_KRESS, SLOT_MAGMADAR, "Kress", GO_RUNE_KRESS, GO_CIRCLE_MAGMADAR,
            { 1132.11f, -1017.27f, -186.494f, 0.f } },
        { BRAND_MOHN, SLOT_GEHENNAS, "Mohn", GO_RUNE_MOHN, GO_CIRCLE_GEHENNAS,
            { 897.058f, -551.546f, -203.953f, 0.f } },
        { BRAND_BLAZ, SLOT_GARR, "Blaz", GO_RUNE_BLAZ, GO_CIRCLE_GARR,
            { 694.229f, -495.598f, -214.329f, 0.f } },
        { BRAND_MAZJ, SLOT_SHAZZRAH, "Mazj", GO_RUNE_MAZJ, GO_CIRCLE_SHAZZRAH,
            { 583.7f, -806.738f, -204.961f, 0.f } },
        { BRAND_ZETH, SLOT_GEDDON, "Zeth", GO_RUNE_ZETH, GO_CIRCLE_GEDDON,
            { 748.839f, -985.16f, -178.283f, 0.f } },
        { BRAND_KORO, SLOT_SULFURON, "Koro", GO_RUNE_KORO, GO_CIRCLE_SULFURON,
            { 601.672f, -1174.61f, -196.072f, 0.f } },
        { BRAND_THERI, SLOT_GOLEMAGG, "Theri", GO_RUNE_THERI, GO_CIRCLE_GOLEMAGG,
            { 795.536f, -974.253f, -207.788f, 0.f } },
    } };

    constexpr std::uint32_t BrandBit(std::uint32_t brand)
    {
        return brand < kBrandCount ? 1u << brand : 0u;
    }

    constexpr char const* BrandName(std::uint32_t brand)
    {
        return brand < kBrandCount ? kRunes[brand].name : "none";
    }

    // The brand a slot's boss leaves (BRAND_NONE: Lucifron, Majordomo, Ragnaros).
    constexpr std::uint32_t BrandOfSlot(std::uint32_t slot)
    {
        return slot >= SLOT_MAGMADAR && slot <= SLOT_GOLEMAGG ? slot - SLOT_MAGMADAR : std::uint32_t(BRAND_NONE);
    }

    constexpr std::uint32_t SlotOfBrand(std::uint32_t brand)
    {
        return brand < kBrandCount ? kRunes[brand].slot : kBossCount;
    }

    inline Rune const* RuneOfGo(std::uint32_t entry)
    {
        for (Rune const& r : kRunes)
            if (r.rune == entry || r.circle == entry)
                return &r;
        return nullptr;
    }

    constexpr std::uint32_t BrandCount(std::uint32_t mask)
    {
        std::uint32_t n = 0;
        for (std::uint32_t b = 0; b < kBrandCount; ++b)
            n += (mask >> b) & 1u;
        return n;
    }

    using States = std::array<std::uint32_t, kBossCount>;

    // The brands of every rune boss that is DONE.
    constexpr std::uint32_t DoneBrands(States const& states)
    {
        std::uint32_t mask = 0;
        for (Rune const& r : kRunes)
            if (states[r.slot] == DungeonKit::State::Done)
                mask |= BrandBit(r.brand);
        return mask;
    }

    // The held set: heroic, the boss DONE, its rune not doused. Normal never holds one.
    constexpr std::uint32_t HeldMask(bool heroic, States const& states, std::uint32_t doused)
    {
        return heroic ? DoneBrands(states) & ~doused & kBrandMaskAll : 0u;
    }

    // The brands a fight at `slot` faces, and the ones its kill pays for: never the boss's own.
    constexpr std::uint32_t BrandsAgainst(std::uint32_t slot, std::uint32_t mask)
    {
        return mask & kBrandMaskAll & ~BrandBit(BrandOfSlot(slot));
    }

    // What a rune shows and whether it can be clicked.
    enum RuneState : std::uint32_t
    {
        RUNE_SEALED     = 0,    // its boss lives: it burns, nobody can click it (stock)
        RUNE_BURNING    = 1,    // heroic, its boss dead: it burns on and can be clicked
        RUNE_DOUSED     = 2,    // out: no flames, nobody can click it
    };

    constexpr RuneState RuneStateOf(bool heroic, std::uint32_t slotState, bool doused)
    {
        if (slotState != DungeonKit::State::Done)
            return RUNE_SEALED;
        return heroic && !doused ? RUNE_BURNING : RUNE_DOUSED;
    }

    enum DouseVerdict : std::uint32_t
    {
        DOUSE_OK            = 0,
        DOUSE_NO_RUNE       = 1,    // not a rune boss's slot
        DOUSE_NOT_BURNING   = 2,    // normal, its boss lives, or it is out already
        DOUSE_IN_COMBAT     = 3,    // a boss fight runs
        DOUSE_PLAYER_DEAD   = 4,    // the click only
        DOUSE_BOT           = 5,    // the click only: bots never touch a rune (section 7 #31 A)
    };

    constexpr DouseVerdict DouseCheck(std::uint32_t slot, bool heroic, States const& states, std::uint32_t doused,
        bool bossFighting)
    {
        std::uint32_t const brand = BrandOfSlot(slot);
        if (brand == BRAND_NONE)
            return DOUSE_NO_RUNE;
        if (RuneStateOf(heroic, states[slot], (doused & BrandBit(brand)) != 0) != RUNE_BURNING)
            return DOUSE_NOT_BURNING;
        return bossFighting ? DOUSE_IN_COMBAT : DOUSE_OK;
    }

    constexpr char const* DouseText(std::uint32_t verdict)
    {
        switch (verdict)
        {
            case DOUSE_OK:          return "doused";
            case DOUSE_NO_RUNE:     return "no rune there";
            case DOUSE_NOT_BURNING: return "the rune is not burning";
            case DOUSE_IN_COMBAT:   return "a boss is fighting";
            case DOUSE_PLAYER_DEAD: return "the player is dead";
            case DOUSE_BOT:         return "a bot never touches a rune";
            default:                return "?";
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The kill order and the brand cycle (section 7.7 c)
    // ----------------------------------------------------------------------------------------------------------------
    // The kill order packs into one saved number: base 8, the first kill in the lowest digit, each digit Brand + 1.
    inline std::vector<std::uint32_t> KillOrderOf(std::uint32_t packed)
    {
        std::vector<std::uint32_t> order;
        std::uint32_t seen = 0;
        for (std::uint32_t i = 0; i < kBrandCount; ++i, packed >>= 3)
        {
            std::uint32_t const digit = packed & 7u;
            if (!digit)
                break;
            if (seen & BrandBit(digit - 1))
                continue;
            seen |= BrandBit(digit - 1);
            order.push_back(digit - 1);
        }
        return order;
    }

    inline std::uint32_t PackKillOrder(std::vector<std::uint32_t> const& order)
    {
        std::uint32_t packed = 0;
        for (std::size_t i = 0; i < order.size() && i < kBrandCount; ++i)
            packed |= (order[i] + 1) << (3 * i);
        return packed;
    }

    inline std::uint32_t AddKill(std::uint32_t packed, std::uint32_t brand)
    {
        std::vector<std::uint32_t> order = KillOrderOf(packed);
        for (std::uint32_t const b : order)
            if (b == brand)
                return PackKillOrder(order);
        if (brand < kBrandCount)
            order.push_back(brand);
        return PackKillOrder(order);
    }

    // Keeps only the brands in `mask` (a slot a GM reopened, a damaged save).
    inline std::uint32_t KeepKills(std::uint32_t packed, std::uint32_t mask)
    {
        std::vector<std::uint32_t> kept;
        for (std::uint32_t const b : KillOrderOf(packed))
            if (mask & BrandBit(b))
                kept.push_back(b);
        return PackKillOrder(kept);
    }

    // All seven brands: the killed ones in kill order, then the rest in rune order (an old save has no order).
    inline std::vector<std::uint32_t> FullOrder(std::uint32_t packed)
    {
        std::vector<std::uint32_t> order = KillOrderOf(packed);
        std::uint32_t seen = 0;
        for (std::uint32_t const b : order)
            seen |= BrandBit(b);
        for (std::uint32_t b = 0; b < kBrandCount; ++b)
            if (!(seen & BrandBit(b)))
                order.push_back(b);
        return order;
    }

    // The brand that fires next: the first one of `mask` after `last` in the full order, going round (the same one
    // again when it is alone). `last` BRAND_NONE starts at the front. A `last` doused since still holds the place.
    inline std::uint32_t NextBrand(std::uint32_t mask, std::uint32_t packed, std::uint32_t last)
    {
        std::vector<std::uint32_t> const order = FullOrder(packed);
        std::size_t start = 0;
        for (std::size_t i = 0; i < order.size(); ++i)
            if (order[i] == last)
                start = i + 1;
        for (std::size_t i = 0; i < order.size(); ++i)
        {
            std::uint32_t const b = order[(start + i) % order.size()];
            if (mask & BrandBit(b))
                return b;
        }
        return BRAND_NONE;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Embers, the chest, the hard mode
    // ----------------------------------------------------------------------------------------------------------------
    // One Hydraxian Ember a player for each brand held at the kill, the boss's own never among them: 0 to 6 on the
    // rune bosses, 7 on Majordomo, 7 on Ragnaros (35 a run). `mask` is the held set; Ragnaros passes the latched one.
    constexpr std::uint32_t EmbersOwed(std::uint32_t slot, std::uint32_t mask)
    {
        return slot < kBossCount ? BrandCount(BrandsAgainst(slot, mask)) : 0u;
    }

    // One extra item for every two brands (section 7 #24 A): 3 with all seven, whatever the raid size.
    constexpr std::uint32_t ChestItems(std::uint32_t latched)
    {
        return BrandCount(latched) / 2;
    }

    // The heroic lists the chest draws from: those of the bosses whose brands were latched.
    inline std::vector<std::uint32_t> ChestListRefs(std::uint32_t latched)
    {
        std::vector<std::uint32_t> refs;
        for (Rune const& r : kRunes)
            if (latched & BrandBit(r.brand))
                refs.push_back(BossListRef(r.slot, true));
        return refs;
    }

    // Section 7.7 t: only on heroic, only with all seven brands at the pull.
    constexpr bool HardModeArmed(bool heroic, std::uint32_t latched)
    {
        return heroic && (latched & kBrandMaskAll) == kBrandMaskAll;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Instance rules
    // ----------------------------------------------------------------------------------------------------------------
    // Where Majordomo is due (section 3.2 item 3): he comes when slots 0 to 7 are DONE, Lucifron included (stock left
    // Lucifron out), burning runes or not. After his own win he waits at Ragnaros's pool.
    enum MajordomoPlace : std::uint32_t
    {
        MAJORDOMO_NOWHERE       = 0,
        MAJORDOMO_BATTLE        = 1,
        MAJORDOMO_AT_RAGNAROS   = 2,
    };

    constexpr MajordomoPlace MajordomoDue(States const& states, bool majordomoStands, bool ragnarosStands)
    {
        if (majordomoStands || ragnarosStands || states[SLOT_RAGNAROS] == DungeonKit::State::Done)
            return MAJORDOMO_NOWHERE;
        for (std::uint32_t slot = SLOT_LUCIFRON; slot < SLOT_MAJORDOMO; ++slot)
            if (states[slot] != DungeonKit::State::Done)
                return MAJORDOMO_NOWHERE;
        return states[SLOT_MAJORDOMO] == DungeonKit::State::Done ? MAJORDOMO_AT_RAGNAROS : MAJORDOMO_BATTLE;
    }

    // A DONE kill stays DONE; only `.dbtest mc slot` reopens it.
    constexpr bool SlotWriteAllowed(std::uint32_t before, std::uint32_t state, bool gm)
    {
        return gm || before != DungeonKit::State::Done || state == DungeonKit::State::Done;
    }

    // A slot no Load and no boss AI wrote is still TO_BE_DECIDED at the first Update.
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? std::uint32_t(DungeonKit::State::NotStarted) : state;
    }

    // A boss fight is over: IN_PROGRESS went anywhere else.
    constexpr bool FightOver(std::uint32_t before, std::uint32_t after)
    {
        return before == DungeonKit::State::InProgress && after != DungeonKit::State::InProgress;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The instance save string: header "RMC1" (neither a prefix of the stock "MC" nor prefixed by it), the ten boss
    // states, then the extras. The stock save (SetHeaders("MC"), ten states: "M C s0 .. s9") reads into the same slots;
    // it was always a normal raid, so every dead boss's rune is doused and nothing else is known. The
    // completed-encounter mask (set before Load) is OR-ed into a stock save. Not saved: the latch and the GM brand
    // override (an IN_PROGRESS slot loads NOT_STARTED).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "RMC1";
    char constexpr kStockSaveHeader[] = "MC";

    enum SaveExtra : std::size_t
    {
        EXTRA_DOUSED            = 0,
        EXTRA_BRAND_ORDER       = 1,
        EXTRA_BRAND_LAST        = 2,    // Brand + 1, 0 none
        EXTRA_GEDDON_WALKED     = 3,
        EXTRA_HARD_MODE_KILL    = 4,
    };
    std::size_t constexpr kSaveExtraCount = 5;

    struct McSave
    {
        States states{};
        std::uint32_t doused = 0;
        std::uint32_t brandOrder = 0;
        std::uint32_t brandLast = 0;
        std::uint32_t geddonWalked = 0;
        std::uint32_t hardModeKill = 0;
    };

    inline std::string FormatMcSave(McSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_DOUSED] = s.doused;
        extras[EXTRA_BRAND_ORDER] = s.brandOrder;
        extras[EXTRA_BRAND_LAST] = s.brandLast;
        extras[EXTRA_GEDDON_WALKED] = s.geddonWalked;
        extras[EXTRA_HARD_MODE_KILL] = s.hardModeKill;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // Nothing outlives its boss: a doused bit and a place in the kill order need the boss DONE, Geddon's walk needs
    // Shazzrah DONE, the hard mode kill needs Ragnaros DONE.
    inline void SanitizeMcSave(McSave& s)
    {
        std::uint32_t const done = DoneBrands(s.states);
        s.doused &= done;
        s.brandOrder = KeepKills(s.brandOrder, done);
        if (s.brandLast > kBrandCount)
            s.brandLast = 0;
        s.geddonWalked = s.geddonWalked && s.states[SLOT_SHAZZRAH] == DungeonKit::State::Done ? 1 : 0;
        s.hardModeKill = s.hardModeKill && s.states[SLOT_RAGNAROS] == DungeonKit::State::Done ? 1 : 0;
    }

    inline bool ParseMcSave(std::string const& in, McSave& out, std::uint32_t encounterMask = 0)
    {
        out = McSave{};
        DungeonKit::StateSave raw;
        bool stock = false;
        DungeonKit::LegacySaveReader const legacy = [&stock, encounterMask](std::string const& s,
            DungeonKit::StateSave& o)
        {
            std::vector<std::uint32_t> fields;
            if (!DungeonKit::ReadSaveFields(s, kStockSaveHeader, 0, kBossCount, fields))
                return false;
            fields.resize(kBossCount, DungeonKit::State::NotStarted);
            for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
                if (encounterMask & (1u << slot))
                    fields[slot] = DungeonKit::State::Done;
            o.states = fields;
            stock = true;
            return true;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, legacy))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        if (stock)
            out.doused = DoneBrands(out.states);
        else
        {
            out.doused = raw.extras[EXTRA_DOUSED];
            out.brandOrder = raw.extras[EXTRA_BRAND_ORDER];
            out.brandLast = raw.extras[EXTRA_BRAND_LAST];
            out.geddonWalked = raw.extras[EXTRA_GEDDON_WALKED];
            out.hardModeKill = raw.extras[EXTRA_HARD_MODE_KILL];
        }
        SanitizeMcSave(out);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (NAVMESH-REPORT section 9, navmesh/arena.json; [navmesh estimate] until the GM round) and points
    // ----------------------------------------------------------------------------------------------------------------
    // The pocket he was moved to (user 2026-12-24) and the room it opens into, as far as the cave's crossroads; the
    // doorway on the north side, where the raid comes in past pull 8, stays outside.
    inline Arena LucifronArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 980.0f, -938.0f }, { 980.0f, -968.0f }, { 961.0f, -969.0f }, { 955.0f, -961.0f },
            { 949.0f, -957.5f }, { 941.0f, -954.0f }, { 934.0f, -947.0f }, { 925.0f, -943.5f },
            { 918.0f, -938.0f }, { 910.5f, -931.0f }, { 909.5f, -920.0f }, { 911.5f, -914.0f },
            { 922.0f, -910.5f }, { 932.0f, -914.5f }, { 941.0f, -920.0f }, { 950.0f, -922.5f },
            { 958.0f, -922.0f }, { 968.0f, -923.0f }, { 973.0f, -932.0f }
        }, -194.0f, -168.0f));
    }

    inline Arena MagmadarArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 1142.0f, -1047.5f }, { 1162.0f, -1029.5f }, { 1163.0f, -1012.5f }, { 1126.5f, -986.0f },
            { 1119.5f, -989.0f }, { 1109.0f, -1001.5f }, { 1105.0f, -1012.5f }, { 1105.0f, -1028.5f },
            { 1109.0f, -1039.5f }, { 1113.5f, -1043.0f }, { 1125.5f, -1044.0f }, { 1138.5f, -1041.0f },
            { 1141.5f, -1047.0f }
        }, -189.2f, -168.3f));
    }

    inline Arena GehennasArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 892.0f, -590.5f }, { 914.5f, -588.0f }, { 929.0f, -577.5f }, { 917.0f, -566.5f },
            { 920.0f, -557.5f }, { 919.0f, -542.5f }, { 910.0f, -528.5f }, { 895.5f, -521.0f },
            { 880.5f, -521.0f }, { 868.0f, -530.5f }, { 865.5f, -543.0f }, { 857.5f, -541.0f },
            { 853.0f, -545.5f }, { 856.0f, -562.5f }, { 863.0f, -574.5f }, { 873.5f, -584.0f },
            { 891.5f, -590.0f }
        }, -207.0f, -189.8f));
    }

    inline Arena GarrArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 682.0f, -542.5f }, { 706.5f, -541.0f }, { 722.5f, -531.0f }, { 730.0f, -521.5f },
            { 735.0f, -509.5f }, { 736.0f, -492.5f }, { 726.0f, -469.5f }, { 697.5f, -458.0f },
            { 677.5f, -467.0f }, { 651.0f, -500.5f }, { 649.0f, -509.5f }, { 654.0f, -524.5f },
            { 667.5f, -537.0f }, { 681.5f, -542.0f }
        }, -219.0f, -199.1f));
    }

    inline Arena ShazzrahArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 579.0f, -851.5f }, { 602.5f, -848.0f }, { 614.5f, -840.0f }, { 623.0f, -829.5f },
            { 629.0f, -803.5f }, { 620.0f, -779.5f }, { 605.5f, -767.0f }, { 591.5f, -762.0f },
            { 578.5f, -762.0f }, { 566.0f, -769.5f }, { 559.0f, -795.5f }, { 559.0f, -819.5f },
            { 565.0f, -833.5f }, { 566.0f, -844.5f }, { 571.5f, -850.0f }, { 578.5f, -851.0f }
        }, -210.8f, -197.6f));
    }

    inline Arena GeddonArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 744.0f, -1026.5f }, { 751.5f, -1027.0f }, { 759.0f, -1020.5f }, { 755.0f, -1010.5f },
            { 755.0f, -999.5f }, { 763.0f, -990.5f }, { 765.0f, -983.5f }, { 757.0f, -967.5f },
            { 751.0f, -964.5f }, { 750.0f, -954.5f }, { 746.5f, -952.0f }, { 741.0f, -958.5f },
            { 737.0f, -1002.5f }, { 726.0f, -1018.5f }, { 731.5f, -1024.0f }, { 743.5f, -1026.0f }
        }, -186.5f, -167.4f));
    }

    inline Arena SulfuronArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 605.0f, -1204.5f }, { 610.5f, -1205.0f }, { 628.5f, -1196.0f }, { 635.0f, -1189.5f },
            { 641.0f, -1172.5f }, { 639.0f, -1166.5f }, { 633.0f, -1162.5f }, { 633.0f, -1154.5f },
            { 614.5f, -1141.0f }, { 596.5f, -1139.0f }, { 585.5f, -1142.0f }, { 576.0f, -1160.5f },
            { 567.0f, -1166.5f }, { 567.0f, -1177.5f }, { 571.5f, -1182.0f }, { 577.0f, -1180.5f },
            { 580.0f, -1192.5f }, { 595.5f, -1204.0f }, { 604.5f, -1204.0f }
        }, -201.6f, -177.8f));
    }

    inline Arena GolemaggArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 824.0f, -1034.5f }, { 828.5f, -1034.0f }, { 835.0f, -1026.5f }, { 843.0f, -1006.5f },
            { 842.0f, -985.5f }, { 833.0f, -967.5f }, { 824.5f, -960.0f }, { 801.5f, -955.0f },
            { 779.5f, -956.0f }, { 764.0f, -965.5f }, { 782.0f, -988.5f }, { 766.0f, -1002.5f },
            { 768.0f, -1012.5f }, { 765.0f, -1024.5f }, { 771.5f, -1028.0f }, { 776.5f, -1024.0f },
            { 790.5f, -1025.0f }, { 823.5f, -1034.0f }
        }, -210.3f, -191.1f));
    }

    inline Arena MajordomoArena()
    {
        return Arena(ArenaRegion::Polygon({
            { 745.0f, -1229.5f }, { 758.5f, -1230.0f }, { 773.5f, -1226.0f }, { 783.0f, -1219.5f },
            { 790.0f, -1208.5f }, { 795.0f, -1189.5f }, { 795.0f, -1176.5f }, { 781.0f, -1156.5f },
            { 761.5f, -1139.0f }, { 737.5f, -1134.0f }, { 711.5f, -1141.0f }, { 702.0f, -1153.5f },
            { 698.0f, -1162.5f }, { 697.0f, -1181.5f }, { 704.0f, -1202.5f }, { 724.5f, -1223.0f },
            { 744.5f, -1229.0f }
        }, -126.0f, -110.3f));
    }
    // Ragnaros: a 95 yd circle round his pool, armed at his pull (section 3.8). The lava bed and the ring lie in it.
    Vec2 constexpr kRagnarosCenter{ 838.f, -831.f };
    float constexpr kRagnarosArenaYd = 95.f;

    inline Arena RagnarosArena()
    {
        return Arena(ArenaRegion::Circle(kRagnarosCenter, kRagnarosArenaYd, -245.f, -195.f));
    }

    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_LUCIFRON:     return LucifronArena();
            case SLOT_MAGMADAR:     return MagmadarArena();
            case SLOT_GEHENNAS:     return GehennasArena();
            case SLOT_GARR:         return GarrArena();
            case SLOT_SHAZZRAH:     return ShazzrahArena();
            case SLOT_GEDDON:       return GeddonArena();
            case SLOT_SULFURON:     return SulfuronArena();
            case SLOT_GOLEMAGG:     return GolemaggArena();
            case SLOT_MAJORDOMO:    return MajordomoArena();
            case SLOT_RAGNAROS:     return RagnarosArena();
            default:                return Arena();
        }
    }

    // Stock points (instance_molten_core.cpp, boss_majordomo_executus.cpp, boss_ragnaros.cpp).
    Point3 constexpr kMajordomoSummonSpot{ 759.542f, -1173.43f, -118.974f, 3.3048f };
    Point3 constexpr kMajordomoAtRagnaros{ 848.933f, -812.875f, -229.601f, 4.046f };
    Point3 constexpr kRagnarosSpot{ 838.308f, -831.467f, -232.185f, 2.199f };
    // The eight spawned bosses' spots by slot (creature rows of kBossSpawns).
    inline std::array<Point3, 8> constexpr kBossSpots{ {
        { 918.68964f, -922.5552f, -189.66908f, 5.897974f },
        { 1144.63f, -1020.48f, -185.663f, 2.93215f },
        { 898.074f, -545.87f, -203.405f, 4.81711f },
        { 691.018f, -498.387f, -214.266f, 6.02004f },
        { 587.303f, -801.975f, -205.158f, 0.23952f },
        { 747.547f, -981.676f, -178.401f, 5.05888f },
        { 601.087f, -1179.11f, -195.882f, 1.5708f },
        { 793.248f, -998.265f, -206.762f, 6.12611f },
    } };

    // Section 3.8: where the raid gathers before each boss (`.dbtest mc go <key>`), and the checkpoint spots after it.
    struct Place
    {
        char const* name;
        Point3 at;
    };

    inline std::array<Place, 19> constexpr kPlaces{ {
        { "entrance", { 1091.89f, -466.985f, -105.084f, 3.14159f } },
        { "lucifron", { 992.f, -951.f, -177.4f, 0.f } },
        { "magmadar", { 1037.f, -986.f, -179.6f, 0.f } },
        { "gehennas", { 983.f, -644.f, -200.8f, 0.f } },
        { "garr", { 774.f, -521.f, -212.3f, 0.f } },
        { "shazzrah", { 635.f, -773.f, -208.5f, 0.f } },
        { "geddon", { 690.f, -903.f, -199.2f, 0.f } },
        { "sulfuron", { 676.f, -1083.f, -186.4f, 0.f } },
        { "golemagg", { 842.f, -1038.f, -194.1f, 0.f } },
        { "majordomo", { 762.f, -1124.f, -146.2f, 0.f } },
        { "ragnaros", { 766.f, -723.f, -215.2f, 0.f } },
        { "after-lucifron", { 1083.f, -963.f, -179.5f, 3.61f } },
        { "after-magmadar", { 1093.f, -1005.f, -187.27f, 1.87f } },
        { "after-gehennas", { 841.f, -545.f, -201.06f, 2.8f } },
        { "after-garr", { 697.f, -555.f, -212.33f, 4.44f } },
        { "after-shazzrah", { 635.f, -785.f, -208.3f, 5.15f } },
        { "after-geddon", { 709.f, -1021.f, -182.82f, 4.22f } },
        { "after-sulfuron", { 635.f, -1139.f, -198.9f, 0.45f } },
        { "after-golemagg", { 845.f, -1037.f, -193.89f, 3.95f } },
    } };
    Point3 constexpr kRagnarosCheckpoint{ 835.f, -775.f, -225.53f, 4.77f };   // section 10 #11 B: the reach row

    // ----------------------------------------------------------------------------------------------------------------
    // `.dbtest mc` arguments
    // ----------------------------------------------------------------------------------------------------------------
    // The slot of a boss key, kBossCount when none.
    constexpr std::uint32_t SlotOfKey(std::string_view key)
    {
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            if (key == kBossKeys[slot])
                return slot;
        return kBossCount;
    }

    // The brand of a rune's name in lower case, or of its boss key; BRAND_NONE when neither.
    constexpr std::uint32_t BrandOfKey(std::string_view key)
    {
        std::array<std::string_view, kBrandCount> constexpr names{ { "kress", "mohn", "blaz", "mazj", "zeth", "koro",
            "theri" } };
        for (std::uint32_t b = 0; b < kBrandCount; ++b)
            if (key == names[b])
                return b;
        std::uint32_t const slot = SlotOfKey(key);
        return slot < kBossCount ? BrandOfSlot(slot) : std::uint32_t(BRAND_NONE);
    }

    // A number in decimal or as 0x hex, all of `text`.
    inline std::optional<std::uint32_t> ReadNumber(std::string_view text)
    {
        int base = 10;
        if (text.size() > 2 && text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
        {
            base = 16;
            text.remove_prefix(2);
        }
        std::uint32_t value = 0;
        auto const [end, error] = std::from_chars(text.data(), text.data() + text.size(), value, base);
        if (error != std::errc() || end != text.data() + text.size() || text.empty())
            return std::nullopt;
        return value;
    }

    // `[heroic] [brands=<mask>] [pull] [health N]` in any order (section 3.2 item 8). `heroic` asks that the raid be
    // heroic (a command cannot change a map's difficulty); `brands=` takes 0 to 127, decimal or 0x hex.
    struct RunOptions
    {
        bool heroic = false;
        bool pull = false;
        std::optional<std::uint32_t> brands;
        std::optional<std::uint32_t> health;    // percent, 1 to 100
        std::string error;                      // the word that did not read; empty when all did
    };

    inline RunOptions ParseRunOptions(std::string_view text)
    {
        RunOptions out;
        std::vector<std::string_view> words;
        while (!text.empty())
        {
            std::size_t const from = text.find_first_not_of(' ');
            if (from == std::string_view::npos)
                break;
            text.remove_prefix(from);
            std::size_t const to = text.find(' ');
            words.push_back(text.substr(0, to));
            text.remove_prefix(to == std::string_view::npos ? text.size() : to);
        }
        for (std::size_t i = 0; i < words.size(); ++i)
        {
            std::string_view const word = words[i];
            if (word == "heroic")
                out.heroic = true;
            else if (word == "pull")
                out.pull = true;
            else if (word.substr(0, 7) == "brands=")
            {
                out.brands = ReadNumber(word.substr(7));
                if (!out.brands || *out.brands > kBrandMaskAll)
                {
                    out.error = word;
                    return out;
                }
            }
            else if (word == "health" && i + 1 < words.size())
            {
                out.health = ReadNumber(words[++i]);
                if (!out.health || !*out.health || *out.health > 100)
                {
                    out.error = words[i];
                    return out;
                }
            }
            else
            {
                out.error = word;
                return out;
            }
        }
        return out;
    }
}

#endif

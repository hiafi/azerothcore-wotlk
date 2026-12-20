/*
 * mod-dungeon-bosses, Maraudon (map 349): the shared ids, boss slots, data ids, the three Finder sections, the
 * instance's pure rules (the Corruption Spewer, the Meshlok rare roll, the end summons, the hard mode Mother of the
 * Centaur and its Amulet of Union), the measured points, rooms, health, the floor filter's pure half (rule 133) and the
 * save string of the Maraudon build (.agents/plans/maraudon-build/maraudon-build.HANDOFF.md sections 3.2, 3.3, 3.6 to
 * 3.8, 3.11 and the user's rulings in section 10; build spec docs/dungeons/maraudon-rework.md, whose later rulings
 * win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: MaraudonShared.h (the helpers, P2's floor filter); the shared kit (src/Kit/) under all of
 * it (KT-MAR's KillOrderBook, Chaser ramp, Feast, moving mine and wall-clipped segment live there).
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`) in its own <Boss>Logic.h, and
 * asks for a change here in its report ("Shared-file request"). The gear stage's files (maraudon_items.cpp,
 * maraudon_hard_mode_items.cpp, MaraudonItems{Logic,Common,Engine}.h, MaraudonHardModeItemsLogic.h) are not this
 * build's.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance (src/server/scripts/Kalimdor/Maraudon/
 * instance_maraudon.cpp and maraudon.h, untouched; Yehonal, Kargatum, Kitzunu, Skjalf, Francesco Borzi, UltraNix,
 * Winfidonarleyan, Benjamin Jackson, Nefertumm) defines the two rules carried here: the Corruption Spewer 178570 is
 * opened once Noxxion is DONE, and the save "MA <Noxxion's state>" (read as a legacy string). The stock SmartAI
 * summons of Celebras the Redeemed 13716 (on Celebras's death) and Zaetar's Spirit 12238 (on Theradras's death) move
 * into the instance with their stock points.
 *
 * Frame: +x is north, +y is west (WoW's own). DB positions are exact ([DB]); the designer's `.gps` points are [GPS];
 * every other point and room is [navmesh estimate] (NAVMESH-REPORT sections 4 to 10) or [derived]. The rooms are the
 * NAVMESH t 5 mesh boxes with 1 yd of margin and a z band of about [floor - 2, top + 3]; a capped room (section 3.8)
 * is that box cut to a circle round the boss's fight point (CappedBox). A boss WP that needs a tighter pick area cuts
 * its own in its Logic header. The playtest checks the edges with `.dbtest mara where` and .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_MARAUDON_REWORK_H
#define MOD_DUNGEON_BOSSES_MARAUDON_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace MaraudonRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapMaraudon = 349;
    // The stock instance name (section 3.2, section 7 #1 A): modules load after the core scripts, and a database-bound
    // script registered later under the same name replaces the earlier one, so instance_template 349 is untouched.
    char constexpr kInstanceScriptName[] = "instance_maraudon";
    // `.dbtest mara <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest mara";
    // DungeonKit::LogMechanic(kLogDungeon, "<key>", "<mechanic>", ...) = "maraudon-build <key> <mechanic>" (one line
    // per firing with hp=<pct> t=<s>, one pull line per pull).
    char constexpr kLogDungeon[] = "maraudon-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)) in DungeonEncounter bit order: the client's lockout list,
    // the completed-encounter mask and DC's roster read them. Meshlok has no slot (section 7 #13 A): a rare word holds
    // his roll and his kill. The order is fixed: the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum MaraudonBosses : std::uint32_t
    {
        SLOT_NOXXION        = 0,    // D1, encounter 422 (Orange)
        SLOT_RAZORLASH      = 1,    // D2, encounter 423 (Orange's end: LFG 26)
        SLOT_VYLETONGUE     = 2,    // D3, encounter 424 (Purple)
        SLOT_CELEBRAS       = 3,    // D5, encounter 425 (Purple's end, ruling 1: LFG 272 moves here, WP-H)
        SLOT_LANDSLIDE      = 4,    // D7, encounter 426 (Pristine)
        SLOT_GIZLOCK        = 5,    // D8, encounter 427 (Pristine)
        SLOT_ROTGRIP        = 6,    // D6, encounter 428 (Pristine's first, ruling 3)
        SLOT_THERADRAS      = 7,    // D9 and D9H, encounter 429 (Pristine's end: LFG 273)
    };
    std::uint32_t constexpr kBossCount = 8;

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Noxxion", "Razorlash", "Lord Vyletongue", "Celebras the Cursed", "Landslide", "Tinkerer Gizlock", "Rotgrip",
        "Princess Theradras",
    } };

    // The log keys ("maraudon-build <key> ...") and the `.dbtest mara <key>` tables, by slot; then the keys without a
    // slot.
    inline std::array<char const*, kBossCount> constexpr kBossKeys{ {
        "noxxion", "razorlash", "vyletongue", "celebras", "landslide", "gizlock", "rotgrip", "theradras",
    } };
    char constexpr kMeshlokKey[] = "meshlok";           // D4 (the rare)
    char constexpr kHardModeKey[] = "mother";           // D9H's log key and `.dbtest mara mother` table
    char constexpr kBoundSpiritKey[] = "bound";         // D9H's Zaetar's Bound Spirit: `.dbtest mara bound`

    // The DungeonEncounter rows by slot (FACTS-STOCK 4.1, stock 422 to 429, credit type 0). The heroic copies 1185 to
    // 1192 are WP-H's (positional, section 3.3).
    inline std::array<std::uint32_t, kBossCount> constexpr kEncounterNormal{ { 422, 423, 424, 425, 426, 427, 428,
        429 } };
    std::uint32_t constexpr kEncounterHeroicFirst = 1185;
    std::uint32_t constexpr kEncounterHeroicLast = 1192;
    std::uint32_t constexpr kMapDifficultyHeroic = 1018;
    std::uint32_t constexpr kAccessRequirementHeroic = 140;

    // ----------------------------------------------------------------------------------------------------------------
    // The three Finder sections (ruling 1; rule 125: each stands alone, no rule reads another section's state)
    // ----------------------------------------------------------------------------------------------------------------
    enum MaraudonSection : std::uint32_t
    {
        SECTION_ORANGE      = 0,    // Orange Crystals: Noxxion, Razorlash
        SECTION_PURPLE      = 1,    // Purple Crystals: Lord Vyletongue, Meshlok (the rare), Celebras the Cursed
        SECTION_PRISTINE    = 2,    // Pristine Waters: Rotgrip, Landslide, Tinkerer Gizlock, Princess Theradras
    };
    std::uint32_t constexpr kSectionCount = 3;
    inline std::array<char const*, kSectionCount> constexpr kSectionNames{ {
        "Orange Crystals", "Purple Crystals", "Pristine Waters",
    } };
    inline std::array<std::uint32_t, kSectionCount> constexpr kSectionLfgNormal{ { 26, 272, 273 } };
    inline std::array<std::uint32_t, kSectionCount> constexpr kSectionLfgHeroic{ { 338, 339, 340 } };   // WP-H
    // Each section's end boss (the Finder credit; Purple's moves to Celebras, ruling 1, WP-H's lfg_override).
    inline std::array<std::uint32_t, kSectionCount> constexpr kSectionEnd{ { SLOT_RAZORLASH, SLOT_CELEBRAS,
        SLOT_THERADRAS } };

    constexpr std::uint32_t SectionOfSlot(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_NOXXION:
            case SLOT_RAZORLASH:
                return SECTION_ORANGE;
            case SLOT_VYLETONGUE:
            case SLOT_CELEBRAS:
                return SECTION_PURPLE;
            default:
                return SECTION_PRISTINE;
        }
    }

    // The route inside each section (section 3.12, DC's order; ruling 3 puts Rotgrip first of Pristine, section 7
    // #10 A). Meshlok rides between Vyletongue and Celebras with no slot.
    inline std::array<std::uint32_t, 2> constexpr kRouteOrange{ { SLOT_NOXXION, SLOT_RAZORLASH } };
    inline std::array<std::uint32_t, 2> constexpr kRoutePurple{ { SLOT_VYLETONGUE, SLOT_CELEBRAS } };
    inline std::array<std::uint32_t, 4> constexpr kRoutePristine{ { SLOT_ROTGRIP, SLOT_LANDSLIDE, SLOT_GIZLOCK,
        SLOT_THERADRAS } };

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. No stock data id has a consumer (FACTS-STOCK 1, flag 24), so the build's
    // start at 100. A Set the rules refuse is logged and ignored.
    // ----------------------------------------------------------------------------------------------------------------
    enum MaraudonData : std::uint32_t
    {
        DATA_MESHLOK_ROLL       = 100,  // Get: DungeonKit::Roll (0 unrolled, 1 present, 2 absent), saved; Set once
        DATA_MESHLOK_KILLED     = 101,  // Get: 1 once Meshlok was killed this lockout (saved); set only by D4's
                                        // JustDied (SetData(101, 1)), never by a despawn; GmRare(present) clears it
        // The hard mode Mother of the Centaur (section 3.7, rule 127). Get: the armed flag (saved; holds through wipes
        // and reloads until Theradras is DONE or the GM resets). Armed by the Bound Spirit's SetGuidData below or the
        // GM; never on normal.
        DATA_HARD_MODE_ARMED    = 102,
        // Get: 1 while Theradras's current (or last) pull is the hard mode: decided by the instance at her pull (slot 7
        // IN_PROGRESS with the flag on heroic); the loot bit follows it. Not saved (a pull never survives a reload).
        DATA_HARD_MODE_PULL     = 103,
        DATA_HARD_MODE_OPEN     = 104,  // Get: 1 while the Bound Spirit may arm now (HardModeOpen)
        DATA_SPEWER_OPEN        = 105,  // Get: 1 once the Corruption Spewer is open (Noxxion DONE)

        // SetGuidData(DATA_HARD_MODE_ARM, the player's guid): the Bound Spirit's gossip (D9H) arms the flag for the
        // shower. The instance checks HardModeArmCheck again and records the shower (GetGuidData kGuidHardModeShower).
        DATA_HARD_MODE_ARM      = 110,

        // GM test commands (.dbtest mara; never sent by a boss)
        DATA_GM_SLOT            = 190,  // Set((slot << 8) | state): past the DONE-stays-DONE rule
        DATA_GM_HARD_MODE       = 191,  // Set(0 | 1): the armed flag (heroic only to arm; never while Theradras fights)
        DATA_GM_RARE            = 192,  // Set(1 | 2): Meshlok forced present (respawned) or absent
        DATA_GM_RESET           = 193,  // Set(1): every slot NOT_STARTED, the flag and Meshlok's kill cleared
    };

    // InstanceScript::GetGuidData ids. The spawned slot bosses come from LoadObjectData (kGuidBossBase + slot).
    std::uint32_t constexpr kGuidBossBase = 200;            // + slot: 200 to 207
    std::uint32_t constexpr kGuidMeshlok = 210;             // DB spawn (ObjectData)
    std::uint32_t constexpr kGuidSpewer = 211;              // GO 178570 (the DB spawn)
    std::uint32_t constexpr kGuidCelebrasRedeemed = 212;    // 13716, the instance's summon at Celebras's DONE
    std::uint32_t constexpr kGuidZaetarsSpirit = 213;       // 12238, the instance's summon at Theradras's DONE
    std::uint32_t constexpr kGuidOrangeEndDryad = 214;      // Q's 302112, the instance's summon at Razorlash's DONE
    std::uint32_t constexpr kGuidHardModeShower = 220;      // the player who armed the hard mode (may be offline)

    // An action the instance sends Q's Orange end dryad on arrival (its quest marks sync on it, RK W32).
    std::int32_t constexpr kActionEndNpcArrive = 1;

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures, objects and items
    // ----------------------------------------------------------------------------------------------------------------
    enum MaraudonCreatures : std::uint32_t
    {
        // Stock bosses (each bound by S0's DT stub to its rework script)
        NPC_NOXXION                 = 13282,    // boss_noxxion_rework (D1)
        NPC_RAZORLASH               = 12258,    // boss_razorlash_rework (D2)
        NPC_VYLETONGUE              = 12236,    // boss_lord_vyletongue_rework (D3)
        NPC_MESHLOK                 = 12237,    // boss_meshlok_rework (D4; the rare)
        NPC_CELEBRAS                = 12225,    // boss_celebras_the_cursed_rework (D5)
        NPC_ROTGRIP                 = 13596,    // boss_rotgrip_rework (D6)
        NPC_LANDSLIDE               = 12203,    // boss_landslide_rework (D7)
        NPC_GIZLOCK                 = 13601,    // boss_tinkerer_gizlock_rework (D8)
        NPC_THERADRAS               = 12201,    // boss_princess_theradras_rework (D9, D9H)

        // Stock units the build touches
        NPC_CELEBRAS_REDEEMED       = 13716,    // the instance's summon at Celebras's DONE (stock SmartAI point)
        NPC_ZAETARS_SPIRIT          = 12238,    // the instance's summon at Theradras's DONE (stock SmartAI point)
        NPC_SPIRIT_OF_MARAUDOS      = 12242,    // ghost (Purple), stock entry; path dropped by the S0 rev
        NPC_SPIRIT_OF_VENG          = 12243,    // ghost (Orange), stock entry; path dropped by the S0 rev
        NPC_KHAN_VENG               = 13738,    // the manifested Khans (stock SmartAI update_template)
        NPC_KHAN_MARAUDOS           = 13739,
        NPC_KHAN_MAGRA              = 13740,
        NPC_KHAN_GELK               = 13741,
        NPC_KHAN_KOLK               = 13742,
        NPC_NOXXIONS_SPAWN          = 13456,    // D1's adds (stock entry)
        NPC_CORRUPT_FORCE           = 13743,    // Celebras's treants (stock spawns 55107-55109 are the first wave)
        NPC_SHARDLING               = 11783,    // Landslide's Theradrim Shardling
        NPC_SUBTERRANEAN_DIEMETRADON = 13323,   // the four at Gizlock's new point are hidden by the S0 rev

        // New: D9H's pinned names (inside kCreaturesMother; the rest of D9H's units are its own)
        NPC_FIGHT_KHAN_FIRST        = 302100,   // the five fight Khans 302100 to 302104
        NPC_FIGHT_KHAN_LAST         = 302104,
        NPC_WAR_STANDARD            = 302105,
        NPC_ZAETAR_FREED            = 302106,
        NPC_ZAETAR_BOUND_SPIRIT     = 302107,   // npc_zaetar_bound_spirit: the hard mode's trigger (D9H's template)
        NPC_SPIRIT_OF_GELK          = 302108,   // the three new inside ghosts (copies of 12239-12241, D9H)
        NPC_SPIRIT_OF_KOLK          = 302109,
        NPC_SPIRIT_OF_MAGRA         = 302110,

        // New: Q's (inside kCreaturesQuests)
        NPC_ORANGE_END_DRYAD        = 302112,   // the instance summons it at Razorlash's DONE, normal only
        NPC_DRYAD_ORANGE            = 302113,   // the section dryads (spawnMask 1, Q's rev)
        NPC_DRYAD_PURPLE            = 302114,
        NPC_DRYAD_PRISTINE          = 302115,
    };

    enum MaraudonObjects : std::uint32_t
    {
        GO_CORRUPTION_SPEWER        = 178570,   // guid 32906: opened at Noxxion's DONE and on create while DONE
        GO_ZAETARS_REMAINS          = 301600,   // D9's (stock GODI 3171)
    };

    enum MaraudonItems : std::uint32_t
    {
        ITEM_AMULET_OF_UNION        = 17758,    // shown to the Bound Spirit; one is taken at a hard mode kill
        ITEM_AMULET_OF_SPIRITS      = 17757,    // Manifest Spirit 21960 (the ghosts' gossip gives it)
    };

    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    // Spells (section 3.3; ids.yaml `maraudon`). A WP mints only inside its own slice.
    IdSlice constexpr kSpellsReservation{ 222300, 223099 };
    IdSlice constexpr kSpellsNoxxion{ 222300, 222369 };         // D1
    IdSlice constexpr kSpellsRazorlash{ 222370, 222439 };       // D2
    IdSlice constexpr kSpellsVyletongue{ 222440, 222509 };      // D3
    IdSlice constexpr kSpellsMeshlok{ 222510, 222549 };         // D4
    IdSlice constexpr kSpellsCelebras{ 222550, 222619 };        // D5
    IdSlice constexpr kSpellsRotgrip{ 222620, 222689 };         // D6
    IdSlice constexpr kSpellsLandslide{ 222690, 222759 };       // D7
    IdSlice constexpr kSpellsGizlock{ 222760, 222829 };         // D8
    IdSlice constexpr kSpellsTheradras{ 222830, 222909 };       // D9
    IdSlice constexpr kSpellsMother{ 222910, 223009 };          // D9H
    IdSlice constexpr kSpellsShared{ 223010, 223049 };          // S0 and KT helpers, copies (through the orchestrator)
    IdSlice constexpr kSpellsQuests{ 223050, 223079 };          // the instance, Q, the ghosts, the Amulet of Spirits
    IdSlice constexpr kSpellsSpare{ 223080, 223099 };           // ask the orchestrator

    inline std::array<IdSlice, 13> constexpr kSpellSlices{ {
        kSpellsNoxxion, kSpellsRazorlash, kSpellsVyletongue, kSpellsMeshlok, kSpellsCelebras, kSpellsRotgrip,
        kSpellsLandslide, kSpellsGizlock, kSpellsTheradras, kSpellsMother, kSpellsShared, kSpellsQuests,
        kSpellsSpare,
    } };

    // Creatures (section 3.3) by owner.
    IdSlice constexpr kCreaturesReservation{ 302020, 302119 };
    IdSlice constexpr kCreaturesS0{ 302020, 302029 };           // S0 (unused so far)
    IdSlice constexpr kCreaturesNoxxion{ 302030, 302037 };      // D1
    IdSlice constexpr kCreaturesRazorlash{ 302038, 302045 };    // D2
    IdSlice constexpr kCreaturesVyletongue{ 302046, 302053 };   // D3
    IdSlice constexpr kCreaturesMeshlok{ 302054, 302059 };      // D4
    IdSlice constexpr kCreaturesCelebras{ 302060, 302069 };     // D5
    IdSlice constexpr kCreaturesRotgrip{ 302070, 302075 };      // D6
    IdSlice constexpr kCreaturesLandslide{ 302076, 302083 };    // D7
    IdSlice constexpr kCreaturesGizlock{ 302084, 302091 };      // D8
    IdSlice constexpr kCreaturesTheradras{ 302092, 302099 };    // D9
    IdSlice constexpr kCreaturesMother{ 302100, 302111 };       // D9H: fight Khans, Standard, Zaetar, ghosts
    IdSlice constexpr kCreaturesQuests{ 302112, 302117 };       // Q: the dryads
    IdSlice constexpr kCreaturesSpare{ 302118, 302119 };        // ask the orchestrator

    inline std::array<IdSlice, 13> constexpr kCreatureSlices{ {
        kCreaturesS0, kCreaturesNoxxion, kCreaturesRazorlash, kCreaturesVyletongue, kCreaturesMeshlok,
        kCreaturesCelebras, kCreaturesRotgrip, kCreaturesLandslide, kCreaturesGizlock, kCreaturesTheradras,
        kCreaturesMother, kCreaturesQuests, kCreaturesSpare,
    } };

    IdSlice constexpr kGameObjectsReservation{ 301600, 301619 };
    IdSlice constexpr kSpellVisualsReservation{ 94170, 94209 };     // WP V (rows 94170-94190)
    IdSlice constexpr kDisplaysReservation{ 90420, 90423 };         // CDI / CMD (WP V): pillar, stump, mound, Standard

    // Drill tags (section 3.9; 1200-1399): each boss header owns its block of 20.
    IdSlice constexpr kDrillTagBlock{ 1200, 1399 };
    IdSlice constexpr kDrillTagsNoxxion{ 1200, 1219 };
    IdSlice constexpr kDrillTagsRazorlash{ 1220, 1239 };
    IdSlice constexpr kDrillTagsVyletongue{ 1240, 1259 };
    IdSlice constexpr kDrillTagsMeshlok{ 1260, 1279 };
    IdSlice constexpr kDrillTagsCelebras{ 1280, 1299 };
    IdSlice constexpr kDrillTagsRotgrip{ 1300, 1319 };
    IdSlice constexpr kDrillTagsLandslide{ 1320, 1339 };
    IdSlice constexpr kDrillTagsGizlock{ 1340, 1359 };
    IdSlice constexpr kDrillTagsTheradras{ 1360, 1379 };
    IdSlice constexpr kDrillTagsMother{ 1380, 1399 };               // the GM drill only (bots never fight it)

    inline std::array<IdSlice, 10> constexpr kDrillTagBlocks{ {
        kDrillTagsNoxxion, kDrillTagsRazorlash, kDrillTagsVyletongue, kDrillTagsMeshlok, kDrillTagsCelebras,
        kDrillTagsRotgrip, kDrillTagsLandslide, kDrillTagsGizlock, kDrillTagsTheradras, kDrillTagsMother,
    } };

    // The boss immunity sets (section 3.5 kick table, section 7 #5 A). 1972 (-229 + STUN, the Deadmines Pilot set)
    // for Razorlash, Vyletongue, Celebras, Rotgrip and Landslide; Noxxion -66 and Gizlock -65 kept (already stun
    // immune). Meshlok 1979 (-231 + STUN) and Theradras 1980 (-326 minus ROOT) are new rows D4 and D9 write in their
    // revs; S0 binds their stock sets until then.
    std::int32_t constexpr kImmunityStunBoss = 1972;
    std::int32_t constexpr kImmunityNoxxion = -66;
    std::int32_t constexpr kImmunityGizlock = -65;
    std::int32_t constexpr kImmunityMeshlokStock = -231;
    std::int32_t constexpr kImmunityTheradrasStock = -326;
    std::int32_t constexpr kImmunityMeshlok = 1979;         // D4's row
    std::int32_t constexpr kImmunityTheradras = 1980;       // D9's row

    // ----------------------------------------------------------------------------------------------------------------
    // Points [DB] unless marked
    // ----------------------------------------------------------------------------------------------------------------
    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;

        constexpr Vec2 XY() const { return { x, y }; }
    };

    // The Finder starts (lfg_dungeon_template 26, 272, 273; areatriggers 3133, 3134 land on the first two)
    Point3 constexpr kStartOrange{ 1019.69f, -458.31f, -43.43f, 0.31f };
    Point3 constexpr kStartPurple{ 752.91f, -616.53f, -33.11f, 1.37f };
    Point3 constexpr kStartPristine{ 495.702f, 17.3372f, -96.3128f, 3.11854f };     // a water poly (NM 6)
    // The Scepter of Celebras portal's landing (spell 21128, spell_target_position; the map 1 portal stays stock)
    Point3 constexpr kScepterLanding{ 386.27f, 33.4144f, -130.934f, 0.f };

    // Orange
    Point3 constexpr kNoxxionSpawn{ 1130.4f, -191.342f, -80.0014f, 4.64258f };       // guid 54445 (a 0.6 yd wade)
    Point3 constexpr kSpewerSpot{ 1141.01f, -191.389f, -79.012f, 0.f };              // GO guid 32906 (10.6 yd north)
    Point3 constexpr kRazorlashSpawn{ 978.887f, -10.152f, -62.5035f, 4.60767f };     // guid 54474
    // Purple
    Point3 constexpr kVyletongueSpawn{ 748.874f, -219.647f, -47.6926f, 3.1765f };    // guid 54579
    Point3 constexpr kMeshlokStock{ 769.635f, -74.2763f, -56.2423f, 3.54447f };      // guid 203506 (vacated)
    Point3 constexpr kMeshlokSpot{ 763.11f, -96.49f, -56.33f, 2.999f };              // [GPS] ruling 5 (the S0 rev)
    Point3 constexpr kCelebrasSpawn{ 726.106f, 77.9764f, -86.5913f, 6.00393f };      // guid 55104
    Point3 constexpr kCelebrasIsland{ 733.5f, 76.0f, -86.6f, 0.f };                  // the island's centroid (NM 5.5)
    Point3 constexpr kRitualSpot{ 650.99f, 74.458f, -86.865f, 0.f };                 // StaffCreator 178560
    // Pristine
    Point3 constexpr kRotgripStock{ 42.0826f, -65.9511f, -199.554f, 1.30956f };      // guid 89002 (vacated)
    Point3 constexpr kRotgripSpot{ 348.378f, -2.967f, -130.978f, 6.228f };           // [GPS] ruling 3 (the S0 rev)
    Point3 constexpr kTrunkSplit{ 314.f, 84.f, -130.f, 0.f };                        // rule 139 (NM 8.2)
    Point3 constexpr kLandslideSpawn{ 356.681f, -185.455f, -59.8156f, 3.45575f };    // guid 89018
    Point3 constexpr kGizlockStock{ 134.902f, -313.731f, -173.555f, 6.07375f };      // guid 56538 (vacated)
    Point3 constexpr kGizlockSpot{ 137.28f, -366.16f, -175.49f, 5.945f };            // [GPS] ruling 6, section 7 #18 A
    Point3 constexpr kTheradrasSpawn{ 27.8981f, 83.1932f, -124.483f, 0.240237f };    // guid 55342 (kept, #24 B)
    Point3 constexpr kRemains{ 27.96f, 62.71f, -126.89f, 4.602f };                   // [GPS] the grave (GO 301600, D9)
    Point3 constexpr kBoundSpiritSpot{ 17.30f, -2.01f, -127.67f, 4.908f };           // [GPS] 65.6 yd from the Remains

    // The stock end summons (smart_scripts 12225 id 4 and 12201 id 4: summon type 8, manual despawn)
    Point3 constexpr kCelebrasRedeemedSummon{ 726.1f, 77.976f, -86.59f, 6.f };
    Point3 constexpr kZaetarsSpiritSummon{ 28.067f, 61.875f, -123.405f, 4.67f };

    // The hard mode's ghosts (section 7 #14 A). Veng and Maraudos stay at their stock spawns (paths dropped by the
    // S0 rev); Gelk, Kolk and Magra are D9H's new entries at the designer's points. Magra's point sat on Theradrim
    // Guardian patrol 889890 (FS flag 11): moved 6 yd off the patrol line (toward -y), inside the point's 8.2 yd
    // clearance (NM 5.8) [derived; D9H's GM stand confirms with .gps].
    Point3 constexpr kVengSpot{ 1055.28f, -423.504f, -31.7805f, 1.75036f };          // guid 53970
    Point3 constexpr kMaraudosSpot{ 650.431f, -359.596f, -52.0193f, 2.42527f };      // guid 54684
    Point3 constexpr kGelkGhostSpot{ 959.94f, -130.60f, -61.95f, 4.143f };           // [GPS] (Orange)
    Point3 constexpr kKolkGhostSpot{ 835.94f, 34.25f, -86.66f, 4.806f };             // [GPS] (Purple)
    Point3 constexpr kMagraGhostDesigner{ 140.69f, -278.51f, -108.68f, 6.208f };     // [GPS] on the patrol line
    Point3 constexpr kMagraGhostSpot{ 141.84f, -284.40f, -108.68f, 6.208f };         // (Pristine) [derived]
    // Patrol 889890's two points the designer's Magra point lies between (waypoint_data points 4 and 5).
    Point3 constexpr kGuardianPatrolA{ 156.17f, -275.286f, -108.676f, 0.f };
    Point3 constexpr kGuardianPatrolB{ 138.876f, -278.577f, -108.676f, 0.f };

    // The section dryads (Q's spawns, normal only, rule 142) [GPS]
    Point3 constexpr kDryadOrange{ 1028.94f, -445.90f, -43.32f, 3.754f };
    Point3 constexpr kDryadPurple{ 759.16f, -594.54f, -33.22f, 4.461f };
    Point3 constexpr kDryadPristine{ 488.90f, 24.31f, -96.31f, 0.176f };

    // The spawns that stay down while their slot is DONE (RB-63; InstanceScript::RegisterBossSpawn).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };
    inline std::array<BossSpawn, kBossCount> constexpr kBossSpawns{ {
        { 54445, SLOT_NOXXION }, { 54474, SLOT_RAZORLASH }, { 54579, SLOT_VYLETONGUE }, { 55104, SLOT_CELEBRAS },
        { 89018, SLOT_LANDSLIDE }, { 56538, SLOT_GIZLOCK }, { 89002, SLOT_ROTGRIP }, { 55342, SLOT_THERADRAS },
    } };
    std::uint32_t constexpr kMeshlokSpawnGuid = 203506;
    std::uint32_t constexpr kSpewerSpawnGuid = 32906;
    inline std::array<std::uint32_t, 4> constexpr kDiemetradonGuids{ { 56539, 56540, 56541, 56542 } };

    // ----------------------------------------------------------------------------------------------------------------
    // The section of a point (P11): the section of the nearest anchor (the starts, the boss spots, the ghosts and the
    // dryads). The wings share no floor but the trunk near the hub (782, -192, -72); a point there reads the nearer
    // wing. For logs, GM commands and tests; no mechanic keys off it across sections (rule 125).
    // ----------------------------------------------------------------------------------------------------------------
    struct SectionAnchor
    {
        Point3 at;
        std::uint32_t section;
    };
    inline std::array<SectionAnchor, 25> constexpr kSectionAnchors{ {
        { kStartOrange, SECTION_ORANGE }, { kDryadOrange, SECTION_ORANGE }, { kNoxxionSpawn, SECTION_ORANGE },
        { kRazorlashSpawn, SECTION_ORANGE }, { kVengSpot, SECTION_ORANGE }, { kGelkGhostSpot, SECTION_ORANGE },
        { kStartPurple, SECTION_PURPLE }, { kDryadPurple, SECTION_PURPLE }, { kVyletongueSpawn, SECTION_PURPLE },
        { kMeshlokSpot, SECTION_PURPLE }, { kMeshlokStock, SECTION_PURPLE }, { kCelebrasSpawn, SECTION_PURPLE },
        { kMaraudosSpot, SECTION_PURPLE }, { kKolkGhostSpot, SECTION_PURPLE }, { kRitualSpot, SECTION_PURPLE },
        { kStartPristine, SECTION_PRISTINE }, { kDryadPristine, SECTION_PRISTINE }, { kRotgripSpot, SECTION_PRISTINE },
        { kScepterLanding, SECTION_PRISTINE }, { kLandslideSpawn, SECTION_PRISTINE },
        { kGizlockSpot, SECTION_PRISTINE }, { kTheradrasSpawn, SECTION_PRISTINE }, { kRemains, SECTION_PRISTINE },
        { kBoundSpiritSpot, SECTION_PRISTINE }, { kMagraGhostSpot, SECTION_PRISTINE },
    } };

    inline std::uint32_t SectionOf(Vec2 p, float z)
    {
        std::uint32_t best = SECTION_ORANGE;
        float bestD = std::numeric_limits<float>::max();
        for (SectionAnchor const& a : kSectionAnchors)
        {
            float const dz = a.at.z - z;
            float const d = DungeonKit::Distance(a.at.XY(), p) + std::fabs(dz);
            if (d < bestD)
            {
                bestD = d;
                best = a.section;
            }
        }
        return best;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The floor filter's pure half (P2, rule 133; section 7 #20 A, #21 A). Every random pick, landing and throw
    // filters to the boss's room on the walkable floor and to water no deeper than a wade. A pick that fails slides
    // inward along its line from the centre (the boss) to the last floor cell at least kSlideMinYd from the centre;
    // nothing there: the caller re-rolls. The engine half (MaraudonShared.h FloorAt / SlideToFloor / FloorAtBearing)
    // supplies the probe: the floor height of a cell, or nothing when the cell is off the room, off the floor band or
    // deeper than kWadeMaxYd.
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kWadeMaxYd = 1.5f;
    float constexpr kSlideMinYd = 10.f;
    float constexpr kSlideStepYd = 1.f;

    constexpr bool WadeOk(float depthYd)
    {
        return depthYd <= kWadeMaxYd;
    }

    struct FloorCell
    {
        Vec2 p;
        float z = 0.f;
    };

    // `probe(Vec2) -> std::optional<float>`: the cell's floor height, or nothing. `wanted` itself first; then every
    // `step` yd back toward `center`, the last try exactly `minFromCenter` out. A `wanted` within `minFromCenter`
    // of the centre gets its own try only.
    template <typename Probe>
    std::optional<FloorCell> SlideInward(Vec2 center, Vec2 wanted, Probe&& probe, float minFromCenter = kSlideMinYd,
        float step = kSlideStepYd)
    {
        if (std::optional<float> const z = probe(wanted))
            return FloorCell{ wanted, *z };
        float const d = DungeonKit::Distance(center, wanted);
        if (d <= minFromCenter || step <= 0.f)
            return std::nullopt;
        float const o = DungeonKit::BearingTo(center, wanted);
        std::uint32_t const steps = static_cast<std::uint32_t>((d - minFromCenter) / step);
        for (std::uint32_t i = 1; i <= steps; ++i)
        {
            Vec2 const p = DungeonKit::Advance(center, o, d - float(i) * step);
            if (std::optional<float> const z = probe(p))
                return FloorCell{ p, *z };
        }
        if (d - float(steps) * step > minFromCenter + 1e-3f)
        {
            Vec2 const p = DungeonKit::Advance(center, o, minFromCenter);
            if (std::optional<float> const z = probe(p))
                return FloorCell{ p, *z };
        }
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Corruption Spewer (stock rule, FACTS-STOCK flag 5): open once Noxxion is DONE, at the kill and on create.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool SpewerOpen(std::uint32_t noxxionSlot)
    {
        return noxxionSlot == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The rare (section 7 #13 A, rule 128): Meshlok rolled once per instance at the first Update, saved, never
    // re-rolled; present on normal and heroic alike.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kMeshlokPresentPct = 15;
    std::uint32_t constexpr kRareDespawnDelayMs = 1000;

    constexpr bool MeshlokHidden(std::uint32_t roll)
    {
        return roll == DungeonKit::Roll::Absent;
    }

    constexpr bool MeshlokDespawnNow(std::uint32_t roll, bool alive, bool inCombat)
    {
        return alive && !inCombat && MeshlokHidden(roll);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The end summons (the stock SmartAI's, moved into the instance): summoned at the slot's DONE and again after a
    // reload while it is DONE, only where the grid is loaded (the watch retries). Q's Orange end dryad is normal only
    // (rule 142).
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool EndSummonDue(std::uint32_t slotState, bool present, bool gridLoaded)
    {
        return slotState == DungeonKit::State::Done && !present && gridLoaded;
    }

    constexpr bool OrangeEndDryadDue(std::uint32_t razorlashSlot, bool heroic, bool present, bool gridLoaded)
    {
        return !heroic && EndSummonDue(razorlashSlot, present, gridLoaded);
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode: Mother of the Centaur (section 3.7, rule 127, section 7 #15 A). One saver: Zaetar's Bound
    // Spirit's gossip (D9H), heroic, a human carrying an Amulet of Union. One clearer: Theradras's DONE (after the hard
    // mode kill takes one amulet) or the instance reset (a new instance; the GM's reset too). The flag holds through
    // wipes; a second talk while armed is a no-op.
    // ----------------------------------------------------------------------------------------------------------------
    enum class ArmCheck : std::uint8_t
    {
        Ok = 0,
        NotHeroic,
        Bot,
        NoAmulet,
        Done,           // Theradras is DONE: nothing left to arm
        Fighting,       // she is in combat
        AlreadyArmed,   // a no-op
    };

    constexpr char const* ArmCheckName(ArmCheck c)
    {
        switch (c)
        {
            case ArmCheck::Ok:
                return "ok";
            case ArmCheck::NotHeroic:
                return "not-heroic";
            case ArmCheck::Bot:
                return "bot";
            case ArmCheck::NoAmulet:
                return "no-amulet";
            case ArmCheck::Done:
                return "done";
            case ArmCheck::Fighting:
                return "fighting";
            case ArmCheck::AlreadyArmed:
                return "already-armed";
        }
        return "?";
    }

    constexpr ArmCheck HardModeArmCheck(bool heroic, std::uint32_t theradrasSlot, bool armed, bool bot,
        bool hasAmulet)
    {
        if (!heroic)
            return ArmCheck::NotHeroic;
        if (bot)
            return ArmCheck::Bot;
        if (theradrasSlot == DungeonKit::State::Done)
            return ArmCheck::Done;
        if (theradrasSlot == DungeonKit::State::InProgress)
            return ArmCheck::Fighting;
        if (armed)
            return ArmCheck::AlreadyArmed;
        if (!hasAmulet)
            return ArmCheck::NoAmulet;
        return ArmCheck::Ok;
    }

    // The Bound Spirit may arm now (its gossip line shows): heroic, Theradras neither fighting nor DONE, not armed.
    constexpr bool HardModeOpen(bool heroic, std::uint32_t theradrasSlot, bool armed)
    {
        return heroic && !armed && theradrasSlot != DungeonKit::State::InProgress
            && theradrasSlot != DungeonKit::State::Done;
    }

    // Her pull is the hard mode (the instance decides at slot 7 IN_PROGRESS).
    constexpr bool HardModePull(bool heroic, bool armed)
    {
        return heroic && armed;
    }

    // The loot bit on her body: the hard mode pull, while she fights (a wipe's reset body starts unlit again; the bit
    // set at the pull stays on the corpse, whose loot is filled before the slot goes DONE).
    constexpr bool HardModeLootLit(bool hardModePull, std::uint32_t theradrasSlot)
    {
        return hardModePull && theradrasSlot == DungeonKit::State::InProgress;
    }

    // `.dbtest mara hardmode on|off`: heroic only to arm; never while she fights or once she is DONE.
    constexpr bool GmHardModeAllowed(bool heroic, std::uint32_t theradrasSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && theradrasSlot != DungeonKit::State::InProgress
            && theradrasSlot != DungeonKit::State::Done;
    }

    // The amulet the hard mode kill takes (section 7 #15 A): the shower's, if the shower is in the instance and carries
    // one; else the first other player in the instance carrying one; else none (logged). A wipe, an evade or a reset
    // never takes one.
    struct AmuletHolder
    {
        std::uint64_t guid = 0;
        bool shower = false;
        bool hasAmulet = false;
    };

    inline std::optional<std::size_t> PickAmuletHolder(std::vector<AmuletHolder> const& players)
    {
        for (std::size_t i = 0; i < players.size(); ++i)
            if (players[i].shower && players[i].hasAmulet)
                return i;
        for (std::size_t i = 0; i < players.size(); ++i)
            if (players[i].hasAmulet)
                return i;
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DONE stays DONE (RB-63): BossAI::_Reset writes NOT_STARTED on every reset; only the GM reopens a slot.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BossStateChangeAllowed(std::uint32_t current, std::uint32_t wanted, bool gm)
    {
        return gm || current != DungeonKit::State::Done || wanted == DungeonKit::State::Done;
    }

    // A section is done when its end boss is (rule 125: each section reads only its own slots).
    template <typename States>
    constexpr bool SectionDone(States const& states, std::uint32_t section)
    {
        return section < kSectionCount && states[kSectionEnd[section]] == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (section 3.8; NAVMESH sections 4, 5). Boxes with about 1 yd of margin; a capped room is the box cut to a
    // circle round the fight point (the circle's 32 points clamped into the box). A boss WP that needs a tighter area
    // cuts its own.
    // ----------------------------------------------------------------------------------------------------------------
    inline ArenaRegion Box(float x0, float x1, float y0, float y1, float zMin, float zMax)
    {
        return ArenaRegion::Polygon({ { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } }, zMin, zMax);
    }

    inline ArenaRegion CappedBox(Vec2 center, float cap, float x0, float x1, float y0, float y1, float zMin, float zMax)
    {
        std::uint32_t constexpr kSides = 32;
        std::vector<Vec2> points;
        points.reserve(kSides);
        for (std::uint32_t i = 0; i < kSides; ++i)
        {
            Vec2 p = DungeonKit::Advance(center, float(i) * DungeonKit::kTwoPi / float(kSides), cap);
            p.x = std::clamp(p.x, x0, x1);
            p.y = std::clamp(p.y, y0, y1);
            if (points.empty() || DungeonKit::Distance(points.back(), p) > 0.05f)
                points.push_back(p);
        }
        if (points.size() > 1 && DungeonKit::Distance(points.front(), points.back()) <= 0.05f)
            points.pop_back();
        return ArenaRegion::Polygon(std::move(points), zMin, zMax);
    }

    // Noxxion's arena (t 5, cap 80): x 1051.2..1166.2 by y -267.8..-175.2, z -92..-66; capped 50 yd round him (NM 5.1:
    // walls 14-16 yd west, the long floor east). The pond is a 0.6 yd wade.
    float constexpr kNoxxionCapYd = 50.f;
    inline Arena NoxxionArena()
    {
        return Arena(CappedBox(kNoxxionSpawn.XY(), kNoxxionCapYd, 1050.2f, 1167.2f, -268.8f, -174.2f, -94.f, -63.f));
    }
    // Razorlash's hall (t 5): x 921.2..1003.8 by y -79.2..7.8, z -62.8..-59.2 (2,920 sq yd; the east arm 60-70 yd)
    inline Arena RazorlashArena() { return Arena(Box(920.2f, 1004.8f, -80.2f, 8.8f, -64.8f, -56.2f)); }
    // Vyletongue's cave (t 5): x 680.8..752.8 by y -272.8..-158.8, z -57.4..-45.0 (3,627 sq yd; the slimes 11-17 yd
    // below on another level stay out of the band's floor)
    inline Arena VyletongueArena() { return Arena(Box(679.8f, 753.8f, -273.8f, -157.8f, -59.4f, -42.f)); }
    // Meshlok's pool (t 5, cap 100): x 663.2..801.2 by y -165.2..-33.8, z -62.5..-50.6; capped 50 yd round his ruling 5
    // point (NM 5.4: a wade; the dry bank 25 yd south-east at (750, -117))
    float constexpr kMeshlokCapYd = 50.f;
    inline Arena MeshlokArena()
    {
        return Arena(CappedBox(kMeshlokSpot.XY(), kMeshlokCapYd, 662.2f, 802.2f, -166.2f, -32.8f, -64.5f, -47.6f));
    }
    // Celebras's lake (t 5, cap 100): x 626.2..825.8 by y 11.2..116.2, z -88.9..-81.4; capped 60 yd round the island's
    // centroid (NM 5.5; the leash box of the D5 digest; the lake is a 1.0 yd wade)
    float constexpr kCelebrasCapYd = 60.f;
    inline Arena CelebrasArena()
    {
        return Arena(CappedBox(kCelebrasIsland.XY(), kCelebrasCapYd, 625.2f, 826.8f, 10.2f, 117.2f, -90.9f, -78.4f));
    }
    // Landslide's cave (t 5): x 300.2..370.8 by y -233.8..-163.8, z -59.9..-56.1 (2,674 sq yd; the lane frame is D7's)
    inline Arena LandslideArena() { return Arena(Box(299.2f, 371.8f, -234.8f, -162.8f, -61.9f, -53.1f)); }
    // Gizlock's ledge (t 5, cap 80): x 129.8..191.8 by y -395.8..-286.8, z -175.1..-164.0; capped 30 yd round his ruled
    // point (NM 5.8: 1,478 sq yd within 30 yd; the back edge 7-13 yd on bearings 90-240)
    float constexpr kGizlockCapYd = 30.f;
    inline Arena GizlockArena()
    {
        return Arena(CappedBox(kGizlockSpot.XY(), kGizlockCapYd, 128.8f, 192.8f, -396.8f, -285.8f, -177.1f, -161.f));
    }
    // Rotgrip's lake (t 5, cap 80): x 268.8..426.2 by y -82.8..76.8, z -130.5..-126.4; capped 40 yd round his ruling 3
    // point (NM 5.6: water 3+ yd deep begins 43 yd north; the trunk split (314, 84) stays outside, rule 139)
    float constexpr kRotgripCapYd = 40.f;
    inline Arena RotgripArena()
    {
        return Arena(CappedBox(kRotgripSpot.XY(), kRotgripCapYd, 267.8f, 427.2f, -83.8f, 77.8f, -132.5f, -123.4f));
    }
    // Theradras's dry platform (ground polys joined to the Remains): x -22.8..78.2 by y -63.8..102.2, z -129.7..-123.4
    // (9,773 sq yd, NM 5.9). The lake 38 yd toward bearing 72 sits inside the box's corner at z -129.3: D9 grips the
    // knockback; the floor filter's depth test keeps picks out of it.
    inline Arena TheradrasArena() { return Arena(Box(-23.8f, 79.2f, -64.8f, 103.2f, -131.7f, -120.4f)); }

    // The floor bounds the bots' shapes take (rule 14, RB-80): the rooms whose rims drop or end in walls close by
    // (Noxxion's west walls, Gizlock's ledge end, Theradras's lake step). A WP may widen the list.
    constexpr bool FloorBoundsStrict(std::uint32_t slot)
    {
        return slot == SLOT_NOXXION || slot == SLOT_GIZLOCK || slot == SLOT_THERADRAS;
    }

    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_NOXXION:
                return NoxxionArena();
            case SLOT_RAZORLASH:
                return RazorlashArena();
            case SLOT_VYLETONGUE:
                return VyletongueArena();
            case SLOT_CELEBRAS:
                return CelebrasArena();
            case SLOT_LANDSLIDE:
                return LandslideArena();
            case SLOT_GIZLOCK:
                return GizlockArena();
            case SLOT_ROTGRIP:
                return RotgripArena();
            case SLOT_THERADRAS:
                return TheradrasArena();
            default:
                return Arena();
        }
    }

    // The fight point of a slot (the arena's centre for the floor filter and `.dbtest mara boss`).
    inline Point3 const& BossSpot(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_NOXXION:
                return kNoxxionSpawn;
            case SLOT_RAZORLASH:
                return kRazorlashSpawn;
            case SLOT_VYLETONGUE:
                return kVyletongueSpawn;
            case SLOT_CELEBRAS:
                return kCelebrasSpawn;
            case SLOT_LANDSLIDE:
                return kLandslideSpawn;
            case SLOT_GIZLOCK:
                return kGizlockSpot;
            case SLOT_ROTGRIP:
                return kRotgripSpot;
            default:
                return kTheradrasSpawn;
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (section 3.6): normal x2.0 of the spec's numbers (section 7 #4 A), heroic the spec's as written (section
    // 7 #3 A: no x1.25, no x1.5). Built health = ceil(basehp0 x HealthModifier) (expansion 0, rank ignored): the
    // modifiers below, 3 decimals, land within 5 of the target. The heroic column is WP-H's to emit.
    // ----------------------------------------------------------------------------------------------------------------
    // creature_classlevelstats basehp0 (expansion 0; SELECT 2026-12-17): warrior 44 / 46 / 48, paladin 46.
    std::uint32_t constexpr kBaseHealthWarrior44 = 1782;
    std::uint32_t constexpr kBaseHealthWarrior46 = 1919;
    std::uint32_t constexpr kBaseHealthPaladin46 = 1535;
    std::uint32_t constexpr kBaseHealthWarrior48 = 2062;

    // The pinned heroic bot-DPS basis (section 3.6, rule 129, RB-147): 1,250 per DPS, group 4,625, about 3,930
    // effective at 0.85 uptime. Every rule 20 row uses it; clear-tune re-asks after CLEAR1.
    std::uint32_t constexpr kHeroicDpsPerDps = 1250;
    std::uint32_t constexpr kHeroicGroupDps = 4625;
    std::uint32_t constexpr kHeroicEffectiveDps = 3930;

    namespace Health
    {
        // R-C3 B (user 2026-12-19, CLEAR3): normal 176,000 -> 132,000 (CLEAR3 normal kill 288 s at ~830 boss DPS
        // against a ~152 s budget, once line of sight was fixed); heroic unchanged.
        NH<std::uint32_t> constexpr kNoxxion{ 132000, 225000 };     // 68.786 on warrior 46
        NH<std::uint32_t> constexpr kRazorlash{ 200000, 400000 };   // 104.221 on warrior 46
        NH<std::uint32_t> constexpr kVyletongue{ 156000, 375000 };  // 87.543 on warrior 44
        NH<std::uint32_t> constexpr kMeshlok{ 130000, 240000 };     // 67.744 on warrior 46 (rare elite)
        NH<std::uint32_t> constexpr kCelebras{ 250000, 630000 };    // 162.867 on paladin 46
        NH<std::uint32_t> constexpr kRotgrip{ 250000, 350000 };     // 121.242 on warrior 48
        NH<std::uint32_t> constexpr kLandslide{ 170000, 300000 };   // 82.445 on warrior 48
        NH<std::uint32_t> constexpr kGizlock{ 230000, 480000 };     // 111.543 on warrior 48
        NH<std::uint32_t> constexpr kTheradras{ 260000, 370000 };   // 126.092 on warrior 48
        // The hard mode (human only; the spec's): D9H's Tune owns the values, these mirror them.
        std::uint32_t constexpr kMother = 430000;
        std::uint32_t constexpr kFightKhan = 50000;
        std::uint32_t constexpr kWarStandard = 15000;
        // The five manifested ghost Khans' heroic bodies (section 7 #28 A; WP-H's `extra=`).
        std::uint32_t constexpr kGhostKhanHeroic = 25000;
    }

    // The bosses' creature_template HealthModifier (the DT stubs; lib/test_mara_npcs.py reads these lines).
    namespace HealthModifier
    {
        float constexpr kNoxxion = 68.786f;   // R-C3 B
        float constexpr kRazorlash = 104.221f;
        float constexpr kVyletongue = 87.543f;
        float constexpr kMeshlok = 67.744f;
        float constexpr kCelebras = 162.867f;
        float constexpr kRotgrip = 121.242f;
        float constexpr kLandslide = 82.445f;
        float constexpr kGizlock = 111.543f;
        float constexpr kTheradras = 126.092f;
    }

    // The shortest warning a telegraph gets (rule 7).
    std::uint32_t constexpr kWarnFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The save string (section 3.2): "M A R <8 states> <4 extras>". The stock script wrote "M A <Noxxion's data>":
    // ParseMaraSave reads that too (Noxxion DONE or fresh; every other slot fresh; the instance then seeds DONE slots
    // from the completed-encounter mask).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "MAR";
    char constexpr kStockSaveHeader[] = "MA";
    std::size_t constexpr kStockSaveFields = 1;

    enum SaveExtra : std::size_t
    {
        EXTRA_MESHLOK_ROLL      = 0,    // DATA_MESHLOK_ROLL
        EXTRA_MESHLOK_KILLED    = 1,    // DATA_MESHLOK_KILLED
        EXTRA_HARD_MODE_ARMED   = 2,    // DATA_HARD_MODE_ARMED
        EXTRA_HARD_MODE_SHOWER  = 3,    // the shower's player guid counter (0: none or the GM's arming)
    };
    std::size_t constexpr kSaveExtraCount = 4;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct MaraSave
    {
        BossStates states{};
        std::uint32_t meshlokRoll = 0;
        std::uint32_t meshlokKilled = 0;
        std::uint32_t hardModeArmed = 0;
        std::uint32_t hardModeShower = 0;
        bool legacy = false;        // read from a stock "MA" string (not written back)
    };

    inline std::string FormatMaraSave(MaraSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_MESHLOK_ROLL] = s.meshlokRoll;
        extras[EXTRA_MESHLOK_KILLED] = s.meshlokKilled;
        extras[EXTRA_HARD_MODE_ARMED] = s.hardModeArmed;
        extras[EXTRA_HARD_MODE_SHOWER] = s.hardModeShower;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The loaded values the rules allow: the roll a Roll value; the kill 0 / 1; the flag 0 / 1 and off on normal or
    // once Theradras is DONE; the shower only with the flag.
    inline void SanitizeMaraSave(MaraSave& s, bool heroic)
    {
        s.meshlokRoll = DungeonKit::SanitizeLoadedRoll(s.meshlokRoll);
        s.meshlokKilled = s.meshlokKilled ? 1 : 0;
        s.hardModeArmed = (s.hardModeArmed && heroic && s.states[SLOT_THERADRAS] != DungeonKit::State::Done) ? 1 : 0;
        if (!s.hardModeArmed)
            s.hardModeShower = 0;
    }

    // The stock script's "M A <n>" (WriteSaveDataMore after the header; no boss states: the stock set no boss number).
    // Its one field is Noxxion's data (the stock SmartAI wrote 3 at his death): DONE stays, anything else is fresh.
    inline bool ReadStockMaraSave(std::string const& in, DungeonKit::StateSave& out)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, kStockSaveHeader, kStockSaveFields, kStockSaveFields, fields))
            return false;
        out.states.assign(kBossCount, DungeonKit::State::NotStarted);
        out.states[SLOT_NOXXION] = fields[0] == DungeonKit::State::Done ? DungeonKit::State::Done
            : DungeonKit::State::NotStarted;
        out.extras.assign(kSaveExtraCount, 0);
        return true;
    }

    // Reads FormatMaraSave's string, or the stock one (states pass DungeonKit::SanitizeLoadedState). False (a fresh
    // instance): empty, an unknown header, or a stock string without its number.
    inline bool ParseMaraSave(std::string const& in, MaraSave& out, bool heroic)
    {
        out = MaraSave{};
        DungeonKit::StateSave raw;
        bool legacy = false;
        DungeonKit::LegacySaveReader const reader = [&legacy](std::string const& s, DungeonKit::StateSave& o)
        {
            legacy = ReadStockMaraSave(s, o);
            return legacy;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, reader))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        out.meshlokRoll = raw.extras[EXTRA_MESHLOK_ROLL];
        out.meshlokKilled = raw.extras[EXTRA_MESHLOK_KILLED];
        out.hardModeArmed = raw.extras[EXTRA_HARD_MODE_ARMED];
        out.hardModeShower = raw.extras[EXTRA_HARD_MODE_SHOWER];
        out.legacy = legacy;
        SanitizeMaraSave(out, heroic);
        return true;
    }

    // A lockout whose completed-encounter mask has bits a loaded or fresh state lacks (a stock-era kill, a legacy
    // save): those slots start DONE. Bits 0 to 7 are slots 0 to 7. Returns the slots it set.
    inline std::uint32_t SeedFromCompletedMask(BossStates& states, std::uint32_t completedMask)
    {
        std::uint32_t seeded = 0;
        for (std::uint32_t slot = 0; slot < kBossCount; ++slot)
            if ((completedMask & (1u << slot)) && states[slot] != DungeonKit::State::Done)
            {
                states[slot] = DungeonKit::State::Done;
                seeded |= 1u << slot;
            }
        return seeded;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The script files and names (tests/mara_test.cpp, lib/test_mara_npcs.py)
    // ----------------------------------------------------------------------------------------------------------------
    // The boss files whose `struct boss_` AIs call NoAssist first in UpdateAI (rule 29): one per boss WP. The hard mode
    // package (theradras_hard_mode.cpp) has no `struct boss_` (D9H runs inside Theradras's AI); its combat adds call
    // NoAssist first, pinned by D9H's own test.
    inline std::array<char const*, 9> constexpr kBossFiles{ {
        "boss_noxxion_rework.cpp", "boss_razorlash_rework.cpp", "boss_lord_vyletongue_rework.cpp",
        "boss_meshlok_rework.cpp", "boss_celebras_the_cursed_rework.cpp", "boss_rotgrip_rework.cpp",
        "boss_landslide_rework.cpp", "boss_tinkerer_gizlock_rework.cpp", "boss_princess_theradras_rework.cpp",
    } };

    // The ScriptNames the DT stubs bind (lib/test_mara_npcs.py pins them against _common.py): the nine bosses, then
    // every add one boss file or theradras_hard_mode.cpp registers (one row per entry; the add entries are the boss
    // headers' slice constants, written as literals here so this header includes none of them).
    struct ScriptBinding
    {
        std::uint32_t entry;
        char const* scriptName;
    };
    inline std::array<ScriptBinding, 34> constexpr kScriptBindings{ {
        { NPC_NOXXION, "boss_noxxion_rework" },
        { NPC_RAZORLASH, "boss_razorlash_rework" },
        { NPC_VYLETONGUE, "boss_lord_vyletongue_rework" },
        { NPC_MESHLOK, "boss_meshlok_rework" },
        { NPC_CELEBRAS, "boss_celebras_the_cursed_rework" },
        { NPC_ROTGRIP, "boss_rotgrip_rework" },
        { NPC_LANDSLIDE, "boss_landslide_rework" },
        { NPC_GIZLOCK, "boss_tinkerer_gizlock_rework" },
        { NPC_THERADRAS, "boss_princess_theradras_rework" },
        { NPC_NOXXIONS_SPAWN, "npc_noxxion_spawn" },                    // D1 (noxxion.py)
        { 302038, "npc_razorlash_hedgeroot" },                          // D2 (razorlash.py)
        { 302046, "npc_vyle_image_rework" },                            // D3 (lord_vyletongue.py)
        { 302048, "npc_smoke_stalker_rework" },
        { 302054, "npc_mara_bog_pod_rework" },                          // D4 (meshlok.py)
        { NPC_CORRUPT_FORCE, "npc_corrupt_force_rework" },              // D5 (celebras_the_cursed.py)
        { 302060, "npc_spirit_of_celebras_rework" },
        { 302061, "npc_shade_of_the_curse_rework" },
        { 302071, "npc_young_rotjaw" },                                 // D6 (rotgrip.py)
        { 302076, "npc_theradrim_shardling" },                          // D7 (landslide.py)
        { 302077, "npc_avalanche_boulder" },
        { 302092, "npc_mara_theradras_bond_rework" },                   // D9 (princess_theradras.py)
        { 302093, "npc_mara_theradras_bond_rework" },
        { 302094, "npc_mara_theradras_bond_rework" },
        { 302095, "npc_mara_theradras_dust_devil_rework" },
        { 302100, "npc_mara_mother_khan_rework" },                      // D9H (theradras_hard_mode.py)
        { 302101, "npc_mara_mother_khan_rework" },
        { 302102, "npc_mara_mother_khan_rework" },
        { 302103, "npc_mara_mother_khan_rework" },
        { 302104, "npc_mara_mother_khan_rework" },
        { NPC_WAR_STANDARD, "npc_mara_war_standard_rework" },
        { NPC_ZAETAR_FREED, "npc_mara_zaetar_freed_rework" },
        { NPC_SPIRIT_OF_GELK, "npc_mara_khan_ghost_rework" },
        { NPC_SPIRIT_OF_KOLK, "npc_mara_khan_ghost_rework" },
        { NPC_SPIRIT_OF_MAGRA, "npc_mara_khan_ghost_rework" },
    } };
    // The file that registers D9H's adds (it has no `struct boss_`, so it is not in kBossFiles).
    char constexpr kHardModeFile[] = "theradras_hard_mode.cpp";
    // D9H's trigger NPC (its template is D9H's; the script is registered from S0's stub).
    char constexpr kBoundSpiritScriptName[] = "npc_zaetar_bound_spirit";

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }
}

#endif

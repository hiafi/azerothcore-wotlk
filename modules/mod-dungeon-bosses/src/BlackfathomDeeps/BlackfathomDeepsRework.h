/*
 * mod-dungeon-bosses, Blackfathom Deeps (map 48): the shared ids, boss slots, data ids, the instance's pure rules (the
 * Fires of Aku'mai and the portal, the shrine and the altar, the hard mode The Void and the Twilight Reliquary), the
 * measured points, rooms, health and the save string of the Blackfathom Deeps build
 * (.agents/plans/blackfathom-deeps-build/blackfathom-deeps-build.HANDOFF.md sections 1, 3.2, 3.3, 3.6 to 3.8 and the
 * user's rulings in section 10; build spec docs/dungeons/blackfathom-deeps-rework.md, whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: BlackfathomDeepsShared.h (and its pure half BlackfathomDeepsSharedLogic.h); the shared kit
 * (src/Kit/) under all of it.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`) in its own <Boss>Logic.h, and
 * asks for a change here in its report ("Shared-file request"). The gear stage's files (blackfathom_deeps_items.cpp,
 * blackfathom_deeps_hard_mode_items.cpp, their Logic and Common headers) are not this build's.
 *
 * Mirrored stock code (AGENTS.md credit rule): the stock instance
 * (src/server/scripts/Kalimdor/BlackfathomDeeps/instance_blackfathom_deeps.cpp, untouched; Yehonal, Kargatum,
 * Kitzunu, Skjalf, Noxies) defines the data namespace this file keeps (0 the shrine, 1 to 4 the fires, 5 the Aku'mai
 * event, 6 Aku'mai) and the Fires of Aku'mai rule carried here: the waves' summoned Snapjaws, Softshells, Servants
 * and Crustaceans are counted, and the portal opens when all four fires are lit and the count is back at zero.
 *
 * Frame: +x is north, +y is west (WoW's own). DB positions are exact ([DB]); the user's `.gps` captures are [GPS]
 * (ORCH-NOTES 2026-12-11, they replace the estimates); every other point and room is [navmesh estimate]
 * (NAVMESH-REPORT sections 2, 4 and 5) or [derived]. The rooms are the NAVMESH mesh areas' bounding boxes with 1 yd of
 * margin and a z band of about [floor - 2, top + 3]; a boss WP that needs a tighter pick area cuts its own in its
 * Logic header. The playtest checks the edges with `.dbtest bfd where` and .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_REWORK_H
#define MOD_DUNGEON_BOSSES_BLACKFATHOM_DEEPS_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace BlackfathomDeepsRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapBlackfathomDeeps = 48;
    // The stock instance name (section 3.2, section 7 #2): modules load after the core scripts, and a database-bound
    // script registered later under the same name replaces the earlier one, so instance_template 48 is untouched.
    char constexpr kInstanceScriptName[] = "instance_blackfathom_deeps";
    // `.dbtest bfd <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest bfd";
    // DungeonKit::LogMechanic(kLogDungeon, "<boss>", "<mechanic>", ...) = "blackfathom-deeps-build <boss> <mechanic>"
    // (section 3.2: one line per firing with hp=<pct> t=<s>, one pull line per pull).
    char constexpr kLogDungeon[] = "blackfathom-deeps-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)) in DungeonEncounter bit order: the client's lockout list,
    // the completed-encounter mask and DC's roster read them. Baron Aquanis takes the free bit 4 (encounter 1170, S0's
    // row). The order is fixed: the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum BlackfathomDeepsBosses : std::uint32_t
    {
        SLOT_GHAMOORA       = 0,    // D2, encounter 219
        SLOT_SAREVESS       = 1,    // D3, encounter 220
        SLOT_GELIHAST       = 2,    // D4, encounter 221
        SLOT_LORGUS         = 3,    // D5, encounter 222
        SLOT_BARON          = 4,    // D1, encounter 1170 (new, S0)
        SLOT_SERRAKIS       = 5,    // D7, encounter 224
        SLOT_KELRIS         = 6,    // D6, encounter 225
        SLOT_AKUMAI         = 7,    // D8 and D8H, encounter 226: the run's end (LFG 10, heroic LFG 336)
    };
    std::uint32_t constexpr kBossCount = 8;

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Ghamoo-ra", "Lady Sarevess", "Gelihast", "Lorgus Jett", "Baron Aquanis", "Old Serra'kis",
        "Twilight Lord Kelris", "Aku'mai",
    } };

    // The log keys ("blackfathom-deeps-build <key> ...") and the `.dbtest bfd <key>` tables, by slot.
    inline std::array<char const*, kBossCount> constexpr kBossKeys{ {
        "ghamoora", "sarevess", "gelihast", "lorgus", "baron", "serrakis", "kelris", "akumai",
    } };
    char constexpr kVoidKey[] = "void";             // D8H's log key and `.dbtest bfd void` table
    char constexpr kReliquaryKey[] = "reliquary";   // D8H's GO: `.dbtest bfd reliquary`

    // The route order (section 3.12, DC's orderOverride): Baron, Ghamoo-ra, Sarevess, Gelihast, Lorgus, Kelris,
    // Serra'kis, Aku'mai.
    inline std::array<std::uint32_t, kBossCount> constexpr kRouteOrder{ {
        SLOT_BARON, SLOT_GHAMOORA, SLOT_SAREVESS, SLOT_GELIHAST, SLOT_LORGUS, SLOT_KELRIS, SLOT_SERRAKIS, SLOT_AKUMAI,
    } };

    // The DungeonEncounter rows by slot (FACTS-STOCK 4): stock 219 to 226 with 223 never used (bit 4 free); Baron's
    // 1170 is S0's (source/world/dungeons/blackfathom_deeps.py, OrderIndex -1000: first on the route). Heroic copies
    // 1171 to 1178 are WP-H's (paired by OrderIndex and Bit; DT pins the pairing).
    inline std::array<std::uint32_t, kBossCount> constexpr kEncounterNormal{ {
        219, 220, 221, 222, 1170, 224, 225, 226 } };
    std::uint32_t constexpr kEncounterBaron = 1170;
    std::uint32_t constexpr kEncounterHeroicFirst = 1171;
    std::uint32_t constexpr kEncounterHeroicLast = 1178;
    std::uint32_t constexpr kLfgNormal = 10;            // its final encounter 226 (Aku'mai)
    std::uint32_t constexpr kLfgHeroic = 336;           // WP-H's copy
    std::uint32_t constexpr kMapDifficultyHeroic = 1016;
    std::uint32_t constexpr kAccessRequirementHeroic = 138;

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. 0 to 6 keep the stock meaning (the fires' SmartAI writes 1 to 4, DC reads
    // 1 to 4 and 5); the build's own ids start at 100. A Set the rules refuse is logged and ignored.
    // ----------------------------------------------------------------------------------------------------------------
    enum BlackfathomDeepsData : std::uint32_t
    {
        // Stock (blackfathom_deeps.h TYPE_*). Get: the value (NOT_STARTED or DONE). Set(DONE): once; any other value
        // is ignored. Saved.
        DATA_SHRINE             = 0,    // TYPE_GELIHAST: the Shrine of Gelihast is usable (Gelihast DONE)
        DATA_FIRE_1             = 1,    // TYPE_FIRE1 .. TYPE_FIRE4: each fire lit (its GO SmartAI writes it, and
        DATA_FIRE_2             = 2,    // the S0 rev's condition lets each fire's SmartAI run only while its value
        DATA_FIRE_3             = 3,    // is not DONE: a fire lights once)
        DATA_FIRE_4             = 4,
        DATA_AKUMAI_EVENT       = 5,    // TYPE_AKU_MAI_EVENT: the portal is open (all four fires lit, every wave dead)
        DATA_AKUMAI_DEAD        = 6,    // TYPE_AKU_MAI: Aku'mai is dead (the altar usable); the stock never wrote it

        // The hard mode The Void (section 3.7). Get: the armed flag (saved; holds through wipes and reloads until
        // Aku'mai is DONE). Set(1): arm, Set(0): disarm (the Reliquary's second use), each only while VoidArmAllowed
        // (refused and logged otherwise). Bots never send it (the Reliquary refuses a bot, D8H).
        DATA_VOID_ARMED         = 100,
        DATA_RELIQUARY_USED     = 101,  // Get: 1 once the Reliquary armed the flag this lockout (saved; GM clears it)
        DATA_REQUIRED_DEATHS    = 102,  // Get: the waves' units still alive (read only; the stock _requiredDeaths)
        // Get: 1 while Aku'mai's current (or last) pull is the hard mode: decided by the instance at her pull (slot 7
        // IN_PROGRESS with the flag on heroic); the loot bit follows it. Not saved (a pull never survives a reload).
        DATA_VOID_PULL          = 103,
        DATA_RELIQUARY_OPEN     = 104,  // Get: 1 while the Reliquary may be used now (ReliquaryOpen)

        // GM test commands (.dbtest bfd; never sent by a boss)
        DATA_GM_SLOT            = 190,  // Set((slot << 8) | state): past the DONE-stays-DONE rule
        DATA_GM_VOID            = 191,  // Set(0 | 1): the armed flag (heroic only to arm; never while Aku'mai fights)
        DATA_GM_FIRES           = 192,  // Set(0): every fire unlit, the event and the portal closed; Set(1): all lit
        DATA_GM_RESET           = 193,  // Set(1): every slot NOT_STARTED, the fires, shrine, event and flag cleared
        DATA_GM_SPAWN_BARON     = 194,  // Set(1): Baron's spawn respawned (slot 4 NOT_STARTED first)
    };

    // InstanceScript::GetGuidData ids. The spawned bosses come from LoadObjectData (kGuidBossBase + slot).
    std::uint32_t constexpr kGuidBossBase = 200;        // + slot: 200 to 207
    std::uint32_t constexpr kGuidPortal = 220;          // GO 21117, the Portal of Aku'Mai
    std::uint32_t constexpr kGuidShrine = 221;          // GO 103015
    std::uint32_t constexpr kGuidAltar = 222;           // GO 103016
    std::uint32_t constexpr kGuidReliquary = 223;       // GO 301580 (D8H's script)
    std::uint32_t constexpr kGuidFireBase = 230;        // + 0..3: GO 21118 to 21121

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures and objects
    // ----------------------------------------------------------------------------------------------------------------
    enum BlackfathomDeepsCreatures : std::uint32_t
    {
        // Stock bosses (each bound by the S0 rev's DT stub to its rework script)
        NPC_GHAMOORA                = 4887,     // boss_ghamoora_rework (D2)
        NPC_SAREVESS                = 4831,     // boss_lady_sarevess_rework (D3)
        NPC_GELIHAST                = 6243,     // boss_gelihast_rework (D4)
        NPC_LORGUS                  = 12902,    // boss_lorgus_jett_rework (D5)
        NPC_BARON                   = 12876,    // boss_baron_aquanis_rework (D1; spawned by the S0 rev)
        NPC_SERRAKIS                = 4830,     // boss_old_serrakis_rework (D7)
        NPC_KELRIS                  = 4832,     // boss_kelris_rework (D6)
        NPC_AKUMAI                  = 4829,     // boss_akumai_rework (D8, D8H)
        NPC_MORRIDUNE               = 6729,     // the altar's summon (stock SmartAI, kept)

        // The Fires of Aku'mai waves (creature_summon_groups summonerType 1, group 1; summoned, never DB spawns)
        NPC_AKUMAI_SNAPJAW          = 4825,     // stock; the fire 21118 wave now summons the copy 301920
        NPC_BARBED_CRUSTACEAN       = 4823,     // stock; the fire 21120 wave now summons the copy 301921
        NPC_MURKSHALLOW_SOFTSHELL   = 4977,     // fire 21119's wave (stock, kept)
        NPC_AKUMAI_SERVANT          = 4978,     // fire 21121's wave (stock, kept)

        // New (section 3.3: 301920 to 301969)
        NPC_WAVE_SNAPJAW            = 301920,   // S0: the Snapjaw wave copy (section 7 #17 A)
        NPC_WAVE_CRUSTACEAN         = 301921,   // S0: the Barbed Crustacean wave copy
        NPC_ENTRANCE_SHAMAN         = 301957,   // Q: Tarug Deepcaller, the entrance quest shaman
    };

    // A unit the portal waits for (the stock four less the two repointed entries; summons only, IsSummon kept).
    constexpr bool IsWaveEntry(std::uint32_t entry)
    {
        return entry == NPC_WAVE_SNAPJAW || entry == NPC_WAVE_CRUSTACEAN || entry == NPC_MURKSHALLOW_SOFTSHELL
            || entry == NPC_AKUMAI_SERVANT;
    }

    enum BlackfathomDeepsObjects : std::uint32_t
    {
        GO_SHRINE_OF_GELIHAST       = 103015,
        GO_FIRE_OF_AKUMAI_1         = 21118,
        GO_FIRE_OF_AKUMAI_2         = 21119,
        GO_FIRE_OF_AKUMAI_3         = 21120,
        GO_FIRE_OF_AKUMAI_4         = 21121,
        GO_PORTAL_OF_AKUMAI         = 21117,
        GO_ALTAR_OF_THE_DEEPS       = 103016,
        GO_FATHOM_STONE             = 177964,   // its stock SmartAI (Baron's summon) is dropped by the S0 rev
        GO_TWILIGHT_RELIQUARY       = 301580,   // go_twilight_reliquary (D8H); S0's spawn and template rows
    };

    // The fire GO of data id 1..4 (0 for any other id), and the data id of a fire GO (0 for any other entry).
    constexpr std::uint32_t FireEntryOf(std::uint32_t dataId)
    {
        return dataId >= DATA_FIRE_1 && dataId <= DATA_FIRE_4 ? GO_FIRE_OF_AKUMAI_1 + (dataId - DATA_FIRE_1) : 0u;
    }

    constexpr std::uint32_t FireDataOf(std::uint32_t goEntry)
    {
        return goEntry >= GO_FIRE_OF_AKUMAI_1 && goEntry <= GO_FIRE_OF_AKUMAI_4
            ? DATA_FIRE_1 + (goEntry - GO_FIRE_OF_AKUMAI_1) : 0u;
    }

    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    // Spells (section 3.3; ids.yaml `blackfathom_deeps`). 60 a slice; a WP mints only inside its own.
    IdSlice constexpr kSpellsReservation{ 221000, 221599 };
    IdSlice constexpr kSpellsBaron{ 221000, 221059 };           // D1
    IdSlice constexpr kSpellsGhamoora{ 221060, 221119 };        // D2
    IdSlice constexpr kSpellsSarevess{ 221120, 221179 };        // D3
    IdSlice constexpr kSpellsGelihast{ 221180, 221239 };        // D4
    IdSlice constexpr kSpellsLorgus{ 221240, 221299 };          // D5
    IdSlice constexpr kSpellsKelris{ 221300, 221359 };          // D6
    IdSlice constexpr kSpellsSerrakis{ 221360, 221419 };        // D7
    IdSlice constexpr kSpellsAkumai{ 221420, 221479 };          // D8
    IdSlice constexpr kSpellsVoid{ 221480, 221539 };            // D8H
    IdSlice constexpr kSpellsShared{ 221540, 221599 };          // S0, the instance, Q (through the orchestrator)

    inline std::array<IdSlice, 10> constexpr kSpellSlices{ {
        kSpellsBaron, kSpellsGhamoora, kSpellsSarevess, kSpellsGelihast, kSpellsLorgus, kSpellsKelris,
        kSpellsSerrakis, kSpellsAkumai, kSpellsVoid, kSpellsShared,
    } };

    // Creatures (section 3.3) by owner.
    IdSlice constexpr kCreaturesReservation{ 301920, 301969 };
    IdSlice constexpr kCreaturesWaves{ 301920, 301921 };        // S0
    IdSlice constexpr kCreaturesBaron{ 301922, 301925 };        // D1: the rock stalkers
    IdSlice constexpr kCreaturesGhamoora{ 301926, 301929 };     // D2: jet stalker, orb, geyser
    IdSlice constexpr kCreaturesSarevess{ 301930, 301933 };     // D3: rod, tornado
    IdSlice constexpr kCreaturesGelihast{ 301934, 301939 };     // D4: Oracle, Muckdweller, net, Puffer Carrier, marcher
    IdSlice constexpr kCreaturesLorgus{ 301940, 301942 };       // D5: Stormcall and Grounding totems
    IdSlice constexpr kCreaturesKelris{ 301943, 301946 };       // D6: light, nightmare, Waking Nightmare, twin
    IdSlice constexpr kCreaturesSerrakis{ 301947, 301949 };     // D7: Frenzied Threshfin
    IdSlice constexpr kCreaturesAkumai{ 301950, 301956 };       // D8, D8H: pool stalker, globules, Voidspawn
    IdSlice constexpr kCreaturesQuests{ 301957, 301957 };       // Q: the entrance shaman
    IdSlice constexpr kCreaturesSpare{ 301958, 301969 };        // ask the orchestrator

    IdSlice constexpr kGameObjectsReservation{ 301580, 301589 };
    IdSlice constexpr kSpellVisualsReservation{ 94110, 94139 };     // WP V
    IdSlice constexpr kDisplaysReservation{ 90730, 90739 };         // WP V (CDI / CMD)

    // Drill tags (section 3.9; 900-1049): each boss header owns its block.
    IdSlice constexpr kDrillTagBlock{ 900, 1049 };
    IdSlice constexpr kDrillTagsBaron{ 900, 919 };
    IdSlice constexpr kDrillTagsGhamoora{ 920, 939 };
    IdSlice constexpr kDrillTagsSarevess{ 940, 959 };
    IdSlice constexpr kDrillTagsGelihast{ 960, 979 };
    IdSlice constexpr kDrillTagsLorgus{ 980, 999 };
    IdSlice constexpr kDrillTagsKelris{ 1000, 1009 };
    IdSlice constexpr kDrillTagsSerrakis{ 1010, 1029 };
    IdSlice constexpr kDrillTagsAkumai{ 1030, 1049 };               // Aku'mai and the hard mode

    // The boss immunity set (STAGE-WP0 Q1 default, pending the user): every reworked boss uses Wailing Caverns' 1977
    // (-229 + STUN + HORROR); 1979 (free) only if Baron keeps his stock Frost immunity.
    std::uint32_t constexpr kImmunityBoss = 1977;
    std::uint32_t constexpr kImmunityBossMask = 1234599078u;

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

    // The bosses' spots (where each stands at the pull).
    Point3 constexpr kGhamooraSpot{ -442.424f, 211.822f, -52.6367f, 2.23402f };    // guid 25732
    // Moved by the S0 rev (ruling 2; z from the floor there [navmesh estimate]); her stock DB spot follows.
    Point3 constexpr kSarevessSpot{ -294.27f, 345.15f, -52.75f, 3.858f };
    Point3 constexpr kSarevessStockSpot{ -299.917f, 413.755f, -57.1229f, 3.60618f };
    Point3 constexpr kGelihastSpot{ -412.653f, 40.919f, -48.1363f, 4.31096f };     // guid 18743
    Point3 constexpr kLorgusSpot{ -622.355f, -10.3501f, -22.777f, 4.90438f };      // guid 26173
    // Baron's new spawn (ruling 3; the S0 rev): hovering over the first pool (rule 95's hover exception).
    Point3 constexpr kBaronSpot{ -328.73f, 43.61f, -56.11f, 3.152f };
    // Old Serra'kis patrols (path 274020, MovementType 2): his DB spawn, then the patrol's centroid [navmesh estimate].
    Point3 constexpr kSerrakisSpawn{ -746.744f, -169.427f, -50.6239f, 5.49537f };  // guid 27402
    Point3 constexpr kSerrakisCentroid{ -768.9f, -171.3f, -47.0f, 0.f };
    Point3 constexpr kKelrisSpot{ -818.832f, -155.576f, -25.7923f, 4.74729f };     // guid 27424
    Point3 constexpr kAkumaiSpawn{ -848.446f, -453.865f, -33.8922f, 1.5708f };     // guid 27433 (patrol 274330)
    Point3 constexpr kAkumaiTankSpot{ -835.9f, -419.5f, -33.6f, 3.14f };           // the neck (ticked by the user)

    inline std::array<Point3, kBossCount> constexpr kBossSpots{ {
        kGhamooraSpot, kSarevessSpot, kGelihastSpot, kLorgusSpot, kBaronSpot, kSerrakisSpawn, kKelrisSpot,
        kAkumaiSpawn,
    } };

    // Places
    Point3 constexpr kZoneIn{ -151.89f, 106.96f, -39.87f, 4.53f };                 // areatrigger 257, Finder start
    Point3 constexpr kEntranceShamanSpot{ -161.936f, 94.394f, -43.664f, 0.678f };  // Q's spawn (ruling 62)
    Point3 constexpr kGhamooraSpoutCenter{ -443.0f, 207.0f, -52.6f, 0.f };         // NAVMESH 5.2
    Point3 constexpr kShrineOfGelihast{ -413.324f, 43.651f, -47.968f, 0.f };       // guid 32610
    Point3 constexpr kPortalOfAkumai{ -818.361f, -200.647f, -25.791f, 0.f };       // guid 32682
    Point3 constexpr kFathomStone{ -782.021f, -63.588f, -45.094f, 0.f };           // guid 32686 (the pool floor)
    Point3 constexpr kFathomWalkway{ -782.0f, -63.6f, -29.6f, 0.f };               // the dive take-off [navmesh]
    Point3 constexpr kAltarOfTheDeeps{ -839.619f, -477.904f, -33.734f, 0.f };      // guid 32935
    // [GPS] (user, ORCH-NOTES GPS (d)): replaces section 7 #19 B's (-823.5, -164.5).
    Point3 constexpr kTwilightReliquary{ -801.834f, -198.102f, -25.873f, 2.559f };
    float constexpr kForgottenPoolSurfaceZ = -31.77f;                              // [GPS] the depth probe
    float constexpr kFirstPoolSurfaceZ = -58.1f;                                    // NAVMESH 5.1
    float constexpr kFirstPoolFloorZ = -67.f;
    float constexpr kBaronRockTopZ = -53.13f;                                       // [GPS] every rock top

    // The four fires (21118 to 21121, in data order) and their wave spots (creature_summon_groups) [DB].
    inline std::array<Point3, 4> constexpr kFires{ {
        { -813.47f, -158.54f, -25.79f, 0.f }, { -823.88f, -158.54f, -25.79f, 0.f },
        { -813.58f, -170.46f, -25.79f, 0.f }, { -823.96f, -170.41f, -25.79f, 0.f },
    } };
    inline std::array<Point3, 4> constexpr kWaveSpots{ {
        { -862.193f, -174.251f, -25.871f, 6.182f }, { -862.43f, -154.937f, -25.871f, 0.06f },
        { -775.404f, -174.132f, -25.871f, 3.185f }, { -775.431f, -153.853f, -25.871f, 3.207f },
    } };

    // Aku'mai's four pools [GPS] (ORCH-NOTES GPS (d): ankle-deep, wade not swim; the user's "south" pair is the
    // northern one with +x north: D8 uses the coordinates, not the labels).
    inline std::array<Point3, 4> constexpr kAkumaiPools{ {
        { -857.574f, -464.319f, -33.903f, 0.f },    // "north 1"
        { -861.627f, -469.432f, -33.892f, 0.f },    // "north 2"
        { -829.946f, -471.043f, -33.431f, 0.f },    // "south 1" (at the liquid's edge)
        { -825.877f, -459.379f, -33.890f, 0.f },    // "south 2"
    } };

    // The spawns that stay down while their slot is DONE (RB-63; InstanceScript::RegisterBossSpawn).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };
    // Baron's spawn guid (the S0 rev): the spare creature id 301958 x 10 (128760, entry x 10, is taken; checked free
    // on 2026-12-11 with 3019200-3019699).
    std::uint32_t constexpr kBaronSpawnGuid = 3019580;
    std::uint32_t constexpr kSarevessSpawnGuid = 26129;
    std::uint32_t constexpr kSerrakisSpawnGuid = 27402;
    std::uint32_t constexpr kAkumaiSpawnGuid = 27433;
    inline std::array<BossSpawn, kBossCount> constexpr kBossSpawns{ {
        { 25732, SLOT_GHAMOORA }, { kSarevessSpawnGuid, SLOT_SAREVESS }, { 18743, SLOT_GELIHAST },
        { 26173, SLOT_LORGUS }, { kBaronSpawnGuid, SLOT_BARON }, { kSerrakisSpawnGuid, SLOT_SERRAKIS },
        { 27424, SLOT_KELRIS }, { kAkumaiSpawnGuid, SLOT_AKUMAI },
    } };
    std::uint32_t constexpr kReliquarySpawnGuid = 3015800;      // GO 301580 x 10 (free on 2026-12-11)

    // ----------------------------------------------------------------------------------------------------------------
    // The Fires of Aku'mai and the portal (section 3.2, section 7 #17 A; stock behavior carried, see the header)
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kFireCount = 4;

    // A stock data value as stored: DONE or nothing.
    constexpr std::uint32_t StockDataValue(std::uint32_t v)
    {
        return v == DungeonKit::State::Done ? DungeonKit::State::Done : DungeonKit::State::NotStarted;
    }

    // A SetData(0..6) the instance takes: DONE once (a repeat or any other value is ignored).
    constexpr bool StockDataWrite(std::uint32_t current, std::uint32_t wanted)
    {
        return wanted == DungeonKit::State::Done && current != DungeonKit::State::Done;
    }

    constexpr bool AllFiresLit(std::array<std::uint32_t, kFireCount> const& fires)
    {
        return fires[0] == DungeonKit::State::Done && fires[1] == DungeonKit::State::Done
            && fires[2] == DungeonKit::State::Done && fires[3] == DungeonKit::State::Done;
    }

    // The portal opens (slot data 5 DONE): every fire lit and no wave unit left alive. A lit fire whose wave is gone
    // (a reload, a despawn) counts as cleared: the count is rebuilt from the live summons, never saved, so a restart
    // never leaves the portal shut (FS flag 12, Noxies d6e8697efe).
    constexpr bool PortalOpenDue(std::array<std::uint32_t, kFireCount> const& fires, std::size_t waveUnitsAlive,
        std::uint32_t event)
    {
        return event != DungeonKit::State::Done && AllFiresLit(fires) && waveUnitsAlive == 0;
    }

    // The portal GO is open: the event DONE (the stock also asked for the four fires; the event implies them).
    constexpr bool PortalOpen(std::uint32_t event)
    {
        return event == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The shrine and the altar (stock flags on create; section 3.2)
    // ----------------------------------------------------------------------------------------------------------------
    // The Shrine of Gelihast is selectable once Gelihast is DONE (data 0 DONE, written by the instance at his DONE).
    constexpr bool ShrineUsable(std::uint32_t shrine, std::uint32_t gelihastSlot)
    {
        return shrine == DungeonKit::State::Done || gelihastSlot == DungeonKit::State::Done;
    }

    // The Altar of the Deeps is selectable once Aku'mai is dead (data 6 or slot 7 DONE).
    constexpr bool AltarUsable(std::uint32_t akumaiDead, std::uint32_t akumaiSlot)
    {
        return akumaiDead == DungeonKit::State::Done || akumaiSlot == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode: The Void (section 3.7, rulings 50-57). The Twilight Reliquary (D8H's GO script, human users only)
    // arms the flag after Kelris dies and disarms it on a second use before Aku'mai's pull; the instance decides at her
    // pull whether it is the hard mode (heroic with the flag), lights the loot bit then (never in JustDied) and spends
    // the flag at her DONE.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool ReliquaryOpen(bool heroic, std::uint32_t kelrisSlot, std::uint32_t akumaiSlot)
    {
        return heroic && kelrisSlot == DungeonKit::State::Done && akumaiSlot != DungeonKit::State::InProgress
            && akumaiSlot != DungeonKit::State::Done;
    }

    // A Set of DATA_VOID_ARMED: the Reliquary open and a real change.
    constexpr bool VoidArmAllowed(bool heroic, std::uint32_t kelrisSlot, std::uint32_t akumaiSlot,
        std::uint32_t flag, std::uint32_t wanted)
    {
        return ReliquaryOpen(heroic, kelrisSlot, akumaiSlot) && (wanted ? 1u : 0u) != (flag ? 1u : 0u);
    }

    // Aku'mai's pull is the hard mode (the instance decides at slot 7 IN_PROGRESS).
    constexpr bool VoidPull(bool heroic, std::uint32_t flag)
    {
        return heroic && flag != 0;
    }

    // The loot bit on her body: the hard mode pull, while she fights (a wipe's reset body starts unlit again).
    constexpr bool VoidLootLit(bool armedPull, std::uint32_t akumaiSlot)
    {
        return armedPull && akumaiSlot == DungeonKit::State::InProgress;
    }

    // `.dbtest bfd void arm|clear`: heroic only to arm; never while she fights or once she is DONE (Kelris need not
    // be dead: the GM skips the walk).
    constexpr bool GmVoidAllowed(bool heroic, std::uint32_t akumaiSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && akumaiSlot != DungeonKit::State::InProgress
            && akumaiSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DONE stays DONE (RB-63): BossAI::_Reset writes NOT_STARTED on every reset; only the GM reopens a slot.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BossStateChangeAllowed(std::uint32_t current, std::uint32_t wanted, bool gm)
    {
        return gm || current != DungeonKit::State::Done || wanted == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (section 3.8; NAVMESH sections 2, 4, 5). Boxes with about 1 yd of margin. A boss WP that needs a tighter
    // area cuts its own.
    // ----------------------------------------------------------------------------------------------------------------
    inline ArenaRegion Box(float x0, float x1, float y0, float y1, float zMin, float zMax)
    {
        return ArenaRegion::Polygon({ { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } }, zMin, zMax);
    }

    // The first pool: its floor (comp 43, x -363..-271 by y -39..76, z -72.5..-61.8), the three rocks (comps 44, 45,
    // 51, tops -53.13 [GPS]) and the water between; z up to 8 yd over the rock tops (Baron hovers at -56.1).
    // His fight's guard does not use this box: it runs on BaronAquanis::BaronFightArena() (the rock columns plus the
    // pool's water, no shore), so a group left only on the shore resets him after the leash's 10 s (R-1 ruling 2 A).
    // His own leash (bossLeashArena) and every other consumer keep this box.
    inline Arena BaronArena() { return Arena(Box(-364.f, -270.f, -40.f, 77.f, -74.5f, -45.f)); }
    // The island (comp 0 part): x -485.8..-399.8 by y 166.2..248.8, z -54.9..-51.8 (5,430 sq yd)
    inline Arena GhamooraArena() { return Arena(Box(-486.8f, -398.8f, 165.2f, 249.8f, -56.9f, -48.8f)); }
    // The island (comp 41): x -369.2..-288.2 by y 287.2..422.2, z -57.0..-48.5 (5,088 sq yd with its pool)
    inline Arena SarevessArena() { return Arena(Box(-370.2f, -287.2f, 286.2f, 423.2f, -59.0f, -45.5f)); }
    // The flooded cavern at t=12: x -453.8..-393.8 by y -7.2..54.2, flood z -50.5..-44 (2,688 sq yd, wading)
    inline Arena GelihastArena() { return Arena(Box(-454.8f, -392.8f, -8.2f, 55.2f, -52.5f, -41.f)); }
    // The hall at t=5 (the t=10 chamber x -636.8..-598.2 by y -46.8..-5.8 merges into it): x -667.8..-576.2 by
    // y -54.8..1.2, z -26.9..-18.5 (2,209 sq yd)
    inline Arena LorgusArena() { return Arena(Box(-668.8f, -575.2f, -55.8f, 2.2f, -28.9f, -15.5f)); }
    // The hall side of the portal door (y >= -198): x -871..-766 by y -198..-102, floor -25.8 (6,634 sq yd)
    inline Arena KelrisArena() { return Arena(Box(-872.f, -765.f, -199.f, -101.f, -28.f, -20.f)); }
    // The Forgotten Pool (comp 67 floor, z -58.6..-35.2, swim-only [GPS]): the water within 30 yd of the patrol's
    // centroid, up to the surface (-31.77 [GPS]) and not the hall above (-25.8).
    inline Arena SerrakisArena()
    {
        return Arena(ArenaRegion::Circle(kSerrakisCentroid.XY(), 30.f, -60.6f, -28.5f));
    }
    // The wading sheet at t=8: x -883.8..-808.8 by y -482.8..-298.8, z -33.6..-28.0 (6,100 sq yd)
    inline Arena AkumaiArena() { return Arena(Box(-884.8f, -807.8f, -483.8f, -297.8f, -35.6f, -25.f)); }

    // The floor bounds the bots' shapes take (rule 14, RB-80): the rooms whose rims drop or end in deep water. A WP
    // may widen the list.
    constexpr bool FloorBoundsStrict(std::uint32_t slot)
    {
        return slot == SLOT_BARON || slot == SLOT_GHAMOORA || slot == SLOT_SAREVESS || slot == SLOT_LORGUS;
    }

    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case SLOT_GHAMOORA:
                return GhamooraArena();
            case SLOT_SAREVESS:
                return SarevessArena();
            case SLOT_GELIHAST:
                return GelihastArena();
            case SLOT_LORGUS:
                return LorgusArena();
            case SLOT_BARON:
                return BaronArena();
            case SLOT_SERRAKIS:
                return SerrakisArena();
            case SLOT_KELRIS:
                return KelrisArena();
            case SLOT_AKUMAI:
                return AkumaiArena();
            default:
                return Arena();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (section 3.6): normal x2.0 of the spec's numbers (section 7 #5 A), heroic per section 7 #7 A. Built
    // health = ceil(basehp0 x HealthModifier) (expansion 0, rank ignored): the modifiers below, 2 decimals, land within
    // 5 of the target.
    // ----------------------------------------------------------------------------------------------------------------
    struct ReferenceRow
    {
        std::uint32_t nonTank;
        std::uint32_t tank;
    };
    // DungeonKit::RefFlat's reference rows: heroic 60 pinned (section 7 #4); normal unpinned, read for the record.
    ReferenceRow constexpr kReferenceNormal23{ 1448, 1446 };
    ReferenceRow constexpr kReferenceNormal24{ 1497, 1499 };
    ReferenceRow constexpr kReferenceHeroic{ 4120, 4110 };

    // creature_classlevelstats basehp0 (expansion 0; SELECT 2026-12-11): class 1 warrior, class 2 paladin.
    std::uint32_t constexpr kBaseHealthWarrior23 = 605;
    std::uint32_t constexpr kBaseHealthPaladin23 = 533;
    std::uint32_t constexpr kBaseHealthWarrior24 = 651;
    std::uint32_t constexpr kBaseHealthPaladin24 = 571;
    std::uint32_t constexpr kBaseHealthWarrior60 = 3052;
    std::uint32_t constexpr kBaseHealthPaladin60 = 2442;

    // The pinned heroic bot-DPS basis (section 7 #6, LS N8): 600 per DPS bot, 3 x 600 + 0.7 x 600 = 2,220 a group.
    std::uint32_t constexpr kBotDpsBasis = 600;

    namespace Health
    {
        NH<std::uint32_t> constexpr kBaron{ 36000, 205000 };        // 67.55 on paladin 23 (Baron is set to 23)
        NH<std::uint32_t> constexpr kGhamoora{ 40000, 205000 };     // 66.12 on warrior 23
        NH<std::uint32_t> constexpr kSarevess{ 44000, 205000 };     // 82.56 on paladin 23
        NH<std::uint32_t> constexpr kGelihast{ 32000, 200000 };     // 49.16 on warrior 24
        NH<std::uint32_t> constexpr kLorgus{ 34400, 318000 };       // 60.25 on paladin 24
        NH<std::uint32_t> constexpr kKelris{ 40000, 200000 };       // 70.06 on paladin 24
        NH<std::uint32_t> constexpr kSerrakis{ 39000, 297000 };     // 59.91 on warrior 24
        NH<std::uint32_t> constexpr kAkumai{ 44000, 180000 };       // 67.59 on warrior 24
        std::uint32_t constexpr kTheVoid = 600000;                  // the hard mode pull (D8H sets it)
    }

    // The bosses' creature_template HealthModifier (the DT stubs; lib/test_blackfathom_deeps_npcs.py reads these
    // lines), by slot.
    namespace HealthModifier
    {
        float constexpr kGhamoora = 66.12f;
        float constexpr kSarevess = 82.56f;
        float constexpr kGelihast = 49.16f;
        float constexpr kLorgus = 60.25f;
        float constexpr kBaron = 67.55f;
        float constexpr kSerrakis = 59.91f;
        float constexpr kKelris = 70.06f;
        float constexpr kAkumai = 67.59f;
    }

    // The bosses' normal level (section 3.6: 23 for Baron, Ghamoo-ra and Sarevess, 24 for the rest) by slot; Baron's
    // stock 24 rank 2 template is set to 23 rank 1 by his DT stub (the spec).
    inline std::array<std::uint32_t, kBossCount> constexpr kBossLevels{ { 23, 23, 24, 24, 23, 24, 24, 24 } };

    // The shortest warning a telegraph gets (rule 7).
    std::uint32_t constexpr kWarnFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The save string (section 3.2): "B F D R <8 states> <9 extras>". The stock script wrote "BFD" and its six data
    // values (seven on older builds): ParseBfdSave reads that too, keeping the fires, shrine, event (and Aku'mai)
    // values and starting every boss slot fresh (the instance then seeds DONE slots from the completed-encounter mask).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "BFDR";
    char constexpr kStockSaveHeader[] = "BFD";
    std::size_t constexpr kStockSaveMinFields = 6;
    std::size_t constexpr kStockSaveMaxFields = 7;

    enum SaveExtra : std::size_t
    {
        EXTRA_SHRINE            = 0,    // data 0
        EXTRA_FIRE_1            = 1,    // data 1 .. 4
        EXTRA_FIRE_2            = 2,
        EXTRA_FIRE_3            = 3,
        EXTRA_FIRE_4            = 4,
        EXTRA_AKUMAI_EVENT      = 5,    // data 5
        EXTRA_AKUMAI_DEAD       = 6,    // data 6
        EXTRA_VOID_ARMED        = 7,    // the hard mode flag
        EXTRA_RELIQUARY_USED    = 8,    // the Reliquary armed it this lockout
    };
    std::size_t constexpr kSaveExtraCount = 9;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct BfdSave
    {
        BossStates states{};
        std::uint32_t shrine = 0;
        std::array<std::uint32_t, kFireCount> fires{};
        std::uint32_t akumaiEvent = 0;
        std::uint32_t akumaiDead = 0;
        std::uint32_t voidArmed = 0;
        std::uint32_t reliquaryUsed = 0;
        bool legacy = false;        // read from a stock "BFD" string (not written back)
    };

    inline std::string FormatBfdSave(BfdSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_SHRINE] = s.shrine;
        for (std::size_t i = 0; i < kFireCount; ++i)
            extras[EXTRA_FIRE_1 + i] = s.fires[i];
        extras[EXTRA_AKUMAI_EVENT] = s.akumaiEvent;
        extras[EXTRA_AKUMAI_DEAD] = s.akumaiDead;
        extras[EXTRA_VOID_ARMED] = s.voidArmed;
        extras[EXTRA_RELIQUARY_USED] = s.reliquaryUsed;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The loaded values the rules allow: stock data DONE or nothing; the event only with all four fires lit; the dead
    // marker with slot 7 DONE (and slot 7 DONE sets it); the flag 0 / 1 and off on normal or once Aku'mai is DONE.
    inline void SanitizeBfdSave(BfdSave& s, bool heroic)
    {
        s.shrine = StockDataValue(s.shrine);
        for (std::uint32_t& fire : s.fires)
            fire = StockDataValue(fire);
        s.akumaiEvent = AllFiresLit(s.fires) ? StockDataValue(s.akumaiEvent) : DungeonKit::State::NotStarted;
        s.akumaiDead = StockDataValue(s.akumaiDead);
        if (s.states[SLOT_AKUMAI] == DungeonKit::State::Done)
            s.akumaiDead = DungeonKit::State::Done;
        if (s.states[SLOT_GELIHAST] == DungeonKit::State::Done)
            s.shrine = DungeonKit::State::Done;
        s.voidArmed = (s.voidArmed && heroic && s.states[SLOT_AKUMAI] != DungeonKit::State::Done) ? 1 : 0;
        s.reliquaryUsed = s.reliquaryUsed ? 1 : 0;
    }

    // The stock script's "BFD <data 0> .. <data 5> [<data 6>]" (WriteSaveDataMore after the header; no boss states:
    // the stock set no boss number). Every boss slot starts fresh.
    inline bool ReadStockBfdSave(std::string const& in, DungeonKit::StateSave& out)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, kStockSaveHeader, kStockSaveMinFields, kStockSaveMaxFields, fields))
            return false;
        out.extras.assign(kSaveExtraCount, 0);
        out.extras[EXTRA_SHRINE] = fields[0];
        for (std::size_t i = 0; i < kFireCount; ++i)
            out.extras[EXTRA_FIRE_1 + i] = fields[1 + i];
        out.extras[EXTRA_AKUMAI_EVENT] = fields[5];
        out.extras[EXTRA_AKUMAI_DEAD] = fields.size() > 6 ? fields[6] : 0;
        return true;
    }

    // Reads FormatBfdSave's string, or the stock one (states pass DungeonKit::SanitizeLoadedState). False (a fresh
    // instance): empty, an unknown header, or a stock string with fewer than six numbers.
    inline bool ParseBfdSave(std::string const& in, BfdSave& out, bool heroic)
    {
        out = BfdSave{};
        DungeonKit::StateSave raw;
        bool legacy = false;
        DungeonKit::LegacySaveReader const reader = [&legacy](std::string const& s, DungeonKit::StateSave& o)
        {
            legacy = ReadStockBfdSave(s, o);
            return legacy;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, reader))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = legacy ? DungeonKit::State::NotStarted : raw.states[i];
        out.shrine = raw.extras[EXTRA_SHRINE];
        for (std::size_t i = 0; i < kFireCount; ++i)
            out.fires[i] = raw.extras[EXTRA_FIRE_1 + i];
        out.akumaiEvent = raw.extras[EXTRA_AKUMAI_EVENT];
        out.akumaiDead = raw.extras[EXTRA_AKUMAI_DEAD];
        out.voidArmed = raw.extras[EXTRA_VOID_ARMED];
        out.reliquaryUsed = raw.extras[EXTRA_RELIQUARY_USED];
        out.legacy = legacy;
        SanitizeBfdSave(out, heroic);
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

    // The boss files whose `struct boss_` AIs call NoAssist first in UpdateAI (rule 29; tests/blackfathom_deeps_test).
    // The hard mode package (akumai_hard_mode.cpp) has no `struct boss_` (D8H runs inside Aku'mai's AI); its combat
    // adds call NoAssist first, pinned by D8H's own test.
    inline std::array<char const*, kBossCount> constexpr kBossFiles{ {
        "boss_ghamoora_rework.cpp", "boss_lady_sarevess_rework.cpp", "boss_gelihast_rework.cpp",
        "boss_lorgus_jett_rework.cpp", "boss_baron_aquanis_rework.cpp", "boss_old_serrakis_rework.cpp",
        "boss_kelris_rework.cpp", "boss_akumai_rework.cpp",
    } };

    // The ScriptNames the DT stubs bind, by slot (lib/test_blackfathom_deeps_npcs.py pins them against _common.py).
    inline std::array<char const*, kBossCount> constexpr kBossScriptNames{ {
        "boss_ghamoora_rework", "boss_lady_sarevess_rework", "boss_gelihast_rework", "boss_lorgus_jett_rework",
        "boss_baron_aquanis_rework", "boss_old_serrakis_rework", "boss_kelris_rework", "boss_akumai_rework",
    } };
    char constexpr kReliquaryScriptName[] = "go_twilight_reliquary";

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }
}

#endif

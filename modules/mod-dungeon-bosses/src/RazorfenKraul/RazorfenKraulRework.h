/*
 * mod-dungeon-bosses, Razorfen Kraul (map 47): the shared ids, boss slots, data ids, the instance's pure rules (the
 * rares' saved rolls, the hard mode's arming and loot bit, Agathelos's walk, Willix's defense, the end goblin), the
 * measured points, rooms, health and the save string of the Razorfen Kraul build
 * (.agents/plans/razorfen-kraul-build/razorfen-kraul-build.HANDOFF.md sections 1, 3.2, 3.3, 3.6 to 3.8 and the user's
 * rulings in section 10; build spec docs/dungeons/razorfen-kraul-rework.md, whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: RazorfenKraulKit.h (and its pure half RazorfenKraulKitLogic.h); Charlga's hard mode hooks
 * CharlgaFight.h; the shared kit (src/Kit/) under all of it.
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`) in its own <Boss>Logic.h, and
 * asks for a change here in its report ("Shared-file request"). The gear stage's files (razorfen_kraul_items.cpp,
 * razorfen_kraul_hard_mode_items.cpp, their Logic headers, namespaces RazorfenKraulItems and
 * RazorfenKraulHardModeItems) are not this build's.
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock instance
 * (src/server/scripts/Kalimdor/RazorfenKraul/instance_razorfen_kraul.cpp, untouched) is an empty InstanceScript: no
 * data ids, no save, no boss count. It is replaced at load, not copied.
 *
 * Frame: +x is north, +y is west (WoW's own). DB positions are exact ([DB]); every other point and room is
 * [navmesh estimate] (NAVMESH-REPORT section 4, navmesh/rooms.out) or [derived]. The rooms are the NAVMESH mesh areas'
 * bounding boxes with 1 yd of margin and a z band of [floor - 2, top + 3] (every room is a cut of a stacked cave: the
 * band keeps the layer); a boss WP that needs a tighter pick area cuts its own in its Logic header. The playtest checks
 * the edges with `.dbtest kraul where` and .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_REWORK_H
#define MOD_DUNGEON_BOSSES_RAZORFEN_KRAUL_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace RazorfenKraulRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapRazorfenKraul = 47;
    // The stock instance name (section 7 #3 A): modules load after the core scripts, and a database-bound script
    // registered later under the same name replaces the earlier one, so instance_template 47 is untouched.
    char constexpr kInstanceScriptName[] = "instance_razorfen_kraul";
    // `.dbtest kraul <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest kraul";
    // DungeonKit::LogMechanic(kLogDungeon, "<boss>", "<mechanic>", ...) = "razorfen-kraul-build <boss> <mechanic> ..."
    // (section 3.5).
    char constexpr kLogDungeon[] = "razorfen-kraul-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)). Slots 0 to 5 follow the DungeonEncounter bits (the
    // client's lockout list and DC's roster read them); 6 and 7 are the rares and 8 the mini boss (no DBC rows, s7 #6);
    // 9 is the hard mode kill. The order is fixed: the save string stores the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum RazorfenKraulBosses : std::uint32_t
    {
        BOSS_ROOGUG             = 0,    // D1, encounter 438
        BOSS_AGGEM              = 1,    // D3, encounter 439
        BOSS_JARGBA             = 2,    // D2, encounter 440
        BOSS_RAMTUSK            = 3,    // D4, encounter 441
        BOSS_CHARLGA            = 4,    // D8, encounter 443: the run's end (LFG 16, heroic LFG 335)
        BOSS_AGATHELOS          = 5,    // D6, encounter 883
        BOSS_HALMGAR            = 6,    // D5, the 30% rare: no encounter row
        BOSS_BLIND_HUNTER       = 7,    // D7, the 30% rare: no encounter row
        BOSS_TAINTED_BLOOD      = 8,    // D9, the mini boss in the lower caves: no encounter row
        BOSS_OUR_NEW_ALLIES     = 9,    // D8H: the hard mode kill (DONE inside slot 4's DONE with the pull armed)
    };
    std::uint32_t constexpr kBossCount = 10;
    std::uint32_t constexpr kEncounterBossCount = 6;    // slots 0 to 5 carry DungeonEncounter bits 0 to 5

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Roogug", "Aggem Thorncurse", "Death Speaker Jargba", "Overlord Ramtusk", "Charlga Razorflank",
        "Agathelos the Raging", "Earthcaller Halmgar", "Blind Hunter", "The Tainted Blood",
        "Our New Allies (hard mode)",
    } };

    // The log keys ("razorfen-kraul-build <key> ...") and `.dbtest kraul go <key>` names, by slot.
    inline std::array<char const*, kBossCount> constexpr kBossKeys{ {
        "roogug", "aggem", "jargba", "ramtusk", "charlga", "agathelos", "halmgar", "hunter", "tainted", "allies",
    } };

    // The DungeonEncounter rows by slot (FACTS-STOCK 4): normal stock; heroic WP-H's copies 1164 to 1169, paired with
    // the normal rows by (OrderIndex, Bit, ID), so by slot: Roogug 1165, Aggem 1166, Jargba 1164 (OrderIndex -1000),
    // Ramtusk 1167, Charlga 1169, Agathelos 1168 (DT test_razorfen_kraul_heroic pins the pairing).
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterNormal{ {
        438, 439, 440, 441, 443, 883 } };
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterHeroic{ {
        1165, 1166, 1164, 1167, 1169, 1168 } };
    std::uint32_t constexpr kLfgNormal = 16;    // its final encounter 443 (Charlga)
    std::uint32_t constexpr kLfgHeroic = 335;   // WP-H's copy
    std::uint32_t constexpr kMapDifficultyHeroic = 1015;
    std::uint32_t constexpr kAccessRequirementHeroic = 137;

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids (the stock script has none: nothing outside the build reads a Razorfen
    // Kraul data id). A Set the rules refuse is logged and ignored.
    // ----------------------------------------------------------------------------------------------------------------
    enum RazorfenKraulData : std::uint32_t
    {
        // The hard mode (section 3.7, s7 #13 A). Get: the armed flag (saved; holds through wipes and reloads until
        // Charlga is DONE). A Set is refused (log): the vial arms through DATA_HARD_MODE_ARM.
        DATA_HARD_MODE          = 100,
        // The vial's SpellScript (D8H): Get: 1 while arming is allowed now (heroic, the flag off, Charlga alive, out
        // of combat, slot 9 not DONE: its CheckCast). Set(1): arm (refused and logged when not allowed).
        DATA_HARD_MODE_ARM      = 101,
        DATA_VIAL_USED          = 102,  // Get: 1 once a vial armed the flag this lockout (saved; only the GM clears it)
        // Get: 1 while Charlga's current (or last) pull is the hard mode: decided by the instance at her pull (slot 4
        // IN_PROGRESS with the flag on heroic). D8 reads it in JustEngagedWith after BossAI's engage to build D8H's
        // package; the loot bit follows it. Not saved (a pull never survives a reload).
        DATA_HARD_MODE_PULL     = 103,
        DATA_HARD_MODE_KILLED   = 104,  // Get: 1 when slot 9 is DONE

        // The rares' saved 30% rolls (section 3.2 item 4, s7 #17 A): DungeonKit::Roll (0 unrolled, 1 present,
        // 2 absent). Get: the roll. Set(1 | 2): only from Unrolled (DungeonKit::RollOnce, the instance's Settle);
        // GM: DATA_GM_RARE.
        DATA_HALMGAR_ROLL       = 110,
        DATA_HUNTER_ROLL        = 111,

        // Agathelos's walk (section 3.2 item 2, s7 #14 A, #24 A): AgathelosWalk below. Get: the state. Set(state): D6
        // reports Walking when the door's SetData(1, 0) starts him and AtStop when he arrives; forward only
        // (AgathelosWalkAdvance). Saved: on a reload past Penned he is placed at his stop (PlaceAtStopDue).
        DATA_AGATHELOS_WALK     = 120,

        // Willix's defense (Q, ruling 40): WillixDefense below. Get: the state. Set(state): Q's AI reports
        // (WillixDefenseAdvance). Saved: Running and Failed load as Idle.
        DATA_WILLIX_DEFENSE     = 130,

        DATA_END_GOBLIN_PRESENT = 140,  // Get: 1 while the summoned end goblin is in the world and alive

        // GM test commands (.dbtest kraul; never sent by a boss)
        DATA_GM_SLOT            = 190,  // Set((slot << 8) | state): past the DONE-stays-DONE rule
        DATA_GM_HARD_MODE       = 191,  // Set(0 | 1): the armed flag (heroic only to arm; never while Charlga fights)
        DATA_GM_RARE            = 192,  // Set((slot << 8) | roll): slot 6 or 7, roll 1 present (respawned) | 2 absent
        DATA_GM_DOOR            = 193,  // Set(1): open the ward door and start Agathelos's walk (SetData(1, 0))
        DATA_GM_WILLIX          = 194,  // Set(state): Willix's defense state (Running also sends Willix kActionStart)
        DATA_GM_RESET           = 195,  // Set(1): every slot NOT_STARTED, the flag off, rolls kept, walk Penned
        DATA_GM_AGATHELOS_WALK  = 196,  // Set(state): the walk state, any direction (AtStop also places him)
    };

    // InstanceScript::GetGuidData ids. The spawned bosses come from LoadObjectData (kGuidBossBase + slot, slots 0 to
    // 8); the rest the instance tracks by hand.
    std::uint32_t constexpr kGuidBossBase = 200;        // + slot: 200 to 208 (209 unused: slot 9 is Charlga's)
    std::uint32_t constexpr kGuidEndGoblin = 220;       // Q's end goblin (summoned by the instance)
    std::uint32_t constexpr kGuidWillix = 221;          // Willix the Importer 4508 (DB spawn 87445, normal only)
    std::uint32_t constexpr kGuidHeralath = 222;        // Heralath Fallowbrook 4510 (DB spawn 87442, normal only)
    std::uint32_t constexpr kGuidWardDoor = 223;        // the ward door GO 21099 (spawn 35698)

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures and objects
    // ----------------------------------------------------------------------------------------------------------------
    enum RazorfenKraulCreatures : std::uint32_t
    {
        // Stock
        NPC_ROOGUG                  = 6168,     // boss_roogug_rework (D1)
        NPC_AGGEM                   = 4424,     // boss_aggem_thorncurse_rework (D3)
        NPC_BOAR_SPIRIT             = 6021,     // npc_rfk_boar_spirit_rework (D3; bound in place by the S0 rev)
        NPC_JARGBA                  = 4428,     // boss_death_speaker_jargba_rework (D2)
        NPC_RAMTUSK                 = 4420,     // boss_overlord_ramtusk_rework (D4)
        NPC_SPEARHIDE               = 4438,     // npc_rfk_spearhide_rework (D4; bound in place by the S0 rev)
        NPC_CHARLGA                 = 4421,     // boss_charlga_razorflank_rework (D8, D8H)
        NPC_AGATHELOS               = 4422,     // boss_agathelos_the_raging_rework (D6)
        NPC_HALMGAR                 = 4842,     // boss_earthcaller_halmgar_rework (D5)
        NPC_BLIND_HUNTER            = 4425,     // boss_blind_hunter_rework (D7)
        NPC_WILLIX                  = 4508,     // Q (npc_willix_defense_rework once Q binds it)
        NPC_HERALATH                = 4510,     // Q (stock)
        NPC_WARD_KEEPER             = 4625,     // the ward door's keepers (stock trash)

        // New (section 3.3: 301870 to 301919)
        NPC_PATCH_STALKER           = 301870,   // S0 / KT: a generic patch stalker (reserved; declared when used)
        NPC_ENTRANCE_GOBLIN         = 301875,   // Q
        NPC_END_GOBLIN              = 301876,   // Q (summoned by the instance at slot 4 DONE, normal only)
        NPC_SLICK_STALKER           = 301880,   // D1
        NPC_STOLEN_BODY             = 301882,   // D2
        NPC_WAR_BANNER              = 301885,   // D4
        NPC_TOTEMIC                 = 301886,   // D4 (heroic)
        NPC_BERSERKER               = 301887,   // D4 (heroic)
        NPC_STONE_RUMBLER           = 301889,   // D5 (Halmgar's own, s7 #12 A)
        NPC_EARTHBIND_TOTEM         = 301890,   // D5
        NPC_BLOOD_POOL              = 301891,   // D8
        NPC_STAIN_STALKER           = 301892,   // D8
        NPC_RISEN_DEATHS_HEAD       = 301894,   // D8H
        NPC_PLAGUED_ABOMINATION     = 301895,   // D8H
        NPC_RISEN_CRONE             = 301896,   // reserved: only under s7 #7 B (ruled A: unused)
        NPC_PLAGUE_PATCH_STALKER    = 301897,   // D8H
        NPC_TAINTED_BLOOD           = 301898,   // D9 (declared by the S0 stub; D9 owns its numbers and spawn)
        NPC_CLOT                    = 301899,   // D9
        NPC_TAINTED_PUDDLE_STALKER  = 301900,   // D9
    };

    std::uint32_t constexpr GO_WARD_DOOR = 21099;
    std::uint32_t constexpr kWardDoorSpawnGuid = 35698;
    // The stock door SmartAI (kept, s7 #14 A) sends Agathelos SetData(1, 0) when the Ward Keepers are dead.
    std::uint32_t constexpr kAgathelosWalkDataId = 1;
    // Actions the instance sends (CreatureAI::DoAction).
    std::int32_t constexpr kActionEndGoblinArrive = 1;  // the end goblin's quest ender sync (W32), after its summon
    std::int32_t constexpr kActionWillixStart = 1;      // Willix starts the defense (`.dbtest kraul willix start`)

    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    // Spells (section 3.3; ids.yaml `razorfen_kraul`). A WP mints only inside its slice.
    IdSlice constexpr kSpellsReservation{ 220400, 220999 };
    IdSlice constexpr kSpellsShared{ 220400, 220429 };          // S0
    IdSlice constexpr kSpellsKit{ 220430, 220439 };             // KT-RFK
    IdSlice constexpr kSpellsRoogug{ 220440, 220489 };          // D1
    IdSlice constexpr kSpellsJargba{ 220490, 220549 };          // D2
    IdSlice constexpr kSpellsAggem{ 220550, 220589 };           // D3
    IdSlice constexpr kSpellsRamtusk{ 220590, 220649 };         // D4
    IdSlice constexpr kSpellsHalmgar{ 220650, 220669 };         // D5
    IdSlice constexpr kSpellsAgathelos{ 220670, 220709 };       // D6
    IdSlice constexpr kSpellsBlindHunter{ 220710, 220729 };     // D7
    IdSlice constexpr kSpellsCharlga{ 220730, 220789 };         // D8
    IdSlice constexpr kSpellsOurNewAllies{ 220790, 220849 };    // D8H
    IdSlice constexpr kSpellsTaintedBlood{ 220850, 220879 };    // D9
    IdSlice constexpr kSpellsQuests{ 220880, 220899 };          // Q
    IdSlice constexpr kSpellsSpare{ 220900, 220999 };           // ask the orchestrator

    inline std::array<IdSlice, 14> constexpr kSpellSlices{ {
        kSpellsShared, kSpellsKit, kSpellsRoogug, kSpellsJargba, kSpellsAggem, kSpellsRamtusk, kSpellsHalmgar,
        kSpellsAgathelos, kSpellsBlindHunter, kSpellsCharlga, kSpellsOurNewAllies, kSpellsTaintedBlood, kSpellsQuests,
        kSpellsSpare,
    } };

    IdSlice constexpr kCreaturesReservation{ 301870, 301919 };
    IdSlice constexpr kGameObjectsReservation{ 301570, 301579 };
    IdSlice constexpr kSpellVisualsReservation{ 94080, 94109 };     // WP V
    IdSlice constexpr kDrillTagBlock{ 740, 899 };                   // the drill tag block (boss headers own kDrillTags)
    IdSlice constexpr kDrillTagBlockShared{ 740, 749 };             // S0 / KT

    // The S0 rev's immunity sets (s7 #8 A): every boss and the Tainted Blood 1977 (Wailing Caverns' boss set); Charlga
    // 1978 = 1977 without SNARE (mechanic 11): her Out-drink Her slow must land.
    std::uint32_t constexpr kImmunityBoss = 1977;
    std::uint32_t constexpr kImmunityCharlga = 1978;
    std::uint32_t constexpr kImmunityBossMask = 1234599078u;
    std::uint32_t constexpr kImmunityCharlgaMask = kImmunityBossMask & ~(1u << 11);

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

    // The bosses' spots (where each stands at the pull). Roogug and Aggem are moved onto the trunk by D1 and D3's own
    // SQL (rule 95; z from the floor there): these are the new spots [navmesh estimate]; their stock DB spots follow.
    Point3 constexpr kRoogugSpot{ 2018.5f, 1508.9f, 78.62f, 1.93f };
    Point3 constexpr kAggemSpot{ 2170.9f, 1543.5f, 71.3f, 4.69f };
    Point3 constexpr kJargbaSpot{ 2146.43f, 1411.24f, 73.9538f, 1.5708f };         // guid 87400
    Point3 constexpr kRamtuskSpot{ 2203.13f, 1640.05f, 85.9022f, 4.7822f };        // guid 87386
    Point3 constexpr kCharlgaSpot{ 2190.4f, 1864.29f, 79.1389f, 1.37881f };        // guid 87487 (the platform)
    Point3 constexpr kAgathelosPenSpawn{ 1994.4f, 1976.44f, 63.292f, 0.750492f };  // guid 87486 (behind the door)
    // His walk's end (s7 #24 A: the hall's center, not the stock 2070.26, 2003.44, 64.0); facing the door. z is the
    // stock walk end's; the instance reads the floor there.
    Point3 constexpr kAgathelosStop{ 2081.f, 1995.f, 64.0f, 2.36f };
    Point3 constexpr kHalmgarSpot{ 2118.58f, 1695.32f, 80.3316f, 1.46786f };       // guid 1975863
    Point3 constexpr kBlindHunterSpot{ 2200.76f, 1978.19f, 56.7228f, 3.735f };     // guid 87485
    Point3 constexpr kTaintedBloodSpot{ 2038.2f, 1740.6f, 60.4f, 4.97f };          // D9's spawn [navmesh estimate]

    Point3 constexpr kRoogugStockSpawn{ 2142.99f, 1581.57f, 80.3842f, 3.08923f };  // guid 87346 before D1's move
    Point3 constexpr kAggemStockSpawn{ 2082.31f, 1463.54f, 73.1789f, 5.46288f };   // guid 87357 before D3's move

    inline std::array<Point3, kBossCount> constexpr kBossSpots{ {
        kRoogugSpot, kAggemSpot, kJargbaSpot, kRamtuskSpot, kCharlgaSpot, kAgathelosStop, kHalmgarSpot,
        kBlindHunterSpot, kTaintedBloodSpot, kCharlgaSpot,
    } };

    Point3 constexpr kSpearhideSpawnA{ 2205.98f, 1644.75f, 85.927f, 4.76475f };   // guid 87387
    Point3 constexpr kSpearhideSpawnB{ 2198.4f, 1642.08f, 86.0778f, 4.93928f };   // guid 87388
    Point3 constexpr kWillixSpot{ 2194.38f, 1791.69f, 65.5727f, 2.11185f };       // guid 87445
    Point3 constexpr kHeralathSpot{ 2186.77f, 1789.49f, 65.149f, 0.890118f };     // guid 87442
    Point3 constexpr kWardDoor{ 2060.41f, 2015.70f, 62.38f, 0.f };                // GO 21099, guid 35698

    Point3 constexpr kZoneIn{ 1943.00f, 1544.63f, 82.00f, 1.38f };                // the Finder start (areatrigger 244)
    Point3 constexpr kEntranceGoblinSpot{ 1941.6351f, 1561.2949f, 82.0443f, 4.8986f };
    Point3 constexpr kEndGoblinSpot{ 2183.5999f, 1914.9012f, 70.2443f, 5.3188f };
    Point3 constexpr kCharlgaRampFoot{ 2188.5f, 1901.5f, 71.3f, 4.71f };          // [navmesh estimate]
    Point3 constexpr kTrunkJunction{ 2013.5f, 1555.5f, 81.3f, 0.f };              // the lower route leaves here

    // The spawns that stay down while their slot is DONE (RB-63; InstanceScript::RegisterBossSpawn): the bosses, the
    // Spearhides with Ramtusk and the Tainted Blood's spawn (D9 writes it under this guid: 301898 x 10 + 0).
    struct BossSpawn
    {
        std::uint32_t guid;
        std::uint32_t slot;
    };
    std::uint32_t constexpr kTaintedBloodSpawnGuid = 3018980;
    std::uint32_t constexpr kHalmgarSpawnGuid = 1975863;
    std::uint32_t constexpr kBlindHunterSpawnGuid = 87485;
    inline std::array<BossSpawn, 11> constexpr kBossSpawns{ {
        { 87346, BOSS_ROOGUG }, { 87357, BOSS_AGGEM }, { 87400, BOSS_JARGBA }, { 87386, BOSS_RAMTUSK },
        { 87387, BOSS_RAMTUSK }, { 87388, BOSS_RAMTUSK }, { 87487, BOSS_CHARLGA }, { 87486, BOSS_AGATHELOS },
        { kHalmgarSpawnGuid, BOSS_HALMGAR }, { kBlindHunterSpawnGuid, BOSS_BLIND_HUNTER },
        { kTaintedBloodSpawnGuid, BOSS_TAINTED_BLOOD },
    } };

    // ----------------------------------------------------------------------------------------------------------------
    // The rares (section 3.2 item 4, s7 #17 A): rolled once per instance at the first Update, saved, never rerolled.
    // An absent rare's slot counts as done for DC (it reads the roll); its slot stays NOT_STARTED.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kRarePresentPct = 30;
    std::uint32_t constexpr kRareDespawnDelayMs = 1000;
    // An absent Halmgar takes his own MANUAL_DESPAWN Rumbler and totem with him (R-1-B n3): searched this far.
    float constexpr kRareSummonSearchYd = 200.f;

    constexpr bool IsRareSlot(std::uint32_t slot)
    {
        return slot == BOSS_HALMGAR || slot == BOSS_BLIND_HUNTER;
    }

    constexpr std::uint32_t RollDataOf(std::uint32_t slot)
    {
        return slot == BOSS_HALMGAR ? DATA_HALMGAR_ROLL : slot == BOSS_BLIND_HUNTER ? DATA_HUNTER_ROLL : 0u;
    }

    constexpr bool RareHidden(std::uint32_t roll, std::uint32_t slotState)
    {
        return roll == DungeonKit::Roll::Absent && slotState != DungeonKit::State::Done;
    }

    // The despawn of an absent rare (his own Reset, the instance's create and watch): alive, out of combat, hidden.
    constexpr bool RareDespawnNow(std::uint32_t roll, std::uint32_t slotState, bool alive, bool inCombat)
    {
        return alive && !inCombat && RareHidden(roll, slotState);
    }

    // DC: the rare needs no kill (done, or rolled away).
    constexpr bool RareCountsDone(std::uint32_t roll, std::uint32_t slotState)
    {
        return slotState == DungeonKit::State::Done || roll == DungeonKit::Roll::Absent;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode: Our New Allies (section 3.7, s7 #13 A). The vial's SpellScript (D8H) arms the flag; the instance
    // decides at Charlga's pull whether it is the hard mode (heroic with the flag), lights the loot bit then
    // (DungeonKit::SetHardModeLoot, never in JustDied) and writes slot 9 DONE inside slot 4's DONE.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool HardModeArmAllowed(bool heroic, std::uint32_t flag, std::uint32_t charlgaSlot,
        std::uint32_t alliesSlot)
    {
        return heroic && !flag && charlgaSlot != DungeonKit::State::InProgress
            && charlgaSlot != DungeonKit::State::Done && alliesSlot != DungeonKit::State::Done;
    }

    // The vial's whole check (the instance's half plus Charlga's live state and a human user: bots never arm, PB5).
    constexpr bool VialArmAllowed(bool heroic, std::uint32_t flag, std::uint32_t charlgaSlot, std::uint32_t alliesSlot,
        bool charlgaAlive, bool charlgaInCombat, bool userIsBot, bool userInCombat)
    {
        return HardModeArmAllowed(heroic, flag, charlgaSlot, alliesSlot) && charlgaAlive && !charlgaInCombat
            && !userIsBot && !userInCombat;
    }

    // Charlga's pull is the hard mode (the instance decides at slot 4 IN_PROGRESS).
    constexpr bool HardModePull(bool heroic, std::uint32_t flag)
    {
        return heroic && flag != 0;
    }

    // The loot bit on her body: the hard mode pull, until she is DONE (a wipe's reset body starts unlit again and the
    // next pull relights it).
    constexpr bool HardModeLootLit(bool armedPull, std::uint32_t charlgaSlot)
    {
        return armedPull && charlgaSlot == DungeonKit::State::InProgress;
    }

    // Slot 9 at slot 4's DONE.
    constexpr bool AlliesDoneAtKill(bool armedPull)
    {
        return armedPull;
    }

    // `.dbtest kraul hardmode arm|clear`: heroic only to arm; never while she fights or once she is DONE.
    constexpr bool GmHardModeAllowed(bool heroic, std::uint32_t charlgaSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && charlgaSlot != DungeonKit::State::InProgress
            && charlgaSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Agathelos's walk (section 3.2 item 2, s7 #14 A, #24 A). The stock door SmartAI (kept) sends him SetData(1, 0)
    // once the Ward Keepers are dead; D6's C++ walks him to kAgathelosStop and reports the states. Saved: on a reload
    // with the walk past Penned and slot 5 not DONE he is placed at his stop (the respawn puts him in his pen).
    // ----------------------------------------------------------------------------------------------------------------
    enum AgathelosWalk : std::uint32_t
    {
        WALK_PENNED     = 0,
        WALK_WALKING    = 1,
        WALK_AT_STOP    = 2,
    };
    std::uint32_t constexpr kAgathelosWalkCount = 3;
    inline std::array<char const*, kAgathelosWalkCount> constexpr kAgathelosWalkNames{ {
        "penned", "walking", "at-stop" } };
    float constexpr kAgathelosStopReachYd = 3.f;

    // A report from D6: forward only (a wipe never puts him back in the pen).
    constexpr bool AgathelosWalkAdvance(std::uint32_t current, std::uint32_t wanted)
    {
        return wanted < kAgathelosWalkCount && wanted > current;
    }

    // A walk that never arrives (no path, shoved off it, an evade whose JustReachedHome never fires; R-1-FW m-2): the
    // walker re-aims forever and DC's wait for AtStop (150 s) would stall. Past this age the instance's watch treats
    // the walk as over: it places him at the stop (PlaceAtStopDue with walkingThisLoad false), or, when he already
    // stands within kAgathelosStopReachYd, only reports AtStop. The walker moves at his own run speed (WalkSpec.speed
    // 0), so the 94 yd walk takes about 15 s; the boss's stuck check fires at 20 s, this at 60 s, DC waits 150 s.
    std::uint32_t constexpr kAgathelosWalkTimeoutMs = 60000;

    constexpr bool AgathelosWalkOverdue(std::uint32_t walk, bool walkingThisLoad, std::uint32_t walkAgeMs)
    {
        return walk == WALK_WALKING && walkingThisLoad && walkAgeMs >= kAgathelosWalkTimeoutMs;
    }

    // The instance's watch (and the first one after a load): place him at the stop.
    constexpr bool PlaceAtStopDue(std::uint32_t walk, std::uint32_t agathelosSlot, bool alive, bool inCombat,
        float distToStop, bool walkingThisLoad)
    {
        return walk != WALK_PENNED && !walkingThisLoad && agathelosSlot != DungeonKit::State::Done && alive
            && !inCombat && distToStop > kAgathelosStopReachYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Willix's defense (Q, rulings 37 to 40). Q's AI reports the states; the instance saves them.
    // ----------------------------------------------------------------------------------------------------------------
    enum WillixDefense : std::uint32_t
    {
        WILLIX_IDLE     = 0,
        WILLIX_RUNNING  = 1,
        WILLIX_DONE     = 2,
        WILLIX_FAILED   = 3,
    };
    std::uint32_t constexpr kWillixStateCount = 4;
    inline std::array<char const*, kWillixStateCount> constexpr kWillixStateNames{ {
        "idle", "running", "done", "failed" } };

    // Idle -> Running -> Done | Failed; Failed -> Idle | Running (a retry); Done stays (the GM's `willix reset` only).
    constexpr bool WillixDefenseAdvance(std::uint32_t current, std::uint32_t wanted)
    {
        if (wanted >= kWillixStateCount || current == WILLIX_DONE || wanted == current)
            return false;
        switch (current)
        {
            case WILLIX_IDLE:
                return wanted == WILLIX_RUNNING;
            case WILLIX_RUNNING:
                return wanted == WILLIX_DONE || wanted == WILLIX_FAILED || wanted == WILLIX_IDLE;
            case WILLIX_FAILED:
                return wanted == WILLIX_IDLE || wanted == WILLIX_RUNNING;
            default:
                return false;
        }
    }

    // A loaded state: a defense never survives a reload (Running and Failed come back Idle).
    constexpr std::uint32_t WillixLoaded(std::uint32_t saved)
    {
        return saved == WILLIX_DONE ? WILLIX_DONE : WILLIX_IDLE;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The end goblin (Q; rule 96, W32): summoned by the instance at Charlga's true death (slot 4 DONE, after the risen
    // crone on a hard mode, s7 #7 A), restored on a reload while slot 4 is DONE; normal only.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool EndGoblinDue(bool heroic, std::uint32_t charlgaSlot, bool present, bool gridLoaded)
    {
        return !heroic && charlgaSlot == DungeonKit::State::Done && !present && gridLoaded;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // DONE stays DONE (RB-63): BossAI::_Reset writes NOT_STARTED on every reset; only the GM reopens a slot.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool BossStateChangeAllowed(std::uint32_t current, std::uint32_t wanted, bool gm)
    {
        return gm || current != DungeonKit::State::Done || wanted == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (section 3.8; NAVMESH section 4, navmesh/rooms.out). Boxes with 1 yd of margin, z bands [floor - 2,
    // top + 3]. A boss WP that needs a tighter area cuts its own.
    // ----------------------------------------------------------------------------------------------------------------
    inline ArenaRegion Box(float x0, float x1, float y0, float y1, float zMin, float zMax)
    {
        return ArenaRegion::Polygon({ { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } }, zMin, zMax);
    }

    // mesh 1998.8..2037.2 x 1483.2..1528.2, z 70.4..93.4 (Roogug's new spot; 1,131 sq yd)
    inline Arena RoogugArena() { return Arena(Box(1997.8f, 2038.2f, 1482.2f, 1529.2f, 68.4f, 96.4f)); }
    // mesh 2131.8..2185.8 x 1406.8..1479.2, z 72.8..79.4 (1,758 sq yd)
    inline Arena JargbaArena() { return Arena(Box(2130.8f, 2186.8f, 1405.8f, 1480.2f, 70.8f, 82.4f)); }
    // mesh 2135.8..2200.8 x 1507.8..1554.8, z 68.1..75.7 (Aggem's new spot; 1,843 sq yd)
    inline Arena AggemArena() { return Arena(Box(2134.8f, 2201.8f, 1506.8f, 1555.8f, 66.1f, 78.7f)); }
    // mesh 2174.8..2223.2 x 1580.8..1657.8, z 77.8..97.8 (2,418 sq yd; the west half has 4-12 yd drops)
    inline Arena RamtuskArena() { return Arena(Box(2173.8f, 2224.2f, 1579.8f, 1658.8f, 75.8f, 100.8f)); }
    // mesh 2109.8..2140.2 x 1682.8..1712.8, z 80.3..83.1 (647 sq yd; the rim drops 5-22 yd)
    inline Arena HalmgarArena() { return Arena(Box(2108.8f, 2141.2f, 1681.8f, 1713.8f, 78.3f, 86.1f)); }
    // The hall: mesh 2058.2..2107.2 x 1970.2..2019.8, z 62.5..67.0 (1,655 sq yd); his fight is here.
    inline ArenaRegion AgathelosHallRegion() { return Box(2057.2f, 2108.2f, 1969.2f, 2020.8f, 60.5f, 70.0f); }
    // The pen behind the ward door: mesh 1984.8..2007.8 x 1968.2..1988.8, z 63.8..67.6 (not in his arena: D6 decides
    // a pull in the pen).
    inline ArenaRegion AgathelosPenRegion() { return Box(1983.8f, 2008.8f, 1967.2f, 1989.8f, 61.8f, 70.6f); }
    inline Arena AgathelosArena() { return Arena(AgathelosHallRegion()); }
    // mesh 2157.8..2202.8 x 1944.8..1984.2, z 56.5..61.8 (he stands 0.7 yd from the east wall)
    inline Arena BlindHunterArena() { return Arena(Box(2156.8f, 2203.8f, 1943.8f, 1985.2f, 54.5f, 64.8f)); }
    // The hall below the platform: mesh 2171.2..2220.8 x 1870.2..1917.8, z 69.9..74.9 (the ramp runs z 73 to 78 inside
    // it); the platform: mesh cells z >= 78 at 2162.2..2193.2 x 1858.8..1878.2. The lower cave layer is 20 to 22 yd
    // below the platform, outside both bands.
    inline ArenaRegion CharlgaHallRegion() { return Box(2170.2f, 2221.8f, 1869.2f, 1918.8f, 67.9f, 78.5f); }
    inline ArenaRegion CharlgaPlatformRegion() { return Box(2161.2f, 2194.2f, 1857.8f, 1879.2f, 76.0f, 82.2f); }
    inline Arena CharlgaArena()
    {
        Arena arena(CharlgaHallRegion());
        arena.Add(CharlgaPlatformRegion());
        return arena;
    }
    // The lower caves (tb2): mesh 2023.8..2097.8 x 1696.8..1794.2, z 52.5..63.1
    inline Arena TaintedBloodArena() { return Arena(Box(2022.8f, 2098.8f, 1695.8f, 1795.2f, 50.5f, 66.1f)); }
    // Willix's cave: mesh 2181.8..2204.2 x 1775.8..1800.8, z 65.0..74.6 (Q's defense)
    inline Arena WillixArena() { return Arena(Box(2180.8f, 2205.2f, 1774.8f, 1801.8f, 63.0f, 77.6f)); }

    // The floor bounds the bots' shapes take (rule 14, RB-80): the rooms whose rims drop. A WP may widen the list.
    constexpr bool FloorBoundsStrict(std::uint32_t slot)
    {
        return slot == BOSS_JARGBA || slot == BOSS_RAMTUSK || slot == BOSS_HALMGAR || slot == BOSS_CHARLGA
            || slot == BOSS_OUR_NEW_ALLIES;
    }

    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case BOSS_ROOGUG:
                return RoogugArena();
            case BOSS_AGGEM:
                return AggemArena();
            case BOSS_JARGBA:
                return JargbaArena();
            case BOSS_RAMTUSK:
                return RamtuskArena();
            case BOSS_CHARLGA:
            case BOSS_OUR_NEW_ALLIES:
                return CharlgaArena();
            case BOSS_AGATHELOS:
                return AgathelosArena();
            case BOSS_HALMGAR:
                return HalmgarArena();
            case BOSS_BLIND_HUNTER:
                return BlindHunterArena();
            case BOSS_TAINTED_BLOOD:
                return TaintedBloodArena();
            default:
                return Arena();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Numbers (section 3.6): normal x2.0 of the spec's numbers, heroic the spec's. Built health = ceil(basehp0 x
    // HealthModifier) (expansion 0, rank ignored): the modifiers below, 2 decimals, land within 5 of the target.
    // ----------------------------------------------------------------------------------------------------------------
    struct ReferenceRow
    {
        std::uint32_t nonTank;
        std::uint32_t tank;
    };
    // DungeonKit::RefFlat's reference rows (percent x row): level 26 (Roogug), 27 (the rest), heroic 60.
    ReferenceRow constexpr kReferenceNormal26{ 1595, 1603 };
    ReferenceRow constexpr kReferenceNormal27{ 1644, 1655 };
    ReferenceRow constexpr kReferenceHeroic{ 4120, 4110 };

    // creature_classlevelstats basehp0 (expansion 0): class 1 warrior, class 2 paladin.
    std::uint32_t constexpr kBaseHealthWarrior26 = 750;
    std::uint32_t constexpr kBaseHealthPaladin26 = 651;
    std::uint32_t constexpr kBaseHealthWarrior27 = 800;
    std::uint32_t constexpr kBaseHealthPaladin27 = 690;
    std::uint32_t constexpr kBaseHealthWarrior60 = 3052;
    std::uint32_t constexpr kBaseHealthPaladin60 = 2442;

    namespace Health
    {
        NH<std::uint32_t> constexpr kRoogug{ 42003, 390000 };       // 64.52 on 651 (spec 21,000 x2.0)
        NH<std::uint32_t> constexpr kJargba{ 56001, 430000 };       // 81.16 on 690
        NH<std::uint32_t> constexpr kAggem{ 56001, 430000 };        // 81.16 on 690
        NH<std::uint32_t> constexpr kRamtusk{ 48000, 330000 };      // 60.00 on 800
        NH<std::uint32_t> constexpr kHalmgar{ 34004, 250000 };      // 49.28 on 690
        NH<std::uint32_t> constexpr kAgathelos{ 70000, 336000 };    // 87.50 on 800; heroic R3 (s10): 480,000 - 30%
        NH<std::uint32_t> constexpr kBlindHunter{ 34000, 250000 };  // 42.50 on 800
        NH<std::uint32_t> constexpr kCharlga{ 76004, 500000 };      // 110.15 on 690
        std::uint32_t constexpr kOurNewAllies = 520000;             // the hard mode pull (D8H sets it)
        NH<std::uint32_t> constexpr kTaintedBlood{ 40000, 250000 }; // 50.00 on 800 (301898: class 1, level 27)

        // Adds (their WPs set them)
        NH<std::uint32_t> constexpr kBoarSpirit{ 4000, 60000 };     // D3
        NH<std::uint32_t> constexpr kSpearhide{ 4000, 40000 };      // D4 (two on normal, one on heroic)
        std::uint32_t constexpr kTotemic = 40000;                   // D4 heroic
        std::uint32_t constexpr kBerserker = 40000;                 // D4 heroic
        NH<std::uint32_t> constexpr kStoneRumbler{ 12000, 150000 }; // D5
        NH<std::uint32_t> constexpr kEarthbindTotem{ 100, 4000 };   // D5
        std::uint32_t constexpr kRisenCrone = 230000;               // D8H: Charlga's rise (LethalGuard, s7 #7 A)
        std::uint32_t constexpr kRisenDeathsHead = 25000;           // D8H
        std::uint32_t constexpr kPlaguedAbomination = 150000;       // D8H
        NH<std::uint32_t> constexpr kClot{ 3000, 15000 };           // D9; heroic R2 (s10): 30,000 halved
    }

    // The bosses' creature_template HealthModifier (the S0 rev and the DT stubs; DT's test reads these lines).
    namespace HealthModifier
    {
        float constexpr kRoogug = 64.52f;
        float constexpr kJargba = 81.16f;
        float constexpr kAggem = 81.16f;
        float constexpr kRamtusk = 60.00f;
        float constexpr kHalmgar = 49.28f;
        float constexpr kAgathelos = 87.50f;
        float constexpr kBlindHunter = 42.50f;
        float constexpr kCharlga = 110.15f;
        float constexpr kTaintedBlood = 50.00f;
    }

    // The shortest warning a telegraph gets (rule 7).
    std::uint32_t constexpr kWarnFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The save string (section 3.2 item 1): "R F K R <10 states> <extras>". The stock script saved nothing, so an
    // empty or unknown save loads as a fresh instance (one log line at the first Update).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "RFKR";

    enum SaveExtra : std::size_t
    {
        EXTRA_HARD_MODE         = 0,    // the armed flag
        EXTRA_VIAL_USED         = 1,    // a vial armed it this lockout
        EXTRA_HALMGAR_ROLL      = 2,    // DungeonKit::Roll
        EXTRA_HUNTER_ROLL       = 3,    // DungeonKit::Roll
        EXTRA_AGATHELOS_WALK    = 4,    // AgathelosWalk
        EXTRA_WILLIX_DEFENSE    = 5,    // WillixDefense
    };
    std::size_t constexpr kSaveExtraCount = 6;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct RfkSave
    {
        BossStates states{};
        std::uint32_t hardMode = 0;
        std::uint32_t vialUsed = 0;
        std::uint32_t halmgarRoll = DungeonKit::Roll::Unrolled;
        std::uint32_t hunterRoll = DungeonKit::Roll::Unrolled;
        std::uint32_t agathelosWalk = WALK_PENNED;
        std::uint32_t willixDefense = WILLIX_IDLE;
    };

    inline std::string FormatRfkSave(RfkSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_HARD_MODE] = s.hardMode;
        extras[EXTRA_VIAL_USED] = s.vialUsed;
        extras[EXTRA_HALMGAR_ROLL] = s.halmgarRoll;
        extras[EXTRA_HUNTER_ROLL] = s.hunterRoll;
        extras[EXTRA_AGATHELOS_WALK] = s.agathelosWalk;
        extras[EXTRA_WILLIX_DEFENSE] = s.willixDefense;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The loaded values the rules allow: the flag 0 / 1 and off on normal or once Charlga is DONE; slot 9 DONE only
    // with slot 4 DONE; the rolls and states in range; a defense never survives a reload.
    inline void SanitizeRfkSave(RfkSave& s, bool heroic)
    {
        s.hardMode = (s.hardMode && heroic && s.states[BOSS_CHARLGA] != DungeonKit::State::Done) ? 1 : 0;
        s.vialUsed = s.vialUsed ? 1 : 0;
        if (s.states[BOSS_CHARLGA] != DungeonKit::State::Done)
            s.states[BOSS_OUR_NEW_ALLIES] = DungeonKit::State::NotStarted;
        s.halmgarRoll = DungeonKit::SanitizeLoadedRoll(s.halmgarRoll);
        s.hunterRoll = DungeonKit::SanitizeLoadedRoll(s.hunterRoll);
        if (s.agathelosWalk >= kAgathelosWalkCount)
            s.agathelosWalk = WALK_PENNED;
        s.willixDefense = WillixLoaded(s.willixDefense);
    }

    // Reads FormatRfkSave's string (states pass DungeonKit::SanitizeLoadedState). False (a fresh instance): empty, a
    // foreign header or no field.
    inline bool ParseRfkSave(std::string const& in, RfkSave& out, bool heroic)
    {
        out = RfkSave{};
        DungeonKit::StateSave raw;
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw))
            return false;
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        out.hardMode = raw.extras[EXTRA_HARD_MODE];
        out.vialUsed = raw.extras[EXTRA_VIAL_USED];
        out.halmgarRoll = raw.extras[EXTRA_HALMGAR_ROLL];
        out.hunterRoll = raw.extras[EXTRA_HUNTER_ROLL];
        out.agathelosWalk = raw.extras[EXTRA_AGATHELOS_WALK];
        out.willixDefense = raw.extras[EXTRA_WILLIX_DEFENSE];
        SanitizeRfkSave(out, heroic);
        return true;
    }

    // A fresh instance (no save) of a lockout whose completed-encounter mask has bits (a kill under the stock script,
    // which saved nothing): those slots start DONE. Bits 0 to 5 are slots 0 to 5. Returns the slots it set.
    inline std::uint32_t SeedFromCompletedMask(BossStates& states, std::uint32_t completedMask)
    {
        std::uint32_t seeded = 0;
        for (std::uint32_t slot = 0; slot < kEncounterBossCount; ++slot)
            if ((completedMask & (1u << slot)) && states[slot] != DungeonKit::State::Done)
            {
                states[slot] = DungeonKit::State::Done;
                seeded |= 1u << slot;
            }
        return seeded;
    }

    // The boss files whose `struct boss_` AIs call NoAssist first in UpdateAI (rule 29; tests/razorfen_kraul_test).
    // The hard mode package (charlga_hard_mode.cpp) is not listed: no `struct boss_` (D8H runs inside Charlga's AI);
    // its two combat adds (npc_rfk_risen_deaths_head, npc_rfk_plagued_abomination) call NoAssist first, pinned by
    // tests/razorfen_kraul_charlga_hard_mode_test.cpp.
    inline std::array<char const*, 9> constexpr kBossFiles{ {
        "boss_roogug_rework.cpp", "boss_aggem_thorncurse_rework.cpp", "boss_death_speaker_jargba_rework.cpp",
        "boss_overlord_ramtusk_rework.cpp", "boss_charlga_razorflank_rework.cpp",
        "boss_agathelos_the_raging_rework.cpp",
        "boss_earthcaller_halmgar_rework.cpp", "boss_blind_hunter_rework.cpp", "boss_the_tainted_blood_rework.cpp",
    } };

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }
}

#endif

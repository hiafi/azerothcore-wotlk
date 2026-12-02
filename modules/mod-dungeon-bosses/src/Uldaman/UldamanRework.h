/*
 * mod-dungeon-bosses, Uldaman (map 70): the shared ids, boss slots, data ids, the instance's pure rules (the doors and
 * Ironaya's release, the Stone Keepers' trial frame, the Keepers' chest, the End NPC, the hard mode's latch, commit and
 * arming, the Finder sections), measured points, rooms, floors, health and the save string of the Uldaman build
 * (.agents/plans/uldaman-build/uldaman-build.HANDOFF.md sections 3.1 to 3.3, 3.6 to 3.8, 3.12, 7 and the user's
 * rulings in section 10; build spec docs/dungeons/uldaman-rework.md, "SP", whose later rulings win).
 *
 * Pure: no engine headers (only the shared kit's pure DungeonKit*.h), so every <Boss>Logic.h and its host test can
 * include it. Engine glue: UldamanKit.h, the Makers' Lights contract MakersLights.h, the shared kit (src/Kit/).
 *
 * Ownership: this file belongs to WP-S0 until it reports, then to the orchestrator. A boss WP keeps its spell ids
 * (inside its slice below), its script-local enums and its tuning (`namespace Tune`, section 3.5 rule 24) in its own
 * <Boss>Logic.h, and asks for a change here in its report ("Shared-file request").
 *
 * Mirrored stock code (AGENTS.md credit rule): none. The stock instance (src/server/scripts/EasternKingdoms/Uldaman/
 * instance_uldaman.cpp, untouched; its #8024 door guard is 77e46769f by patou01) is replaced at load, not copied: only
 * its facts are kept (the data ids 0, 1 and 2 with their meanings, the "U D a b c" save, the door entries). Its
 * authors: Yehonal, Jelle Meeus, patou01, Skjalf, Kargatum, Francesco Borzi (FACTS-STOCK 1.7).
 *
 * Frame: +x is north, +y is west (WoW's own; SP's compass words mean the same); bearing 0 is +x, 90 is +y. DB positions
 * are exact; every other point and room is [navmesh estimate] (NAVMESH-REPORT). The rooms below are WP-S0's first
 * cut: boxes around NAVMESH's core room bounding boxes (2 yd of margin) and two discs for section 3, not mesh
 * polygons; a boss WP that needs a tighter leash or pick area cuts its own in its Logic header. The playtest checks
 * the edges with `.dbtest uldaman where` and .gps.
 */

#ifndef MOD_DUNGEON_BOSSES_ULDAMAN_REWORK_H
#define MOD_DUNGEON_BOSSES_ULDAMAN_REWORK_H

#include "DungeonKitArena.h"
#include "DungeonKitMath.h"
#include "DungeonKitState.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace UldamanRework
{
    using DungeonKit::Arena;
    using DungeonKit::ArenaRegion;
    using DungeonKit::NH;
    using DungeonKit::Vec2;

    std::uint32_t constexpr kMapUldaman = 70;
    // The stock instance name (section 7 #2 A): modules load after the core scripts, and a database-bound script
    // registered later under the same name replaces the earlier one, so instance_template 70 is untouched. The three
    // stock spell scripts of instance_uldaman.cpp (spell_uldaman_sub_boss_agro_keepers 11568,
    // spell_uldaman_boss_agro_archaedas 10340, spell_uldaman_stoned_aura 10255) stay registered and call the stock data
    // ids 0 to 2 below.
    char constexpr kInstanceScriptName[] = "instance_uldaman";
    // `.dbtest uldaman <key> <subcommand>`: the kit shell's command name, nested under the shared `.dbtest` root.
    char constexpr kTestCommand[] = "dbtest uldaman";
    // DungeonKit::LogMechanic(kLogDungeon, "<boss>", "<mechanic>", ...) = "uldaman-build <boss> <mechanic> ..." (s3.5).
    char constexpr kLogDungeon[] = "uldaman-build";

    // ----------------------------------------------------------------------------------------------------------------
    // Boss slots (InstanceScript::SetBossNumber(kBossCount)). Slot = the DungeonEncounter bit (section 3.2 item 1): the
    // completed-encounter mask and the slots agree; slot 9 has no DBC row. The order is fixed: the save string stores
    // the states by position.
    // ----------------------------------------------------------------------------------------------------------------
    enum UldamanBosses : std::uint32_t
    {
        BOSS_REVELOSH               = 0,    // D1, encounter 547 (heroic 1116)
        BOSS_LOST_DWARVES           = 1,    // D2, encounter 548, kill credit on Baelog (heroic 1117)
        BOSS_IRONAYA                = 2,    // D3, encounter 549: section 1's end (Finder 22, heroic 1118)
        BOSS_OBSIDIAN_SENTINEL      = 3,    // D4, encounter 1114 (new, OrderIndex 3000; heroic 1119)
        BOSS_ANCIENT_STONE_KEEPER   = 4,    // D5, encounter 551 (heroic 1120)
        BOSS_GALGANN                = 5,    // D6, encounter 552 (heroic 1121)
        BOSS_GRIMLOK                = 6,    // D7, encounter 553: section 2's end (Finder 323, heroic 1122)
        BOSS_ARCHAEDAS              = 7,    // D9, encounter 554: section 3's end (Finder 324, heroic 1124)
        BOSS_STONE_KEEPERS          = 8,    // D8, encounter 1115 (new, OrderIndex 6500, spell credit; heroic 1123)
        BOSS_MAKERS_LIGHTS          = 9,    // D9H: the hard mode kill (DONE inside slot 7's DONE with the pull armed)
    };
    std::uint32_t constexpr kBossCount = 10;
    std::uint32_t constexpr kEncounterBossCount = 9;    // slots 0 to 8 carry DungeonEncounter bits 0 to 8

    inline std::array<char const*, kBossCount> constexpr kBossNames{ {
        "Revelosh", "The Lost Dwarves", "Ironaya", "Obsidian Sentinel", "Ancient Stone Keeper", "Galgann Firehammer",
        "Grimlok", "Archaedas", "The Stone Keepers", "The Makers' Lights (hard mode)",
    } };

    // The DungeonEncounter rows of each slot (section 3.3, WP-H writes the new ones): normal and heroic.
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterNormal{ {
        547, 548, 549, 1114, 551, 552, 553, 554, 1115 } };
    inline std::array<std::uint32_t, kEncounterBossCount> constexpr kEncounterHeroic{ {
        1116, 1117, 1118, 1119, 1120, 1121, 1122, 1124, 1123 } };

    // Which Finder section each slot belongs to (1 The Excavation, 2 Stonevault, 3 Temple of the Keepers; 0 the hard
    // mode kill).
    inline std::array<std::uint32_t, kBossCount> constexpr kSlotSection{ { 1, 1, 1, 2, 2, 2, 2, 3, 3, 0 } };

    // ----------------------------------------------------------------------------------------------------------------
    // InstanceScript::SetData / GetData ids. 0 to 2 keep their stock numbers and meanings for the stock writers and
    // readers (section 3.2 item 2, rule 41); the rest are the build's own.
    // ----------------------------------------------------------------------------------------------------------------
    enum UldamanData : std::uint32_t
    {
        // Stock: the Keystone was used. Set(DONE) by the Keystone's SmartAI (GO 124371 row 2) at the click, 27 s
        // before its timer opens the Seal and frees Ironaya; saved. Get: DONE (3) or NOT_STARTED (0).
        DATA_IRONAYA_DOORS      = 0,
        // Stock: the Stone Keepers' trial is over. Set(DONE): slot 8 DONE (the stock SmartAI wrote it on the first
        // Keeper's death; with D8's rev it is D8's trial controller at the fourth death). Get: DONE once slot 8 is.
        DATA_STONE_KEEPERS      = 1,
        // Stock: Archaedas's encounter. Set(0 / 1 / 3) drives slot 7 (the altar's spell script 10340 writes
        // IN_PROGRESS before he wakes; his BossAI writes the slot itself). Get answers from slot 7, so the altar's
        // #8024 guard (no second ritual while he fights or once he is dead) keeps holding.
        DATA_ARCHAEDAS          = 2,

        // The Finder section of the run (the first entering LFG group's dungeon, 0 when none): 1, 2 or 3. Get only
        // (saved; DC and `.dbtest uldaman state` read it).
        DATA_SECTION            = 10,
        // Get: 1 once the Seal of Khaz'Mul is open (Ironaya released: the Keystone's timer, or a reload with the
        // Keystone used). DC's 70/1 waits for it.
        DATA_SEAL_OPEN          = 11,

        // The hard mode (section 3.2 item 6, section 3.7, s7 #14 A). Get: the committed flag (saved; holds through
        // wipes and reloads until Archaedas dies or the instance resets). A Set is refused: the flag is committed by
        // the instance itself, in slot 2's DONE branch, from the Conduit latch (GM: DATA_GM_HARD_MODE).
        DATA_HARD_MODE          = 20,
        // Archaedas's pull (RB-24): Set(kVerdictArmed) when his pull built the hard mode package, Set(kVerdictPlain)
        // when it did not; the loot bit and slot 9 follow the verdict, never the flag alone. Get: the pull's verdict.
        DATA_HARD_MODE_VERDICT  = 21,
        // Get: 1 when slot 9 is DONE.
        DATA_HARD_MODE_KILLED   = 22,
        // Ironaya's Keeper's Conduit (D3, s3.7): Set(1) when the Conduit died before its Judgment shield broke (heroic,
        // her fight running, a human's kill: D3 checks the killer). A per-pull latch: cleared at her every pull, wipe
        // and evade; committed into DATA_HARD_MODE only at her death. Get: the latch.
        DATA_CONDUIT_LATCH      = 23,

        // The Stone Keepers' trial (section 3.2 item 4, s7 #17 A): TrialState. Set(TRIAL_RUNNING) by the first woken
        // Keeper (D8, from the stock altar's SetData(1, 1)): the instance summons the trial controller 301250.
        // Set(TRIAL_DORMANT): the trial reset (D8): the controller goes. Set(TRIAL_DONE): the fourth death (D8): slot 8
        // DONE, the credit, the door, the chest. Get: the state now.
        DATA_TRIAL_STATE        = 30,
        // The Keepers' reward chest (s7 #29 A): KeepersChestState. Get only: placed at slot 8 DONE and again after a
        // reload until it is looted (saved).
        DATA_KEEPERS_CHEST      = 31,
        // The End NPC (section 3.2 item 5, s7 #26 m A): Get: 1 while the quest NPC the instance summoned at Archaedas's
        // spot stands (normal, slot 7 DONE).
        DATA_END_NPC            = 40,

        // GM test commands (.dbtest uldaman; never sent by a boss)
        DATA_GM_HARD_MODE       = 91,   // Set(0|1): the committed flag, heroic only to set, never while he fights or
                                        // is DONE
        DATA_GM_CHEST           = 92,   // Set(1): place the Keepers' chest now; Set(0): remove it, held off until
                                        // Set(1) or a reload
        DATA_GM_END_NPC         = 93,   // Set(1): summon the End NPC now (any difficulty); Set(0): remove it
        DATA_GM_SECTION         = 94,   // Set(0|1|2|3): the run's section
        DATA_GM_RELEASE         = 95,   // Set(1): the Keystone's path now: DATA_IRONAYA_DOORS DONE, the Seal open,
                                        // Ironaya attackable (no 27 s timer, no line)
        DATA_GM_TRIAL           = 96,   // Set(0): reset the trial (the controller goes, TRIAL_DORMANT)
    };

    // ----------------------------------------------------------------------------------------------------------------
    // Guid keys (GetGuidData): the spawned bosses by slot through ObjectData, the doors and altars; summons and the
    // four Keepers (one entry) are tracked by hand.
    // ----------------------------------------------------------------------------------------------------------------
    std::uint32_t constexpr kGuidBossBase = 100;        // + slot: 100 to 108 (109 = Archaedas, the hard mode)
    std::uint32_t constexpr kGuidEric = 110;            // slot 1 is Baelog (the credit); Eric and Olaf: own keys
    std::uint32_t constexpr kGuidOlaf = 111;
    std::uint32_t constexpr kGuidKeeperBase = 112;      // + KeeperIndex: 112 to 115 (by spawn guid, kKeeperSpawns)
    std::uint32_t constexpr kGuidKeystone = 120;
    std::uint32_t constexpr kGuidSeal = 121;
    std::uint32_t constexpr kGuidEchomokDoor = 122;
    std::uint32_t constexpr kGuidTempleDoorEast = 123;  // 124367, the Keepers' door onto the descent
    std::uint32_t constexpr kGuidTempleDoorWest = 124;  // 124368, section 3's start
    std::uint32_t constexpr kGuidTempleDoorLower = 125; // 141869, Archaedas's chamber
    std::uint32_t constexpr kGuidVault = 126;
    std::uint32_t constexpr kGuidAltarKeepers = 127;
    std::uint32_t constexpr kGuidAltarArchaedas = 128;
    std::uint32_t constexpr kGuidTrialController = 130; // summoned by the instance (tracked by hand)
    std::uint32_t constexpr kGuidEndNpc = 131;          // summoned by the instance (tracked by hand)
    std::uint32_t constexpr kGuidKeepersChest = 132;    // placed by the instance (tracked by hand)

    // ----------------------------------------------------------------------------------------------------------------
    // Creatures
    // ----------------------------------------------------------------------------------------------------------------
    enum UldamanCreatures : std::uint32_t
    {
        // Stock units the rework scripts or reads
        NPC_REVELOSH                = 6910,     // boss_revelosh_rework (D1)
        NPC_BAELOG                  = 6906,     // boss_baelog_rework (D2; the credit of 548)
        NPC_ERIC                    = 6907,     // boss_eric_rework (D2)
        NPC_OLAF                    = 6908,     // boss_olaf_rework (D2)
        NPC_IRONAYA                 = 7228,     // boss_ironaya_rework (D3)
        NPC_OBSIDIAN_SENTINEL       = 7023,     // boss_obsidian_sentinel_rework (D4; one spawn)
        NPC_OBSIDIAN_SHARD          = 7209,     // D4 (summoned only)
        NPC_ANCIENT_STONE_KEEPER    = 7206,     // boss_ancient_stone_keeper_rework (D5)
        NPC_SAND_STORM              = 7226,     // D5 (summoned only)
        NPC_GALGANN                 = 7291,     // boss_galgann_firehammer_rework (D6)
        NPC_GRIMLOK                 = 4854,     // boss_grimlok_rework (D7)
        NPC_JADESPINE_BASILISK      = 4863,     // stock trash (3 spawns stay stock; guid 27529 becomes 301244: D7)
        NPC_STONE_KEEPER            = 4857,     // boss_stone_keeper_rework (D8; four spawns of one entry)
        NPC_ARCHAEDAS               = 2748,     // boss_archaedas_rework (D9; the hard mode on the same entry)
        NPC_EARTHEN_GUARDIAN        = 7076,     // D9's walkers (6 spawns)
        NPC_EARTHEN_HALLSHAPER      = 7077,     // D9's wall statues (12)
        NPC_EARTHEN_CUSTODIAN       = 7309,     // D9's wall statues (32)
        NPC_VAULT_WARDER            = 10120,    // D9's walkers (4)
        NPC_STONEVAULT_AMBUSHER     = 7175,     // the two patrols past Revelosh, stopped by the S0 rev (s7 #19 A)
        NPC_STONE_STEWARD           = 4860,     // two patrols stopped (s7 #19 A); 28365 walks the descent (stays)
        NPC_WAKING_EARTHEN_GEAR     = 301200,   // the gear's Waking Stone look: never key a marcher rule on it

        // The build's own (section 3.3; ids.yaml reservation `uldaman`, creature 301205-301299)
        NPC_GROUNDED_SHAFT          = 301210,   // D1
        NPC_WILD_SPARK              = 301211,   // D1
        NPC_KEEPERS_CONDUIT         = 301220,   // D3 (heroic only)
        NPC_RUNE_STALKER            = 301221,   // D3
        NPC_REFORGING_SHARD         = 301225,   // D4
        NPC_SENTINEL_MARK           = 301226,   // D4: the Obsidian Scar look stalker (Rubble, the Pit, the Lance)
        NPC_WIND_STALKER            = 301230,   // D5
        NPC_BLASTING_CHARGE         = 301235,   // D6
        NPC_FUSE_HEAD               = 301236,   // D6
        NPC_STONESKIN_TOTEM         = 301240,   // D7
        NPC_WINDFURY_TOTEM          = 301241,   // D7
        NPC_HEALING_SPRING_TOTEM    = 301242,   // D7
        NPC_MAGMA_TOTEM             = 301243,   // D7
        NPC_GRIMLOKS_BASILISK       = 301244,   // D7 (a copy of 4863 on guid 27529)
        NPC_TOTEM_FIELD_LOOK        = 301245,   // D7: the field rings, the arcs' channel, the landings
        NPC_TRIAL_CONTROLLER        = 301250,   // D8's template and AI; the instance summons it (s3.2 item 4)
        NPC_KEEPER_PEDESTAL         = 301251,   // D8: the pedestal stalker (Core Burst caster, heroic echoes)
        NPC_LANE_STALKER            = 301255,   // D9
        NPC_WALL_STALKER            = 301256,   // D9H
        NPC_EXPLORER                = 301290,   // Q: the quest NPC (template); the instance summons the End NPC
    };

    // The four Stone Keepers by spawn guid (RB-3: position is never identity; s7 #17 A, NAVMESH's compass): index 0
    // north 27554 (Granite Shell, SK4), 1 east 27555 (Fault Line, SK2), 2 west 27794 (Boulder, SK3), 3 south 28368
    // (Trample, SK1). The stock wake chain is 27554 -> 28368 -> 27794 -> 27555 (the heir's tie-break, s7 #17 A).
    std::uint32_t constexpr kKeeperCount = 4;
    inline std::array<std::uint32_t, kKeeperCount> constexpr kKeeperSpawns{ { 27554, 27555, 27794, 28368 } };
    inline std::array<char const*, kKeeperCount> constexpr kKeeperNames{ { "north", "east", "west", "south" } };
    inline std::array<std::uint32_t, kKeeperCount> constexpr kKeeperChainOrder{ { 27554, 28368, 27794, 27555 } };

    constexpr std::optional<std::uint32_t> KeeperIndexOf(std::uint32_t spawnId)
    {
        for (std::uint32_t i = 0; i < kKeeperCount; ++i)
            if (kKeeperSpawns[i] == spawnId)
                return i;
        return std::nullopt;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Game objects
    // ----------------------------------------------------------------------------------------------------------------
    enum UldamanGameObjects : std::uint32_t
    {
        GO_KEYSTONE                 = 124371,   // its SmartAI stays but row 6 (Ironaya's walk: s7 #13 B, the S0 rev)
        GO_SEAL_OF_KHAZMUL          = 124372,   // opened by the Keystone's timer; latched open by the instance
        GO_ECHOMOK_DOOR             = 124370,   // open from the load on (s7 #15 A)
        GO_TEMPLE_DOOR_EAST         = 124367,   // the Keepers' door onto the descent: open at slot 8 DONE
        GO_TEMPLE_DOOR_WEST         = 124368,   // section 3's start: open from the load on (s7 #16 A)
        GO_TEMPLE_DOOR_LOWER        = 141869,   // Archaedas's door: open, shut only while slot 7 is IN_PROGRESS
        GO_ANCIENT_VAULT            = 124369,   // open at slot 7 DONE
        GO_ALTAR_KEEPERS            = 130511,   // ritual 11568 (stock): the trial's start
        GO_ALTAR_ARCHAEDAS          = 133234,   // ritual 10340 (stock): Archaedas's pull
        GO_BAELOGS_CHEST            = 123329,   // stock (the Medallion)

        // The build's own (gameobject 301400-301419)
        GO_KEEPERS_CHEST            = 301400,   // D8's template (normal); the instance places it (s7 #29 A)
        GO_KEEPERS_CHEST_HEROIC     = 301401,   // D8's template (heroic)
    };

    // Stock spells the instance or the bosses read (never edited: rule 40, 41)
    std::uint32_t constexpr SPELL_STONED = 10255;               // spell_uldaman_stoned_aura (the dormant look)
    std::uint32_t constexpr SPELL_ALTAR_OF_THE_KEEPERS = 11568; // spell_uldaman_sub_boss_agro_keepers
    std::uint32_t constexpr SPELL_ALTAR_OF_ARCHAEDAS = 10340;   // spell_uldaman_boss_agro_archaedas (#8024 guard)
    std::uint32_t constexpr SPELL_DESTROY_EARTHEN_GUARDS = 10604;

    // Items
    std::uint32_t constexpr ITEM_STAFF_OF_PREHISTORIA = 7733;   // the Keystone's lock 359 (ruling 6: the route stays)

    // Ironaya's held flags (the template's unit_flags 33554434 = UNIT_FLAG_NON_ATTACKABLE 0x2 |
    // UNIT_FLAG_NOT_SELECTABLE 0x02000000): the Keystone's row 4 removes them; the instance removes them again after a
    // reload (FACTS-STOCK flag 2, s7 #14 A).
    std::uint32_t constexpr kIronayaHeldUnitFlags = 0x00000002 | 0x02000000;
    static_assert(kIronayaHeldUnitFlags == 33554434, "the live template's unit_flags");

    // ----------------------------------------------------------------------------------------------------------------
    // Id slices (section 3.3; ids.yaml reservation `uldaman`). Each WP declares its spells inside its own slice.
    // ----------------------------------------------------------------------------------------------------------------
    struct IdSlice
    {
        std::uint32_t first;
        std::uint32_t last;

        constexpr bool Contains(std::uint32_t id) const { return id >= first && id <= last; }
        constexpr std::uint32_t Size() const { return last - first + 1; }
    };

    IdSlice constexpr kSpellsReservation{ 214720, 215199 };
    IdSlice constexpr kSpellsShared{ 214720, 214739 };          // S0: 214720 reserved, 214721 the Stoned copy, spare
    IdSlice constexpr kSpellsRevelosh{ 214740, 214779 };        // D1
    IdSlice constexpr kSpellsLostDwarves{ 214780, 214819 };     // D2
    IdSlice constexpr kSpellsIronaya{ 214820, 214869 };         // D3, the Makers' Lights included (MakersLightsLogic.h)
    IdSlice constexpr kSpellsSentinel{ 214870, 214909 };        // D4
    IdSlice constexpr kSpellsStoneKeeper{ 214910, 214949 };     // D5 (the Ancient Stone Keeper)
    IdSlice constexpr kSpellsGalgann{ 214950, 214989 };         // D6
    IdSlice constexpr kSpellsGrimlok{ 214990, 215029 };         // D7
    IdSlice constexpr kSpellsStoneKeepers{ 215030, 215069 };    // D8 (215030 the trial's credit)
    IdSlice constexpr kSpellsArchaedas{ 215070, 215119 };       // D9
    IdSlice constexpr kSpellsHardMode{ 215120, 215159 };        // D9H
    IdSlice constexpr kSpellsQuestsAndSpare{ 215160, 215199 };  // Q, then spare (ask the orchestrator)

    inline std::array<IdSlice, 12> constexpr kSpellSlices{ {
        kSpellsShared, kSpellsRevelosh, kSpellsLostDwarves, kSpellsIronaya, kSpellsSentinel, kSpellsStoneKeeper,
        kSpellsGalgann, kSpellsGrimlok, kSpellsStoneKeepers, kSpellsArchaedas, kSpellsHardMode, kSpellsQuestsAndSpare,
    } };

    std::uint32_t constexpr kSpellWeakenedCopy = 214720;        // reserved (rule 22): a script-applied Weakened copy
    // Stoned for the reworked Stone Keepers and Archaedas (F-2e, apps/dbc-tools source/npcs/uldaman/instance.py): a
    // copy of SPELL_STONED with mechanic 0 and NO_IMMUNITIES, bound to the same stock AuraScript. 10255's
    // EffectMechanic is FREEZE, which their stun-immune set 1972 holds (RB-5): AddAura refuses it. The earthen walkers
    // keep 10255 (their addon aura; their sets let it through).
    std::uint32_t constexpr SPELL_STONED_COPY = 214721;
    // The Stone Keepers' encounter credit (1115, creditType 1; s7 #5 A): a server-side DUMMY in D8's file, credited by
    // the instance at slot 8 DONE (DungeonKit::CreditEncounterBySpell); WP-H names it on the 1115 and 1123 rows.
    std::uint32_t constexpr SPELL_KEEPERS_CREDIT = 215030;
    IdSlice constexpr kCreaturesReservation{ 301205, 301299 };
    IdSlice constexpr kGameObjectsReservation{ 301400, 301419 };

    // ----------------------------------------------------------------------------------------------------------------
    // Points (section 3.8, appendices A and D, the rulings; [DB] exact, the rest [navmesh estimate], z the floor's)
    // ----------------------------------------------------------------------------------------------------------------
    struct Point3
    {
        float x = 0.f;
        float y = 0.f;
        float z = 0.f;
        float o = 0.f;

        constexpr Vec2 XY() const { return { x, y }; }
    };

    // The bosses' spawns [DB]
    Point3 constexpr kReveloshSpawn{ -225.598f, 161.224f, -44.546f, 0.0349f };         // guid 27532
    Point3 constexpr kBaelogSpawn{ -353.007f, 117.186f, -44.368f, 0.5236f };           // guid 18715
    Point3 constexpr kEricSpawn{ -358.335f, 118.947f, -44.384f, 0.9425f };             // guid 27449
    Point3 constexpr kOlafSpawn{ -356.985f, 132.094f, -47.697f, 1.3439f };             // guid 27450
    Point3 constexpr kIronayaSpawn{ -235.673f, 309.639f, -47.598f, 4.7432f };          // guid 54080 (she stays here)
    Point3 constexpr kSentinelSpawn{ -163.760f, 387.992f, -36.356f, 0.1047f };         // guid 29650
    Point3 constexpr kStoneKeeperSpawn{ -38.429f, 221.253f, -48.366f, 3.1591f };       // guid 27553 (path 275530)
    Point3 constexpr kGalgannSpawn{ -10.381f, 414.708f, -46.857f, 6.1610f };           // guid 27491
    Point3 constexpr kGrimlokSpawn{ 56.710f, 455.299f, -40.962f, 4.2586f };            // guid 27528
    Point3 constexpr kGrimloksBasiliskSpawn{ 59.431f, 453.107f, -40.961f, 4.0143f };   // guid 27529
    Point3 constexpr kArchaedasSpawn{ 104.338f, 272.310f, -51.696f, 3.6477f };         // guid 33537
    inline std::array<Point3, kKeeperCount> constexpr kKeeperSpots{ {                  // by KeeperIndex [DB]
        { 117.805f, 267.876f, -26.449f, 2.7576f },
        { 99.703f, 259.329f, -26.449f, 1.2217f },
        { 109.357f, 286.115f, -26.449f, 4.3633f },
        { 91.428f, 277.518f, -26.449f, 5.9690f },
    } };

    // Doors and altars [DB]
    Point3 constexpr kKeystoneSpot{ -234.688f, 239.619f, -50.908f, 3.1416f };          // guid 14393
    Point3 constexpr kSealSpot{ -234.567f, 294.810f, -47.596f, -1.5708f };             // guid 14394
    Point3 constexpr kEchomokDoorSpot{ -185.394f, 389.599f, -36.366f, 0.f };           // guid 33223
    Point3 constexpr kTempleDoorEastSpot{ 137.664f, 288.136f, -26.442f, -2.7053f };    // guid 14411
    Point3 constexpr kTempleDoorWestSpot{ 50.045f, 247.246f, -26.518f, -2.7053f };     // guid 14412
    Point3 constexpr kTempleDoorLowerSpot{ 70.701f, 256.905f, -52.058f, -2.7053f };    // guid 14441
    Point3 constexpr kVaultSpot{ 137.654f, 288.125f, -52.134f, -2.7053f };             // guid 14422
    Point3 constexpr kAltarKeepersSpot{ 104.845f, 272.453f, -26.532f, -2.6704f };      // guid 40696
    Point3 constexpr kAltarArchaedasSpot{ 96.481f, 269.052f, -52.149f, -2.7053f };     // guid 40698

    // Ironaya's chamber (s7 #13 B: she stays and fights there): the four 5 by 5 yd pillars (the spec's "statues") and
    // the chamber's middle; D3 puts the runes 5 yd from each pillar toward the middle on both difficulties (STAGE-D3
    // Q: the spec's heroic 4 yd keeps only 80% floor, under the 85% rule).
    inline std::array<Point3, 4> constexpr kIronayaPillars{ {
        { -245.5f, 306.2f, -47.6f, 0.f },
        { -245.5f, 322.2f, -47.6f, 0.f },
        { -224.2f, 306.2f, -47.6f, 0.f },
        { -224.2f, 322.2f, -47.6f, 0.f },
    } };
    Point3 constexpr kIronayaChamberMiddle{ -234.8f, 314.8f, -47.6f, 0.f };
    // Where the stock Keystone event walked her (row 6, dropped by the S0 rev): the Keystone hall, kept for teleports.
    Point3 constexpr kKeystoneHallSpot{ -232.941f, 245.955f, -49.171f, 1.5708f };

    // The Finder starts (s7 #15 A, #16 A) and the quest NPC spots (section 4.Q, s7 #33 A; DQ PLAN 6, used as given)
    Point3 constexpr kSection1Start{ -226.80f, 49.09f, -46.03f, 1.39f };       // [DB] area trigger 286's target
    Point3 constexpr kSection2Start{ -214.02f, 383.607f, -38.769f, 0.5f };     // [DB] area trigger 902's target
    Point3 constexpr kSection3Start{ 50.04f, 247.25f, -26.52f, 0.20f };        // the West Temple Door's spot
    Point3 constexpr kEntranceNpcSpot{ -235.77f, 52.09f, -46.04f, 0.24f };     // Q's static spawn
    // Section 3.2 item 5: the End NPC, summoned by the instance on normal once Archaedas is DONE (and after a reload).
    Point3 constexpr kEndNpcSpot{ 75.69f, 252.78f, -52.20f, 1.09f };
    // Section 7 #29 A: the Keepers' reward chest beside the altar (D8 may move it: request), facing the altar.
    Point3 constexpr kKeepersChestSpot{ 98.9f, 269.8f, -26.45f, 0.42f };

    // Archaedas's Warder posts (s7 #22 A): the two inside alcoves [DB] and the two door gaps [derived] (D9's).
    inline std::array<Point3, 4> constexpr kWarderPosts{ {
        { 117.5f, 244.5f, -51.7f, 0.f },
        { 91.0f, 301.7f, -51.7f, 0.f },
        { 134.0f, 286.8f, -51.7f, 0.f },
        { 74.3f, 258.6f, -51.7f, 0.f },
    } };

    // Section 7 #20 A: mod-dungeon-checkpoint's rows (CP data/sql/db-world/u_dungeon_checkpoint_2026_11_27_00.sql,
    // pinned by lib/test_uldaman_npcs.py): the section 2 and 3 starts (reached only, 25 yd), two boss rows (the
    // Keystone hall once Ironaya is dead, order 1; Galgann's cave mouth once he is dead, order 2) and two reached-only
    // rows with `reach_advances` (reaching one moves the checkpoint there; user ruling Q1 B, WP-CP) standing in for the
    // "Altar of the Keepers" boss row, which cannot exist (1115 is a spell credit; the module counts kill credits
    // only): the top of the Keepers' hall, 10 yd inside the West Temple Door outside the trial's 33 yd hall (order 3,
    // 12 yd: everyone who comes in passes it; user decision 5 A, F-2e: a Keepers wipe respawns there), and the top of
    // the descent past the Keepers' east door (order 4, 10 yd: reachable once the trial is DONE).
    Point3 constexpr kCheckpointSection2{ -214.02f, 383.607f, -38.769f, 0.5f };
    Point3 constexpr kCheckpointSection3{ 50.04f, 247.25f, -26.52f, 0.20f };
    float constexpr kCheckpointStartReachYd = 25.f;
    Point3 constexpr kCheckpointKeepersHall{ 60.0f, 252.0f, -26.5f, 0.43f };
    float constexpr kCheckpointKeepersHallReachYd = 12.f;
    Point3 constexpr kCheckpointDescent{ 158.1f, 277.1f, -26.33f, 5.13f };
    float constexpr kCheckpointDescentReachYd = 10.f;
    Point3 constexpr kCheckpointIronaya{ -232.94f, 245.96f, -49.17f, 1.57f };
    Point3 constexpr kCheckpointGalgann{ 0.0f, 386.0f, -45.8f, 1.57f };

    // ----------------------------------------------------------------------------------------------------------------
    // The Finder sections (s7 #6 A; the BRD / GN pattern): the LFG ids (WP-H writes the rows), the start, the end slot
    // whose kill completes the section (lastEncounterDungeon), the doors on its path.
    // ----------------------------------------------------------------------------------------------------------------
    struct FinderSection
    {
        std::uint32_t number;
        char const* name;
        std::uint32_t lfgNormal;
        std::uint32_t lfgHeroic;
        Point3 start;
        std::uint32_t endSlot;
        std::array<std::uint32_t, 3> doors;     // GO entries on the path (0 = none)
    };

    inline std::array<FinderSection, 3> constexpr kSections{ {
        { 1, "Uldaman", 22, 325, kSection1Start, BOSS_IRONAYA, { { GO_KEYSTONE, GO_SEAL_OF_KHAZMUL, 0 } } },
        { 2, "Uldaman - Stonevault", 323, 326, kSection2Start, BOSS_GRIMLOK, { { GO_ECHOMOK_DOOR, 0, 0 } } },
        { 3, "Uldaman - Temple of the Keepers", 324, 327, kSection3Start, BOSS_ARCHAEDAS,
            { { GO_TEMPLE_DOOR_WEST, GO_TEMPLE_DOOR_EAST, GO_TEMPLE_DOOR_LOWER } } },
    } };

    constexpr FinderSection const* SectionByNumber(std::uint32_t number)
    {
        for (FinderSection const& s : kSections)
            if (s.number == number)
                return &s;
        return nullptr;
    }

    // The section an LFG dungeon id runs (0: none of Uldaman's).
    constexpr std::uint32_t SectionOfLfgDungeon(std::uint32_t lfgDungeon)
    {
        for (FinderSection const& s : kSections)
            if (lfgDungeon && (lfgDungeon == s.lfgNormal || lfgDungeon == s.lfgHeroic))
                return s.number;
        return 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The doors and Ironaya's release (section 3.2 item 3, s7 #13 B, #14 A, #15 A, #16 A, #18 A). Every managed door is
    // either open and latched (GO_FLAG_IN_USE | GO_FLAG_NOT_SELECTABLE: a click can neither shut nor reopen it) or shut
    // and not selectable; the instance applies the rule at create and every 2 s, and shuts by hand, never through
    // ResetDoorOrButton (LESSONS A.2 #13).
    // ----------------------------------------------------------------------------------------------------------------
    // The engine's GOState values (GameObjectData.h; the instance static_asserts them): open 0, shut 1.
    std::uint32_t constexpr kGoStateActive = 0;
    std::uint32_t constexpr kGoStateReady = 1;

    struct DoorInputs
    {
        std::uint32_t ironayaDoors = DungeonKit::State::NotStarted;     // DATA_IRONAYA_DOORS
        bool sealOpen = false;                                          // the Seal's latch (DATA_SEAL_OPEN)
        std::uint32_t keepersSlot = DungeonKit::State::NotStarted;      // slot 8
        std::uint32_t archaedasSlot = DungeonKit::State::NotStarted;    // slot 7
    };

    // Should this managed door be open now? nullopt: not a door the instance manages.
    // - The Keystone: open (used, not selectable) once DATA_IRONAYA_DOORS is DONE (stock).
    // - The Seal: open once its latch is set: the Keystone's timer opened it (the latch follows within 2 s), or a load
    //   found the Keystone used (SealLatchAtCreate). Never opened early by the watch: the 27 s timer and Ironaya's line
    //   stay the Keystone's.
    // - The Echomok Door and the West Temple Door: open from the load on.
    // - The east Temple Door 124367: open at slot 8 DONE.
    // - The lower Temple Door 141869: open except while slot 7 is IN_PROGRESS.
    // - The Ancient Vault: open at slot 7 DONE.
    constexpr std::optional<bool> DoorShouldBeOpen(std::uint32_t entry, DoorInputs const& in)
    {
        switch (entry)
        {
            case GO_KEYSTONE:
                return in.ironayaDoors == DungeonKit::State::Done;
            case GO_SEAL_OF_KHAZMUL:
                return in.sealOpen;
            case GO_ECHOMOK_DOOR:
            case GO_TEMPLE_DOOR_WEST:
                return true;
            case GO_TEMPLE_DOOR_EAST:
                return in.keepersSlot == DungeonKit::State::Done;
            case GO_TEMPLE_DOOR_LOWER:
                return in.archaedasSlot != DungeonKit::State::InProgress;
            case GO_ANCIENT_VAULT:
                return in.archaedasSlot == DungeonKit::State::Done;
            default:
                return std::nullopt;
        }
    }

    // Does the instance leave this door alone while it is shut? The Keystone shut is the stock clickable object (the
    // staff, the gossip): its SmartAI and lock run it; only its open state is the instance's.
    constexpr bool ShutDoorKeepsStockClick(std::uint32_t entry)
    {
        return entry == GO_KEYSTONE;
    }

    // The Seal's latch at a load: the Keystone was used before the reload (her timer may have been cut short).
    constexpr bool SealLatchAtCreate(std::uint32_t ironayaDoors)
    {
        return ironayaDoors == DungeonKit::State::Done;
    }

    // The latch during a run: set once the Seal is seen open while the Keystone is used (the timer's row 3).
    constexpr bool SealLatchSeen(std::uint32_t ironayaDoors, bool sealGoOpen)
    {
        return ironayaDoors == DungeonKit::State::Done && sealGoOpen;
    }

    // The latch every door rule reads (R-1-FW m-2): learned from the Seal's live state before the rule runs, so a rule
    // applied between the timer's open and the next watch (an Archaedas or Keepers change, a GM command, a create)
    // keeps the Seal open instead of shutting it for good.
    constexpr bool SealLatchBeforeRule(bool latched, std::uint32_t ironayaDoors, bool sealGoOpen)
    {
        return latched || SealLatchSeen(ironayaDoors, sealGoOpen);
    }

    // Ironaya is freed (her held flags removed) once the Seal's latch is set and she is alive and not yet DONE. The
    // Keystone's row 4 does it live; the instance repeats it after a reload and on a GM respawn (FACTS-STOCK flag 2).
    constexpr bool IronayaShouldBeFree(bool sealLatched, std::uint32_t ironayaSlot)
    {
        return sealLatched && ironayaSlot != DungeonKit::State::Done;
    }

    // Stock DATA_ARCHAEDAS (id 2) and slot 7: a stock write moves the slot (0, 1, 3; anything else is ignored); a Get
    // answers the stock values from the slot (FAIL / SPECIAL read as NOT_STARTED).
    constexpr std::optional<std::uint32_t> ArchaedasSlotFromStockData(std::uint32_t data)
    {
        if (data == DungeonKit::State::NotStarted || data == DungeonKit::State::InProgress
            || data == DungeonKit::State::Done)
            return data;
        return std::nullopt;
    }

    constexpr std::uint32_t ArchaedasStockData(std::uint32_t archaedasSlot)
    {
        if (archaedasSlot == DungeonKit::State::InProgress || archaedasSlot == DungeonKit::State::Done)
            return archaedasSlot;
        return DungeonKit::State::NotStarted;
    }

    // The altar's ritual writes IN_PROGRESS before Archaedas wakes; a ritual that never led to a fight (his AI did not
    // engage, a GM, a wipe at the same tick) would keep the lower door shut and the altar refused forever. The instance
    // returns slot 7 to NOT_STARTED after this long with him alive and out of combat.
    std::uint32_t constexpr kArchaedasIdleResetMs = 20000;

    // ----------------------------------------------------------------------------------------------------------------
    // The Stone Keepers' trial (section 3.2 item 4, s7 #17 A): dormant until the stock ritual wakes the first Keeper;
    // running while the controller owns it; done at the fourth death (slot 8). Not saved beyond slot 8: a reload during
    // the trial resets it (the stock respawn rule brings the Keepers back, the controller is gone).
    // ----------------------------------------------------------------------------------------------------------------
    enum TrialState : std::uint32_t
    {
        TRIAL_DORMANT   = 0,
        TRIAL_RUNNING   = 1,
        TRIAL_DONE      = 2,
    };
    inline std::array<char const*, 3> constexpr kTrialNames{ { "dormant", "running", "done" } };

    constexpr std::uint32_t TrialStateOf(std::uint32_t keepersSlot, bool running)
    {
        if (keepersSlot == DungeonKit::State::Done)
            return TRIAL_DONE;
        return running ? TRIAL_RUNNING : TRIAL_DORMANT;
    }

    // A Set(DATA_TRIAL_STATE): nothing moves once DONE; DONE only from a running trial (a GM uses `boss 8 3`).
    constexpr bool TrialSetAllowed(std::uint32_t current, std::uint32_t wanted)
    {
        if (current == TRIAL_DONE || wanted > TRIAL_DONE || current == wanted)
            return false;
        return wanted != TRIAL_DONE || current == TRIAL_RUNNING;
    }

    // The stock respawn rule (instance_uldaman.cpp OnCreatureCreate 4857, kept): a dead Keeper comes back while the
    // trial is not DONE.
    constexpr bool KeeperRespawnDue(bool dead, std::uint32_t keepersSlot)
    {
        return dead && keepersSlot != DungeonKit::State::Done;
    }

    // The instance's backstop (D8's request, INT): a dormant Keeper calls every dead or missing Keeper back every 5 s,
    // so only a ring with no Keeper alive (a GM kill of all four) needs the instance. While the trial is dormant (slot
    // 8 not DONE, no trial running) and no Keeper is alive, the watch calls all four back every kKeeperRingRestoreMs
    // (a dead object respawns in place, a missing one by spawn id; the map skips a spawn that is already alive).
    // "None alive" counts only once the instance has seen all four (OnCreatureCreate) and the hall's grid is loaded
    // (R-2-FW m-1): a Keeper the map has not created yet is not dead, so the watch never writes respawn rows for it.
    std::uint32_t constexpr kKeeperRingRestoreMs = 6000;
    constexpr bool KeeperRingRestoreDue(std::uint32_t trialState, std::uint32_t aliveKeepers,
        std::uint32_t seenKeepers, bool hallLoaded)
    {
        return trialState == TRIAL_DORMANT && hallLoaded && seenKeepers == kKeeperCount && aliveKeepers == 0;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The Keepers' reward chest (s7 #29 A; the GN Pummeler chest rules): placed by the instance when slot 8 goes DONE
    // and again after a reload until it is emptied.
    // ----------------------------------------------------------------------------------------------------------------
    enum KeepersChestState : std::uint32_t
    {
        KEEPERS_CHEST_NONE      = 0,
        KEEPERS_CHEST_PLACED    = 1,
        KEEPERS_CHEST_LOOTED    = 2,
    };
    inline std::array<char const*, 3> constexpr kChestNames{ { "none", "placed", "looted" } };

    constexpr bool ChestPlaceDue(std::uint32_t keepersSlot, std::uint32_t chest, bool standing, bool gridLoaded)
    {
        return keepersSlot == DungeonKit::State::Done && chest != KEEPERS_CHEST_LOOTED && !standing && gridLoaded;
    }

    // Emptied: a chest placed during this load that is gone (consumed chests are deleted) or despawned (GN R-1-FW M1).
    constexpr bool ChestEmptied(bool tracked, bool found, bool spawned)
    {
        return tracked && (!found || !spawned);
    }

    constexpr std::uint32_t ChestEntry(bool heroic)
    {
        return heroic ? GO_KEEPERS_CHEST_HEROIC : GO_KEEPERS_CHEST;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The End NPC (section 3.2 item 5, s7 #26 m A, #33 A): the quest NPC at Archaedas's chamber, normal only, once he
    // is DONE; the instance summons it (at the DONE and after a reload), so D9 does nothing for it.
    // ----------------------------------------------------------------------------------------------------------------
    constexpr bool EndNpcStands(bool heroic, std::uint32_t archaedasSlot)
    {
        return !heroic && archaedasSlot == DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // The hard mode (section 3.2 item 6, section 3.7, s7 #14 A, rulings 5, 15, 16; RB-24): the Conduit latch (Ironaya's
    // pull) -> the flag (committed at her death, saved) -> Archaedas's verdict (his pull) -> armed -> slot 9.
    // ----------------------------------------------------------------------------------------------------------------
    // D3's Set(DATA_CONDUIT_LATCH, 1): heroic, her fight running, the flag not committed yet.
    constexpr bool ConduitLatchAllowed(bool heroic, std::uint32_t ironayaSlot, std::uint32_t flag)
    {
        return heroic && ironayaSlot == DungeonKit::State::InProgress && !flag;
    }

    // Slot 2 DONE: the latch becomes the flag (heroic only; a normal run never has it).
    constexpr bool HardModeCommits(bool heroic, std::uint32_t latch)
    {
        return heroic && latch != 0;
    }

    // DATA_HARD_MODE_VERDICT values (RB-24: the pull passes its decision as data).
    std::uint32_t constexpr kVerdictNone = 0;
    std::uint32_t constexpr kVerdictPlain = 1;      // a heroic pull with no package (or no flag)
    std::uint32_t constexpr kVerdictArmed = 2;      // the pull built the package: 1,066,667, the loot bit, slot 9

    constexpr bool HardModeArmed(bool heroic, std::uint32_t flag, std::uint32_t verdict)
    {
        return heroic && flag && verdict == kVerdictArmed;
    }

    // The loot bit (LootMode 2 on 2748's heroic lootid): lit while the pull is armed and he is not dead yet; at the
    // verdict, never in JustDied (rule 1).
    constexpr bool HardModeLootLit(bool armed, std::uint32_t archaedasSlot)
    {
        return armed && archaedasSlot != DungeonKit::State::Done;
    }

    // `.dbtest uldaman hardmode arm|clear`: heroic only to set; never while he fights or once he is DONE.
    constexpr bool GmHardModeAllowed(bool heroic, std::uint32_t archaedasSlot, std::uint32_t value)
    {
        return (value == 0 || heroic) && archaedasSlot != DungeonKit::State::InProgress
            && archaedasSlot != DungeonKit::State::Done;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Floors (section 3.2 item 10, s7 #16 A, rule 39): section 3 is two floors, the Hall of the Keepers 25.2 yd above
    // Archaedas's chamber. Every pick and every registry hit in section 3 keeps to its own floor; the rule is used
    // dungeon-wide (the dish slopes 4.6 yd, the Sentinel's cavern 6 to 8 yd, all under it).
    // ----------------------------------------------------------------------------------------------------------------
    float constexpr kSameFloorYd = 8.f;
    float constexpr kKeepersFloorZ = -26.45f;
    float constexpr kArchaedasFloorZ = -51.70f;

    constexpr bool SameFloor(float za, float zb)
    {
        return (za > zb ? za - zb : zb - za) <= kSameFloorYd;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Rooms (WP-S0's first cut, see the file comment): one per boss, the leash and the bots' bounds (`.Within`).
    // ----------------------------------------------------------------------------------------------------------------
    struct RoomBox
    {
        float minX;
        float maxX;
        float minY;
        float maxY;
        float zMin;
        float zMax;

        constexpr bool Contains(float x, float y, float z) const
        {
            return x >= minX && x <= maxX && y >= minY && y <= maxY && z >= zMin && z <= zMax;
        }
    };

    // NAVMESH core rooms (bbox + 2 yd): Revelosh's hall (rmin 6, 28 by 57), the dish, Ironaya's chamber (rmin 5, the
    // Seal gap at its east side), the Sentinel's cavern (rmin 3, slopes), the Ancient Stone Keeper's hall (rmin 4),
    // Galgann's cave (rmin 3), Grimlok's warren end chamber plus the drag toward the mouth (61, 398). Ironaya's box
    // stops at y 293, just short of the Seal's line (y 294.8; the chamber from 296.2, NAVMESH 3b): the Keystone hall
    // runs to y 296.8 (3a), and the leash and the bots' bounds stay out of it (s7 #13 B, R-1-FW m-1).
    RoomBox constexpr kReveloshRoom{ -245.f, -212.f, 148.f, 212.f, -50.f, -38.f };
    RoomBox constexpr kDwarvesRoom{ -367.f, -342.f, 103.f, 149.f, -52.f, -38.f };
    RoomBox constexpr kIronayaRoom{ -256.f, -213.f, 293.f, 334.f, -52.f, -42.f };
    RoomBox constexpr kSentinelRoom{ -190.f, -133.f, 360.f, 409.f, -45.f, -27.f };
    RoomBox constexpr kStoneKeeperRoom{ -96.f, -32.f, 196.f, 247.f, -53.f, -42.f };
    RoomBox constexpr kGalgannRoom{ -16.f, 29.f, 382.f, 425.f, -50.f, -38.f };
    RoomBox constexpr kGrimlokRoom{ 31.f, 80.f, 396.f, 465.f, -46.f, -33.f };

    // Section 3 (s7 #17 A: the whole upper hall within 33 yd of the altar; Archaedas's floor disc r 32 plus the Warder
    // posts at r 33): discs on their floors only.
    float constexpr kKeepersHallRadius = 33.f;
    float constexpr kKeepersHallZMin = -31.f;
    float constexpr kKeepersHallZMax = -20.f;
    float constexpr kArchaedasChamberRadius = 35.f;
    float constexpr kArchaedasChamberZMin = -56.f;
    float constexpr kArchaedasChamberZMax = -44.f;

    inline ArenaRegion BoxRegion(RoomBox const& b)
    {
        return ArenaRegion::Polygon({ { b.minX, b.minY }, { b.maxX, b.minY }, { b.maxX, b.maxY }, { b.minX, b.maxY } },
            b.zMin, b.zMax);
    }

    inline Arena ReveloshArena() { return Arena(BoxRegion(kReveloshRoom)); }
    inline Arena DwarvesArena() { return Arena(BoxRegion(kDwarvesRoom)); }
    inline Arena IronayaArena() { return Arena(BoxRegion(kIronayaRoom)); }
    inline Arena SentinelArena() { return Arena(BoxRegion(kSentinelRoom)); }
    inline Arena StoneKeeperArena() { return Arena(BoxRegion(kStoneKeeperRoom)); }
    inline Arena GalgannArena() { return Arena(BoxRegion(kGalgannRoom)); }
    inline Arena GrimlokArena() { return Arena(BoxRegion(kGrimlokRoom)); }
    inline Arena KeepersHallArena()
    {
        return Arena(ArenaRegion::Circle(kAltarKeepersSpot.XY(), kKeepersHallRadius, kKeepersHallZMin,
            kKeepersHallZMax));
    }
    inline Arena ArchaedasChamberArena()
    {
        return Arena(ArenaRegion::Circle(kArchaedasSpawn.XY(), kArchaedasChamberRadius, kArchaedasChamberZMin,
            kArchaedasChamberZMax));
    }

    // The arena of a slot (the hard mode is Archaedas's chamber).
    inline Arena ArenaFor(std::uint32_t slot)
    {
        switch (slot)
        {
            case BOSS_REVELOSH:
                return ReveloshArena();
            case BOSS_LOST_DWARVES:
                return DwarvesArena();
            case BOSS_IRONAYA:
                return IronayaArena();
            case BOSS_OBSIDIAN_SENTINEL:
                return SentinelArena();
            case BOSS_ANCIENT_STONE_KEEPER:
                return StoneKeeperArena();
            case BOSS_GALGANN:
                return GalgannArena();
            case BOSS_GRIMLOK:
                return GrimlokArena();
            case BOSS_ARCHAEDAS:
            case BOSS_MAKERS_LIGHTS:
                return ArchaedasChamberArena();
            case BOSS_STONE_KEEPERS:
                return KeepersHallArena();
            default:
                return Arena();
        }
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Health (section 3.6, s7 #1 A, CAL B: normal x1.5 of the spec, heroic and hard mode x4/3; heroic and hard mode
    // then x1.25 for the level 60 DPS target rise, #168 / HP25: the "spec" heroic numbers below already carry it).
    // Normal = the engine's ceil(base x HealthModifier) of the DT rows on creature_classlevelstats' base (warrior class
    // 1: 1,336 at 37, 1,459 at 39, 1,524 at 40; paladin class 2 (the "casters"): 1,180 at 39, 1,226 at 40); heroic =
    // WP-H's overrides. A boss WP reads these and never restates one.
    // ----------------------------------------------------------------------------------------------------------------
    struct ReferenceRow
    {
        std::uint32_t nonTank;
        std::uint32_t tank;
    };
    // BM conf ReferenceHealth: normal unpinned (each boss's own level interpolates the 35 and 40 rows), heroic pinned
    // "70h:60" (s7 #4 A). Host arithmetic only.
    ReferenceRow constexpr kReferenceNormal39{ 2230, 2260 };
    ReferenceRow constexpr kReferenceNormal40{ 2278, 2307 };
    ReferenceRow constexpr kReferenceHeroic{ 4120, 4110 };

    std::uint32_t constexpr kBaseHealthWarrior37 = 1336;
    std::uint32_t constexpr kBaseHealthWarrior39 = 1459;
    std::uint32_t constexpr kBaseHealthWarrior40 = 1524;
    std::uint32_t constexpr kBaseHealthCaster39 = 1180;
    std::uint32_t constexpr kBaseHealthCaster40 = 1226;

    namespace Health
    {
        NH<std::uint32_t> constexpr kRevelosh{ 104997, 500000 };            // 88.98 on 1,180 (spec 70,000 / 375,000)
        NH<std::uint32_t> constexpr kLostDwarvesPool{ 105005, 500000 };     // 71.97 on 1,459, each body (70,000 / 375k)
        NH<std::uint32_t> constexpr kIronaya{ 82507, 400000 };              // 56.55 on 1,459 (55,000 / 300,000)
        NH<std::uint32_t> constexpr kObsidianSentinel{ 105004, 433333 };    // 68.90 on 1,524 (70,000 / 325,000)
        NH<std::uint32_t> constexpr kAncientStoneKeeper{ 105004, 433333 };  // 68.90 on 1,524 (70,000 / 325,000)
        NH<std::uint32_t> constexpr kGalgann{ 104995, 433333 };             // 85.64 on 1,226 (70,000 / 325,000)
        NH<std::uint32_t> constexpr kGrimlok{ 112498, 466667 };             // 91.76 on 1,226 (75,000 / 350,000)
        NH<std::uint32_t> constexpr kGrimloksBasilisk{ 44997, 183333 };     // 33.68 on 1,336 (30,000 / 137,500)
        NH<std::uint32_t> constexpr kStoneKeeper{ 30008, 125000 };          // 19.69 on 1,524, each (20,000 / 93,750)
        NH<std::uint32_t> constexpr kArchaedas{ 134996, 550000 };           // 88.58 on 1,524 (90,000 / 412,500)
        std::uint32_t constexpr kMakersLights = 1066667;                    // s7 #1 A (spec 800,000 x4/3)

        // Absorbs and the DPS-check unit, by the same factors (s7 #1 A).
        NH<std::uint32_t> constexpr kShieldOfTheMakers{ 10500, 46667 };     // heroic spec 35,000 x4/3
        std::uint32_t constexpr kKeepersConduit = 20000;                    // heroic only (spec 15,000)
        NH<std::uint32_t> constexpr kGraniteShell{ 6000, 25000 };

        // Unscaled kit adds (s3.6: boss-kit adds at the spec's numbers).
        NH<std::uint32_t> constexpr kObsidianShard{ 4000, 20000 };
        NH<std::uint32_t> constexpr kReforgingShard{ 2500, 12500 };
        NH<std::uint32_t> constexpr kTotem{ 2000, 12500 };
    }

    // The normal HealthModifier of each boss's DT row (S0 binds section 1's; sections 2 and 3 bind their own).
    namespace HealthModifier
    {
        float constexpr kRevelosh = 88.98f;
        float constexpr kLostDwarves = 71.97f;      // Baelog, Eric and Olaf each (one pool, synced: D2)
        float constexpr kIronaya = 56.55f;
        float constexpr kObsidianSentinel = 68.90f;
        float constexpr kAncientStoneKeeper = 68.90f;
        float constexpr kGalgann = 85.64f;
        float constexpr kGrimlok = 91.76f;
        float constexpr kGrimloksBasilisk = 33.68f;
        float constexpr kStoneKeeper = 19.69f;
        float constexpr kArchaedas = 88.58f;
    }

    // Section 3.5 rule 24: no hit under a 1.5 s warning on normal (SYS 4).
    std::uint32_t constexpr kWarningFloorMs = 1500;

    // ----------------------------------------------------------------------------------------------------------------
    // The instance save string (section 3.2 item 2): header "ULD" (the stock "U D" is not its prefix: a stock
    // "U D a b c" fails at "D" against "L" and goes to the stock reader), the 10 boss states, then the extras. New
    // fields go in as new extras (an older save loads them as 0).
    // ----------------------------------------------------------------------------------------------------------------
    char constexpr kSaveHeader[] = "ULD";
    char constexpr kStockSaveHeader[] = "UD";

    enum SaveExtra : std::size_t
    {
        EXTRA_IRONAYA_DOORS     = 0,    // DATA_IRONAYA_DOORS (0 or DONE)
        EXTRA_HARD_MODE         = 1,    // the committed flag
        EXTRA_SECTION           = 2,    // the run's Finder section (0 to 3)
        EXTRA_KEEPERS_CHEST     = 3,    // KeepersChestState
    };
    std::size_t constexpr kSaveExtraCount = 4;

    using BossStates = std::array<std::uint32_t, kBossCount>;

    struct UldSave
    {
        BossStates states{};
        std::uint32_t ironayaDoors = DungeonKit::State::NotStarted;
        std::uint32_t hardMode = 0;
        std::uint32_t section = 0;
        std::uint32_t keepersChest = KEEPERS_CHEST_NONE;
    };

    inline std::string FormatUldSave(UldSave const& s)
    {
        std::vector<std::uint32_t> const states(s.states.begin(), s.states.end());
        std::vector<std::uint32_t> extras(kSaveExtraCount, 0);
        extras[EXTRA_IRONAYA_DOORS] = s.ironayaDoors;
        extras[EXTRA_HARD_MODE] = s.hardMode;
        extras[EXTRA_SECTION] = s.section;
        extras[EXTRA_KEEPERS_CHEST] = s.keepersChest;
        return DungeonKit::FormatStates(kSaveHeader, states, extras);
    }

    // The states a completed-encounter mask records (DONE): bits 0 to 8 are slots 0 to 8.
    inline void ApplyEncounterMask(std::uint32_t mask, BossStates& states)
    {
        for (std::uint32_t bit = 0; bit < kEncounterBossCount; ++bit)
            if (mask & (1u << bit))
                states[bit] = DungeonKit::State::Done;
    }

    // One consistent run (states already through SanitizeLoadedState): the Keystone counts as used once Ironaya is
    // DONE; the flag only 0 or 1 (it holds through wipes and reloads, s7 #14 A); slot 9 only with slot 7 DONE and the
    // flag; the chest only with slot 8 DONE (placed again on load unless looted); the section in range.
    inline void SanitizeUldSave(UldSave& s)
    {
        s.ironayaDoors = (s.ironayaDoors == DungeonKit::State::Done
            || s.states[BOSS_IRONAYA] == DungeonKit::State::Done) ? DungeonKit::State::Done
            : DungeonKit::State::NotStarted;
        s.hardMode = s.hardMode ? 1 : 0;
        if (s.states[BOSS_ARCHAEDAS] != DungeonKit::State::Done)
            s.states[BOSS_MAKERS_LIGHTS] = DungeonKit::State::NotStarted;
        if (s.states[BOSS_MAKERS_LIGHTS] == DungeonKit::State::Done && !s.hardMode)
            s.states[BOSS_MAKERS_LIGHTS] = DungeonKit::State::NotStarted;
        if (s.states[BOSS_STONE_KEEPERS] != DungeonKit::State::Done)
            s.keepersChest = KEEPERS_CHEST_NONE;
        else if (s.keepersChest != KEEPERS_CHEST_LOOTED)
            s.keepersChest = KEEPERS_CHEST_PLACED;
        if (s.section > kSections.size())
            s.section = 0;
    }

    // The stock save (instance_uldaman.cpp: SetHeaders("UD"), no boss states, then "<ironaya doors> <stone keepers>
    // <archaedas>"): its meanings are kept (the Keystone used, slot 8 DONE, slot 7 DONE), plus the completed-encounter
    // mask. No live save exists (FACTS-STOCK 1.2): cheap insurance. False on anything else.
    inline bool ReadStockSave(std::string const& in, std::uint32_t encounterMask, UldSave& out)
    {
        std::vector<std::uint32_t> fields;
        if (!DungeonKit::ReadSaveFields(in, kStockSaveHeader, 3, 3, fields))
            return false;
        out = UldSave{};
        ApplyEncounterMask(encounterMask, out.states);
        out.ironayaDoors = fields[0] == DungeonKit::State::Done ? DungeonKit::State::Done
            : DungeonKit::State::NotStarted;
        if (fields[1] == DungeonKit::State::Done)
            out.states[BOSS_STONE_KEEPERS] = DungeonKit::State::Done;
        if (fields[2] == DungeonKit::State::Done)
            out.states[BOSS_ARCHAEDAS] = DungeonKit::State::Done;
        return true;
    }

    // Reads this script's "U L D" string or the stock "U D" one; `encounterMask` is the instance's completed-encounter
    // mask (Map::CreateInstanceData sets it before Load), applied to a stock save only. False on anything else.
    inline bool ParseUldSave(std::string const& in, UldSave& out, std::uint32_t encounterMask = 0)
    {
        out = UldSave{};
        DungeonKit::StateSave raw;
        bool stock = false;
        UldSave stockSave;
        DungeonKit::LegacySaveReader const legacy = [&](std::string const& s, DungeonKit::StateSave& o)
        {
            if (!ReadStockSave(s, encounterMask, stockSave))
                return false;
            o.states.assign(stockSave.states.begin(), stockSave.states.end());
            stock = true;
            return true;
        };
        if (!DungeonKit::ParseStates(in, kSaveHeader, kBossCount, kSaveExtraCount, raw, legacy))
            return false;
        if (stock)
            out = stockSave;
        else
        {
            out.ironayaDoors = raw.extras[EXTRA_IRONAYA_DOORS];
            out.hardMode = raw.extras[EXTRA_HARD_MODE];
            out.section = raw.extras[EXTRA_SECTION];
            out.keepersChest = raw.extras[EXTRA_KEEPERS_CHEST];
        }
        for (std::size_t i = 0; i < kBossCount; ++i)
            out.states[i] = raw.states[i];
        SanitizeUldSave(out);
        return true;
    }

    // ----------------------------------------------------------------------------------------------------------------
    // Section 3.5 rule 29 (LESSONS L1): every boss calls NoAssist (UldamanKit.h) each UpdateAI, before UpdateVictim.
    // The files of the boss WPs (host-tested: each `struct boss_...` in them has an UldamanRework::NoAssist(me) call;
    // every boss_*.cpp of the folder is listed).
    // ----------------------------------------------------------------------------------------------------------------
    inline std::array<char const*, 9> constexpr kBossFiles{ {
        "boss_revelosh_rework.cpp", "boss_lost_dwarves_rework.cpp", "boss_ironaya_rework.cpp",
        "boss_obsidian_sentinel_rework.cpp", "boss_ancient_stone_keeper_rework.cpp",
        "boss_galgann_firehammer_rework.cpp", "boss_grimlok_rework.cpp", "boss_stone_keepers_rework.cpp",
        "boss_archaedas_rework.cpp",
    } };

    // A slot's state, TO_BE_DECIDED read as NOT_STARTED (before the first Update settles it).
    constexpr std::uint32_t SettledSlotState(std::uint32_t state)
    {
        return state == DungeonKit::State::ToBeDecided ? DungeonKit::State::NotStarted : state;
    }
}

#endif
